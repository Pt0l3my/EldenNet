#include "en/dk/file.hpp"

#include <algorithm>
#include <string>
#include <system_error>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#endif

namespace en::dk {
namespace {

namespace fs = std::filesystem;

constexpr std::size_t kPiece = 16u << 20;  // of one call to the system

#ifdef _WIN32

class File final : public gal::ByteSource {
 public:
  File(HANDLE handle, std::uint64_t size) noexcept : handle_(handle), size_(size) {}
  File(const File&) = delete;
  File& operator=(const File&) = delete;
  ~File() override { CloseHandle(handle_); }

  [[nodiscard]] std::uint64_t size() const noexcept override { return size_; }
  [[nodiscard]] bool read(std::uint64_t offset, std::span<std::byte> dst) const noexcept override {
    if (offset > size_ || dst.size() > size_ - offset) return false;
    while (!dst.empty()) {
      OVERLAPPED at{};  // the place is the call's own, so that threads don't share one
      at.Offset = static_cast<DWORD>(offset & 0xffffffffu);
      at.OffsetHigh = static_cast<DWORD>(offset >> 32);
      DWORD got = 0;
      if (ReadFile(handle_, dst.data(), static_cast<DWORD>(std::min(dst.size(), kPiece)), &got, &at) == 0 || got == 0) {
        return false;
      }
      offset += got;
      dst = dst.subspan(got);
    }
    return true;
  }

 private:
  HANDLE handle_;
  std::uint64_t size_;
};

Fault refused(DWORD error) noexcept {
  switch (error) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND: return Fault{FaultKind::NotFound, 0, error, 0};
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION: return Fault{FaultKind::Busy, 0, error, 0};
    default: return Fault{FaultKind::Io, 0, error, 0};
  }
}

#else

class File final : public gal::ByteSource {
 public:
  File(int handle, std::uint64_t size) noexcept : handle_(handle), size_(size) {}
  File(const File&) = delete;
  File& operator=(const File&) = delete;
  ~File() override { ::close(handle_); }

  [[nodiscard]] std::uint64_t size() const noexcept override { return size_; }
  [[nodiscard]] bool read(std::uint64_t offset, std::span<std::byte> dst) const noexcept override {
    if (offset > size_ || dst.size() > size_ - offset) return false;
    while (!dst.empty()) {
      const ssize_t got = ::pread(handle_, dst.data(), std::min(dst.size(), kPiece), static_cast<off_t>(offset));
      if (got < 0 && errno == EINTR) continue;
      if (got <= 0) return false;
      offset += static_cast<std::uint64_t>(got);
      dst = dst.subspan(static_cast<std::size_t>(got));
    }
    return true;
  }

 private:
  int handle_;
  std::uint64_t size_;
};

Fault refused(int error) noexcept {
  return Fault{error == ENOENT || error == ENOTDIR ? FaultKind::NotFound : FaultKind::Io, 0,
               static_cast<std::uint64_t>(error), 0};
}

#endif

fs::path::string_type small(fs::path::string_type s) {
  for (auto& c : s) {
    if (c >= 'A' && c <= 'Z') c = static_cast<fs::path::value_type>(c - 'A' + 'a');
  }
  return s;
}

void look(FoundArchives& found, const fs::path& folder, unsigned depth) {
  std::error_code ec;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code kind;
    if (!it->is_regular_file(kind) || small(it->path().extension().native()) != fs::path(".bhd").native()) continue;
    fs::path data = it->path();
    data.replace_extension(".bdt");
    if (!fs::is_regular_file(data, kind)) {
      ++found.alone;
    } else {
      found.archives.push_back(ArchivePaths{it->path(), std::move(data), depth});
    }
  }
}

// The path's parts as a folder on disk has them; none when one of them would leave the folder.
bool parts_of(std::string_view path, fs::path& out) {
  bool any = false;
  while (!path.empty()) {
    const std::size_t end = std::min(path.find_first_of("/\\"), path.size());
    const std::string_view part = path.substr(0, end);
    path.remove_prefix(std::min(end + 1, path.size()));
    if (part.empty()) continue;
    if (part.find_first_not_of('.') == std::string_view::npos || part.find(':') != std::string_view::npos ||
        std::any_of(part.begin(), part.end(), [](char c) { return c < 0x20 || c > 0x7e; })) {
      return false;
    }
    out /= fs::path(std::string(part));
    any = true;
  }
  return any;
}

}  // namespace

#ifdef _WIN32

proto::Expected<std::unique_ptr<gal::ByteSource>, Fault> open_file(const fs::path& file) {
  const HANDLE handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (handle == INVALID_HANDLE_VALUE) return proto::Unexpected{refused(GetLastError())};
  LARGE_INTEGER size{};
  if (GetFileSizeEx(handle, &size) == 0 || size.QuadPart < 0) {
    const Fault fault = refused(GetLastError());
    CloseHandle(handle);
    return proto::Unexpected{fault};
  }
  return std::unique_ptr<gal::ByteSource>(std::make_unique<File>(handle, static_cast<std::uint64_t>(size.QuadPart)));
}

#else

proto::Expected<std::unique_ptr<gal::ByteSource>, Fault> open_file(const fs::path& file) {
  const int handle = ::open(file.c_str(), O_RDONLY | O_CLOEXEC);
  if (handle < 0) return proto::Unexpected{refused(errno)};
  struct stat facts{};
  if (::fstat(handle, &facts) != 0 || !S_ISREG(facts.st_mode)) {
    ::close(handle);
    return proto::Unexpected{Fault{FaultKind::Io, 0, EISDIR, 0}};
  }
  return std::unique_ptr<gal::ByteSource>(std::make_unique<File>(handle, static_cast<std::uint64_t>(facts.st_size)));
}

#endif

FoundArchives find_archives(const fs::path& folder) {
  FoundArchives found;
  look(found, folder, 0);
  std::error_code ec;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code kind;
    if (it->is_directory(kind)) look(found, it->path(), 1);
  }
  std::sort(found.archives.begin(), found.archives.end(), [](const ArchivePaths& a, const ArchivePaths& b) {
    return a.depth != b.depth ? a.depth < b.depth : small(a.index.native()) < small(b.index.native());
  });
  if (found.archives.size() > kMaxArchives) found.archives.resize(kMaxArchives);
  return found;
}

ModState mod_state(std::span<const fs::path> folders, std::string_view path) {
  fs::path inside;
  if (folders.empty() || !parts_of(path, inside)) return ModState::NotChecked;
  for (const fs::path& folder : folders) {
    std::error_code ec;
    if (fs::is_regular_file(folder / inside, ec)) return ModState::Replaced;
  }
  return ModState::AsInstalled;
}

}  // namespace en::dk
