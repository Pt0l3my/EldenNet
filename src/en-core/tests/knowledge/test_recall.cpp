// Memory criteria (proposal 0008; O188 to O190): four terms an NPC's own segments may read, each one of the facts the
// engine folds from what the NPC perceived. They only narrow: a stranger's reading is every count 0, and the lints and
// the goldens read each term in the unit's favour, so no spoiler rule leans on one. On the knowledge fixtures, whose
// toll-warden tells of a back way from the third talk unless struck, and whose fixture persona keeps a fear for one
// who has fought beside it. Invented data, our own.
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

const std::string kWarden = "knowledge/npcs/test_tollwarden.toml";
const std::string kStake = "knowledge/npcs/test_stake.toml";

Recall recall(std::uint32_t met, std::uint32_t attacked = 0, std::uint32_t beside = 0, std::uint32_t saw_fall = 0) {
  return Recall{met, attacked, beside, saw_fall, false};
}

bool opens(const UnitsWorld& w, const char* npc, const FlagState& fs, const char* id, const Recall& r) {
  const std::vector<OpenUnit> open = w.knowledge.open_units(units_subject(w, npc), fs, w.knowledge.derive(fs), {}, r);
  return std::any_of(open.begin(), open.end(), [&](const OpenUnit& u) { return u.id == id; });
}

std::vector<ContentFile> with_segment(const std::string& path, const std::string& segment) {
  std::vector<ContentFile> files = units_files();
  for (ContentFile& f : files) {
    if (f.path == path) f.text += "\n[[segment]]\nid = \"added\"\n" + segment;
  }
  return files;
}

std::vector<std::string> lint_of(const UnitsWorld& w) {
  std::vector<LintState> states;
  for (const char* name : {"fresh", "after_godrick", "two_runes", "festival", "after_radahn", "after_mohg", "ashen",
                           "late_on", "after_morgott", "erdtree_burned"}) {
    states.push_back(LintState{name, units_state(w, name)});
  }
  std::vector<std::string> out;
  for (const UnitFinding& f : lint_units(w.knowledge, states)) {
    if (f.level != LintLevel::Report) out.push_back(describe(f));  // KN9's reports of the pilot's profiles aside
  }
  return out;
}

}  // namespace

TEST_CASE("K7: a memory term opens a unit by what the NPC remembers, and a stranger finds it shut") {
  const UnitsWorld w = units_world();
  const FlagState fresh = units_state(w, "fresh");
  // The toll-warden's back way: when = ["met >= 2 && !(attacked >= 1)"].
  CHECK_FALSE(opens(w, "test_tollwarden", fresh, "back_way", Recall{}));
  CHECK_FALSE(opens(w, "test_tollwarden", fresh, "back_way", recall(1)));
  CHECK(opens(w, "test_tollwarden", fresh, "back_way", recall(2)));
  CHECK(opens(w, "test_tollwarden", fresh, "back_way", recall(40)));
  CHECK_FALSE(opens(w, "test_tollwarden", fresh, "back_way", recall(2, 1)));
  // Counts it does not read change nothing.
  CHECK(opens(w, "test_tollwarden", fresh, "back_way", recall(2, 0, 3, 9)));
  // Its other units are as a stranger finds them, whatever is remembered.
  const auto ids = [&](const Recall& r) {
    std::vector<std::string> out;
    for (const OpenUnit& u : w.knowledge.open_units(units_subject(w, "test_tollwarden"), fresh, w.knowledge.derive(fresh), {}, r)) {
      if (u.id != "back_way") out.push_back(u.id);
    }
    return out;
  };
  CHECK(ids(Recall{}) == ids(recall(7, 2, 1, 4)));
  CHECK(ids(Recall{}) == ids(kRecallFavour));

  // Chosen by its topic like any unit, once it is open.
  const std::size_t warden = units_subject(w, "test_tollwarden");
  const std::vector<std::string> said = {"Is there a footbridge near here?"};
  TurnTalk talk;
  talk.player = said;
  const auto chosen = [&](const Recall& r) {
    const auto lines = w.knowledge.knowledge_lines(warden, fresh, w.knowledge.derive(fresh), talk, {}, r);
    return std::any_of(lines.begin(), lines.end(), [](const KnowledgeLine& l) { return l.id == "back_way"; });
  };
  CHECK_FALSE(chosen(Recall{}));
  CHECK(chosen(recall(2)));
}

TEST_CASE("K7: a memory term beside a stage's criterion: both must hold, and the stage answers for the spoiler") {
  const UnitsWorld w = units_world();
  // The fixture persona's fear: block self, when = ["since('castle_news') && beside >= 1"], spoiler 1.
  const FlagState fresh = units_state(w, "fresh");
  const FlagState fallen = units_state(w, "after_godrick");
  CHECK_FALSE(opens(w, "test_stake", fresh, "fear", recall(0, 0, 1)));
  CHECK_FALSE(opens(w, "test_stake", fresh, "fear", kRecallFavour));
  CHECK_FALSE(opens(w, "test_stake", fallen, "fear", Recall{}));
  CHECK(opens(w, "test_stake", fallen, "fear", recall(0, 0, 1)));
  // The castle's fall as an unverified lead: the stage is not settled, and no memory opens what it holds shut.
  const FlagState lead = unverified(w, fallen, "boss.godrick");
  CHECK_FALSE(opens(w, "test_stake", lead, "fear", recall(9, 0, 9, 9)));
  CHECK_FALSE(opens(w, "test_stake", lead, "fear", kRecallFavour));
  // Block 3's later truths take it with the rest.
  const std::size_t stake = units_subject(w, "test_stake");
  const auto self = [&](const Recall& r) { return w.knowledge.self_lines(stake, fallen, w.knowledge.derive(fallen), {}, r); };
  const std::string fear = "You fear the one you wait for died when the castle fell, and you have said so to no one.";
  CHECK(std::find(self(Recall{}).begin(), self(Recall{}).end(), fear) == self(Recall{}).end());
  const std::vector<std::string> beside = self(recall(0, 0, 1));
  CHECK(std::find(beside.begin(), beside.end(), fear) != beside.end());
}

TEST_CASE("K7: each of the four terms, plain, joined and under !") {
  struct Row {
    std::string when;
    Recall r;
    bool open;
  };
  const std::vector<Row> rows = {
      {"attacked >= 2", recall(0, 1), false},
      {"attacked >= 2", recall(0, 2), true},
      {"beside >= 1 || saw_fall >= 3", recall(0), false},
      {"beside >= 1 || saw_fall >= 3", recall(0, 0, 0, 2), false},
      {"beside >= 1 || saw_fall >= 3", recall(0, 0, 0, 3), true},
      {"beside >= 1 || saw_fall >= 3", recall(0, 0, 1), true},
      // Only a stranger: shut once they have spoken.
      {"!(met >= 1)", recall(0), true},
      {"!(met >= 1)", recall(1), false},
      {"!(!(met >= 2))", recall(1), false},
      {"!(!(met >= 2))", recall(2), true},
      {"met >= 1 && (beside >= 2 || !(attacked >= 1))", recall(1, 1, 1), false},
      {"met >= 1 && (beside >= 2 || !(attacked >= 1))", recall(1, 1, 2), true},
      // With a flag: the flag still has to hold.
      {"met >= 1 && boss('godrick')", recall(5), false},
  };
  for (const Row& row : rows) {
    CAPTURE(row.when);
    const std::vector<ContentFile> files =
        with_segment(kWarden, "when = [\"" + row.when + "\"]\ncertainty = \"fact\"\ntopics = [\"added\", \"invented\"]\n"
                              "text = \"An invented line.\"\n");
    auto pack = load_content(files);
    REQUIRE(pack.has_value());
    const std::vector<KnowledgeSubject> characters = units_characters();
    auto k = Knowledge::build(*pack, characters);
    REQUIRE_MESSAGE(k.has_value(), (k ? std::string() : describe(k.error().front())));
    const UnitsWorld w{std::move(*pack), std::move(*k)};
    const FlagState fresh = units_state(w, "fresh");
    CHECK(opens(w, "test_tollwarden", fresh, "added", row.r) == row.open);
    // In the unit's favour every memory term reads as it opens most: under ! as failing, plainly as holding. So the
    // favouring reading is never below any memory's, and only the flag is left to decide.
    const bool flagged = row.when.find("boss(") != std::string::npos;
    CHECK(opens(w, "test_tollwarden", fresh, "added", kRecallFavour) == !flagged);
    CHECK(opens(w, "test_tollwarden", units_state(w, "after_godrick"), "added", kRecallFavour));
  }
}

TEST_CASE("K7: a memory term stands only in a known or self segment of an NPC's own file, and takes >= and 1 to 999") {
  const char* place = "a memory term stands only in a known or self segment of an NPC's own file (proposal 0008)";
  // A news segment: what an NPC has heard of the world is the playthrough's alone.
  {
    const std::vector<std::string> errors = units_errors([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kWarden) {
          f.text += "\n[[segment]]\nid = \"added\"\nblock = \"news\"\nwhen = [\"met >= 1\"]\nnews = \"w:queen_fallen\"\n"
                    "certainty = \"rumour\"\nspoiler = 1\n";
        }
      }
    });
    CHECK_MESSAGE(any_has(errors, place), joined(errors));
  }
  // The library knows no NPC.
  {
    const std::vector<std::string> errors =
        units_errors_with("knowledge/lore/things/test_bridge.toml", "when = [\"world('queen_fallen')\"]",
                          "when = [\"world('queen_fallen') && met >= 1\"]");
    CHECK_MESSAGE(any_has(errors, place), joined(errors));
  }
  // A stage of a persona's track: where an NPC stands stays the playthrough's.
  {
    const std::vector<std::string> errors = units_errors_with("personas/test_stake.toml", "when = \"world('castle_fallen')\"",
                                                             "when = \"world('castle_fallen') && met >= 1\"");
    CHECK_MESSAGE(any_has(errors, place), joined(errors));
  }
  // The term's own shape.
  struct Row {
    std::string when;
    const char* words;
  };
  const std::vector<Row> rows = {
      {"met", "a memory term takes >= and a number"},
      {"met >= 'two'", "a memory term takes >= and a number"},
      {"attacked('x')", "a memory term takes >= and a number"},
      {"saw_fall >= 0", "a memory term takes 1 to 999"},
      {"beside >= 1000", "a memory term takes 1 to 999"},
  };
  for (const Row& row : rows) {
    CAPTURE(row.when);
    const std::vector<std::string> errors = units_errors([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kWarden) {
          f.text += "\n[[segment]]\nid = \"added\"\nwhen = [\"" + row.when +
                    "\"]\ncertainty = \"fact\"\ntopics = [\"added\", \"invented\"]\ntext = \"An invented line.\"\n";
        }
      }
    });
    CHECK_MESSAGE(any_has(errors, row.words), joined(errors));
  }
  // A self segment takes one, as a known segment does.
  CHECK(units_errors([&](std::vector<ContentFile>& files) {
          for (ContentFile& f : files) {
            if (f.path == kWarden) {
              f.text += "\n[[segment]]\nid = \"added\"\nblock = \"self\"\nwhen = [\"saw_fall >= 2\"]\n"
                        "text = \"An invented truth.\"\n";
            }
          }
        }).empty());
}

TEST_CASE("K7: no spoiler rule leans on a memory term: KN5 reads it as holding, and KN7 counts what it could open") {
  // The fixtures as they are lint clean: the fear's stage criterion answers for its spoiler. What nobody is given (KN18)
  // and a look that meets a search word (KN20) have cases of their own (test_units_lint.cpp).
  std::vector<std::string> clean = lint_of(units_world());
  std::erase_if(clean, [](const std::string& f) { return f.rfind("KN18 warn ", 0) == 0 || f.rfind("KN20 warn ", 0) == 0; });
  CHECK_MESSAGE(clean.empty(), joined(clean));
  // The back way given a spoiler of 1: its chain holds memory terms alone, which is no criterion.
  {
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path != kWarden) continue;
        const std::string from = "when      = [\"met >= 2 && !(attacked >= 1)\"]\n";
        const auto at = f.text.find(from);
        REQUIRE(at != std::string::npos);
        f.text.insert(at + from.size(), "spoiler   = 1\n");
      }
    });
    const std::vector<std::string> findings = lint_of(w);
    CHECK_MESSAGE(any_has(findings, "a unit of spoiler 1 or more is open at every state: its chain needs a criterion"),
                  joined(findings));
  }
  // The fear with its stage criterion gone: the same finding.
  {
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path != kStake) continue;
        const std::string from = "since('castle_news') && beside >= 1";
        const auto at = f.text.find(from);
        REQUIRE(at != std::string::npos);
        f.text.replace(at, from.size(), "beside >= 1");
      }
    });
    const std::vector<std::string> findings = lint_of(w);
    CHECK_MESSAGE(any_has(findings, "a unit of spoiler 1 or more is open at every state: its chain needs a criterion"),
                  joined(findings));
  }
  // Four more `always` units that open with a first talk: with the post that makes five that could be open together,
  // though a stranger's prompt holds one.
  {
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path != kWarden) continue;
        for (const char* id : {"one", "two", "three", "four"}) {
          f.text += std::string("\n[[segment]]\nid = \"") + id + "\"\nwhen = [\"met >= 1\"]\nmode = \"always\"\n"
                    "certainty = \"fact\"\ntext = \"An invented line, " + id + ".\"\n";
        }
      }
    });
    const std::vector<std::string> findings = lint_of(w);
    CHECK_MESSAGE(any_has(findings, "more than 4 always units are open"), joined(findings));
  }
}

TEST_CASE("K7: the unlock golden shows a unit a memory opens under ~, after a stranger's reading") {
  const UnitsWorld w = units_world();
  std::vector<LintState> states;
  for (const char* name : {"after_godrick", "fresh"}) states.push_back(LintState{name, units_state(w, name)});
  const std::vector<std::string> only = {"test_stake", "test_tollwarden"};
  const std::string golden = unlock_golden(w.knowledge, states, only);
  const auto section = [&](const std::string& head) {
    const auto from = golden.find("== " + head + "\n");
    REQUIRE(from != std::string::npos);
    const auto to = golden.find("\n== ", from + 1);
    return golden.substr(from, to == std::string::npos ? std::string::npos : to - from);
  };
  // The toll-warden's back way waits on memory alone: under ~ at every state, and last.
  const std::string warden = section("test_tollwarden @ fresh");
  CHECK(warden.find("\n~ known topic fact s0 text back_way\n") != std::string::npos);
  CHECK(warden.find("\nknown topic fact s0 text back_way\n") == std::string::npos);
  CHECK(warden.rfind("\n~ ") == warden.find("\n~ "));
  // The fixture persona's fear needs its stage too: nothing at `fresh`, and under ~ once the castle has fallen.
  CHECK(section("test_stake @ fresh").find("~") == std::string::npos);
  // (`fresh` stands in full, and the other state lists what differs from it.)
  CHECK(section("test_stake @ after_godrick").find("\n+ ~ self - - s1 text fear\n") != std::string::npos);
}
