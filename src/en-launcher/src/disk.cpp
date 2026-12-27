// What a file was given, on the disk itself (disk.hpp).
#include "en/launcher/disk.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX  // libstdc++'s own headers define it with MinGW
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace en::launcher {

bool put_on_disk(const std::filesystem::path& file) noexcept {
#ifdef _WIN32
  const HANDLE f = CreateFileW(file.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;
  const bool done = FlushFileBuffers(f) != FALSE;
  CloseHandle(f);
  return done;
#else
  const int f = ::open(file.c_str(), O_RDONLY | O_CLOEXEC);
  if (f < 0) return false;
  const bool done = ::fsync(f) == 0;
  ::close(f);
  return done;
#endif
}

}  // namespace en::launcher
