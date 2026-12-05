// Proposal 0010 §2.2, the pick: a turn's lines chosen by the talk and by the situation, the situation in the game's
// own ids and the library in subject keys. The fixtures' bridge with subjects laid over it here; invented data
// throughout.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "units_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

const std::string kBridgeFile = "knowledge/lore/things/test_bridge.toml";
const std::string kFolkFile = "knowledge/lore/peoples/tollfolk.toml";
const std::string kBridgeId = "id      = \"lore.things.test_bridge.toll_bridge\"\n";
const std::string kWardensId = "id      = \"lore.peoples.tollfolk.wardens\"\n";

const std::string kPost = "post";
const std::string kBridge = "lore.things.test_bridge.toll_bridge";
const std::string kWatch = "lore.things.test_bridge.toll_bridge#watch";
const std::string kTrade = "lore.peoples.tollfolk.wardens#trade";
const std::string kStranger = "lore.figures.strangers.waiting_stranger";

void after(std::vector<ContentFile>& files, const std::string& path, const std::string& at, const std::string& more) {
  for (ContentFile& f : files) {
    if (f.path != path) continue;
    const auto pos = f.text.find(at);
    REQUIRE_MESSAGE(pos != std::string::npos, at);
    f.text.insert(pos + at.size(), more);
    return;
  }
  FAIL(path);
}

// The stranger is the other keeper's own figure (`about`), so it is about him with no word. The bridge is about him
// too, its region and the castle's fall; its watch about the hills
// beside; the wardens about a road of the world's (a shipped track's id).
UnitsWorld pick_world() {
  return units_world_with([](std::vector<ContentFile>& files) {
    after(files, kBridgeFile, kBridgeId, "subjects = [\"npc:test_stake\", \"region:limgrave\", \"w:castle_fallen\"]\n");
    after(files, kBridgeFile, "  id     = \"watch\"\n", "  subjects = [\"region:stormhill\"]\n");
    after(files, kFolkFile, kWardensId, "subjects = [\"q:tanith\"]\n");
  });
}

struct Moment {
  std::string region;
  std::vector<std::string> nearby;
  std::vector<SituationEvent> events;  // the first prompted the line when `prompted`
  bool prompted = false;
  std::vector<std::string> player;
  std::vector<std::string> shown;
  std::vector<std::string> since;
  std::string cued;
  std::size_t lines = kKnowledgeLinesDefault;
};

SituationEvent event(std::string kind, std::string subject, std::string object = {}) {
  return SituationEvent{std::move(kind), std::move(subject), std::move(object), 0, {}, {}};
}

std::string shape(const std::vector<KnowledgeLine>& lines) {
  std::string out;
  for (const KnowledgeLine& l : lines) {
    if (!out.empty()) out += " ";
    out += l.id;
    if (l.topic) out += "=" + std::to_string(l.score);
  }
  return out;
}

std::string pick(const UnitsWorld& w, const Moment& m, const std::string& state = "fresh") {
  const FlagState fs = units_state(w, state);
  TurnSituation now;
  now.region = m.region;
  now.nearby = m.nearby;
  for (std::size_t i = 0; i < m.events.size(); ++i) {
    if (i == 0 && m.prompted) {
      now.prompt = m.events[i];
    } else {
      now.recent.push_back(m.events[i]);
    }
  }
  TurnTalk talk;
  talk.situation = &now;
  talk.player = m.player;
  talk.shown_last = m.shown;
  talk.since = m.since;
  talk.cued = m.cued;
  talk.lines = m.lines;
  return shape(w.knowledge.knowledge_lines(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs), talk));
}

}  // namespace

TEST_CASE("0010: the situation chooses among the open lines by what each is about") {
  const UnitsWorld w = pick_world();
  struct Row {
    std::string name;
    Moment moment;
    std::string want;
  };
  const std::string died = "PersonaDied";
  const auto at = [](std::string region, std::vector<std::string> nearby = {}, std::vector<SituationEvent> events = {},
                     bool prompted = false) {
    Moment m;
    m.region = std::move(region);
    m.nearby = std::move(nearby);
    m.events = std::move(events);
    m.prompted = prompted;
    return m;
  };
  const std::vector<Row> rows = {
      {"an empty situation", at(""), kPost},
      // The region alone is under the floor: it orders, and chooses nothing.
      {"the region alone", at("limgrave"), kPost},
      {"a named one near", at("", {"test_stake"}),
       kPost + " " + kBridge + "=2 " + kWatch + "=2 " + kStranger + "=2"},
      {"near, and in its region", at("limgrave", {"test_stake"}),
       kPost + " " + kBridge + "=3 " + kWatch + "=3 " + kStranger + "=2"},
      {"a part's own key", at("stormhill", {"test_stake"}),
       kPost + " " + kWatch + "=3 " + kBridge + "=2 " + kStranger + "=2"},
      {"an event lately perceived", at("", {}, {event(died, "persona:test_stake")}),
       kPost + " " + kBridge + "=2 " + kWatch + "=2 " + kStranger + "=2"},
      {"as its object", at("", {}, {event("PersonaHurt", "player", "persona:test_stake")}),
       kPost + " " + kBridge + "=2 " + kWatch + "=2 " + kStranger + "=2"},
      // The event that prompted the line: 4, and beside those lines the wardens, whose `see` names the bridge.
      {"the prompting event", at("", {}, {event(died, "persona:test_stake")}, true),
       kPost + " " + kBridge + "=4 " + kWatch + "=4 " + kStranger + "=4 " + kTrade + "=2"},
      // One key counts once, at the most any source gives it: near (2) and the prompting event (4) are 4.
      {"one key from two sources", at("", {"test_stake"}, {event(died, "persona:test_stake")}, true),
       kPost + " " + kBridge + "=4 " + kWatch + "=4 " + kStranger + "=4 " + kTrade + "=2"},
      // The speaker, the Tarnished, a card and one with no profile are no line's subject.
      {"the speaker itself", at("", {"test_tollwarden"}, {event(died, "persona:test_tollwarden", "player")}, true), kPost},
      {"no profile", at("", {}, {event(died, "card:12/0", "mute")}, true), kPost},
      {"someone the library does not name", at("", {"test_nobody"}), kPost},
  };
  for (const Row& r : rows) {
    CAPTURE(r.name);
    CHECK(pick(w, r.moment) == r.want);
  }
}

TEST_CASE("0010: an affair newly learned brings what is about it") {
  const UnitsWorld w = pick_world();
  Moment m;
  m.since = {"w:castle_fallen"};
  CHECK(pick(w, m) == kPost + " " + kBridge + "=3 " + kWatch + "=3");
  // The cue's item counts as one newly learned; a step of a road counts as its road.
  Moment cued;
  cued.cued = "w:castle_fallen";
  CHECK(pick(w, cued) == kPost + " " + kBridge + "=3 " + kWatch + "=3");
  Moment road;
  road.since = {"q:tanith.hosting"};
  CHECK(pick(w, road) == kPost + " " + kTrade + "=3");
  Moment other;
  other.since = {"w:star_fallen"};
  CHECK(pick(w, other) == kPost);
}

TEST_CASE("0010: the talk and the situation add up, and the turn's lines bound the pick") {
  const UnitsWorld w = pick_world();
  // `stranger` in the newest line (4), and about the one near (2); the bridge's lines by the one near (2), in their
  // region (1).
  Moment m;
  m.region = "limgrave";
  m.nearby = {"test_stake"};
  m.player = {"And the stranger?"};
  CHECK(pick(w, m) == kPost + " " + kStranger + "=6 " + kBridge + "=3 " + kWatch + "=3");
  // The talk on the bridge's own topic: 4 and 3, so the wardens come beside it.
  m.player = {"What of the bridge?"};
  CHECK(pick(w, m) == kPost + " " + kBridge + "=7 " + kWatch + "=7 " + kTrade + "=2 " + kStranger + "=2");
  m.lines = 3;
  CHECK(pick(w, m) == kPost + " " + kBridge + "=7 " + kWatch + "=7");
  m.lines = 1;
  CHECK(pick(w, m) == kPost);
}

TEST_CASE("0010: a line shown last turn leads its equals, and stays for nothing else") {
  const UnitsWorld w = pick_world();
  Moment m;
  m.nearby = {"test_stake"};
  m.shown = {kWatch, kStranger};
  CHECK(pick(w, m) == kPost + " " + kWatch + "=3 " + kStranger + "=3 " + kBridge + "=2");
  // In its region and shown last turn: 1 for the place, and the point for being shown is no part of the floor.
  Moment stays;
  stays.region = "limgrave";
  stays.shown = {kBridge, kWatch};
  CHECK(pick(w, stays) == kPost);
}

TEST_CASE("0010: the pick opens nothing") {
  const UnitsWorld w = pick_world();
  const FlagState fs = units_state(w, "fresh");
  const std::size_t warden = units_subject(w, "test_tollwarden");
  const std::vector<OpenUnit> open = w.knowledge.open_units(warden, fs, w.knowledge.derive(fs));
  TurnSituation now;
  now.region = "limgrave";
  now.nearby = {"test_stake"};
  now.prompt = event("PersonaDied", "persona:test_stake");
  const std::vector<std::string> since = {"w:castle_fallen", "q:tanith.hosting"};
  const std::vector<std::string> said = {"The bridge, the toll, the stranger, the ford, the castle: tell me all of it."};
  TurnTalk talk;
  talk.situation = &now;
  talk.since = since;
  talk.player = said;
  talk.lines = 16;
  for (const KnowledgeLine& l : w.knowledge.knowledge_lines(warden, fs, w.knowledge.derive(fs), talk)) {
    CAPTURE(l.id);
    const bool is_open = std::any_of(open.begin(), open.end(), [&](const OpenUnit& u) { return u.id == l.id && u.text == l.text; });
    CHECK(is_open);
  }
}
