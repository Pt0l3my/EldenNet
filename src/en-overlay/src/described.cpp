// What a build's own pages leave out or say otherwise (space.hpp's described()).
#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "en/overlay/space.hpp"

namespace en::overlay {

namespace {

using nlohmann::json;

constexpr const char* kTalks = "features.game_talks";
constexpr const char* kTurns = "features.turns";
constexpr const char* kAnswers = "features.game_answers";
constexpr const char* kBuys = "features.buy_here";
constexpr const char* kTries =
    "This build only tries it. When you talk to someone with the game's own key, EldenNet asks how they would say their "
    "lines in their own words, and notes in its log how long that took. You see and hear the game's talk as ever. The "
    "words of those lines go to the AI model you use for dialogue. Takes effect at once.";

// What the page Acts says where nothing said can choose in the game: the pages as written have the other case.
constexpr const char* kOnlyTalk =
    "People only talk. EldenNet reads the game and changes nothing in it by itself, so nothing you say can cost you an "
    "item, a quest or a character.";

// The page Acts with that sentence in its section "now".
void only_talk(json& pages) {
  for (json& page : pages) {
    if (page.value("id", "") != "behaviour.acts") continue;
    for (json& section : page["sections"]) {
      if (section.value("id", "") == "now") section["blocks"][0]["props"]["text"] = kOnlyTalk;
    }
  }
}

// Takes the setting's row out of a section's blocks, and says whether that left the section with nothing in it.
bool empties(json& section, const char* key) {
  if (!section.contains("blocks")) return false;
  json& blocks = section["blocks"];
  bool taken = false;
  for (std::size_t b = blocks.size(); b-- > 0;) {
    if (blocks[b].value("kind", "") != "settings") continue;
    json& keys = blocks[b]["keys"];
    for (std::size_t i = keys.size(); i-- > 0;) {
      if (keys[i] == key) keys.erase(i), taken = true;
    }
    if (keys.empty()) blocks.erase(b);
  }
  return taken && blocks.empty();
}

// Every list of sections under `at` without the setting's row, and without a section that held nothing else.
void leave_out(json& at, const char* key) {
  if (!at.is_structured()) return;
  for (json& held : at) leave_out(held, key);
  if (!at.is_object() || !at.contains("sections")) return;
  json& sections = at["sections"];
  for (std::size_t i = sections.size(); i-- > 0;) {
    if (empties(sections[i], key)) sections.erase(i);
  }
}

}  // namespace

Described described(bool closed, const Does& does) {
  Described out{std::string(closed ? off_game_pages() : space_pages()), std::string(settings_description())};
  std::vector<const char*> gone;
  if (does.talk == GameTalk::None) gone.push_back(kTalks);
  if (!does.turns) gone.push_back(kTurns);
  if (!does.answers) gone.push_back(kAnswers);
  if (!does.buys) gone.push_back(kBuys);
  if (gone.empty() && does.talk == GameTalk::Speaks) return out;
  json settings = json::parse(out.settings);
  json& rows = settings["settings"];
  for (std::size_t i = rows.size(); i-- > 0;) {
    const std::string key = rows[i].value("key", "");
    if (std::ranges::find(gone, key) != gone.end()) {
      rows.erase(i);
    } else if (key == kTalks && does.talk == GameTalk::Tries) {
      rows[i]["help"] = kTries;
    }
  }
  out.settings = settings.dump();
  if (!gone.empty()) {
    json pages = json::parse(out.pages);
    for (const char* key : gone) leave_out(pages["pages"], key);
    if (!does.answers) only_talk(pages["pages"]);
    out.pages = pages.dump();
  }
  return out;
}

}  // namespace en::overlay
