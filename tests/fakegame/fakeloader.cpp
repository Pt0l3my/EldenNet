// The stand-in mod loader (README.md): our own program that starts the fake game as a loader of a player's own does,
// for the launcher's joining of such a start (O271; proposal 0020 §4). It makes the game's process suspended, takes its
// time as one that writes a library into it would, looks whether anybody else has touched the process meanwhile, lets
// it run and ends.
//
//   fakeloader --exe <the game> [--hold <ms>] [--report <file>] [-- <the game's arguments, as they stand>]
//   fakeloader --idle <ms>        (does nothing for a while: a program of any name that merely runs)
//
// Its one line, in the file and on standard output:
//   FAKELOADER started ok=<0|1> error=<n> held_ms=<n> threads=<most seen> libraries=<0|1>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <string_view>

namespace {

unsigned threads_of(DWORD pid) {
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
  if (snap == INVALID_HANDLE_VALUE) return 0;
  unsigned n = 0;
  THREADENTRY32 t{};
  t.dwSize = sizeof t;
  for (BOOL ok = Thread32First(snap, &t); ok; ok = Thread32Next(snap, &t)) n += t.th32OwnerProcessID == pid ? 1u : 0u;
  CloseHandle(snap);
  return n;
}

bool has_libraries(DWORD pid) {
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
  if (snap == INVALID_HANDLE_VALUE) return false;
  bool found = false;
  MODULEENTRY32W m{};
  m.dwSize = sizeof m;
  for (BOOL ok = Module32FirstW(snap, &m); ok && !found; ok = Module32NextW(snap, &m)) {
    found = CompareStringOrdinal(m.szModule, -1, L"kernel32.dll", -1, TRUE) == CSTR_EQUAL;
  }
  CloseHandle(snap);
  return found;
}

}  // namespace

int main() {
  int count = 0;
  LPWSTR* const args = CommandLineToArgvW(GetCommandLineW(), &count);
  if (args == nullptr) return 2;
  std::wstring exe;
  std::wstring report;
  DWORD hold = 0;
  DWORD idle = 0;
  for (int i = 1; i + 1 < count; i += 2) {
    const std::wstring_view key = args[i];
    if (key == L"--") break;
    if (key == L"--exe") exe = args[i + 1];
    if (key == L"--report") report = args[i + 1];
    if (key == L"--hold") hold = static_cast<DWORD>(std::wcstoul(args[i + 1], nullptr, 10));
    if (key == L"--idle") idle = static_cast<DWORD>(std::wcstoul(args[i + 1], nullptr, 10));
  }
  LocalFree(args);
  if (idle > 0) {
    Sleep(idle);
    return 0;
  }
  if (exe.empty()) return 2;

  std::wstring line = L"\"" + exe + L"\"";
  const std::wstring all = GetCommandLineW();
  if (const auto at = all.find(L" -- "); at != std::wstring::npos) line += all.substr(at + 3);
  const std::wstring dir = exe.substr(0, exe.find_last_of(L"\\/"));
  STARTUPINFOW si{};
  si.cb = sizeof si;
  PROCESS_INFORMATION pi{};
  const BOOL ok = CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr,
                                 dir.c_str(), &si, &pi);
  const DWORD error = ok ? 0 : GetLastError();
  unsigned threads = 0;
  bool libraries = false;
  if (ok) {
    const ULONGLONG t0 = GetTickCount64();
    do {
      threads = std::max(threads, threads_of(pi.dwProcessId));
      libraries = libraries || has_libraries(pi.dwProcessId);
      Sleep(10);
    } while (GetTickCount64() - t0 < hold);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
  }
  char text[160];
  std::snprintf(text, sizeof text, "FAKELOADER started ok=%d error=%lu held_ms=%lu threads=%u libraries=%d\n",
                ok ? 1 : 0, error, hold, threads, libraries ? 1 : 0);
  std::fputs(text, stdout);
  if (!report.empty()) {
    if (FILE* f = _wfopen(report.c_str(), L"wb"); f != nullptr) {
      std::fputs(text, f);
      std::fclose(f);
    }
  }
  return ok ? 0 : 1;
}
