// The recordings of the game's people as the engine asks for them (O270; recordings.hpp): in which order, in which
// pieces, when a process runs for it, and what whoever asked is told when nothing comes, with a reader of the test's
// own. Every number and word is invented.
#include <doctest.h>

#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "en/shell/recordings.hpp"
#include "scripted_reader.hpp"

using namespace en::shell;
using en::shell::test::Scripted;
namespace msg = en::dk::messages;
using What = Recordings::Note::What;
using When = Recordings::When;

namespace {

struct Rig {
  Scripted process, files;
  Recordings recordings{process, files, "9.9.9", "C:\\Games\\Somewhere\\eldenring.exe"};
  std::uint64_t now = 1'000'000;

  void step(std::uint64_t ms = 50, bool may = true) {
    now += ms;
    recordings.step(may, now);
  }
  // From an ask that waits to a reader that has the game open and its first question.
  void open() {
    step();
    process.ready("9.9.9");
    step();
    REQUIRE(recordings.runs());
  }
  std::vector<std::pair<What, std::string>> notes() {
    std::vector<std::pair<What, std::string>> out;
    for (const auto& n : recordings.take_notes()) out.emplace_back(n.what, n.how);
    return out;
  }
  // The question that waits for its answer.
  template <class Q>
  Q last() {
    REQUIRE(!process.asked.empty());
    const Q* q = std::get_if<Q>(&process.asked.back());
    REQUIRE(q != nullptr);
    return *q;
  }
  std::string why(std::uint32_t ref) {
    const auto heard = recordings.take_heard();
    REQUIRE(heard.size() == 1);
    CHECK(heard[0].ref == ref);
    const auto* w = std::get_if<std::string_view>(&heard[0].what);
    REQUIRE(w != nullptr);
    return std::string(*w);
  }
};

using Notes = std::vector<std::pair<What, std::string>>;

msg::SaysFound says(std::uint32_t id, std::uint32_t from, std::uint32_t count, std::uint32_t total) {
  msg::SaysFound out;
  out.id = id;
  out.total = total;
  out.language = "engus";
  for (std::uint32_t i = 0; i < count; ++i) {
    const std::uint32_t n = from + i;
    out.sayings.push_back({static_cast<std::int32_t>(500'000 + n), 0, 4'000 + i, true,
                           "Take the reeds " + std::to_string(n) + "."});
  }
  return out;
}

msg::SoundFound sound(std::uint32_t id, std::uint32_t samples, std::uint32_t total, std::uint32_t rate = 48'000) {
  msg::SoundFound out;
  out.id = id;
  out.rate = rate;
  out.total = total;
  out.sound.assign(std::size_t{2} * samples, '\x01');
  return out;
}

}  // namespace

TEST_CASE("recordings: no process until something is asked, and none a while after the last answer") {
  Rig r;
  for (int i = 0; i < 5; ++i) r.step(10'000);
  CHECK(r.process.starts == 0);
  const std::uint32_t ref = r.recordings.who(When::Idle);
  CHECK(ref != 0);
  CHECK_FALSE(r.recordings.idle());
  r.open();
  const auto q = r.last<msg::Speakers>();
  msg::SpeakersFound f;
  f.id = q.id;
  f.speakers = {{11, 30, 12, {81'100, 81'200}, {5'000}}, {12, 1, 0, {}, {}}};
  f.unread = 3;
  f.more = true;
  r.process.say(f);
  r.step();
  const auto heard = r.recordings.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == ref);
  const auto* s = std::get_if<Speakers>(&heard[0].what);
  REQUIRE(s != nullptr);
  CHECK(s->all == std::vector<Speaker>{{11, {81'100, 81'200}, {5'000}, 30, 12}, {12, {}, {}, 1, 0}});
  CHECK(s->unread == 3);
  CHECK(s->more);
  CHECK(r.recordings.idle());
  r.step(Recordings::kLingerMs - 1);
  CHECK(r.recordings.runs());
  r.step(1);
  CHECK_FALSE(r.recordings.runs());
  CHECK(r.process.ends == 1);
  auto notes = r.recordings.take_notes();
  REQUIRE(notes.size() == 4);
  CHECK(notes[2].what == What::Who);
  CHECK(notes[2].count == 2);
  CHECK(notes[2].unread == 3);
  CHECK(notes[3].what == What::Closed);
  // The next ask starts another at once.
  (void)r.recordings.who(When::Idle);
  r.step();
  CHECK(r.process.starts == 2);
}

TEST_CASE("recordings: what somebody waits for comes first, and nothing else is asked while it may not") {
  Rig r;
  const std::uint32_t a = r.recordings.says(1, When::Idle), b = r.recordings.says(2, When::Idle);
  r.open();
  const std::uint32_t c = r.recordings.says(3, When::Soon), d = r.recordings.sound({9, 1}, When::Soon);
  const std::uint32_t e = r.recordings.says(4, When::Idle);
  std::vector<std::uint32_t> order;
  const auto answer = [&](bool may) {
    if (const auto* q = std::get_if<msg::Says>(&r.process.asked.back())) {
      r.process.say(says(q->id, 0, 1, 1));
    } else {
      r.process.say(sound(r.last<msg::Sound>().id, 4, 4));
    }
    r.step(50, may);
    for (const auto& h : r.recordings.take_heard()) order.push_back(h.ref);
  };
  // Somebody is spoken to meanwhile: what was asked comes, and what their voice needs is asked, and no more is.
  answer(false);
  CHECK(order == std::vector{a});
  CHECK(r.last<msg::Says>().key == 3);
  answer(false);
  answer(false);
  CHECK(order == std::vector{a, c, d});
  const std::size_t asked = r.process.asked.size();
  r.step(5'000, false);
  CHECK(r.process.asked.size() == asked);
  r.step();
  CHECK(r.process.asked.size() == asked + 1);
  answer(true);
  answer(true);
  CHECK(order == std::vector{a, c, d, b, e});
}

TEST_CASE("recordings: a long answer that nobody waits for gives way between two pieces, and is whole all the same") {
  Rig r;
  const std::uint32_t list = r.recordings.says(1, When::Idle);
  r.open();
  r.process.say(says(r.last<msg::Says>().id, 0, 100, 150));
  std::uint32_t one = 0;
  SUBCASE("to what somebody waits for") {
    one = r.recordings.says(2, When::Soon);
    r.step();
    REQUIRE(r.last<msg::Says>().key == 2);
    r.process.say(says(r.last<msg::Says>().id, 0, 1, 1));
    r.step();
  }
  SUBCASE("to somebody spoken to") {
    r.step(50, false);
    CHECK(r.process.asked.size() == 2);
    r.step();
  }
  for (const auto& [from, count] : {std::pair{0u, 100u}, std::pair{100u, 50u}}) {
    const auto q = r.last<msg::Says>();
    CHECK(q.key == 1);
    CHECK(q.from == from);
    r.process.say(says(q.id, from, count, 150));
    r.step();
  }
  const auto heard = r.recordings.take_heard();
  REQUIRE(heard.size() == (one != 0 ? 2 : 1));
  CHECK(heard.back().ref == list);
  CHECK(std::get<Sayings>(heard.back().what).all.size() == 150);
}

TEST_CASE("recordings: a long list and a long sound are told whole") {
  Rig r;
  const std::uint32_t list = r.recordings.says(7, When::Soon), one = r.recordings.sound({500'001, 1}, When::Soon);
  r.open();
  std::uint32_t from = 0;
  for (const std::uint32_t n : {100u, 100u, 35u}) {
    const auto q = r.last<msg::Says>();
    CHECK(q.key == 7);
    CHECK(q.from == from);
    CHECK(q.count == msg::kMostSayings);
    CHECK(r.recordings.take_heard().empty());
    r.process.say(says(q.id, from, n, 235));
    from += n;
    r.step();
  }
  auto heard = r.recordings.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == list);
  const auto* s = std::get_if<Sayings>(&heard[0].what);
  REQUIRE(s != nullptr);
  CHECK(s->key == 7);
  REQUIRE(s->all.size() == 235);
  CHECK(s->all[120] == Saying{{500'120, 0}, 4'020, true, "Take the reeds 120."});
  // 12 s, in two pieces.
  if (std::get_if<msg::Sound>(&r.process.asked.back()) == nullptr) r.step();
  auto q = r.last<msg::Sound>();
  CHECK(std::pair{q.voice, q.which} == std::pair{500'001, 1u});
  CHECK(q.from == 0);
  r.process.say(sound(q.id, 480'000, 576'000));
  r.step();
  CHECK(r.recordings.take_heard().empty());
  q = r.last<msg::Sound>();
  CHECK(q.from == 480'000);
  r.process.say(sound(q.id, 96'000, 576'000));
  r.step();
  heard = r.recordings.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == one);
  const auto* w = std::get_if<Sound>(&heard[0].what);
  REQUIRE(w != nullptr);
  CHECK(w->recording == Recording{500'001, 1});
  CHECK(w->rate == 48'000);
  CHECK(w->samples.size() == 2 * 576'000);
  const auto notes = r.recordings.take_notes();
  REQUIRE(notes.size() == 4);
  CHECK(notes[2].count == 235);
  CHECK(notes[3].count == 12'000);
}

TEST_CASE("recordings: nothing found and a fault are answers") {
  Rig r;
  const std::uint32_t none = r.recordings.says(7, When::Soon);
  r.open();
  msg::SaysFound nothing = says(r.last<msg::Says>().id, 0, 0, 0);
  r.process.say(nothing);
  r.step();
  auto heard = r.recordings.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == none);
  const auto* s = std::get_if<Sayings>(&heard[0].what);
  REQUIRE(s != nullptr);
  CHECK(s->all.empty());
  const std::uint32_t gone = r.recordings.sound({1, 0}, When::Soon);
  r.step();
  r.process.say(msg::Fault{r.last<msg::Sound>().id, msg::Outcome::NotFound});
  r.step();
  CHECK(r.why(gone) == "not_found");
  // A sound that the files don't have is no fault, and no sound of no length either.
  const std::uint32_t no_sound = r.recordings.sound({2, 0}, When::Soon);
  r.step();
  r.process.say(sound(r.last<msg::Sound>().id, 0, 0, 0));
  r.step();
  CHECK(r.why(no_sound) == "none");
  CHECK(r.recordings.runs());
  CHECK(r.notes() == Notes{{What::Started, "ok"}, {What::Opened, "ok"}, {What::Says, "ok"}, {What::Sound, "not_found"},
                           {What::Sound, "none"}});
}

TEST_CASE("recordings: a piece may be shorter than was asked for, and one that holds nothing is the end") {
  Rig r;
  const std::uint32_t list = r.recordings.says(7, When::Soon);
  r.open();
  std::uint32_t from = 0;
  for (const std::uint32_t n : {40u, 1u, 0u}) {
    const auto q = r.last<msg::Says>();
    CHECK(q.from == from);
    r.process.say(says(q.id, from, n, 60));
    from += n;
    r.step();
  }
  const auto heard = r.recordings.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == list);
  CHECK(std::get<Sayings>(heard[0].what).all.size() == 41);
  CHECK(r.recordings.idle());
}

TEST_CASE("recordings: one that nobody waits for any more is not told, and not asked on") {
  Rig r;
  const std::uint32_t a = r.recordings.says(1, When::Soon), b = r.recordings.says(2, When::Soon);
  const std::uint32_t c = r.recordings.says(3, When::Soon);
  r.open();
  r.recordings.drop(a);
  r.recordings.drop(b);
  r.process.say(says(r.last<msg::Says>().id, 0, 100, 300));
  r.step();
  CHECK(r.recordings.take_heard().empty());
  if (r.last<msg::Says>().key != 3) r.step();
  CHECK(r.last<msg::Says>().key == 3);
  r.process.say(says(r.last<msg::Says>().id, 0, 1, 1));
  r.step();
  const auto heard = r.recordings.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == c);
  // The session's end tells nobody anything.
  (void)r.recordings.says(4, When::Soon);
  r.step();
  r.recordings.close(r.now);
  CHECK_FALSE(r.recordings.runs());
  CHECK(r.recordings.idle());
  CHECK(r.recordings.take_heard().empty());
}

TEST_CASE("recordings: a reader that stops answers all that waits with why, and is started again for the next ask") {
  Rig r;
  for (std::uint32_t i = 0; i < Recordings::kMostStarts; ++i) {
    CAPTURE(i);
    const std::uint32_t a = r.recordings.says(1, When::Soon), b = r.recordings.who(When::Idle);
    r.open();
    std::string why;
    switch (i) {
      case 0: r.process.open = false; r.process.code = 5; why = "ended"; break;
      case 1: {  // the first `says` of a process opens every map and script, so it has as long as `who` has
        r.step(Recordings::kAnswerMs);
        CHECK(r.recordings.take_heard().empty());
        r.now += Recordings::kWhoMs - Recordings::kAnswerMs;
        why = "no_answer";
        break;
      }
      default: {  // more than there are
        r.process.say(says(r.last<msg::Says>().id, 0, 3, 2));
        why = "broken";
      }
    }
    r.step();
    const auto heard = r.recordings.take_heard();
    REQUIRE(heard.size() == 2);
    CHECK(heard[0].ref == a);
    CHECK(heard[1].ref == b);
    CHECK(std::get<std::string_view>(heard[0].what) == why);
    CHECK(r.notes().back() == std::pair<What, std::string>{What::Stopped, why});
    CHECK(r.recordings.idle());
    if (i + 1 < Recordings::kMostStarts) {
      const std::uint32_t early = r.recordings.says(1, When::Soon);
      r.step(Recordings::kAgainMs / 2);
      CHECK(r.process.starts == static_cast<int>(i + 1));  // not yet, but it isn't refused
      r.recordings.drop(early);
      r.now += Recordings::kAgainMs;
    }
  }
  const std::uint32_t after = r.recordings.who(When::Soon);
  CHECK(r.why(after) == "broken");
  r.step(10 * Recordings::kAgainMs);
  CHECK(r.process.starts == static_cast<int>(Recordings::kMostStarts));
  // The player's button: as at the start, and with no wait.
  r.recordings.again();
  const std::uint32_t anew = r.recordings.says(1, When::Soon);
  r.open();
  CHECK(r.process.starts == static_cast<int>(Recordings::kMostStarts) + 1);
  r.process.say(says(r.last<msg::Says>().id, 0, 1, 1));
  r.step();
  const auto heard = r.recordings.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == anew);
}

TEST_CASE("recordings: a reader that has answered may be started as often as it is asked") {
  Rig r;
  for (std::uint32_t i = 0; i < 3 * Recordings::kMostStarts; ++i) {
    (void)r.recordings.says(1, When::Soon);
    r.open();
    r.process.say(says(r.last<msg::Says>().id, 0, 1, 1));
    r.step();
    r.process.open = false;
    r.step(Recordings::kAgainMs);
    CHECK_FALSE(r.recordings.runs());
    r.now += Recordings::kAgainMs;
  }
  CHECK(r.process.starts == static_cast<int>(3 * Recordings::kMostStarts));
  CHECK(r.recordings.take_heard().size() == 3 * Recordings::kMostStarts);
}

TEST_CASE("recordings: one that can't work isn't tried twice, and too many asks are told so") {
  Rig r;
  SUBCASE("no program") {
    r.process.started = ReaderProcess::Started::NoProgram;
    const std::uint32_t a = r.recordings.who(When::Soon);
    r.step();
    CHECK(r.why(a) == "no_program");
    r.step(Recordings::kAgainMs);
    CHECK(r.why(r.recordings.who(When::Soon)) == "no_program");
    CHECK(r.process.starts == 1);
  }
  SUBCASE("too many") {
    for (std::size_t i = 0; i < Recordings::kMostWaiting; ++i) (void)r.recordings.says(1, When::Idle);
    CHECK(r.recordings.take_heard().empty());
    CHECK(r.why(r.recordings.says(1, When::Idle)) == "full");
  }
}
