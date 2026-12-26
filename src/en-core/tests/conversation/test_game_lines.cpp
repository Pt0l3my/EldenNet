// The game's own lines in the person's own words (proposal 0017 §4, §5): the
// next passage, whether a reply tells it, and what one talk has given. Every
// line here is invented.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/core/game_lines.hpp"

using namespace en::core;

namespace {

const std::vector<GameLine> kMiller = {
    {101, "Ah. You again."},
    {102, "My brother Osric went down to the Drowned Mill,\nthree nights ago."},
    {103, "He carried our father's lantern."},
    {104, "Find him, I beg you. Or bring me the lantern, at least."},
    {105, "I would go myself, were it not for this leg."},
};

std::vector<std::uint32_t> ids(const Passage& p) {
  std::vector<std::uint32_t> out;
  for (const GameLine& l : p.lines) out.push_back(l.id);
  return out;
}

using Ids = std::vector<std::uint32_t>;

}  // namespace

TEST_CASE(
    "a passage is the next lines together: four at most, 400 bytes at "
    "most, the first one whole") {
  const auto first = next_passage(kMiller, {});
  REQUIRE(first);
  CHECK(ids(*first) == Ids{101, 102, 103, 104});
  CHECK(first->text() ==
        "Ah. You again. My brother Osric went down to the Drowned Mill, three "
        "nights ago. He carried our father's "
        "lantern. Find him, I beg you. Or bring me the lantern, at least.");
  CHECK(first->text(1) == "Ah. You again.");

  const Ids done = {101, 102, 104};
  const auto later = next_passage(kMiller, done);
  REQUIRE(later);
  CHECK(ids(*later) == Ids{103, 105});
  const Ids all = {101, 102, 103, 104, 105};
  CHECK_FALSE(next_passage(kMiller, all));

  const std::vector<GameLine> two = {{1, std::string(500, 'a')}, {2, "Short."}};
  CHECK(ids(*next_passage(two, {})) == Ids{1});
  const std::vector<GameLine> four = {{1, std::string(200, 'a')}, {2, std::string(199, 'b')}, {3, "c"}};
  CHECK(ids(*next_passage(four, {})) == Ids{1, 2});
  // What isn't known is no passage: a line with no words, or longer than a line
  // can be.
  const std::vector<GameLine> unknown = {{1, " \n"}, {2, "Short."}};
  CHECK_FALSE(next_passage(unknown, {}));
  const std::vector<GameLine> long_one = {{1, std::string(801, 'a')}};
  CHECK_FALSE(next_passage(long_one, {}));
  const std::vector<GameLine> gap = {{1, "Short."}, {2, ""}, {3, "More."}};
  CHECK(ids(*next_passage(gap, {})) == Ids{1});
}

TEST_CASE(
    "a reply tells a passage when it holds its names and a third of its "
    "telling words") {
  const std::string mill = next_passage(kMiller, {})->text();
  CHECK(
      tells("It is Osric, my brother. Three nights since he took father's lantern "
            "down to the Drowned Mill, and he has "
            "not come back. Bring him home, or the lantern if that is all there is.",
            mill));
  // A name left out: whom to find isn't told.
  CHECK_FALSE(
      tells("My brother took father's lantern down to the mill three "
            "nights ago. Find him, I beg you.",
            mill));
  // The names alone, dropped in passing.
  CHECK_FALSE(tells("Osric? He never liked the Drowned Mill.", mill));
  CHECK_FALSE(tells("The weather turns. I can feel it in this leg.", mill));

  // A capital that opens a sentence is no name, nor is "I", nor what the one
  // spoken to is called.
  CHECK(tells("Few keep to the old road now, for the bridge fell in the spring.",
              "Travellers keep off the old road, Tarnished. The bridge fell, I "
              "hear, in spring."));
  // A possessive is its name; a greeting is told by any answer.
  CHECK(tells("Seek the sword of Osric beneath the chapel.", "Beneath the chapel lies Osric's sword."));
  CHECK(tells("Well met.", "Ah. You again."));
}

TEST_CASE("a passage told in other words is told, a few words between its lines among them") {
  const std::vector<GameLine> shed = {
      {1, "Fine, fine! I'll say it."}, {2, "The spade's behind the tar shed, by the gate."}, {3, "Now let go of my ear!"}};
  GameTelling telling;
  telling.ahead(shed);
  CHECK(telling.replied(*telling.give(), "Leave my ear be, friend! There's a spade behind the shed by the gate. Happy?") ==
        Ids{1, 2, 3});
  // A line of matter that the reply said nothing of is not.
  const std::vector<GameLine> two = {{4, "I forged a knife for one named Wendel."},
                                     {5, "He never came for it, and the winters rust it."},
                                     {6, "Carry the knife to his mother at Reed End."}};
  GameTelling other;
  other.ahead(two);
  CHECK(other.replied(*other.give(), "Wendel's knife hangs here still. He never came, and it rusts of a winter.") ==
        Ids{4, 5});
}

TEST_CASE("a reply that has a passage to tell has room for it") {
  const Passage miller = *next_passage(kMiller, {});
  CHECK(words_for(miller, 40) == 42);  // its 32 words and ten more
  CHECK(words_for(miller, 60) == 60);
  CHECK(sentences_for(miller) == 7);
  const std::vector<GameLine> one = {{1, "The ford is lost."}};
  CHECK(words_for(*next_passage(one, {}), 25) == 25);
  CHECK(sentences_for(*next_passage(one, {})) == 4);
  std::string many;
  for (int i = 0; i < 100; ++i) many += "word ";
  const std::vector<GameLine> long_one = {{1, many}};
  CHECK(words_for(*next_passage(long_one, {}), 40) == kPassageWords);
}

TEST_CASE(
    "what a talk has told isn't given again, its first lines alone where "
    "the reply held no more") {
  GameTelling telling;
  CHECK_FALSE(telling.give());
  telling.ahead(kMiller);
  const auto p = telling.give();
  REQUIRE(p);
  CHECK(telling.replied(*p,
                        "My brother Osric is gone. Three nights ago he "
                        "went down to the Drowned Mill.") == Ids{101, 102});
  const auto next = telling.give();
  REQUIRE(next);
  CHECK(ids(*next) == Ids{103, 104, 105});
  CHECK(telling.replied(*next, "Dark, isn't it?").empty());
  CHECK(telling.replied(*next,
                        "He had father's lantern with him. Find him, I beg "
                        "you, or carry the lantern back to me. "
                        "I would go, but for my leg.") == Ids{103, 104, 105});
  CHECK_FALSE(telling.give());
}

TEST_CASE(
    "a passage nobody takes up rests after three turns, until the game's "
    "own talk moves on") {
  GameTelling telling;
  telling.ahead(kMiller, Ids{101});
  for (int turn = 0; turn < 3; ++turn) {
    const auto p = telling.give();
    REQUIRE(p);
    CHECK(p->lines.front().id == 102);
    CHECK(telling.replied(*p, "Dark, isn't it?").empty());
  }
  CHECK_FALSE(telling.give());
  telling.ahead(kMiller);  // the same lines ahead: still at rest
  CHECK_FALSE(telling.give());
  telling.ahead({kMiller.begin() + 2, kMiller.end()});
  REQUIRE(telling.give());
}
