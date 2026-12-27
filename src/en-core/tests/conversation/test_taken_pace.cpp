// How long the game's hidden lines stand (taken_pace.hpp; O267, O279): the lengths for one passage and for more, what has
// begun keeps its own, and a line that the player hurried on. Every number here is invented but the two lengths' kind.
#include <doctest.h>

#include <random>
#include <vector>

#include "en/core/taken_pace.hpp"

using namespace en::core;

namespace {

using Ids = std::vector<std::uint32_t>;
const std::vector<std::uint32_t> kSounds = {5'000, 1'000};  // in no order

Ids lengths(const std::vector<Hush>& plan) {
  Ids out;
  for (const Hush& h : plan) out.push_back(h.ms);
  return out;
}

struct Road {
  TakenPace pace;
  Mono now = 50'000;
  Ids lines{1, 2, 3, 4};
  std::vector<Hush> last;

  Ids plan(Mono ours) {
    const TakenPace::Passage p{lines, ours};
    last = pace.plan(std::span(&p, 1), kSounds, now);
    return lengths(last);
  }
};

}  // namespace

TEST_CASE("a passage's lines last as long as ours, the short ones first") {
  Road r;
  CHECK(r.plan(0) == Ids{1'000, 1'000, 1'000, 1'000});  // not known yet
  CHECK(r.plan(3'900) == Ids{1'000, 1'000, 1'000, 1'000});
  CHECK(r.plan(4'001) == Ids{1'000, 1'000, 1'000, 5'000});
  CHECK(r.plan(8'000) == Ids{1'000, 1'000, 1'000, 5'000});
  CHECK(r.plan(12'500) == Ids{1'000, 5'000, 5'000, 5'000});
  CHECK(r.plan(90'000) == Ids{5'000, 5'000, 5'000, 5'000});  // ours is spoken to its end after them
  CHECK(r.plan(4'100) == Ids{1'000, 1'000, 1'000, 5'000});   // and nothing has begun, so all may change again
  const TakenPace::Passage p{r.lines, 9'000};
  CHECK(r.pace.plan(std::span(&p, 1), {}, r.now).empty());  // no silent sound: nothing is hidden
  const std::vector<std::uint32_t> one = {3'000};
  CHECK(lengths(r.pace.plan(std::span(&p, 1), one, r.now)) == Ids{3'000, 3'000, 3'000, 3'000});
}

TEST_CASE("what has begun keeps its length, and the rest makes up for it") {
  Road r;
  (void)r.plan(4'000);
  CHECK_FALSE(r.pace.look(1, r.now));
  // Ours turns out to take 11 s: the first line has begun and stays short.
  CHECK(r.plan(11'000) == Ids{1'000, 1'000, 5'000, 5'000});
  r.now += 1'000;
  CHECK_FALSE(r.pace.look(2, r.now));
  CHECK(r.plan(10'000) == Ids{1'000, 1'000, 5'000, 5'000});
  r.now += 1'000;
  CHECK_FALSE(r.pace.look(3, r.now));
  r.now += 2'500;  // half of the third is over
  CHECK(r.plan(3'400) == Ids{1'000, 1'000, 5'000, 1'000});
  CHECK(r.plan(3'600) == Ids{1'000, 1'000, 5'000, 5'000});
}

TEST_CASE("two passages: what the first leaves uncovered, the second takes on, and the other way round") {
  TakenPace pace;
  const Ids a = {1}, b = {2, 3};
  std::vector<TakenPace::Passage> both = {{a, 9'000}, {b, 2'000}};
  CHECK(lengths(pace.plan(both, kSounds, 0)) == Ids{5'000, 1'000, 5'000});
  both = {{a, 4'000}, {b, 2'500}};  // the first stands a second longer
  CHECK(lengths(pace.plan(both, kSounds, 0)) == Ids{5'000, 1'000, 1'000});
  both = {{{}, 6'000}, {b, 5'000}};  // the game is beyond the first, and ours isn't
  CHECK(lengths(pace.plan(both, kSounds, 0)) == Ids{5'000, 5'000});
}

TEST_CASE("a hidden line that ends well before its sound was hurried on") {
  Road r;
  (void)r.plan(8'000);
  CHECK_FALSE(r.pace.look(1, r.now));
  CHECK_FALSE(r.pace.look(1, r.now + 300));
  CHECK_FALSE(r.pace.look(2, r.now += 960));  // to its end, a look early
  CHECK(r.pace.look(3, r.now += 500));
  CHECK_FALSE(r.pace.look(4, r.now += 1'000));
  CHECK(r.pace.look(0, r.now += 4'000));  // the last, of five seconds
  CHECK_FALSE(r.pace.look(0, r.now += 100));
  CHECK_FALSE(r.pace.look(9, r.now += 100));
  CHECK_FALSE(r.pace.look(0, r.now += 100));  // the game's own, of whatever length
  r.pace.clear();
  CHECK(r.plan(0) == Ids{1'000, 1'000, 1'000, 1'000});
}

TEST_CASE("whatever ours takes, the lines last as long where they can, and less than one long one longer") {
  std::mt19937 rng(20261227);
  const auto roll = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
  for (int round = 0; round < 20'000; ++round) {
    Road r;
    r.lines.clear();
    for (std::uint32_t i = 0, n = 1 + roll(4); i < n; ++i) r.lines.push_back(i + 1);
    const Mono ours = roll(26'000);
    const Mono until = r.now + ours;
    Mono ends = r.now;
    // The game goes through them, and ours is known a little better at each step.
    for (std::size_t i = 0; i < r.lines.size(); ++i) {
      (void)r.plan(until > r.now ? until - r.now : 0);
      REQUIRE_FALSE(r.pace.look(r.lines[i], r.now));
      ends = r.now + r.last[i].ms;
      const Mono half = r.last[i].ms / 2;
      r.now += half;
      const Hush kept = r.last[i];
      (void)r.plan(until > r.now ? until - r.now : 0);
      REQUIRE(r.last[i] == kept);
      r.now = ends;
    }
    const Mono most = static_cast<Mono>(r.lines.size()) * 5'000, least = static_cast<Mono>(r.lines.size()) * 1'000;
    if (ours <= most) REQUIRE(ends >= until);
    if (ours >= least) REQUIRE(ends < until + 4'000);
  }
}
