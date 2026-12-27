#include "en/logs/pack.hpp"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include <windows.h>

#include "en/logs/archive.hpp"

namespace en::logs {

namespace {

constexpr std::uint64_t kPicturesMax = std::uint64_t{44} << 20;  // of a test's: the rest is the logs'
constexpr std::size_t kStarts = 8, kPictures = 400;              // the starts of a test that go in, and their pictures
constexpr const wchar_t* kArchives[] = {L"EldenNet-logs-*.7z", L"EldenNet-logs-*.part"};

struct Found {
  std::wstring path;
  std::string name;  // in the archive
  Weighed weighs;
  bool picture = false;
};

class File {
 public:
  explicit File(HANDLE h) noexcept : h_(h) {}
  ~File() {
    if (up()) CloseHandle(h_);
  }
  File(const File&) = delete;
  File& operator=(const File&) = delete;
  [[nodiscard]] bool up() const noexcept { return h_ != INVALID_HANDLE_VALUE; }
  [[nodiscard]] HANDLE get() const noexcept { return h_; }

 private:
  HANDLE h_;
};

// Empty for a name that is no valid UTF-16.
std::string utf8_of(const wchar_t* w) {
  const int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, w, -1, nullptr, 0, nullptr, nullptr);
  if (n <= 1) return {};
  std::string out(static_cast<std::size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, w, -1, out.data(), n, nullptr, nullptr);
  out.pop_back();
  return out;
}

// The files of a folder by their pattern, plain files alone (or its plain folders), by name.
std::vector<Found> files_of(const std::wstring& folder, const wchar_t* pattern, std::string_view under,
                            std::size_t most = 100, bool folders = false) {
  std::vector<Found> out;
  if (folder.empty()) return out;
  const std::wstring in = folder.back() == L'\\' ? folder : folder + L"\\";
  WIN32_FIND_DATAW fd{};
  HANDLE h = FindFirstFileExW((in + pattern).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0);
  if (h == INVALID_HANDLE_VALUE) return out;
  do {
    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 ||
        ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) != folders || fd.cFileName[0] == L'.') {
      continue;
    }
    std::string name = utf8_of(fd.cFileName);
    if (name.empty()) continue;
    const auto both = [](DWORD high, DWORD low) { return std::uint64_t{high} << 32 | low; };
    out.push_back({in + fd.cFileName, std::string(under) + name,
                   {both(fd.nFileSizeHigh, fd.nFileSizeLow),
                    both(fd.ftLastWriteTime.dwHighDateTime, fd.ftLastWriteTime.dwLowDateTime)}});
  } while (out.size() < most && FindNextFileW(h, &fd) != 0);
  FindClose(h);
  std::sort(out.begin(), out.end(), [](const Found& a, const Found& b) { return a.name < b.name; });
  return out;
}

// The answers, notes and pictures of a test's last starts. `left`: the pictures there was no room for.
std::vector<Found> steps_of(const std::wstring& folder, std::size_t& left) {
  std::vector<Found> starts = files_of(folder, L"*", "steps/", 1000, true);
  std::vector<Weighed> weighed;
  for (const Found& f : starts) weighed.push_back({0, f.weighs.written});
  const std::vector<bool> last = newest_within(weighed, 0, kStarts);
  std::vector<Found> out, shots;
  for (std::size_t i = 0; i < starts.size(); ++i) {
    if (!last[i]) continue;
    const std::string under = starts[i].name + "/";
    for (const wchar_t* one : {L"answers.jsonl", L"notes.txt"}) {
      for (Found& f : files_of(starts[i].path, one, under)) out.push_back(std::move(f));
    }
    for (Found& f : files_of(starts[i].path + L"\\shots", L"*.jpg", under + "shots/", 2000)) {
      shots.push_back(std::move(f));
    }
  }
  weighed.clear();
  for (const Found& f : shots) weighed.push_back(f.weighs);
  const std::vector<bool> kept = newest_within(weighed, kPicturesMax, kPictures);
  for (std::size_t i = 0; i < shots.size(); ++i) {
    shots[i].picture = true;
    if (kept[i]) {
      out.push_back(std::move(shots[i]));
    } else {
      ++left;
    }
  }
  return out;
}

// All that goes in, the logs folder's own first: `logs` of them.
std::vector<Found> all_of(const Places& p, std::size_t& logs, std::size_t& left) {
  std::vector<Found> all = files_of(p.logs, L"*.log", "");
  logs = all.size();
  for (Found& f : files_of(p.crashes, L"*.json", "crashes/")) all.push_back(std::move(f));
  for (Found& f : files_of(p.grace, L"graceui*.log", "GraceUI/")) all.push_back(std::move(f));
  for (Found& f : steps_of(p.steps, left)) all.push_back(std::move(f));
  return all;
}

bool there(const std::wstring& path) {
  if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return true;
  const DWORD why = GetLastError();
  return why != ERROR_FILE_NOT_FOUND && why != ERROR_PATH_NOT_FOUND;
}

// Which file it is, whatever its name. None on a drive that doesn't say.
struct Which {
  DWORD volume = 0;
  std::uint64_t index = 0;
  bool operator==(const Which&) const = default;
};

std::optional<Which> which(HANDLE h) {
  BY_HANDLE_FILE_INFORMATION info{};
  if (GetFileInformationByHandle(h, &info) == 0) return std::nullopt;
  return Which{info.dwVolumeSerialNumber, std::uint64_t{info.nFileIndexHigh} << 32 | info.nFileIndexLow};
}

std::optional<Which> stands_at(const std::wstring& path) {
  const File now(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
  return now.up() ? which(now.get()) : std::nullopt;
}

struct Said {  // a log that was opened
  std::wstring path;
  std::optional<Which> file;
};

// Whether one of them was deleted meanwhile. The name alone doesn't tell: a log's writer makes a new one by the old
// name at once. A full log that its writer put aside stands beside the new one as `<name>.1.log`, and what stood there
// before has gone for it.
bool one_deleted(const std::vector<Said>& said) {
  constexpr std::wstring_view kLog = L".log";
  return std::any_of(said.begin(), said.end(), [&](const Said& s) {
    const std::wstring aside = s.path.substr(0, s.path.size() - kLog.size()) + L".1.log";
    if (!s.file) return !there(s.path) && !there(aside);
    const std::optional<Which> now = stands_at(s.path);
    if (now == s.file || stands_at(aside) == s.file) return false;
    return !now || std::none_of(said.begin(), said.end(), [&](const Said& other) { return other.file == now; });
  });
}

}  // namespace

There look(const Places& places) {
  std::size_t logs = 0, left = 0;
  There out;
  for (const Found& f : all_of(places, logs, left)) {
    ++out.files;
    out.bytes += f.weighs.bytes;
  }
  return out;
}

void remove_archives(const std::wstring& logs) {
  for (const wchar_t* pattern : kArchives) {
    for (const Found& f : files_of(logs, pattern, "")) DeleteFileW(f.path.c_str());
  }
}

Packed pack(const Ask& ask) {
  Packed out;
  SYSTEMTIME t{};
  GetLocalTime(&t);
  constexpr std::size_t kLabelMax = 32;
  char name[80];
  std::snprintf(name, sizeof name, "EldenNet-logs-%.*s-%04u-%02u-%02u-%02u%02u%02u",
                static_cast<int>(std::min(ask.label.size(), kLabelMax)), ask.label.c_str(), t.wYear % 10000u,
                t.wMonth % 100u, t.wDay % 100u, t.wHour % 100u, t.wMinute % 100u, t.wSecond % 100u);
  std::size_t logs = 0;
  const std::vector<Found> all = all_of(ask.places, logs, out.left);
  std::uint64_t whole = 0, done = 0;
  for (const Found& f : all) whole += f.weighs.bytes;
  std::vector<std::unique_ptr<File>> held;
  std::vector<ArchiveFile> files;
  std::vector<Said> said;
  for (std::size_t i = 0; i < all.size(); ++i) {
    const Found& f = all[i];
    // Shared with its writer in every way: neither waits for the other.
    held.push_back(std::make_unique<File>(CreateFileW(f.path.c_str(), GENERIC_READ,
                                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                                      OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)));
    if (!held.back()->up()) {
      ++out.unread;
      continue;
    }
    if (i < logs) said.push_back({f.path, which(held.back()->get())});
    ArchiveFile a;
    a.name = f.name;
    a.stored = f.picture;
    out.pictures += f.picture ? 1 : 0;
    BY_HANDLE_FILE_INFORMATION info{};
    if (GetFileInformationByHandle(held.back()->get(), &info) != 0) {
      a.written = std::uint64_t{info.ftLastWriteTime.dwHighDateTime} << 32 | info.ftLastWriteTime.dwLowDateTime;
    }
    a.read = [&, h = held.back()->get()](std::span<std::uint8_t> to) -> std::optional<std::size_t> {
      DWORD got = 0;
      if (ReadFile(h, to.data(), static_cast<DWORD>(to.size()), &got, nullptr) == 0) return std::nullopt;
      done += got;
      if (ask.tell) ask.tell(std::min(done, whole), whole);
      return got;
    };
    files.push_back(std::move(a));
  }
  out.files = files.size();
  if (files.empty()) return out;
  const auto stop = [&] { return ask.stop && ask.stop(); };
  // A forget deletes the calls' files first and an archive after them, so one that is seen here had its look too early.
  const auto forgotten = [&] {
    held.clear();  // a file that is held is there until it is let go
    return stop() || one_deleted(said);
  };
  const auto finish = [&](const ArchiveMade& made) {
    out.ok = true;
    out.file = std::string(name) + ".7z";
    out.bytes = made.bytes;
    out.unpacked = made.unpacked;
    return std::move(out);
  };
  if (ask.in_memory != 0) {
    bool over = false;
    const auto made = write_7z(files, [&](std::uint64_t at, std::span<const std::uint8_t> bytes) {
      if (at > ask.in_memory || bytes.size() > ask.in_memory - at) {
        over = true;
        return false;
      }
      const auto from = static_cast<std::size_t>(at);
      if (out.data.size() < from + bytes.size()) out.data.resize(from + bytes.size());
      std::copy(bytes.begin(), bytes.end(), out.data.begin() + static_cast<std::ptrdiff_t>(from));
      return true;
    }, stop);
    if (over) {
      files.clear();
      held.clear();  // or a log that a forget takes meanwhile would still be there for the second look
      Ask again = ask;
      again.in_memory = 0;
      return pack(again);
    }
    if (made && !forgotten()) return finish(*made);
    out.data.clear();
    return out;
  }
  remove_archives(ask.places.logs);  // the one before, and what a pack that was cut off left
  std::wstring stem = ask.places.logs + L"\\";
  for (const char* c = name; *c != '\0'; ++c) stem += static_cast<wchar_t>(*c);  // ASCII
  const std::wstring path = stem + L".7z";
  const std::wstring part = stem + L".part";
  std::optional<ArchiveMade> made;
  {
    const File to(CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!to.up()) return out;
    made = write_7z(files, [&](std::uint64_t at, std::span<const std::uint8_t> bytes) {
      LARGE_INTEGER place{};
      place.QuadPart = static_cast<LONGLONG>(at);
      DWORD put = 0;
      return SetFilePointerEx(to.get(), place, nullptr, FILE_BEGIN) != 0 &&
             WriteFile(to.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &put, nullptr) != 0 &&
             put == bytes.size();
    }, stop);
  }
  if (!made || stop() || MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) == 0) {
    DeleteFileW(part.c_str());
    return out;
  }
  // Looked for once it has its name: a forget from here on finds it by that, and takes it.
  if (forgotten()) {
    DeleteFileW(path.c_str());
    return out;
  }
  return finish(*made);
}

}  // namespace en::logs
