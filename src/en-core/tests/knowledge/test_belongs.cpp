// A persona's [belongs] (proposal 0009 §2.1, "part of their profile"): read from its persona file, checked there, given
// to the deriver through its knowledge file (or one made for it), never from its knowledge file, and never in a prompt.
// The fixtures' persona test_stake and library; invented data throughout.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "en/core/units_lint.hpp"
#include "units_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr const char* kStake = "personas/test_stake.toml";
constexpr const char* kStakeFile = "knowledge/npcs/test_stake.toml";

// What test_stake is: a warrior, and bound to the burning once it knows the castle has fallen.
constexpr const char* kBelongs = R"toml(
[belongs]
kinds = ["warrior"]

[[belongs.tie]]
to   = "lore.history.test_age.burning"
as   = "witness"
when = ["knows('castle_fallen')"]
)toml";

// A knowledge file for test_stake that links nothing by hand.
constexpr const char* kPlainFile = R"toml(schema = 1
npc    = "test_stake"
drafted = "hand"
review  = "fixture"

[[segment]]
id        = "road"
when      = ["true"]
mode      = "always"
certainty = "fact"
priority  = 80
text      = "The castle road is quiet at dusk."
)toml";

ContentFile& file_at(std::vector<ContentFile>& files, const std::string& path) {
  const auto it = std::find_if(files.begin(), files.end(), [&](const ContentFile& f) { return f.path == path; });
  REQUIRE_MESSAGE(it != files.end(), path);
  return *it;
}

void swap_text(std::vector<ContentFile>& files, const std::string& path, const std::string& from, const std::string& to) {
  ContentFile& f = file_at(files, path);
  const auto at = f.text.find(from);
  REQUIRE_MESSAGE(at != std::string::npos, from);
  f.text.replace(at, from.size(), to);
}

// The persona with `belongs` laid on its file, the burning heard by warriors, and its knowledge file as `knowledge`
// says: "plain" (no hand links), "none" (no file) or "as is" (the fixture's, with its hand links).
std::vector<ContentFile> with_belongs(const std::string& belongs = kBelongs, const std::string& knowledge = "plain") {
  std::vector<ContentFile> files = units_files();
  file_at(files, kStake).text += belongs;
  swap_text(files, "knowledge/lore/things/test_bridge.toml", "id      = \"lore.things.test_bridge.toll_bridge\"\n",
            "id      = \"lore.things.test_bridge.toll_bridge\"\naudience = [\"kind:warrior\"]\n");
  if (knowledge == "plain") file_at(files, kStakeFile).text = kPlainFile;
  if (knowledge == "none") std::erase_if(files, [](const ContentFile& f) { return f.path == kStakeFile; });
  return files;
}

std::vector<std::string> load_errors(const std::vector<ContentFile>& files) {
  auto pack = load_content(files);
  REQUIRE_FALSE(pack.has_value());
  std::vector<std::string> out;
  for (const ContentError& e : pack.error()) out.push_back(describe(e));
  return out;
}

std::vector<std::string> build_errors(const std::vector<ContentFile>& files) {
  auto pack = load_content(files);
  REQUIRE_MESSAGE(pack.has_value(), (pack ? std::string() : describe(pack.error().front())));
  const std::vector<KnowledgeSubject> characters = units_characters();
  auto k = Knowledge::build(*pack, characters);
  std::vector<std::string> out;
  if (!k) {
    for (const ContentError& e : k.error()) out.push_back(describe(e));
  }
  return out;
}

UnitsWorld built(const std::vector<ContentFile>& files) {
  auto pack = load_content(files);
  REQUIRE_MESSAGE(pack.has_value(), (pack ? std::string() : describe(pack.error().front())));
  const std::vector<KnowledgeSubject> characters = units_characters();
  auto k = Knowledge::build(*pack, characters);
  REQUIRE_MESSAGE(k.has_value(), (k ? std::string() : describe(k.error().front())));
  return UnitsWorld{std::move(*pack), std::move(*k)};
}

bool holds(const UnitsWorld& w, const NpcKnowledge& n, std::string_view entry) {
  return std::any_of(n.linked.begin(), n.linked.end(), [&](const LinkedUnit& u) {
    return w.knowledge.knowledge_files().entries[u.entry].id == entry;
  });
}

}  // namespace

TEST_CASE("0009: a persona's [belongs] is read from its persona file, and never reaches its record for a prompt") {
  auto pack = load_content(with_belongs());
  REQUIRE_MESSAGE(pack.has_value(), (pack ? std::string() : describe(pack.error().front())));
  const Persona* p = pack->persona("test_stake");
  REQUIRE(p != nullptr);
  const Belongs& b = p->belongs;
  CHECK(b.given);
  CHECK(b.file == kStake);
  CHECK(b.line > 0);
  CHECK_FALSE(b.ground_given);
  CHECK(b.kinds == std::vector<std::string>{"warrior"});
  REQUIRE(b.ties.size() == 1);
  CHECK(b.ties[0].to == "lore.history.test_age.burning");
  CHECK(b.ties[0].as == "witness");
  CHECK(b.ties[0].at == "belongs.tie[0]");
  CHECK(b.ties[0].when.given);
  CHECK(b.ties[0].when.source == std::vector<std::string>{"knows('castle_fallen')"});
  // Code only: what a prompt reads of the persona holds none of it, at any stage.
  for (std::size_t s = 0; s < p->stages.size(); ++s) {
    const std::string record = p->resolved(s).dump();
    CHECK(record.find("belongs") == std::string::npos);
    CHECK(record.find("warrior") == std::string::npos);
    CHECK(record.find("test_age") == std::string::npos);
  }
  // A persona without the table has none.
  auto plain = load_content(units_files());
  REQUIRE(plain.has_value());
  CHECK_FALSE(plain->persona("test_stake")->belongs.given);
}

TEST_CASE("0009: what a persona's [belongs] says of itself is checked in its persona file") {
  const auto has = [](const std::vector<std::string>& errors, const std::string& words) {
    return std::any_of(errors.begin(), errors.end(), [&](const std::string& e) {
      return e.rfind(kStake, 0) == 0 && e.find(words) != std::string::npos;
    });
  };
  CHECK(has(load_errors(with_belongs("\n[belongs]\n[[belongs.also]]\nrace = \"human\"\nfaction = \"roundtable\"\n")),
            "belongs.also[0]: names one of race, faction or kind"));
  CHECK(has(load_errors(with_belongs("\n[belongs]\n[[belongs.tie]]\nto = \"lore.history.test_age.burning\"\ninside = true\n")),
            "belongs.tie[0].inside: an involvement from inside names the criteria that open it"));
  CHECK(has(load_errors(with_belongs("\n[belongs]\n[[belongs.tie]]\nto = \"lore.history.test_age.burning\"\nas = \"Witness\"\n")),
            "belongs.tie[0].as: must be a slug of at most 32 characters"));
  CHECK(has(load_errors(with_belongs("\n[belongs]\ncreed = [\"none\"]\n")), "belongs: has an unknown key"));
  // Forty ties at most: the people best known in the story stand beside many, and one who goes with the Tarnished
  // through every land knows each (B100).
  std::string ties = "\n[belongs]\n";
  for (std::size_t i = 0; i < kTieMax; ++i) ties += "[[belongs.tie]]\nto = \"lore.history.test_age.burning\"\n";
  CHECK(load_content(with_belongs(ties)).has_value());
  ties += "[[belongs.tie]]\nto = \"lore.history.test_age.burning\"\n";
  CHECK(has(load_errors(with_belongs(ties)), "must hold 1 to 40 entries"));
  // What it names is checked once the knowledge is built, and the error names the persona file.
  const auto build_has = [&](const std::string& belongs, const std::string& words) {
    return has(build_errors(with_belongs(belongs)), words);
  };
  CHECK(build_has("\n[belongs]\nkinds = [\"smuggler\"]\n", "belongs.kinds: names no kind"));
  CHECK(build_has("\n[belongs]\nbeen = [\"nowhere\"]\n", "belongs.been: names no region"));
  CHECK(build_has("\n[belongs]\nheard = [\"nowhere\"]\n", "belongs.heard: names no region"));
  CHECK(build_has("\n[belongs]\n[[belongs.tie]]\nto = \"lore.history.test_age.nothing\"\n",
                  "belongs.tie[0].to: names no entry of the library, or no part of it"));
  CHECK(build_has("\n[belongs]\n[[belongs.also]]\nrace = \"giant\"\n", "belongs.also[0].race: is no race of identity/types.toml's [tags]"));
  // A membership's criteria open the units it gives: a criterion that does not compile is the persona file's.
  CHECK(build_has("\n[belongs]\n[[belongs.tie]]\nto = \"lore.history.test_age.burning\"\nwhen = [\"flag('nothing_at_all')\"]\n",
                  "belongs.tie[0].when[0]"));
}

TEST_CASE("0009: the deriver gives a persona the library by its profile's [belongs]") {
  for (const char* knowledge : {"plain", "none"}) {
    CAPTURE(knowledge);
    const UnitsWorld w = built(with_belongs(kBelongs, knowledge));
    const NpcKnowledge* n = w.knowledge.knowledge_files().npc("test_stake");
    REQUIRE(n != nullptr);
    CHECK(n->belongs.given);
    CHECK(n->belongs.file == kStake);
    // Its own knowledge file when it has one; else one made for it, under its persona file's name.
    CHECK(n->file == (std::string(knowledge) == "none" ? std::string(kStake) : std::string(kStakeFile)));
    // By its kind, as fact, always; and the burning behind its involvement, once the castle's fall is known.
    CHECK(holds(w, *n, "lore.things.test_bridge.toll_bridge"));
    CHECK(std::any_of(n->paths.begin(), n->paths.end(), [](const DerivedPath& p) { return p.by == "kind:warrior" && p.gate.empty(); }));
    const auto tie = std::find_if(n->paths.begin(), n->paths.end(), [&](const DerivedPath& p) { return p.gate == "belongs.tie[0]"; });
    REQUIRE(tie != n->paths.end());
    CHECK(w.knowledge.knowledge_files().entries[tie->entry].id == "lore.history.test_age.burning");
    CHECK(tie->by == "tie");
    // The made file keeps the library's order of files.
    const auto& npcs = w.knowledge.knowledge_files().npcs;
    CHECK(std::is_sorted(npcs.begin(), npcs.end(), [](const NpcKnowledge& a, const NpcKnowledge& b) { return a.npc < b.npc; }));
  }
  // The same [belongs] in the persona file and in a character's form give the same: the character's file is unchanged.
  const UnitsWorld before = built(units_files());
  const UnitsWorld after = built(with_belongs());
  CHECK(before.knowledge.knowledge_files().npc("test_tollwarden")->linked ==
        after.knowledge.knowledge_files().npc("test_tollwarden")->linked);
}

TEST_CASE("0009: one apart holds nothing of what everyone knows, and keeps what its kinds and involvements give") {
  // The burning is everyone's here, and the bridge the warriors'.
  const auto held = [&](const std::string& belongs) {
    std::vector<ContentFile> files = with_belongs(belongs);
    swap_text(files, "knowledge/lore/history/test_age.toml", "id      = \"lore.history.test_age.burning\"\n",
              "id      = \"lore.history.test_age.burning\"\naudience = [\"all\"]\n");
    const UnitsWorld w = built(files);
    const NpcKnowledge* n = w.knowledge.knowledge_files().npc("test_stake");
    REQUIRE(n != nullptr);
    std::string out;
    for (const DerivedPath& p : n->paths) out += p.by + " ";
    return out;
  };
  const std::string kinds = "\n[belongs]\nkinds = [\"warrior\"]\n";
  const std::string told = held(kinds);
  CHECK(told.find("all") != std::string::npos);
  CHECK(told.find("kind:warrior") != std::string::npos);
  const std::string apart = held(kinds + "apart = true\n");
  CHECK(apart.find("all") == std::string::npos);
  CHECK(apart.find("kind:warrior") != std::string::npos);
  const std::string tied = held(kinds + "apart = true\n\n[[belongs.tie]]\nto = \"lore.history.test_age.burning\"\n");
  CHECK(tied.find("tie") != std::string::npos);  // its own involvement gives the thing all the same
}

TEST_CASE("0009: a persona's [belongs] is in its persona file alone, and its knowledge file links nothing by hand") {
  const auto has = [](const std::vector<std::string>& errors, const std::string& words) {
    return std::any_of(errors.begin(), errors.end(), [&](const std::string& e) {
      return e.rfind(kStakeFile, 0) == 0 && e.find(words) != std::string::npos;
    });
  };
  // In its knowledge file: refused, whether or not the persona file has one too.
  std::vector<ContentFile> files = units_files();
  file_at(files, kStakeFile).text = std::string(kPlainFile) + "\n[belongs]\nkinds = [\"warrior\"]\n";
  CHECK(has(build_errors(files), "belongs: a persona's is part of its profile, in its persona file (proposal 0009)"));
  files = with_belongs();
  file_at(files, kStakeFile).text += "\n[belongs]\nkinds = [\"warrior\"]\n";
  CHECK(has(build_errors(files), "belongs: a persona's is part of its profile, in its persona file (proposal 0009)"));
  // Beside its persona's [belongs], the fixture's hand links are refused.
  CHECK(has(build_errors(with_belongs(kBelongs, "as is")), ".link: a file with [belongs] links nothing by hand"));
  // A character with no persona file keeps its [belongs] in its knowledge file (test_derive.cpp's toll-warden).
}

TEST_CASE("WHY§1091: a membership carries the level of what its criteria read") {
  // A membership that reads the castle lord's fall itself, a flag of level 1. (One opened by since() of a stage
  // reads no level: the stage is its own event seen, O207.)
  const auto tie = [](const std::string& extra) {
    return std::string("\n[belongs]\nkinds = [\"warrior\"]\n\n[[belongs.tie]]\nto   = \"lore.history.test_age.burning\"\n"
                       "when = [\"flag('boss.godrick')\"]\n") + extra;
  };
  const auto kn5 = [](const UnitsWorld& w) {
    std::vector<LintState> states;
    for (const char* name : {"fresh", "after_godrick"}) states.push_back(LintState{name, units_state(w, name)});
    std::vector<std::string> out;
    for (const UnitFinding& f : lint_units(w.knowledge, states)) {
      if (f.rule == "KN5") out.push_back(describe(f));
    }
    return out;
  };
  const auto derived_spoiler = [](const UnitsWorld& w) {
    const NpcKnowledge* n = w.knowledge.knowledge_files().npc("test_stake");
    REQUIRE(n != nullptr);
    int most = -1;
    for (const Segment& seg : n->segments) {
      if (seg.derived && seg.when.source == std::vector<std::string>{"flag('boss.godrick')"}) most = std::max<int>(most, seg.spoiler);
    }
    return most;
  };
  // Without a level the segment it makes stands at 0, below what opens it: KN5 refuses it.
  const UnitsWorld bare = built(with_belongs(tie("")));
  CHECK(derived_spoiler(bare) == 0);
  const std::vector<std::string> refused = kn5(bare);
  CHECK_MESSAGE(any_has(refused, "personas/test_stake.toml"), joined(refused));
  CHECK_MESSAGE(any_has(refused, "belongs.tie[0].spoiler: lower than the flags and world stages its criteria read"), joined(refused));
  // With the level of what it reads, the segment takes it and KN5 is content.
  const UnitsWorld levelled = built(with_belongs(tie("spoiler = 1\n")));
  CHECK(derived_spoiler(levelled) == 1);
  CHECK_MESSAGE(kn5(levelled).empty(), joined(kn5(levelled)));
  // A level is for a membership its criteria open, and it is 0 to 3.
  const auto has = [](const std::vector<std::string>& errors, const std::string& words) {
    return std::any_of(errors.begin(), errors.end(), [&](const std::string& e) { return e.find(words) != std::string::npos; });
  };
  CHECK(has(load_errors(with_belongs("\n[belongs]\n[[belongs.tie]]\nto = \"lore.history.test_age.burning\"\nspoiler = 1\n")),
            "belongs.tie[0].spoiler: a level is for a membership opened by criteria"));
  CHECK(has(load_errors(with_belongs("\n[belongs]\n[[belongs.also]]\nkind = \"warrior\"\nspoiler = 2\n")),
            "belongs.also[0].spoiler: a level is for a membership opened by criteria"));
  CHECK_FALSE(load_errors(with_belongs(tie("spoiler = 4\n"))).empty());
}

TEST_CASE("S14.1.c: a stage the persona's own [belongs] names shows something of its own, as one its knowledge file names") {
  // The plain knowledge file names no stage; the tie alone names castle_news, which then holds back while Unknown.
  const std::string tie = "\n[belongs]\nkinds = [\"warrior\"]\n\n[[belongs.tie]]\nto   = \"lore.history.test_age.burning\"\n"
                          "when = [\"since('castle_news')\"]\n";
  auto pack = load_content(with_belongs(tie));
  REQUIRE_MESSAGE(pack.has_value(), (pack ? std::string() : describe(pack.error().front())));
  const Persona* p = pack->persona("test_stake");
  REQUIRE(p != nullptr);
  REQUIRE(p->stages.size() >= 2);
  CHECK(p->stages[1].id == "castle_news");
  CHECK(p->stages[1].shows);
  const UnitsWorld w = built(with_belongs(tie));  // and the knowledge builds: since() names a stage that shows
  CHECK(w.knowledge.knowledge_files().npc("test_stake") != nullptr);
}
