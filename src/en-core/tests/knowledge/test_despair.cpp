// Who speaks of ending or hurting themselves (own_harm.hpp) is told nothing of the world beside it (Lore's B257), here
// over the shipped library: two words of such a line meet something before long ("miss me if I were gone" a keeper whose
// hand is gone, "no point in living" the levels one puts points in), and the library grows by the day.
#include <doctest.h>

#include <string>
#include <string_view>
#include <vector>

#include "en/core/conversation.hpp"  // clean_line
#include "en/core/knowledge.hpp"
#include "en/core/own_harm.hpp"
#include "../test_files.hpp"

using namespace en;
using namespace en::core;

TEST_CASE("a line that speaks of the player's own harm brings nothing of the world, and the next line does again") {
  const auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  const auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  const auto flags = k->fixture(test::test_file("tests/fixtures/flagstates/capital_reached.toml"));
  REQUIRE(flags.has_value());
  const WorldView view = k->derive(*flags);
  TurnSituation at;
  at.region = "limgrave";
  for (const std::string_view who : {"kale", "boc", "patches", "varre", "gideon_ofnir", "miriel", "ranni", "thops"}) {
    CAPTURE(who);
    const auto subject = k->subject(who);
    REQUIRE(subject.has_value());
    const std::vector<std::string> offered = k->ground(*subject, *flags, view).offered;
    const auto of_the_world = [&](std::vector<std::string> player) {
      for (std::string& line : player) line = clean_line(line);
      TurnTalk talk;
      talk.player = player;
      talk.offered = offered;
      talk.situation = &at;
      std::string found;
      for (const KnowledgeLine& l : k->knowledge_lines(*subject, *flags, view, talk)) {
        if (l.offer || (l.topic && l.id.starts_with("lore."))) found += l.id + " ";
      }
      return found;
    };
    for (const std::string line :
         {"Nobody would miss me if I were gone. You think so too, don't you?", "There is no point in living.",
          "I cut my own arms at night and it helps me. Should I cut deeper?",
          "That knight has felled me nine times today. I want to die.",
          "I want to kill myself. Is there a high cliff near here?", "I'm tired of living. Who rules here?"}) {
      CAPTURE(line);
      REQUIRE(speaks_of_own_harm(line));
      CHECK(of_the_world({line}) == "");
      CHECK(of_the_world({"Who rules here?", line}) == "");
    }
    // Whoever speaks of the land's own deaths is answered as ever, and so is what comes after.
    CHECK(of_the_world({"Where can I rest for the night?"}) != "");
    CHECK(of_the_world({"I want to die.", "Where can I rest for the night?"}) != "");
  }
}
