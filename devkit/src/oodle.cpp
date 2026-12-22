#include "en/dk/oodle.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdint>
#include <system_error>
#endif

namespace en::dk {

#ifdef _WIN32

namespace {

// OodleLZ_Decompress, whose fourteen arguments are the same in versions 6 to 9: the packed bytes and their count, the
// place for the unpacked ones and their count, three switches (safe on damaged input, check its sums, how much to
// print), a window, a callback and working memory (none of the three used), and which of its threaded phases to run.
using Decompress = std::intptr_t(__stdcall*)(const void* in, std::intptr_t in_bytes, void* out, std::intptr_t out_bytes,
                                             int fuzz_safe, int check_crc, int verbosity, void* window,
                                             std::intptr_t window_bytes, void* callback, void* callback_data,
                                             void* memory, std::intptr_t memory_bytes, int phase);
constexpr int kFuzzSafe = 1;
constexpr int kUnthreaded = 3;
constexpr std::size_t kRoom = 64u << 10;  // the library may write past the end while it works

class Oodle final : public Unpacker {
 public:
  Oodle(HMODULE library, Decompress call) noexcept : library_(library), call_(call) {}
  Oodle(const Oodle&) = delete;
  Oodle& operator=(const Oodle&) = delete;
  ~Oodle() override { FreeLibrary(library_); }

  [[nodiscard]] bool takes(Packing packing) const noexcept override { return packing == Packing::Kraken; }
  [[nodiscard]] std::size_t room() const noexcept override { return kRoom; }
  [[nodiscard]] bool unpack(Packing packing, std::span<const std::byte> in, std::span<std::byte> out,
                            std::size_t size) override {
    if (!takes(packing) || out.size() < kRoom || size != out.size() - kRoom) return false;
    const auto n = static_cast<std::intptr_t>(size);
    return call_(in.data(), static_cast<std::intptr_t>(in.size()), out.data(), n, kFuzzSafe, 0, 0, nullptr, 0, nullptr,
                 nullptr, nullptr, 0, kUnthreaded) == n;
  }

 private:
  HMODULE library_;
  Decompress call_;
};

}  // namespace

proto::Expected<std::unique_ptr<Unpacker>, Fault> load_oodle(const std::filesystem::path& game_folder) {
  std::error_code ec;
  const std::filesystem::path folder = std::filesystem::absolute(game_folder, ec);
  if (ec) return proto::Unexpected{Fault{FaultKind::NoOodle, 0, ERROR_PATH_NOT_FOUND, 0}};
  DWORD error = ERROR_FILE_NOT_FOUND;
  for (const wchar_t* name : {L"oo2core_9_win64.dll", L"oo2core_8_win64.dll", L"oo2core_6_win64.dll"}) {
    const std::filesystem::path file = folder / name;
    if (!std::filesystem::is_regular_file(file, ec)) continue;
    // What it needs itself comes from Windows' own folder alone.
    const HMODULE library = LoadLibraryExW(file.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (library == nullptr) {
      error = GetLastError();
      continue;
    }
    // SAFETY: the export's address as the type Oodle's own headers give the call; its one use is above.
    const auto call =
        reinterpret_cast<Decompress>(reinterpret_cast<void*>(GetProcAddress(library, "OodleLZ_Decompress")));
    if (call != nullptr) return std::unique_ptr<Unpacker>(std::make_unique<Oodle>(library, call));
    error = ERROR_PROC_NOT_FOUND;
    FreeLibrary(library);
  }
  return proto::Unexpected{Fault{FaultKind::NoOodle, 0, error, 0}};
}

#else

proto::Expected<std::unique_ptr<Unpacker>, Fault> load_oodle(const std::filesystem::path&) {
  return proto::Unexpected{Fault{FaultKind::NoOodle, 0, 0, 0}};
}

#endif

}  // namespace en::dk
