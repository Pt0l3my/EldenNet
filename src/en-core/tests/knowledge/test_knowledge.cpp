// Quest and world awareness (knowledge.hpp; DESIGN §10.6; MEM §6, §7, §12; S11.3.c, d): the shipped world files, the
// predicates in three values and their load errors, what holds, who knows it, block 5b's lines for the pilot, strict
// mode, the watch list and a frame, T5's byte stability, the developer-label firewall, the "you, now" line and the
// behaviour settings. T2 (the truth tables) is in tests/content/test_fixtures.cpp. Test data is invented.
#include <doctest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include <toml.hpp>

#include "en/core/behaviour.hpp"
#include "en/core/core.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/speech_content.hpp"
#include "../snapshots.hpp"
#include "../test_files.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::array<const char*, 8> kStates = {"fresh",        "after_godrick", "two_runes",  "after_morgott",
                                                "after_mohg",   "erdtree_burned", "after_radahn", "after_rykard"};

// The NPC §3.6 rendering of Kalé's block 5b at after_radahn: his tie lines, then the world stage's (MEM §12.6).
constexpr const char* kStarTie = "Something came down out of the sky and shook the land. Nobody on the road can say what it means.";
constexpr const char* kCastleTie =
    "Travellers off the castle road say the one who ruled the castle on the cliffs is dead, and the road north lies open.";
constexpr const char* kGeneral = "The red general who held the eastern wastes has fallen at last.";
constexpr const char* kTree = "The great tree has gone up in flames.";

struct World {
  ContentPack pack;
  Knowledge knowledge;
  std::size_t kale = 0;
};

World load(std::vector<ContentFile> files) {
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  if (!k) FAIL(describe(k.error().front()));
  World w{std::move(*pack), std::move(*k), 0};
  for (std::size_t i = 0; i < w.pack.personas.size(); ++i) {
    if (w.pack.personas[i].id == "kale") w.kale = i;
  }
  REQUIRE(w.pack.personas[w.kale].id == "kale");
  return w;
}

World shipped() { return load(builtin_content()); }

std::vector<ContentFile> with_pilot_overrides() {
  std::vector<ContentFile> files = builtin_content();
  for (ContentFile& f : files_under("tests/scenarios/talk/pilot-overrides/", ContentOrigin::Override)) files.push_back(std::move(f));
  return files;
}

FlagState state(const World& w, const char* name) {
  auto fs = w.knowledge.fixture(test_file(std::string("tests/fixtures/flagstates/") + name + ".toml"));
  REQUIRE_MESSAGE(fs.has_value(), name);
  return *fs;
}

// The shipped pack with one file's text changed: the errors Knowledge::build gives, as text.
std::vector<std::string> build_errors(const std::string& path, const std::string& from, const std::string& to) {
  std::vector<ContentFile> files = builtin_content();
  bool changed = false;
  for (ContentFile& f : files) {
    if (f.path != path) continue;
    const auto at = f.text.find(from);
    REQUIRE_MESSAGE(at != std::string::npos, from);
    f.text.replace(at, from.size(), to);
    changed = true;
  }
  REQUIRE(changed);
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  std::vector<std::string> out;
  if (!k) {
    for (const ContentError& e : k.error()) out.push_back(describe(e));
  }
  return out;
}

bool has_part(const std::vector<std::string>& errors, const std::string& part) {
  return std::any_of(errors.begin(), errors.end(), [&](const std::string& e) { return e.find(part) != std::string::npos; });
}

// The pilot's whole dialogue prompt at a flag state, on the shipped templates: its system messages and the rest.
std::string render(const World& w, const DialoguePrompt& prompt, const FlagState& fs) {
  const WorldView view = w.knowledge.derive(fs);
  const Grounding g = w.knowledge.ground(w.kale, fs, view);
  const nlohmann::json record = w.pack.personas[w.kale].resolved(g.stage);
  const std::vector<std::string> recap = {"What news on the road?"};
  DialogueContext c;
  c.persona = "kale";
  c.record = &record;
  c.name = "Kalé";
  c.recap = recap;
  c.tied = g.tied;
  c.land = g.land;
  auto r = prompt.render(c);
  REQUIRE(r.has_value());
  std::string out;
  for (const proto::Message& m : r->messages) out += std::string(m.role == proto::Role::System ? "[system]\n" : "[other]\n") + m.joined() + "\n";
  return out;
}

std::shared_ptr<const DialoguePrompt> shipped_prompt(const World& w) {
  auto speech = load_speech(w.pack);
  REQUIRE(speech.has_value());
  return speech->prompt;
}

}  // namespace

TEST_CASE("the shipped world: nine world stages, Tanith's track, the regions' sky, and every alias a lead") {
  const World w = shipped();
  CHECK(w.knowledge.stages().size() == 9);
  REQUIRE(w.knowledge.tracks().size() == 1);
  CHECK(w.knowledge.tracks()[0].steps.size() == 2);
  const auto sky = [&](const char* key) {
    for (const Region& r : w.knowledge.regions()) {
      if (r.key == key) return r.sky;
    }
    FAIL("no region " << key);
    return false;
  };
  CHECK(sky("limgrave"));
  CHECK_FALSE(sky("roundtable"));
  CHECK_FALSE(sky("underground"));
  // Verified are the aliases whose ids were seen in play to come at their moment, and no other (Lore's B72). Since O209
  // the game reads every alias with an id from research all the same, and one with no id never (MEM §6.2), save a step
  // made of others, all of them read.
  const std::vector<std::string> seen = {"iji.told_of_death", "melina.accord", "ranni.bell_given", "ranni.order_told",
                                         "turn.margit"};
  std::vector<std::uint32_t> ids;
  for (std::size_t i = 0; i < w.knowledge.catalogue().flags.size(); ++i) {
    const CatalogueFlag& f = w.knowledge.catalogue().flags[i];
    const bool in_play = std::find(seen.begin(), seen.end(), f.alias) != seen.end();
    CHECK_MESSAGE(w.knowledge.catalogue().verified(i, Realm::Game) == in_play, f.alias);
    CHECK_MESSAGE(w.knowledge.catalogue().verified(i, Realm::Eval) == in_play, f.alias);
    CHECK(w.knowledge.catalogue().read(i, Realm::Game) == (f.id != 0 || f.made()));
    CHECK(w.knowledge.catalogue().read(i, Realm::Eval) == (f.id != 0 || f.made()));
    if (f.id != 0) ids.push_back(f.id);
  }
  std::sort(ids.begin(), ids.end());
  ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
  CHECK_FALSE(ids.empty());
  CHECK(w.knowledge.watch(Realm::Game, 1).ids == ids);
  CHECK(w.knowledge.watch(Realm::Eval, 1).ids == ids);
  REQUIRE(w.knowledge.catalogue().find("boc.gold_needle").has_value());
  CHECK(w.knowledge.catalogue().flags[*w.knowledge.catalogue().find("boc.gold_needle")].id == 0);  // unresolved
  // Every stage with a boss names the one who fell, for block 8's template (WHY 802); a stage without one, none.
  for (const WorldStage& s : w.knowledge.stages()) {
    CAPTURE(s.id);
    CHECK(s.fallen.empty() == s.boss.empty());
  }
}

TEST_CASE("the pilot loads with every strict check and lint clean: no error, no warning, blocks 2 and 4 within their caps") {
  Core core;
  CHECK(core.load_content(builtin_content(), Realm::Game).empty());
  CHECK(core.content_warnings().empty());
  const World w = shipped();
  const auto speech = load_speech(w.pack);
  REQUIRE(speech.has_value());
  std::vector<ContentError> errors, warnings;
  lint_identity_blocks(w.pack, *speech->prompt, errors, warnings);
  lint_persona_wording(w.pack, speech->lint->lexicon(), errors, warnings);
  CHECK(errors.empty());
  CHECK(warnings.empty());
  // The wording lints do bite: a banned word in his summary, a quoted line in his cadence, a subject that is a question.
  std::vector<ContentFile> files = builtin_content();
  for (ContentFile& f : files) {
    if (f.path != "personas/kale.toml") continue;
    f.text.replace(f.text.find("selling plain goods"), 19, "selling quest goods");
    f.text.replace(f.text.find("then a dry aside."), 17, "then \xE2\x80\x9C" "a dry aside\xE2\x80\x9D.");  // typographic quotes
    f.text.replace(f.text.find("what the castle's soldiers do to trade"), 38, "how are the roads further on?");
    f.text += "\n[[stages]]\nid = \"a_ruin\"\nwhen = \"passed('boss.godrick')\"\n[stages.self]\n"  // what a stage makes of him
              "role = \"a quest giver\"\ncadence = \"Says \xE2\x80\x9C" "no\xE2\x80\x9D.\"\n"
              "subjects = [\"nails\", \"rope\", \"what is it worth?\"]\n";
  }
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  auto bad = load_speech(*pack);
  REQUIRE_FALSE(bad.has_value());
  std::vector<std::string> seen;
  for (const ContentError& e : bad.error()) seen.push_back(describe(e));
  CHECK(has_part(seen, "public.summary: holds a banned word (PL5)"));
  CHECK(has_part(seen, "voice.cadence: a quoted sample line (PL5; NPC §3.3)"));
  CHECK(has_part(seen, "subjects: must be a noun phrase (PL4)"));
  CHECK(std::any_of(seen.begin(), seen.end(), [](const std::string& s) {
    return s.find("stages[") != std::string::npos && s.find("].self.subjects: must be a noun phrase (PL4)") != std::string::npos;
  }));
  CHECK_FALSE(has_part(seen, "quest goods"));
  CHECK(has_part(seen, "self.role: holds a banned word (PL5)"));
  CHECK(has_part(seen, "self.cadence: a quoted sample line (PL5; NPC §3.3)"));
}

TEST_CASE("before a frame nothing holds: the pilot at his base stage, and block 5b his road alone") {
  const World w = shipped();
  const FlagState fs = w.knowledge.unread();
  const KnowledgeView v = w.knowledge.view(fs);
  for (const Tri t : v.world.stages) CHECK(t == Tri::U);
  CHECK(v.world.personas[w.kale] == 0);
  const Grounding& g = v.personas[w.kale];
  CHECK(g.known.empty());
  CHECK(g.tied == Standing{});
  CHECK(g.land == Standing{});
  // In game since O209: a frame reads every alias with an id from research, verified or not, set or clear; one with no
  // id stays Unknown.
  proto::FlagFrame frame;
  frame.watch_version = 1;
  frame.bits.set();
  frame.valid.set();
  const WatchList list = w.knowledge.watch(Realm::Game, 1);
  const FlagState all = w.knowledge.from_frame(list, frame, Realm::Game, 1);
  for (std::size_t i = 0; i < w.knowledge.catalogue().flags.size(); ++i) {
    CAPTURE(w.knowledge.catalogue().flags[i].alias);
    CHECK(all.flag(i) == (w.knowledge.catalogue().flags[i].id != 0 ? Tri::T : Tri::U));
  }
  frame.bits.reset();
  const FlagState none = w.knowledge.from_frame(list, frame, Realm::Game, 1);
  for (std::size_t i = 0; i < w.knowledge.catalogue().flags.size(); ++i) {
    const CatalogueFlag& f = w.knowledge.catalogue().flags[i];
    CHECK(none.flag(i) == (f.id != 0 || f.made() ? Tri::F : Tri::U));
  }
}

TEST_CASE("the pilot at after_radahn: block 5b as NPC §3.6 renders it, his tie lines first") {
  const World w = shipped();
  const FlagState fs = state(w, "after_radahn");
  const KnowledgeView v = w.knowledge.view(fs);
  const Grounding& g = v.personas[w.kale];
  CHECK(g.stage == 0);
  CHECK(g.tied == Standing{});  // no tie of his has a certainty: nothing is his own affair
  CHECK(g.land.known == std::vector<std::string>{kStarTie});
  CHECK(g.land.heard == std::vector<std::string>{kCastleTie, kGeneral});
  CHECK(g.shown == std::vector<std::string>{"w:star_fallen", "w:castle_fallen", "w:general_fallen"});
  CHECK(g.offered.empty());
  const auto prompt = shipped_prompt(w);
  const std::string text = render(w, *prompt, fs);
  CHECK(text.find("As things stand now:\nYour own road: You keep shop in the ruined church by the grassland road, trading "
                  "plain goods and listening for whatever news the road brings in.\nIn the land, you know: " +
                  std::string(kStarTie) + "\nIn the land, you have heard: " + kCastleTie + " " + kGeneral + "\n") !=
        std::string::npos);
}

TEST_CASE("the pilot at erdtree_burned: four lines at most within 200 tokens, the rest offered to block 7") {
  const World w = shipped();
  const FlagState fs = state(w, "erdtree_burned");
  const Grounding g = w.knowledge.view(fs).personas[w.kale];
  CHECK(g.known.size() == 5);  // the castle, the queen, the general, the star and the tree
  CHECK(g.shown == std::vector<std::string>{"w:star_fallen", "w:castle_fallen", "w:erdtree_burned", "w:general_fallen"});
  CHECK(g.offered == std::vector<std::string>{"w:queen_fallen"});
  CHECK(g.land.known == std::vector<std::string>{kStarTie, kTree});
  CHECK(g.land.heard == std::vector<std::string>{kCastleTie, kGeneral});
  const auto prompt = shipped_prompt(w);
  const nlohmann::json record = w.pack.personas[w.kale].resolved(g.stage);
  DialogueContext c;
  c.persona = "kale";
  c.record = &record;
  c.name = "Kalé";
  c.tied = g.tied;
  c.land = g.land;
  const auto tokens = prompt->block_tokens(c, Block::Standing);
  REQUIRE(tokens.has_value());
  CHECK(*tokens <= 200);
}

TEST_CASE("strict: an unverified flag keeps its stage Unknown, Unknown is silent, and spoiler 2 needs every atom verified") {
  const World w = shipped();
  FlagState fs = state(w, "after_radahn");
  const auto star = *w.knowledge.catalogue().find("story.star_fell");
  fs.verified[star] = 0;  // MEM §12.11 T9: 310 unverified
  const WorldView view = w.knowledge.derive(fs);
  CHECK(view.stages[3] == Tri::U);  // star_fallen
  std::map<std::string, std::string> known;
  for (const Known& k : w.knowledge.known(w.kale, fs, view)) known[k.item] = to_string(k.certainty);
  CHECK_FALSE(known.contains("w:star_fallen"));
  CHECK(known["w:general_fallen"] == "rumour");
  // A world stage of spoiler 2 whose `when` holds by Kleene's rule while one atom is unverified stays Unknown (MEM §7.4).
  const std::vector<ContentFile> files = [&] {
    std::vector<ContentFile> f = builtin_content();
    const std::string from = "when    = \"flag('story.erdtree_burned')\"";
    for (ContentFile& c : f) {
      if (c.path == "world/stages.toml") {
        REQUIRE(c.text.find(from) != std::string::npos);
        c.text.replace(c.text.find(from), from.size(), "when    = \"flag('story.erdtree_burned') || boss('maliketh')\"");
      }
    }
    return f;
  }();
  const World x = load(files);
  FlagState burned = state(x, "erdtree_burned");
  CHECK(x.knowledge.derive(burned).stages[7] == Tri::T);
  burned.verified[*x.knowledge.catalogue().find("boss.maliketh")] = 0;
  CHECK(x.knowledge.derive(burned).stages[7] == Tri::U);  // the || holds, but an atom is unverified
  CHECK(x.knowledge.eval("flag('story.erdtree_burned') || boss('maliketh')", burned, x.knowledge.derive(burned)) == Tri::T);
}

TEST_CASE("predicates in three values: Kleene's and, or and not; runes, journey, stage and world") {
  const World w = shipped();
  const FlagState none = w.knowledge.unread();
  const FlagState two = state(w, "two_runes");
  const FlagState godrick = state(w, "after_godrick");
  const WorldView vn = w.knowledge.derive(none);
  const WorldView v2 = w.knowledge.derive(two);
  CHECK(w.knowledge.eval("true && !false", none, vn) == Tri::T);
  CHECK(w.knowledge.eval("boss('godrick')", none, vn) == Tri::U);
  CHECK(w.knowledge.eval("!boss('godrick')", none, vn) == Tri::U);  // so a negation never unlocks on unread data
  CHECK(w.knowledge.eval("boss('godrick') && false", none, vn) == Tri::F);
  CHECK(w.knowledge.eval("boss('godrick') || true", none, vn) == Tri::T);
  CHECK(w.knowledge.eval("boss('godrick') && boss('rennala')", two, v2) == Tri::T);
  CHECK(w.knowledge.eval("runes >= 2", two, v2) == Tri::T);
  CHECK(w.knowledge.eval("runes >= 2", godrick, w.knowledge.derive(godrick)) == Tri::F);
  CHECK(w.knowledge.eval("runes >= 0", none, vn) == Tri::T);
  CHECK(w.knowledge.eval("journey >= 1", two, v2) == Tri::T);
  CHECK(w.knowledge.eval("journey >= 2", two, v2) == Tri::F);
  CHECK(w.knowledge.eval("world('castle_fallen')", two, v2) == Tri::T);
  CHECK(w.knowledge.eval("world('star_fallen')", two, v2) == Tri::F);
  CHECK(w.knowledge.eval("stage('kale', 'howl_told')", two, v2) == Tri::F);  // a state that says nothing of it: not yet
  CHECK(w.knowledge.eval("stage('kale', 'howl_told')", none, vn) == Tri::U);
  CHECK(w.knowledge.eval("stage('boc', 'gold_needle')", two, v2) == Tri::U);  // its flag has no number yet
  CHECK(w.knowledge.eval("region('limgrave')", two, v2) == Tri::U);  // the place group maps no region yet
  CHECK(w.knowledge.eval("flag('no.such_alias')", two, v2) == Tri::U);  // does not compile: Unknown
}

TEST_CASE("the predicates' load errors: an unknown alias, a number, knows(), W1, a cycle, never quoting the text") {
  const std::string kale = "personas/kale.toml";
  const std::string howl = "when = \"flag('kale.howl_told')\"";
  // The line of his second stage's table, where the error points.
  std::size_t line = 0;
  for (const ContentFile& f : builtin_content()) {
    if (f.path != kale) continue;
    std::size_t seen = 0;
    for (std::size_t i = 0, n = 1; i < f.text.size(); ++i) {
      if (f.text.compare(i, 11, "[[stages]]\n") == 0 && (i == 0 || f.text[i - 1] == '\n') && ++seen == 2) line = n;
      if (f.text[i] == '\n') ++n;
    }
  }
  REQUIRE(line > 0);
  CHECK(has_part(build_errors(kale, howl, "when = \"flag('kale.secret_word')\""),
                 "personas/kale.toml:" + std::to_string(line) + ": stages[1].when: flag() names no alias of the catalogue"));
  CHECK_FALSE(has_part(build_errors(kale, howl, "when = \"flag('kale.secret_word')\""), "secret_word"));
  CHECK(has_part(build_errors(kale, howl, "when = \"flag(4717)\""), "a call takes a quoted name, never a number"));
  CHECK(has_part(build_errors(kale, howl, "when = \"knows('star_fallen')\""), "knows() belongs to the KB"));
  CHECK(has_part(build_errors(kale, howl, "when = \"runes >= 9\""), "runes takes 0 to 7"));
  CHECK(has_part(build_errors(kale, howl, "when = \"flag('kale.howl_told') &&\""), "a term is expected"));
  CHECK(has_part(build_errors(kale, howl, "when = \"stage('kale', 'howl_told')\""), "reads itself in a cycle"));
  CHECK(has_part(build_errors("world/stages.toml", "when    = \"boss('rennala')\"", "when    = \"!boss('rennala')\""),
                 "world_stage[1].when: a world stage's when uses outcome flags and world() only (W1)"));
  CHECK(has_part(build_errors("world/stages.toml", "when    = \"boss('rennala')\"", "when    = \"world('queen_fallen')\""),
                 "reads itself in a cycle"));
  CHECK(has_part(build_errors("world/stages.toml", "short   = \"a star come down out of the sky\"",
                              "short   = \"a star come down out of the sky\"\nfallen  = \"the one who fell from it\""),
                 "world_stage[3].fallen: needs the stage's boss"));
  CHECK(has_part(build_errors("world/stages.toml", "places  = [\"castle\", \"cliffs\", \"stormveil\"]",
                              "places  = [\"castle\", \"harbour\"]"),
                 "world_stage[0].places: each a topic or a word of the short"));
  CHECK(has_part(build_errors("world/stages.toml", "about   = \"godrick\"", "about   = \"The Lord\""),
                 "world_stage[0].about: must be a profile's id"));
  CHECK(has_part(build_errors(kale, "at = \"limgrave\"", "at = \"the_moon\""), "stages[0].at: names no region"));
  CHECK(has_part(build_errors("identity/personas.toml", "base = 4700", "base = 4720"),
                 "persona.flag_block: must agree with the catalogue's block"));
  // A step is proved by later steps alone: no alias the catalogue lacks, not itself, no outcome.
  for (const char* by : {"no.such_step", "roderika.in_hold", "boss.godrick"}) {
    CAPTURE(by);
    const auto errors = build_errors("flags/catalog.toml", "proved_by = [\"roderika.tuner\"]", "proved_by = [\"" + std::string(by) + "\"]");
    CHECK(errors.size() == 1);
    CHECK(has_part(errors, ".proved_by: each is another flag, both of the kind state"));
  }
  // A step made of others: of flags with numbers of their own, itself a state, and with no number beside them.
  for (const char* of : {"no.such_flag", "melina.burnt", "melina.forsaken"}) {
    CAPTURE(of);
    CHECK(has_part(build_errors("flags/catalog.toml", "when_set = [\"story.erdtree_burned\"]", "when_set = [\"" + std::string(of) + "\"]"),
                   ".when_set: each is a flag of the catalogue with a number of its own"));
  }
  CHECK(has_part(build_errors("flags/catalog.toml", "when_set = [\"story.erdtree_burned\"]", "id = 5\nwhen_set = [\"story.erdtree_burned\"]"),
                 ": needs an id, or a block and its offset, or the flags it is made of"));
  CHECK(has_part(build_errors("flags/catalog.toml", "when_set = [\"story.erdtree_burned\"]", "# none"),
                 ".when_set: a flag made of others is of the kind state"));
  CHECK(has_part(build_errors("flags/catalog.toml", "verified = false\nspoiler = 1\nmatch = [\"godrick\", \"grafted\"]",
                              "verified = true\nspoiler = 1\nmatch = [\"godrick\", \"grafted\"]"),
                 "flag[0].verified: needs its evidence"));
}

TEST_CASE("the howl stage: not reached where nothing is read and at every fixture state that says nothing of it, and shown once its flag is set") {
  const World w = shipped();
  CHECK(w.knowledge.active_stage(w.kale, w.knowledge.unread()) == 0);
  CHECK(w.knowledge.active_stage(w.kale, state(w, "after_radahn")) == 0);
  auto told = w.knowledge.fixture("schema = 1\nstate = \"howl\"\n[flags]\n\"kale.howl_told\" = true\n");
  REQUIRE(told.has_value());
  CHECK(w.knowledge.active_stage(w.kale, *told) == 1);
  // A state says "not yet" of a step with no number by naming it: in [flags] as false, or as passed and taken back.
  auto not_yet = w.knowledge.fixture("schema = 1\nstate = \"howl\"\n[flags]\n\"kale.howl_told\" = false\n");
  REQUIRE(not_yet.has_value());
  CHECK(w.knowledge.eval("flag('kale.howl_told')", *not_yet, w.knowledge.derive(*not_yet)) == Tri::F);
  const auto& flags = w.knowledge.catalogue().flags;
  const auto step = std::find_if(flags.begin(), flags.end(), [](const CatalogueFlag& f) {
    return !f.outcome && f.id == 0 && f.proved_by.empty();
  });
  if (step != flags.end()) {  // none once every step has its number
    const auto kept = w.knowledge.fixture("schema = 1\nstate = \"kept\"\npassed = [\"" + step->alias + "\"]\n");
    REQUIRE(kept.has_value());
    const WorldView v = w.knowledge.derive(*kept);
    CHECK(w.knowledge.eval("flag('" + step->alias + "')", *kept, v) == Tri::F);
    CHECK(w.knowledge.eval("passed('" + step->alias + "')", *kept, v) == Tri::T);
    CHECK(w.knowledge.eval("passed('" + step->alias + "')", state(w, "fresh"), w.knowledge.derive(state(w, "fresh"))) == Tri::U);
  }
  // The grounding names the later stages that can't be read, for O219's guard: none once every flag is read.
  const auto unread = [&](const FlagState& fs) { return w.knowledge.view(fs).personas[w.kale].unread; };
  CHECK(unread(w.knowledge.unread()) == std::vector<std::size_t>{1});
  CHECK(unread(state(w, "after_radahn")).empty());
  // A step with no number is one of them at a state that says nothing of it too.
  const auto& people = w.pack.personas;
  const auto boc = std::find_if(people.begin(), people.end(), [](const auto& p) { return p.id == "boc"; });
  REQUIRE(boc != people.end());
  CHECK(w.knowledge.view(state(w, "fresh")).personas[static_cast<std::size_t>(boc - people.begin())].unread ==
        std::vector<std::size_t>{4});
  CHECK(unread(*not_yet).empty());
  CHECK(unread(*told).empty());
  const nlohmann::json r = w.pack.personas[w.kale].resolved(1);
  CHECK(r["stage"]["mood"] == "easygoing, curious how that went");
  CHECK(r["stage"]["road"] == w.pack.personas[w.kale].resolved(0)["stage"]["road"]);  // inherited
  // A fixture names catalogue aliases only.
  CHECK_FALSE(w.knowledge.fixture("schema = 1\n[flags]\n\"kale.secret\" = true\n").has_value());
  CHECK_FALSE(w.knowledge.fixture("schema = 1\nunproved = [\"kale.secret\"]\n").has_value());
  CHECK_FALSE(w.knowledge.fixture("schema = 1\nunproved = \"boss.godrick\"\n").has_value());
  // An `unproved` one reads Unknown whatever its bit, though it has a number.
  const auto unproved = w.knowledge.fixture("schema = 1\nunproved = [\"boss.godrick\"]\n[flags]\n\"boss.godrick\" = true\n");
  REQUIRE(unproved.has_value());
  const std::size_t castle = *w.knowledge.catalogue().find("boss.godrick");
  CHECK(unproved->valid[castle] == 0);
  CHECK(unproved->verified[castle] == 0);
}

TEST_CASE("Tanith's track at after_rykard: its last step whose flags are set holds, and no v0.2 persona knows it") {
  const World w = shipped();
  const FlagState fs = state(w, "after_rykard");
  const WorldView v = w.knowledge.derive(fs);
  REQUIRE(v.tracks.size() == 1);
  REQUIRE(v.tracks[0].has_value());
  CHECK(*v.tracks[0] == 1);  // vigil
  for (const Known& k : w.knowledge.known(w.kale, fs, v)) CHECK(k.item.rfind("q:", 0) != 0);
}

// The catalogue's rows with a number of their own: a step made of others is told by those, never watched.
std::size_t numbered(const Knowledge& k) {
  const std::vector<CatalogueFlag>& flags = k.catalogue().flags;
  return static_cast<std::size_t>(std::count_if(flags.begin(), flags.end(), [](const CatalogueFlag& f) { return !f.made(); }));
}

TEST_CASE("the watch list and a frame: a ci: record verifies in the eval's realm alone") {
  const World w = load(with_pilot_overrides());
  const WatchList eval = w.knowledge.watch(Realm::Eval, 3);
  CHECK(w.knowledge.watch(Realm::Game, 3).ids.empty());
  REQUIRE(eval.ids.size() == numbered(w.knowledge));
  REQUIRE(eval.ids.size() < w.knowledge.catalogue().flags.size());
  CHECK(std::is_sorted(eval.ids.begin(), eval.ids.end()));
  // A frame of the list's version sets what it reads: after_radahn's aliases (the general's fall, the star, and the
  // steps of the persona blocks it sets, S14.1.c), bit for bit.
  const FlagState radahn = state(w, "after_radahn");
  proto::FlagFrame frame;
  frame.watch_version = 3;
  frame.valid.set();
  std::size_t set = 0;
  for (std::size_t b = 0; b < eval.ids.size(); ++b) {
    frame.bits[b] = radahn.bits[eval.flags[b]] != 0;
    set += frame.bits[b] ? 1 : 0;
  }
  CHECK(set >= 3 + 3);  // the castle's and the general's falls and the star; Blaidd's two steps and Alexander's one
  // With the regions the state's journey has stood in, without which a stage that asks reached() can't be read.
  std::vector<std::string> been;
  for (std::size_t i = 0; i < radahn.reached.size(); ++i) {
    if (radahn.reached[i] != 0) been.push_back(w.knowledge.regions()[i].key);
  }
  const FlagState fs = w.knowledge.from_frame(eval, frame, Realm::Eval, 1);
  CHECK(fs.have_frame);
  const KnowledgeView framed = w.knowledge.view(w.knowledge.from_frame(eval, frame, Realm::Eval, 1, {}, been));
  const KnowledgeView fixture = w.knowledge.view(state(w, "after_radahn"));
  CHECK(framed.world == fixture.world);
  REQUIRE(framed.personas.size() == fixture.personas.size());
  for (std::size_t p = 0; p < framed.personas.size(); ++p) {
    CHECK_MESSAGE(framed.personas[p] == fixture.personas[p], w.pack.personas[p].id);  // names the one that differs
  }
  CHECK(framed == fixture);
  // Where the Tarnished stands (O198): a key of regions.toml is kept, and is a state of its own; any other is no place.
  CHECK_FALSE(fs.region.has_value());
  const FlagState lake = w.knowledge.from_frame(eval, frame, Realm::Eval, 1, "liurnia");
  CHECK(lake.region == std::optional<std::string>("liurnia"));
  CHECK(lake != fs);
  CHECK_FALSE(w.knowledge.from_frame(eval, frame, Realm::Eval, 1, "no_such_land").region.has_value());
  // Where the Tarnished has stood this journey (O207): the latch, and where they stand; any other key is left out.
  CHECK(std::none_of(fs.reached.begin(), fs.reached.end(), [](std::uint8_t b) { return b != 0; }));
  const std::vector<std::string> stood = {"caelid", "no_such_land"};
  const FlagState far = w.knowledge.from_frame(eval, frame, Realm::Eval, 1, "liurnia", stood);
  const auto regions = w.knowledge.regions();
  for (std::size_t r = 0; r < regions.size(); ++r) {
    CAPTURE(regions[r].key);
    CHECK((far.reached[r] != 0) == (regions[r].key == "caelid" || regions[r].key == "liurnia"));
  }
  CHECK(far != lake);
  // From the nearest site of grace alone the region's neighbours come with it; from the map it stands alone.
  CHECK(lake.beside.empty());
  const FlagState shore = w.knowledge.from_frame(eval, frame, Realm::Eval, 1, "liurnia", {}, true);
  CHECK(shore.region == lake.region);
  CHECK(shore.beside == std::vector<std::string>{"altus"});
  CHECK(shore != lake);
  // In the game's realm the same frame verifies nothing; a frame of an older list reads nothing.
  CHECK(w.knowledge.view(w.knowledge.from_frame(eval, frame, Realm::Game, 1)).personas[w.kale].known.empty());
  frame.watch_version = 2;
  CHECK_FALSE(w.knowledge.from_frame(eval, frame, Realm::Eval, 1).have_frame);
  // A frame of an older list reads no flag, but the place still holds.
  CHECK(w.knowledge.from_frame(eval, frame, Realm::Eval, 1, "liurnia").region == std::optional<std::string>("liurnia"));
}

TEST_CASE("T5: blocks 1 to 5 never change with the world; block 5b only with what the pilot knows") {
  const World w = shipped();
  const auto prompt = shipped_prompt(w);
  std::map<std::string, std::string> by_state;
  std::string head;
  for (const char* s : kStates) {
    const std::string text = render(w, *prompt, state(w, s));
    CHECK(text == render(w, *prompt, state(w, s)));  // the same inputs, the same bytes
    const std::string before = text.substr(0, text.find("As things stand now:"));
    if (head.empty()) head = before;
    CHECK(before == head);
    by_state[s] = text;
  }
  CHECK(render(w, *prompt, w.knowledge.unread()).substr(0, head.size()) == head);
  // The lord of blood's fall reaches him by no path, so after_mohg's prompt is after_morgott's, byte for byte.
  CHECK(by_state["after_mohg"] == by_state["after_morgott"]);
  CHECK(by_state["fresh"] != by_state["after_godrick"]);
  CHECK(by_state["after_radahn"] != by_state["after_godrick"]);
}

TEST_CASE("the flag catalogue is read past 64 KB, to its own cap; another file of the pack is not") {
  const std::string more = "schema = 1\n# " + std::string(70 * 1024, 'x') + "\n";
  CHECK(build_errors("flags/catalog.toml", "schema = 1\n", more).empty());
  CHECK(has_part(build_errors("regions.toml", "schema = 1\n", more), "regions.toml:0: is larger than 64 KB"));
  const std::string too_much = "schema = 1\n# " + std::string(256 * 1024, 'x') + "\n";
  CHECK(has_part(build_errors("flags/catalog.toml", "schema = 1\n", too_much), "is larger than 256 KB"));
}

TEST_CASE("the developer-label firewall: no alias and no four-word run of a note in the pilot's prompts (MEM §7.6)") {
  const World w = shipped();
  const auto prompt = shipped_prompt(w);
  std::string catalogue_text;
  for (const ContentFile& f : builtin_content()) {
    if (f.path == "flags/catalog.toml") catalogue_text = f.text;
  }
  auto catalogue = toml::parse(catalogue_text);
  std::vector<std::string> runs;
  std::vector<std::string> aliases;
  if (catalogue) {
    for (const toml::node& n : *catalogue.table()["flag"].as_array()) {
      aliases.push_back((*n.as_table())["alias"].value_or(std::string()));
      std::vector<std::string> words;
      std::string word;
      for (const char c : (*n.as_table())["note"].value_or(std::string()) + " ") {
        if (c == ' ') {
          if (!word.empty()) words.push_back(word);
          word.clear();
        } else {
          word += c;
        }
      }
      for (std::size_t i = 0; i + 4 <= words.size(); ++i) {
        runs.push_back(words[i] + " " + words[i + 1] + " " + words[i + 2] + " " + words[i + 3]);
      }
    }
  }
  REQUIRE(aliases.size() == w.knowledge.catalogue().flags.size());
  REQUIRE_FALSE(runs.empty());
  for (const char* s : kStates) {
    const std::string text = render(w, *prompt, state(w, s));
    for (const std::string& a : aliases) CHECK_MESSAGE(text.find(a) == std::string::npos, a);
    for (const std::string& r : runs) CHECK_MESSAGE(text.find(r) == std::string::npos, r);
  }
}

TEST_CASE("the \"you, now\" line: wounds by DESIGN §5.5's bands, the fight, and nothing when calm or switched off") {
  CHECK(you_now(proto::Meter{100, 100}, false, true).empty());
  CHECK(you_now(proto::Meter{75, 100}, false, true).empty());  // 75 per cent is still unhurt
  CHECK(you_now(proto::Meter{74, 100}, false, true) == "bloodied");
  CHECK(you_now(proto::Meter{50, 100}, false, true) == "bloodied");
  CHECK(you_now(proto::Meter{49, 100}, false, true) == "badly hurt");
  CHECK(you_now(proto::Meter{24, 100}, false, true) == "barely standing");
  CHECK(you_now(proto::Meter{100, 100}, true, true) == "unhurt, in the thick of a fight");
  CHECK(you_now(proto::Meter{30, 100}, true, true) == "badly hurt, in the thick of a fight");
  CHECK(you_now(proto::Meter{0, 0}, false, true).empty());  // HP not read: nothing to say
  CHECK(you_now(proto::Meter{10, 100}, true, false).empty());  // self_awareness off
}

TEST_CASE("the behaviour settings: defaults, bounds, and the core keeping the old on a value out of bounds") {
  CHECK_FALSE(check_behaviour(Behaviour{}).has_value());
  Behaviour b;
  b.range.talk_m = 2.0f;
  CHECK(check_behaviour(b) == std::optional<std::string>("range.talk_m"));
  b.range.talk_m = 16.0f;
  b.range.hear_m = std::numeric_limits<float>::quiet_NaN();
  CHECK(check_behaviour(b) == std::optional<std::string>("range.hear_m"));
  b.range.hear_m = 8.0f;
  b.range.fight_m = 41.0f;
  CHECK(check_behaviour(b) == std::optional<std::string>("range.fight_m"));
  Core core;
  Behaviour off;
  off.features.chat = false;
  CHECK_FALSE(core.set_behaviour(off).has_value());
  CHECK_FALSE(core.behaviour().features.chat);
  CHECK(core.set_behaviour(b) == std::optional<std::string>("range.fight_m"));
  CHECK_FALSE(core.behaviour().features.chat);  // the old stays
}

TEST_CASE("behaviour: v0.4's pacing, reactions, autonomy, pools and allow, their defaults and bounds (ARCH §11.5)") {
  const Behaviour d;
  CHECK(d.pacing.gap_s == 2.5f);
  CHECK(d.pacing.group_gap_s == 8.0f);
  CHECK(Pacing::kWindowS == 60);
  CHECK(d.pacing.fight_max == 6);
  CHECK(d.pacing.idle_max == 2);
  CHECK(d.pacing.talk_max == 4);
  CHECK(d.autonomy.enabled);
  CHECK(d.autonomy.period_s == 120);
  CHECK(d.autonomy.with_you_s == 600);
  CHECK(d.pools.max_jobs_per_session == 0);  // none written in quiet moments (O262)
  CHECK(d.knowledge.lines == 10);  // proposal 0010 §2.2 point 3
  CHECK(d.allow.empty());
  // NPC §9.1's catalogue: every id but autonomy, on, with its cooldown.
  CHECK(kReactionIds.size() == 20);
  CHECK(d.reactions.at(Reaction::Engaged) == ReactionSetting{true, 20});
  CHECK(d.reactions.at(Reaction::PlayerFell) == ReactionSetting{true, 0});
  CHECK(d.reactions.at(Reaction::StatusPlea) == ReactionSetting{true, 45});
  CHECK(d.reactions.at(Reaction::Idle) == ReactionSetting{true, 90});
  CHECK(d.reactions.at(Reaction::GreetPlayer) == ReactionSetting{true, 600});
  CHECK(d.reactions.at(Reaction::SawVictory) == ReactionSetting{true, 600});
  CHECK(reaction_of("greet_npc") == Reaction::GreetNpc);
  CHECK_FALSE(reaction_of("autonomy").has_value());
  CHECK_FALSE(check_behaviour(d).has_value());
  const auto out = [](auto&& change) {
    Behaviour b;
    change(b);
    return check_behaviour(b).value_or("");
  };
  CHECK(out([](Behaviour& b) { b.pacing.gap_s = 0.4f; }) == "pacing.gap_s");
  CHECK(out([](Behaviour& b) { b.pacing.group_gap_s = 31.0f; }) == "pacing.group_gap_s");
  CHECK(out([](Behaviour& b) { b.pacing.fight_max = 21; }) == "pacing.fight_max");
  CHECK(out([](Behaviour& b) { b.pacing.idle_max = 9; }) == "pacing.idle_max");
  CHECK(out([](Behaviour& b) { b.pacing.talk_max = 13; }) == "pacing.talk_max");
  CHECK(out([](Behaviour& b) { b.reactions.at(Reaction::Idle).cooldown_s = 1801; }) == "reactions.idle.cooldown_s");
  // What a fight or a status brings waits 300 s at most, the last of them status_foe; the others 1,800 s.
  CHECK(out([](Behaviour& b) { b.reactions.at(Reaction::LowHp).cooldown_s = 301; }) == "reactions.low_hp.cooldown_s");
  CHECK(out([](Behaviour& b) { b.reactions.at(Reaction::StatusFoe).cooldown_s = 301; }) ==
        "reactions.status_foe.cooldown_s");
  Behaviour most;
  for (std::size_t i = 0; i < kReactionCount; ++i) most.reactions.by_id[i].cooldown_s = i < 12 ? 300 : 1800;
  CHECK_FALSE(check_behaviour(most));
  CHECK(out([](Behaviour& b) { b.autonomy.period_s = 29; }) == "autonomy.period_s");
  CHECK(out([](Behaviour& b) { b.autonomy.with_you_s = 59; }) == "autonomy.with_you_s");
  CHECK(out([](Behaviour& b) { b.autonomy.with_you_s = 3601; }) == "autonomy.with_you_s");
  CHECK(out([](Behaviour& b) { b.pools.max_jobs_per_session = 601; }) == "pools.max_jobs_per_session");
  CHECK(out([](Behaviour& b) { b.knowledge.lines = 3; }) == "knowledge.lines");
  CHECK(out([](Behaviour& b) { b.knowledge.lines = 17; }) == "knowledge.lines");
  CHECK(out([](Behaviour& b) { b.knowledge.lines = 4; }).empty());
  CHECK(out([](Behaviour& b) { b.allow["kind:unknown"] = AllowSet{}; }) == "allow.(a key of the wrong form)");
  CHECK(out([](Behaviour& b) { b.pacing.idle_max = 0; b.pools.max_jobs_per_session = 0; }).empty());
  // The forms an allow table's key takes.
  for (const char* key : {"kind:creature", "kind:boss", "card:vulgar_militia", "persona:kale", "character:a_b",
                          "mine:x1", "named:523010000", "creature:troll", "merchant:nomadic", "folk:finger_reader",
                          "summon:spirit", "boss", "invader", "mount"}) {
    CAPTURE(key);
    CHECK(allow_key_form(key));
  }
  for (const char* key : {"kind:unknown", "kind:dragon", "unknown", "card:", "named:kale", "Card:x", "persona:Kale",
                          "type:card", "card:a:b"}) {
    CAPTURE(key);
    CHECK_FALSE(allow_key_form(key));
  }
}

namespace {

// A session through the core, its own speech, with the pilot bound to the fake game's invented row 81200.
struct PilotSession {
  Core core;
  Mono t = 0;
  Outputs last;
  std::optional<proto::GameCommand::SetWatchFlags> watch;
  std::map<std::string, bool> flags;  // the fixture's aliases, read by the watch list's ids
  proto::Meter hp{100, 100};
  std::optional<std::string> region;  // the snapshot's place, by its region key (O198); none: no place block
  proto::BlockId block;               // the map the Tarnished is on; nothing until a test sets one
  std::optional<std::uint32_t> area;  // the area's number at the nearest site of grace; none until a test sets one
  std::uint32_t entity = 0;           // the body's own entity number
  bool drawn = false;                 // whether the game draws the body
  proto::Screen screen = proto::Screen::InGame;
  std::vector<StepSeen> steps;        // what the step watch said, in order

  Outputs feed(CoreInput in) {
    last = core.step(std::move(in), t);
    for (const proto::GameCommand& c : last.game) {
      if (const auto* w = std::get_if<proto::GameCommand::SetWatchFlags>(&c.payload)) watch = *w;
    }
    steps.insert(steps.end(), last.steps.begin(), last.steps.end());
    return last;
  }
  proto::WorldSnapshot snapshot() const {
    proto::WorldSnapshot s = test::world(t);
    s.life.screen = screen;
    s.player->handle = proto::ChrHandle{1};
    s.player->hp = proto::Meter{400, 400};
    s.player->block = block;
    s.ui.hud = proto::HudState::Default;
    proto::Chr c;
    c.handle = proto::ChrHandle{0x600};
    c.param = 81200;
    c.entity = entity;
    c.on_screen = drawn;
    c.dist_m = 2.0f;
    c.bearing_deg = 3.0f;
    c.hp = hp;
    (void)s.chars.try_push_back(c);
    if (region) {
      proto::Place p;
      p.region = proto::RegionKey::from(*region).value();
      s.place = p;
    }
    if (area) {
      if (!s.place) s.place.emplace();
      s.place->area_id = area;
    }
    if (watch && watch->ids) {
      proto::FlagFrame f;
      f.watch_version = watch->version;
      f.valid.set();
      const Catalogue& cat = core.knowledge().catalogue();
      for (std::size_t b = 0; b < watch->ids->size(); ++b) {
        for (const CatalogueFlag& x : cat.flags) {
          if (x.id == (*watch->ids)[b]) f.bits[b] = flags.contains(x.alias) && flags.at(x.alias);
        }
      }
      s.flags = f;
    }
    return s;
  }
  void world(int n) {
    for (int i = 0; i < n; ++i) {
      t += 250;
      (void)feed(in(snapshot()));
    }
  }
  std::string ask(const std::string& line) {
    Outputs o = feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    o = feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{line}}});
    REQUIRE(o.requests.size() == 1);
    std::string text;
    const auto* chat = std::get_if<proto::ChatRequest>(&o.requests[0].body);
    REQUIRE(chat != nullptr);
    for (const proto::Message& m : chat->messages) text += m.joined() + "\n";
    return text;
  }
};

}  // namespace

TEST_CASE("through the core: History › World's news comes with the flags' frame, moves with it and goes at the title") {
  PilotSession s;
  REQUIRE(s.core.load_content(with_pilot_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  REQUIRE(s.watch.has_value());
  const std::vector<std::string> met = {"roderika"};
  CHECK(s.core.world_news(met) == proto::WorldNews{});  // the title
  (void)s.feed(in(playthrough_ready()));
  s.world(4);
  REQUIRE(s.core.state().phase == Phase::InWorld);
  CHECK(s.core.world_news(met) == proto::WorldNews{});  // a new journey: nothing has changed
  const std::uint64_t quiet = s.core.world_rev();
  s.world(4);
  CHECK(s.core.world_rev() == quiet);  // the same reading: nobody asks again
  s.flags = {{"boss.godrick", true}};
  s.world(1);
  CHECK(s.core.world_rev() > quiet);
  const proto::WorldNews news = s.core.world_news(met);
  REQUIRE(news.changes.size() == 1);
  CHECK(news.changes[0].title == "The fall of the castle on the cliffs");
  REQUIRE(news.heard.size() == 1);
  CHECK(news.heard[0].person == "roderika");
  CHECK(s.core.world_news({}).heard.empty());  // nobody met: the change alone
  CHECK(s.core.world_news({}).changes == news.changes);
  s.t += 250;
  (void)s.feed(in(title(s.t)));
  CHECK(s.core.world_news(met) == proto::WorldNews{});
}

TEST_CASE("through the core: the watch list goes out once, a frame of it grounds the pilot's prompt, the title forgets it") {
  PilotSession s;
  REQUIRE(s.core.load_content(with_pilot_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  REQUIRE(s.watch.has_value());
  REQUIRE(s.watch->ids != nullptr);
  CHECK(s.watch->ids->size() == numbered(s.core.knowledge()));
  s.watch.reset();
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  CHECK_FALSE(s.watch.has_value());  // once per load
  s.watch = proto::GameCommand::SetWatchFlags{s.core.watch_list().version,
                                              std::make_shared<const std::vector<std::uint32_t>>(s.core.watch_list().ids)};
  s.flags = {{"boss.godrick", true}, {"boss.radahn", true}, {"story.star_fell", true}};
  (void)s.feed(in(playthrough_ready()));
  s.world(30);
  REQUIRE(s.core.state().phase == Phase::InWorld);
  CHECK(s.core.flags().have_frame);
  const std::string text = s.ask("What news on the road?");
  CHECK(text.find(std::string("In the land, you know: ") + kStarTie) != std::string::npos);
  CHECK(text.find(std::string("In the land, you have heard: ") + kCastleTie + " " + kGeneral) != std::string::npos);
  CHECK(text.find("You, now:") == std::string::npos);  // unhurt and calm: no line
  // The game's realm verifies none of the test catalogue's ci: records, so it watches nothing and sends nothing.
  Core game;
  REQUIRE(game.load_content(with_pilot_overrides(), Realm::Game).empty());
  CHECK(game.watch_list().ids.empty());
  const Outputs o = game.step(in(data_ready()), 0);
  CHECK(std::none_of(o.game.begin(), o.game.end(), [](const proto::GameCommand& c) {
    return std::holds_alternative<proto::GameCommand::SetWatchFlags>(c.payload);
  }));
}

TEST_CASE("through the core: the flag state stands in the snapshot's region (O198), kept while no place is read") {
  PilotSession s;
  REQUIRE(s.core.load_content(with_pilot_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  REQUIRE(s.watch.has_value());
  (void)s.feed(in(playthrough_ready()));
  s.world(4);
  REQUIRE(s.core.state().phase == Phase::InWorld);
  REQUIRE(s.core.flags().have_frame);
  CHECK_FALSE(s.core.flags().region.has_value());  // no place block: region() reads Unknown, as before
  s.region = "liurnia";
  s.world(1);
  CHECK(s.core.flags().region == std::optional<std::string>("liurnia"));
  const Knowledge& k = s.core.knowledge();
  CHECK(k.eval("region('liurnia')", s.core.flags(), k.derive(s.core.flags())) == Tri::T);
  s.region.reset();  // a snapshot with no place block (a load screen): the last region stays
  s.world(1);
  CHECK(s.core.flags().region == std::optional<std::string>("liurnia"));
  s.region = "limgrave";
  s.world(1);
  CHECK(s.core.flags().region == std::optional<std::string>("limgrave"));
}

TEST_CASE("regions.toml's maps: a block of one goes before its area; no other map, and none of the open world's") {
  const std::string path = "regions.toml", academy = "maps = [\"m14\"]";
  for (const char* bad : {"m1", "10", "m60", "m61_40", "m11-10", "m11_1", "M11"}) {
    CAPTURE(bad);
    const auto errors = build_errors(path, academy, "maps = [\"" + std::string(bad) + "\"]");
    CHECK(errors.size() == 1);
    CHECK(has_part(errors, "region[5].maps: each is a map of the game's below m60, as m13 or m11_10"));
  }
  const auto twice = build_errors(path, academy, "maps = [\"m14\", \"m11_05\"]");  // the city's already
  CHECK(twice.size() == 1);
  CHECK(has_part(twice, "maps: a map belongs to one region"));
  CHECK(build_errors(path, academy, "maps = [\"m14\", \"m11\"]").empty());          // the rest of the city's area

  // The shipped table: every map of it, and maps it must leave alone.
  PilotSession s;
  REQUIRE(s.core.load_content(with_pilot_overrides(), Realm::Eval).empty());
  const Knowledge& k = s.core.knowledge();
  const auto at = [&](int area, int block) {
    return std::string(k.region_at(proto::BlockId::of(static_cast<std::uint8_t>(area), static_cast<std::uint8_t>(block), 0, 0)));
  };
  CHECK(at(10, 0) == "stormveil");
  CHECK(at(11, 0) == "leyndell");
  CHECK(at(11, 5) == "leyndell");
  CHECK(at(11, 10) == "roundtable");
  CHECK(at(12, 2) == "underground");
  CHECK(at(12, 3) == "depths");
  CHECK(at(13, 0) == "farum_azula");
  CHECK(at(14, 0) == "raya_lucaria");
  CHECK(at(15, 0) == "haligtree");
  CHECK(at(16, 0) == "volcano_manor");
  CHECK(at(35, 0) == "depths");
  for (const auto& [area, block] : {std::pair{10, 1}, {18, 0}, {19, 0}, {31, 0}, {39, 20}, {60, 42}, {61, 48}, {0, 0}}) {
    CAPTURE(area);
    CHECK(at(area, block).empty());
  }
}

TEST_CASE("regions.toml: a region's areas and the regions beside it are checked, and the shipped ones cover the open world") {
  const std::string path = "regions.toml", academy = "maps = [\"m14\"]";
  const auto twice = build_errors(path, academy, academy + "\nareas = [61000]");  // the first land's already
  CHECK(twice.size() == 1);
  CHECK(has_part(twice, "region[5].areas: an area belongs to one region"));
  CHECK(build_errors(path, academy, academy + "\nareas = [14000]").empty());
  for (const char* bad : {"no_such_land", "raya_lucaria", "liurnia"}) {  // none, itself, and one that doesn't name it back
    CAPTURE(bad);
    const auto errors = build_errors(path, academy, academy + "\nbeside = [\"" + std::string(bad) + "\"]");
    CHECK(errors.size() == 1);
    CHECK(has_part(errors, "region[5].beside: each is another region, which names this one too"));
  }
  PilotSession s;
  REQUIRE(s.core.load_content(with_pilot_overrides(), Realm::Eval).empty());
  const Knowledge& k = s.core.knowledge();
  for (const auto& [area, key] : {std::pair{61000u, "limgrave"}, {61001u, "stormhill"}, {61002u, "weeping_peninsula"},
                                  {62000u, "liurnia"}, {62001u, "liurnia"}, {62002u, "liurnia"}, {63000u, "altus"},
                                  {63001u, "gelmir"}, {63002u, "altus"}, {64000u, "caelid"}, {64001u, "dragonbarrow"},
                                  {64002u, "caelid"}, {65000u, "mountaintops"}, {65001u, "mountaintops"},
                                  {65002u, "snowfield"}}) {
    CAPTURE(area);
    CHECK(k.region_of_area(area) == std::string_view(key));
  }
  for (const std::uint32_t none : {0u, 6800u, 18000u, 39200u, 63003u}) {
    CAPTURE(none);
    CHECK(k.region_of_area(none).empty());
  }
}

TEST_CASE("through the core: a step once seen set is kept with the journey, though the game takes its flag back") {
  PilotSession s;
  REQUIRE(s.core.load_content(with_pilot_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  REQUIRE(s.watch.has_value());
  const Catalogue& cat = s.core.knowledge().catalogue();
  const std::size_t met = *cat.find("blaidd.darriwil"), sworn = *cat.find("blaidd.sworn");
  const auto now = [&](std::size_t i) { return std::pair{s.core.flags().flag(i), s.core.flags().past(i)}; };
  (void)s.feed(in(playthrough_ready()));
  s.world(4);
  CHECK(now(met) == std::pair{Tri::F, Tri::F});
  s.flags = {{"blaidd.darriwil", true}};
  s.world(4);
  CHECK(now(met) == std::pair{Tri::T, Tri::T});
  s.flags = {{"blaidd.sworn", true}};
  s.world(4);
  CHECK(now(met) == std::pair{Tri::F, Tri::T});
  CHECK(now(sworn) == std::pair{Tri::T, Tri::T});
  std::vector<std::string> kept = {"f" + std::to_string(cat.flags[met].id), "f" + std::to_string(cat.flags[sworn].id)};
  std::sort(kept.begin(), kept.end());
  CHECK(s.core.store().reached() == kept);
}

TEST_CASE("through the core: a great fight's turn is told once as it rises, not when it is found set, and moves nobody") {
  PilotSession s;
  REQUIRE(s.core.load_content(builtin_content(), Realm::Game).empty());
  const Catalogue& cat = s.core.knowledge().catalogue();
  const std::size_t gate = *cat.find("turn.margit"), hall = *cat.find("turn.godrick");
  (void)s.feed(in(data_ready()));
  REQUIRE(s.watch.has_value());
  s.flags = {{"turn.godrick", true}};
  (void)s.feed(in(playthrough_ready()));
  s.world(4);
  CHECK(s.steps.empty());
  const auto stages = [&] {
    std::vector<std::size_t> out;
    for (const auto& p : s.core.known_view().personas) out.push_back(p.stage);
    return out;
  };
  const auto before = stages();
  s.flags["turn.margit"] = true;
  s.world(4);
  REQUIRE(s.steps.size() == 1);
  CHECK(s.steps[0].what == StepSeen::What::Rose);
  CHECK(s.steps[0].number == cat.flags[gate].id);
  CHECK(s.steps[0].also == std::vector<std::uint32_t>{cat.flags[hall].id});
  CHECK(s.core.flags().flag(gate) == Tri::T);
  CHECK(stages() == before);
  s.flags = {};  // the next try
  s.world(4);
  CHECK(s.core.flags().flag(gate) == Tri::F);
  CHECK(s.core.flags().past(gate) == Tri::T);
  s.flags["turn.margit"] = true;
  s.world(4);
  CHECK(s.steps.size() == 1);
}

TEST_CASE("through the core: a step's number is told as it rises, and borne out or not by the body it puts there") {
  PilotSession s;
  REQUIRE(s.core.load_content(with_pilot_overrides(), Realm::Eval).empty());
  const Knowledge& k = s.core.knowledge();
  const auto id = [&](const char* alias) { return k.catalogue().flags[*k.catalogue().find(alias)].id; };
  const std::uint32_t sworn = id("blaidd.sworn"), met = id("blaidd.darriwil");
  const auto row = std::find_if(k.step_bodies().begin(), k.step_bodies().end(),
                                [&](const StepBodies& b) { return b.number == sworn; });
  REQUIRE(row != k.step_bodies().end());
  (void)s.feed(in(data_ready()));
  REQUIRE(s.watch.has_value());
  s.flags = {{"blaidd.darriwil", true}};
  (void)s.feed(in(playthrough_ready()));
  s.world(4);
  CHECK(s.steps.empty());  // set at the first frame: it rose earlier
  s.flags["blaidd.sworn"] = true;
  s.world(4);
  REQUIRE(s.steps.size() == 1);
  CHECK(s.steps[0].what == StepSeen::What::Rose);
  CHECK(s.steps[0].number == sworn);
  CHECK(s.steps[0].journey == 1);
  CHECK(s.steps[0].also == std::vector<std::uint32_t>{met});
  // The game takes it back and sets it again: it was told once in this journey.
  s.flags["blaidd.sworn"] = false;
  s.world(2);
  s.flags["blaidd.sworn"] = true;
  s.world(2);
  CHECK(s.steps.size() == 1);
  // Whom the number puts there stands near for two seconds: the step moved in play, so it proves nothing yet.
  s.entity = row->bodies.front();
  s.world(20);
  CHECK(s.steps.size() == 1);  // never drawn, so nobody can tell that they are there
  s.drawn = true;
  s.world(8);
  CHECK(s.steps.size() == 1);
  s.world(2);
  REQUIRE(s.steps.size() == 2);
  CHECK(s.steps[1].what == StepSeen::What::Met);
  CHECK(s.steps[1].number == sworn);
  CHECK(s.steps[1].body == s.entity);
  CHECK(s.steps[1].reading == StepSeen::Reading::Right);
  CHECK(s.steps[1].moved);
  CHECK(s.steps[1].also == std::vector<std::uint32_t>{met});
  s.world(20);
  CHECK(s.steps.size() == 2);
  // The game loads: now the number has put them there.
  const auto load = [&] {
    s.screen = proto::Screen::Loading;
    s.world(3);
    s.screen = proto::Screen::InGame;
  };
  load();
  s.world(20);
  REQUIRE(s.steps.size() == 3);
  CHECK(s.steps[2].reading == StepSeen::Reading::Right);
  CHECK_FALSE(s.steps[2].moved);
  // The talk takes the number back, and they stand there until the next load: nothing is said.
  s.flags["blaidd.sworn"] = false;
  s.world(20);
  CHECK(s.steps.size() == 3);
  // After it the game has them loaded and switched off, as it keeps every body but one (there.hpp): that proves nothing.
  s.drawn = false;
  load();
  s.world(20);
  CHECK(s.steps.size() == 3);
  // Drawn there after all, without the number: the reading of the files is wrong.
  s.drawn = true;
  s.world(20);
  REQUIRE(s.steps.size() == 4);
  CHECK(s.steps[3].reading == StepSeen::Reading::Wrong);
  CHECK_FALSE(s.steps[3].moved);
  // A step that rises while the game loads is told in the world after.
  s.entity = 0;
  s.screen = proto::Screen::Loading;
  s.world(1);
  s.flags["blaidd.searching"] = true;
  s.world(2);
  CHECK(s.steps.size() == 4);
  s.screen = proto::Screen::InGame;
  s.world(20);
  REQUIRE(s.steps.size() == 5);
  CHECK(s.steps[4].what == StepSeen::What::Rose);
  CHECK(s.steps[4].number == id("blaidd.searching"));
}

TEST_CASE("through the core: the region comes from the map the Tarnished is on, and goes in the open world") {
  PilotSession s;
  REQUIRE(s.core.load_content(with_pilot_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  REQUIRE(s.watch.has_value());
  (void)s.feed(in(playthrough_ready()));
  s.world(4);
  REQUIRE(s.core.flags().have_frame);
  s.block = proto::BlockId::of(14, 0, 0, 0);
  s.world(1);
  CHECK(s.core.flags().region == std::optional<std::string>("raya_lucaria"));
  s.block = {};  // no map read, as in a load: the last region stays
  s.world(1);
  CHECK(s.core.flags().region == std::optional<std::string>("raya_lucaria"));
  s.block = proto::BlockId::of(60, 42, 36, 0);  // the open world's: unknown, which refuses nobody
  s.world(1);
  CHECK_FALSE(s.core.flags().region.has_value());
  // Where they have stood stays known (O207's latch).
  const Knowledge& k = s.core.knowledge();
  CHECK(k.eval("reached('raya_lucaria')", s.core.flags(), k.derive(s.core.flags())) == Tri::T);
  s.region = "liurnia";  // a snapshot that names a region is believed
  s.block = proto::BlockId::of(14, 0, 0, 0);
  s.world(1);
  CHECK(s.core.flags().region == std::optional<std::string>("liurnia"));
}

TEST_CASE("through the core: in the open world the region is the nearest site of grace's, with the regions beside it") {
  PilotSession s;
  REQUIRE(s.core.load_content(with_pilot_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  REQUIRE(s.watch.has_value());
  (void)s.feed(in(playthrough_ready()));
  s.block = proto::BlockId::of(60, 42, 36, 0);
  s.area = 61000;
  s.world(4);
  REQUIRE(s.core.flags().have_frame);
  using Beside = std::vector<std::string>;
  CHECK(s.core.flags().region == std::optional<std::string>("limgrave"));
  CHECK(s.core.flags().beside == Beside{"stormhill", "weeping_peninsula", "caelid"});
  CHECK(s.core.store().reached() == Beside{"limgrave"});
  s.block = {};  // a load: the last region stays, and how it was told
  s.world(1);
  CHECK(s.core.flags().beside.size() == 3);
  s.block = proto::BlockId::of(14, 0, 0, 0);  // a map of its own goes before the grace, and stands alone
  s.world(1);
  CHECK(s.core.flags().region == std::optional<std::string>("raya_lucaria"));
  CHECK(s.core.flags().beside.empty());
  s.block = proto::BlockId::of(60, 47, 42, 0);  // an area that is nobody's region: unknown
  s.area = 63003;
  s.world(1);
  CHECK_FALSE(s.core.flags().region.has_value());
  CHECK(s.core.flags().beside.empty());
}

TEST_CASE("through the core: a bloodied pilot says so in block 9, unless self-awareness is off; chat off opens nothing") {
  const auto boot = [](PilotSession& s, const Behaviour& b) {
    REQUIRE(s.core.load_content(with_pilot_overrides(), Realm::Eval).empty());
    REQUIRE_FALSE(s.core.set_behaviour(b).has_value());
    (void)s.feed(in(data_ready()));
    (void)s.feed(CoreInput{proto::NetHealth{true}});
    (void)s.feed(in(playthrough_ready()));
    s.hp = proto::Meter{60, 100};
    s.world(30);
  };
  PilotSession aware;
  boot(aware, Behaviour{});
  CHECK(aware.ask("Are you hurt?").find("You, now: bloodied.") != std::string::npos);
  PilotSession quiet;
  Behaviour off_self;
  off_self.features.self_awareness = false;
  boot(quiet, off_self);
  CHECK(quiet.ask("Are you hurt?").find("You, now:") == std::string::npos);
  // The same for one persona alone, by its allowance; and `dialogue` off is a silent persona: its open conversation
  // ends at the next step, no hint shows, and the key opens nothing.
  const auto refuse = [](Allow key) {
    Behaviour b;
    b.allow["persona:kale"].keys[static_cast<std::size_t>(key)] = false;
    return b;
  };
  PilotSession one;
  boot(one, refuse(Allow::SelfAwareness));
  CHECK(one.ask("Are you hurt?").find("You, now:") == std::string::npos);
  REQUIRE_FALSE(one.core.set_behaviour(refuse(Allow::Dialogue)).has_value());
  one.world(1);
  CHECK(one.core.conversation().state() == proto::ConvState::Closed);
  CHECK(one.last.ended == EndReason::NpcState);
  one.world(20);
  CHECK_FALSE(one.last.ui.hint.has_value());
  CHECK(one.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}}).ui.chat.view !=
        proto::BoxView::Open);
  REQUIRE_FALSE(one.core.set_behaviour(Behaviour{}).has_value());
  one.world(20);
  CHECK(one.last.ui.hint.has_value());
  // features.chat off: an open conversation ends at the next step, and the key opens nothing, with no hint.
  Behaviour off;
  off.features.chat = false;
  REQUIRE_FALSE(quiet.core.set_behaviour(off).has_value());
  quiet.world(1);
  CHECK(quiet.core.conversation().state() == proto::ConvState::Closed);
  CHECK(quiet.last.ended == EndReason::Closed);
  quiet.world(20);
  CHECK_FALSE(quiet.last.ui.hint.has_value());
  const Outputs o = quiet.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  CHECK(o.ui.chat.view != proto::BoxView::Open);
}
