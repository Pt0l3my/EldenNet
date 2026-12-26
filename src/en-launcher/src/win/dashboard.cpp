// The launcher and the dashboard's program (O232; proposal 0014 §3, §5): asking it to end before the game starts, and
// starting it after a session in which a browser tab was on the game's dashboard.
#include "win.hpp"  // windows.h first

#include "en/launcher/dash.hpp"
#include "en/launcher/exe.hpp"

namespace en::launcher::win {

namespace w = proto::watch;

void end_dashboard() {
  const HANDLE end = OpenEventW(EVENT_MODIFY_STATE, FALSE, kDashEndEvent);
  if (end == nullptr) return;  // it does not run
  const HANDLE one = OpenMutexW(SYNCHRONIZE, FALSE, kDashMutex);
  SetEvent(end);
  CloseHandle(end);
  const std::uint64_t t0 = mono_ms();
  DWORD r = WAIT_OBJECT_0;
  if (one != nullptr) {
    r = WaitForSingleObject(one, static_cast<DWORD>(kDashAskMs));  // its mutex is free once it is gone
    if (r != WAIT_TIMEOUT) ReleaseMutex(one);
    CloseHandle(one);
  }
  say("dashboard asked=1 gone=%d ms=%llu", r != WAIT_TIMEOUT ? 1 : 0,
      static_cast<unsigned long long>(mono_ms() - t0));
}

namespace {

// The program with the folders a test points elsewhere, as this launcher was given them.
bool start_dashboard(const Paths& p, const Options& o, std::uint32_t tabs, const wchar_t* why) {
  const fs::path exe = p.home / L"eldennet-dashboard.exe";
  if (!is_ours(exe)) {
    say("dashboard started=0 tabs=%u error=\"not here\"", tabs);
    return false;
  }
  std::wstring cmd = L"\"" + exe.wstring() + L"\"" + why;
  if (o.no_dialogs) cmd += L" --no-dialogs";
  const auto pass = [&](const wchar_t* name, const std::optional<std::string>& v) {
    if (v) cmd += std::wstring(L" ") + name + L" \"" + fs::absolute(path_from_utf8(*v)).wstring() + L"\"";
  };
  pass(L"--appdata", o.appdata);
  pass(L"--game", o.game);
  pass(L"--dll", o.dll);
  STARTUPINFOW si{};
  si.cb = sizeof si;
  PROCESS_INFORMATION pi{};
  const BOOL ok = CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, p.home.c_str(), &si, &pi);
  say("dashboard started=%d tabs=%u error=%lu", ok ? 1 : 0, tabs, ok ? 0ul : GetLastError());
  if (!ok) return false;
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}

}  // namespace

void dashboard_after(const Paths& p, const Options& o, std::uint32_t tabs, bool development) {
  if (dash_after(tabs, development)) (void)start_dashboard(p, o, tabs, L" --after-game");
}

bool open_dashboard(const Paths& p, const Options& o) { return start_dashboard(p, o, 0, L""); }

std::optional<GameDashboard> game_dashboard(DWORD pid) {
  const HANDLE map = OpenFileMappingW(FILE_MAP_READ, FALSE, (std::wstring(w::kBlockPrefix) + std::to_wstring(pid)).c_str());
  if (map == nullptr) return std::nullopt;
  std::optional<GameDashboard> out;
  if (const void* view = MapViewOfFile(map, FILE_MAP_READ, 0, 0, w::kBlockSize)) {
    // SAFETY: the launcher or EldenNet constructed the block in this page (watch.hpp); its magic, version and size are
    // checked before anything else is read, and it is only read.
    const auto& b = *static_cast<const w::Block*>(view);
    if (w::valid(b)) {
      out.emplace();
      out->port = b.dash_port.load(std::memory_order_acquire);
      out->tabs = b.dash_tabs.load(std::memory_order_acquire);
      const auto init = static_cast<w::InitState>(b.status.init.load(std::memory_order_acquire));
      out->inactive = init == w::InitState::Inert || init == w::InitState::Banner || init == w::InitState::Exit;
    }
    UnmapViewOfFile(view);
  }
  CloseHandle(map);
  return out;
}

}  // namespace en::launcher::win
