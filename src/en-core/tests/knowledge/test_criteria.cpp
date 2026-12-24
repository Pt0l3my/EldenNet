// The knowledge files' criteria (proposal 0006 §4.4; MEM §6.4 to §6.6, §7.4): lists of which any one opens a level,
// the atoms each kind of file may use, knows(), during() and since(), the library's world() read as knows(), and
// O173's rule that at a spoiler of 2 or more each criterion is verified on its own. Every expected value here is
// written by hand from the proposal's rules and the fixtures, apart from the code. Invented data.
#include <doctest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "units_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

const std::string kStakeFile = "knowledge/npcs/test_stake.toml";
const std::string kWardenFile = "knowledge/npcs/test_tollwarden.toml";

// A file for `npc` with one segment per criteria list (each a TOML array's text), in `block`; `ephemeral`, so that a
// probe may read a state that clears (MEM §5.3).
std::string probe_file(const std::string& npc, const std::vector<std::string>& whens, const std::string& block = "known",
                       bool ephemeral = true) {
  std::string text = "schema = 1\nnpc = \"" + npc + "\"\ndrafted = \"hand\"\nreview = \"fixture\"\n";
  for (std::size_t i = 0; i < whens.size(); ++i) {
    text += "\n[[segment]]\nid = \"p" + std::to_string(i) + "\"\nwhen = " + whens[i] + "\n";
    if (block == "known") text += "mode = \"always\"\ncertainty = \"fact\"\ntext = \"A probe.\"\n";
    if (block == "self") text += "block = \"self\"\ntext = \"You are a probe.\"\n";
    if (block == "news") text += "block = \"news\"\nnews = \"w:star_fallen\"\nspoiler = 1\n";
    if (block != "news" && ephemeral) text += "ephemeral = true\n";
  }
  // The fixture persona's own stake, as its files give it: from `castle_news` on it knows of the castle's fall.
  if (npc == "test_stake") {
    text += "\n[[segment]]\nid = \"castle\"\nblock = \"news\"\nby = \"own\"\nwhen = [\"since('castle_news')\"]\n"
            "news = \"w:castle_fallen\"\nspoiler = 1\n";
  }
  return text;
}

void replace_file(std::vector<ContentFile>& files, const std::string& path, const std::string& text) {
  for (ContentFile& f : files) {
    if (f.path == path) f.text = text;
  }
}

// The fixtures' world with `npc`'s file replaced by a probe of these criteria lists.
UnitsWorld probe_world(const std::string& npc, const std::vector<std::string>& whens) {
  return units_world_with([&](std::vector<ContentFile>& files) {
    replace_file(files, "knowledge/npcs/" + npc + ".toml", probe_file(npc, whens));
  });
}

// What Knowledge::build says of a probe.
std::vector<std::string> probe_errors(const std::string& npc, const std::vector<std::string>& whens, const std::string& block = "known",
                                      bool ephemeral = true) {
  return units_errors([&](std::vector<ContentFile>& files) {
    replace_file(files, "knowledge/npcs/" + npc + ".toml", probe_file(npc, whens, block, ephemeral));
  });
}

const Criteria& probe(const UnitsWorld& w, const std::string& npc, std::size_t i) {
  const NpcKnowledge* n = w.knowledge.knowledge_files().npc(npc);
  REQUIRE(n != nullptr);
  REQUIRE(i < n->segments.size());
  return n->segments[i].when;
}

CriteriaView view_of(const UnitsWorld& w, const std::string& npc, const Criteria& c, const FlagState& fs, std::uint8_t spoiler) {
  return w.knowledge.criteria(c, units_subject(w, npc), fs, w.knowledge.derive(fs), spoiler);
}

// The first criterion's value: a probe of one criterion.
Tri value(const UnitsWorld& w, const std::string& npc, std::size_t i, const FlagState& fs) {
  const CriteriaView v = view_of(w, npc, probe(w, npc, i), fs, 0);
  REQUIRE(v.each.size() == 1);
  return v.each[0];
}

constexpr Tri T = Tri::T;
constexpr Tri F = Tri::F;
constexpr Tri U = Tri::U;

}  // namespace

TEST_CASE("K2: the atoms of a personal file, in three values") {
  // The fixture persona, at the grassland: its own stage knows of the castle's fall.
  const UnitsWorld w = probe_world("test_stake", {
      "[\"true\"]",                                 // 0
      "[\"false\"]",                                // 1
      "[\"flag('story.erdtree_burned')\"]",         // 2
      "[\"boss('godrick')\"]",                      // 3
      "[\"runes >= 2\"]",                           // 4
      "[\"journey >= 2\"]",                         // 5
      "[\"stage('test_stake', 'castle_news')\"]",   // 6
      "[\"knows('castle_fallen')\"]",               // 7
      "[\"knows('capital_ashen')\"]",               // 8
      "[\"region('limgrave')\"]",                   // 9
      "[\"during('waiting')\"]",                    // 10
      "[\"during('castle_news')\"]",                // 11
      "[\"since('waiting')\"]",                     // 12
      "[\"since('castle_news')\"]",                 // 13
      "[\"!boss('godrick') && runes >= 0\"]",       // 14
  });
  const FlagState fresh = units_state(w, "fresh");
  const FlagState godrick = units_state(w, "after_godrick");
  const FlagState two = units_state(w, "two_runes");
  const FlagState ashen = units_state(w, "ashen");
  const FlagState none = w.knowledge.unread();                      // no frame: every alias Unknown
  const FlagState lead = unverified(w, godrick, "boss.godrick");    // the castle's fall, as an unverified lead

  struct Row {
    std::size_t probe;
    Tri fresh, godrick, two, ashen, none, lead;
  };
  // Written by hand. journey is the state's own number and is never Unknown; a state with no frame is on journey 1.
  // knows(): the persona's stage `castle_news` knows of the castle's fall once it holds; the capital's ash (spoiler 3,
  // a far region) reaches the grassland by no path, though it holds at `ashen`. during() and since() read the stage
  // the strict rule settled, so they are never Unknown: under the unverified lead the persona still waits.
  const std::vector<Row> rows = {
      {0, T, T, T, T, T, T},  {1, F, F, F, F, F, F},  {2, F, F, F, T, U, F},  {3, F, T, T, T, U, U},
      {4, F, F, T, T, U, F},  {5, F, F, F, F, F, F},  {6, F, T, T, T, U, U},  {7, F, T, T, T, U, U},
      {8, F, F, F, F, U, F},  {9, U, U, U, U, U, U},  {10, T, F, F, F, T, T}, {11, F, T, T, T, F, F},
      {12, T, T, T, T, T, T}, {13, F, T, T, T, F, F}, {14, T, F, F, F, U, U},
  };
  for (const Row& r : rows) {
    CAPTURE(r.probe);
    CHECK(value(w, "test_stake", r.probe, fresh) == r.fresh);
    CHECK(value(w, "test_stake", r.probe, godrick) == r.godrick);
    CHECK(value(w, "test_stake", r.probe, two) == r.two);
    CHECK(value(w, "test_stake", r.probe, ashen) == r.ashen);
    CHECK(value(w, "test_stake", r.probe, none) == r.none);
    CHECK(value(w, "test_stake", r.probe, lead) == r.lead);
  }

  // journey and region read the state itself.
  FlagState second = fresh;
  second.journey = 2;
  CHECK(value(w, "test_stake", 5, second) == T);
  FlagState here = fresh;
  here.region = "limgrave";
  CHECK(value(w, "test_stake", 9, here) == T);
  here.region = "liurnia";
  CHECK(value(w, "test_stake", 9, here) == F);
}

TEST_CASE("O198: a place entry of the library opens where the Tarnished stands in its region, whatever the progress") {
  const UnitsWorld w = units_world();
  const auto& entries = w.knowledge.knowledge_files().entries;
  const auto drift = std::find_if(entries.begin(), entries.end(),
                                  [](const LoreEntry& e) { return e.id == "lore.places.snowfield.test_drift"; });
  REQUIRE(drift != entries.end());
  const auto open = [&](const FlagState& fs) {
    return w.knowledge.criteria(drift->when, Knowledge::kLand, fs, w.knowledge.derive(fs), drift->spoiler).open;
  };
  FlagState fresh = units_state(w, "fresh");
  CHECK_FALSE(open(fresh));  // no region known: Unknown, so shut
  fresh.region = "snowfield";
  CHECK(open(fresh));
  fresh.region = "liurnia";
  CHECK_FALSE(open(fresh));
  CHECK(open(units_state(w, "two_runes")));  // progress alone still opens it
  // A fixture state says where the Tarnished stands, by a region key of regions.toml.
  CHECK(units_state(w, "lake_no_rune").region == std::optional<std::string>("liurnia"));
  const auto nowhere = w.knowledge.fixture("schema = 1\nstate = \"x\"\nregion = \"nowhere\"\n");
  REQUIRE_FALSE(nowhere.has_value());
  CHECK(nowhere.error() == "region: names no region of regions.toml");
}

TEST_CASE("O207: reached() reads the playthrough's latch of the regions stood in, a self segment's too") {
  const UnitsWorld w = probe_world("test_stake", {
      "[\"reached('caelid')\"]",                   // 0
      "[\"runes >= 2 && reached('altus')\"]",      // 1
  });
  const auto state = [&](const std::string& toml) {
    auto fs = w.knowledge.fixture("schema = 1\nstate = \"x\"\n" + toml);
    REQUIRE_MESSAGE(fs.has_value(), toml);
    return *fs;
  };
  CHECK(value(w, "test_stake", 0, state("")) == U);  // nothing read of where the Tarnished went
  CHECK(value(w, "test_stake", 0, state("reached = [\"limgrave\"]\n")) == F);
  CHECK(value(w, "test_stake", 0, state("reached = [\"limgrave\", \"caelid\"]\n")) == T);
  CHECK(value(w, "test_stake", 0, state("region = \"caelid\"\n")) == T);  // standing there is reaching it
  const FlagState two = units_state(w, "two_runes");  // two Great Runes held, and the plateau not among its regions
  CHECK(value(w, "test_stake", 1, two) == F);
  FlagState far = two;
  far.reached = state("").reached;
  CHECK(value(w, "test_stake", 1, far) == U);
  far.reached = state("reached = [\"altus\"]\n").reached;
  CHECK(value(w, "test_stake", 1, far) == T);
  far.reached = state("reached = [\"liurnia\"]\n").reached;
  CHECK(value(w, "test_stake", 1, far) == F);
  // It only grows, so a self segment in the cached prefix may read it; a key regions.toml lacks is refused.
  CHECK(probe_errors("test_stake", {"[\"reached('caelid')\"]"}, "self").empty());
  const auto bad = probe_errors("test_stake", {"[\"reached('nowhere')\"]"});
  REQUIRE(bad.size() == 1);
  CHECK(bad[0].find("reached() names no region of regions.toml") != std::string::npos);
  const auto listed = w.knowledge.fixture("schema = 1\nstate = \"x\"\nreached = [\"nowhere\"]\n");
  REQUIRE_FALSE(listed.has_value());
  CHECK(listed.error() == "reached: names no region of regions.toml");
  CHECK_FALSE(w.knowledge.fixture("schema = 1\nstate = \"x\"\nreached = \"caelid\"\n").has_value());
}

TEST_CASE("passed() holds once a step has shown this journey, for the game takes its flag back at the next one") {
  const UnitsWorld w = probe_world("test_stake", {
      "[\"passed('blaidd.darriwil')\"]",   // 0
      "[\"!passed('blaidd.darriwil')\"]",  // 1
      "[\"flag('blaidd.darriwil')\"]",     // 2
      "[\"passed('corhyn.left_hold')\"]",  // 3: a step that later ones prove
  });
  const auto state = [&](const std::string& toml) {
    auto fs = w.knowledge.fixture("schema = 1\nstate = \"x\"\n" + toml);
    REQUIRE_MESSAGE(fs.has_value(), toml);
    return *fs;
  };
  const auto values = [&](const FlagState& fs) {
    return std::vector<Tri>{value(w, "test_stake", 0, fs), value(w, "test_stake", 1, fs), value(w, "test_stake", 2, fs)};
  };
  CHECK(values(w.knowledge.unread()) == std::vector<Tri>{U, U, U});
  CHECK(values(state("")) == std::vector<Tri>{F, T, F});
  CHECK(values(state("[flags]\n\"blaidd.darriwil\" = true\n")) == std::vector<Tri>{T, F, T});
  CHECK(values(state("passed = [\"blaidd.darriwil\"]\n")) == std::vector<Tri>{T, F, F});  // he has moved on
  CHECK(value(w, "test_stake", 0, state("unproved = [\"blaidd.darriwil\"]\npassed = [\"blaidd.darriwil\"]\n")) == U);

  // In the game's frames: a step set is told by its number, and that number, kept, says it has passed.
  // (The fixtures' flags are test aliases, read in the eval's realm alone.)
  const auto at = w.knowledge.catalogue().find("blaidd.darriwil"), next = w.knowledge.catalogue().find("blaidd.sworn");
  REQUIRE((at && next));
  const std::string key = "f" + std::to_string(w.knowledge.catalogue().flags[*at].id);
  const WatchList watch = w.knowledge.watch(Realm::Eval, 1);
  const auto frame = [&](std::size_t alias) {
    proto::FlagFrame f;
    f.watch_version = 1;
    f.valid.set();
    const auto id = std::lower_bound(watch.ids.begin(), watch.ids.end(), w.knowledge.catalogue().flags[alias].id);
    REQUIRE(id != watch.ids.end());
    f.bits[static_cast<std::size_t>(id - watch.ids.begin())] = true;
    return f;
  };
  const FlagState first = w.knowledge.from_frame(watch, frame(*at), Realm::Eval, 1);
  CHECK(w.knowledge.steps_set(first) == std::vector<std::string>{key});
  const std::vector<std::string> kept = {"caelid", key};
  const FlagState later = w.knowledge.from_frame(watch, frame(*next), Realm::Eval, 1, {}, kept);
  CHECK(values(later) == std::vector<Tri>{T, F, F});
  CHECK(w.knowledge.steps_set(later) == std::vector<std::string>{"f" + std::to_string(w.knowledge.catalogue().flags[*next].id)});
  CHECK(values(w.knowledge.from_frame(watch, frame(*next), Realm::Eval, 1)) == std::vector<Tri>{F, T, F});
  CHECK(value(w, "test_stake", 3, later) == F);  // read, and never seen set

  // A later step proves the ones it can only come after, for a journey not seen from its start (`proved_by`).
  CHECK(value(w, "test_stake", 3, state("[flags]\n\"corhyn.in_snow\" = true\n")) == T);
  CHECK(value(w, "test_stake", 3, state("unproved = [\"corhyn.left_hold\"]\n[flags]\n\"corhyn.in_snow\" = true\n")) == T);
  CHECK(value(w, "test_stake", 3, state("[flags]\n\"blaidd.sworn\" = true\n")) == F);
  const FlagState last = state("[flags]\n\"diallos.dying\" = true\n");
  for (const char* step : {"diallos.in_jarburg", "diallos.joined"}) {  // through the step between, which is not set either
    CAPTURE(step);
    CHECK(last.past(*w.knowledge.catalogue().find(step)) == T);
    CHECK(last.flag(*w.knowledge.catalogue().find(step)) == F);
  }

  // An outcome stays set, so it is asked with flag(); an alias the catalogue lacks is none.
  auto bad = probe_errors("test_stake", {"[\"passed('boss.godrick')\"]"});
  REQUIRE(bad.size() == 1);
  CHECK(bad[0].find("passed() asks a flag of the kind state") != std::string::npos);
  bad = probe_errors("test_stake", {"[\"passed('no.such_step')\"]"});
  REQUIRE(bad.size() == 1);
  CHECK(bad[0].find("passed() names no alias of the catalogue") != std::string::npos);
  const auto listed = w.knowledge.fixture("schema = 1\nstate = \"x\"\npassed = [\"boss.godrick\"]\n");
  REQUIRE_FALSE(listed.has_value());
  CHECK(listed.error() == "passed: names no flag of the kind state");
}

TEST_CASE("a line that rests on a state which can clear says so, or asks whether it has been (MEM 5.3)") {
  const auto one = [&](const std::string& when, const std::string& block = "known", bool ephemeral = false) {
    return probe_errors("test_stake", {"[\"" + when + "\"]"}, block, ephemeral);
  };
  auto bad = one("flag('corhyn.in_snow')");
  REQUIRE(bad.size() == 1);
  CHECK(bad[0].find("this line vanishes when the state clears: use passed(), or set ephemeral = true") != std::string::npos);
  CHECK(one("boss('godrick') && !(!flag('corhyn.in_snow'))").size() == 1);
  // Not yet so, an outcome, and what has been: none of them lapses.
  CHECK(one("!flag('corhyn.in_snow')").empty());
  CHECK(one("flag('boss.godrick')").empty());
  CHECK(one("passed('corhyn.in_snow')").empty());
  // A segment that is of the moment says so; a news line can't be.
  CHECK(one("flag('corhyn.in_snow')", "known", true).empty());
  CHECK(one("flag('corhyn.in_snow')", "self").size() == 1);
  CHECK(one("flag('corhyn.in_snow')", "self", true).empty());
  bad = one("flag('corhyn.in_snow')", "news");
  REQUIRE(bad.size() == 1);
  CHECK(bad[0].find("when the state clears: use passed()") != std::string::npos);
  CHECK(bad[0].find("ephemeral") == std::string::npos);
}

TEST_CASE("a step made of other flags: seen while they stand so, kept, and Unknown where nobody saw the order") {
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    replace_file(files, "knowledge/npcs/test_stake.toml",
                 probe_file("test_stake", {"[\"flag('melina.burnt')\"]", "[\"passed('melina.burnt')\"]",
                                           "[\"flag('melina.forsaken')\"]", "[\"passed('melina.forsaken')\"]"}));
  });
  const auto values = [&](const FlagState& fs) {
    return std::vector<Tri>{value(w, "test_stake", 0, fs), value(w, "test_stake", 1, fs), value(w, "test_stake", 2, fs),
                            value(w, "test_stake", 3, fs)};
  };
  const auto state = [&](const std::string& toml) {
    auto fs = w.knowledge.fixture("schema = 1\nstate = \"x\"\n" + toml);
    REQUIRE_MESSAGE(fs.has_value(), toml);
    return *fs;
  };
  const std::string burned = "\"story.erdtree_burned\" = true\n", frenzy = "\"story.frenzy\" = true\n";
  CHECK(values(w.knowledge.unread()) == std::vector<Tri>{U, U, U, U});
  CHECK(values(state("")) == std::vector<Tri>{F, F, F, F});
  CHECK(values(state("[flags]\n" + burned)) == std::vector<Tri>{T, T, F, F});
  CHECK(values(state("[flags]\n" + frenzy)) == std::vector<Tri>{F, F, T, T});
  CHECK(values(state("[flags]\n" + burned + frenzy)) == std::vector<Tri>{U, U, U, U});  // which came first?
  CHECK(values(state("passed = [\"melina.burnt\"]\n[flags]\n" + burned + frenzy)) == std::vector<Tri>{F, T, F, F});
  // A flag it is made of can't be read, or it can't be: Unknown, but for what the others rule out.
  CHECK(values(state("unproved = [\"story.frenzy\"]\n[flags]\n" + burned)) == std::vector<Tri>{U, U, U, U});
  CHECK(values(state("unproved = [\"story.frenzy\"]\n")) == std::vector<Tri>{F, F, U, U});
  CHECK(values(state("unproved = [\"melina.burnt\"]\n[flags]\n" + burned)) == std::vector<Tri>{U, U, F, F});
  // A state may say it outright.
  CHECK(values(state("[flags]\n\"melina.burnt\" = true\n")) == std::vector<Tri>{T, T, F, F});

  // In the game's frames it is watched by the flags it is made of, and kept by its alias.
  const Catalogue& c = w.knowledge.catalogue();
  const WatchList watch = w.knowledge.watch(Realm::Eval, 1);
  CHECK(std::find(watch.ids.begin(), watch.ids.end(), 0u) == watch.ids.end());
  const auto frame = [&](const std::vector<std::string>& set) {
    proto::FlagFrame f;
    f.watch_version = 1;
    f.valid.set();
    for (const std::string& alias : set) {
      const auto id = std::lower_bound(watch.ids.begin(), watch.ids.end(), c.flags[*c.find(alias)].id);
      REQUIRE(id != watch.ids.end());
      f.bits[static_cast<std::size_t>(id - watch.ids.begin())] = true;
    }
    return f;
  };
  const auto read = [&](const std::vector<std::string>& set, const std::vector<std::string>& kept) {
    return w.knowledge.from_frame(watch, frame(set), Realm::Eval, 1, {}, kept);
  };
  const FlagState fire = read({"story.erdtree_burned"}, {});
  CHECK(values(fire) == std::vector<Tri>{T, T, F, F});
  CHECK(w.knowledge.steps_set(fire) == std::vector<std::string>{"step_melina_burnt"});
  CHECK(values(read({"story.erdtree_burned", "story.frenzy"}, w.knowledge.steps_set(fire))) == std::vector<Tri>{F, T, F, F});
  const FlagState flame = read({"story.frenzy"}, {});
  CHECK(w.knowledge.steps_set(flame) == std::vector<std::string>{"step_melina_forsaken"});
  CHECK(values(read({"story.erdtree_burned", "story.frenzy"}, w.knowledge.steps_set(flame))) == std::vector<Tri>{F, F, F, T});
  CHECK(values(read({"story.erdtree_burned", "story.frenzy"}, {})) == std::vector<Tri>{U, U, U, U});
  // Test aliases are read in the eval's realm alone, and so is what is made of them.
  CHECK_FALSE(c.read(*c.find("melina.burnt"), Realm::Game));
  CHECK(c.read(*c.find("melina.burnt"), Realm::Eval));
}

TEST_CASE("the tests' flag catalogue names the shipped one's proofs and made steps, row for row") {
  const auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  const auto shipped = Knowledge::build(*pack);
  REQUIRE_MESSAGE(shipped.has_value(), (shipped ? std::string() : describe(shipped.error().front())));
  const UnitsWorld w = units_world();
  const auto proofs = [](const Catalogue& c) {
    std::vector<std::string> out;
    for (const CatalogueFlag& f : c.flags) {
      for (const std::size_t by : f.proved_by) out.push_back(f.alias + " < " + c.flags[by].alias);
      for (const std::size_t of : f.when_set) out.push_back(f.alias + " = " + c.flags[of].alias);
      for (const std::size_t of : f.when_clear) out.push_back(f.alias + " = not " + c.flags[of].alias);
    }
    return out;
  };
  CHECK_FALSE(proofs(shipped->catalogue()).empty());
  CHECK(proofs(shipped->catalogue()) == proofs(w.knowledge.catalogue()));
}

TEST_CASE("O207: reached() asks its region's gate, the event that opens that part of the game, verified") {
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    replace_file(files, "knowledge/npcs/test_stake.toml",
                 probe_file("test_stake", {"[\"reached('altus')\"]", "[\"reached('caelid')\"]", "[\"reached('liurnia')\"]"}));
    for (ContentFile& f : files) {
      if (f.path == std::string(kFloorsFile)) {
        const std::string gates = shipped_gates();
        REQUIRE(f.text.ends_with(gates));
        f.text = f.text.substr(0, f.text.size() - gates.size()) +
                 "\n[[gate]]\nregion = \"altus\"\nwhen   = \"boss('godrick')\"\n\n[[gate]]\nregion = \"caelid\"\nopen   = true\n";
      }
    }
  });
  const auto at = [&](const std::string& name, const std::vector<std::string>& stood) {
    FlagState fs = units_state(w, name);
    auto latch = w.knowledge.fixture("schema = 1\nstate = \"x\"\nreached = [\"" + stood.front() + "\"" +
                                     (stood.size() > 1 ? ", \"" + stood[1] + "\"" : std::string()) + "]\n");
    REQUIRE(latch.has_value());
    fs.reached = latch->reached;
    return fs;
  };
  // Stood on the plateau: its gate's event seen opens it, not yet seen shuts it, and unverified it holds nothing.
  CHECK(value(w, "test_stake", 0, at("after_godrick", {"altus"})) == T);
  CHECK(value(w, "test_stake", 0, at("fresh", {"altus"})) == F);
  CHECK(value(w, "test_stake", 0, unverified(w, at("after_godrick", {"altus"}), "boss.godrick")) == U);
  CHECK(value(w, "test_stake", 0, at("after_godrick", {"limgrave"})) == F);  // not stood there: no gate makes it so
  // An open part asks the latch alone; so does a region whose gate is not set yet (the lint reports it).
  CHECK(value(w, "test_stake", 1, at("fresh", {"caelid"})) == T);
  CHECK(value(w, "test_stake", 2, at("fresh", {"liurnia"})) == T);
}

TEST_CASE("K2: knows() holds only for the NPC that has the news, and no more surely than it holds it") {
  const std::vector<std::string> whens = {
      "[\"knows('castle_fallen')\"]",                                  // 0
      "[\"knows('queen_fallen')\"]",                                   // 1
      "[\"knows('star_fallen')\"]",                                    // 2
      "[\"knows('capital_king_fallen')\"]",                            // 3
      "[\"knows('erdtree_burned')\"]",                                 // 4
      "[\"knows('castle_fallen') && knows('star_fallen')\"]",          // 5: no surer than the weakest it reads
      "[\"knows('castle_fallen')\", \"knows('star_fallen')\"]",        // 6: the surest of those that hold
      "[\"knows('castle_fallen')\", \"true\"]",                        // 7: one that reads no news caps nothing
  };
  const UnitsWorld stake = probe_world("test_stake", whens);
  const UnitsWorld warden = probe_world("test_tollwarden", whens);
  const auto cap = [&](const UnitsWorld& w, const std::string& npc, std::size_t i, const std::string& state) {
    const CriteriaView v = view_of(w, npc, probe(w, npc, i), units_state(w, state), 1);
    return v.open ? v.cap : std::optional<Certainty>{};
  };
  const auto open = [&](const UnitsWorld& w, const std::string& npc, std::size_t i, const std::string& state) {
    return view_of(w, npc, probe(w, npc, i), units_state(w, state), 2).open;
  };
  // The castle's fall: the persona's own stage holds it as fact; the toll-warden, in the castle's own region, has it
  // as the region's talk, a rumour.
  CHECK(cap(stake, "test_stake", 0, "after_godrick") == Certainty::Fact);
  CHECK(cap(warden, "test_tollwarden", 0, "after_godrick") == Certainty::Rumour);
  CHECK_FALSE(open(stake, "test_stake", 0, "fresh"));
  // The queen's fall: the persona's home is the lake country (near, a rumour); the toll-warden has word of the road.
  CHECK(cap(stake, "test_stake", 1, "two_runes") == Certainty::Rumour);
  CHECK(cap(warden, "test_tollwarden", 1, "two_runes") == Certainty::Rumour);
  CHECK_FALSE(open(warden, "test_tollwarden", 1, "after_godrick"));
  // The star: the sky is over the grassland, a fact for both.
  CHECK(cap(stake, "test_stake", 2, "after_radahn") == Certainty::Fact);
  CHECK(cap(warden, "test_tollwarden", 2, "after_radahn") == Certainty::Fact);
  // The capital's king (spoiler 2, a far region) never spreads loose: it holds, and neither has it.
  CHECK_FALSE(open(stake, "test_stake", 3, "after_morgott"));
  CHECK_FALSE(open(warden, "test_tollwarden", 3, "after_morgott"));
  CHECK(view_of(warden, "test_tollwarden", probe(warden, "test_tollwarden", 3), units_state(warden, "after_morgott"), 2).each ==
        std::vector<Tri>{F});
  // The burning: seen in the sky, a fact, though its spoiler is 2.
  CHECK(open(warden, "test_tollwarden", 4, "erdtree_burned"));
  CHECK(cap(warden, "test_tollwarden", 4, "erdtree_burned") == Certainty::Fact);
  // Two pieces of news in one criterion: the weakest. In a list: the surest of those that hold.
  CHECK(cap(warden, "test_tollwarden", 5, "after_radahn") == Certainty::Rumour);
  CHECK(cap(warden, "test_tollwarden", 6, "after_radahn") == Certainty::Fact);
  CHECK(cap(warden, "test_tollwarden", 6, "after_godrick") == Certainty::Rumour);
  CHECK(view_of(warden, "test_tollwarden", probe(warden, "test_tollwarden", 6), units_state(warden, "after_godrick"), 1).holds ==
        std::vector<bool>{true, false});
  CHECK_FALSE(cap(warden, "test_tollwarden", 7, "after_godrick").has_value());
  CHECK(open(warden, "test_tollwarden", 7, "fresh"));
}

TEST_CASE("K2: the library's world() reads as knows() for the NPC that links it") {
  const UnitsWorld w = units_world();
  const KnowledgeFiles& files = w.knowledge.knowledge_files();
  const LoreEntry* ford = files.entry("lore.things.test_bridge.gully_ford");  // ["world('castle_fallen')", "runes >= 2"]
  const LoreEntry* bridge = files.entry("lore.things.test_bridge.toll_bridge");
  REQUIRE(ford != nullptr);
  REQUIRE(bridge != nullptr);
  const Criteria& ashes = bridge->part("watch")->versions[2].when;  // ["world('capital_ashen')"]

  // Fresh: neither criterion holds. After the castle's fall: the first, as surely as each holds the news.
  CriteriaView v = view_of(w, "test_tollwarden", ford->when, units_state(w, "fresh"), 1);
  CHECK(v.each == std::vector<Tri>{F, F});
  CHECK_FALSE(v.open);
  v = view_of(w, "test_tollwarden", ford->when, units_state(w, "after_godrick"), 1);
  CHECK(v.each == std::vector<Tri>{T, F});
  CHECK(v.open);
  CHECK(v.cap == Certainty::Rumour);
  v = view_of(w, "test_stake", ford->when, units_state(w, "after_godrick"), 1);
  CHECK(v.cap == Certainty::Fact);
  // Two runes: both hold, and the one that reads no news caps nothing.
  v = view_of(w, "test_tollwarden", ford->when, units_state(w, "two_runes"), 1);
  CHECK(v.each == std::vector<Tri>{T, T});
  CHECK_FALSE(v.cap.has_value());
  // The capital lies in ash, and the news reaches the grassland by no path: the version stays shut for both.
  for (const char* npc : {"test_tollwarden", "test_stake"}) {
    v = view_of(w, npc, ashes, units_state(w, "ashen"), 3);
    CHECK(v.each == std::vector<Tri>{F});
    CHECK_FALSE(v.open);
  }
  CHECK(w.knowledge.derive(units_state(w, "ashen")).stages.back() == T);  // though it holds in the land
  // What each criterion reads: the highest spoiler of its flags and world stages.
  CHECK(ford->when.reads == std::vector<std::uint8_t>{1, 0});
  CHECK(ashes.reads == std::vector<std::uint8_t>{3});
  CHECK(files.entry("lore.history.test_age.burning")->when.reads == std::vector<std::uint8_t>{2, 2});
}

TEST_CASE("K2: O173: at a spoiler of 2 or more each criterion is verified on its own") {
  const UnitsWorld w = probe_world("test_stake", {
      "[\"flag('story.erdtree_burned')\", \"boss('morgott')\"]",   // 0: a list of two
      "[\"flag('story.erdtree_burned') || boss('morgott')\"]",     // 1: the same two, joined
      "[\"boss('godrick') || boss('rennala')\"]",                  // 2: flags of spoiler 1, joined
      "[\"boss('godrick')\", \"boss('morgott')\"]",                // 3
  });
  const FlagState burned = units_state(w, "erdtree_burned");
  const FlagState lead = unverified(w, burned, "boss.morgott");   // the king's fall, an unverified lead

  // Verified: every form opens.
  for (std::size_t i = 0; i < 4; ++i) CHECK(view_of(w, "test_stake", probe(w, "test_stake", i), burned, 2).open);

  // The list: the verified criterion opens it, the unverified one never does.
  CriteriaView v = view_of(w, "test_stake", probe(w, "test_stake", 0), lead, 2);
  CHECK(v.each == std::vector<Tri>{T, U});
  CHECK(v.holds == std::vector<bool>{true, false});
  CHECK(v.open);
  // Joined by ||, the one criterion is True in three values and holds an unverified flag: it never opens.
  v = view_of(w, "test_stake", probe(w, "test_stake", 1), lead, 2);
  CHECK(v.each == std::vector<Tri>{T});
  CHECK(v.holds == std::vector<bool>{false});
  CHECK_FALSE(v.open);
  // A unit that declares a lower spoiler than its criterion reads is held to what it reads.
  CHECK_FALSE(view_of(w, "test_stake", probe(w, "test_stake", 1), lead, 0).open);
  CHECK(probe(w, "test_stake", 1).reads == std::vector<std::uint8_t>{2});

  // Below spoiler 2 the joined form opens in Unlock mode, as MEM §6.4 has it.
  const FlagState two = units_state(w, "two_runes");
  const FlagState lead1 = unverified(w, two, "boss.rennala");
  v = view_of(w, "test_stake", probe(w, "test_stake", 2), lead1, 1);
  CHECK(v.each == std::vector<Tri>{T});
  CHECK(v.open);
  // A list reads each criterion's own spoiler: the first reads spoiler 1 and opens, whatever the second is.
  v = view_of(w, "test_stake", probe(w, "test_stake", 3), lead, 1);
  CHECK(v.holds == std::vector<bool>{true, false});
  // An unverified flag alone, at any spoiler: Unknown, and shut.
  const FlagState lead2 = unverified(w, burned, "story.erdtree_burned");
  v = view_of(w, "test_stake", probe(w, "test_stake", 0), unverified(w, lead2, "boss.morgott"), 2);
  CHECK(v.each == std::vector<Tri>{U, U});
  CHECK_FALSE(v.open);
}

TEST_CASE("K2: during() and since() over a stage that only restricts, and over an unverified stage") {
  // The fixture persona with a third stage that shows nothing of its own: it only mutes.
  const auto hushed = [](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == "personas/test_stake.toml") f.text += "\n[[stages]]\nid = \"hushed\"\nwhen = \"boss('rennala')\"\nchat = \"mute\"\n";
    }
  };
  const std::vector<std::string> whens = {
      "[\"during('waiting')\"]", "[\"during('castle_news')\"]", "[\"since('castle_news')\"]",
      "[\"since('castle_news') && boss('morgott')\"]",
  };
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    hushed(files);
    replace_file(files, kStakeFile, probe_file("test_stake", whens));
  });
  const std::size_t stake = units_subject(w, "test_stake");
  const FlagState two = units_state(w, "two_runes");  // the castle's lord and the academy's queen fallen

  // The muting stage is the active one, and the content is still the stage before it.
  CHECK(w.knowledge.derive(two).personas[stake] == 2);
  CHECK(value(w, "test_stake", 0, two) == F);
  CHECK(value(w, "test_stake", 1, two) == T);
  CHECK(value(w, "test_stake", 2, two) == T);

  // The queen's fall unverified: the muting stage still hides (Unknown hides), and the content does not move.
  const FlagState queen_lead = unverified(w, two, "boss.rennala");
  CHECK(w.knowledge.derive(queen_lead).personas[stake] == 2);
  CHECK(value(w, "test_stake", 1, queen_lead) == T);

  // The castle's fall unverified, the queen's verified: the muting stage is active, and the stage it would take its
  // content from is not settled, so the persona still waits.
  const FlagState castle_lead = unverified(w, two, "boss.godrick");
  CHECK(w.knowledge.derive(castle_lead).personas[stake] == 2);
  CHECK(value(w, "test_stake", 0, castle_lead) == T);
  CHECK(value(w, "test_stake", 1, castle_lead) == F);
  CHECK(value(w, "test_stake", 2, castle_lead) == F);

  // At a spoiler of 2 or more, since() is verified by what settled the stage.
  const FlagState morgott = units_state(w, "after_morgott");
  CriteriaView v = view_of(w, "test_stake", probe(w, "test_stake", 3), morgott, 2);
  CHECK(v.open);
  // A no-frame state: the base stage, and nothing since.
  const FlagState none = w.knowledge.unread();
  CHECK(value(w, "test_stake", 0, none) == T);
  CHECK(value(w, "test_stake", 2, none) == F);

  // M3 (plan point 7): a stage the NPC's knowledge file names shows something of its own, as one that sets a field of
  // the persona file does. So since('hushed') is taken, and the strict rule then holds that stage too: with the
  // queen's fall unverified it is inactive, where the stage that only muted stayed active (above).
  CHECK_FALSE(w.pack.persona("test_stake")->stages[2].shows);
  const UnitsWorld named = units_world_with([&](std::vector<ContentFile>& files) {
    hushed(files);
    replace_file(files, kStakeFile, probe_file("test_stake", {"[\"since( 'hushed' )\"]", "[\"during('castle_news')\"]"}));
  });
  REQUIRE(named.pack.persona("test_stake")->stages.size() == 3);
  CHECK(named.pack.persona("test_stake")->stages[1].shows);  // named by the probe and by its own stake
  CHECK(named.pack.persona("test_stake")->stages[2].shows);
  CHECK(named.knowledge.derive(two).personas[stake] == 2);
  CHECK(value(named, "test_stake", 0, two) == T);
  CHECK(value(named, "test_stake", 1, two) == F);  // the content stage is `hushed` now
  CHECK(named.knowledge.derive(queen_lead).personas[stake] == 1);
  CHECK(value(named, "test_stake", 0, queen_lead) == F);
  CHECK(value(named, "test_stake", 1, queen_lead) == T);
}

TEST_CASE("K2: each kind of file takes its own atoms, and the rest are refused in fixed words") {
  struct Row {
    const char* npc;
    const char* block;
    const char* when;
    const char* words;
  };
  const std::vector<Row> rows = {
      {"test_stake", "known", "[\"world('castle_fallen')\"]", "a personal file reads knows(), never world()"},
      {"test_stake", "known", "[\"!knows('castle_fallen')\"]", "knows() never stands under ! (W11)"},
      {"test_stake", "known", "[\"!(runes >= 1 || knows('castle_fallen'))\"]", "knows() never stands under ! (W11)"},
      {"test_stake", "known", "[\"knows('castle_risen')\"]", "knows() names no world stage"},
      {"test_stake", "known", "[\"during('leaving')\"]", "during() and since() name a stage of the file's own persona"},
      {"test_stake", "known", "[\"since(2)\"]", "a call takes a quoted name, never a number"},
      {"test_stake", "known", "[\"flag('story.unheard_of')\"]", "flag() names no alias of the catalogue"},
      {"test_stake", "known", "[\"\"]", "when[0]"},
      {"test_stake", "known", "[\"true\", \"runes >=\"]", "segment[0].when[1]: runes and journey take >= and a number"},
      {"test_stake", "self", "[\"region('limgrave')\"]", "a self segment is in the cached prefix, and reads no region()"},
      {"test_stake", "news", "[\"knows('castle_fallen')\"]", "a news segment feeds known(P), and never reads knows()"},
      {"test_tollwarden", "known", "[\"during('waiting')\"]",
       "during() and since() read a persona's own stages, and this profile has none"},
  };
  for (const Row& r : rows) {
    CAPTURE(r.when);
    const auto errors = probe_errors(r.npc, {r.when}, r.block);
    CHECK_MESSAGE(any_has(errors, r.words), joined(errors));
  }
  // What a personal file may use: a self segment reads knows(), a news segment during() and since().
  CHECK(probe_errors("test_stake", {"[\"knows('castle_fallen') && since('castle_news')\"]"}, "self").empty());
  CHECK(probe_errors("test_stake", {"[\"since('castle_news') && region('limgrave')\"]"}, "news").empty());

  // The library: flags, stages and the land's news; no NPC, and never world() under `!`. region() only in a place
  // entry, for the region it is filed under (O198).
  const std::string ford = "knowledge/lore/things/test_bridge.toml";
  const std::string from = "when    = [\"world('castle_fallen')\", \"runes >= 2\"]";
  const std::vector<std::pair<const char*, const char*>> library = {
      {"[\"knows('castle_fallen')\"]", "the library knows no NPC: its world() reads as knows() for each NPC that links it"},
      {"[\"region('limgrave')\"]", "the library reads region() only in a places entry, and only for that entry's own region"},
      {"[\"!world('castle_fallen')\"]", "world() reads as knows() in the library, and never stands under ! (W11)"},
      {"[\"during('waiting')\"]", "an unknown call"},
      {"[\"world('castle_risen')\"]", "world() names no world stage"},
  };
  for (const auto& [when, words] : library) {
    CAPTURE(when);
    const auto errors = units_errors_with(ford, from, std::string("when    = ") + when);
    CHECK_MESSAGE(any_has(errors, words), joined(errors));
    CHECK_MESSAGE(any_has(errors, "entry[1].when[0]"), joined(errors));
  }
  CHECK(units_errors_with(ford, from, "when    = [\"stage('test_stake', 'castle_news') && !boss('morgott')\", \"journey >= 2\"]").empty());

  // O198: a place entry reads its own region and no other; the fixtures' drift does, and loads.
  const std::string drift = "knowledge/lore/places/snowfield.toml";
  const std::string own = "when    = [\"runes >= 2\", \"region('snowfield')\"]";
  const char* refusal = "the library reads region() only in a places entry, and only for that entry's own region";
  CHECK(units_errors([](std::vector<ContentFile>&) {}).empty());
  for (const char* when : {"[\"region('caelid')\"]", "[\"runes >= 2\", \"region('liurnia')\"]", "[\"region('nowhere')\"]",
                           "[\"region('snowfield') || region('caelid')\"]"}) {
    CAPTURE(when);
    const auto errors = units_errors_with(drift, own, std::string("when    = ") + when);
    CHECK_MESSAGE(any_has(errors, refusal), joined(errors));
  }
  CHECK(units_errors_with(drift, own, "when    = [\"region('snowfield') && journey >= 2\"]").empty());
  // The same atom in an entry of another category, whatever region it names.
  for (const char* path : {"knowledge/lore/peoples/tollfolk.toml", "knowledge/lore/history/test_age.toml"}) {
    CAPTURE(path);
    const auto errors = units_errors([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path != path) continue;
        const auto at = f.text.find("when");
        REQUIRE(at != std::string::npos);
        const auto end = f.text.find('\n', at);
        f.text.replace(at, end - at, "when    = [\"region('snowfield')\"]");
      }
    });
    CHECK_MESSAGE(any_has(errors, refusal), joined(errors));
  }

  // The old files keep their own atoms: a persona stage reads no knows(), during() or since().
  const auto stage_errors = [&](const std::string& when) {
    return units_errors_with("personas/test_stake.toml", "when = \"world('castle_fallen')\"", "when = \"" + when + "\"");
  };
  CHECK(any_has(stage_errors("knows('castle_fallen')"), "knows() belongs to the KB"));
  CHECK(any_has(stage_errors("since('waiting')"), "an unknown call"));
}
