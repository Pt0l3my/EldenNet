// Tools › Devkit's words (devkit.hpp).
#include "en/overlay/devkit.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>

namespace en::overlay {
namespace {

using nlohmann::json;
using State = DevkitFacts::State;
using Why = DevkitFacts::Why;

// What went wrong with a kind of file, and what the player can do about it.
std::string_view fault_words(DevkitFault f) noexcept {
  switch (f) {
    case DevkitFault::None: return "";
    case DevkitFault::NotFound: return "Not found in your copy of the game.";
    case DevkitFault::Busy: return "Another program is using the file. Close it, then check again.";
    case DevkitFault::Io: return "Windows could not read the file.";
    case DevkitFault::Damaged: return "Damaged. Have Steam verify the game's files, then check again.";
    case DevkitFault::Malformed:
    case DevkitFault::TooLarge:
    case DevkitFault::Unsupported: return "In a form this EldenNet does not know. A newer one may.";
    case DevkitFault::NoKey: return "Its archive could not be opened.";
    case DevkitFault::NoOodle: return "It needs the game's own unpacker, which was not found in the game's folder.";
    case DevkitFault::Stopped:
    case DevkitFault::Failed: return "The devkit failed on it.";
  }
  return "";
}

std::string_view part_words(DevkitPart p) noexcept {
  switch (p) {
    case DevkitPart::Masks: return "How the map grows as you explore";
    case DevkitPart::Tiles: return "The list of map pictures";
    case DevkitPart::Tile: return "A map picture";
    case DevkitPart::Items: return "Item texts";
    case DevkitPart::Menus: return "Menu texts and spoken lines";
    case DevkitPart::Placement: return "Who and what stands on a map";
    case DevkitPart::Model: return "A model";
  }
  return "";
}

json row(std::string_view label, std::string_view state, std::string_view detail) {
  return json{{"label", label}, {"state", state}, {"detail", detail}};
}
std::string_view word_of(bool passed) noexcept { return passed ? "pass" : "fail"; }

json item(std::string_view label, std::string value) { return json{{"label", label}, {"value", std::move(value)}}; }

std::string count_of(std::uint32_t have, std::uint32_t all) {
  return have == all ? "All " + std::to_string(all) + " opened." :
                       std::to_string(have) + " of " + std::to_string(all) + " opened.";
}

bool whole(const DevkitFacts& f) noexcept {
  return f.usable == f.archives && f.oodle == DevkitFault::None &&
         std::all_of(f.parts.begin(), f.parts.end(), [](DevkitFault p) { return p == DevkitFault::None; });
}

std::string stopped_words(const DevkitFacts& f) {
  switch (f.why) {
    case Why::NoProgram:
      return "The devkit's own program, eldennet-devkit.exe, is not beside eldennet.dll. Unpack EldenNet again.";
    case Why::NoStart:
      return "Windows did not start eldennet-devkit.exe, the devkit's own program. Your security software may have "
             "stopped it.";
    case Why::NoGame:
      return f.game == DevkitFault::NotFound || f.game == DevkitFault::None
                 ? "The devkit found no copy of Elden Ring where the launcher starts it."
                 : "The devkit could not open your game. " + std::string(fault_words(f.game));
    case Why::Release: return "eldennet-devkit.exe is of another release than this EldenNet. Unpack EldenNet again.";
    case Why::NoAnswer: return "The devkit did not answer in time, and was stopped. Press Check my game to start it again.";
    case Why::None:
    case Why::Broken:
    case Why::Ended: break;
  }
  return "The devkit has stopped. Press Check my game to start it again.";
}

std::string sentence_of(const DevkitFacts& f, bool agreed) {
  if (!agreed) return "Nothing has been read. Read Safe use below; to go on, turn on I agree to Safe use at the top.";
  switch (f.state) {
    case State::Closed:
    case State::Opening: return "Opening your game's files.";
    case State::Stopped: return stopped_words(f);
    case State::Open: break;
  }
  if (f.checking || !f.checked) return "Checking your game's files.";
  return whole(f) ? "The devkit can read your copy of the game."
                  : "The devkit can read only a part of your copy of the game: see What it can read.";
}

}  // namespace

json devkit_body(const DevkitFacts& f, bool agreed) {
  json out{{"agreed", agreed}, {"sentence", sentence_of(f, agreed)}};
  json checks = json::array(), items = json::array();
  if (agreed && f.state == State::Open) {
    checks.push_back(row("The game's archives", word_of(f.usable == f.archives), count_of(f.usable, f.archives)));
    checks.push_back(row("The game's own unpacker", word_of(f.oodle == DevkitFault::None),
                         f.oodle == DevkitFault::None      ? "Found in the game's folder."
                         : f.oodle == DevkitFault::NoOodle ? "Not found in the game's folder."
                                                           : fault_words(f.oodle)));
    for (std::size_t i = 0; i < kDevkitParts; ++i) {
      const DevkitFault p = f.parts[i];
      checks.push_back(row(part_words(static_cast<DevkitPart>(i)),
                           f.checked ? word_of(p == DevkitFault::None) : std::string_view("wait"),
                           !f.checked                ? "Not read yet."
                           : p == DevkitFault::None ? "Read."
                                                     : fault_words(p)));
    }
    if (f.version) {
      const auto& v = *f.version;
      items.push_back(item("Elden Ring", std::to_string(v[0]) + "." + std::to_string(v[1]) + "." +
                                             std::to_string(v[2]) + "." + std::to_string(v[3])));
    }
    if (f.checked) {
      char text[32];
      std::snprintf(text, sizeof text, "%.1f s", static_cast<double>(f.millis) / 1000.0);
      items.push_back(item("Checked in", text));
    }
    items.push_back(item("Can the devkit change a file?",
                         f.lowered ? "No: it gave up the right to before it read anything."
                                   : "It changes none, but Windows did not let it give up the right to."));
  }
  out["checks"] = std::move(checks);
  out["items"] = std::move(items);
  return out;
}

}  // namespace en::overlay
