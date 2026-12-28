// The game's own talk, taken over (O267; proposal 0018 §3): each rule of it, on talks invented here, and a long run of
// talks at random that no rule may give way in.
#include <doctest.h>

#include <algorithm>
#include <map>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "en/core/taken_talk.hpp"

using namespace en::core;

namespace {

using Ids = std::vector<std::uint32_t>;

GameLine line(std::uint32_t id) {
  return {id, "The mill at Osric's ford stands empty, number " + std::to_string(id) + "."};
}

std::vector<GameLine> lines(std::uint32_t from, std::uint32_t to) {
  std::vector<GameLine> out;
  for (std::uint32_t id = from; id <= to; ++id) out.push_back(line(id));
  return out;
}

constexpr std::uint64_t kMiller = 7, kSmith = 8;

// The Tarnished before somebody, a model that answers when the test says so, and what the part wants done.
struct Stage {
  TakenTalk talk;
  TalkSeen seen;
  TalkAhead ahead;
  bool reads = true;
  Ids told;
  std::vector<TakenAsk> asked;
  std::vector<std::uint32_t> cancelled, said, passed;
  std::vector<TakenEnd> ended;
  std::vector<TakenMet> met;
  Ids now_told;

  explicit Stage(std::vector<GameLine> l) {
    seen.allowed = true;
    seen.person = kMiller;
    seen.close_by = true;
    seen.now_ms = 1'000;
    ahead.lines = std::move(l);
  }
  void take(std::vector<TakenAct> acts) {
    for (TakenAct& a : acts) {
      if (auto* x = std::get_if<TakenAsk>(&a)) asked.push_back(std::move(*x));
      if (auto* x = std::get_if<TakenCancel>(&a)) cancelled.push_back(x->ref);
      if (auto* x = std::get_if<TakenSay>(&a)) said.push_back(x->ref);
      if (auto* x = std::get_if<TakenPass>(&a)) passed.push_back(x->ref);
      if (auto* x = std::get_if<TakenEnd>(&a)) ended.push_back(*x);
      if (auto* x = std::get_if<TakenMet>(&a)) met.push_back(*x);
      if (auto* x = std::get_if<TakenTold>(&a)) now_told.insert(now_told.end(), x->lines.begin(), x->lines.end());
    }
  }
  void look(std::uint64_t ms = 100) {
    seen.now_ms += ms;
    take(talk.step(seen, reads ? &ahead : nullptr, told));
    seen.key = false;
  }
  void game_says(std::uint32_t id) {
    seen.talking = true;
    seen.line = id;
    look();
  }
  // The model's version of the newest ask: the passage's own words, so that it counts as told.
  void version() {
    talk.answer(asked.back().ref, asked.back().matter.text(), seen.now_ms);
    look();
  }
  void ours_ends() {
    const std::uint32_t ref = said.back();
    const auto of = std::find_if(asked.begin(), asked.end(), [&](const TakenAsk& a) { return a.ref == ref; });
    take(talk.spoken(ref, of->matter.text()));
    look();
  }
  Ids matter() const {
    Ids out;
    for (const GameLine& l : asked.back().matter.lines) out.push_back(l.id);
    return out;
  }
};

}  // namespace

TEST_CASE("the first passage is made when the Tarnished comes near, and hidden once it is ready, before the key") {
  Stage s(lines(1, 9));
  s.seen.close_by = false;
  s.look();
  CHECK(s.asked.empty());
  s.seen.close_by = true;
  s.look();
  REQUIRE(s.asked.size() == 1);
  CHECK(s.matter() == Ids{1, 2, 3, 4});
  CHECK(s.asked[0].after.empty());
  CHECK_FALSE(s.asked[0].again);
  CHECK(s.talk.hidden().empty());  // rule 1: not before the version is there
  s.version();
  CHECK(s.talk.hidden() == Ids{1, 2, 3, 4});
  CHECK(s.asked.size() == 1);  // the next one waits for the talk
  CHECK(s.said.empty());
  s.look(700);
  s.game_says(1);
  CHECK(s.said == Ids{s.asked[0].ref});
  REQUIRE(s.met.size() == 1);
  CHECK(s.met[0].ours);
  CHECK(s.met[0].lines == 4);
  CHECK(s.met[0].early_ms == 900);
  // And the next is asked for while the first is spoken, to go straight on from it.
  REQUIRE(s.asked.size() == 2);
  CHECK(s.matter() == Ids{5, 6, 7, 8});
  CHECK(s.asked[1].after == s.asked[0].matter.text());
}

TEST_CASE("a passage that the game reaches first is the game's, and the rest of it is asked for anew") {
  Stage s(lines(1, 12));
  s.look();
  s.game_says(1);
  CHECK(s.cancelled == Ids{s.asked[0].ref});
  CHECK(s.talk.hidden().empty());
  CHECK(s.said.empty());
  REQUIRE(s.asked.size() == 2);
  CHECK(s.matter() == Ids{2, 3, 4, 5});
  CHECK(s.asked[1].after == line(1).text);  // what the player heard
  SUBCASE("the version comes in time for the next line") {
    s.version();
    CHECK(s.talk.hidden() == Ids{2, 3, 4, 5});
    CHECK(s.said.empty());  // the game's own line is still to be heard
    s.game_says(2);
    CHECK(s.said == Ids{s.asked[1].ref});
  }
  SUBCASE("it is late again: a line is left to the game, so that the one after it has the time") {
    s.game_says(2);
    REQUIRE(s.asked.size() == 3);
    CHECK(s.matter() == Ids{4, 5, 6, 7});
    s.game_says(3);
    CHECK(s.asked.size() == 3);
    CHECK(s.cancelled.size() == 2);
    s.version();
    CHECK(s.talk.hidden() == Ids{4, 5, 6, 7});
    s.game_says(4);
    CHECK(s.said.size() == 1);
  }
  SUBCASE("the answer to an ask that was cancelled changes nothing") {
    s.talk.answer(s.asked[0].ref, "Too late.", s.seen.now_ms);
    s.look();
    CHECK(s.talk.hidden().empty());
  }
}

TEST_CASE("a model that fails leaves the talk as the game made it") {
  Stage s(lines(1, 3));
  s.look();
  s.talk.answer(s.asked[0].ref, "", s.seen.now_ms);
  s.look();
  CHECK(s.asked.size() == 1);  // not asked for again and again
  CHECK(s.talk.hidden().empty());
  s.game_says(1);
  CHECK(s.talk.hidden().empty());
  CHECK(s.said.empty());
  REQUIRE(s.asked.size() == 2);
  s.talk.answer(s.asked[1].ref, "", s.seen.now_ms);
  s.game_says(2);
  s.game_says(3);
  CHECK(s.talk.hidden().empty());
  CHECK(s.said.empty());
}

TEST_CASE("the reader knows nothing: every line stays as it was made, and no one is asked") {
  Stage s(lines(1, 3));
  s.reads = false;
  s.look();
  for (std::uint32_t id = 1; id <= 3; ++id) s.game_says(id);
  CHECK(s.asked.empty());
  CHECK(s.talk.hidden().empty());
  CHECK(s.met.size() == 3);
  // It knows them from here on: the line that is being said stays, the ones behind it are made.
  s.ahead.lines = lines(3, 6);
  s.reads = true;
  s.look();
  REQUIRE(s.asked.size() == 1);
  CHECK(s.matter() == Ids{4, 5, 6});
}

TEST_CASE("the script takes another way than the reader thought") {
  Stage s(lines(1, 4));
  s.look();
  s.version();
  REQUIRE(s.talk.hidden().size() == 4);
  SUBCASE("before the talk: what was made for the old way is dropped") {
    s.ahead.lines = lines(21, 23);
    s.look();
    CHECK(s.talk.hidden().empty());
    CHECK(s.matter() == Ids{21, 22, 23});
  }
  SUBCASE("in the talk: the game says a line on no road known, and nothing stays hidden") {
    s.reads = false;
    s.game_says(40);
    CHECK(s.talk.hidden().empty());
    CHECK(s.said.empty());
  }
}

TEST_CASE("nobody waits: whoever is over sooner") {
  Stage s(lines(1, 12));
  s.look();
  s.version();
  s.game_says(1);
  s.version();  // of 5 to 8
  SUBCASE("the game is: ours is spoken to its end, and then the next") {
    for (std::uint32_t id = 2; id <= 6; ++id) s.game_says(id);
    CHECK(s.said.size() == 1);
    CHECK(s.ended.empty());
    CHECK(s.talk.hidden() == Ids{5, 6, 7, 8});
    s.ours_ends();
    CHECK(s.said.size() == 2);
    CHECK(s.now_told == Ids{1, 2, 3, 4});
  }
  SUBCASE("ours is: the next one begins before the game comes to it") {
    s.ours_ends();
    CHECK(s.said.size() == 2);
    CHECK(s.met.size() == 1);
    CHECK(s.talk.hidden().size() == 8);
    s.look();
    REQUIRE(s.asked.size() == 3);
    CHECK(s.matter() == Ids{9, 10, 11, 12});
  }
  SUBCASE("the game's talk is over: what it said and we have not is still said, and nothing is hidden") {
    for (std::uint32_t id = 2; id <= 5; ++id) s.game_says(id);
    s.seen.talking = false;
    s.seen.line = 0;
    s.look();
    CHECK(s.talk.hidden().empty());
    s.ours_ends();
    CHECK(s.said.size() == 2);
    s.ours_ends();
    CHECK(s.now_told == Ids{1, 2, 3, 4, 5, 6, 7, 8});
    CHECK_FALSE(s.talk.speaking());
  }
  SUBCASE("a passage that the game never came to is not said when the talk ends") {
    s.seen.talking = false;
    s.seen.line = 0;
    s.look();
    s.ours_ends();
    CHECK(s.said.size() == 1);
  }
}

TEST_CASE("the game's key for the next line passes ours on, and ends it where the game is beyond it") {
  Stage s(lines(1, 8));
  s.look();
  s.version();
  s.game_says(1);
  s.version();
  s.seen.key = true;
  s.look();
  CHECK(s.passed.size() == 1);
  CHECK(s.ended.empty());
  for (std::uint32_t id = 2; id <= 5; ++id) s.game_says(id);
  s.seen.key = true;
  s.look();
  CHECK(s.passed.size() == 1);
  REQUIRE(s.ended.size() == 1);
  CHECK_FALSE(s.ended[0].with_sentence);
  s.ours_ends();
  CHECK(s.said.size() == 2);
}

TEST_CASE("a choice: a passage stands ready behind each answer, and the one chosen follows ours") {
  Stage s(lines(1, 2));
  s.ahead.answers = {{1, "I will look for him.", lines(11, 13)}, {2, "Not today.", lines(21, 21)}, {3, "Leave", {}}};
  s.look();
  s.version();
  CHECK(s.asked.size() == 1);  // nothing behind an answer before the talk
  s.game_says(1);
  REQUIRE(s.asked.size() == 3);
  CHECK(s.asked[1].answered == "I will look for him.");
  CHECK(s.asked[1].after == s.asked[0].matter.text());
  CHECK(s.asked[2].answered == "Not today.");
  s.talk.answer(s.asked[1].ref, "Bless you. Take the lantern.", s.seen.now_ms);
  s.game_says(2);
  CHECK(s.talk.hidden() == Ids{1, 2, 11, 12, 13});  // the second answer's version isn't there yet
  // The choice is made over our words.
  s.ahead.choices = 1;
  s.ahead.lines = lines(11, 13);
  s.ahead.answers.clear();
  s.seen.choices = 1;
  s.seen.line = 0;
  SUBCASE("ours ends with its sentence, the other answer's is dropped, and what follows is said") {
    s.seen.chosen = 1;
    s.look();
    REQUIRE(s.ended.size() == 1);
    CHECK(s.ended[0].with_sentence);
    CHECK(s.cancelled == Ids{s.asked[2].ref});
    CHECK(s.talk.hidden() == Ids{11, 12, 13});
    s.game_says(11);
    CHECK(s.said.size() == 1);
    s.ours_ends();
    CHECK(s.said == Ids{s.asked[0].ref, s.asked[1].ref});
  }
  SUBCASE("the answer's version wasn't there: the game's own line is heard") {
    s.seen.chosen = 2;
    s.ahead.lines = lines(21, 21);
    s.look();
    CHECK(s.cancelled.empty());
    CHECK(s.talk.hidden().empty());
    s.game_says(21);
    CHECK(s.cancelled == Ids{s.asked[2].ref});
    CHECK(s.talk.hidden().empty());
  }
  SUBCASE("nobody knows which answer it was: all of it is dropped, and the reader begins anew") {
    s.look();
    CHECK(s.talk.hidden().empty());
    CHECK(s.matter() == Ids{11, 12, 13});
    CHECK(s.asked.back().after == s.asked[0].matter.text());
  }
}

TEST_CASE("a choice made before the reader has read again") {
  Stage s(lines(1, 2));
  s.ahead.answers = {{1, "Tell me.", lines(11, 19)}};
  s.look();
  s.version();
  s.game_says(1);
  s.version();
  s.seen.choices = 1;
  s.seen.chosen = 1;
  s.game_says(11);  // `ahead` is still of before the choice
  s.ours_ends();
  CHECK(s.said.size() == 2);
  CHECK(s.asked.size() == 2);
  s.ahead = {1, lines(11, 19), {}};
  s.look();
  CHECK(s.matter() == Ids{15, 16, 17, 18});
}

TEST_CASE("everything is put back at once, whatever the reason") {
  Stage s(lines(1, 8));
  s.look();
  s.version();
  s.game_says(1);
  REQUIRE_FALSE(s.talk.hidden().empty());
  SUBCASE("the switch, the gate or a danger") { s.seen.allowed = false; }
  SUBCASE("the Tarnished walks away") { s.seen.close_by = s.seen.talking = false; }
  SUBCASE("nobody is there any more") { s.seen.person = 0; }
  SUBCASE("it is somebody else") { s.seen.person = kSmith, s.reads = false; }
  s.look();
  CHECK(s.talk.hidden().empty());
  REQUIRE(s.ended.size() == 1);
  CHECK_FALSE(s.ended[0].with_sentence);
  CHECK(s.cancelled == Ids{s.asked[1].ref});
  CHECK_FALSE(s.talk.speaking());
  // What had been said of it is told all the same.
  s.take(s.talk.spoken(s.said.back(), line(1).text + " " + line(2).text));
  CHECK_FALSE(s.now_told.empty());
}

TEST_CASE("walking to and fro before a merchant asks once, and what was made is checked before it hides anything") {
  Stage s(lines(1, 4));
  s.look();
  s.seen.close_by = false;
  s.look();
  CHECK(s.cancelled.empty());
  s.talk.answer(s.asked[0].ref, "Come nearer to the fire.", s.seen.now_ms);  // it comes while nobody stands there
  s.look();
  CHECK(s.talk.hidden().empty());
  s.seen.close_by = true;
  SUBCASE("the same lines still") {
    s.reads = false;
    s.look();
    CHECK(s.talk.hidden().empty());
    s.reads = true;
    s.look();
    CHECK(s.talk.hidden() == Ids{1, 2, 3, 4});
    CHECK(s.asked.size() == 1);
  }
  SUBCASE("others by now") {
    s.ahead.lines = lines(31, 32);
    s.look();
    CHECK(s.talk.hidden().empty());
    CHECK(s.asked.size() == 2);
  }
  SUBCASE("too long ago") {
    s.look(kTakenKeepMs);
    CHECK(s.asked.size() == 2);
  }
  SUBCASE("the switch goes off in between") {
    s.seen.close_by = false;
    s.seen.allowed = false;
    s.look();
    s.seen.close_by = s.seen.allowed = true;
    s.look();
    CHECK(s.asked.size() == 2);
  }
}

TEST_CASE("told once is told: a line of the passage that the chat has told is left out, and one that all of it has") {
  Stage s(lines(1, 4));
  s.told = {2, 3};
  s.look();
  CHECK(s.matter() == Ids{1, 4});
  CHECK_FALSE(s.asked[0].again);
  s.version();
  CHECK(s.talk.hidden() == Ids{1, 2, 3, 4});  // nobody hears the game say it either
  Stage t(lines(1, 2));
  t.told = {1, 2};
  t.look();
  CHECK(t.matter() == Ids{1, 2});
  CHECK(t.asked[0].again);
}

TEST_CASE("with the game's lines left as they are, ours comes after them") {
  Stage s(lines(1, 6));
  s.seen.hides = false;
  s.look();
  s.game_says(1);  // no version yet, and there is time
  CHECK(s.cancelled.empty());
  s.version();
  for (std::uint32_t id = 2; id <= 4; ++id) s.game_says(id);
  CHECK(s.said.empty());
  s.version();
  s.game_says(5);
  CHECK(s.said.empty());
  s.game_says(6);
  s.seen.line = 0;
  s.look();
  CHECK(s.said.size() == 1);
  CHECK(s.talk.hidden().empty());
  s.ours_ends();
  CHECK(s.said.size() == 2);
}

TEST_CASE("a line with no words, or with more than a line can hold, stays the game's") {
  auto l = lines(1, 4);
  l[0].text.clear();
  l[2].text.assign(kPassageFirstBytes + 1, 'a');
  Stage s(l);
  s.look();
  s.look();
  CHECK(s.asked.empty());
  s.game_says(1);
  REQUIRE(s.asked.size() == 1);
  CHECK(s.matter() == Ids{2});
  s.version();
  s.game_says(2);
  CHECK(s.said.size() == 1);
  s.ours_ends();
  s.game_says(3);
  CHECK(s.talk.hidden() == Ids{});
  s.look();
  CHECK(s.matter() == Ids{4});
}

TEST_CASE("the next talk with the same person begins as the first one did") {
  Stage s(lines(1, 2));
  s.look();
  s.version();
  s.game_says(1);
  s.game_says(2);
  s.seen.talking = false;
  s.seen.line = 0;
  s.look();
  s.ahead.lines = lines(51, 52);
  s.look();
  CHECK(s.asked.size() == 1);  // ours is still being spoken
  s.ours_ends();
  REQUIRE(s.asked.size() == 2);
  CHECK(s.matter() == Ids{51, 52});
  CHECK(s.asked[1].after.empty());
  s.version();
  s.game_says(51);
  CHECK(s.said.size() == 2);
}

TEST_CASE("ten thousand talks at random: no line is hidden that has no version, and nothing is left behind") {
  std::mt19937 rng(20261225);
  const auto roll = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
  TakenTalk talk;
  std::uint64_t now = 0;
  std::map<std::uint32_t, TakenAsk> open;  // asked, not answered and not cancelled
  std::map<std::uint32_t, Ids> versions;   // answered
  std::set<std::uint32_t> spoken_for;      // the lines whose version was begun in this talk
  std::uint32_t saying = 0;
  std::size_t begun = 0, met_ours = 0, met_theirs = 0, over_each_other = 0, gave_way = 0;
  std::uint32_t cut = 0;  // the version that was ended at once by the last step
  const auto take = [&](const std::vector<TakenAct>& acts) {
    cut = 0;
    for (const TakenAct& a : acts) {
      if (const auto* x = std::get_if<TakenAsk>(&a)) {
        REQUIRE_FALSE(x->matter.lines.empty());
        open.emplace(x->ref, *x);
      }
      if (const auto* x = std::get_if<TakenCancel>(&a)) REQUIRE(open.erase(x->ref) == 1);
      if (const auto* x = std::get_if<TakenSay>(&a)) {
        REQUIRE(saying == 0);
        REQUIRE(versions.count(x->ref) == 1);
        saying = x->ref;
        const Ids& of = versions.at(x->ref);
        spoken_for.insert(of.begin(), of.end());
        ++begun;
      }
      if (const auto* x = std::get_if<TakenEnd>(&a)) {
        REQUIRE(x->ref == saying);
        if (!x->with_sentence) cut = std::exchange(saying, 0);
      }
      if (const auto* x = std::get_if<TakenPass>(&a)) REQUIRE(x->ref == saying);
      if (const auto* x = std::get_if<TakenMet>(&a)) ++(x->ours ? met_ours : met_theirs);
    }
    if (cut != 0) (void)talk.spoken(cut, "Yes.");
  };
  for (int round = 0; round < 10'000; ++round) {
    TalkSeen seen;
    seen.allowed = true;
    seen.person = 1 + roll(3);
    seen.close_by = true;
    seen.hides = roll(8) != 0;
    std::uint32_t id = 1 + 1'000 * roll(3);
    TalkAhead ahead;
    ahead.lines = lines(id, id + roll(9));
    for (std::uint32_t a = 0, n = roll(6); a < n; ++a) {
      ahead.answers.push_back({a, "Answer", lines(id + 100 * (a + 1), id + 100 * (a + 1) + roll(5))});
    }
    ahead.ends = ahead.answers.empty();
    // In half of the rounds somebody writes, who holds a line back now and then.
    const bool writes = roll(2) == 0;
    Ids held;
    std::size_t at = 0;
    int silent = 0;
    for (int tick = 0, ticks = 20 + static_cast<int>(roll(80)); tick < ticks; ++tick) {
      seen.now_ms = now += 50 + roll(400);
      seen.key = roll(10) == 0;
      const auto what = roll(100);
      if (!seen.talking && what < 15) {
        seen.talking = true;
        at = 0;
      } else if (seen.talking && what < 40) {
        if (at < ahead.lines.size()) {
          seen.line = ahead.lines[at++].id;
        } else if (!ahead.answers.empty()) {
          const auto a = ahead.answers[roll(static_cast<std::uint32_t>(ahead.answers.size()))];
          ++seen.choices;
          seen.chosen = roll(5) ? std::optional(a.answer) : std::nullopt;
          ahead = {seen.choices, a.lines, {}, true};
          at = 0;
          seen.line = 0;
        } else {
          seen.talking = false;
          seen.line = seen.choices = ahead.choices = 0;
        }
      } else if (what < 45) {
        seen.line = 0;
      } else if (what == 50) {
        seen.close_by = !seen.close_by;
      } else if (what == 51) {
        seen.allowed = !seen.allowed;
      } else if (what == 52 && seen.talking) {
        seen.line = 999;  // a line nobody knew of
      }
      if (what > 60 && !open.empty()) {
        const auto x = open.begin();
        const bool good = roll(12) != 0;
        talk.answer(x->first, good ? "Yes. " + x->second.matter.text() : "", now);
        if (good) {
          for (const GameLine& l : x->second.matter.lines) versions[x->first].push_back(l.id);
        }
        open.erase(x);
      }
      if (saying != 0 && roll(4) == 0) {
        const std::uint32_t ref = saying;
        saying = 0;
        take(talk.spoken(ref, "Yes."));
      }
      if (writes) seen.held = held;
      const bool knows = roll(10) != 0;
      take(talk.step(seen, knows ? &ahead : nullptr));
      // Ours gave way to a line that the game says itself: what the passage has behind it is nobody's, until it is made
      // anew.
      if (cut != 0 && writes && std::count(held.begin(), held.end(), seen.line) == 0) {
        Ids& ids = versions.at(cut);
        if (const auto from = std::find(ids.begin(), ids.end(), seen.line); from != ids.end()) {
          for (auto l = from + 1; l != ids.end(); ++l) spoken_for.erase(*l);
          ids.erase(from + 1, ids.end());
          ++gave_way;
        }
      }
      // What is hidden is what stands in for a version, and no other; and ours is never heard over the game's line.
      std::size_t covered = 0;
      for (const TakenTalk::Covered& c : talk.covered()) covered += c.lines.size();
      REQUIRE(covered == talk.hidden().size());
      if (writes && seen.hides && saying != 0 && seen.line != 0 &&
          std::count(held.begin(), held.end(), seen.line) == 0) {
        ++over_each_other;
      }
      if (writes) {
        held = talk.hidden();
        if (roll(20) == 0 && !held.empty()) held.erase(held.begin() + roll(static_cast<std::uint32_t>(held.size())));
      }
      std::set<std::uint32_t> can;
      for (const auto& [ref, ids] : versions) can.insert(ids.begin(), ids.end());
      for (const std::uint32_t h : talk.hidden()) REQUIRE(can.count(h) == 1);
      // Nobody stands before a silent person: a hidden line is being spoken for, or has been, or is at the next look.
      const bool dumb = std::count(talk.hidden().begin(), talk.hidden().end(), seen.line) != 0 && saying == 0 &&
                        spoken_for.count(seen.line) == 0;
      silent = dumb ? silent + 1 : 0;
      REQUIRE(silent < 2);
      if (!seen.allowed || !seen.hides || (!seen.close_by && !seen.talking)) REQUIRE(talk.hidden().empty());
    }
    seen.allowed = false;
    seen.held.reset();
    take(talk.step(seen, nullptr));
    REQUIRE(talk.hidden().empty());
    REQUIRE(open.empty());
    if (saying != 0) take(talk.spoken(saying, ""));
    saying = 0;
    versions.clear();
    spoken_for.clear();
  }
  CHECK(begun > 5'000);
  CHECK(met_ours > 5'000);
  CHECK(met_theirs > 5'000);
  CHECK(over_each_other == 0);
  CHECK(gave_way > 50);
}
