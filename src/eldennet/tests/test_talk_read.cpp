// From whose talk it is to its words (O267; talk_read.hpp): the two questions and the flags between them, one question
// the next time, the words of lines and answers, what isn't known, what comes late or for a want before, and the time
// after which it is given up. The reader and the game are stand-ins; every line is invented.
#include <doctest.h>

#include <map>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "en/shell/talk_read.hpp"

using namespace en;
using namespace en::shell;
using What = TalkReading::Note::What;
using Got = proto::TalkTold::Got;
using Kind = proto::TalkAsk::Kind;

namespace {

constexpr TalkWhose kKeeper{11'000'700, 0x0B0A0000, 81100};
constexpr TalkWhose kOther{11'000'800, 0x0B0A0000, 81200};

core::TalkWant wants(std::uint32_t talk = 1, std::vector<std::int64_t> chosen = {}, std::uint64_t body = 0x500) {
  return {proto::ChrHandle{body}, talk, std::move(chosen)};
}

// The game: which flags stand, and the words by their numbers. Rows of 900 and more can't be read.
struct Game {
  std::set<std::uint32_t> set = {7001, 7040};
  std::map<std::uint32_t, std::string> lines = {{1, "The ford is drowned."}, {2, "Take the reeds."},
                                                {3, "Then carry this lantern."}, {4, "Then go."}};
  std::map<std::uint32_t, std::string> answers = {{50, "I will go."}, {51, "I will wait."}};
  std::vector<std::uint32_t> flags_read;

  std::vector<proto::TalkTold> tell(const proto::TalkAsk& a) {
    std::vector<proto::TalkTold> out;
    proto::TalkTold t;
    t.ref = a.ref;
    t.kind = a.kind;
    if (a.kind == Kind::Flags) {
      t.got = Got::Read;
      for (std::size_t i = 0; i < a.ids.size(); ++i) {
        flags_read.push_back(a.ids[i]);
        if (set.contains(a.ids[i])) t.set |= 1u << i;
      }
      return {t};
    }
    const auto& words = a.kind == Kind::Lines ? lines : answers;
    for (const std::uint32_t id : a.ids) {
      t.id = id;
      const auto w = words.find(id);
      t.got = id >= 900 ? Got::Unread : w == words.end() ? Got::None : Got::Read;
      t.text = *proto::FixedString<proto::kTalkText>::from(t.got == Got::Read ? w->second : "");
      out.push_back(t);
    }
    return out;
  }
};

// The reader: its script asks about `asks`, and knows the road once it has them all.
struct Reader {
  std::vector<std::uint32_t> asks = {7001, 7002};
  TalkRoad known{true, {1, 2}, {{1, 50, {3}}, {2, 51, {4}}}, {}};
  std::vector<TalkQuestion> questions;

  TalkRoad answer(const TalkQuestion& q) {
    questions.push_back(q);
    TalkRoad r;
    for (const std::uint32_t id : asks) {
      if (std::ranges::none_of(q.flags, [&](const auto& f) { return f.first == id; })) r.needs.push_back(id);
    }
    return r.needs.empty() ? known : r;
  }
};

// Everything that can go on goes on.
void run(TalkReading& t, Reader& reader, Game& game, std::uint64_t now) {
  for (bool more = true; more;) {
    more = false;
    while (const auto a = t.ask()) {
      for (const proto::TalkTold& x : game.tell(*a)) t.told(x, now);
      more = true;
    }
    while (const auto q = t.question()) {
      t.road(q->ref, reader.answer(*q), now);
      more = true;
    }
  }
}

What last(TalkReading& t) {
  const auto n = t.notes();
  REQUIRE_FALSE(n.empty());
  return n.back().what;
}

}  // namespace

TEST_CASE("a talk's reading: two questions the first time, one the next, and the words of lines and answers") {
  TalkReading t;
  Reader reader;
  Game game;
  t.want(wants(), kKeeper, 1'000);
  run(t, reader, game, 1'040);
  REQUIRE(reader.questions.size() == 2);
  CHECK(reader.questions[0].whose == kKeeper);
  CHECK(reader.questions[0].flags.empty());
  CHECK(reader.questions[1].flags == std::vector<std::pair<std::uint32_t, bool>>{{7001, true}, {7002, false}});
  const auto g = t.lines();
  REQUIRE(g);
  CHECK(g->body.raw == 0x500);
  CHECK(g->talk == 1);
  CHECK(g->choices == 0);
  CHECK(g->ahead == std::vector<core::GameLine>{{1, "The ford is drowned."}, {2, "Take the reeds."}});
  REQUIRE(g->answers.size() == 2);
  CHECK(g->answers[0] == core::TalkAhead::Answer{1, "I will go.", {{3, "Then carry this lantern."}}});
  CHECK(g->answers[1] == core::TalkAhead::Answer{2, "I will wait.", {{4, "Then go."}}});
  CHECK_FALSE(t.lines());
  const auto notes = t.notes();
  REQUIRE(notes.size() == 2);
  CHECK(notes[0].what == What::Wanted);
  CHECK(notes[1].what == What::Known);
  CHECK(notes[1].flags == 2);
  CHECK(notes[1].lines == 2);
  CHECK(notes[1].answers == 2);
  CHECK(notes[1].questions == 2);
  CHECK(notes[1].ms == 40);
  // The same want again asks nothing; a choice made asks once, with the flags as they stand then.
  t.want(wants(), kKeeper, 2'000);
  CHECK_FALSE(t.ask());
  CHECK_FALSE(t.question());
  game.set.insert(7002);
  reader.known = {true, {3}, {}, {}};
  t.want(wants(1, {1}), kKeeper, 2'000);
  run(t, reader, game, 2'010);
  REQUIRE(reader.questions.size() == 3);
  CHECK(reader.questions[2].chosen == std::vector<std::int64_t>{1});
  CHECK(reader.questions[2].flags == std::vector<std::pair<std::uint32_t, bool>>{{7001, true}, {7002, true}});
  const auto h = t.lines();
  REQUIRE(h);
  CHECK(h->choices == 1);
  CHECK(h->ahead == std::vector<core::GameLine>{{3, "Then carry this lantern."}});
  // Somebody else's script asks about other flags.
  reader.known = {true, {4}, {}, {}};
  reader.asks = {7040};
  t.want(wants(2, {}, 0x501), kOther, 3'000);
  run(t, reader, game, 3'010);
  CHECK(reader.questions.size() == 5);
  CHECK(reader.questions[4].flags == std::vector<std::pair<std::uint32_t, bool>>{{7040, true}});
}

TEST_CASE("a talk's reading: more flags than one ask holds, read in their order") {
  TalkReading t;
  Reader reader;
  Game game;
  reader.asks.clear();
  for (std::uint32_t i = 0; i < 70; ++i) reader.asks.push_back(7000 + i);
  t.want(wants(), kKeeper, 0);
  run(t, reader, game, 1);
  REQUIRE(reader.questions.size() == 2);
  CHECK(game.flags_read == reader.asks);
  REQUIRE(reader.questions[1].flags.size() == 70);
  for (const auto& [id, on] : reader.questions[1].flags) CHECK(on == game.set.contains(id));
  CHECK(t.lines());
}

TEST_CASE("a talk's reading: what isn't known is not known") {
  TalkReading t;
  Reader reader;
  Game game;
  std::string_view why;
  SUBCASE("the reader doesn't know the road") {
    reader.known = {false, {}, {{1, 50, {3}}}, {}};
    why = "empty";
  }
  SUBCASE("it knows it, and nothing is said on it") {
    reader.known = {true, {}, {}, {}};
    why = "empty";
  }
  SUBCASE("the first line can't be read") {
    reader.known.lines = {900, 2};
    why = "words";
  }
  SUBCASE("the game has no words for any of them") {
    reader.known = {true, {8, 9}, {}, {}};
    why = "words";
  }
  t.want(wants(), kKeeper, 0);
  run(t, reader, game, 5);
  CHECK_FALSE(t.lines());
  const auto notes = t.notes();
  REQUIRE_FALSE(notes.empty());
  CHECK(notes.back().what == What::Unknown);
  CHECK(notes.back().why == why);
  CHECK_FALSE(t.ask());
  CHECK_FALSE(t.question());
}

TEST_CASE("a talk's reading: lines up to the one that can't be read, and nothing of what stands behind the choice") {
  TalkReading t;
  Reader reader;
  Game game;
  reader.known.lines = {1, 8, 2, 901, 3};  // the eighth has no words: said by nobody, and left out
  t.want(wants(), kKeeper, 0);
  run(t, reader, game, 5);
  const auto g = t.lines();
  REQUIRE(g);
  CHECK(g->ahead == std::vector<core::GameLine>{{1, "The ford is drowned."}, {2, "Take the reeds."}});
  CHECK(g->answers.empty());
  // Behind an answer it ends that answer's lines alone.
  reader.known = {true, {1}, {{1, 50, {3, 901, 4}}, {2, 51, {4}}}, {}};
  t.want(wants(2), kKeeper, 10);
  run(t, reader, game, 15);
  const auto h = t.lines();
  REQUIRE(h);
  REQUIRE(h->answers.size() == 2);
  CHECK(h->answers[0].lines == std::vector<core::GameLine>{{3, "Then carry this lantern."}});
  CHECK(h->answers[1].lines == std::vector<core::GameLine>{{4, "Then go."}});
  // Where the reader no longer knows the way, the lines up to there hold.
  reader.known = {false, {1, 2}, {{1, 50, {3}}}, {}};
  t.want(wants(3), kKeeper, 20);
  run(t, reader, game, 25);
  const auto k = t.lines();
  REQUIRE(k);
  CHECK(k->ahead == g->ahead);
  CHECK(k->answers.empty());
}

TEST_CASE("a talk's reading: an answer to a want before is let go, and one that never comes is given up") {
  TalkReading t;
  Reader reader;
  Game game;
  t.want(wants(), kKeeper, 0);
  const auto q = t.question();
  REQUIRE(q);
  t.want(wants(1, {}, 0x501), kOther, 100);
  t.road(q->ref, reader.known, 120);
  CHECK_FALSE(t.ask());  // no words asked for what was wanted before
  const auto r = t.question();
  REQUIRE(r);
  CHECK(r->whose == kOther);
  t.tick(100 + kTalkReadMs);
  CHECK(last(t) == What::Wanted);
  t.tick(101 + kTalkReadMs);
  CHECK(last(t) == What::Late);
  t.road(r->ref, reader.known, 102 + kTalkReadMs);
  CHECK_FALSE(t.ask());
  CHECK_FALSE(t.lines());
  // The reader failed.
  t.want(wants(3), kKeeper, 200 + kTalkReadMs);
  const auto s = t.question();
  REQUIRE(s);
  t.road(s->ref, std::nullopt, 201 + kTalkReadMs);
  const auto failed = t.notes();
  REQUIRE_FALSE(failed.empty());
  CHECK(failed.back().what == What::Unknown);
  CHECK(failed.back().why == "failed");
  // Nobody at hand: nothing is asked.
  t.want(std::nullopt, {}, 11'000);
  CHECK_FALSE(t.question());
  CHECK(t.notes().empty());
}

TEST_CASE("a talk's reading, whatever order things come in: never another want's words, and it always ends") {
  std::mt19937 rng(20261225);
  const auto pick = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
  std::uint32_t known = 0;
  for (int round = 0; round < 400; ++round) {
    TalkReading t;
    Reader reader;
    Game game;
    std::vector<proto::TalkTold> coming;
    std::vector<TalkQuestion> asked;
    std::uint64_t now = 0;
    std::uint32_t talk = 0;
    for (int step = 0; step < 120; ++step) {
      now += pick(300);
      switch (pick(6)) {
        case 0:
          if (pick(4) == 0) t.want(wants(++talk), pick(2) == 0 ? kKeeper : kOther, now);
          break;
        case 1:
          if (const auto a = t.ask()) {
            for (const proto::TalkTold& x : game.tell(*a)) coming.push_back(x);
          }
          break;
        case 2:
          if (!coming.empty()) {
            t.told(coming.front(), now);
            coming.erase(coming.begin());
          }
          break;
        case 3:
          if (const auto q = t.question()) asked.push_back(*q);
          break;
        case 4:
          if (!asked.empty()) {
            const std::size_t i = pick(static_cast<std::uint32_t>(asked.size()));
            t.road(asked[i].ref, pick(8) == 0 ? std::nullopt : std::optional(reader.answer(asked[i])), now);
            asked.erase(asked.begin() + static_cast<std::ptrdiff_t>(i));
          }
          break;
        default: t.tick(now); break;
      }
      if (const auto g = t.lines()) {
        ++known;
        REQUIRE(g->talk == talk);
        REQUIRE(g->ahead.size() == 2);
        REQUIRE(g->answers.size() == 2);
      }
    }
    t.tick(now + 2 * kTalkReadMs);
    REQUIRE_FALSE(t.ask());
    REQUIRE_FALSE(t.question());
  }
  CHECK(known > 20);
}
