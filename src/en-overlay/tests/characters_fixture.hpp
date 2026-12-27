#pragma once
// The Characters pages' invented facts for the fixture states (PAGES §5; tests/pages/<state>/topics.json): two invented
// characters, one with the player's own layer, and in the world two people met whom EldenNet has no profile for. No game text: every name and line is ours, written for the tests.
#include <string>
#include <string_view>
#include <vector>

#include "en/overlay/characters.hpp"
#include "en/proto/calls.hpp"

namespace en::overlay::test {

inline ProfileRow ferryman() {
  ProfileRow r;
  r.key = "persona.ferryman";
  r.name = "Old Bram";
  r.role = "a ferryman on the grey river";
  r.models = {50};  // devkit_fixture.hpp's
  r.summary = "A stooped man in an oilskin coat who poles a flat boat across the river for a coin.";
  r.subjects = {"the river's moods", "coins and what they buy", "the weather over the water"};
  r.register_id = "colloquial";
  r.reply_words_max = 30;
  r.news = "plain";
  return r;
}

inline ProfileRow weaver() {
  ProfileRow r;
  r.key = "persona.weaver";
  r.name = "Ysolde";
  r.also = {"Isaura", "the weaver"};
  r.role = "a weaver of fishing nets";
  r.models = {61, 62};
  r.summary = "A quick-handed woman mending nets on a jetty, who looks up only when a stranger stops.";
  r.subjects = {"knots and the hands that tie them", "the catch this season"};
  r.register_id = "formal";
  r.reply_words_max = 40;
  r.layer = true;
  r.rev = 3;
  r.fields = {{"instructions", "Counts under her breath while she works, and loses count when someone interrupts."},
              {"subjects", {"knots and the hands that tie them", "old songs of the jetty"}}};
  r.warnings = 1;
  return r;
}

// An invented kind of fighter, as types_fixture.hpp names it; in the world, with the player's own notes on it.
inline ProfileRow river_warden() {
  ProfileRow r;
  r.card = true;
  r.key = "card.river_warden";
  r.name = "River warden";
  r.subjects = {"the cold off the water", "boats that never came back"};
  r.register_id = "colloquial";
  r.bark_words_max = 10;
  return r;
}

// A character of the player's own, for somebody met whom EldenNet has no profile for, met since at another place; and
// somebody met of whom nothing is written yet.
inline ProfileRow reed_cutter() {
  ProfileRow r;
  r.own = true;
  r.key = "mine.p70100";
  r.name = "Reed Cutter";
  r.layer = r.again = true;
  r.rev = 2;
  r.fields = {{"identity", "You cut reeds by the lake, as your mother did, and sell them for thatch."},
              {"summary", "A woman knee-deep in the shallows, with a curved knife and a bundle of reeds."},
              {"brief", "the reed-cutter"},
              {"pronouns", "she"},
              {"knows", {"The lake was a field once.", "Reeds cut at dusk last longest."}},
              {"later", {{{"text", "No carts come from the mill any more."}, {"choice", "mill_burned"}}}},
              {"subjects", {"the price of thatch"}}};
  r.turns = {{"mill_burned", "the burning of the old mill"}, {"bridge_lost", "the loss of the stone bridge"}};
  r.summary = r.fields["summary"].get<std::string>();
  r.subjects = {"the price of thatch"};
  r.register_id = "";
  return r;
}

inline ProfileRow net_mender() {
  ProfileRow r;
  r.own = true;
  r.key = "mine.p70200";
  r.name = "Tollhouse Maud";
  r.register_id = "";
  return r;
}

// Whom the memory pages' fixture has met on both its journeys (memory_fixture.hpp), by the name the game shows: so the
// world has somebody with a profile of EldenNet's and a word on how they are. The ferry's warden there has no row here.
inline ProfileRow lamplighter() {
  ProfileRow r;
  r.key = "persona.lantern_keeper";
  r.name = "Oswin the Lamplighter";
  r.role = "Lights the lamps along the causeway";
  r.summary = "A thin man with oil on his sleeves, who looks at the light before he looks at you.";
  r.subjects = {"the lamps and their oil"};
  r.register_id = "plain";
  r.reply_words_max = 35;
  return r;
}

// The facts each fixture state points at: none before the content loads (starting); the two characters otherwise, the
// weaver's layer saved over an older shipped profile in the world, where AI is paused, so a draft waits.
// The Tarnished's own bio, the list's first row: in the world's states alone, so that the title's draw a profile of
// EldenNet's as the page opens.
inline ProfileRow the_tarnished() {
  ProfileRow r;
  r.tarnished = true;
  r.key = "tarnished";
  r.name = "You, the Tarnished";
  r.layer = true;
  r.rev = 1;
  r.fields = {{"summary", "A wanderer who talks little and pays in full."}};
  return r;
}

inline const CharacterFacts* characters_fixture(std::string_view state) {
  static const CharacterFacts title = [] {
    CharacterFacts f;
    f.revision = 1;
    f.rows = {ferryman(), weaver()};
    f.cards = {river_warden()};
    f.draft_provider = "cloud-one";
    return f;
  }();
  static const CharacterFacts world = [] {
    CharacterFacts f = title;
    f.revision = 2;
    f.rows[1].updated = true;
    f.rows = {the_tarnished(), f.rows[0], reed_cutter(), net_mender(), f.rows[1]};  // then by name
    f.rows.push_back(lamplighter());  // last, so that the others keep their places
    f.cards[0].layer = true;
    f.cards[0].rev = 2;
    f.cards[0].fields = {{"instructions", "Speaks low, as though the river might carry it."}, {"bark_words_max", 7}};
    f.draft_blocked = std::string(en::proto::kAiPausedDraft);  // the world's AI is paused (calls_fixture.hpp)
    return f;
  }();
  if (state == "starting") return nullptr;
  if (state == "world" || state == "multiplayer") return &world;
  return &title;
}

// Every topic of the Characters pages the fixtures hold, for a state's facts: the list, then each row's two members.
inline std::vector<std::string> characters_topics(const CharacterFacts* f) {
  std::vector<std::string> out = {std::string(kNamedList)};
  if (f == nullptr) return out;
  for (const ProfileRow& r : f->rows) {
    out.push_back(std::string(kNamedFamily) + "/" + r.key);
    out.push_back(std::string(kProfilesFamily) + "/" + r.key);
  }
  return out;
}

}  // namespace en::overlay::test
