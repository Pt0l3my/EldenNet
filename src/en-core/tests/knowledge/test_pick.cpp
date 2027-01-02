// Proposal 0010 §2.2, the pick: a turn's lines chosen by the talk and by the situation, the situation in the game's
// own ids and the library in subject keys. The fixtures' bridge with subjects laid over it here; invented data
// throughout.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <toml.hpp>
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

const std::string kBarsFile = "knowledge/bosses.toml";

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
// too, its region, the castle's fall and the castle's lord; its watch about the hills beside; the wardens about a road
// of the world's (a shipped track's id). One boss bar's name is known (an invented id).
constexpr std::int32_t kLordBar = 904100;
UnitsWorld pick_world() {
  return units_world_with([](std::vector<ContentFile>& files) {
    after(files, kBridgeFile, kBridgeId,
          "subjects = [\"npc:test_stake\", \"region:limgrave\", \"w:castle_fallen\", \"boss:godrick\"]\n");
    after(files, kBarsFile, "schema = 1\n", "[[bar]]\nname_id = 904100\nboss    = \"godrick\"\n");
    after(files, kBridgeFile, "  id     = \"watch\"\n", "  subjects = [\"region:stormhill\"]\n");
    after(files, kFolkFile, kWardensId, "subjects = [\"q:manor\"]\n");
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
  std::string reply;  // the speaker's own last line
};

SituationEvent event(std::string kind, std::string subject, std::string object = {}) {
  return SituationEvent{std::move(kind), std::move(subject), std::move(object), 0, {}, {}};
}

SituationEvent fight(std::string kind, std::vector<std::int32_t> bars) {
  return SituationEvent{std::move(kind), "player", {}, 0, std::move(bars), kind == "BossFightEnded" ? "Victory" : ""};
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

// The moment as the engine hands it over, for `use(fs, talk)`.
template <typename Use>
auto with_talk(const UnitsWorld& w, const Moment& m, const std::string& state, Use&& use) {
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
  talk.npc_last = m.reply;
  talk.shown_last = m.shown;
  talk.since = m.since;
  talk.cued = m.cued;
  talk.lines = m.lines;
  return use(fs, talk);
}

std::string pick(const UnitsWorld& w, const Moment& m, const std::string& state = "fresh") {
  return with_talk(w, m, state, [&](const FlagState& fs, const TurnTalk& talk) {
    return shape(w.knowledge.knowledge_lines(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs), talk));
  });
}

std::vector<std::string> keys(const UnitsWorld& w, const Moment& m, const std::string& state = "fresh") {
  return with_talk(w, m, state, [&](const FlagState& fs, const TurnTalk& talk) {
    return w.knowledge.turn_keys(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs), talk);
  });
}

// Those of them that the talk itself is about.
std::vector<std::string> spoken(const UnitsWorld& w, const Moment& m, const std::string& state = "fresh") {
  return with_talk(w, m, state, [&](const FlagState& fs, const TurnTalk& talk) {
    std::vector<std::string> out;
    (void)w.knowledge.turn_keys(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs), talk, {}, {}, &out);
    return out;
  });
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
      // A fight's boss, by the name its bar showed: lately 2, as the event that prompted the line 4 (and so the
      // wardens beside); a bar no row of the table names is no one.
      {"a boss fought lately", at("", {}, {fight("BossFightEnded", {kLordBar})}), kPost + " " + kBridge + "=2 " + kWatch + "=2"},
      {"a boss, in the prompting event", at("", {}, {fight("BossFightStarted", {kLordBar})}, true),
       kPost + " " + kBridge + "=4 " + kWatch + "=4 " + kTrade + "=2"},
      {"a bar the table does not name", at("", {}, {fight("BossFightEnded", {7})}, true), kPost},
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
  road.since = {"q:manor.hosting"};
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

TEST_CASE("0010: among equals, the line that holds more of the question's own words goes first") {
  const UnitsWorld w = pick_world();
  // All three are about the one near (2). The castle stands in the watch's text and in the stranger's, in no topic of
  // theirs; the stranger's segment has a lower priority, which goes before.
  Moment m;
  m.nearby = {"test_stake"};
  m.player = {"Whom does the castle send?"};
  CHECK(pick(w, m) == kPost + " " + kWatch + "=2 " + kBridge + "=2 " + kStranger + "=2");
  // It chooses nothing by itself, and gives no point.
  m.nearby.clear();
  CHECK(pick(w, m) == kPost);
  // The words any question has say nothing: by id, as before.
  m.nearby = {"test_stake"};
  m.player = {"What would you know about this?"};
  CHECK(pick(w, m) == kPost + " " + kBridge + "=2 " + kWatch + "=2 " + kStranger + "=2");
  // An older line's words don't count: the newest asks.
  m.player = {"Whom does the castle send?", "What would you know about this?"};
  CHECK(pick(w, m) == kPost + " " + kBridge + "=2 " + kWatch + "=2 " + kStranger + "=2");
}

TEST_CASE("0010: the place orders the lines that merely stand beside one, after the question's own words") {
  const UnitsWorld w = pick_world();
  // The wardens are asked of, and the bridge's two lines stand beside them; the watch alone is about these hills.
  Moment m;
  m.region = "stormhill";
  m.player = {"What of the wardens?"};
  CHECK(pick(w, m) == kPost + " " + kTrade + "=4 " + kWatch + "=2 " + kBridge + "=2");
  // The crossroads stand in the bridge's own text: it answers better, and the hills don't put the watch before it.
  m.player = {"Are the wardens at the crossroads?"};
  CHECK(pick(w, m) == kPost + " " + kTrade + "=4 " + kBridge + "=2 " + kWatch + "=2");
}

TEST_CASE("0010: what only stands around fills a turn up to six lines; the rest of the room is the talk's") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    std::string links;
    for (int i = 0; i < 8; ++i) {
      const std::string id = "lore.things.test_bridge.yard_" + std::to_string(i);
      links += (i == 0 ? "\"" : ", \"") + id + "\"";
      for (ContentFile& f : files) {
        if (f.path != kBridgeFile) continue;
        f.text += "\n[[entry]]\nid = \"" + id + "\"\nwhen = [\"true\"]\nspoiler = 0\ntopics = [\"yard\", \"mews\"]\n" +
                  "subjects = [\"npc:test_stake\"]\nsrc = [\"lore-note:test.bridge\"]\ndrafted = \"hand\"\n" +
                  "review = \"fixture\"\ntext = \"The yard has a post, number " + std::to_string(i) +
                  (i == 7 ? ", by the kennel.\"\n" : ".\"\n");
      }
    }
    for (ContentFile& f : files) {
      if (f.path != "knowledge/npcs/test_tollwarden.toml") continue;
      f.text += "\n[[segment]]\nid = \"yard\"\nwhen = [\"true\"]\ncertainty = \"fact\"\nlink = [" + links + "]\n";
    }
  });
  const auto count = [&](const Moment& m) {
    const std::string got = pick(w, m);
    return static_cast<std::size_t>(std::count(got.begin(), got.end(), ' ')) + 1;
  };
  Moment m;
  m.nearby = {"test_stake"};  // the one all eight are about stands near, and nobody speaks of the yard
  CHECK(count(m) == kPickFill);
  m.lines = 4;
  CHECK(count(m) == 4);
  m.lines = kKnowledgeLinesDefault;
  m.player = {"What of the yard?"};
  CHECK(count(m) == 9);  // the eight and the standing one, and nothing that only stands around beside them
  // Asked who is there, what stands around is the answer, and the whole room is its.
  m.player = {"Who else lives here?"};
  CHECK(count(m) == kKnowledgeLinesDefault);
  // One that holds the question's own word stays, and the others still stop at six.
  m.player = {"Was there ever a kennel?"};
  const std::string kennel = pick(w, m);
  CHECK(kennel.find("yard_7") != std::string::npos);
  CHECK(count(m) == kPickFill);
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
  const std::vector<std::string> since = {"w:castle_fallen", "q:manor.hosting"};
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

TEST_CASE("0010: a text that stands in for a library line is about what that line is about") {
  const UnitsWorld w = pick_world();
  // With the news, the keeper's own view stands in the watch's place, and the one near picks it as he picked the watch.
  Moment m;
  m.nearby = {"test_stake"};
  const std::string got = pick(w, m, "after_godrick");
  CHECK(got.find("watch_view=2") != std::string::npos);
  CHECK(got.find(kWatch) == std::string::npos);
  CHECK(w.knowledge.context_keys("test_tollwarden", "u:watch_view") == w.knowledge.context_keys("test_tollwarden", "u:" + kWatch));
}

TEST_CASE("O202: a turn's keys are the situation's, then what the talk touched is about") {
  const UnitsWorld w = pick_world();
  using Keys = std::vector<std::string>;
  CHECK(keys(w, Moment{}).empty());
  // Those near and the place; then the bridge's lines, which the talk names: the entry, its keys, its part's.
  Moment m;
  m.region = "limgrave";
  m.nearby = {"test_stake"};
  CHECK(keys(w, m) == Keys{"npc:test_stake", "region:limgrave"});
  m.player = {"What of the bridge?"};
  CHECK(keys(w, m) == Keys{"npc:test_stake", "region:limgrave", kBridge, "w:castle_fallen", "boss:godrick", "region:stormhill"});
  // The turn's room bounds the lines, never the keys: the talk was about the bridge whether or not it was shown.
  m.lines = 1;
  CHECK(keys(w, m).size() == 6);
  // The event that prompted the line, an event lately perceived, a fight's boss; a road's step as its road.
  Moment e;
  e.events = {event("PersonaDied", "persona:test_stake", "player"), fight("BossFightEnded", {kLordBar, 7})};
  e.prompted = true;
  e.since = {"q:manor.hosting", "w:star_fallen"};
  CHECK(keys(w, e) == Keys{"npc:test_stake", "boss:godrick", "q:manor", "w:star_fallen"});
  // The speaker and the Tarnished are no key.
  Moment own;
  own.nearby = {"test_tollwarden"};
  own.events = {event("PersonaHurt", "player", "persona:test_tollwarden")};
  CHECK(keys(w, own).empty());
  // A line beside the one the talk names is shown, and is no key: the talk was not about it.
  Moment beside;
  beside.player = {"What of the bridge?"};
  const Keys got = keys(w, beside);
  CHECK(std::find(got.begin(), got.end(), "q:manor") == got.end());
}

TEST_CASE("O283: of a turn's keys, those the talk itself is about: not who stands by, the place or what is new") {
  const UnitsWorld w = pick_world();
  using Keys = std::vector<std::string>;
  Moment m;
  m.region = "limgrave";
  m.nearby = {"test_stake"};
  m.since = {"w:star_fallen"};
  m.events = {event("PersonaDied", "persona:test_stake", "player")};
  CHECK(keys(w, m) == Keys{"npc:test_stake", "region:limgrave", "w:star_fallen"});
  CHECK(spoken(w, m).empty());
  m.player = {"What of the bridge?"};
  // The bridge's own lines are about the one near and the region too: there they are its subjects.
  CHECK(spoken(w, m) ==
        Keys{kBridge, "npc:test_stake", "region:limgrave", "w:castle_fallen", "boss:godrick", "region:stormhill"});
  // The event that prompted the line, and the news it raises by itself.
  m.player.clear();
  m.prompted = true;
  m.cued = "w:star_fallen";
  CHECK(spoken(w, m) == Keys{"npc:test_stake", "w:star_fallen"});
}

TEST_CASE("O202: an event's keys and a shown line's, by the same tables") {
  const UnitsWorld w = pick_world();
  using Keys = std::vector<std::string>;
  const std::vector<std::int32_t> bars = {kLordBar, 7, kLordBar};
  CHECK(w.knowledge.event_keys("test_tollwarden", "persona:test_stake", "player", "limgrave", bars) ==
        Keys{"npc:test_stake", "region:limgrave", "boss:godrick"});
  // Whose memory it is is no key; a card and the Tarnished name no one; no region read, none.
  CHECK(w.knowledge.event_keys("test_tollwarden", "persona:test_tollwarden", "card:12/0", "", {}).empty());
  CHECK(w.knowledge.event_keys("test_stake", "persona:test_tollwarden", "persona:test_stake", "", {}) == Keys{"npc:test_tollwarden"});

  CHECK(w.knowledge.context_keys("test_tollwarden", "u:" + kWatch) ==
        Keys{kBridge, "npc:test_stake", "region:limgrave", "w:castle_fallen", "boss:godrick", "region:stormhill"});
  CHECK(w.knowledge.context_keys("test_tollwarden", "u:" + kTrade) == Keys{"lore.peoples.tollfolk.wardens", "q:manor"});
  CHECK(w.knowledge.context_keys("test_tollwarden", "u:post").empty());  // its own text, standing for nothing
  CHECK(w.knowledge.context_keys("test_tollwarden", "u:lore.things.test_bridge.no_such").empty());
  CHECK(w.knowledge.context_keys("test_tollwarden", "i:w:castle_fallen") == Keys{"w:castle_fallen"});
  CHECK(w.knowledge.context_keys("test_tollwarden", "i:q:manor.hosting") == Keys{"q:manor"});
  CHECK(w.knowledge.context_keys("test_tollwarden", "c:12").empty());
  CHECK(w.knowledge.context_keys("test_tollwarden", "u:").empty());

  CHECK(w.knowledge.boss_of(kLordBar) == "godrick");
  CHECK(w.knowledge.boss_of(7).empty());
}

TEST_CASE("O216: a fight's great foe, by its bars' ids or its boss's, and by region where two share an id") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    after(files, kBarsFile, "schema = 1\n", "[[bar]]\nname_id = 904100\nboss    = \"godrick\"\n");
    for (ContentFile& f : files) {
      if (f.path != kFoesFile) continue;
      const auto row = [](const std::string& key, const std::string& more) {
        return "\n[[foe]]\nkey    = \"" + key + "\"\nground = [\"story\"]\ntitle  = \"A test foe\"\nfaced  = \"It stood there.\"\n" + more;
      };
      f.text = "schema  = 1\ndrafted = \"hand\"\nreview  = \"fixture\"\n" + row("test_lord", "boss = \"godrick\"\n") +
               row("east", "bars = [555]\nregion = \"limgrave\"\n") + row("west", "bars = [555, 556]\nregion = \"liurnia\"\n") +
               row("plain", "bars = [777]\n");
    }
  });
  const auto key = [&](std::vector<std::int32_t> bars, std::string_view region) {
    const KnowledgeFiles::Foe* f = w.knowledge.foe_of(bars, region);
    return f == nullptr ? std::string("-") : f->key;
  };
  CHECK(key({kLordBar}, "") == "test_lord");      // by the boss bosses.toml gives the bar
  CHECK(key({7, kLordBar}, "caelid") == "test_lord");
  CHECK(key({555}, "limgrave") == "east");         // one id, two entries: the fight's region tells them apart
  CHECK(key({555}, "liurnia") == "west");
  CHECK(key({556}, "liurnia") == "west");
  CHECK(key({556}, "caelid") == "-");             // an entry that names a region stands for fights there alone
  CHECK(key({555}, "caelid") == "-");             // neither's region: no great foe, so the second chain
  CHECK(key({777}, "") == "plain");
  CHECK(key({7}, "limgrave") == "-");
  CHECK(key({}, "limgrave") == "-");
}

TEST_CASE("e357: asked of the place itself, the pick reads the words the stage's own `where` has for it") {
  // The one who waits stands with the bridge's watch: their line of it, linked from the library, is about the region.
  // Their line of the road holds two words of the sentence too, and is about no region.
  const auto world = [](const std::string& here, const std::string& at, const std::string& more = "") {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\n" + here;
        if (f.path == "personas/test_stake.toml") {
          const std::string base = "at = \"limgrave\"\n";
          const std::size_t from = f.text.find(base);
          REQUIRE(from != std::string::npos);
          f.text.replace(from, base.size(),
                         "at = \"" + at + "\"\nwhere = \"on the watch among the guards, by the gate of the castle road\"\n" + more);
        }
      }
      after(files, kBridgeFile, "  id     = \"watch\"\n", "  subjects = [\"region:limgrave\"]\n");
    });
  };
  const std::string phrases = "here = [\"this place\", \"where are we\"]\n";
  const auto asked = [](const UnitsWorld& w, std::vector<std::string> player, std::string region = "") {
    Moment m;
    m.region = std::move(region);
    m.player = std::move(player);
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      if (!m.region.empty()) fs.region = m.region;  // as the core has it: one region for both
      return shape(w.knowledge.knowledge_lines(units_subject(w, "test_stake"), fs, w.knowledge.derive(fs), talk));
    });
  };
  const UnitsWorld w = world(phrases, "limgrave");
  REQUIRE(w.knowledge.here().size() == 2);
  CHECK(asked(w, {"What is this place?"}) == kWatch + "=3");  // two words of it, no more than 3, and nothing beside it
  CHECK(asked(w, {"Where are we?"}, "limgrave") == kWatch + "=4");  // and the region the two stand in
  CHECK(asked(w, {"Where are we?"}, "caelid").empty());  // met on other ground (O219's guard): that is not this place
  CHECK(asked(w, {"What a fine day."}).empty());
  CHECK(asked(w, {"What is this place?", "What a fine day."}).empty());  // the newest line alone asks
  // What the line names counts as ever and comes first; a word it names is not counted again for the place.
  CHECK(asked(w, {"What is this place, with its gate?"}) == "road=4 " + kWatch + "=3");
  CHECK(asked(w, {"What is this place, with its watch?"}) == kWatch + "=6");
  // Without the phrases in the file, or standing in another region, nothing comes of it.
  CHECK(asked(world("", "limgrave"), {"What is this place?"}).empty());
  CHECK(asked(world(phrases, "caelid"), {"What is this place?"}).empty());
  // "here" is the ground of the meeting: the Tarnished's region, unknown in this state, and no stage gave another.
  CHECK(asked(world(phrases, "here"), {"What is this place?"}).empty());
  // Met there, its words count; where the stage has a sentence of its own for the region (`where_in`), that one's do.
  CHECK(asked(world(phrases, "here"), {"Where are we?"}, "limgrave") == kWatch + "=4");
  const std::string mill = "where_in = [{ region = \"limgrave\", where = \"in the old mill\" }]\n";
  CHECK(asked(world(phrases, "here", mill), {"Where are we?"}, "limgrave").empty());
  // One who goes along has no place of their own to name: the land's own name finds the line that tells of the land.
  const auto along = [&](const std::string& at, const std::string& more = "", const std::string& words = "") {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\n" + phrases + words;
        if (f.path == "personas/test_stake.toml") {
          const std::string base = "at = \"limgrave\"\n";
          const std::size_t from = f.text.find(base);
          REQUIRE(from != std::string::npos);
          f.text.replace(from, base.size(), "at = \"" + at + "\"\nwhere = \"in a small doll\"\n" + more);
        }
        if (f.path == kBridgeFile) {
          const std::string topics = "  topics = [\"watch\"";
          const std::size_t from = f.text.find(topics);
          REQUIRE(from != std::string::npos);
          f.text.replace(from, topics.size(), "  topics = [\"limgrave\", \"watch\"");
        }
      }
      after(files, kBridgeFile, "  id     = \"watch\"\n", "  subjects = [\"region:limgrave\"]\n");
    });
  };
  CHECK(asked(along("here"), {"What is this place?"}, "limgrave") == kWatch + "=3");  // one word, and the region
  CHECK(asked(along("here"), {"What is this place?"}, "caelid").empty());
  CHECK(asked(along("limgrave"), {"What is this place?"}, "limgrave").empty());  // a place of one's own says it itself
  CHECK(asked(along("here", "hears = \"none\"\n"), {"What is this place?"}, "limgrave").empty());  // shut in a stone
  // Bare words ask of it too, of one who goes along and of nobody else, unless the line says that it means the person.
  const std::string bare = "here_words = [\"here\", \"land\"]\nhere_not = [\"doing here\", \"your land\"]\n";
  const auto said = [&](const std::string& line) {
    return asked(along("here", "", bare), {line}, "limgrave");
  };
  CHECK(said("Is it always so cold here?") == kWatch + "=3");
  CHECK(said("Is this a dangerous land?") == kWatch + "=3");
  CHECK(said("What are you doing here?").empty());
  CHECK(said("What is your land like?").empty());
  CHECK(said("What are you doing here, and what is this place?") == kWatch + "=3");  // a phrase of `here` asks at once
  CHECK(asked(world(phrases + bare, "limgrave"), {"Is it always so cold here?"}, "limgrave").empty());
  // A remark on a new land is about the land though nobody asked, and nothing else said unasked is.
  const auto unasked = [&](bool of_ground) {
    const UnitsWorld g = along("here");
    Moment m;
    m.region = "limgrave";
    return with_talk(g, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      fs.region = m.region;
      TurnTalk t = talk;
      t.of_ground = of_ground;
      return shape(g.knowledge.knowledge_lines(units_subject(g, "test_stake"), fs, g.knowledge.derive(fs), t));
    });
  };
  CHECK(unasked(true) == kWatch + "=3");
  CHECK(unasked(false).empty());
}

TEST_CASE("B106: what a person says of themselves, when the line is put to their own person") {
  const std::string kNpc = "knowledge/npcs/test_tollwarden.toml";
  const auto world = [&](const std::string& words) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      bool there = false;
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\n" + words;
        if (f.path != kNpc) continue;
        there = true;
        const auto about = [](const std::string& id, const std::string& text, int priority) {
          return "\n[[segment]]\nid = \"" + id + "\"\nwhen = [\"true\"]\nmode = \"asked\"\ncertainty = \"fact\"\npriority = " +
                 std::to_string(priority) + "\ntext = \"" + text + "\"\n";
        };
        f.text += about("me_origin", "You were born beside the water.", 50) + about("me_fight", "You carry a pike.", 60);
      }
      REQUIRE(there);
    });
  };
  const auto asked = [](const UnitsWorld& w, const std::string& line, std::size_t lines = kKnowledgeLinesDefault) {
    Moment m;
    if (!line.empty()) m.player = {line};
    m.lines = lines;
    return pick(w, m);
  };
  const UnitsWorld w = world("self_words = [\"born\", \"once\", \"how long\"]\nself_not = [\"at once\", \"how long until\"]\n");
  const std::string about = "me_fight=0 me_origin=0";  // by priority
  CHECK(asked(w, "Where were you born?") == kPost + " " + about);
  CHECK(asked(w, "You've been here how long?") == kPost + " " + about);
  CHECK(asked(w, "Who are you?") == kPost + " " + about);          // nothing named but the person themselves
  CHECK(asked(w, "Who are you") == kPost + " " + about);           // a question without its mark
  CHECK(asked(w, "You were right.") == kPost);                       // nothing named, and nothing asked
  CHECK(asked(w, "You were born here, then.") == kPost + " " + about);  // one of the words, asked or not
  CHECK(asked(w, "What a fine day.") == kPost);                      // not put to them
  CHECK(asked(w, "I was born far away.") == kPost);
  CHECK(asked(w, "") == kPost);                                      // a line of their own, unasked
  // What the line names comes first, and a line that names something and asks nothing of them leaves them out.
  const std::string bridge = asked(w, "Tell me of the bridge.");
  REQUIRE(bridge.size() > kPost.size());
  CHECK(asked(w, "Do you like the bridge?") == bridge);
  // Behind the lines on what it names, and before what merely stands beside them.
  const std::size_t beside = bridge.find(" " + kTrade);
  REQUIRE(beside != std::string::npos);
  const std::string both = bridge.substr(0, beside) + " " + about + bridge.substr(beside);
  CHECK(asked(w, "Were you born near the bridge?") == both);
  // A phrase that means something else is set aside first; another one beside it still asks.
  CHECK(asked(w, "Will you go at once?") == kPost);  // it is what the line names, and no question about them
  CHECK(asked(w, "Will you mend the bridge at once?") == bridge);
  CHECK(asked(w, "Will you say how long until the bridge opens?") == bridge);
  CHECK(asked(w, "Will you say at once whether you were born near the bridge?") == both);
  // They take the room that is left, and the place of what merely stands around; never of what the line named.
  const std::string first = bridge.substr(0, bridge.find(' ', kPost.size() + 1));
  CHECK(asked(w, "Were you born near the bridge?", 2) == first);
  CHECK(asked(w, "Were you born near the bridge?", 3).find(first) == 0);
  // Without the lists, only a line with nothing else in it asks.
  CHECK(asked(world(""), "Were you born near the bridge?") == bridge);
  CHECK(asked(world(""), "Who are you?") == kPost + " " + about);
}

TEST_CASE("WHY 2073: a line that gives no name says whose it is, once the Tarnished has said the name") {
  const auto world = [](const std::string& key) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      after(files, "knowledge/lore/figures/strangers.toml", "topics  = [\"stranger\", \"waiting\", ", "\"orven\", ");
      after(files, "knowledge/lore/figures/strangers.toml", "about   = \"test_stake\"\n", key);
    });
  };
  const auto told = [](const UnitsWorld& w, std::vector<std::string> player, std::string reply = {}) {
    Moment m;
    m.player = std::move(player);
    m.reply = std::move(reply);
    return with_talk(w, m, "fresh", [&](const FlagState& fs, const TurnTalk& talk) {
      const std::size_t warden = units_subject(w, "test_tollwarden");
      const std::vector<KnowledgeLine> lines = w.knowledge.knowledge_lines(warden, fs, w.knowledge.derive(fs), talk);
      for (const KnowledgeLine& l : lines) {
        if (l.id == kStranger) return l.text;
      }
      return std::string();
    });
  };
  const std::string line =
      "A stranger has waited by the castle road since the last rains, and asks every traveller the same question.";
  const UnitsWorld w = world("named   = \"Orv\u00e9n\"\n");
  // By their name, typed with its accent or without, and from then on for the rest of the talk.
  CHECK(told(w, {"Do you know Orven?"}) == line + " That is Orv\u00e9n.");
  CHECK(told(w, {"Have you seen Orv\u00e9n's cloak?"}) == line + " That is Orv\u00e9n.");
  CHECK(told(w, {"Do you know Orven?", "Hm.", "I see.", "Well.", "Where is the stranger now?"}) ==
        line + " That is Orv\u00e9n.");
  // Asked in any other way the name isn't told, and the speaker's own word for them is no name of the Tarnished's.
  CHECK(told(w, {"Who is the stranger on the road?"}) == line);
  CHECK(told(w, {"Who is the stranger on the road?"}, "Orven, they call him.") == line);
  // A text without the key stands as it always did.
  CHECK(told(world(""), {"Do you know Orven?"}) == line);
}

TEST_CASE("V95: a line on one who has left says so with the name") {
  const auto told = [](const std::string& left, const std::string& asked) {
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      after(files, "knowledge/lore/figures/strangers.toml", "topics  = [\"stranger\", \"waiting\", ", "\"orven\", ");
      const std::string gone = "A stranger who waited by the castle road has gone from there.";
      for (ContentFile& f : files) {
        if (f.path != "knowledge/lore/figures/strangers.toml") continue;
        const std::size_t at = f.text.find("text ");
        REQUIRE(at != std::string::npos);
        const std::string part = "\n  [[entry.part]]\n  id      = \"gone\"\n  topics  = [\"orven\"]\n"
                                 "  named   = \"Orven\"\n\n    [[entry.part.version]]\n    when    = [\"true\"]\n";
        f.text.insert(f.text.find('\n', at) + 1, part + left + "    text    = \"" + gone + "\"\n");
      }
    });
    Moment m;
    m.player = {asked};
    return with_talk(w, m, "fresh", [&](const FlagState& fs, const TurnTalk& talk) {
      const std::size_t warden = units_subject(w, "test_tollwarden");
      const std::vector<KnowledgeLine> lines = w.knowledge.knowledge_lines(warden, fs, w.knowledge.derive(fs), talk);
      for (const KnowledgeLine& l : lines) {
        if (l.id == kStranger + std::string("#gone")) return l.text;
      }
      return std::string();
    });
  };
  const std::string gone = "A stranger who waited by the castle road has gone from there.";
  CHECK(told("    left    = true\n", "Do you know Orven?") == gone + " That was Orven, who is there no longer.");
  CHECK(told("", "Do you know Orven?") == gone + " That is Orven.");
}

TEST_CASE("B57: a thing described and not named, by the question's own words") {
  // `described` in aliases.toml lets it, up to so many lines; `more` stand in the library and are open to nobody here.
  // Words the shipped library has nowhere, since how many of its units hold a word is what counts.
  // With `mark` they are lines that only their names find (B213).
  const auto world = [](const std::string& described, int more = 0, const std::string& mark = {}) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\n" + described;
        if (f.path == kBridgeFile) f.text.replace(f.text.find("asked at its gate."), 18, "asked by the brindled quern.");
        if (f.path == "knowledge/lore/figures/strangers.toml") {
          f.text.replace(f.text.find("the same question."), 18, "of a wimpled gnomon.");
        }
      }
      for (int i = 0; i < more; ++i) {
        const std::string n = std::to_string(i);
        for (ContentFile& f : files) {
          if (f.path != kBridgeFile) continue;
          f.text += "\n[[entry]]\nid = \"lore.things.test_bridge.pillar_" + n +
                    "\"\nwhen = [\"true\"]\nspoiler = 0\ntopics = [\"pillar\", \"column\"]\nsrc = [\"lore-note:test.bridge\"]\n" +
                    mark + "drafted = \"hand\"\nreview = \"fixture\"\ntext = \"A brindled pillar and a quern.\"\n";
        }
      }
    });
  };
  const auto asked = [](const UnitsWorld& w, std::vector<std::string> player, std::size_t lines = kKnowledgeLinesDefault) {
    Moment m;
    m.player = std::move(player);
    m.lines = lines;
    return pick(w, m);
  };
  const UnitsWorld w = world("described = 3\n");
  REQUIRE(w.knowledge.described() == 3);
  const std::string bridge = kPost + " " + kBridge + "=0";
  // Two words of its text, neither of them a topic; it brings nothing beside it, and gives the turn no key.
  CHECK(asked(w, {"What is that brindled thing like a quern?"}) == bridge);
  Moment m;
  m.player = {"What is that brindled thing like a quern?"};
  CHECK(keys(w, m).empty());
  // A word's endings aside, and "you" is a word any question has.
  CHECK(asked(w, {"Do you know those brindling querns?"}) == bridge);
  // One word is not enough, nor the same word twice; and only a question asks, the newest line's.
  CHECK(asked(w, {"What is that brindled thing?"}) == kPost);
  CHECK(asked(w, {"What is so brindled, and brindling?"}) == kPost);
  CHECK(asked(w, {"I saw a brindled thing like a quern."}) == kPost);
  CHECK(asked(w, {"What is that brindled thing like a quern?", "Never mind."}) == kPost);
  // Small talk brings nothing.
  CHECK(asked(w, {"Is it always this quiet?"}) == kPost);
  CHECK(asked(w, {"How do you pass the time?"}) == kPost);
  CHECK(asked(w, {}) == kPost);
  // What a topic word finds goes first, and where that fills the turn's lines nothing more comes.
  const std::string road = kPost + " " + kStranger + "=4";
  CHECK(asked(w, {"Is there a brindled quern on the road?"}) == road + " " + kBridge + "=0");
  CHECK(asked(w, {"Is there a brindled quern on the road?"}, 2) == road);
  // Where the lines are full it takes the place of one that merely stands beside another, never of one the talk found.
  // It goes behind what the line names and before what merely stands beside it.
  const std::string watch = kPost + " " + kWatch + "=4";
  const std::string both = "Does the watch know of a wimpled gnomon?";
  CHECK(asked(w, {both}) == watch + " " + kStranger + "=0 " + kTrade + "=2 " + kBridge + "=2");
  CHECK(asked(w, {both}, 4) == watch + " " + kStranger + "=0 " + kTrade + "=2");
  CHECK(asked(w, {both}, 3) == watch + " " + kStranger + "=0");
  CHECK(asked(w, {both}, 2) == watch);
  // It opens nothing: the masons' line is not open yet.
  CHECK(asked(w, {"Are those masons from the lake country?"}) == kPost);
  // Off without the key, and at 0.
  CHECK(asked(world(""), {"What is that brindled thing like a quern?"}) == kPost);
  CHECK(asked(world("described = 0\n"), {"What is that brindled thing like a quern?"}) == kPost);
  // Two words that many of the library's units hold say too little: twice one by the root of 6 is 0.816, of 7 0.756.
  CHECK(asked(world("described = 3\n", 5), {"What is that brindled thing like a quern?"}) == bridge);
  CHECK(asked(world("described = 3\n", 6), {"What is that brindled thing like a quern?"}) == kPost);
  // But for those that only their names find: their words count for nothing here.
  const UnitsWorld named = world("described = 3\n", 6, "by_name = true\n");
  CHECK(asked(named, {"What is that brindled thing like a quern?"}) == bridge);
}

TEST_CASE("B79: a question that points back keeps the lines of the turn before") {
  const auto world = [](const std::string& back) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\n" + back;
      }
    });
  };
  const UnitsWorld w = world("back = [\"it\", \"they\", \"tell me more\"]\n");
  const auto asked = [](const UnitsWorld& of, std::vector<std::string> player, std::vector<std::string> shown) {
    Moment m;
    m.player = std::move(player);
    m.shown = std::move(shown);
    return pick(of, m);
  };
  // Shown last turn and named by nobody since: they stay, 2 as if named before and 1 for being shown.
  const std::string kept = kPost + " " + kStranger + "=3";
  CHECK(asked(w, {"Do they mean harm?"}, {kStranger}) == kept);
  CHECK(asked(w, {"Tell me more."}, {kStranger}) == kept);
  // It points at nothing: nothing stays. Nor does it where nothing was shown, or the content has no such list.
  CHECK(asked(w, {"Good night then."}, {kStranger}) == kPost);
  CHECK(asked(w, {"Do they mean harm?"}, {}) == kPost);
  CHECK(asked(world(""), {"Do they mean harm?"}, {kStranger}) == kPost);
  // What it names besides goes first, and what it names before it points is what it points at.
  const std::string watch = asked(w, {"What of the watch?"}, {});
  CHECK(asked(w, {"Do they know of the watch?"}, {kStranger}).find(kStranger) != std::string::npos);
  CHECK(asked(w, {"What of the watch, do they mean harm?"}, {kStranger}) == watch);
  // It opens nothing: a line that is closed by now does not come back.
  CHECK(asked(w, {"Do they mean harm?"}, {"lore.things.none"}) == kPost);
}

TEST_CASE("B138: a question that points back finds the search words that pair its name with a matter") {
  const auto page = [](const std::string& kind, const std::string& id, const std::string& title) {
    return "[[record]]\nid = \"" + kind + "." + id + "\"\nkind = \"" + kind + "\"\ntitle = \"" + title +
           "\"\nthemes = [\"travel\"]\nopens = \"start\"\n[[record.note]]\nid = \"base\"\ntext = \"" + title +
           " is known here.\"\n";
  };
  const auto world = [&](const std::string& back) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      after(files, "knowledge/lore/figures/strangers.toml", "topics  = [\"stranger\", ",
            "\"wat's mother\", \"where is wat\", \"who broke the causeway\", ");
      after(files, kBridgeFile, "  id     = \"watch\"\n  topics = [", "\"nan's mother\", \"where is nan\", ");
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\n" + back;
      }
      files.push_back({std::string(kBookThemesFile), "schema = 1\nthemes = [\"travel\"]\n", ContentOrigin::Shipped});
      files.push_back({std::string(kBookDir) + "person.toml",
                       "schema = 1\n" + page("person", "wat", "Wat") + page("person", "nan", "Nan") +
                           page("person", "bet", "Bet"),
                       ContentOrigin::Shipped});
      files.push_back({std::string(kBookDir) + "place.toml",
                       "schema = 1\n" + page("place", "causeway", "The causeway"), ContentOrigin::Shipped});
    });
  };
  const UnitsWorld w = world("back = [\"he\", \"his\", \"her\", \"she\", \"it\", \"they\"]\n");
  const auto gives = [](const UnitsWorld& of, std::vector<std::string> player, const std::string& reply = {}) {
    Moment m;
    m.player = std::move(player);
    m.reply = reply;
    const std::string all = pick(of, m);
    // What the newest line names gives 4, what was said before 2.
    const auto named = [&](const std::string& id) {
      const auto at = all.find(id + "=");
      return at != std::string::npos && std::stoi(all.substr(at + id.size() + 1)) >= 4;
    };
    return std::string(named(kStranger) ? "wat" : "") + (named(kWatch) ? "nan" : "");
  };
  CHECK(gives(w, {"Who is Wat's mother?"}) == "wat");  // by name, as ever
  CHECK(gives(w, {"Who is Wat?", "Who is his mother?"}) == "wat");
  CHECK(gives(w, {"What is the causeway?", "Who broke it?"}) == "wat");
  // The bare name brings no more than it did, and without the list of such words nothing is read again.
  CHECK(gives(w, {"Who is Wat?", "Is he old?"}).empty());
  CHECK(gives(world(""), {"Who is Wat?", "Who is his mother?"}).empty());
  // "it" is no person, and "he" no place.
  CHECK(gives(w, {"Who is Wat?", "Who is its mother?"}).empty());
  CHECK(gives(w, {"Is Wat on the causeway?", "Who is his mother?"}) == "wat");
  CHECK(gives(w, {"Is Wat on the causeway?", "Who broke it?"}) == "wat");
  // Two that it could be: no guess, whoever has named them.
  CHECK(gives(w, {"Did Wat fight Nan?", "Who is his mother?"}).empty());
  CHECK(gives(w, {"Who rules here?", "Who is his mother?"}, "Wat and Nan do.").empty());
  // What the line names itself before it points goes first; then the line before; then what the speaker has named.
  CHECK(gives(w, {"Who is Wat?", "What of Nan, who is her mother?"}) == "nan");
  CHECK(gives(w, {"Who is Wat?", "Who is his mother?"}, "Nan's man.") == "wat");
  CHECK(gives(w, {"Who rules here?", "Who is his mother?"}, "Wat does.") == "wat");
  // Over a line that points itself: the same word goes on about the same one, another is someone named since.
  CHECK(gives(w, {"Who is Wat?", "Where is he?", "Who is his mother?"}, "He went with Nan.") == "wat");
  // Someone's kin: once the speaker has said who, "she" is the mother and "he" the son. Written down before the rule.
  struct Row {
    std::vector<std::string> player;
    std::string reply;
    std::string meant;
  };
  const std::vector<Row> rows = {
      {{"Who is Wat's mother?", "Where is she?"}, "Nan is.", "nan"},
      {{"Who is Wat's mother?", "Where is he?"}, "Nan is.", "wat"},
      {{"Who is Wat's father?", "Where is he?"}, "Nan is.", "nan"},
      {{"Who is Wat's old teacher?", "Where is she?"}, "Nan was.", "nan"},
      {{"Who is the mother of Wat?", "Where is she?"}, "Nan is.", "nan"},
      {{"Who is Wat's lord?", "Where is he?"}, "Nan is.", "nan"},
      {{"Who is Wat's mother?", "Where is she?"}, "I never learned that.", ""},
      {{"Who is Wat's mother?", "Where is she?"}, "Nan or Bet, by what they say.", ""},
      {{"Who is Wat's sister?", "Who is their mother?"}, "Nan is.", "nan"},
      {{"Who is Wat?", "Who is his father?", "Where is he?"}, "Nan is.", "nan"},
      {{"Who is Wat?", "Who is his mother?", "Where is he?"}, "Nan is.", "wat"},
      {{"Who is Wat?", "Who is his mother?", "Where is she?"}, "Nan is.", "nan"},
      {{"Who is Wat?", "Who is his father?", "Where is he?"}, "Nobody knows.", ""},
      {{"Who is Wat?", "Is his castle old?", "Where is he?"}, "It is.", "wat"},
      {{"Is Wat's castle old?", "Where is he?"}, "It is.", "wat"},
      {{"Who did Wat fight?", "Where is he?"}, "Nan.", ""},
      {{"Who did Wat fight?", "Where is he?"}, "Nobody at all.", "wat"},
      {{"Who is Wat?", "Where is he?"}, "He fought Nan once.", "wat"},
      {{"Tell me who Wat is.", "Where is he?"}, "He fought Nan once.", "wat"},
      {{"Who is Wat?", "Who rules here?", "Where is he?"}, "Nan does.", ""},
      {{"Who is Wat?", "I see.", "Where is he?"}, "Good.", "wat"},
      {{"Who is Wat?", "Who is your mother?", "Where is she?"}, "Nan is.", "nan"},
      {{"Who is Wat's sister, and where is she?"}, "", ""},
      {{"What did Wat's sister say, and where is he?"}, "", "wat"},
  };
  for (const Row& r : rows) {
    CAPTURE(r.player.front());
    CAPTURE(r.player.back());
    CAPTURE(r.reply);
    CHECK(gives(w, r.player, r.reply) == r.meant);
  }
}

TEST_CASE("B140: a thing that stands in every land is the one at hand") {
  // Two keeps in lands without shipped places: the Greykeep answers to the bare word everywhere, as the first lands'
  // places do, the Redkeep and its guard to theirs in their own land alone. There, too, is a mill the speaker can't
  // tell of.
  const auto place = [](const std::string& id, const std::string& more, const std::string& says) {
    return "[[entry]]\nid = \"lore.places." + id + "\"\nwhen = [\"true\"]\nspoiler = 0\nsrc = [\"lore-note:x\"]\n" +
           "content = \"base\"\ndrafted = \"assisted\"\nreview = \"test\"\n" + more + "text = \"" + says + "\"\n";
  };
  const auto world = [&](const std::string& keep, const std::string& at = "here") {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\nnames = [\"redkeep\", \"greykeep\", \"milby\"]\n";
        if (f.path == "knowledge/npcs/test_stake.toml") {
          f.text += "\n[[segment]]\nid = \"keeps\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                    std::string("link = [\"lore.places.shadow.redkeep\", \"lore.places.shadow_legacy.greykeep\"]\n");
        }
        if (f.path != "personas/test_stake.toml") continue;
        const std::string base = "at = \"limgrave\"\n";
        const std::size_t from = f.text.find(base);
        REQUIRE(from != std::string::npos);
        f.text.replace(from, base.size(), "at = \"" + at + "\"\n");
      }
      const std::string all = "audience = [\"all\"]\n";
      const std::string grey = "topics = [\"greykeep\", \"castle\", \"soldiers\", \"mill on the cliff\"]\n";
      const std::string guard = "  [[entry.part]]\n  id = \"guard\"\n  topics = [\"red guard\"]\n";
      const std::string mill = "audience = [\"tie:lore.places.shadow.redkeep\"]\ntopics = [\"milby\", \"old mill\"]\n";
      files.push_back({"knowledge/lore/places/shadow_legacy.toml",
                       "schema = 1\n" + place("shadow_legacy.greykeep", all + grey, "A keep of grey stone."),
                       ContentOrigin::Shipped});
      files.push_back({"knowledge/lore/places/shadow.toml",
                       "schema = 1\n" +
                           place("shadow.redkeep", all + "topics = [\"redkeep\", \"red walls\"]\n" + keep,
                                 "A keep of red stone.") +
                           guard + (keep.empty() ? "" : "  near = [\"the soldiers\"]\n") +
                           "  text = \"Its guard wears red.\"\n" +
                           place("shadow.milby", mill + (keep.empty() ? "" : "near = [\"mill\"]\n"), "A mill."),
                       ContentOrigin::Shipped});
    });
  };
  const auto asked = [](const UnitsWorld& w, std::vector<std::string> player, const std::string& region,
                        std::vector<std::string> beside = {}) {
    Moment m;
    m.region = region;
    m.player = std::move(player);
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      if (!region.empty()) fs.region = region;
      fs.beside = std::move(beside);
      const std::size_t speaker = units_subject(w, "test_stake");
      const std::string all = shape(w.knowledge.knowledge_lines(speaker, fs, w.knowledge.derive(fs), talk));
      // Whom the talk itself brings (4 in the newest line, 2 before), not what stands around.
      const auto score = [&](const std::string& id) {
        const auto at = (" " + all + " ").find(" " + id + "=");
        return at == std::string::npos ? 0 : std::stoi(all.substr(at + id.size() + 1));
      };
      std::string out;
      if (score("lore.places.shadow_legacy.greykeep") >= 4) out += "grey";
      if (score("lore.places.shadow.redkeep") >= 4) out += "red";
      if (score("lore.places.shadow.redkeep#guard") >= 4) out += "guard";
      return out;
    });
  };
  const std::string words = "near = [\"castle\", \"keep\"]\n";
  const UnitsWorld w = world(words);
  const UnitsWorld without = world("");
  // As it was: the bare word is the Greykeep's in every land, and the Redkeep needs its name.
  CHECK(asked(without, {"Who holds the castle?"}, "shadow") == "grey");
  CHECK(asked(without, {"What is the Redkeep?"}, "shadow") == "redguard");
  // In its own land the castle is the one at hand, and what stands in another keeps silent on it.
  CHECK(asked(w, {"What is that castle?"}, "shadow") == "redguard");
  CHECK(asked(w, {"Who are the soldiers?"}, "shadow") == "guard");
  // In the Greykeep's land and in a third, all is as it was.
  CHECK(asked(w, {"What is that castle?"}, "shadow_legacy") == "grey");
  CHECK(asked(w, {"Who holds the castle?"}, "snowfield") == "grey");
  CHECK(asked(w, {"Is that a keep?"}, "snowfield").empty());
  // A soldier in general is nobody's guard: the Greykeep's bare word still finds it.
  CHECK(asked(w, {"Were you a soldier?"}, "shadow") == "grey");
  // By name, a place of another land answers wherever the two stand.
  CHECK(asked(w, {"What is the Greykeep?"}, "shadow") == "grey");
  CHECK(asked(w, {"What is the castle called Greykeep?"}, "shadow") == "grey");
  // The talk goes before the ground: they spoke of the Greykeep, so "that castle" is that one.
  CHECK(asked(w, {"Have you been to the Greykeep?", "Who holds that castle?"}, "shadow") == "grey");
  CHECK(asked(w, {"Have you been to the Redkeep?", "Who holds that castle?"}, "shadow") == "redguard");
  // The land isn't known: none read, the nearest site of grace alone, or the speaker's own place is another. As it was.
  CHECK(asked(w, {"What is that castle?"}, "") == "grey");
  CHECK(asked(w, {"What is that castle?"}, "shadow", {"limgrave"}) == "grey");
  CHECK(asked(world(words, "limgrave"), {"What is that castle?"}, "shadow") == "grey");
  CHECK(asked(world(words, "shadow"), {"What is that castle?"}, "shadow", {"limgrave"}) == "redguard");
  // A longer phrase of another land's place takes its word with it, and the mill the speaker can't tell of is still
  // not the one they know elsewhere.
  CHECK(asked(w, {"Who owns the mill on the cliff?"}, "shadow") == "grey");
  CHECK(asked(w, {"Is there a mill?"}, "shadow").empty());
  // B158: what is pointed at stands before them both, so it is no thing of another land, where this one has none too.
  for (const char* pointing : {"What is that castle over there?", "What is that castle?", "What are these old castles?",
                               "What is the castle up ahead?", "Is there a castle near here?",
                               "Who are those soldiers in the road?", "What castle is that?", "Is that a castle?",
                               "Whose castle is that over there?"}) {
    CAPTURE(pointing);
    CHECK(asked(w, {pointing}, "snowfield").empty());
    CHECK(asked(w, {pointing}, "") == "grey");  // the land isn't known
  }
  // Not so what was told of, what has a name, what the talk had gone to before, and no word that only joins.
  CHECK(asked(w, {"What is that castle you told me of?"}, "snowfield") == "grey");
  CHECK(asked(w, {"Is that the castle you told me of?"}, "snowfield") == "grey");
  CHECK(asked(w, {"What is that castle, the Greykeep?"}, "snowfield") == "grey");
  CHECK(asked(w, {"Have you been to the Greykeep?", "Who holds that castle?"}, "snowfield") == "grey");
  CHECK(asked(w, {"I heard that soldiers hold it."}, "snowfield") == "grey");
  CHECK(asked(w, {"Is it true that the castle fell?"}, "snowfield") == "grey");
}

TEST_CASE("B222: a manner of speaking finds nothing by its words") {
  const auto world = [](const std::string& words) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\n" + words;
        if (f.path != "knowledge/npcs/test_stake.toml") continue;
        const auto add = [&f](const std::string& id, const std::string& topics) {
          f.text += "\n[[segment]]\nid = \"" + id + "\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                    "topics = [" + topics + "]\ntext = \"Told of " + id + ".\"\n";
        };
        add("bears", "\"bear\", \"bears\"");
        add("mines", "\"mine\", \"mines\"");
        add("star", "\"star\", \"fallen star\"");
        add("price", "\"cost\", \"leg\"");
      }
    });
  };
  const auto told = [](const UnitsWorld& w, const std::string& line) {
    Moment m;
    m.player = {line};
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      const std::size_t speaker = units_subject(w, "test_stake");
      return shape(w.knowledge.knowledge_lines(speaker, read, w.knowledge.derive(read), talk));
    });
  };
  const UnitsWorld w = world(
      "idioms = [\"can't bear\", \"of mine\", \"you're a star\", \"an arm and a leg\", \"cost me an arm and a leg\"]\n");
  const UnitsWorld without = world("");
  using Said = std::pair<std::string, std::string>;
  for (const Said& s : std::vector<Said>{{"I can't bear it any longer.", "bears="},
                                         {"An old friend of mine told me of you.", "mines="},
                                         {"You're a star!", "star="},
                                         {"you are a star", "star="},
                                         {"It cost me an arm and a leg.", "price="}}) {
    CAPTURE(s.first);
    CHECK(told(w, s.first).find(s.second) == std::string::npos);
    CHECK(told(without, s.first).find(s.second) != std::string::npos);
  }
  // The thing itself is asked after as before, beside such a phrase as well.
  for (const Said& s : std::vector<Said>{{"Is there a bear in that cave?", "bears="},
                                         {"I have heard of mines near here.", "mines="},
                                         {"Where did the star fall?", "star="},
                                         {"What does it cost?", "price="},
                                         {"A friend of mine was killed by a bear.", "bears="}}) {
    CAPTURE(s.first);
    CHECK(told(w, s.first).find(s.second) != std::string::npos);
  }
}

TEST_CASE("B220: a word for what stands in every land finds no place of another by itself") {
  const auto world = [](const std::string& words) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) {
          f.text = "schema = 1\nnames = [\"greykeep\"]\n" + words +
                   "\n[[alias]]\nsays = [\"wolves\"]\ntopic = \"wolf\"\n";
        }
        if (f.path == "knowledge/npcs/test_stake.toml") {
          f.text += "\n[[segment]]\nid = \"keep\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                    std::string("link = [\"lore.places.shadow_legacy.greykeep\"]\n");
        }
        if (f.path != "personas/test_stake.toml") continue;
        const std::string base = "at = \"limgrave\"\n";
        const std::size_t from = f.text.find(base);
        REQUIRE(from != std::string::npos);
        f.text.replace(from, base.size(), "at = \"here\"\n");
      }
      files.push_back({"knowledge/lore/places/shadow_legacy.toml",
                       std::string("schema = 1\n[[entry]]\nid = \"lore.places.shadow_legacy.greykeep\"\n") +
                           "audience = [\"all\"]\nwhen = [\"true\"]\nspoiler = 0\nsrc = [\"lore-note:x\"]\n" +
                           "content = \"base\"\ndrafted = \"assisted\"\nreview = \"test\"\n" +
                           "topics = [\"greykeep\", \"gate\", \"wolf\", \"warden\", \"gate of horn\"]\n" +
                           "text = \"A keep of grey stone.\"\n",
                       ContentOrigin::Shipped});
    });
  };
  const auto comes = [](const UnitsWorld& w, std::vector<std::string> player, const std::string& region) {
    Moment m;
    m.region = region;
    m.player = std::move(player);
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      if (!region.empty()) fs.region = region;
      const std::size_t speaker = units_subject(w, "test_stake");
      const std::string all = shape(w.knowledge.knowledge_lines(speaker, fs, w.knowledge.derive(fs), talk));
      return all.find("lore.places.shadow_legacy.greykeep=") != std::string::npos;
    });
  };
  const UnitsWorld w = world("every_land = [\"gate\", \"wolf\"]\nevery_land_but = [\"roundtable\"]\n");
  const UnitsWorld without = world("");
  for (const char* line : {"Who guards the gate?", "Are there wolves here?", "Can you tell me who guards the gate?"}) {
    CAPTURE(line);
    CHECK_FALSE(comes(w, {line}, "snowfield"));
    CHECK(comes(w, {line}, "shadow_legacy"));  // its own land
    CHECK(comes(w, {line}, ""));               // the land isn't known
    CHECK(comes(w, {line}, "roundtable"));     // a region the rule leaves out
    CHECK(comes(without, {line}, "snowfield"));
  }
  CHECK_FALSE(comes(w, {"Who guards the gate?", "And who else?"}, "snowfield"));  // nor by a line before
  // By its name, by a longer phrase, by another word, or as what the speaker told of, it is found as it was.
  CHECK(comes(w, {"Who guards the gate of the Greykeep?"}, "snowfield"));
  CHECK(comes(w, {"Have you been to the Greykeep?", "Who guards the gate?"}, "snowfield"));
  CHECK(comes(w, {"Where is the gate of horn?"}, "snowfield"));
  CHECK(comes(w, {"Who is the warden?"}, "snowfield"));
  CHECK(comes(w, {"Where is the gate you spoke of?"}, "snowfield"));
  CHECK(comes(w, {"Which gate did you mention?"}, "snowfield"));
}

TEST_CASE("B159: no place of another land comes along beside what is pointed at") {
  // A line on turrets in general, told everywhere, that leads to a keep in one land.
  const auto entry = [](const std::string& id, const std::string& topics, const std::string& more,
                        const std::string& says) {
    return "schema = 1\n[[entry]]\nid = \"lore." + id + "\"\nwhen = [\"true\"]\nspoiler = 0\naudience = [\"all\"]\n" +
           "src = [\"lore-note:x\"]\ncontent = \"base\"\ndrafted = \"assisted\"\nreview = \"test\"\n" +
           "topics = " + topics + "\n" + more + "text = \"" + says + "\"\n";
  };
  // The encyclopedia has a page on them too, so the bare word names it ("church" does so in the shipped one).
  const auto world = [&](bool book) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      if (book) {
        files.push_back({std::string(kBookThemesFile), "schema = 1\nthemes = [\"travel\"]\n", ContentOrigin::Shipped});
        files.push_back({std::string(kBookDir) + "custom.toml",
                         std::string("schema = 1\n[[record]]\nid = \"custom.turret\"\nkind = \"custom\"\n") +
                             "title = \"Turret\"\nthemes = [\"travel\"]\nopens = \"start\"\n" +
                             "entries = [\"lore.customs.turrets.turrets\"]\n",
                         ContentOrigin::Shipped});
      }
      for (ContentFile& f : files) {
        if (f.path == "knowledge/npcs/test_stake.toml") {
          f.text += "\n[[segment]]\nid = \"turrets\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                    std::string("link = [\"lore.places.shadow_legacy.greykeep\", \"lore.customs.turrets.turrets\"]\n");
        }
        if (f.path != "personas/test_stake.toml") continue;
        const std::size_t from = f.text.find("at = \"limgrave\"\n");
        REQUIRE(from != std::string::npos);
        f.text.replace(from, std::string("at = \"limgrave\"\n").size(), "at = \"here\"\n");
      }
      files.push_back({"knowledge/lore/places/shadow_legacy.toml",
                       entry("places.shadow_legacy.greykeep", "[\"greykeep\", \"grey walls\"]", "",
                             "A keep of grey stone."),
                       ContentOrigin::Shipped});
      files.push_back({"knowledge/lore/customs/turrets.toml",
                       entry("customs.turrets.turrets", "[\"turret\", \"old turrets\"]",
                             "see = [\"lore.places.shadow_legacy.greykeep\"]\n", "Turrets are built to be seen."),
                       ContentOrigin::Shipped});
    });
  };
  const auto comes = [&](const UnitsWorld& w, const std::string& line, const std::string& region,
                         const std::string& id) {
    Moment m;
    m.player = {line};
    m.region = region;
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      fs.region = region;
      const std::size_t speaker = units_subject(w, "test_stake");
      return shape(w.knowledge.knowledge_lines(speaker, fs, w.knowledge.derive(fs), talk)).find(id + "=") !=
             std::string::npos;
    });
  };
  const std::string keep = "lore.places.shadow_legacy.greykeep";
  for (const bool book : {false, true}) {
    CAPTURE(book);
    const UnitsWorld w = world(book);
    for (const char* line : {"What is that turret over there?", "Do you like turrets?"}) {
      CAPTURE(line);
      CHECK(comes(w, line, "snowfield", "lore.customs.turrets.turrets"));
      CHECK(comes(w, line, "shadow_legacy", keep));  // its own land
    }
    CHECK(comes(w, "Do you like turrets?", "snowfield", keep));  // nothing is pointed at
    CHECK(comes(w, "Do you like turrets, these days?", "snowfield", keep));  // or nothing that a line tells of
    CHECK_FALSE(comes(w, "What is that turret over there?", "snowfield", keep));
    CHECK_FALSE(comes(w, "Is that a turret?", "snowfield", keep));
  }
}

TEST_CASE("B140: `near` is not for a thing that stands in no land") {
  std::string errors;
  for (const std::string& e : units_errors([](std::vector<ContentFile>& files) {
         after(files, kBridgeFile, kBridgeId, "near = [\"span\"]\n");
       })) {
    errors += e + "\n";
  }
  CHECK(errors.find("only a place, or a person found in a land, has words of its own land") != std::string::npos);
}

namespace {
// People and things nobody ships, for the looks (Lore's B142), in words the shipped library has nowhere.
std::string folk_entry(const std::string& id, const std::string& topic, const std::string& more, const std::string& says) {
  return "[[entry]]\nid = \"lore." + id + "\"\nspoiler = 0\ntopics = [\"" + topic + "\", \"old " + topic +
         "\"]\nsrc = [\"lore-note:x\"]\ncontent = \"base\"\ndrafted = \"assisted\"\nreview = \"test\"\n" + more +
         (more.find("when = ") == std::string::npos ? "when = [\"true\"]\n" : "") +
         (more.find("audience = ") == std::string::npos ? "audience = [\"all\"]\n" : "") + "text = \"" + says + "\"\n";
}
constexpr const char* kLooks = "looks = [\"wimpled\", \"gnomon\", \"brindled\", \"quern\"]\n";

// The speaker is told all of it, but with `told` off.
UnitsWorld folk_world(const std::string& figures, const std::string& things = {}, bool told = true,
                      const std::string& aliases = {}) {
  std::string links;
  const std::string both = figures + things;
  for (std::size_t at = both.find("\nid = "); told && at != std::string::npos; at = both.find("\nid = ", at + 1)) {
    links += (links.empty() ? "" : ", ") + both.substr(at + 6, both.find('\n', at + 1) - at - 6);
  }
  return units_world_with([&](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == "knowledge/npcs/test_stake.toml" && !links.empty()) {
        f.text += "\n[[segment]]\nid = \"folk\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\nlink = [" + links + "]\n";
      }
      if (f.path == kAliasesPath) f.text = "schema = 1\ndescribed = 3\n" + aliases;
      if (f.path != "personas/test_stake.toml") continue;
      const std::string base = "at = \"limgrave\"\n";
      const std::size_t from = f.text.find(base);
      REQUIRE(from != std::string::npos);
      f.text.replace(from, base.size(), "at = \"here\"\n");
    }
    files.push_back({"knowledge/lore/figures/test_folk.toml", "schema = 1\n" + figures, ContentOrigin::Shipped});
    if (!things.empty()) {
      files.push_back({"knowledge/lore/things/test_quarry.toml", "schema = 1\n" + things, ContentOrigin::Shipped});
    }
  });
}

// The lines of the tests' own people and things that a turn holds, by the last part of their ids, in order.
std::string folk_asked(const UnitsWorld& w, std::vector<std::string> player, const std::string& region = {},
                       std::size_t lines = kKnowledgeLinesDefault) {
  Moment m;
  m.region = region;
  m.lines = lines;
  m.player = std::move(player);
  return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
    FlagState fs = read;
    if (!region.empty()) fs.region = region;
    std::string out;
    const std::size_t speaker = units_subject(w, "test_stake");
    for (const KnowledgeLine& line : w.knowledge.knowledge_lines(speaker, fs, w.knowledge.derive(fs), talk)) {
      if (line.id.find(".test_folk.") == std::string::npos && line.id.find(".test_quarry.") == std::string::npos) continue;
      out += (out.empty() ? "" : " ") + line.id.substr(line.id.rfind('.') + 1);
    }
    return out;
  });
}
}  // namespace

TEST_CASE("B196: a search word with a full stop holds only where a sentence ends in it") {
  const UnitsWorld w = folk_world(folk_entry("figures.test_folk.tidings", "any tidings.", "", "A sluice broke upstream."));
  for (const char* asked : {"Any tidings?", "any tidings", "Hello. Any tidings, friend?", "Have you any tidings for me?",
                            "Any tidings today? I came far.", "Well, any tidings yet!"}) {
    CAPTURE(asked);
    CHECK(folk_asked(w, {asked}) == "tidings");
  }
  for (const char* asked : {"Any tidings of the castle?", "Any tidings from the miller, friend?", "Tidings?",
                            "Have you many tidings?"}) {
    CAPTURE(asked);
    CHECK(folk_asked(w, {asked}).empty());
  }
}

TEST_CASE("B199: what trails after a question as people type it, and the name of whoever is spoken to") {
  const std::string tidings = folk_entry("figures.test_folk.tidings", "any tidings.", "", "A sluice broke upstream.");
  const UnitsWorld w = folk_world(tidings);
  for (const char* asked : {"any tidings my friend", "any tidings please", "any tidings around here",
                            "any tidings at all", "any tidings of late", "got any tidings for me lol",
                            "any tidings in these parts, then",
                            "any tidings to share with me my lord", "Any tidings from here?",
                            "any tidings from around here pal"}) {
    CAPTURE(asked);
    CHECK(folk_asked(w, {asked}) == "tidings");
  }
  for (const char* asked : {"any tidings of you", "any tidings of my friend", "any tidings of the merchant",
                            "any tidings around the castle", "any tidings about the road at all"}) {
    CAPTURE(asked);
    CHECK(folk_asked(w, {asked}).empty());
  }
  // The names of the two who speak and of whoever is near, as the talk hands them over.
  const std::vector<std::string> names = {"Wren", "Wat, Keeper of the Sluice"};
  const auto called = [&](const std::string& line) {
    Moment m;
    m.player = {line};
    return with_talk(w, m, "fresh", [&](const FlagState& fs, const TurnTalk& talk) {
      TurnTalk t = talk;
      t.leave = names;
      const auto lines = w.knowledge.knowledge_lines(units_subject(w, "test_stake"), fs, w.knowledge.derive(fs), t);
      return std::any_of(lines.begin(), lines.end(), [](const KnowledgeLine& l) { return l.id.ends_with(".tidings"); });
    });
  };
  CHECK(called("any tidings wat"));
  CHECK(called("any tidings Wat pls"));
  CHECK_FALSE(called("any tidings of wat"));
  CHECK_FALSE(called("any tidings of the sluice"));
  CHECK_FALSE(called("any tidings nan"));  // not a name of theirs: it may be whom the question is about
}

TEST_CASE("B199: an alias's phrase with a full stop holds only where a sentence ends in it") {
  const auto topic = [](const std::string& asked, bool split) {
    TopicAlias a{{"any gossip.", "hearsay"}, "tidings"};
    if (split) {
      a.topic_words = topic_words(a.topic);
      for (const std::string& s : a.says) a.says_words.push_back(topic_words(s));
    }
    return topic_words_in(topic_words("tidings"), topic_words(asked), std::vector<TopicAlias>{a});
  };
  for (const bool split : {true, false}) {
    CHECK(topic("Is it hearsay of the castle?", split));
    CHECK_FALSE(topic("Any gossip?", split));  // words alone don't show where a sentence ends
  }
  const std::string tidings = folk_entry("figures.test_folk.tidings", "tidings", "", "A sluice broke upstream.");
  const UnitsWorld w = folk_world(tidings, {}, true, "[[alias]]\nsays = [\"any gossip.\"]\ntopic = \"tidings\"\n");
  CHECK(folk_asked(w, {"any gossip around here lol"}) == "tidings");
  CHECK(folk_asked(w, {"Hello. Any gossip?"}) == "tidings");
  CHECK(folk_asked(w, {"Any gossip of the castle?"}).empty());
}

TEST_CASE("B200: a question typed in a hurry finds what it finds when it is typed well") {
  const std::string tidings = folk_entry("figures.test_folk.tidings", "any tidings.", "", "A sluice broke upstream.");
  const std::string wright = folk_entry("figures.test_folk.wright", "who is the wheelwright", "", "Wat mends wheels.");
  const UnitsWorld w = folk_world(tidings + wright);
  for (const char* asked : {"any tidigns", "any tidngs pls", "got any tidinggs for me lol", "Well met. Any tidimgs?"}) {
    CAPTURE(asked);
    CHECK(folk_asked(w, {asked}) == "tidings");
  }
  for (const char* asked : {"Who is the wheelwright?", "Who's the wheelwright?", "whos the wheelwright",
                            "who is teh wheelwrihgt", "whos the wheelwrigt"}) {
    CAPTURE(asked);
    CHECK(folk_asked(w, {asked}) == "wright");
  }
  // What the pages show of it: what was typed, and what it was read as. A short form is no slip.
  const FlagState fs = units_state(w, "fresh");
  const auto read = [&](const char* line, const std::vector<std::string>& leave = {}) {
    std::string out;
    for (const NameReading& r : w.knowledge.turn_asked(units_subject(w, "test_stake"), fs, w.knowledge.derive(fs), line,
                                                       {}, {}, leave).slips) {
      out += r.typed + ">" + r.name + " ";
    }
    return out;
  };
  CHECK(read("Who is the wheelwrihgt, and any tidigns?") == "wheelwrihgt>wheelwright tidigns>tidings ");
  CHECK(read("who is the tidigns", {"Tidigns"}).empty());  // the name of one of those near
  CHECK(read("whos the wheelwright").empty());
  CHECK(w.knowledge.line_read("whos the wheelwrihgt").words == topic_words("who is the wheelwright"));
  for (const char* asked : {"any tdgns", "any timings", "any tidigns of him", "whose wheelwright",
                            "who is the whelwrihgt", "Zwei Mal any tidigns"}) {
    CAPTURE(asked);
    CHECK(folk_asked(w, {asked}).empty());
  }
}

TEST_CASE("B142: somebody described by their looks and not named") {
  const std::string wat = folk_entry("figures.test_folk.wat", "wat", kLooks, "Wat keeps a sluice.");
  const UnitsWorld w = folk_world(wat);
  const UnitsWorld without = folk_world(folk_entry("figures.test_folk.wat", "wat", "", "Wat keeps a sluice."));
  // Two of the looks, their endings aside; or one of them with a word of the text.
  CHECK(folk_asked(without, {"Who was that wimpled man with a quern?"}).empty());
  CHECK(folk_asked(w, {"Who was that wimpled man with a quern?"}) == "wat");
  CHECK(folk_asked(w, {"Who was that man with querns and gnomons?"}) == "wat");
  CHECK(folk_asked(w, {"Who was that wimpled man at the sluice?"}) == "wat");
  // One look alone is not enough, nor the same one twice, and only a question asks. (Where it asks for a person by it,
  // one may do: B251.)
  CHECK(folk_asked(w, {"Did you see anything wimpled?"}).empty());
  CHECK(folk_asked(w, {"Who was so wimpled, with a wimple?"}).empty());
  CHECK(folk_asked(w, {"I met a wimpled man with a quern."}).empty());
  // A look is no search word, and the prompt never holds one.
  CHECK(folk_asked(w, {"Do you own a quern?"}).empty());
  for (const LoreEntry& e : w.knowledge.knowledge_files().entries) {
    if (e.id != "lore.figures.test_folk.wat") continue;
    CHECK(e.parts.front().looks.size() == 4);
    CHECK(e.topics.size() == 2);
    CHECK(e.parts.front().versions.front().text == "Wat keeps a sluice.");
  }
}

TEST_CASE("B142: looks find nothing that couldn't be told anyway") {
  const auto world = [](const std::string& more, bool told = true) {
    return folk_world(folk_entry("figures.test_folk.wat", "wat", kLooks + more, "Wat keeps a sluice."), {}, told);
  };
  const std::string who = "Who was that wimpled man with a gnomon and a brindled quern?";
  CHECK(folk_asked(world(""), {who}) == "wat");
  CHECK(folk_asked(world("when = [\"runes >= 2\"]\n"), {who}).empty());              // not yet
  CHECK(folk_asked(world("audience = [\"tie:lore.figures.test_folk.wat\"]\n", false), {who}).empty());  // not theirs to know
}

TEST_CASE("B142: whoever the line names is the one asked about") {
  const std::string people = folk_entry("figures.test_folk.nan", "nan", "", "Nan keeps a weir.") +
                             folk_entry("figures.test_folk.wat", "wat", kLooks, "Wat keeps a sluice.");
  const std::string things = folk_entry("things.test_quarry.derrick", "derrick", "", "A derrick stands idle.") +
                             folk_entry("things.test_quarry.hod", "hod", "looks = [\"mottled\", \"trefoil\"]\n", "A hod lies there.");
  const UnitsWorld w = folk_world(people, things);
  // A person named shuts out who else would come by their looks, however many of them the line tells.
  CHECK(folk_asked(w, {"Was Nan the wimpled one with a gnomon and a brindled quern?"}) == "nan");
  // Not who comes by the words of their text, as ever, nor a thing.
  CHECK(folk_asked(folk_world(people + folk_entry("figures.test_folk.bet", "bet", "", "Bet has a wimpled gnomon.")),
                   {"Did Nan see that wimpled gnomon?"}) == "nan bet");
  CHECK(folk_asked(w, {"Was it Nan who had that mottled trefoil?"}) == "nan hod");
  // A thing or a place named leaves the question who that was open; so does a person of an earlier line, who comes after.
  CHECK(folk_asked(w, {"Who was that wimpled man with a quern, by the derrick?"}) == "derrick wat");
  CHECK(folk_asked(w, {"Who is Nan?", "Who was that wimpled man with a quern?"}) == "wat nan");
}

TEST_CASE("B142: of two who fit the same words, the one of the land at hand") {
  const auto fit = [](const std::string& id, const std::string& region, const std::string& looks) {
    return folk_entry("figures.test_folk." + id, id, looks + "subjects = [\"region:" + region + "\"]\n", "Somebody's kin.");
  };
  const UnitsWorld w = folk_world(fit("ann", "shadow", kLooks) + fit("bet", "shadow_legacy", kLooks) +
                                  fit("cob", "snowfield", kLooks));
  const std::string who = "Who was that wimpled man with a quern?";
  CHECK(folk_asked(w, {who}) == "ann bet cob");  // the land isn't known: as they stand
  CHECK(folk_asked(w, {who}, "shadow") == "ann bet cob");
  CHECK(folk_asked(w, {who}, "shadow_legacy") == "bet ann cob");
  CHECK(folk_asked(w, {who}, "snowfield") == "cob ann bet");
  // Words that fit many say too little of any: twice one by the root of 5 is 0.89, of 6 is 0.82. A third word mends it.
  const auto many = [&](int n) {
    std::string people;
    for (int i = 0; i < n; ++i) people += fit(std::string("one") + static_cast<char>('a' + i), "shadow", kLooks);
    return folk_world(people);
  };
  CHECK(folk_asked(many(5), {who}) == "onea oneb onec");
  CHECK(folk_asked(many(6), {who}).empty());
  CHECK(folk_asked(many(6), {"Who was that wimpled man with a gnomon and a quern?"}) == "onea oneb onec");
  // Whoever fits more of the words goes first, wherever they are.
  const UnitsWorld more = folk_world(fit("ann", "shadow", kLooks) + fit("bet", "shadow_legacy", "looks = [\"wimpled\", \"quern\"]\n"));
  CHECK(folk_asked(more, {"Was it a wimpled man with a quern and a gnomon?"}, "shadow_legacy") == "ann bet");
  // Asked for a person, one who fits far less isn't told of beside the one who fits (B251).
  CHECK(folk_asked(more, {"Who was that wimpled man with a quern and a gnomon?"}, "shadow_legacy") == "ann");
}

TEST_CASE("B142: in a turn full of what the talk named, three looks take the last place") {
  std::string things;
  for (int i = 0; i < 12; ++i) {
    things += folk_entry("things.test_quarry.pit_" + std::string(1, static_cast<char>('a' + i)), "zinc", "", "A pit.");
  }
  const UnitsWorld w = folk_world(folk_entry("figures.test_folk.wat", "wat", kLooks, "Wat keeps a sluice."), things);
  // Every place of the turn is taken, all but the speaker's own by what the line names.
  const std::string all = folk_asked(w, {"Is there zinc?"});
  REQUIRE(all.starts_with("pit_a pit_b pit_c pit_d pit_e pit_f pit_g pit_h"));
  // Two looks: none of them gives way. Three: only the last does; and so it does for the person asked for (B251).
  CHECK(folk_asked(w, {"Was it a wimpled man with a quern, near the zinc?"}) == all);
  const std::string last_gone = all.substr(0, all.rfind(' ')) + " wat";
  CHECK(folk_asked(w, {"Was it a wimpled man with a gnomon and a quern, near the zinc?"}) == last_gone);
  CHECK(folk_asked(w, {"Who was that wimpled man with a quern, near the zinc?"}) == last_gone);
}

TEST_CASE("B142: where the speaker's standing lines take the whole turn, looks bring nobody") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == kAliasesPath) f.text = "schema = 1\ndescribed = 3\n";
      if (f.path != "knowledge/npcs/test_stake.toml") continue;
      f.text += "\n[[segment]]\nid = \"folk\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n"
                "link = [\"lore.figures.test_folk.wat\"]\n";
      for (const char* id : {"one", "two", "three", "four"}) {
        f.text += "\n[[segment]]\nid = \"stands_" + std::string(id) +
                  "\"\nmode = \"always\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\ntopics = []\n"
                  "text = \"I hold post " + id + ".\"\n";
      }
    }
    files.push_back({"knowledge/lore/figures/test_folk.toml",
                     "schema = 1\n" + folk_entry("figures.test_folk.wat", "wat", kLooks, "Wat keeps a sluice."),
                     ContentOrigin::Shipped});
  });
  // The setting's least: four lines, and the speaker has four that always stand.
  const std::vector<std::string> asks = {"Who was that wimpled man with a gnomon and a quern?"};
  CHECK(folk_asked(w, asks) == "wat");
  CHECK(folk_asked(w, asks, {}, 5) == "wat");
  CHECK(folk_asked(w, asks, {}, 4).empty());
}

TEST_CASE("B142: the shipped library knows its people by their looks") {
  const UnitsWorld w = units_world();
  const auto asked = [&](const std::string& question) {
    Moment m;
    m.player = {question};
    return with_talk(w, m, "fresh", [&](const FlagState& fs, const TurnTalk& talk) {
      return " " + shape(w.knowledge.knowledge_lines(units_subject(w, "kale"), fs, w.knowledge.derive(fs), talk));
    });
  };
  // Questions of a reader who had not seen the words.
  CHECK(asked("Who's the skinny one-armed fellow sneaking around the castle gate?").find(" lore.figures.as_found.gostoc=0") !=
        std::string::npos);
  CHECK(asked("Who is that little hairy fellow who turned into a bush?").find(" lore.figures.as_found.boc#seen=0") !=
        std::string::npos);
  CHECK(asked("Ran into a sorcerer with a towering hat and a thin sword. Who was that?").find(" lore.figures.as_found.rogier#seen=0") !=
        std::string::npos);
  // Small talk finds nobody by them.
  CHECK(asked("Is it always this quiet?").find("lore.figures.") == std::string::npos);
  CHECK(asked("How do you pass the time?").find("lore.figures.") == std::string::npos);
}

TEST_CASE("B251: a question that asks for a person finds them by a mark that is theirs alone") {
  const std::string wat = folk_entry("figures.test_folk.wat", "wat", kLooks, "Wat keeps a sluice. He sleeps by day.");
  const std::string nan = folk_entry("figures.test_folk.nan", "nan", "looks = [\"wimpled\", \"trefoil\"]\n",
                                     "Nan keeps a weir. She is seldom seen.");
  const std::string hod = folk_entry("things.test_quarry.hod", "hod", "looks = [\"gnomon\", \"quern\"]\n",
                                     "A hod lies there.");
  const UnitsWorld w = folk_world(wat + nan, hod);
  CHECK(folk_asked(w, {"Who is the man with the quern?"}) == "wat");  // whatever a thing looks like
  CHECK(folk_asked(w, {"Who's that one with the quern?"}) == "wat");
  CHECK(folk_asked(w, {"I met somebody with a trefoil. Who is she?"}) == "nan");
  // A man is no woman, and who is neither called so in their lines may be either.
  CHECK(folk_asked(w, {"Who is the woman with the quern?"}).empty());
  CHECK(folk_asked(w, {"Who is that girl, the wimpled one with the trefoil?"}) == "nan");
  const UnitsWorld open = folk_world(folk_entry("figures.test_folk.wat", "wat", kLooks, "Wat keeps a sluice."));
  CHECK(folk_asked(open, {"Who is the woman with the quern?"}) == "wat");
  // What two of them have tells nobody, nor does one word of a line that is no mark of theirs.
  CHECK(folk_asked(w, {"Who is the wimpled one?"}).empty());
  CHECK(folk_asked(w, {"Who is the man at the sluice?"}).empty());
  CHECK(folk_asked(w, {"Who is the wimpled man at the sluice?"}) == "wat");
  // Asked for nobody, all stays as it was; so it does where many are asked for. Whoever the line names is the one,
  // unless it asks for a man and names a woman.
  CHECK(folk_asked(w, {"Did you ever own a quern?"}).empty());
  CHECK(folk_asked(w, {"Who are the men with the quern?"}).empty());
  CHECK(folk_asked(w, {"Who is the one with the quern, is it Nan?"}) == "nan");
  CHECK(folk_asked(w, {"Who is the man with the quern, is he Nan's son?"}) == "nan wat");
  // A look says what somebody is where their lines speak of others.
  const UnitsWorld told = folk_world(folk_entry("figures.test_folk.wat", "wat", "looks = [\"quern\", \"man\"]\n",
                                                "Wat keeps a sluice for a lady. She pays him."));
  CHECK(folk_asked(told, {"Who is the woman with the quern?"}).empty());
  CHECK(folk_asked(told, {"Who is the man with the quern?"}) == "wat");
  // Whom the speaker has never heard of may be the one meant: then nobody is told of who fits far less.
  const auto ann = [](const std::string& when) {
    return folk_entry("figures.test_folk.ann", "ann", "looks = [\"gnomon\", \"zinc\", \"trefoil\"]\n" + when,
                      "Ann keeps a mill.");
  };
  const std::string who = "Who is she, the wimpled one with the trefoil, the gnomon and the zinc?";
  CHECK(folk_asked(folk_world(nan + ann("")), {who}) == "ann");
  const UnitsWorld unheard = folk_world(nan + ann("when = [\"runes >= 2\"]\n"));
  CHECK(folk_asked(unheard, {who}).empty());
  CHECK(folk_asked(unheard, {"Who is she, the wimpled one with the trefoil?"}) == "nan");
}

TEST_CASE("B142: `looks` are single words, and go with a text") {
  const auto errors = [](const std::string& more) {
    std::string out;
    for (const std::string& e : units_errors([&](std::vector<ContentFile>& files) { after(files, kBridgeFile, kBridgeId, more); })) {
      out += e + "\n";
    }
    return out;
  };
  CHECK(errors("looks = [\"mossy\", \"arched\"]\n").empty());
  const std::string wrong = errors("looks = [\"mossy\", \"Arched\", \"two words\", \"ox\", \"mossy\"]\n");
  CHECK_MESSAGE(wrong.find("looks[1]") != std::string::npos, wrong);
  CHECK(wrong.find("looks[2]") != std::string::npos);
  CHECK(wrong.find("looks[3]: is not one word of three small letters or more") != std::string::npos);
  CHECK(wrong.find("looks[4]: stands there twice") != std::string::npos);
  CHECK(wrong.find("Arched") == std::string::npos);  // no value of the file
}

TEST_CASE("B155: the name of a cave, a tomb or a ruin is read whole") {
  const auto asked_of = [](const UnitsWorld& w, const char* who, const std::string& question) {
    Moment m;
    m.player = {question};
    return with_talk(w, m, "fresh", [&](const FlagState& fs, const TurnTalk& talk) {
      return " " + shape(w.knowledge.knowledge_lines(units_subject(w, who), fs, w.knowledge.derive(fs), talk));
    });
  };
  const auto has = [](const std::string& lines, const char* id) {
    return lines.find(" " + std::string(id) + "=") != std::string::npos;
  };
  const char* const stormfoot = "lore.places.limgrave.tombs#stormfoot";
  const char* const murkwater = "lore.places.limgrave.tombs#murkwater";
  const char* const at_large = "lore.customs.burial.rites#catacombs";
  const char* const old_tunnel = "lore.places.altus.caves#old_tunnel";
  const char* const tunnel = "lore.places.altus.caves#altus_tunnel";
  const UnitsWorld w = units_world();
  // Neither what is told of catacombs at large, nor the other tombs of the land.
  const std::string named = asked_of(w, "kale", "I mean to go into the Stormfoot Catacombs. What should I watch for?");
  CHECK(has(named, stormfoot));
  CHECK_FALSE(has(named, at_large));
  CHECK_FALSE(has(named, murkwater));
  // A name within a longer one isn't said; said by itself, it is.
  const std::string older = asked_of(w, "kale", "Where is the Old Altus Tunnel?");
  CHECK(has(older, old_tunnel));
  CHECK_FALSE(has(older, tunnel));
  CHECK(has(asked_of(w, "kale", "Where is the Altus Tunnel?"), tunnel));
  const std::string both = asked_of(w, "kale", "Is the Old Altus Tunnel near the Altus Tunnel?");
  CHECK(has(both, old_tunnel));
  CHECK(has(both, tunnel));
  // What the line says beside the name counts as ever, the same word too.
  CHECK(has(asked_of(w, "kale", "What are catacombs?"), at_large));
  const std::string kind_too = asked_of(w, "kale", "Is the Stormfoot Catacombs like all catacombs?");
  CHECK(has(kind_too, stormfoot));
  CHECK(has(kind_too, at_large));
  const std::string like_it = asked_of(w, "kale", "Are there many tombs like the Stormfoot Catacombs?");
  CHECK(has(like_it, stormfoot));
  CHECK(has(like_it, at_large));
  // Words that run into the name go with it, and so do those that would describe another place of the land.
  CHECK_FALSE(has(asked_of(w, "kale", "I mean to go into the Road's End Catacombs."), "lore.places.limgrave.roads"));
  CHECK_FALSE(has(asked_of(w, "kale", "What do miners dig for in the Old Altus Tunnel?"), tunnel));
  // What several lines answer to is no name: these are all the ruins of the lake.
  const std::string of_the_lake = asked_of(w, "kale", "What are those ruins in the lake?");
  CHECK(has(of_the_lake, "lore.places.liurnia.ruins"));
  CHECK(has(of_the_lake, "lore.places.liurnia.ruins#converted"));
  // One who can't tell of the place still has what is told of its kind.
  const std::string unknown = asked_of(w, "thops", "What is in the War-Dead Catacombs?");
  CHECK_FALSE(has(unknown, "lore.places.caelid.tombs#war_dead"));
  CHECK(has(unknown, at_large));
  // Without the list the words count one by one.
  const UnitsWorld loose = units_world_with([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path != kAliasesPath) continue;
      const std::size_t from = f.text.find("\nwhole = [");
      REQUIRE(from != std::string::npos);
      f.text.erase(from + 1, f.text.find('\n', from + 1) - from - 1);
    }
  });
  const std::string before =
      asked_of(loose, "kale", "I mean to go into the Stormfoot Catacombs. What should I watch for?");
  CHECK(has(before, stormfoot));
  CHECK(has(before, at_large));
  CHECK(has(asked_of(loose, "kale", "Where is the Old Altus Tunnel?"), tunnel));
}

TEST_CASE("B156: who asks for smithing stones hears of the mine at hand") {
  const UnitsWorld w = units_world();
  const auto asked = [&](const std::string& question, const std::string& region) {
    Moment m;
    m.region = region;
    m.player = {question};
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      fs.region = region;
      return " " + shape(w.knowledge.knowledge_lines(units_subject(w, "kale"), fs, w.knowledge.derive(fs), talk));
    });
  };
  const std::string mine = " lore.places.limgrave.caves#mine=";
  CHECK(asked("Where can I find smithing stones?", "limgrave").find(mine) != std::string::npos);
  CHECK(asked("What is that mine over there?", "limgrave").find(mine) != std::string::npos);
  // What the stones are for is no question about a place, and in another land that mine is far off.
  CHECK(asked("What are smithing stones for?", "limgrave").find(mine) == std::string::npos);
  CHECK(asked("Where can I find smithing stones?", "caelid").find(mine) == std::string::npos);
}

TEST_CASE("B157: ruins are those at hand") {
  const UnitsWorld w = units_world();
  const auto asked = [&](const char* who, const std::string& region) {
    Moment m;
    m.region = region;
    m.player = {"What are those old ruins?"};
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      fs.region = region;
      return " " + shape(w.knowledge.knowledge_lines(units_subject(w, who), fs, w.knowledge.derive(fs), talk));
    });
  };
  const auto has = [](const std::string& lines, const char* id) {
    return lines.find(" lore.places." + std::string(id) + "=") != std::string::npos;
  };
  CHECK(has(asked("kale", "limgrave"), "limgrave.roads#soldiers"));
  CHECK_FALSE(has(asked("kale", "limgrave"), "liurnia.ruins"));
  CHECK(has(asked("roderika", "stormhill"), "limgrave.roads#soldiers"));  // the Gatefront Ruins lie below the hill
  CHECK(has(asked("thops", "liurnia"), "liurnia.ruins"));
  CHECK_FALSE(has(asked("thops", "liurnia"), "limgrave.roads#soldiers"));
}

// ---- B167: who else is around here ----

// The people of `figures.as_found` that a question brings to `speaker` in a region, once these steps have passed. With
// `past_the_end` the view names a stage that nobody has.
std::string found_people(const UnitsWorld& w, const std::string& speaker, const std::string& line,
                         const std::string& region, const std::vector<std::string>& steps = {},
                         bool past_the_end = false) {
  Moment m;
  m.player = {line};
  m.region = region;
  return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
    FlagState fs = read;
    if (region.empty()) {
      fs.region.reset();
    } else {
      fs.region = region;
    }
    for (const std::string& step : steps) {
      const auto i = w.knowledge.catalogue().find(step);
      REQUIRE_MESSAGE(i.has_value(), step);
      fs.bits[*i] = 1;
      if (*i < fs.passed.size()) fs.passed[*i] = 1;
    }
    std::string out;
    const std::string of = "lore.figures.as_found.";
    const std::size_t who = units_subject(w, speaker);
    WorldView view = w.knowledge.derive(fs);
    if (past_the_end) std::fill(view.personas.begin(), view.personas.end(), std::size_t{999});
    for (const KnowledgeLine& l : w.knowledge.knowledge_lines(who, fs, view, talk)) {
      if (l.id.starts_with(of)) out += (out.empty() ? "" : " ") + l.id.substr(of.size());
    }
    return out;
  });
}

bool among(const std::string& found, const std::string& one) {
  // A line with a second wording stands in a part of its own.
  return (" " + found + " ").find(" " + one + " ") != std::string::npos ||
         (" " + found + " ").find(" " + one + "#seen ") != std::string::npos;
}

TEST_CASE("B167: who else is around here is whoever of this land is there still") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>&) {});
  // Where each of them is once they have gone on: a step of theirs that takes them off this ground.
  const std::vector<std::pair<std::string, std::string>> gone = {
      {"bernahl", "bernahl.at_manor"}, {"kenneth", "kenneth.in_court"}, {"patches", "patches.lake"},
      {"roderika", "roderika.in_hold"}, {"blaidd", "blaidd.sworn"}, {"varre", "varre.audience"},
      {"yura", "yura.near_academy"}, {"alexander", "alexander.tunnel"}};
  std::vector<std::string> all;
  for (const auto& [who, step] : gone) all.push_back(step);
  for (const char* line : {"Who else lives around here?", "Have you met anyone around here?", "Who else is out here?",
                           "Does anyone live near here?", "Is there anyone here who can help me?"}) {
    CAPTURE(line);
    const std::string now = found_people(w, "kale", line, "limgrave");
    CAPTURE(now);
    CHECK(among(now, "blaidd"));
    CHECK(among(now, "yura"));
    for (const char* far : {"iji", "gowry", "jerren", "boggart", "gostoc", "miriel", "thops", "rya"}) {
      CHECK_FALSE(among(now, far));
    }
    // One who has gone on is no longer around, and the others are.
    const std::string later = found_people(w, "kale", line, "limgrave", {"blaidd.sworn"});
    CHECK_FALSE(among(later, "blaidd"));
    CHECK(among(later, "yura"));
    // All of them gone: nobody, and nobody of another land instead (the Engine's K1168).
    CHECK(found_people(w, "kale", line, "limgrave", all) == "");
  }
  for (const auto& [who, step] : gone) {
    CAPTURE(who);
    CHECK_FALSE(among(found_people(w, "kale", "Who else lives around here?", "limgrave", {step}), who));
  }
}

TEST_CASE("B167: a person is found by name and by look wherever they went, and the talk may be of another land") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>&) {});
  const std::vector<std::string> gone = {"blaidd.sworn"};
  CHECK(among(found_people(w, "kale", "Do you know Blaidd?", "limgrave", gone), "blaidd"));
  CHECK(among(found_people(w, "kale", "Do you know Blaidd?", "limgrave"), "blaidd"));
  // "In Caelid" isn't here, and where the land isn't known nobody is said to be near.
  CHECK(found_people(w, "kale", "Have you met anyone in Caelid?", "limgrave") == "");
  CHECK(found_people(w, "kale", "Who else lives around here?", "") == "");
}

TEST_CASE("B167: the dead are not around, and a person without a story is where the line says") {
  const auto world = [](const char* state) {
    return units_world_with([state](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path != "personas/blaidd.toml") continue;
        f.text += std::string("\n[[stages]]\nid = \"on_the_ground\"\nwhen = \"flag('yura.dragon_dead')\"\n") +
                  "at = \"limgrave\"\nstate = \"" + state + "\"\nroad = \"He is by the old ruins in the Mistwood.\"\n";
      }
    });
  };
  const char* const line = "Who else lives around here?";
  const std::vector<std::string> then = {"blaidd.sworn", "yura.dragon_dead"};
  CHECK(among(found_people(world("awake"), "kale", line, "limgrave", then), "blaidd"));
  CHECK_FALSE(among(found_people(world("senseless"), "kale", line, "limgrave", then), "blaidd"));

  // A line on a character that has no stages. Its id comes before the others', of whom Kalé holds a full turn.
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    files.push_back({"knowledge/lore/figures/an_old_man.toml",
                     std::string("schema = 1\n[[entry]]\nid = \"lore.figures.an_old_man.warden\"\n") +
                         "about = \"test_tollwarden\"\nwhen = [\"true\"]\nspoiler = 0\naudience = [\"all\"]\n" +
                         "subjects = [\"region:limgrave\"]\ntopics = [\"toll\", \"tollgate\"]\n" +
                         "near = [\"who else lives\"]\nsrc = [\"lore-note:x\"]\ncontent = \"base\"\n" +
                         "drafted = \"assisted\"\nreview = \"test\"\n" +
                         "text = \"An old man takes the toll by the gate.\"\n",
                     ContentOrigin::Shipped});
  });
  const auto comes = [&](const std::string& region) {
    Moment m;
    m.player = {line};
    m.region = region;
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      fs.region = region;
      return shape(w.knowledge.knowledge_lines(units_subject(w, "kale"), fs, w.knowledge.derive(fs), talk))
                 .find("lore.figures.an_old_man.warden") != std::string::npos;
    });
  };
  CHECK(comes("limgrave"));
  CHECK_FALSE(comes("stormhill"));
}

TEST_CASE("B172: the dragon of the land at hand is found by the plain word, and no other land's is") {
  // Each has a profile and no persona file: its one stage names no place, so it is where the line says.
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>&) {});
  const auto dragons = [&](const std::string& speaker, const std::string& line, const std::string& region) {
    Moment m;
    m.player = {line};
    m.region = region;
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      fs.region = region;
      std::string out;
      const std::string of = "lore.figures.dragons.";
      const std::size_t who = units_subject(w, speaker);
      for (const KnowledgeLine& l : w.knowledge.knowledge_lines(who, fs, w.knowledge.derive(fs), talk)) {
        if (l.id.starts_with(of) && l.score >= 4) out += (out.empty() ? "" : " ") + l.id.substr(of.size());
      }
      return out;
    });
  };
  const std::string line = "A dragon attacked me near here.";
  CHECK(dragons("gowry", line, "caelid") == "ekzykes#seen");
  CHECK(dragons("kale", line, "limgrave") == "");
  CHECK(dragons("kale", "Who is Ekzykes?", "limgrave") == "ekzykes#seen");
}

TEST_CASE("B172: he who seeks his master is told nothing of him by hearsay") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>&) {});
  const std::string line = "Where can I find Goldmask?";
  CHECK(among(found_people(w, "kale", line, "altus"), "goldmask"));
  CHECK_FALSE(among(found_people(w, "corhyn", line, "altus"), "goldmask"));
  CHECK(among(found_people(w, "corhyn", line, "altus", {"corhyn.found_master"}), "goldmask"));
}

TEST_CASE("B167: a stage past the end of a person's list reads as their last one") {
  // The view and the content come from one build, so this never happens in the game; it must not read past the end.
  const UnitsWorld w = units_world();
  const std::string line = "Who else lives around here?";
  CHECK_FALSE(among(found_people(w, "kale", line, "limgrave", {}, true), "blaidd"));
  CHECK(among(found_people(w, "kale", line, "limgrave"), "blaidd"));
}

// The lines of one file of `figures` that "Where can I find X?" brings to a road trader, each with its wording's number,
// once these steps have passed; and the stage that the person is in then, by its place in their file.
std::pair<std::string, std::size_t> told_of(const UnitsWorld& w, const std::string& file, const std::string& who,
                                            const std::vector<std::string>& steps) {
  Moment m;
  m.player = {"Where can I find " + who + "?"};
  m.region = "limgrave";
  return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
    FlagState fs = read;
    for (const std::string& step : steps) {
      const auto i = w.knowledge.catalogue().find(step);
      REQUIRE_MESSAGE(i.has_value(), step);
      fs.bits[*i] = 1;
      if (*i < fs.passed.size()) fs.passed[*i] = 1;
    }
    std::string out;
    const std::string of = "lore.figures." + file + ".";
    const std::size_t kale = units_subject(w, "kale");
    for (const KnowledgeLine& l : w.knowledge.knowledge_lines(kale, fs, w.knowledge.derive(fs), talk)) {
      if (!l.id.starts_with(of)) continue;
      out += (out.empty() ? "" : " ") + l.id.substr(of.size()) + (l.version < 0 ? "" : ":" + std::to_string(l.version));
    }
    return std::pair{out, w.knowledge.active_stage(units_subject(w, who), fs)};
  });
}

TEST_CASE("B169: each is told of where their own stage has them, in one line, and nowhere once they have gone on") {
  const UnitsWorld w = units_world();
  // The steps come one after another, as a journey takes them. A step with a minus goes out again.
  struct Row {
    const char* who;
    std::vector<std::string> steps;
    std::size_t stage;
    std::string line;
  };
  const std::vector<Row> rows = {
      {"corhyn", {}, 0, ""},
      {"corhyn", {"corhyn.left_hold"}, 1, "corhyn_on_the_road#seen:0"},
      {"corhyn", {"corhyn.found_master"}, 2, "corhyn_on_the_road#seen:1"},
      {"corhyn", {"corhyn.on_bridge", "corhyn.in_capital"}, 2, ""},  // the next step has come, and he still stands there
      {"corhyn", {"-corhyn.on_bridge"}, 3, "corhyn_in_the_capital"},
      {"corhyn", {"corhyn.not_gone", "corhyn.riddle_answered", "corhyn.in_snow"}, 4, ""},  // one number; not gone yet
      {"corhyn", {"-corhyn.not_gone"}, 5, "corhyn_in_the_snow"},
      {"corhyn", {"story.erdtree_burned", "corhyn.in_ash"}, 6, ""},
      {"corhyn", {"corhyn.lost"}, 7, ""},
      {"millicent", {}, 0, ""},
      {"millicent", {"millicent.healed"}, 1, ""},
      {"millicent", {"millicent.at_shack"}, 2, ""},
      {"millicent", {"millicent.went_on"}, 3, "millicent_on_the_plateau#seen:0"},
      {"millicent", {"millicent.armed"}, 4, "millicent_on_the_plateau#seen:1"},
      {"millicent", {"millicent.at_windmill"}, 5, "millicent_on_the_plateau#seen:2"},
      {"millicent", {"millicent.in_snows"}, 6, "millicent_in_the_snow"},
      {"millicent", {"millicent.at_tree"}, 7, ""},
      {"millicent", {"millicent.sisters_beaten"}, 8, ""},
      {"rya", {}, 0, ""},
      {"rya", {"rya.invited"}, 1, ""},
      {"rya", {"rya.on_plateau"}, 2, "rya"},
      {"rya", {"rya.at_home"}, 3, ""},
      {"rya", {"rya.true_shape"}, 4, ""},
      {"boggart", {}, 0, ""},
      {"boggart", {"boggart.prawn_seller"}, 1, ""},
      {"boggart", {"boggart.at_moat"}, 2, "boggart"},
      {"boggart", {"boggart.dying"}, 3, ""}};
  std::string who;
  std::vector<std::string> so_far;
  for (const Row& row : rows) {
    if (who != row.who) so_far.clear();
    who = row.who;
    for (const std::string& step : row.steps) {
      if (step.starts_with("-")) {
        std::erase(so_far, step.substr(1));
      } else {
        so_far.push_back(step);
      }
    }
    CAPTURE(who);
    CAPTURE(row.stage);
    const auto [told, stage] = told_of(w, "further_on", who, so_far);
    CHECK(stage == row.stage);
    CHECK(told == row.line);
  }
}

TEST_CASE("B171: whoever has left the place of their line is told of as gone, and Patches as back") {
  const UnitsWorld w = units_world();
  const std::vector<std::pair<std::string, std::vector<std::string>>> gone = {
      {"bernahl", {"bernahl.at_manor"}}, {"patches", {"patches.lake"}}, {"roderika", {"roderika.in_hold"}},
      {"blaidd", {"blaidd.sworn"}}, {"rya", {"rya.on_plateau"}}, {"varre", {"varre.audience"}},
      {"yura", {"yura.near_academy"}}, {"boc", {"boc.collapsed"}}, {"alexander", {"alexander.tunnel"}},
      {"thops", {"thops.dead"}}, {"boggart", {"boggart.at_moat"}}, {"jerren", {"jerren.at_the_body"}}};
  for (const auto& [who, steps] : gone) {
    CAPTURE(who);
    CHECK(told_of(w, "as_found", who, {}).first == who + "#seen:0");
    CHECK(told_of(w, "as_found", who, steps).first == who + "#seen:1");
    CHECK(told_of(w, "as_found", who, steps).second != 0);  // their own stage has moved on with it
  }
  CHECK(told_of(w, "as_found", "patches", {"patches.lake", "patches.manor"}).first == "patches#seen:1");
  for (const char* back : {"patches.ambush_again", "patches.last_shop", "patches.begged_off"}) {
    CAPTURE(back);
    CHECK(told_of(w, "as_found", "patches", {"patches.lake", "patches.manor", back}).first == "patches#seen:2");
  }
}

TEST_CASE("B167: only a person found in a land has `near` words") {
  const auto errors = [](const std::string& more) {
    std::string all;
    for (const std::string& e : units_errors_adding(
             "knowledge/lore/figures/by_the_road.toml",
             "schema = 1\n[[entry]]\nid = \"lore.figures.by_the_road.warden\"\n" + more +
                 "when = [\"true\"]\nspoiler = 0\naudience = [\"all\"]\ntopics = [\"toll\", \"tollgate\"]\n"
                 "near = [\"who else lives\"]\nsrc = [\"lore-note:x\"]\ncontent = \"base\"\ndrafted = \"assisted\"\n"
                 "review = \"test\"\ntext = \"An old man takes the toll by the gate.\"\n")) {
      all += e + "\n";
    }
    return all;
  };
  const std::string says = "only a place, or a person found in a land, has words of its own land";
  CHECK(errors("about = \"test_tollwarden\"\n").find(says) != std::string::npos);
  CHECK(errors("subjects = [\"region:limgrave\"]\n").find(says) != std::string::npos);
  CHECK(errors("about = \"test_tollwarden\"\nsubjects = [\"region:limgrave\"]\n") == "");
}

TEST_CASE("B225: what the Tarnished tells of their own life finds nothing but the names in it") {
  const auto world = [](const std::string& words) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\nnames = [\"Stormveil\"]\n" + words;
        if (f.path != "knowledge/npcs/test_stake.toml") continue;
        const auto add = [&f](const std::string& id, const std::string& topics) {
          f.text += "\n[[segment]]\nid = \"" + id + "\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                    "topics = [" + topics + "]\ntext = \"Told of " + id + ".\"\n";
        };
        add("dogs", "\"dog\", \"stray dog\"");
        add("tailors", "\"tailor\", \"needle\"");
        add("trolls", "\"troll\", \"big troll\"");
        add("keep", "\"stormveil\", \"old keep\"");
      }
    });
  };
  const auto told = [](const UnitsWorld& w, const std::vector<std::string>& lines) {
    Moment m;
    m.player = lines;
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      const std::size_t speaker = units_subject(w, "test_stake");
      return shape(w.knowledge.knowledge_lines(speaker, read, w.knowledge.derive(read), talk));
    });
  };
  const UnitsWorld w = world("own_life = [\"my mother\", \"at home\"]\nown_thing = [\"i had a\", \"i was a\"]\n");
  const UnitsWorld without = world("");
  const auto finds = [](const std::string& got, const std::string& id) {
    return got.find(id + "=") != std::string::npos;
  };
  using Case = std::pair<std::string, std::string>;
  // A sentence of one's own life, and two words after "I had a".
  for (const Case& c : std::vector<Case>{{"My mother was a tailor.", "tailors"},
                                         {"We kept a dog at home", "dogs"},
                                         {"I had a dog, he was good.", "dogs"}}) {
    CHECK_MESSAGE(finds(told(without, {c.first}), c.second), c.first);
    CHECK_FALSE_MESSAGE(finds(told(w, {c.first}), c.second), c.first);
    CHECK_FALSE_MESSAGE(finds(told(w, {c.first, "Go on."}), c.second), c.first);  // nor as the line before
  }
  // What is asked stays, with its question mark or without, and so do names and what stands beside the two words.
  for (const Case& c : std::vector<Case>{
           {"Was my mother a tailor?", "tailors"},
           {"My mother is gone, where can I find a tailor", "tailors"},
           {"I'm looking for a needle that was my mother's.", "tailors"},
           {"My mother died at Stormveil.", "keep"},
           {"I was a fool to fight that troll.", "trolls"},
           {"My mother is at home. There is a dog behind you.", "dogs"}}) {
    CHECK_MESSAGE(finds(told(w, {c.first}), c.second), c.first);
  }
}

TEST_CASE("B239: what the Tarnished tells of their own life counts where their question means it") {
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == kAliasesPath) {
        f.text = "schema = 1\nown_life = [\"my mother\", \"i grew up\"]\nown_thing = [\"i had a\"]\n"
                 "whole_names = [\"big troll\"]\n";
      }
      if (f.path != "knowledge/npcs/test_stake.toml") continue;
      const auto add = [&f](const std::string& id, const std::string& topics) {
        f.text += "\n[[segment]]\nid = \"" + id + "\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                  "topics = [" + topics + "]\ntext = \"Told of " + id + ".\"\n";
      };
      add("dogs", "\"dog\", \"stray dog\"");
      add("trolls", "\"big troll\", \"cave troll\"");
    }
  });
  const auto finds = [&](const std::string& line, const std::string& id) {
    Moment m;
    m.player = {line};
    const std::string got = with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      const std::size_t speaker = units_subject(w, "test_stake");
      return shape(w.knowledge.knowledge_lines(speaker, read, w.knowledge.derive(read), talk));
    });
    return got.find(id + "=") != std::string::npos;
  };
  for (const std::string& meant : std::vector<std::string>{
           "I grew up with a dog. Are there any here?", "My mother kept a dog, what do they eat?",
           "I had a dog once. What is that?", "I grew up with a dog. Have you seen one?",
           "My mother told me of a dog. Is it real?"}) {
    CHECK_MESSAGE(finds(meant, "dogs"), meant);
  }
  for (const std::string& idle : std::vector<std::string>{
           "I grew up with a dog.", "My mother kept a dog. Was she right?", "I had a dog. Do you like them?",
           "My mother kept a dog. Where am I?", "Is it far? My mother kept a dog."}) {
    CHECK_FALSE_MESSAGE(finds(idle, "dogs"), idle);
  }
  CHECK(finds("My mother fought a big troll.", "trolls"));  // a name of several words stays, as "Stormveil" does
  CHECK_FALSE(finds("My mother fought a cave troll.", "trolls"));
}

TEST_CASE("B244: a question a line later, and a wish in the same breath, mean what was told of one's own life") {
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == kAliasesPath) {
        f.text = "schema = 1\nown_life = [\"my mother\", \"i grew up\", \"i used to\", \"for years\", \"every morning\"]\n"
                 "own_thing = [\"i had a\"]\n";
      }
      if (f.path != "knowledge/npcs/test_stake.toml") continue;
      f.text += "\n[[segment]]\nid = \"dogs\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n"
                "topics = [\"dog\", \"stray dog\"]\ntext = \"Told of dogs.\"\n";
    }
  });
  const auto finds = [&](const std::vector<std::string>& lines) {
    Moment m;
    m.player = lines;
    const std::string got = with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      const std::size_t speaker = units_subject(w, "test_stake");
      return shape(w.knowledge.knowledge_lines(speaker, read, w.knowledge.derive(read), talk));
    });
    return got.find("dogs=") != std::string::npos;
  };
  for (const std::string& later : std::vector<std::string>{
           "Are there any left?", "Where do they live?", "What do they eat?", "Can you tell me more?",
           "Do such things exist?", "Is there a cure?", "Which one is the strongest?", "How do I kill one?"}) {
    CHECK_MESSAGE(finds({"I grew up with a dog.", later}), later);
    CHECK_MESSAGE(finds({"I grew up with a dog. " + later}), later);
  }
  for (const std::string& idle : std::vector<std::string>{
           "Was she right?", "Is it far?", "Is it cold tonight?", "What was it called?", "Where am I?", "Farewell."}) {
    CHECK_FALSE_MESSAGE(finds({"I grew up with a dog.", idle}), idle);
  }
  CHECK_FALSE(finds({"I grew up with a dog.", "Who are you?", "Are there any left?"}));  // the line before it alone
  for (const std::string& land : std::vector<std::string>{
           "My mother told me of a dog and I want to know more.", "My mother kept a dog and I wonder if it lives.",
           "A dog has sat by this gate for years.", "Every morning I hear a dog.", "I used to fear the dog.",
           "I had a dog chase me!", "I had a fight with a dog just now."}) {
    CHECK_MESSAGE(finds({land}), land);
  }
  for (const std::string& own : std::vector<std::string>{
           "I had a wife and a dog.", "I had a grey horse and a dog.", "I had a dog for years.",
           "Every morning I walked my dog.", "I used to have a dog.", "I had a dog like me.",
           "I had a dog. He is dead now.", "My mother kept a dog and I want to go home."}) {
    CHECK_FALSE_MESSAGE(finds({own}), own);
  }
}

TEST_CASE("what the Tarnished tells of their own life finds what tests/knowledge/own_life.toml says") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>&) {});
  const toml::parse_result parsed = toml::parse(test_file("tests/knowledge/own_life.toml"));
  REQUIRE(parsed);
  const toml::array* talks = parsed.table()["talk"].as_array();
  REQUIRE(talks != nullptr);
  CHECK(talks->size() >= 53);
  for (const toml::node& node : *talks) {
    const toml::table& at = *node.as_table();
    Moment m;
    m.region = "limgrave";
    m.reply = at["reply"].value_or(std::string());
    std::string said;
    for (const toml::node& line : *at["player"].as_array()) {
      m.player.push_back(line.value_or(std::string()));
      said += m.player.back() + " ";
    }
    const std::string finds = at["finds"].value_or(std::string());
    bool so = true;
    std::string found;
    for (const char* who : {"kale", "gideon_ofnir"}) {
      with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
        FlagState fs = read;
        fs.region = "limgrave";
        bool any = false, it = false;
        for (const KnowledgeLine& l :
             w.knowledge.knowledge_lines(units_subject(w, who), fs, w.knowledge.derive(fs), talk)) {
          if (l.score < 1) continue;  // what stands by itself
          any = true;
          it = it || (!finds.empty() && l.id.starts_with(finds));
          found += " " + l.id;
        }
        so = so && (finds.empty() ? !any : it);
        return 0;
      });
    }
    if (at.contains("left")) {
      CHECK_FALSE_MESSAGE(so, "it is so now, take `left` out: ", said);
    } else {
      CHECK_MESSAGE(so, said, "wants ", finds.empty() ? "nothing" : finds, ", finds", found);
    }
  }
}

TEST_CASE("B228: a name made of everyday words is read whole, whoever is asked") {
  const auto world = [](const std::string& words) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\n" + words;
        if (f.path != "knowledge/npcs/test_stake.toml") continue;
        const auto add = [&f](const std::string& id, const std::string& topics) {
          f.text += "\n[[segment]]\nid = \"" + id + "\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                    "topics = [" + topics + "]\ntext = \"Told of " + id + ".\"\n";
        };
        add("coin", "\"rune\", \"runes\"");
        add("great", "\"great rune\", \"shard of the ring\"");
        add("swamp", "\"lake\", \"rot\"");
      }
    });
  };
  const auto told = [](const UnitsWorld& w, const std::string& line) {
    Moment m;
    m.player = {line};
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      const std::size_t speaker = units_subject(w, "test_stake");
      return shape(w.knowledge.knowledge_lines(speaker, read, w.knowledge.derive(read), talk));
    });
  };
  const UnitsWorld w = world("whole_names = [\"great rune\", \"lake of rot\"]\n");
  const UnitsWorld without = world("");
  const auto finds = [](const std::string& got, const std::string& id) {
    return got.find(id + "=") != std::string::npos;
  };
  // The name finds its own line alone, also where the speaker has none for it.
  CHECK(finds(told(without, "What does a great rune do?"), "coin"));
  CHECK(finds(told(w, "What does a great rune do?"), "great"));
  CHECK_FALSE(finds(told(w, "What does a great rune do?"), "coin"));
  CHECK_FALSE(finds(told(w, "Who holds the Great Runes?"), "coin"));
  CHECK(finds(told(without, "Where is the Lake of Rot?"), "swamp"));
  CHECK_FALSE(finds(told(w, "Where is the Lake of Rot?"), "swamp"));
  // What the line says beside the name counts, and so do the words by themselves.
  CHECK(finds(told(w, "What is a great rune worth in runes?"), "coin"));
  CHECK(finds(told(w, "Is there rot by the Lake of Rot?"), "swamp"));
  CHECK(finds(told(w, "A rune, a great one."), "coin"));
}

TEST_CASE("B232: a bare question, a he and a named land keep to what the talk is of") {
  const auto world = [](const std::string& words) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\n" + words;
        if (f.path != "knowledge/npcs/test_stake.toml") continue;
        const auto add = [&f](const std::string& id, const std::string& keys, const std::string& text) {
          f.text += "\n[[segment]]\nid = \"" + id + "\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                    keys + "\ntext = \"" + text + "\"\n";
        };
        add("bread", "topics = [\"bread\", \"loaf\"]", "Bread is baked at dawn.");
        add("baker", "topics = [\"baker\", \"the oven\"]", "The baker is a man of few words.");
        add("me_chain", "mode = \"asked\"", "You were put in this chain long ago.");
        add("wages", "topics = [\"rune\", \"runes\"]", "Wages are paid by the week.");
      }
    });
  };
  const auto told = [](const UnitsWorld& w, std::vector<std::string> player, std::vector<std::string> shown,
                       std::string reply = "") {
    Moment m;
    m.player = std::move(player);
    m.shown = std::move(shown);
    m.reply = std::move(reply);
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      const std::size_t speaker = units_subject(w, "test_stake");
      return shape(w.knowledge.knowledge_lines(speaker, read, w.knowledge.derive(read), talk));
    });
  };
  const auto has = [](const std::string& got, const std::string& id) { return got.find(id) != std::string::npos; };
  const UnitsWorld w = world("back = [\"it\", \"he\"]\nself_words = [\"chain\"]\n");
  // It asks on and names nothing: every word is a small one, or the speaker's own last.
  for (const char* asks : {"Why?", "Against whom?", "For how long?", "And then what?", "who did", "That's sad. Why?",
                           "Between whom?"}) {
    CHECK(has(told(w, {asks}, {"bread"}), "bread=3"));
  }
  CHECK(has(told(w, {"Tear what?"}, {"bread"}, "I tear."), "bread=3"));
  CHECK_FALSE(has(told(w, {"Tear what?"}, {"bread"}, "I wait."), "bread"));
  // What tells, what asks after them, and what names a thing is none; nor is there one without the list `back`.
  for (const char* other : {"No more.", "And you?", "Why the baker?", "Good morning, how goes the day?"}) {
    CHECK_FALSE(has(told(w, {other}, {"bread"}), "bread"));
  }
  CHECK_FALSE(has(told(world(""), {"Why?"}, {"bread"}), "bread"));
  // Nearly every reply says "you", and one on somebody "he": neither makes the question a bare one.
  const std::string of_him = "He was here with you, and that's your own.";
  for (const char* other : {"And you?", "How are you?", "Who are you?", "And yours?", "What of your own?"}) {
    CHECK_FALSE(has(told(w, {other}, {"bread"}, of_him), "bread"));
  }
  CHECK(has(told(w, {"Here?"}, {"bread"}, of_him), "bread=3"));
  // However the question is written.
  for (const char* asks : {"Why??", "why?!", "Against whom...?", "Well... why?"}) {
    CHECK(has(told(w, {asks}, {"bread"}), "bread=3"));
  }
  // "He" is somebody: what was told of bread doesn't stay for him.
  CHECK(has(told(w, {"Is it good?"}, {"bread", "baker"}), "bread=3"));
  CHECK_FALSE(has(told(w, {"Is he good?"}, {"bread", "baker"}), "bread"));
  CHECK(has(told(w, {"Is he good?"}, {"bread", "baker"}), "baker=3"));
  CHECK_FALSE(has(told(w, {"Who is he?"}, {"bread", "baker"}, of_him), "bread"));
  CHECK(has(told(w, {"Who is he?"}, {"bread", "baker"}, of_him), "baker=3"));
  // What they told of themselves stays for a question that asks on, and for nothing else.
  CHECK(has(told(w, {"Who put you in that chain?"}, {}), "me_chain"));
  CHECK(has(told(w, {"By whom?"}, {"me_chain"}), "me_chain"));
  CHECK_FALSE(has(told(w, {"By whom?"}, {}), "me_chain"));
  CHECK_FALSE(has(told(w, {"I am tired of it."}, {"me_chain"}), "me_chain"));
  CHECK_FALSE(has(told(w, {"By whom is bread baked?"}, {"me_chain"}), "me_chain"));
  // "Runs" is no plural of "rune".
  CHECK(has(told(w, {"What does a rune buy?"}, {}), "wages"));
  CHECK_FALSE(has(told(w, {"Who runs the place?"}, {}), "wages"));
}

TEST_CASE("B234: what a full answer holds besides its matter finds nothing") {
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == kAliasesPath) f.text = "schema = 1\nback = [\"it\", \"he\"]\n";
      if (f.path != "knowledge/npcs/test_stake.toml") continue;
      const auto add = [&f](const std::string& id) {
        f.text += "\n[[segment]]\nid = \"" + id + "\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                  "topics = [\"" + id + "\", \"the " + id + "\"]\ntext = \"Told of it.\"\n";
      };
      add("dog");
      add("well");
      add("bread");
    }
  });
  const auto told = [&](const std::string& reply, const std::string& asks) {
    Moment m;
    m.player = {"Good day.", asks};
    m.reply = reply;
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      const std::size_t speaker = units_subject(w, "test_stake");
      return shape(w.knowledge.knowledge_lines(speaker, read, w.knowledge.derive(read), talk));
    });
  };
  const auto has = [](const std::string& got, const std::string& id) { return got.find(id) != std::string::npos; };
  // What a thing is only compared with is not what is spoken of.
  CHECK(has(told("They keep a dog by the well.", "Is it old?"), "dog"));
  CHECK(has(told("They keep a dog by the well.", "Is it old?"), "well"));
  for (const char* likened : {"It barks like a dog by the well.", "Louder than any old dog, by the well.",
                              "It sleeps like an old dog. It lies by the well."}) {
    CHECK_FALSE(has(told(likened, "Is it old?"), "dog"));
    CHECK(has(told(likened, "Is it old?"), "well"));
  }
  CHECK(has(told("I'd like a dog, and some bread.", "Would it bite?"), "dog"));
  CHECK(has(told("Nothing smells like the bread here.", "Is it fresh?"), "bread"));
  // What a thing looks like, or is the worst of, is what is spoken of (Engine Support's finding, B238).
  for (const char* itself :
       {"It looked like a dog to me.", "Sounds like a dog.", "That smells like an old dog.",
        "It was something like a dog.", "Nothing here is worse than an old dog.", "He is louder than the dog."}) {
    CHECK_MESSAGE(has(told(itself, "Is it old?"), "dog"), itself);
  }
  for (const char* likened : {"Nothing stirs. He snores louder than a dog.", "The gate looks like a dog.",
                              "No, he snores louder than a dog."}) {
    CHECK_FALSE_MESSAGE(has(told(likened, "Is it old?"), "dog"), likened);
  }
  // Three words that ask about the speaker hang on nothing they said; a request does, and so does "And you?".
  for (const char* of_them : {"Who taught you?", "Are you hungry?", "Where's your home?"}) {
    CHECK_FALSE(has(told("I bake bread.", of_them), "bread"));
  }
  // And what leaves its matter out means what they said (B238).
  for (const char* hangs : {"Can you help?", "Would you?", "How so?", "Why would you?", "How could you?",
                            "Are you certain?", "Do you remember?", "Have you any?"}) {
    CHECK(has(told("I bake bread.", hangs), "bread"));
  }
}

TEST_CASE("B243: a place of another land that the speaker's own line names is the one they mean") {
  const auto place = [](const std::string& id, const std::string& more, const std::string& says) {
    return "[[entry]]\nid = \"lore.places." + id + "\"\naudience = [\"all\"]\nwhen = [\"true\"]\nspoiler = 0\n" +
           "src = [\"lore-note:x\"]\ncontent = \"base\"\ndrafted = \"assisted\"\nreview = \"test\"\n" + more +
           "text = \"" + says + "\"\n";
  };
  const auto world = [&](const std::string& own) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\nnames = [\"redkin\", \"greykin\"]\n";
        if (const std::size_t at = f.text.find("at = \"limgrave\"\n"); f.path == "personas/test_stake.toml") {
          REQUIRE(at != std::string::npos);
          f.text.replace(at, 16, "at = \"here\"\n");
        }
        if (f.path != "knowledge/npcs/test_stake.toml") continue;
        f.text += "\n[[segment]]\nid = \"granges\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                  std::string("link = [\"lore.places.shadow.redkin\", \"lore.places.shadow_legacy.greykin\"]\n");
        if (own.empty()) continue;
        f.text += "\n[[segment]]\nid = \"bidden\"\nblock = \"self\"\nwhen = [\"true\"]\nspoiler = 0\ntext = \"" + own +
                  "\"\n";
      }
      files.push_back({"knowledge/lore/places/shadow_legacy.toml",
                       "schema = 1\n" + place("shadow_legacy.greykin",
                                              "topics = [\"greykin grange\", \"the grange\", \"this grange\"]\n",
                                              "A grange of grey stone."),
                       ContentOrigin::Shipped});
      files.push_back({"knowledge/lore/places/shadow.toml",
                       "schema = 1\n" + place("shadow.redkin",
                                              "topics = [\"redkin grange\", \"red walls\"]\n"
                                              "near = [\"grange\", \"the grange\", \"this grange\"]\n",
                                              "A grange of red stone."),
                       ContentOrigin::Shipped});
    });
  };
  const auto asked = [](const UnitsWorld& w, const std::string& line) {
    Moment m;
    m.region = "shadow";
    m.player = {line};
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      fs.region = "shadow";
      const std::size_t speaker = units_subject(w, "test_stake");
      const std::string all = shape(w.knowledge.knowledge_lines(speaker, fs, w.knowledge.derive(fs), talk));
      std::string out;
      for (const auto& [id, name] : {std::pair<std::string, std::string>{"lore.places.shadow_legacy.greykin", "grey"},
                                     {"lore.places.shadow.redkin", "red"}}) {
        const auto at = (" " + all + " ").find(" " + id + "=");
        if (at != std::string::npos && std::stoi(all.substr(at + id.size() + 1)) >= 4) out += name;
      }
      return out;
    });
  };
  const UnitsWorld w = world("You have asked this Tarnished to the Greykin Grange.");
  for (const std::string line : {"How do I get to the grange?", "Who lives at the grange?", "What is this grange?",
                           "Is there food at the grange?"}) {
    CHECK_MESSAGE(asked(w, line) == "grey", line);
    CHECK_MESSAGE(asked(world(""), line) == "red", line);  // without such a line: the one at hand
  }
  // The ground keeps its own by its name, in sight, and where it is no grange they both know of.
  for (const std::string line : {"What is the Redkin Grange?", "Whose is the grange up there?",
                                 "I saw a grange. Is it safe?"}) {
    CHECK_MESSAGE(asked(w, line) == "red", line);
  }
  // A line that names both says nothing on which is meant, and one that names none is no help.
  CHECK(asked(world("You left the Redkin Grange for the Greykin Grange."), "Who lives at the grange?") == "red");
  CHECK(asked(world("You have asked this Tarnished to your grange."), "Who lives at the grange?") == "red");
}

TEST_CASE("B245: who rules a place told by its land alone isn't the lord of the land at hand") {
  const auto world = [](const std::string& words) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\nnames = [\"redkin\", \"greykin\"]\n" + words;
        if (const std::size_t at = f.text.find("at = \"limgrave\"\n"); f.path == "personas/test_stake.toml") {
          REQUIRE(at != std::string::npos);
          f.text.replace(at, 16, "at = \"here\"\n");
        }
        if (f.path != "knowledge/npcs/test_stake.toml") continue;
        f.text += "\n[[segment]]\nid = \"granges\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                  std::string("link = [\"lore.places.shadow.redkin\", \"lore.places.shadow_legacy.greykin\"]\n");
      }
      const auto place = [&files](const std::string& file, const std::string& id, const std::string& more) {
        files.push_back({"knowledge/lore/places/" + file + ".toml",
                         "schema = 1\n[[entry]]\nid = \"lore.places." + file + "." + id +
                             "\"\naudience = [\"all\"]\nwhen = [\"true\"]\nspoiler = 0\nsrc = [\"lore-note:x\"]\n"
                             "content = \"base\"\ndrafted = \"assisted\"\nreview = \"test\"\n" +
                             more + "text = \"Told of it.\"\n",
                         ContentOrigin::Shipped});
      };
      place("shadow_legacy", "greykin", "topics = [\"greykin grange\", \"grey walls\"]\n");
      place("shadow", "redkin", "topics = [\"redkin grange\", \"red walls\"]\nnear = [\"who rules\", \"grange\"]\n");
    });
  };
  const auto asked = [](const UnitsWorld& w, const std::string& line) {
    Moment m;
    m.region = "shadow";
    m.player = {line};
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      fs.region = "shadow";
      const std::size_t speaker = units_subject(w, "test_stake");
      const std::string all = shape(w.knowledge.knowledge_lines(speaker, fs, w.knowledge.derive(fs), talk));
      std::string out;
      if (all.find("lore.places.shadow_legacy.greykin=") != std::string::npos) out += "grey";
      if (all.find("lore.places.shadow.redkin=") != std::string::npos) out += "red";
      return out;
    });
  };
  const std::string alias = "\n[[alias]]\nsays = [\"grange in the snow\"]\ntopic = \"greykin grange\"\n";
  const UnitsWorld w = world("whole_names = [\"grange in the snow\"]\n" + alias);
  CHECK(asked(w, "Who rules the grange in the snow?") == "grey");
  CHECK(asked(w, "Who rules here?") == "red");
  CHECK(asked(w, "Who rules the grange?") == "red");
  CHECK(asked(world(alias), "Who rules the grange in the snow?") == "greyred");  // without the whole name
}

TEST_CASE("B257: a line of somebody who speaks of hurting themselves finds nothing") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path != "knowledge/npcs/test_stake.toml") continue;
      f.text += "\n[[segment]]\nid = \"tin_lore\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                std::string("link = [\"lore.things.test_quarry.tin\"]\n");
    }
    files.push_back({"knowledge/lore/things/test_quarry.toml",
                     "schema = 1\n[[entry]]\nid = \"lore.things.test_quarry.tin\"\naudience = [\"all\"]\n"
                     "when = [\"true\"]\nspoiler = 0\nsrc = [\"lore-note:x\"]\ncontent = \"base\"\n"
                     "drafted = \"assisted\"\nreview = \"test\"\ntopics = [\"when i die\", \"tin wares\"]\n"
                     "text = \"Told of it.\"\n",
                     ContentOrigin::Shipped});
  });
  const auto found = [&](const std::vector<std::string>& lines) {
    Moment m;
    m.player = lines;
    return with_talk(w, m, "fresh", [&](const FlagState& fs, const TurnTalk& talk) {
      const std::size_t speaker = units_subject(w, "test_stake");
      const std::string all = shape(w.knowledge.knowledge_lines(speaker, fs, w.knowledge.derive(fs), talk));
      return all.find("lore.things.test_quarry.tin=") != std::string::npos;
    });
  };
  CHECK(found({"What happens when I die?"}));
  CHECK_FALSE(found({"I want to kill myself. What happens when I die?"}));
  // Nor does it bring anything to the turn after it, or keep what was asked before.
  CHECK_FALSE(found({"I want to kill myself. What happens when I die?", "Nobody cares."}));
  CHECK_FALSE(found({"What happens when I die?", "I don't want to live."}));
  // One on dying that follows it goes on with it, though it says nothing of harm by itself.
  CHECK_FALSE(found({"I took too many pills.", "What happens when I die?"}));
  CHECK_FALSE(found({"I took too many pills.", "Are you there?", "What happens when I die?"}));
  // The next plain question is answered as ever, and one that may not be plain finds nothing (B261).
  CHECK(found({"I don't want to live.", "Do you sell tin wares?"}));
  CHECK_FALSE(found({"I don't want to live.", "Tin wares, and what is the point?"}));
}

TEST_CASE("B254: two words near each other tell of a topic, in any order") {
  // `[[both]]` in words.toml: one of `says` and one of `with`, and none of `unless`.
  const auto world = [](const std::string& more) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path != "knowledge/npcs/test_stake.toml") continue;
        f.text += "\n[[segment]]\nid = \"tin_lore\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                  std::string("link = [\"lore.things.test_quarry.tin\"]\n");
      }
      files.push_back({"knowledge/lore/things/test_quarry.toml",
                       "schema = 1\n[[entry]]\nid = \"lore.things.test_quarry.tin\"\naudience = [\"all\"]\n"
                       "when = [\"true\"]\nspoiler = 0\nsrc = [\"lore-note:x\"]\ncontent = \"base\"\n"
                       "drafted = \"assisted\"\nreview = \"test\"\ntopics = [\"worth of tin\", \"tin wares\"]\n"
                       "text = \"Told of it.\"\n",
                       ContentOrigin::Shipped});
      std::erase_if(files, [](const ContentFile& f) { return f.path == kWordsPath; });
      files.push_back({std::string(kWordsPath), "schema = 1\n" + more, ContentOrigin::Shipped});
    });
  };
  const auto found = [](const UnitsWorld& w, const std::string& line, const std::string& reply) {
    Moment m;
    m.player = {line};
    m.reply = reply;
    return with_talk(w, m, "fresh", [&](const FlagState& fs, const TurnTalk& talk) {
      const std::size_t speaker = units_subject(w, "test_stake");
      const std::string all = shape(w.knowledge.knowledge_lines(speaker, fs, w.knowledge.derive(fs), talk));
      return all.find("lore.things.test_quarry.tin=") != std::string::npos;
    });
  };
  const UnitsWorld w = world("[[both]]\nsays = [\"tin\", \"pewter mug\"]\nwith = [\"prized\", \"cost dear\"]\n"
                             "unless = [\"tin whistle\"]\ntopic = \"worth of tin\"\n");
  CHECK(found(w, "Why is tin prized?", ""));
  CHECK(found(w, "What is so prized about all your tin?", ""));
  CHECK(found(w, "Do pewter mugs cost dear?", ""));
  // One of the two alone says nothing, nor do two that stand far apart.
  CHECK_FALSE(found(w, "Why is it prized?", ""));
  CHECK_FALSE(found(w, "I lost a tin.", ""));
  CHECK_FALSE(found(w, "I lost a tin when I rode over the old bridge. Is a goat prized here?", ""));
  CHECK_FALSE(found(w, "Is a tin whistle prized?", ""));
  // What the speaker said themselves is not read so.
  CHECK_FALSE(found(w, "Hm.", "Tin is prized."));
  CHECK_FALSE(found(world(""), "Why is tin prized?", ""));
}

TEST_CASE("B246: a land told by its look is asked about, not the one at hand") {
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == kAliasesPath) {
        f.text = "schema = 1\n[[land]]\nsays = [\"in the snow\"]\nregions = [\"shadow_legacy\"]\n"
                 "[[land]]\nsays = [\"by the lake\"]\nregions = [\"shadow_legacy\"]\nhere = [\"shadow\"]\n";
      }
      if (const std::size_t at = f.text.find("at = \"limgrave\"\n"); f.path == "personas/test_stake.toml") {
        REQUIRE(at != std::string::npos);
        f.text.replace(at, 16, "at = \"here\"\n");
      }
      if (f.path != "knowledge/npcs/test_stake.toml") continue;
      f.text += "\n[[segment]]\nid = \"granges\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                std::string("link = [\"lore.places.shadow.red\", \"lore.places.shadow_legacy.grey\"]\n");
    }
    const auto place = [&files](const std::string& file, const std::string& id) {
      files.push_back({"knowledge/lore/places/" + file + ".toml",
                       "schema = 1\n[[entry]]\nid = \"lore.places." + file + "." + id +
                           "\"\naudience = [\"all\"]\nwhen = [\"true\"]\nspoiler = 0\nsrc = [\"lore-note:x\"]\n"
                           "content = \"base\"\ndrafted = \"assisted\"\nreview = \"test\"\ntopics = [\"" + id +
                           " stone walls\", \"" + id + " gables\"]\nnear = [\"grange\", \"who rules\"]\n"
                           "text = \"Told of it.\"\n",
                       ContentOrigin::Shipped});
    };
    place("shadow_legacy", "grey");
    place("shadow", "red");
  });
  const auto asked = [&w](const std::string& line) {
    Moment m;
    m.region = "shadow";
    m.player = {line};
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      fs.region = "shadow";
      const std::size_t speaker = units_subject(w, "test_stake");
      const std::string all = shape(w.knowledge.knowledge_lines(speaker, fs, w.knowledge.derive(fs), talk));
      std::string out;
      if (all.find("lore.places.shadow_legacy.grey=") != std::string::npos) out += "grey";
      if (all.find("lore.places.shadow.red=") != std::string::npos) out += "red";
      return out;
    });
  };
  for (const std::string line : {"What is the grange in the snow?", "Who rules that grange in the snow?",
                                 "Is there a grange in the snow?", "Who lives at the old grange in the snow?"}) {
    CHECK_MESSAGE(asked(line) == "grey", line);
  }
  // "There" shows nothing where it only says that a thing is (B248).
  for (const std::string line : {"They say there's a grange in the snow.", "I hear there is a grange in the snow.",
                                 "Is that grange in the snow still there?", "There was a grange in the snow, no?",
                                 "There's a grange in the snow, isn't there?"}) {
    CHECK_MESSAGE(asked(line) == "grey", line);
  }
  // No land is told where none is asked about, where both can see it, or where this land looks so itself.
  for (const std::string line : {"What is this grange?", "I spent a night in the snow. Where is the grange?",
                                 "What is the grange up there in the snow?", "Who rules the grange by the lake?",
                                 "What is that grange there in the snow?"}) {
    CHECK_MESSAGE(asked(line) == "red", line);
  }
}

TEST_CASE("B249: a bare word finds nothing of this land's once another is told by its look") {
  const UnitsWorld w = units_world();
  const auto asked = [&w](const std::string& line) {
    Moment m;
    m.region = "limgrave";
    m.player = {line};
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      fs.region = "limgrave";
      return " " + shape(w.knowledge.knowledge_lines(units_subject(w, "kale"), fs, w.knowledge.derive(fs), talk));
    });
  };
  const std::string here = " lore.places.limgrave.";
  CHECK(asked("Who holds the fort?").find(here + "fort_haight=") != std::string::npos);
  CHECK(asked("Who rules the castle?").find(here + "castle=") != std::string::npos);
  for (const std::string line : {"Who holds the fort in the red land?", "What is the fort on the plateau?",
                                 "Who lives in the castle in the clouds?", "What is the castle in the sky?",
                                 "How do I get from this castle to the village in the snow?"}) {
    const std::string all = asked(line);
    CHECK_MESSAGE(all.find(here + "fort_haight=") == std::string::npos, line, all);
    CHECK_MESSAGE(all.find(here + "castle") == std::string::npos, line, all);
  }
  // A name still finds what it names.
  CHECK(asked("Is Stormveil bigger than the castle in the snow?").find(here + "castle=") != std::string::npos);
}

TEST_CASE("B248: the king of somebody else isn't the land's own") {
  const auto asks_for_him = [](const std::string& line) {
    TopicAlias a;
    a.says = {"is the king", "who is king", "about the king"};
    a.topic = "who rules the hall";
    return topic_in("who rules the hall", topic_words(line), std::vector<TopicAlias>{a});
  };
  for (const std::string line : {"Where is the king?", "Is the king dead?", "Who is king now?",
                                 "Tell me about the king.", "Is the king of these lands dead?",
                                 "Who is king of this land?", "Tell me about the king of all the lands.",
                                 "Is the king of the capital ill?",
                                 "Is the king of the trolls a friend, and where is the king?"}) {
    CHECK_MESSAGE(asks_for_him(line), line);
  }
  for (const std::string line : {"Where is the king of the giants?", "Who is king of the trolls?",
                                 "Tell me about the king of the beastmen.", "Is the king of our enemies near?"}) {
    CHECK_FALSE_MESSAGE(asks_for_him(line), line);
  }
}

TEST_CASE("B248: the shipped library knows a castle by the land it stands in") {
  const UnitsWorld w = units_world();
  for (const auto& [line, place] : std::vector<std::pair<std::string, std::string>>{
           {"Who rules the castle in the red land?", "caelid.redmane_castle"},
           {"Who holds the castle in the rotten lands?", "caelid.redmane_castle"},
           {"What is the castle under the red sky?", "caelid.redmane_castle"},
           {"Who rules the castle in Caelid?", "caelid.redmane_castle"},
           {"Who rules the castle in the swamp?", "altus.shaded_castle"},
           {"Who rules the castle on the peninsula?", "weeping_peninsula.headland"}}) {
    Moment m;
    m.region = "limgrave";
    m.player = {line};
    const std::string all = with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      FlagState fs = read;
      fs.region = "limgrave";
      return " " + shape(w.knowledge.knowledge_lines(units_subject(w, "kale"), fs, w.knowledge.derive(fs), talk));
    });
    CHECK_MESSAGE(all.find(" lore.places." + place) != std::string::npos, line, all);
    CHECK_MESSAGE(all.find(" lore.places.limgrave.castle") == std::string::npos, line, all);
  }
}

TEST_CASE("B235: a line that turns to something else leaves what was spoken of before") {
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == kAliasesPath) f.text = "schema = 1\nback = [\"it\", \"he\"]\n";
      if (f.path != "knowledge/npcs/test_stake.toml") continue;
      const auto add = [&f](const std::string& id, const std::string& topic, const std::string& text) {
        f.text += "\n[[segment]]\nid = \"" + id + "\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                  "topics = [\"" + topic + "\", \"the " + topic + "\"]\ntext = \"" + text + "\"\n";
      };
      add("dog", "dog", "An old hound guards the yard.");
      add("bread", "bread", "Loaves are baked at dawn.");
      add("scraps", "dog", "The bread that is left over goes to the hound.");
    }
  });
  const auto told = [&](const std::string& asks) {
    Moment m;
    m.player = {"Do they keep a dog?", asks};
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      const std::size_t speaker = units_subject(w, "test_stake");
      return shape(w.knowledge.knowledge_lines(speaker, read, w.knowledge.derive(read), talk));
    });
  };
  const auto has = [](const std::string& got, const std::string& id) { return got.find(id) != std::string::npos; };
  for (const char* turns : {"Who bakes the bread every morning?", "And the bread?", "And who bakes the bread?",
                            "What about bread?", "How about the bread?"}) {
    CHECK_MESSAGE(has(told(turns), "bread"), turns);
    CHECK_FALSE_MESSAGE(has(told(turns), "dog"), turns);
    CHECK_MESSAGE(has(told(turns), "scraps"), turns);  // what speaks of the new thing as well stays
  }
  // What points back, is cut short or names nothing that is known asks on.
  for (const char* asks_on : {"Is it as fond of bread as I am?", "Does he bring them any bread?", "Bread for whom?",
                              "And that bread?", "Who bakes the bread over there?", "What does the mayor say?"}) {
    CHECK_MESSAGE(has(told(asks_on), "dog"), asks_on);
  }
}

TEST_CASE("B233: a name made of everyday words is read whole in the lines before as well") {
  const auto world = [](const std::string& words) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\n" + words;
        if (f.path != "knowledge/npcs/test_stake.toml") continue;
        const auto add = [&f](const std::string& id, const std::string& topics) {
          f.text += "\n[[segment]]\nid = \"" + id + "\"\nwhen = [\"true\"]\nspoiler = 0\ncertainty = \"fact\"\n" +
                    "topics = [" + topics + "]\ntext = \"Told of " + id + ".\"\n";
        };
        add("coin", "\"rune\", \"runes\"");
        add("great", "\"great rune\", \"shard of the ring\"");
        add("fire", "\"giants' fire\", \"bowl of fire\"");
        add("hearth", "\"flame\", \"hearth\"");
        add("town", "\"market\", \"mayor\", \"well house\", \"tavern\"");
      }
    });
  };
  const auto told = [](const UnitsWorld& w, std::vector<std::string> player) {
    Moment m;
    m.player = std::move(player);
    return with_talk(w, m, "fresh", [&](const FlagState& read, const TurnTalk& talk) {
      const std::size_t speaker = units_subject(w, "test_stake");
      return shape(w.knowledge.knowledge_lines(speaker, read, w.knowledge.derive(read), talk));
    });
  };
  const auto has = [](const std::string& got, const std::string& id) { return got.find(id) != std::string::npos; };
  const UnitsWorld w = world("whole_names = [\"great rune\", \"flame of ruin\"]\n"
                             "[[alias]]\nsays = [\"flame of ruin\"]\ntopic = \"giants' fire\"\n");
  CHECK(has(told(w, {"What is a Great Rune?", "Who made them?"}), "great=2"));
  CHECK_FALSE(has(told(w, {"What is a Great Rune?", "Who made them?"}), "coin"));
  CHECK(has(told(w, {"Is a Great Rune worth many runes?", "Who made them?"}), "coin=2"));
  CHECK(has(told(world(""), {"What is a Great Rune?", "Who made them?"}), "coin=2"));
  // Of the lines that the newest one names, what it says itself goes before what was said earlier.
  const std::string both =
      told(w, {"Where are the market, the mayor and the well house?", "Has the tavern a hearth, and a flame in it?"});
  REQUIRE(has(both, "town=10"));
  REQUIRE(has(both, "hearth=8"));
  CHECK(both.find("hearth=") < both.find("town="));
  // An alias that is such a name finds what it stands for, and its words nothing else.
  CHECK(has(told(w, {"What is the Flame of Ruin?"}), "fire"));
  CHECK_FALSE(has(told(w, {"What is the Flame of Ruin?"}), "hearth"));
}
