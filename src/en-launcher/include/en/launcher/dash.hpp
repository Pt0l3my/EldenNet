#pragma once
// eldennet-dashboard.exe, the dashboard with the game closed (O232; proposal 0014 §3 to §5). The launcher's window
// starts it when the player asks for the dashboard, and it never outlives the launcher (the owner, 2026-12-26): what a
// start of it does,
// when the player's browser is opened and when the program ends, with what it then says. Portable and tested on Linux;
// the Windows part (src/dash/main.cpp) looks about once a second and does as step() says.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/offgame.hpp"

namespace en::launcher {

// With no browser tab on it since the last one closed: long enough for a page that is loaded again, and no longer, for
// nothing on the screen says that the program still holds its files (the owner, 2026-12-26).
inline constexpr std::uint64_t kDashIdleMs = 30'000;
inline constexpr std::uint64_t kDashFirstMs = 120'000;  // for the first tab, from the browser's opening
inline constexpr std::uint64_t kDashOpenMs = 60'000;   // EldenNet's longest start
inline constexpr std::uint64_t kDashPortMs = 20'000;   // GraceUI's tries for an address another program holds
inline constexpr std::uint64_t kDashStopMs = 5'000;    // for EldenNet to close its files; the program ends after it anyway
inline constexpr std::uint64_t kDashAskMs = 3'000;     // how long the launcher waits for it before it starts the game

// The program's own mutex, held while it runs, and its events: a second start asks the first to open the browser, and
// the launcher asks it to end before the game starts.
inline constexpr const wchar_t* kDashMutex = L"Local\\EldenNet.Dashboard";
inline constexpr const wchar_t* kDashShowEvent = L"Local\\EldenNet.Dashboard.Show";
inline constexpr const wchar_t* kDashEndEvent = L"Local\\EldenNet.Dashboard.End";

// ---- A start of the program ----

// What stands on the PC as the program starts.
struct DashFound {
  bool another = false;    // another one of it runs
  bool game = false;       // the game runs
  bool eldennet = false;   // EldenNet is in that game (its watch block is there), and has not stopped itself
  std::uint32_t port = 0;  // the port the game's dashboard is served at, 0 while it is not
  bool launcher = false;   // the launcher that started this one runs
};
enum class DashFirst : std::uint8_t {
  Serve,     // nothing in the way: serve the dashboard
  Other,     // the other one opens the browser; this one ends
  InGame,    // the game serves it: open the browser there and end
  NotYet,    // EldenNet is in the game, and its dashboard is not up yet: look again, for kDashPortMs at most
  Without,   // the game runs without EldenNet: say so and end
  Alone,     // started by hand: say where the dashboard is opened, and end
};
[[nodiscard]] DashFirst first_step(const DashFound& f) noexcept;
[[nodiscard]] const char* to_string(DashFirst f) noexcept;

// ---- Its life ----

struct DashLook {
  std::uint64_t now = 0;  // mono ms
  proto::offgame::State state = proto::offgame::State::Starting;
  std::uint32_t port = 0;  // the port GraceUI serves at, 0 while it holds none
  std::uint32_t tabs = 0;  // the browser tabs connected now
  bool game = false;       // the game's process is there
  bool asked = false;      // the launcher asks it to end
  bool closed = false;     // the launcher has closed
  bool show = false;       // it was started again: the player wants to see it
};
enum class DashEnd : std::uint8_t {
  None,
  Idle,    // no tab for kDashIdleMs, or no first one in kDashFirstMs
  Game,    // the game starts: the address is its now
  Asked,   // the launcher is about to start it
  Closed,  // the launcher has closed
  Failed,  // EldenNet will not open (offgame::Why says the reason)
  Silent,  // EldenNet said nothing in kDashOpenMs
  NoPort,  // the address was held for kDashPortMs
};
[[nodiscard]] const char* to_string(DashEnd e) noexcept;
struct DashStep {
  bool browser = false;  // open the player's browser at the address
  DashEnd end = DashEnd::None;
};

class DashLife {
 public:
  // `idle_ms` is for the tests, and then stands for both waits.
  explicit DashLife(std::uint64_t now, std::uint64_t idle_ms = kDashIdleMs) noexcept;
  [[nodiscard]] DashStep step(const DashLook& look) noexcept;

 private:
  std::uint64_t start_;
  std::uint64_t idle_ms_;
  std::uint64_t first_ms_;
  std::uint64_t open_ = 0;       // since when EldenNet has been open with no port held; 0 before
  std::uint64_t last_tab_ = 0;   // the last look with a tab, or when the browser was opened
  bool tab_ = false;             // a tab has come since the browser was last opened
  bool served_ = false;          // the address was GraceUI's at least once
  bool show_ = false;            // asked for before there was an address
  DashEnd end_ = DashEnd::None;  // stays, once said
};

// The dashboard's address, for the browser: loopback alone.
[[nodiscard]] std::string dash_address(std::uint32_t port);

// ---- What the player reads ----

struct DashText {
  std::string title;
  std::string text;
};
// Nothing for the ends that need no word (idle, the game, asked, the launcher closed).
[[nodiscard]] std::optional<DashText> dash_text(DashEnd e, proto::offgame::Why why);
[[nodiscard]] std::optional<DashText> dash_text(DashFirst f);
[[nodiscard]] DashText dash_no_graceui(std::string_view problem);  // graceui_problem()'s words
[[nodiscard]] DashText dash_no_dll();                               // eldennet.dll is missing, or is not ours

// ---- Its command line ----

struct DashOptions {
  std::uint32_t launcher = 0;          // --launcher PID: the launcher's process, which it ends with
  bool alone = false;                  // --alone: without one (tests)
  bool no_dialogs = false;             // --no-dialogs: lines instead of dialogs (tests)
  bool no_browser = false;             // --no-browser: a line instead of the browser (tests)
  std::uint64_t idle_ms = kDashIdleMs; // --idle-ms N (tests)
  std::optional<std::string> game;     // --game: the executable, or a folder holding it
  std::optional<std::string> steam;    // --steam DIR: Steam's folder (else the registry's)
  std::optional<std::string> dll;      // --dll PATH: eldennet.dll (else the one beside the program)
  std::optional<std::string> appdata;  // --appdata DIR: in place of %APPDATA%
};
// Nothing for an argument it does not know, or one without its value.
[[nodiscard]] std::optional<DashOptions> parse_dash_options(const std::vector<std::string>& args);

}  // namespace en::launcher
