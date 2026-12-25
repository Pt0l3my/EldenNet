#pragma once
// eldennet-dashboard.exe, the dashboard with the game closed (O232; proposal 0014 §3 to §5): what a start of it does,
// when the player's browser is opened and when the program ends, with what it then says. Portable and tested on Linux;
// the Windows part (src/dash/main.cpp) looks about once a second and does as step() says.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/offgame.hpp"

namespace en::launcher {

inline constexpr std::uint64_t kDashIdleMs = 600'000;  // with no browser tab on it, since the last one closed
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
};
enum class DashFirst : std::uint8_t {
  Serve,     // nothing in the way: serve the dashboard
  Other,     // the other one opens the browser; this one ends
  InGame,    // the game serves it: open the browser there and end
  NotYet,    // EldenNet is in the game, and its dashboard is not up yet: look again, for kDashPortMs at most
  Without,   // the game runs without EldenNet: say so and end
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
  bool show = false;       // it was started again: the player wants to see it
};
enum class DashEnd : std::uint8_t {
  None,
  Idle,    // no tab for kDashIdleMs
  Game,    // the game starts: the address is its now
  Asked,   // the launcher is about to start it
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
  // `quiet`: the launcher started it after a session because a tab was open; that tab comes back by itself, so no
  // browser is opened. `idle_ms` is for the tests.
  explicit DashLife(std::uint64_t now, bool quiet = false, std::uint64_t idle_ms = kDashIdleMs) noexcept;
  [[nodiscard]] DashStep step(const DashLook& look) noexcept;

 private:
  std::uint64_t start_;
  std::uint64_t idle_ms_;
  std::uint64_t open_ = 0;       // since when EldenNet has been open with no port held; 0 before
  std::uint64_t last_tab_ = 0;   // the last look with a tab, or when the browser was opened
  bool served_ = false;          // the address was GraceUI's at least once
  bool quiet_;
  bool show_ = false;            // asked for before there was an address
  DashEnd end_ = DashEnd::None;  // stays, once said
};

// The dashboard's address, for the browser: loopback alone.
[[nodiscard]] std::string dash_address(std::uint32_t port);

// ---- After a session ----

// Whether the launcher starts the program when the game has ended: a tab was open on the game's dashboard, and the
// session was a player's (no development run).
[[nodiscard]] constexpr bool dash_after(std::uint32_t tabs, bool development) noexcept {
  return tabs != 0 && !development;
}

// ---- What the player reads ----

struct DashText {
  std::string title;
  std::string text;
};
// Nothing for the ends that need no word (idle, the game, asked).
[[nodiscard]] std::optional<DashText> dash_text(DashEnd e, proto::offgame::Why why);
[[nodiscard]] std::optional<DashText> dash_text(DashFirst f);
[[nodiscard]] DashText dash_no_graceui(std::string_view problem);  // graceui_problem()'s words
[[nodiscard]] DashText dash_no_dll();                               // eldennet.dll is missing, or is not ours

// ---- Its command line ----

struct DashOptions {
  bool quiet = false;                  // --after-game: started by the launcher after a session
  bool no_dialogs = false;             // --no-dialogs: lines instead of dialogs (tests)
  bool no_browser = false;             // --no-browser: a line instead of the browser (tests)
  std::uint64_t idle_ms = kDashIdleMs; // --idle-ms N (tests)
  std::optional<std::string> game;     // --game: the executable, or a folder holding it
  std::optional<std::string> steam;    // --steam DIR: Steam's folder (else the registry's)
  std::optional<std::string> dll;      // --dll PATH: eldennet.dll (else the one beside the program)
  std::optional<std::string> appdata;  // --appdata DIR: EldenNet's files in DIR\EldenNet, for development and tests
  std::optional<std::string> roaming;  // --roaming DIR: in place of %APPDATA% for the game's saves and our former files
};
// Nothing for an argument it does not know, or one without its value.
[[nodiscard]] std::optional<DashOptions> parse_dash_options(const std::vector<std::string>& args);

}  // namespace en::launcher
