// The system as the launcher sees it: processes, modules, windows, the registry, connections (win.hpp; ARCH §4.2,
// §4.3). It never reads the game's memory (O73): module lists and windows come from the system.
#include "win.hpp"  // windows.h first

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstring>
#include <set>
#include <system_error>
#include <utility>

#include "en/launcher/join.hpp"
#include "en/proto/ffi_guard.hpp"

namespace en::launcher::win {

std::optional<fs::path> appdata_folder() {
  PWSTR path = nullptr;
  std::optional<fs::path> out;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &path)) && path != nullptr) {
    out = fs::path(path);
  }
  CoTaskMemFree(path);
  return out;
}

fs::path downloads_folder() {
  PWSTR path = nullptr;
  fs::path out;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &path)) && path != nullptr) out = fs::path(path);
  CoTaskMemFree(path);
  return out;
}

namespace {

std::optional<std::wstring> reg_string(HKEY root, const wchar_t* key, const wchar_t* value) {
  wchar_t buf[1024];
  DWORD size = sizeof buf;
  if (RegGetValueW(root, key, value, RRF_RT_REG_SZ, nullptr, buf, &size) != ERROR_SUCCESS) return std::nullopt;
  return std::wstring(buf);
}

std::optional<DWORD> reg_dword(HKEY root, const wchar_t* key, const wchar_t* value) {
  DWORD v = 0;
  DWORD size = sizeof v;
  if (RegGetValueW(root, key, value, RRF_RT_REG_DWORD, nullptr, &v, &size) != ERROR_SUCCESS) return std::nullopt;
  return v;
}

bool alive(DWORD pid) {
  HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, pid);
  if (h == nullptr) return false;
  const bool running = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
  CloseHandle(h);
  return running;
}

}  // namespace

namespace {
constexpr wchar_t kLayersKey[] = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
}

bool admin_tick(const fs::path& exe) {
  const auto line = reg_string(HKEY_CURRENT_USER, kLayersKey, exe.c_str());
  return line && asks_for_admin(*line);
}

bool remove_admin_tick(const fs::path& exe) {
  const auto line = reg_string(HKEY_CURRENT_USER, kLayersKey, exe.c_str());
  if (!line) return false;
  const std::wstring rest = layers_without_admin(*line);
  if (rest.empty()) return RegDeleteKeyValueW(HKEY_CURRENT_USER, kLayersKey, exe.c_str()) == ERROR_SUCCESS;
  return RegSetKeyValueW(HKEY_CURRENT_USER, kLayersKey, exe.c_str(), REG_SZ, rest.c_str(),
                         static_cast<DWORD>((rest.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

namespace {

// Whether a program runs with an administrator's rights; nothing where Windows doesn't say.
std::optional<bool> elevated(HANDLE process) {
  HANDLE token = nullptr;
  if (!OpenProcessToken(process, TOKEN_QUERY, &token)) return std::nullopt;
  TOKEN_ELEVATION e{};
  DWORD size = 0;
  const bool ok = GetTokenInformation(token, TokenElevation, &e, sizeof e, &size) != FALSE;
  CloseHandle(token);
  return ok ? std::optional(e.TokenIsElevated != 0) : std::nullopt;
}

}  // namespace

bool is_admin() { return elevated(GetCurrentProcess()).value_or(false); }

bool above_desktop() {
  if (!is_admin()) return false;
  DWORD pid = 0;
  const HWND desktop = GetShellWindow();
  if (desktop == nullptr || GetWindowThreadProcessId(desktop, &pid) == 0) return false;  // no desktop to drag from
  const HANDLE shell = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (shell == nullptr) return true;
  const bool same = elevated(shell).value_or(false);
  CloseHandle(shell);
  return !same;
}

std::wstring command_line(const std::vector<std::string>& args) {
  std::wstring out;
  for (const std::string& a : args) out += (out.empty() ? L"" : L" ") + quoted_argument(widen(a));
  return out;
}

bool start_again_as_admin(const std::vector<std::string>& args) {
  wchar_t self[MAX_PATH] = {};
  const DWORD n = GetModuleFileNameW(nullptr, self, MAX_PATH);
  if (n == 0 || n >= MAX_PATH) return false;
  const std::wstring line = command_line(args);
  SHELLEXECUTEINFOW x{};
  x.cbSize = sizeof x;
  x.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
  x.lpVerb = L"runas";
  x.lpFile = self;
  x.lpParameters = line.empty() ? nullptr : line.c_str();
  x.nShow = SW_SHOWNORMAL;
  return ShellExecuteExW(&x) != FALSE;
}

std::vector<fs::path> fixed_drives() {
  std::vector<fs::path> out;
  const DWORD all = GetLogicalDrives();
  for (wchar_t letter = L'A'; letter <= L'Z'; ++letter) {
    if ((all >> (letter - L'A') & 1u) == 0) continue;
    const wchar_t root[] = {letter, L':', L'\\', L'\0'};
    if (GetDriveTypeW(root) == DRIVE_FIXED) out.emplace_back(root);
  }
  return out;
}

std::optional<fs::path> steam_folder() {
  if (auto p = reg_string(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath")) return fs::path(*p);
  if (auto p = reg_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath")) {
    return fs::path(*p);
  }
  return std::nullopt;
}

bool steam_running(const std::vector<ProcessEntry>& processes) {
  if (running(processes, "steam.exe")) return true;
  const auto pid = reg_dword(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\ActiveProcess", L"pid");
  return pid && *pid != 0 && alive(*pid);
}

std::optional<fs::path> file_of(DWORD pid) {
  const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (h == nullptr) return std::nullopt;
  std::wstring path(32768, L'\0');
  DWORD n = static_cast<DWORD>(path.size());
  const BOOL ok = QueryFullProcessImageNameW(h, 0, path.data(), &n);
  CloseHandle(h);
  if (!ok) return std::nullopt;
  path.resize(n);
  return fs::path(path);
}

std::vector<ProcessEntry> list_processes() {
  std::vector<ProcessEntry> out;
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) return out;
  PROCESSENTRY32W e{};
  e.dwSize = sizeof e;
  for (BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e)) {
    out.push_back(ProcessEntry{narrow(e.szExeFile), e.th32ProcessID, e.th32ParentProcessID});
  }
  CloseHandle(snap);
  return out;
}

std::vector<std::string> list_modules(DWORD pid) {
  std::vector<std::string> out;
  HANDLE snap = INVALID_HANDLE_VALUE;
  // A process still starting can refuse the snapshot for a moment (ERROR_BAD_LENGTH, ERROR_PARTIAL_COPY).
  for (int attempt = 0; attempt < 5 && snap == INVALID_HANDLE_VALUE; ++attempt) {
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
    if (snap == INVALID_HANDLE_VALUE) Sleep(20);
  }
  if (snap == INVALID_HANDLE_VALUE) return out;
  MODULEENTRY32W m{};
  m.dwSize = sizeof m;
  for (BOOL ok = Module32FirstW(snap, &m); ok; ok = Module32NextW(snap, &m)) {
    out.push_back(safe_module_name(narrow(m.szModule)));
  }
  CloseHandle(snap);
  return out;
}

bool module_loaded(DWORD pid, const fs::path& dll) {
  HANDLE snap = INVALID_HANDLE_VALUE;
  for (int attempt = 0; attempt < 5 && snap == INVALID_HANDLE_VALUE; ++attempt) {
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
    if (snap == INVALID_HANDLE_VALUE) Sleep(20);
  }
  if (snap == INVALID_HANDLE_VALUE) return false;
  const std::wstring want = fs::absolute(dll).wstring();
  const std::wstring want_name = dll.filename().wstring();
  bool found = false;
  MODULEENTRY32W m{};
  m.dwSize = sizeof m;
  for (BOOL ok = Module32FirstW(snap, &m); ok && !found; ok = Module32NextW(snap, &m)) {
    found = CompareStringOrdinal(m.szExePath, -1, want.c_str(), -1, TRUE) == CSTR_EQUAL ||
            CompareStringOrdinal(m.szModule, -1, want_name.c_str(), -1, TRUE) == CSTR_EQUAL;
  }
  CloseHandle(snap);
  return found;
}

namespace {

struct WindowSearch {
  DWORD pid = 0;
  HWND found = nullptr;
  std::size_t count = 0;
  bool close = false;
};

BOOL CALLBACK each_window(HWND w, LPARAM p) noexcept {
  return proto::ffi_guard(proto::Component::Launcher, FALSE, [&]() -> BOOL {
    // SAFETY: our own search, as main_window() and close_windows() below pass it through EnumWindows, which has ended
    // before it goes.
    auto* s = reinterpret_cast<WindowSearch*>(p);
    DWORD owner = 0;
    GetWindowThreadProcessId(w, &owner);
    if (owner != s->pid || GetWindow(w, GW_OWNER) != nullptr) return TRUE;
    if (s->close) {
      PostMessageW(w, WM_CLOSE, 0, 0);
      ++s->count;
      return TRUE;
    }
    if (IsWindowVisible(w)) {
      s->found = w;
      return FALSE;
    }
    return TRUE;
  });
}

}  // namespace

HWND main_window(DWORD pid) {
  WindowSearch s;
  s.pid = pid;
  // SAFETY: each_window's own.
  EnumWindows(each_window, reinterpret_cast<LPARAM>(&s));
  return s.found;
}

std::size_t close_windows(DWORD pid) {
  WindowSearch s;
  s.pid = pid;
  s.close = true;
  // SAFETY: each_window's own.
  EnumWindows(each_window, reinterpret_cast<LPARAM>(&s));
  return s.count;
}

std::optional<std::uint32_t> remote_connections(DWORD pid) {
  std::uint32_t count = 0;
  bool any_table = false;
  for (const ULONG family : {static_cast<ULONG>(AF_INET), static_cast<ULONG>(AF_INET6)}) {
    DWORD size = 0;
    GetExtendedTcpTable(nullptr, &size, FALSE, family, TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
    if (size == 0) continue;
    std::vector<unsigned char> buf(size);
    if (GetExtendedTcpTable(buf.data(), &size, FALSE, family, TCP_TABLE_OWNER_PID_CONNECTIONS, 0) != NO_ERROR) continue;
    any_table = true;
    if (family == AF_INET) {
      const auto* t = reinterpret_cast<const MIB_TCPTABLE_OWNER_PID*>(buf.data());  // SAFETY: the table the call wrote
      for (DWORD i = 0; i < t->dwNumEntries; ++i) {
        const MIB_TCPROW_OWNER_PID& r = t->table[i];
        const unsigned first = r.dwRemoteAddr & 0xFFu;  // network order: the first octet in the low byte
        if (r.dwOwningPid == pid && r.dwRemoteAddr != 0 && first != 127) ++count;
      }
    } else {
      const auto* t = reinterpret_cast<const MIB_TCP6TABLE_OWNER_PID*>(buf.data());  // SAFETY: as above
      for (DWORD i = 0; i < t->dwNumEntries; ++i) {
        const MIB_TCP6ROW_OWNER_PID& r = t->table[i];
        static constexpr UCHAR kLoopback[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
        static constexpr UCHAR kAny[16] = {};
        if (r.dwOwningPid == pid && std::memcmp(r.ucRemoteAddr, kLoopback, 16) != 0 &&
            std::memcmp(r.ucRemoteAddr, kAny, 16) != 0) {
          ++count;
        }
      }
    }
  }
  if (!any_table) return std::nullopt;
  return count;
}

std::vector<std::string> files_in(const fs::path& dir) {
  std::vector<std::string> out;
  std::error_code ec;
  for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
    if (it->is_regular_file(ec)) out.push_back(narrow(it->path().filename().wstring()));
  }
  return out;
}

}  // namespace en::launcher::win
