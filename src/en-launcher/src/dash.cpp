// eldennet-dashboard.exe's life (dash.hpp).
#include "en/launcher/dash.hpp"

#include <charconv>

#include "en/launcher/texts.hpp"

namespace en::launcher {

using proto::offgame::State;
using proto::offgame::Why;

DashFirst first_step(const DashFound& f) noexcept {
  if (f.game) return !f.eldennet ? DashFirst::Without : f.port != 0 ? DashFirst::InGame : DashFirst::NotYet;
  if (!f.launcher) return DashFirst::Alone;
  return f.another ? DashFirst::Other : DashFirst::Serve;
}

const char* to_string(DashFirst f) noexcept {
  switch (f) {
    case DashFirst::Serve: return "serve";
    case DashFirst::Other: return "other";
    case DashFirst::InGame: return "in_game";
    case DashFirst::NotYet: return "not_yet";
    case DashFirst::Without: return "without";
    case DashFirst::Alone: return "alone";
  }
  return "serve";
}

const char* to_string(DashEnd e) noexcept {
  switch (e) {
    case DashEnd::None: return "none";
    case DashEnd::Idle: return "idle";
    case DashEnd::Game: return "game";
    case DashEnd::Asked: return "asked";
    case DashEnd::Closed: return "closed";
    case DashEnd::Failed: return "failed";
    case DashEnd::Silent: return "silent";
    case DashEnd::NoPort: return "no_port";
  }
  return "none";
}

DashLife::DashLife(std::uint64_t now, std::uint64_t idle_ms) noexcept
    : start_(now), idle_ms_(idle_ms), first_ms_(idle_ms == kDashIdleMs ? kDashFirstMs : idle_ms) {}

DashStep DashLife::step(const DashLook& l) noexcept {
  DashStep out;
  const auto end = [&](DashEnd e) {
    out.end = end_ = e;
    return out;
  };
  if (end_ != DashEnd::None) return end(end_);
  // The game first: the address and the characters' files are its.
  if (l.game) return end(DashEnd::Game);
  if (l.asked) return end(DashEnd::Asked);
  if (l.closed) return end(DashEnd::Closed);
  if (l.show) show_ = true;
  switch (l.state) {
    case State::Failed:
    case State::Stopped:  // nobody asked it to
      return end(DashEnd::Failed);
    case State::Starting:
      if (l.now - start_ >= kDashOpenMs) return end(DashEnd::Silent);
      return out;
    case State::Open:
      break;
  }
  if (l.port == 0) {
    if (open_ == 0) open_ = l.now;
    // An address held at least once is tried for again by GraceUI, and a tab waits for it: only the idle rule ends
    // that.
    if (!served_) {
      if (l.now - open_ >= kDashPortMs) return end(DashEnd::NoPort);
      return out;
    }
  } else {
    if (!served_) {
      served_ = true;
      last_tab_ = l.now;
      show_ = true;
    }
    if (show_) {
      show_ = false;
      out.browser = true;
      tab_ = false;
      last_tab_ = l.now;
    }
  }
  if (l.tabs != 0) {
    tab_ = true;
    last_tab_ = l.now;
  }
  if (l.now - last_tab_ >= (tab_ ? idle_ms_ : first_ms_)) return end(DashEnd::Idle);
  return out;
}

std::string dash_address(std::uint32_t port) { return "http://127.0.0.1:" + std::to_string(port) + "/"; }

namespace {
constexpr const char* kTitle = "The dashboard didn't open";
}

std::optional<DashText> dash_text(DashEnd e, Why why) {
  switch (e) {
    case DashEnd::None:
    case DashEnd::Idle:
    case DashEnd::Game:
    case DashEnd::Asked:
    case DashEnd::Closed:
      return std::nullopt;
    case DashEnd::Failed:
      switch (why) {
        case Why::Version:
          return DashText{kTitle, "EldenNet's files are from two different releases. " + std::string(kPutBack)};
        case Why::Anticheat:
          return DashText{kTitle, "An anti-cheat is running, and EldenNet never opens beside one. Close the game that "
                                  "uses it, then open the dashboard again."};
        case Why::Folder:
          return DashText{kTitle, "EldenNet can't write to its own folder, %APPDATA%\\EldenNet. Check that the disk "
                                  "isn't full and that the folder isn't read-only."};
        case Why::GraceUi:
          return DashText{kTitle, "GraceUI, which shows the dashboard, didn't start. " + std::string(kPutBack)};
        case Why::None:
          break;
      }
      [[fallthrough]];
    case DashEnd::Silent:
      return DashText{kTitle, "EldenNet didn't answer. What happened is in dashboard.log, in "
                              "%APPDATA%\\EldenNet\\logs."};
    case DashEnd::NoPort:
      return DashText{kTitle, "Another program uses the dashboard's address. Close that program, or choose another "
                              "address in the game, under GraceUI \xE2\x80\xBA Browser view."};
  }
  return std::nullopt;
}

std::optional<DashText> dash_text(DashFirst f) {
  switch (f) {
    case DashFirst::Without:
      return DashText{"Elden Ring runs without EldenNet",
                      "Close the game first, then open the dashboard. To play with EldenNet, start the game with "
                      "EldenNet.exe."};
    case DashFirst::NotYet:
      return DashText{"The dashboard isn't ready yet",
                      "Elden Ring runs with EldenNet, and its dashboard isn't up yet. Try again in a moment."};
    case DashFirst::Alone:
      return DashText{"The dashboard opens from EldenNet",
                      "Start EldenNet.exe and press Dashboard in its window. While you play, the dashboard is on F5."};
    case DashFirst::Serve:
    case DashFirst::Other:
    case DashFirst::InGame:
      break;
  }
  return std::nullopt;
}

DashText dash_no_graceui(std::string_view problem) {
  return {kTitle, "GraceUI, which shows the dashboard, isn't right: " + std::string(problem) +
                      ". " + std::string(kPutBack)};
}

DashText dash_no_dll() {
  return {kTitle, "eldennet.dll isn't beside this program, or it isn't EldenNet's. " + std::string(kPutBack)};
}

std::optional<DashOptions> parse_dash_options(const std::vector<std::string>& args) {
  DashOptions o;
  const auto number = [](const std::string& v, auto& into) {
    const auto r = std::from_chars(v.data(), v.data() + v.size(), into);
    return r.ec == std::errc{} && r.ptr == v.data() + v.size();
  };
  for (std::size_t i = 0; i < args.size(); ++i) {
    const std::string& a = args[i];
    const auto value = [&]() -> std::optional<std::string> {
      if (i + 1 >= args.size() || args[i + 1].empty()) return std::nullopt;
      return args[++i];
    };
    std::optional<std::string>* into = a == "--game"      ? &o.game
                                       : a == "--steam"   ? &o.steam
                                       : a == "--dll"     ? &o.dll
                                       : a == "--appdata" ? &o.appdata
                                                          : nullptr;
    if (into != nullptr) {
      *into = value();
      if (!*into) return std::nullopt;
    } else if (a == "--alone") {
      o.alone = true;
    } else if (a == "--launcher") {
      const auto v = value();
      if (!v || !number(*v, o.launcher) || o.launcher == 0) return std::nullopt;
    } else if (a == "--no-dialogs") {
      o.no_dialogs = true;
    } else if (a == "--no-browser") {
      o.no_browser = true;
    } else if (a == "--idle-ms") {
      const auto v = value();
      if (!v || !number(*v, o.idle_ms)) return std::nullopt;
    } else {
      return std::nullopt;
    }
  }
  return o;
}

}  // namespace en::launcher
