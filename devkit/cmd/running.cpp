#include "running.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <tlhelp32.h>
#endif

namespace en::dk::cmd {

bool is_running(const std::filesystem::path& executable) {
#ifdef _WIN32
  const std::wstring name = executable.filename().native();
  const HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (list == INVALID_HANDLE_VALUE) return false;
  PROCESSENTRY32W program{};
  program.dwSize = sizeof(program);
  bool found = false;
  for (BOOL more = Process32FirstW(list, &program); more != 0 && !found; more = Process32NextW(list, &program)) {
    found = CompareStringOrdinal(program.szExeFile, -1, name.c_str(), -1, TRUE) == CSTR_EQUAL;
  }
  CloseHandle(list);
  return found;
#else
  (void)executable;
  return false;
#endif
}

}  // namespace en::dk::cmd
