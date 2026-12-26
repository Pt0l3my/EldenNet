// The stand-in mod loader (README.md): our own program that starts the fake game as a loader of a player's own does,
// for the launcher's joining of such a start (O271; proposal 0020 §4). It makes the game's process suspended, takes its
// time as one that writes a library into it would, looks whether anybody else has touched the process meanwhile, lets
// it run and ends.
//
//   fakeloader --exe <the game> [--hold <ms>] [--report <file>] [-- <the game's arguments, as they stand>]
//   fakeloader --idle <ms>        (does nothing for a while: a program of any name that merely runs)
//   fakeloader --run <program> --window <class> --press <keys> [--file <path>] [-- <the program's arguments>]
//                                 (a player at the keyboard, for the launcher's window: it starts the program, waits
//                                 for its window, presses the keys in it, and ends with the program's own exit code.
//                                 Keys: up down left right tab space enter escape, shut for the window's cross, new for
//                                 a window that comes back after the first went, next for the window of another program
//                                 that takes the first one's place, and a number for so many ms of patience, with
//                                 commas between. drop drags --file with the mouse over the window's lower half, holds
//                                 it there for two seconds and lets it go; carry takes it away again)
//
// Its one line of a start, in the file and on standard output, and one for each key pressed:
//   FAKELOADER started ok=<0|1> error=<n> held_ms=<n> threads=<most seen> libraries=<0|1>
//   FAKELOADER pressed key=<word> ok=<0|1>
//   FAKELOADER dragged end=<drop|away|other> taken=<0|1> offered=<how often the window said it takes the file>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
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

// The window of that class, once the program shows one: another than `not_this`, for half a minute at most.
HWND window_of(const std::wstring& cls, HANDLE program, HWND not_this) {
  for (int i = 0; i < 600; ++i) {
    const HWND found = FindWindowW(cls.c_str(), nullptr);
    if (found != nullptr && found != not_this && IsWindowVisible(found)) return found;
    if (WaitForSingleObject(program, 50) == WAIT_OBJECT_0) return nullptr;
  }
  return nullptr;
}

unsigned key_of(std::wstring_view word) {
  if (word == L"up") return VK_UP;
  if (word == L"down") return VK_DOWN;
  if (word == L"left") return VK_LEFT;
  if (word == L"right") return VK_RIGHT;
  if (word == L"tab") return VK_TAB;
  if (word == L"space") return VK_SPACE;
  if (word == L"enter") return VK_RETURN;
  return word == L"escape" ? VK_ESCAPE : 0;
}

// The window of a program that takes this one's place, once this one's is gone: 30 s at most.
HWND next_window(const std::wstring& cls, HWND old) {
  for (int i = 0; i < 600; ++i) {
    const HWND found = IsWindow(old) ? nullptr : FindWindowW(cls.c_str(), nullptr);
    if (found != nullptr && IsWindowVisible(found)) return found;
    Sleep(50);
  }
  return nullptr;
}

// The mouse's button held down for `ms` and let go then, or the drag given up, whatever the real button does.
class Hand final : public IDropSource {
 public:
  Hand(DWORD ms, bool let_go) : until_(GetTickCount64() + ms), let_go_(let_go) {}
  int offered = 0;

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) noexcept override {
    const bool ours = IsEqualIID(id, IID_IUnknown) || IsEqualIID(id, IID_IDropSource);
    *out = ours ? static_cast<IDropSource*>(this) : nullptr;
    return ours ? S_OK : E_NOINTERFACE;
  }
  ULONG STDMETHODCALLTYPE AddRef() noexcept override { return 2; }  // it lives on drag()'s stack
  ULONG STDMETHODCALLTYPE Release() noexcept override { return 1; }
  HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL, DWORD) noexcept override {
    if (GetTickCount64() < until_) return S_OK;
    return let_go_ ? DRAGDROP_S_DROP : DRAGDROP_S_CANCEL;
  }
  HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD effect) noexcept override {
    offered += (effect & DROPEFFECT_COPY) != 0 ? 1 : 0;
    return DRAGDROP_S_USEDEFAULTCURSORS;
  }

 private:
  ULONGLONG until_;
  bool let_go_;
};

// `file` dragged over the window's lower half with the mouse, as the desktop does it.
bool drag(const std::wstring& file, HWND window, bool let_go) {
  if (FAILED(OleInitialize(nullptr))) return false;
  IDataObject* data = nullptr;
  PIDLIST_ABSOLUTE item = nullptr;
  IShellFolder* folder = nullptr;
  PCUITEMID_CHILD child = nullptr;
  if (SUCCEEDED(SHParseDisplayName(file.c_str(), nullptr, &item, 0, nullptr)) &&
      SUCCEEDED(SHBindToParent(item, IID_IShellFolder, reinterpret_cast<void**>(&folder), &child))) {
    folder->GetUIObjectOf(nullptr, 1, &child, IID_IDataObject, nullptr, reinterpret_cast<void**>(&data));
  }
  bool taken = false;
  if (data != nullptr) {
    RECT r{};
    GetWindowRect(window, &r);
    SetCursorPos((r.left + r.right) / 2, r.top + (r.bottom - r.top) * 7 / 10);
    Hand hand(2000, let_go);
    DWORD effect = DROPEFFECT_NONE;
    const HRESULT end = DoDragDrop(data, &hand, DROPEFFECT_COPY, &effect);
    taken = end == DRAGDROP_S_DROP && effect == DROPEFFECT_COPY;
    std::printf("FAKELOADER dragged end=%s taken=%d offered=%d\n",
                end == DRAGDROP_S_DROP     ? "drop"
                : end == DRAGDROP_S_CANCEL ? "away"
                                           : "other",
                taken ? 1 : 0, hand.offered);
    data->Release();
  }
  if (folder != nullptr) folder->Release();
  if (item != nullptr) CoTaskMemFree(item);
  OleUninitialize();
  return data != nullptr;
}

// The words of `keys` one after the other, each in the window as it stands then.
void press(const std::wstring& keys, const std::wstring& cls, HANDLE program, const std::wstring& file) {
  HWND window = window_of(cls, program, nullptr);
  bool another = false;  // the keys go to a program of its own now, whose end isn't ours to wait for
  for (std::size_t at = 0; at < keys.size();) {
    const std::size_t end = std::min(keys.find(L',', at), keys.size());
    const std::wstring word = keys.substr(at, end - at);
    at = end + 1;
    if (const DWORD ms = static_cast<DWORD>(std::wcstoul(word.c_str(), nullptr, 10)); ms > 0) {
      if (another) {
        Sleep(ms);
      } else if (WaitForSingleObject(program, ms) == WAIT_OBJECT_0) {
        return;
      }
      continue;
    }
    BOOL ok = FALSE;
    if (word == L"new") {
      window = window_of(cls, program, window);
      ok = window != nullptr;
    } else if (word == L"next") {
      window = next_window(cls, window);
      ok = window != nullptr;
      another = true;
    } else if (word == L"shut") {
      ok = PostMessageW(window, WM_CLOSE, 0, 0);
    } else if (word == L"drop" || word == L"carry") {
      ok = drag(file, window, word == L"drop");
    } else if (const unsigned key = key_of(word); key != 0) {
      ok = PostMessageW(window, WM_KEYDOWN, key, 1) && PostMessageW(window, WM_KEYUP, key, 0xC0000001);
    }
    std::printf("FAKELOADER pressed key=%ls ok=%d\n", word.c_str(), ok ? 1 : 0);
    std::fflush(stdout);
    Sleep(150);
  }
}

// A window of this program's in front of the game's for `kFrontMs`, at each of the moments `when` counted from the one at
// which the game's window (of class `cls`) is there: what a picture tool does, or a message. The game's comes back after.
constexpr DWORD kFrontMs = 1500;

void come_in_front(const std::wstring& when, const std::wstring& cls, HANDLE program) {
  const HWND game = window_of(cls, program, nullptr);
  const ULONGLONG from = GetTickCount64();
  int n = 0;
  for (std::size_t at = 0; game != nullptr && at < when.size();) {
    const std::size_t end = std::min(when.find(L',', at), when.size());
    const DWORD ms = static_cast<DWORD>(std::wcstoul(when.substr(at, end - at).c_str(), nullptr, 10));
    at = end + 1;
    const ULONGLONG gone = GetTickCount64() - from;
    if (gone < ms && WaitForSingleObject(program, static_cast<DWORD>(ms - gone)) == WAIT_OBJECT_0) return;
    const HWND window = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"in front", WS_POPUP | WS_VISIBLE, 40, 40, 200,
                                        120, nullptr, nullptr, nullptr, nullptr);
    SetForegroundWindow(window);
    bool front = true;
    for (const ULONGLONG t0 = GetTickCount64(); GetTickCount64() - t0 < kFrontMs;) {
      for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) DispatchMessageW(&m);
      Sleep(20);
      front = front && GetForegroundWindow() == window;
    }
    DestroyWindow(window);
    SetForegroundWindow(game);
    std::printf("FAKELOADER front n=%d all_along=%d\n", ++n, front ? 1 : 0);
    std::fflush(stdout);
  }
}

// Runs the program with the arguments after " -- ", which go on as they stand.
int run(const std::wstring& program, const std::wstring& cls, const std::wstring& keys, const std::wstring& front,
        const std::wstring& file) {
  std::wstring line = L"\"" + program + L"\"";
  const std::wstring all = GetCommandLineW();
  if (const auto at = all.find(L" -- "); at != std::wstring::npos) line += all.substr(at + 3);
  STARTUPINFOW si{};
  si.cb = sizeof si;
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
  si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
  si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) return 3;
  if (front.empty()) {
    press(keys, cls, pi.hProcess, file);
  } else {
    come_in_front(front, cls, pi.hProcess);
  }
  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 3;
  GetExitCodeProcess(pi.hProcess, &code);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return static_cast<int>(code);
}

}  // namespace

int main() {
  int count = 0;
  LPWSTR* const args = CommandLineToArgvW(GetCommandLineW(), &count);
  if (args == nullptr) return 2;
  std::wstring exe;
  std::wstring report;
  std::wstring program;
  std::wstring window;
  std::wstring keys;
  std::wstring front;
  std::wstring file;
  DWORD hold = 0;
  DWORD idle = 0;
  for (int i = 1; i + 1 < count; i += 2) {
    const std::wstring_view key = args[i];
    if (key == L"--") break;
    if (key == L"--exe") exe = args[i + 1];
    if (key == L"--report") report = args[i + 1];
    if (key == L"--run") program = args[i + 1];
    if (key == L"--window") window = args[i + 1];
    if (key == L"--press") keys = args[i + 1];
    if (key == L"--front") front = args[i + 1];
    if (key == L"--file") file = args[i + 1];
    if (key == L"--hold") hold = static_cast<DWORD>(std::wcstoul(args[i + 1], nullptr, 10));
    if (key == L"--idle") idle = static_cast<DWORD>(std::wcstoul(args[i + 1], nullptr, 10));
  }
  LocalFree(args);
  if (idle > 0) {
    Sleep(idle);
    return 0;
  }
  if (!program.empty()) return run(program, window, keys, front, file);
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
    const HANDLE f =
        CreateFileW(report.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
      DWORD written = 0;
      WriteFile(f, text, static_cast<DWORD>(std::string_view(text).size()), &written, nullptr);
      CloseHandle(f);
    }
  }
  return ok ? 0 : 1;
}
