// ================================================================
//  LLMJobrunner.exe - native launcher (1.3)
//  Starts llm_jobrunner.py beside it with no console window, waits for the
//  port file the tool writes once its page is up (its port, and a one-time
//  ticket the page swaps for its cookie), and opens the browser there.
//  A second start: the tool sees the one running, writes the port file
//  afresh and leaves, and the browser opens the running page.
//  While an update runs (update\pending.json, from Install until the new
//  version is up), a start only says so.
//  Hardened as the 1.2 review asked (item 19): DLLs load from the system
//  folder only; Python is looked for in PATH's own folders alone, never in
//  the exe's folder or the current one; and it starts isolated (-I).
//  No elevation (asInvoker), no socket probing, no Python embedded.
// ================================================================
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwctype>

static const wchar_t* TITLE = L"LLM Jobrunner";

// DLLs that load at run time (ShellExecuteW and MessageBoxW may load some) come from the system folder only:
// SetDefaultDllDirectories where Windows has it (8 and later; 7 with KB2533623), and SetDllDirectoryW(L"") to take
// the current folder out of the search in any case.
static void HardenDllSearch() {
    typedef BOOL (WINAPI *SetDefault)(DWORD);
    HMODULE k = GetModuleHandleW(L"kernel32.dll");
    SetDefault f = k ? reinterpret_cast<SetDefault>(reinterpret_cast<void*>(
        GetProcAddress(k, "SetDefaultDllDirectories"))) : NULL;
    if (f) f(0x00000800);                                  // LOAD_LIBRARY_SEARCH_SYSTEM32
    SetDllDirectoryW(L"");
}

static std::wstring ExeDir() {
    wchar_t p[MAX_PATH]; GetModuleFileNameW(NULL, p, MAX_PATH);
    std::wstring s(p);
    size_t k = s.find_last_of(L"\\/");
    return (k == std::wstring::npos) ? s : s.substr(0, k);
}

static bool IsAbsolute(const std::wstring& p) {
    bool sep0 = p.size() >= 1 && (p[0] == L'\\' || p[0] == L'/');
    bool sep1 = p.size() >= 2 && (p[1] == L'\\' || p[1] == L'/');
    bool drive = p.size() >= 3 && iswalpha(p[0]) && p[1] == L':' && (p[2] == L'\\' || p[2] == L'/');
    return drive || (sep0 && sep1);
}

// The folder's full path, lower case, without a trailing separator: for comparing two folders.
static std::wstring FolderKey(const std::wstring& dir) {
    wchar_t buf[MAX_PATH];
    DWORD n = GetFullPathNameW(dir.c_str(), MAX_PATH, buf, NULL);
    std::wstring s = (n && n < MAX_PATH) ? std::wstring(buf) : dir;
    while (s.size() > 3 && (s.back() == L'\\' || s.back() == L'/')) s.pop_back();
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

static bool IsFile(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// name in one of PATH's own folders (as DataPiler's launcher looks, adapted). Not SearchPathW(NULL, ...), which
// tries the exe's own folder and the current folder before PATH: a pythonw.exe lying beside LLMJobrunner.exe (an
// unpacked download) would run instead. Empty and relative entries are skipped, and so are those two folders.
static bool FindOnPath(const wchar_t* name, std::wstring& out) {
    DWORD n = GetEnvironmentVariableW(L"PATH", NULL, 0);
    if (!n) return false;
    std::wstring path(n, L'\0');
    n = GetEnvironmentVariableW(L"PATH", &path[0], n);
    if (!n || n >= path.size()) return false;
    path.resize(n);
    std::wstring exeKey = FolderKey(ExeDir());
    wchar_t cwd[MAX_PATH];
    DWORD c = GetCurrentDirectoryW(MAX_PATH, cwd);
    std::wstring cwdKey = (c && c < MAX_PATH) ? FolderKey(cwd) : std::wstring();
    size_t start = 0;
    while (start <= path.size()) {
        size_t end = path.find(L';', start);
        if (end == std::wstring::npos) end = path.size();
        std::wstring dir = path.substr(start, end - start);
        start = end + 1;
        if (dir.size() >= 2 && dir.front() == L'"' && dir.back() == L'"') dir = dir.substr(1, dir.size() - 2);
        if (dir.empty() || !IsAbsolute(dir)) continue;
        std::wstring key = FolderKey(dir);
        if (key == exeKey || (!cwdKey.empty() && key == cwdKey)) continue;
        std::wstring cand = dir;
        if (cand.back() != L'\\' && cand.back() != L'/') cand += L'\\';
        cand += name;
        if (IsFile(cand)) { out = cand; return true; }
    }
    return false;
}

static ULONGLONG Ticks(const FILETIME& ft) {
    return ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
}

static ULONGLONG Now() { FILETIME f; GetSystemTimeAsFileTime(&f); return Ticks(f); }

// The port file, if written since this start began (2 s of slack for the file system's clock): its port on the
// first line and the page's one-time ticket on the second. A file left by an earlier run is never trusted.
static int FreshPort(const std::wstring& path, ULONGLONG since, std::wstring& ticket) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a)) return 0;
    if (Ticks(a.ftLastWriteTime) + 20000000ULL < since) return 0;
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return 0;
    char buf[160]; ZeroMemory(buf, sizeof(buf));
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    if (!n) return 0;
    int port = atoi(buf);
    if (port <= 0 || port >= 65536) return 0;
    ticket.clear();
    const char* nl = strchr(buf, '\n');
    if (nl) {
        for (const char* p = nl + 1; *p && *p != '\r' && *p != '\n'; p++) {
            char ch = *p;
            bool ok = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_';
            if (!ok || ticket.size() >= 64) { ticket.clear(); break; }
            ticket += (wchar_t)ch;
        }
    }
    return port;
}

// An update is under way: update\pending.json is written at Install and removed once the new version is up. One
// older than 3 minutes is a leftover, which the tool clears at its next start.
static bool Updating(const std::wstring& dir) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    std::wstring p = dir + L"\\update\\pending.json";
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a)) return false;
    return Ticks(a.ftLastWriteTime) + 3ULL * 60 * 10000000ULL > Now();
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    HardenDllSearch();
    std::wstring dir = ExeDir();
    if (Updating(dir)) {
        MessageBoxW(NULL, L"LLM Jobrunner is updating.\n\nIts page reloads by itself when it is back. "
                          L"If it does not, start LLMJobrunner.exe again in a minute.", TITLE, MB_ICONINFORMATION);
        return 0;
    }
    std::wstring py;
    bool launcher = false;
    // pythonw first: no console window at all, so no window has to be hidden.
    if (!FindOnPath(L"pythonw.exe", py)) {
        if (FindOnPath(L"py.exe", py)) launcher = true;
        else if (!FindOnPath(L"python.exe", py)) {
            MessageBoxW(NULL, L"No Python (pythonw / py / python) found on PATH.\nLLM Jobrunner needs Python 3.10 or newer.",
                        TITLE, MB_ICONERROR);
            return 1;
        }
    }
    std::wstring script = dir + L"\\llm_jobrunner.py";
    if (!IsFile(script)) {
        std::wstring msg = L"llm_jobrunner.py not found next to the exe:\n" + script;
        MessageBoxW(NULL, msg.c_str(), TITLE, MB_ICONERROR);
        return 1;
    }
    ULONGLONG t0 = Now();
    // -I: isolated, so nothing beside the script (a planted module) and no PYTHON* variable changes what runs.
    std::wstring cmd = L"\"" + py + L"\" " + (launcher ? L"-3 " : L"") + L"-I \"" + script + L"\" --no-browser";
    STARTUPINFOW si; ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
    PROCESS_INFORMATION pi; ZeroMemory(&pi, sizeof(pi));
    DWORD flags = 0;
    if (py.find(L"pythonw.exe") == std::wstring::npos)
        flags = CREATE_NO_WINDOW;      // only the console builds need it
    if (!CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, flags, NULL, dir.c_str(), &si, &pi)) {
        MessageBoxW(NULL, L"Python did not start.", TITLE, MB_ICONERROR);
        return 1;
    }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    std::wstring pf = dir + L"\\llm_jobrunner.port";
    std::wstring ticket;
    int port = 0;
    for (int i = 0; i < 80 && !port; i++) {        // about 24 s
        port = FreshPort(pf, t0, ticket);
        if (!port) Sleep(i < 12 ? 200 : 400);
    }
    if (port) {
        wchar_t url[160];
        if (!ticket.empty()) wsprintfW(url, L"http://127.0.0.1:%d/?ticket=%s", port, ticket.c_str());
        else wsprintfW(url, L"http://127.0.0.1:%d/", port);
        ShellExecuteW(NULL, L"open", url, NULL, NULL, SW_SHOWNORMAL);
        return 0;
    }
    MessageBoxW(NULL,
        L"LLM Jobrunner did not start within 24 seconds.\n\n"
        L"Look in llm_jobrunner-start.log next to the exe for why,\n"
        L"and check that Python 3.10 or newer is on PATH.",
        TITLE, MB_ICONWARNING);
    return 1;
}
