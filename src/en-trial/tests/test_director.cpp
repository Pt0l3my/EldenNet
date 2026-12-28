// What the trials ask, and when (O268), with hands and rows of the test's own.
#include <doctest.h>

#include <limits>
#include <map>
#include <vector>

#include "en/trial/director.hpp"

namespace {

using namespace en::trial;
using Why = Director::Why;

constexpr std::uint64_t kMe = 0x10'0000'0001, kThem = 0x10'0000'0042, kNobody = ~std::uint64_t{0};

struct FakeHands final : Hands {
  std::vector<Ask> asks;
  std::map<std::int32_t, Ask> open_now;
  std::int32_t refuse = 0;
  std::int32_t open(const Ask& ask) noexcept override {
    if (refuse != 0) return refuse;
    asks.push_back(ask);
    const auto id = static_cast<std::int32_t>(asks.size() - 1);
    open_now[id] = ask;
    return id;
  }
  void close(std::int32_t id) noexcept override { open_now.erase(id); }
  void close_all() noexcept override { open_now.clear(); }
  Mutes mutes;
  bool takes = true;
  bool give(const Mutes& m) noexcept override {
    if (takes) mutes = m;
    return takes;
  }
  std::vector<TurnAsk> turned;
  std::vector<float> aims;
  bool turning = false;
  std::vector<bool> backs;  // at once or not
  std::int32_t turn(const TurnAsk& ask) noexcept override {
    if (refuse != 0) return refuse;
    turned.push_back(ask);
    turning = true;
    return static_cast<std::int32_t>(turned.size() - 1);
  }
  void turn_aim(float to) noexcept override { aims.push_back(to); }
  void turn_back(bool now) noexcept override {
    backs.push_back(now);
    turning = false;
  }
  bool turn_open() noexcept override { return turning; }
  std::vector<SwitchAsk> put_off;
  bool away = false;
  std::uint32_t put_back = 0;
  std::int32_t switch_off(const SwitchAsk& ask) noexcept override {
    if (refuse != 0) return refuse;
    put_off.push_back(ask);
    away = true;
    return static_cast<std::int32_t>(put_off.size() - 1);
  }
  void switch_back() noexcept override {
    ++put_back;
    away = false;
  }
  bool switch_open() noexcept override { return away; }
  std::size_t of(std::uint32_t row) const {
    std::size_t n = 0;
    for (const auto& [id, a] : open_now) n += a.guard[0].value == row ? 1u : 0u;
    return n;
  }
};
struct FakeRows final : Rows {
  std::uint32_t most = 5000;
  bool row(std::uint32_t id, RowPlace& out) noexcept override {
    if (id > most) return false;
    const std::uint64_t at = 0x100000 + std::uint64_t{id} * 96;
    out = {id, 0x50000 + std::uint64_t{id} * 24, at, 0x50008 + std::uint64_t{id} * 24, {}, {}, {}, {}};
    out.text = {at + 4, id * 10};
    out.voice = {at + 8, id * 10};
    out.text_other = {at + 0x28, id * 10};
    out.voice_other = {at + 0x2C, id * 10};
    return true;
  }
  bool last(RowPlace& out) noexcept override { return row(most, out); }
};

struct Play {
  FakeHands hands;
  FakeRows rows;
  Director d;
  Seen seen;
  Person person;
  explicit Play(std::vector<Span> spans) : d(hands, rows, spans) {
    seen.me = kMe;
    person = {kThem, 0x1008, 0x9000, 0x1100, 0x9030, kNobody, 150, true, {}};
    Stance& s = person.stance;
    s.copies = 4;
    s.at = {0x20050, 0x20060, 0x303A0, 0x303B0};
    s.is.fill(en::ledger::heading_of(1.0f));
    s.guards = 2;
    s.part = {Guard{0x5068, 0x20000, 8, 0}, Guard{0x50C0, 0x30000, 8, 0}};
    s.place = {10.0f, 2.0f, -3.0f};
    s.to = 2.5f;
    s.to_told = true;
    s.rests = false;
    seen.person = &person;
    seen.compass = {true, {Guard{0x5000, 0x200000, 8, 0}, Guard{0x200000, 0x7000, 8, 0}}, 0x201070, 0x201068};
  }
  void press() {
    ++seen.marks;
    seen.since_mark_ms = 0;
    d.look(seen);
  }
  void run(std::uint32_t ms, std::uint32_t line = 0) {
    seen.line = line;
    for (std::uint32_t i = 0; i < ms; i += 50) {
      seen.since_mark_ms += 50;
      seen.now_us += 50'000;
      d.look(seen);
    }
  }
};

TEST_CASE("a look: the nearest person who stands near is asked for once, for the span and no longer") {
  Play p({{What::Look, 1, 10'000, 20'000}});
  p.press();
  p.run(9'900);
  CHECK(p.hands.asks.empty());
  p.run(200);
  REQUIRE(p.hands.asks.size() == 1);
  const Ask& a = p.hands.asks[0];
  CHECK(a.place == Place::Look);
  CHECK(a.address == 0x9030);
  CHECK(a.rest == kNobody);
  CHECK(a.ours == kMe);
  CHECK(a.guards == 2);
  CHECK(a.guard[0].value == kThem);
  CHECK(a.guard[1].value == 0x9000);
  p.run(9'800);
  CHECK(p.hands.open_now.size() == 1);
  p.run(200);
  CHECK(p.hands.open_now.empty());
  CHECK(p.hands.asks.size() == 1);
  CHECK(p.d.told()[0].ended);
  CHECK(p.d.told()[0].why == Why::None);
}

TEST_CASE("the compass: put away once for its step, by one write or held, and on again when the step is over") {
  for (const What what : {What::SwitchOff, What::SwitchHold}) {
    Play p({{what, 1, 0, 10'000}});
    p.press();
    REQUIRE(p.hands.put_off.size() == 1);
    const SwitchAsk& a = p.hands.put_off[0];
    CHECK(a.guard[0].value == 0x200000);
    CHECK(a.guard[1].address == 0x200000);
    CHECK(a.address == 0x201070);
    CHECK(a.cover == 0x201068);
    CHECK(a.hold == (what == What::SwitchHold ? 1 : 0));
    p.run(9'900, 77);  // whoever speaks
    CHECK(p.hands.away);
    p.run(200);
    CHECK_FALSE(p.hands.away);
    CHECK(p.hands.put_back == 1);
    CHECK(p.hands.put_off.size() == 1);
    CHECK(p.d.told()[0].why == Why::None);
    CHECK(p.d.told()[0].away == 0);
    CHECK(p.d.told()[0].opened == 1);
    CHECK(p.d.stood().empty());
  }
}

TEST_CASE("the compass: a danger, the hands' own end and the round's leave end it; a refusal is asked for again") {
  const std::vector<Span> spans{{What::SwitchHold, 1, 0, 10'000}};
  {
    Play p(spans);
    p.press();
    p.seen.busy = true;
    p.run(100);
    CHECK(p.d.told()[0].why == Why::Busy);
    CHECK(p.hands.put_back == 1);
    p.seen.busy = false;
    p.run(1'000);
    CHECK(p.hands.put_off.size() == 1);
  }
  {
    Play p(spans);
    p.press();
    p.hands.away = false;  // the game has put it on, or the tester's key was pressed
    p.run(100);
    CHECK(p.d.told()[0].why == Why::LetGo);
    p.run(1'000);
    CHECK(p.hands.put_off.size() == 1);
  }
  {
    Play p(spans);
    p.press();
    p.d.leave();
    CHECK(p.hands.put_back == 1);
  }
  {
    Play p(spans);
    p.hands.refuse = static_cast<std::int32_t>(No::NotAtRest);  // a menu is open
    p.press();
    p.run(2'000);
    CHECK_FALSE(p.d.told()[0].ended);
    p.hands.refuse = 0;
    p.run(100);
    CHECK(p.hands.put_off.size() == 1);
    CHECK(p.d.told()[0].refused == static_cast<std::int32_t>(No::NotAtRest));
  }
  {
    Play p(spans);
    p.seen.compass = {};
    p.press();
    p.run(9'900);
    CHECK_FALSE(p.d.told()[0].ended);
    p.run(200);
    CHECK(p.hands.put_off.empty());
  }
}

TEST_CASE("a turn: the person at hand, once, with the heading's places, and softly back when the step is over") {
  for (const What what : {What::Turn, What::TurnAll}) {
    Play p({{what, 1, 10'000, 20'000}});
    p.press();
    p.run(9'900);
    CHECK(p.hands.turned.empty());
    p.run(200, 77);  // while they speak too
    REQUIRE(p.hands.turned.size() == 1);
    const TurnAsk& a = p.hands.turned[0];
    CHECK(a.copies == (what == What::Turn ? 1 : 4));
    CHECK(a.guards == 3);
    CHECK(a.guard[0].value == kThem);
    CHECK(a.guard[0].address == 0x1008);
    CHECK(a.guard[1].value == 0x20000);
    CHECK(a.guard[2].address == 0x50C0);
    CHECK(a.address[0] == 0x20050);
    CHECK(a.address[3] == 0x303B0);
    CHECK(a.rest[0].y == en::ledger::heading_of(1.0f).y);
    CHECK(a.to == 2.5f);
    p.run(9'000);
    CHECK(p.hands.turning);
    CHECK(p.hands.backs.empty());
    p.run(1'000);
    CHECK(p.hands.backs == std::vector<bool>{false});
    CHECK(p.hands.turned.size() == 1);
    CHECK(p.hands.asks.empty());
    CHECK(p.d.told()[0].why == Why::None);
    CHECK(p.d.told()[0].turn == 0);
    CHECK(p.d.told()[0].opened == 1);
  }
}

TEST_CASE("a turn follows the Tarnished by whole steps of thirty degrees, and by none that can't be told") {
  Play p({{What::TurnAll, 1, 0, 20'000}});
  p.press();
  p.run(500);
  REQUIRE(p.hands.turned.size() == 1);
  p.person.stance.to = 2.5f + 0.5f;  // 29 degrees
  p.run(500);
  CHECK(p.hands.aims.empty());
  p.person.stance.to = 2.5f + 0.6f;
  p.run(500);
  CHECK(p.hands.aims == std::vector<float>{3.1f});
  p.person.stance.to = -3.1f;  // round the other end: five degrees farther
  p.run(500);
  CHECK(p.hands.aims.size() == 1);
  p.person.stance.to = 0.0f;
  p.person.stance.to_told = false;  // the Tarnished stands in them
  p.run(500);
  CHECK(p.hands.aims.size() == 1);
  p.person.stance.to_told = true;
  p.run(500);
  CHECK(p.hands.aims.size() == 2);
}

TEST_CASE("a turn ends at once when they move, rest, are gone or in danger, and when the hands let go") {
  const std::vector<Span> spans{{What::TurnAll, 1, 0, 20'000}};
  const auto ends = [&](auto change, Why why, bool at_once = true) {
    Play p(spans);
    p.press();
    p.run(500);
    REQUIRE(p.hands.turned.size() == 1);
    change(p);
    p.run(500);
    CHECK(p.d.told()[0].why == why);
    CHECK(p.d.told()[0].ended);
    CHECK(p.hands.backs == std::vector<bool>{at_once});
    p.run(2'000);
    CHECK(p.hands.turned.size() == 1);
  };
  ends([](Play& p) { p.person.stance.place[0] += 0.4f; }, Why::Moved);
  ends([](Play& p) { p.person.stance.place[2] += std::numeric_limits<float>::quiet_NaN(); }, Why::Moved);
  ends([](Play& p) { p.person.stance.rests = true; }, Why::Moved);
  ends([](Play& p) { p.person.distance_cm = 700; }, Why::Far);
  ends([](Play& p) { p.person.fit = false; }, Why::Far);
  ends([](Play& p) { p.person.handle = 0x99; }, Why::Far);
  ends([](Play& p) { p.seen.person = nullptr; }, Why::Far);
  ends([](Play& p) { p.seen.busy = true; }, Why::Busy);
  ends([](Play& p) { p.hands.turning = false; }, Why::LetGo);
  // The world's origin shifted by 8 m, and a look that did not read them: neither ends it.
  Play p(spans);
  p.press();
  p.run(500);
  p.person.stance.place[0] -= 16.0f;
  p.person.stance.place[2] += 8.0f;
  p.run(500);
  p.person.stance.copies = 0;
  p.run(500);
  CHECK_FALSE(p.d.told()[0].ended);
  p.d.leave();
  CHECK(p.hands.backs.size() == 1);
}

TEST_CASE("nobody is turned who rests, is not read, or stands too near or too far; and a turn refused is told") {
  const std::vector<Span> spans{{What::Turn, 1, 0, kUntilNext}};
  const auto none = [&](auto change, Why why) {
    Play p(spans);
    change(p);
    p.press();
    p.run(9'000);
    CHECK_FALSE(p.d.told()[0].ended);
    p.run(2'000);
    CHECK(p.hands.turned.empty());
    CHECK(p.d.told()[0].why == why);
  };
  none([](Play& p) { p.person.stance.rests = true; }, Why::Nobody);
  none([](Play& p) { p.person.stance.copies = 0; }, Why::Nobody);
  none([](Play& p) { p.person.stance.to_told = false; }, Why::Nobody);
  none([](Play& p) { p.person.distance_cm = 500; }, Why::Nobody);
  none([](Play& p) { p.person.fit = false; }, Why::Nobody);
  none([](Play& p) { p.person.handle = kMe; }, Why::Nobody);
  none([](Play& p) { p.seen.person = nullptr; }, Why::Nobody);
  none([](Play& p) { p.hands.refuse = static_cast<std::int32_t>(No::NotAtRest); }, Why::Refused);
}

TEST_CASE("a look ends when the player walks off, when somebody speaks, and in danger; nobody unfit is asked for") {
  const std::vector<Span> spans{{What::Look, 1, 0, 10'000}};
  Play far(spans), talk(spans), danger(spans), foe(spans), busy_look(spans);
  far.press();
  far.person.distance_cm = 700;
  far.run(100);
  CHECK(far.hands.open_now.empty());
  CHECK(far.d.told()[0].why == Why::Far);
  talk.press();
  talk.run(100, 900);
  CHECK(talk.hands.open_now.empty());
  CHECK(talk.d.told()[0].why == Why::Strayed);
  danger.press();
  danger.seen.busy = true;
  danger.run(100);
  CHECK(danger.hands.open_now.empty());
  danger.seen.busy = false;
  danger.run(100);
  CHECK(danger.hands.asks.size() == 1);  // not again in this span
  foe.person.fit = false;
  foe.press();
  foe.run(10'000);
  CHECK(foe.hands.asks.empty());
  busy_look.person.looks = kMe;  // the game has them look already
  busy_look.press();
  busy_look.run(500);
  CHECK(busy_look.hands.asks.empty());
  busy_look.person.looks = 0;
  busy_look.run(100);
  CHECK(busy_look.hands.asks.size() == 1);
}

TEST_CASE("the list's last row has no text's number from one press to the next") {
  Play p({{What::Row, 2, 0, kUntilNext}});
  p.press();
  p.run(1000);
  CHECK(p.hands.asks.empty());
  p.press();
  p.run(60'000);
  REQUIRE(p.hands.asks.size() == 1);
  CHECK(p.hands.asks[0].place == Place::LineText);
  CHECK(p.hands.asks[0].ours == Director::kNone);
  CHECK(p.hands.asks[0].rest == 50'000);
  CHECK(p.hands.asks[0].guard[0].value == 5000);
  CHECK(p.hands.open_now.size() == 1);
  p.press();
  CHECK(p.hands.open_now.empty());
}

TEST_CASE("a talk is learned as it is, then all its rows wait for the key, and each goes back behind its line") {
  Play p({{What::Learn, 1, 0, kUntilNext}, {What::Text, 2, 0, kUntilNext}, {What::Both, 3, 0, kUntilNext}});
  p.press();
  p.run(500);
  for (const std::uint32_t line : {100u, 101u, 102u, 103u}) p.run(2000, line);
  p.run(2000);
  CHECK(p.hands.asks.empty());
  CHECK(p.d.told()[0].lines == 4);

  p.press();
  p.run(500);
  CHECK(p.hands.of(100) == 2);  // the text's number for either body
  CHECK(p.hands.of(101) == 2);
  CHECK(p.hands.of(102) == 2);
  CHECK(p.hands.of(103) == 2);
  for (const auto& [id, a] : p.hands.open_now) {
    CHECK((a.place == Place::LineText || a.place == Place::LineTextOther));
  }
  p.run(2000, 100);
  CHECK(p.hands.open_now.size() == 8);
  p.run(2000, 101);
  CHECK(p.hands.of(100) == 0);
  CHECK(p.hands.of(101) == 2);
  CHECK(p.hands.of(102) == 2);
  p.run(2000, 102);
  p.run(100);  // a gap
  p.run(2000, 103);
  CHECK(p.hands.of(103) == 2);
  CHECK(p.hands.open_now.size() == 2);
  p.run(1200);
  CHECK(p.hands.open_now.empty());
  CHECK(p.d.told()[1].lines == 4);
  CHECK(p.d.told()[1].opened == 8);
  CHECK(p.d.told()[1].why == Why::None);

  p.press();
  p.run(500);
  CHECK(p.hands.open_now.size() == 16);  // the four numbers of each of the four
  p.run(500, 100);
  p.run(500, 777);  // another talk than the one learned
  CHECK(p.hands.open_now.empty());
  CHECK(p.d.told()[2].why == Why::Strayed);
}

TEST_CASE("a talk longer than there is room for: eight rows from the spoken one on, and no line comes before its change") {
  Play p({{What::Learn, 1, 0, kUntilNext}, {What::Both, 2, 0, kUntilNext}});
  p.press();
  for (std::uint32_t line = 100; line < 112; ++line) p.run(500, line);
  p.run(2000);
  p.press();
  p.run(500);
  CHECK(p.hands.open_now.size() == Ledger::kPlaces);
  CHECK(p.hands.of(107) == 4);
  CHECK(p.hands.of(108) == 0);
  for (std::uint32_t line = 100; line < 112; ++line) {
    CAPTURE(line);
    CHECK(p.hands.of(line) == 4);  // before it begins
    p.run(500, line);
    CHECK(p.hands.of(line) == 4);
    CHECK(p.hands.open_now.size() <= Ledger::kPlaces);
  }
  p.run(1200);
  CHECK(p.hands.open_now.empty());
  CHECK(p.d.told()[1].opened == 48);
  CHECK(p.d.told()[1].refused == 0);
}

TEST_CASE("a voice led to a number that no sound has: near its own or far from any, the text as it is or at none") {
  CHECK(Director::soundless(1000, false) == 1999);
  CHECK(Director::soundless(123'456'789, false) == 123'456'999);
  CHECK(Director::soundless(123'456'999, false) == 123'456'998);  // never the row's own
  CHECK(Director::soundless(123'456'789, true) == 999'999'999);
  CHECK(Director::soundless(999'999'999, true) == 999'999'998);
  Play p({{What::Learn, 1, 0, kUntilNext},
          {What::Hush, 2, 0, kUntilNext},
          {What::HushFar, 3, 0, kUntilNext},
          {What::HushBoth, 4, 0, kUntilNext}});
  p.press();
  for (const std::uint32_t line : {100u, 101u, 102u}) p.run(1000, line);
  p.run(2000);
  const auto stands = [&](Place place, std::uint32_t line) {
    std::uint32_t n = 0, to = 0;
    for (const auto& [id, a] : p.hands.open_now) {
      if (a.place != place || a.guard[0].value != line) continue;
      ++n;
      to = static_cast<std::uint32_t>(a.ours);
      CHECK(may_stand(a.place, a.ours));
      CHECK(a.rest == line * 10);
    }
    CHECK(n <= 1);
    return n == 0 ? 0 : to;
  };
  const std::uint32_t kNone = Director::kNone;
  p.press();
  p.run(500);
  CHECK(p.hands.open_now.size() == 6);
  for (const Place v : {Place::LineVoice, Place::LineVoiceOther}) CHECK(stands(v, 102) == 1999);
  CHECK(stands(Place::LineText, 102) == 0);
  p.press();
  p.run(500);
  CHECK(p.hands.open_now.size() == 6);
  for (const Place v : {Place::LineVoice, Place::LineVoiceOther}) CHECK(stands(v, 100) == 999'999'999);
  p.press();
  p.run(500);
  CHECK(p.hands.open_now.size() == 12);
  for (const Place v : {Place::LineVoice, Place::LineVoiceOther}) CHECK(stands(v, 101) == 1999);
  for (const Place t : {Place::LineText, Place::LineTextOther}) CHECK(stands(t, 101) == kNone);
  p.press();
  CHECK(p.hands.open_now.empty());
}

TEST_CASE("a voice led to a silent sound: the longest, a shorter one, or the longest and the text at none") {
  const std::vector<Span> spans{{What::Learn, 1, 0, kUntilNext},
                                {What::Mute, 2, 0, kUntilNext},
                                {What::MuteShort, 3, 0, kUntilNext},
                                {What::MuteBoth, 4, 0, kUntilNext}};
  const auto voices = [](const Play& p) {
    std::map<std::uint32_t, std::uint32_t> out;  // by the number they are led to
    for (const auto& [id, a] : p.hands.open_now) {
      if (a.place == Place::LineVoice || a.place == Place::LineVoiceOther) ++out[static_cast<std::uint32_t>(a.ours)];
    }
    return out;
  };
  const auto heard = [](Play& p) {
    p.press();
    CHECK(p.d.learned() == 0);
    for (const std::uint32_t line : {100u, 101u, 102u}) p.run(1000, line);
    p.run(2000);
    CHECK(p.d.learned() == 100);
  };
  using Voices = std::map<std::uint32_t, std::uint32_t>;
  Play p(spans);
  heard(p);
  REQUIRE(p.d.give({777'001, 777'002}));
  p.press();
  p.run(500);
  CHECK(voices(p) == Voices{{777'001, 6}});
  CHECK(p.hands.open_now.size() == 6);
  p.press();
  p.run(500);
  CHECK(voices(p) == Voices{{777'002, 6}});
  CHECK(p.hands.open_now.size() == 6);
  p.press();
  p.run(500);
  CHECK(voices(p) == Voices{{777'001, 6}});
  CHECK(p.hands.open_now.size() == 12);
  for (const auto& [id, a] : p.hands.open_now) {
    if (a.place == Place::LineText || a.place == Place::LineTextOther) CHECK(a.ours == Director::kNone);
    CHECK(may_stand(a.place, a.ours, p.hands.mutes));
  }
  p.press();
  CHECK(p.hands.open_now.empty());

  // Its step waits for the answer, and changes the talk once it has come; one who speaks before that is left alone.
  Play waits(spans), late(spans);
  for (Play* q : {&waits, &late}) {
    heard(*q);
    q->press();
    q->run(3000);
    CHECK(q->hands.asks.empty());
    CHECK_FALSE(q->d.told()[1].ended);
  }
  REQUIRE(waits.d.give({777'001, 777'002}));
  waits.run(100);
  CHECK(voices(waits) == Voices{{777'001, 6}});
  late.run(100, 100);
  CHECK(late.d.told()[1].why == Why::NoSound);
  REQUIRE(late.d.give({777'001, 777'002}));
  late.run(100, 100);
  CHECK(late.hands.asks.empty());

  // Without a sound nothing is changed; without a shorter one its step alone is not.
  Play none(spans), refused(spans), one(spans);
  heard(none);
  CHECK_FALSE(none.d.give({}));
  heard(refused);
  refused.hands.takes = false;
  CHECK_FALSE(refused.d.give({777'001, 777'002}));
  heard(one);
  REQUIRE(one.d.give({777'001, 0}));
  for (Play* q : {&none, &refused, &one}) {
    for (int i = 0; i < 3; ++i) {
      q->press();
      q->run(500);
    }
  }
  for (const Play* q : {&none, &refused}) {
    CHECK(q->hands.asks.empty());
    for (std::size_t i = 1; i < 4; ++i) CHECK(q->d.told()[i].why == Why::NoSound);
  }
  CHECK(one.hands.asks.size() == 18);
  CHECK(one.d.told()[2].why == Why::NoSound);
}

TEST_CASE("how long each line of a talk stands, by its press and its place in the talk learned, and by no number") {
  Play p({{What::Learn, 2, 0, kUntilNext}, {What::Voice, 3, 0, kUntilNext}, {What::Look, 4, 0, 10'000}});
  using Stood = Director::Stood;
  const auto run = [&](std::uint32_t ms, std::uint32_t line = 0) {
    for (std::uint32_t i = 0; i < ms; i += 10) {
      p.seen.now_us += 10'000;
      p.seen.since_mark_ms += 10;
      p.seen.line = line;
      p.d.heard(p.seen.marks, line, p.seen.now_us);
      if (i % 200 == 0) p.d.look(p.seen);
    }
  };
  p.press();
  run(1000, 90);  // before the talk is to be learned: not told
  run(500);
  p.press();
  run(300);
  run(1500, 100);
  run(2500, 101);
  run(1000);
  p.press();
  run(100);
  run(600, 100);
  run(50);
  run(700, 101);
  run(400, 555);
  run(1000);
  p.press();
  run(500, 100);
  const std::vector<Stood> want = {{2, 1, 1, 0, 1500},  {2, 2, 2, 1500, 2500}, {3, 1, 1, 0, 600},
                                   {3, 2, 2, 650, 700}, {3, 3, 0, 1350, 400}};
  CHECK(std::vector<Stood>(p.d.stood().begin(), p.d.stood().end()) == want);
  // As many as there is room for, and no more.
  Play q({{What::Learn, 1, 0, kUntilNext}});
  q.press();
  for (std::uint32_t i = 0; i < 400; ++i) q.d.heard(1, 10 + i, 1000 * i);
  CHECK(q.d.stood().size() == Director::kStood);
  CHECK(q.d.stood().back().nth == Director::kStood);
}

TEST_CASE("without a talk learned nothing is changed, and a refusal is told by its number") {
  Play p({{What::Voice, 1, 0, kUntilNext}, {What::Row, 2, 0, kUntilNext}});
  p.press();
  p.run(1000);
  CHECK(p.d.told()[0].why == Why::NothingLearned);
  p.hands.refuse = -5;
  p.press();
  p.run(20'000);
  CHECK(p.hands.asks.empty());
  CHECK(p.d.told()[1].why == Why::Refused);
  CHECK(p.d.told()[1].refused == -5);
  p.d.leave();
  for (const What w : {What::Look, What::Row, What::Learn, What::Text, What::Voice, What::Both, What::Hush,
                       What::HushFar, What::HushBoth, What::Mute, What::MuteShort, What::MuteBoth}) {
    CHECK_FALSE(to_string(w).empty());
  }
}

}  // namespace
