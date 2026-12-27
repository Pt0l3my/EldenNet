// eldennet-dashboard.exe: the dashboard with the game closed (O76, O232; proposal 0014 §3 to §5). It loads GraceUI from
// the game's folder and EldenNet from its own, in the game's place, opens the player's browser at the dashboard and ends
// by itself: half a minute after the last tab closed, or at once when the launcher closes or the game starts. It has no
// window. What it does and when is dash.hpp's; this file looks and acts. It links no module of the engine: eldennet.dll is loaded.
#include "../win/win.hpp"  // windows.h first

#include <objbase.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <thread>

#include "en/launcher/dash.hpp"
#include "en/launcher/exe.hpp"
#include "en/launcher/graceui.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/proto/offgame.hpp"

namespace og = en::proto::offgame;

// What eldennet.dll looks for: no game exports such a name.
extern "C" {
__declspec(dllexport) constinit og::Host eldennet_off_game{};
}

namespace en::launcher::win {
namespace {

constexpr int kDone = 0;    // served and ended, or another place serves it
constexpr int kUsage = 2;
constexpr int kCannot = 3;  // the dashboard didn't open
constexpr DWORD kLookMs = 1000;
constexpr DWORD kFirstLookMs = 100;  // until the browser is open

// GraceUI's word that this process is no game's (its serve-only mode), said after it is loaded and before EldenNet:
// it then hooks nothing and only serves. 0 is yes.
constexpr char kServeOnly[] = "GraceUI_ServeOnly";
using ServeOnlyFn = std::uint32_t (*)();

struct Handle {
  HANDLE h = nullptr;
  explicit Handle(HANDLE v) : h(v) {}
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
  ~Handle() {
    if (h != nullptr) CloseHandle(h);
  }
};

struct Dash {
  DashOptions o;
  Paths p;
  LauncherConfig cfg;
  GameSpec game = elden_ring();
  std::string exe_name;
  std::wstring game_exe;  // its full path, as the export has it (offgame.hpp)
  HANDLE show = nullptr;  // auto-reset: opened again by the player
  HANDLE end = nullptr;   // manual-reset: the launcher asks for the end
  HANDLE launcher = nullptr;  // its process; null in a test without one
};

DWORD game_process(const Dash& d) {
  const auto same = [](std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
  };
  for (const ProcessEntry& e : list_processes()) {
    if (same(e.name, d.exe_name)) return e.pid;
  }
  return 0;
}

void open_browser(const Dash& d, std::uint32_t port) {
  if (d.o.no_browser) {
    say("browser opened=0 port=%u", port);
    return;
  }
  const std::wstring address = widen(dash_address(port));
  // SAFETY: ShellExecute's answer is a number in a handle's clothes, by its documentation; it is never used as one.
  const auto r = reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", address.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
  say("browser opened=%d port=%u code=%lld", r > 32 ? 1 : 0, port, static_cast<long long>(r > 32 ? 0 : r));
  // Without a browser to open, the player reads the address. On a thread of its own: while the box stands, the program
  // must still see the game start and the launcher ask for its end. One box at a time.
  static std::atomic<bool> standing{false};
  if (r > 32 || standing.exchange(true)) return;
  std::thread([text = "Your browser didn't open. Type this address into it: " + dash_address(port)] {
    en::proto::ffi_guard(en::proto::Component::Launcher, [&] { tell("The dashboard is open", text); });
    standing.store(false);
  }).detach();
}

// While a dialog stands, nobody looks at the launcher's word: the process then ends by itself, for the game to start.
// Nothing is open yet then, or everything is closed.
class EndsMeanwhile {
 public:
  explicit EndsMeanwhile(HANDLE end) {
    if (RegisterWaitForSingleObject(&wait_, end, &now, nullptr, INFINITE, WT_EXECUTEONLYONCE) == FALSE) wait_ = nullptr;
  }
  ~EndsMeanwhile() {
    if (wait_ != nullptr) (void)UnregisterWaitEx(wait_, nullptr);
  }
  EndsMeanwhile(const EndsMeanwhile&) = delete;
  EndsMeanwhile& operator=(const EndsMeanwhile&) = delete;

 private:
  static void CALLBACK now(void*, BOOLEAN) noexcept { TerminateProcess(GetCurrentProcess(), static_cast<UINT>(kDone)); }
  HANDLE wait_ = nullptr;
};

// What it says when it cannot serve.
void say_text(const Dash& d, const DashText& t) {
  const EndsMeanwhile guard(d.end);
  tell(t.title, t.text);
}

HMODULE load(const char* what, const fs::path& dll) {
  const HMODULE m =
      LoadLibraryExW(dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
  say("load what=%s ok=%d error=%lu", what, m != nullptr ? 1 : 0, m != nullptr ? 0ul : GetLastError());
  return m;
}

DashFound look_around(const Dash& d, bool another) {
  DashFound f;
  f.another = another;
  f.launcher = d.o.alone || (d.launcher != nullptr && WaitForSingleObject(d.launcher, 0) == WAIT_TIMEOUT);
  const DWORD pid = game_process(d);
  f.game = pid != 0;
  if (const auto g = f.game ? game_dashboard(pid) : std::nullopt) {
    f.eldennet = !g->inactive;
    f.port = g->port;
  }
  return f;
}

// The files it needs: GraceUI in the game's folder, put right as the launcher does, and eldennet.dll beside itself.
// Nothing, said to the player, when one of them is not to be had.
std::optional<int> load_all(Dash& d) {
  const Found found = find_game(GameAsk{d.o.game, d.o.steam}, d.p, d.cfg, d.game, false);
  say("discovery how=%s found=%d", found.how, found.exe ? 1 : 0);
  std::optional<fs::path> exe = found.exe;
  if (!exe) {
    const EndsMeanwhile guard(d.end);
    exe = ask_for_game(d.p, d.cfg, d.game);
  }
  if (!exe) return kCannot;  // asked for, and not told
  const fs::path dll = d.o.dll ? fs::absolute(path_from_utf8(*d.o.dll)) : d.p.home / L"eldennet.dll";
  if (!is_ours(dll)) {
    say("refused why=dll");
    say_text(d, dash_no_dll());
    return kCannot;
  }
  const fs::path grace = exe->parent_path() / L"GraceUI";
  put_graceui(d.p.home / L"GraceUI", grace);
  const GraceReport gr = check_graceui(grace);
  say("graceui check=%s version=%u.%u.%u", to_string(gr.result), gr.version[0], gr.version[1], gr.version[2]);
  const auto no_graceui = [&](std::string_view problem) {
    say("refused why=graceui");
    say_text(d, dash_no_graceui(problem));
    return kCannot;
  };
  if (gr.result != GraceCheck::Ok) return no_graceui(graceui_problem(gr));
  const HMODULE g = load("graceui", grace / L"graceui.dll");
  if (g == nullptr) return no_graceui("Windows couldn't load it");
  // SAFETY: the export's published signature (graceui.h).
  const auto serve_only = reinterpret_cast<ServeOnlyFn>(reinterpret_cast<void*>(GetProcAddress(g, kServeOnly)));
  const std::uint32_t answer = serve_only != nullptr ? serve_only() : ~0u;
  say("serve_only known=%d answer=%u", serve_only != nullptr ? 1 : 0, answer);
  if (answer != 0) return no_graceui("it can't serve the dashboard without the game");
  d.game_exe = fs::absolute(*exe).wstring();  // for the devkit's tools (offgame.hpp): said to EldenNet alone, before it starts
  eldennet_off_game.game = d.game_exe.c_str();
  if (load("eldennet", dll) == nullptr) {
    say_text(d, dash_no_dll());
    return kCannot;
  }
  return std::nullopt;
}

// Serves until dash.hpp says the end; answers the exit code, with both DLLs told to stop.
int serve(Dash& d) {
  og::Host& host = eldennet_off_game;
  DashLife life(mono_ms(), d.o.idle_ms);
  const HANDLE waits[] = {d.end, d.show, d.launcher};
  DashStep step;
  bool open = false;
  std::uint32_t port = 0, tabs = 0;
  std::uint64_t last_list = 0;
  DashLook look;
  while (step.end == DashEnd::None) {
    const DWORD r = WaitForMultipleObjects(d.launcher != nullptr ? 3 : 2, waits, FALSE, port != 0 ? kLookMs : kFirstLookMs);
    look.asked = r == WAIT_OBJECT_0;
    look.show = r == WAIT_OBJECT_0 + 1;
    look.closed = r == WAIT_OBJECT_0 + 2;
    look.now = mono_ms();
    look.state = static_cast<og::State>(host.state.load(std::memory_order_acquire));
    look.port = host.port.load(std::memory_order_acquire);
    look.tabs = host.tabs.load(std::memory_order_acquire);
    if (look.now - last_list >= kLookMs) {  // the list of processes, once a second
      last_list = look.now;
      look.game = game_process(d) != 0;
    }
    if (!open && look.state == og::State::Open) {
      open = true;
      say("eldennet state=open");
    }
    if (look.port != port || look.tabs != tabs) {
      port = look.port;
      tabs = look.tabs;
      say("served port=%u tabs=%u", port, tabs);
    }
    step = life.step(look);
    if (step.browser) open_browser(d, port);
  }
  const auto why = static_cast<og::Why>(host.why.load(std::memory_order_acquire));
  const std::string_view word = og::to_string(why);
  say("end why=%s eldennet=%.*s", to_string(step.end), static_cast<int>(word.size()), word.data());
  // EldenNet writes what is changed and closes its files, and GraceUI stops with it; then the process ends with both
  // DLLs in it, as neither is made to be unloaded.
  const std::uint64_t t0 = mono_ms();
  host.stop.store(1, std::memory_order_release);
  const auto done = [&] {
    const auto s = static_cast<og::State>(host.state.load(std::memory_order_acquire));
    return s == og::State::Stopped || s == og::State::Failed;
  };
  while (!done() && mono_ms() - t0 < kDashStopMs) Sleep(10);
  say("stopped ok=%d ms=%llu", done() ? 1 : 0, static_cast<unsigned long long>(mono_ms() - t0));
  const auto text = dash_text(step.end, why);
  if (text) say_text(d, *text);
  return text ? kCannot : kDone;
}

int run_dash() {
  // Beside the game lie other mods' libraries under Windows' own names: this program takes Windows' from its folder alone
  // (with /DEPENDENTLOADFLAG for those it is linked to; CMakeLists.txt).
  SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
  name_lines("DASHBOARD", "dashboard-program");
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  std::vector<std::string> args;
  for (int i = 1; argv != nullptr && i < argc; ++i) args.push_back(narrow(argv[i]));
  if (argv != nullptr) LocalFree(argv);
  open_output(false);
  const auto options = parse_dash_options(args);
  if (!options) {
    say("usage error=1");
    return kUsage;
  }
  Dash d;
  d.o = *options;
  set_dialogs(!d.o.no_dialogs, false);
  auto paths = find_paths(d.o.appdata);
  if (!paths) {
    say("start error=\"no AppData folder\"");
    return kCannot;
  }
  d.p = std::move(*paths);
  // eldennet.dll looks for the same folder by itself (the launcher's --appdata reaches it the same way).
  if (d.o.appdata) SetEnvironmentVariableW(L"ELDENNET_APPDATA", d.p.appdata.c_str());
  if (!d.o.game && !d.o.steam && !in_its_place(d.p, d.game)) return kCannot;
  open_log(d.p.logs);
  const Handle launcher(d.o.launcher != 0 ? OpenProcess(SYNCHRONIZE, FALSE, d.o.launcher) : nullptr);
  d.launcher = launcher.h;
  say("begin version=%s launcher=%d", EN_LAUNCHER_VERSION, d.launcher != nullptr ? 1 : 0);
  d.cfg = load_config(d.p);
  d.exe_name = game_exe_name(d.o.game, d.cfg, d.game);
  (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);  // the shell's, for the browser

  // The events before the mutex: whoever finds the mutex held finds them too.
  const Handle show(CreateEventW(nullptr, FALSE, FALSE, kDashShowEvent));
  const Handle end(CreateEventW(nullptr, TRUE, FALSE, kDashEndEvent));
  const Handle one(CreateMutexW(nullptr, FALSE, kDashMutex));
  if (show.h == nullptr || end.h == nullptr || one.h == nullptr) {
    say("start error=\"no mutex\"");
    return kCannot;
  }
  d.show = show.h;
  d.end = end.h;
  const bool another = WaitForSingleObject(one.h, 0) == WAIT_TIMEOUT;  // else it is held until this process ends

  const std::uint64_t t0 = mono_ms();
  DashFound found = look_around(d, another);
  DashFirst first = first_step(found);
  while (first == DashFirst::NotYet && mono_ms() - t0 < kDashPortMs) {
    if (WaitForSingleObject(end.h, 500) == WAIT_OBJECT_0) return kDone;
    found = look_around(d, another);
    first = first_step(found);
  }
  say("first step=%s game=%d eldennet=%d port=%u", to_string(first), found.game ? 1 : 0, found.eldennet ? 1 : 0,
      found.port);
  switch (first) {
    case DashFirst::Other:
      SetEvent(show.h);
      return kDone;
    case DashFirst::InGame:
      open_browser(d, found.port);
      return kDone;
    case DashFirst::NotYet:
    case DashFirst::Without:
    case DashFirst::Alone:
      if (const auto text = dash_text(first)) say_text(d, *text);
      return kCannot;
    case DashFirst::Serve:
      break;
  }
  if (const auto failed = load_all(d)) return *failed;
  return serve(d);
}

}  // namespace
}  // namespace en::launcher::win

// R3, as in the launcher. The process is ended at once at the end, with both DLLs in it: neither is made to be unloaded.
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  const int code = en::proto::ffi_guard(en::proto::Component::Launcher, 3, [] {
    const int c = en::launcher::win::run_dash();
    en::launcher::win::say("finish exit=%d", c);
    en::launcher::win::close_output();
    return c;
  });
  TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));
  return code;
}
