// The pacing core on a simulated clock (schedule.hpp; NPC §9.4, DESIGN §9.4, §16.3's "Unit: scheduler"): each rule
// alone (the gap, the group gap, the window, the cooldown keys, the merge, the class order, the one pending request
// per class, expiry, the epoch, the reservation rule), then NPC §9.11's busy fight as pacing sees it, both cases.
#include <doctest.h>

#include <optional>
#include <string>
#include <vector>

#include "en/core/schedule.hpp"

using namespace en;
using namespace en::core;

namespace {

// Play time and mono time run together here, from 0.
PaceClock at(double seconds) {
  const auto ms = static_cast<std::int64_t>(seconds * 1000.0 + 0.5);
  return PaceClock{static_cast<Mono>(ms), ms};
}

std::uint64_t g_id = 1;

PaceRequest req(LineClass cls, std::uint8_t prio, double t, double expiry_s, std::string key, double cooldown_s,
                std::uint64_t group, std::uint64_t speaker) {
  PaceRequest r;
  r.id = g_id++;
  r.cls = cls;
  r.priority = prio;
  r.event_mono = at(t).mono;
  r.deadline = at(t + expiry_s).mono;
  r.key = std::move(key);
  r.cooldown_ms = static_cast<PlayMs>(cooldown_s * 1000.0);
  r.group = group;
  r.speaker = speaker;
  return r;
}

PaceRequest combat(double t, std::string key, std::uint64_t group, std::uint64_t speaker, double expiry_s = 2.5,
                   std::uint8_t prio = 4, double cooldown_s = 20) {
  return req(LineClass::Combat, prio, t, expiry_s, std::move(key), cooldown_s, group, speaker);
}

const Pacer::Holds kAll = [](const PaceRequest&) { return true; };

// Steps the pacer every 100 ms from `from` to `to` (both included), answering what it admitted with the time.
std::vector<std::pair<double, std::uint64_t>> run(Pacer& p, double from, double to) {
  std::vector<std::pair<double, std::uint64_t>> out;
  for (int i = 0; from + 0.1 * i <= to + 1e-9; ++i) {
    const double t = from + 0.1 * i;
    if (const auto r = p.step(at(t), kAll)) out.emplace_back(t, r->speaker);
  }
  return out;
}

}  // namespace

TEST_CASE("pacer: the gap holds a line back, and one request waits for it within its expiry") {
  Pacer p;
  p.add(combat(0.0, "engaged|s:1", 1, 1));
  REQUIRE(p.step(at(0.0), kAll));
  p.add(combat(1.0, "engaged|s:2", 2, 2, 3.0));
  CHECK_FALSE(p.step(at(1.0), kAll));  // 1.0 s after a line: the gap is 2.5 s
  CHECK(p.waiting() == 1);
  const auto got = run(p, 1.1, 4.0);
  REQUIRE(got.size() == 1);
  CHECK(got[0].first == doctest::Approx(2.5));
  // A request whose expiry comes before the gap opens never lands.
  p.add(combat(3.0, "engaged|s:3", 3, 3, 1.0));
  CHECK(run(p, 3.0, 6.0).empty());
  CHECK(p.waiting() == 0);
}

TEST_CASE("pacer: the group gap holds a fighting group's next Combat line, not another group's") {
  Pacer p;
  p.add(combat(0.0, "engaged|q:1", 1, 11));
  REQUIRE(p.step(at(0.0), kAll));
  p.add(combat(3.0, "struck_hard|s:12", 1, 12));
  p.add(combat(3.0, "struck_hard|s:21", 2, 21));
  const auto got = run(p, 3.0, 6.0);
  REQUIRE(got.size() == 1);
  CHECK(got[0].second == 21);  // group 1 waits to 8.0, past the request's expiry (5.5)
  // An Ambient line takes the gap but no group gap.
  Pacer q;
  q.add(combat(0.0, "engaged|q:1", 1, 11));
  REQUIRE(q.step(at(0.0), kAll));
  q.add(req(LineClass::Ambient, 7, 3.0, 4.0, "idle|s:11", 90, 1, 11));
  CHECK(q.step(at(3.0), kAll));
}

TEST_CASE("pacer: the window caps each class, and a slot frees as its line ages out") {
  Pacer p;
  std::uint64_t s = 100;
  for (int i = 0; i < 6; ++i) {
    p.add(combat(i * 3.0, "k" + std::to_string(i), s, s));
    REQUIRE(p.step(at(i * 3.0), kAll));
    ++s;
  }
  CHECK(p.in_window(LineClass::Combat, at(15.0).play) == 6);
  p.add(combat(30.0, "k6", s, s, 3.0));
  CHECK(run(p, 30.0, 33.0).empty());  // fight_max: 6 in the window since 0.0
  p.add(combat(59.0, "k7", s + 1, s + 1, 3.0));
  const auto got = run(p, 59.0, 62.0);
  REQUIRE(got.size() == 1);
  CHECK(got[0].first == doctest::Approx(60.0));  // the line at 0.0 ages out at 60.0
  // The Ambient window has its own cap (idle_max 2), and 0 turns a class off.
  Pacing pc;
  pc.idle_max = 0;
  Pacer off;
  off.set(pc);
  off.add(req(LineClass::Ambient, 7, 0.0, 4.0, "idle|s:1", 90, 0, 1));
  CHECK(run(off, 0.0, 4.0).empty());
}

TEST_CASE("pacer: a cooldown key holds its type for its scope, and the generic keys clear on rest, death and loading") {
  Pacer p;
  p.add(combat(0.0, "engaged|q:1", 1, 11, 2.5, 4, 20));
  REQUIRE(p.step(at(0.0), kAll));
  CHECK(p.cooling("engaged|q:1", at(19.9).play));
  CHECK_FALSE(p.cooling("engaged|q:1", at(20.0).play));
  p.add(combat(10.0, "engaged|q:1", 3, 13));
  CHECK(run(p, 10.0, 12.5).empty());
  p.add(combat(12.0, "engaged|q:2", 2, 21));
  CHECK(run(p, 12.0, 12.0).size() == 1);
  PaceRequest persona = combat(20.0, "stage_talk|p:kale/stage:howl", 0, 99, 8.0, 1, 300);
  persona.cls = LineClass::Autonomous;
  persona.generic_key = false;
  p.add(persona);
  REQUIRE(p.step(at(20.0), kAll));
  p.clear_generic();
  CHECK_FALSE(p.cooling("engaged|q:2", at(21.0).play));
  CHECK(p.cooling("stage_talk|p:kale/stage:howl", at(21.0).play));  // a persona key is kept
}

TEST_CASE("pacer: another playthrough starts afresh, though its play time is the less by hours") {
  Pacer p;
  for (int i = 0; i < 6; ++i) {
    const auto n = static_cast<std::uint64_t>(i) + 1;
    p.add(combat(36000.0 + i * 3.0, "k" + std::to_string(i), n, n));
    REQUIRE(p.step(at(36000.0 + i * 3.0), kAll));
  }
  p.add(combat(10.0, "k1", 2, 9));
  CHECK(run(p, 10.0, 12.0).empty());  // the gap, the group's, the key and the window: all hours ahead
  p.restart();
  p.add(combat(13.0, "k1", 2, 9));
  CHECK(run(p, 13.0, 13.0).size() == 1);
  CHECK(p.in_window(LineClass::Combat, at(13.0).play) == 1);
}

TEST_CASE("pacer: player_fell skips both gaps and the cap, and is still recorded") {
  Pacer p;
  for (int i = 0; i < 6; ++i) {
    p.add(
        combat(i * 2.5, "k" + std::to_string(i), 1 + static_cast<std::uint64_t>(i), 1 + static_cast<std::uint64_t>(i)));
    REQUIRE(p.step(at(i * 2.5), kAll));
  }
  PaceRequest gloat = combat(13.0, "player_fell", 1, 1, 1.2, 1, 0);
  gloat.exempt = true;
  p.add(gloat);
  REQUIRE(p.step(at(13.0), kAll));  // 0.5 s after a line, the window full, group 1's gap running
  CHECK(p.in_window(LineClass::Combat, at(13.0).play) == 7);
  p.add(combat(13.5, "k9", 9, 9, 3.0));
  const auto got = run(p, 13.5, 16.5);
  CHECK(got.empty());  // the window holds 7 now
}

TEST_CASE("pacer: the merge keeps one per group and speaker, the highest priority, then the newest, then the first") {
  Pacer p;
  PaceRequest a = combat(0.0, "a", 1, 11);
  a.order = 0;
  PaceRequest b = combat(0.0, "b", 1, 12);
  b.order = 1;
  PaceRequest c = combat(0.0, "c", 1, 13, 2.5, 3);  // priority 3 beats 4
  c.order = 2;
  p.add(a);
  p.add(b);
  p.add(c);
  auto got = p.step(at(0.0), kAll);
  REQUIRE(got);
  CHECK(got->speaker == 13);
  CHECK(p.waiting() == 0);  // the group's others are merged away
  Pacer q;
  PaceRequest older = combat(0.0, "x", 1, 11, 3.0);
  PaceRequest newer = combat(0.4, "y", 1, 12, 3.0);
  q.add(older);
  q.add(newer);
  got = q.step(at(0.5), kAll);
  REQUIRE(got);
  CHECK(got->speaker == 12);
  Pacer r;
  PaceRequest first = combat(0.0, "x", 1, 11);
  first.order = 0;
  PaceRequest second = combat(0.0, "y", 1, 12);
  second.order = 5;
  r.add(second);
  r.add(first);
  got = r.step(at(0.0), kAll);
  REQUIRE(got);
  CHECK(got->speaker == 11);
  // One per speaker, across groups too.
  Pacer s;
  s.add(combat(0.0, "x", 1, 11, 2.5, 3));
  s.add(combat(0.0, "y", 2, 11, 2.5, 4));
  REQUIRE(s.step(at(0.0), kAll));
  CHECK(s.waiting() == 0);
}

TEST_CASE("pacer: the highest class first, and one request waits per class") {
  Pacer p;
  p.add(req(LineClass::Autonomous, 2, 0.0, 8.0, "greet_player|s:5", 600, 0, 5));
  p.add(req(LineClass::Ambient, 7, 0.0, 4.0, "idle|s:6", 90, 0, 6));
  p.add(combat(0.0, "engaged|q:1", 1, 7));
  p.add(combat(0.0, "struck_hard|s:8", 2, 8));
  auto got = p.step(at(0.0), kAll);
  REQUIRE(got);
  CHECK(got->cls == LineClass::Combat);
  CHECK(p.waiting() == 3);  // the other Combat request, the Ambient and the Autonomous one
  got = p.step(at(2.5), kAll);
  REQUIRE(got);
  CHECK(got->cls == LineClass::Ambient);  // the Combat one expired at 2.5 (struck_hard's 2.5 s, from 0.0)
  got = p.step(at(5.0), kAll);
  REQUIRE(got);
  CHECK(got->cls == LineClass::Autonomous);
}

TEST_CASE("pacer: expiry, the gates and the input epoch drop requests") {
  Pacer p;
  p.add(combat(0.0, "a", 1, 1, 1.2));
  CHECK_FALSE(p.step(at(1.2), kAll));  // at its deadline it is gone
  p.add(combat(2.0, "b", 2, 2));
  CHECK_FALSE(p.step(at(2.0), [](const PaceRequest&) { return false; }));
  CHECK(p.waiting() == 0);
  PaceRequest c = combat(3.0, "c", 3, 3);
  p.add(c);
  p.set_epoch(1);  // a box opened
  CHECK(p.waiting() == 0);
  PaceRequest d = combat(3.0, "d", 4, 4);
  d.epoch = 1;
  p.add(d);
  CHECK(p.step(at(3.0), kAll));
}

TEST_CASE("pacer: the reservation rule: sent only when admissible, a slot and the key held, the gap again at display") {
  Pacing pc;
  pc.talk_max = 2;
  Pacer p;
  p.set(pc);
  PaceRequest live = req(LineClass::Autonomous, 2, 0.0, 30.0, "greet_player|s:5", 600, 0, 5);
  const auto rid = p.reserve(live, at(0.0));
  REQUIRE(rid);
  CHECK(p.in_window(LineClass::Autonomous, at(0.0).play) == 1);
  PaceRequest again = live;
  again.id = g_id++;
  CHECK_FALSE(p.reserve(again, at(0.5)));  // the key is held while the call is in flight
  // A combat line shows meanwhile; the live line is ready 1 s after it: the gap refuses it at display.
  p.add(combat(1.0, "engaged|q:1", 1, 11));
  REQUIRE(p.step(at(1.0), kAll));
  CHECK_FALSE(p.shown(*rid, at(2.0)));
  CHECK_FALSE(p.reserved(*rid));
  CHECK(p.in_window(LineClass::Autonomous, at(2.0).play) == 1);  // its slot stays, aging from 0.0
  CHECK_FALSE(p.cooling("greet_player|s:5", at(2.0).play));      // and the key is free again
  // A second reservation shows: its entry takes the display time and its cooldown starts then.
  PaceRequest next = req(LineClass::Autonomous, 2, 4.0, 30.0, "greet_player|s:5", 600, 0, 5);
  const auto r2 = p.reserve(next, at(4.0));
  REQUIRE(r2);
  CHECK_FALSE(p.reserve(req(LineClass::Autonomous, 7, 4.0, 8.0, "autonomy|s:6", 120, 0, 6), at(4.0)));  // talk_max 2
  REQUIRE(p.shown(*r2, at(6.0)));
  CHECK(p.cooling("greet_player|s:5", at(605.9).play));
  CHECK_FALSE(p.cooling("greet_player|s:5", at(606.0).play));
  CHECK(p.in_window(LineClass::Autonomous, at(59.9).play) == 2);
  CHECK(p.in_window(LineClass::Autonomous, at(60.0).play) == 1);  // 0.0's slot aged out; 6.0's stays
  CHECK(p.in_window(LineClass::Autonomous, at(66.0).play) == 0);
  // Autonomy's cooldown is its period: recorded at send, kept when it ends with no line.
  PaceRequest tick = req(LineClass::Autonomous, 7, 70.0, 8.0, "autonomy|s:6", 120, 0, 6);
  const auto r3 = p.reserve(tick, at(70.0), true);
  REQUIRE(r3);
  p.ended(*r3);
  CHECK(p.cooling("autonomy|s:6", at(189.9).play));
}

// NPC §9.11's busy fight, as the pacer sees it: the Tarnished and Blaidd (one group, the Tarnished's side) against a
// squad of three soldiers (group S) and two militia (group M). Defaults: gap 2.5, group gap 8, window 60 holding 6.
TEST_CASE("pacer: NPC 9.11's busy fight, line for line, both cases") {
  enum : std::uint64_t { kS = 1, kM = 2, kT = 3 };
  enum : std::uint64_t { S1 = 11, S2 = 12, S3 = 13, M1 = 21, M2 = 22, Blaidd = 31 };
  for (const bool blaidd_held : {false, true}) {
    CAPTURE(blaidd_held);
    Pacer p;
    std::vector<std::pair<double, std::uint64_t>> lines;
    const auto event = [&](std::vector<PaceRequest> rs) {
      std::uint32_t order = 0;
      for (PaceRequest& r : rs) {
        r.order = order++;
        if (blaidd_held && r.speaker == Blaidd) continue;  // his detector unverified: the gate holds his lines
        p.add(std::move(r));
      }
    };
    const auto until = [&](double from, double to) {
      for (auto& l : run(p, from, to)) lines.push_back(l);
    };
    event({combat(0.0, "engaged|q:1", kS, S1), combat(0.0, "engaged|q:1", kS, S2), combat(0.0, "engaged|q:1", kS, S3)});
    until(0.0, 0.4);
    event({combat(0.5, "engaged|q:2", kM, M1), combat(0.5, "engaged|s:31", kT, Blaidd)});
    until(0.5, 2.9);
    event({combat(3.0, "struck_hard|s:12", kS, S2, 2.0, 3)});
    until(3.0, 5.9);
    event({combat(6.0, "struck_hard|s:31", kT, Blaidd, 2.0, 3)});
    until(6.0, 8.9);
    event({combat(9.0, "ally_fell|q:1", kS, S2, 3.0, 2), combat(9.0, "foe_fell|s:31", kT, Blaidd, 3.0, 2)});
    until(9.0, 13.9);
    event({combat(14.0, "low_hp|s:21", kM, M1, 3.0, 3, 60)});
    until(14.0, 20.9);
    event({combat(21.0, "engaged|q:1", kS, S3)});
    until(21.0, 29.9);
    event({combat(30.0, "ally_fell|q:2", kM, M2, 3.0, 2)});
    until(30.0, 40.0);
    std::vector<std::pair<double, std::uint64_t>> want = {{0.0, S1}, {2.5, M1},  {6.0, Blaidd},
                                                          {9.0, S2}, {14.0, M1}, {21.0, S3}};
    if (blaidd_held) want = {{0.0, S1}, {2.5, M1}, {9.0, S2}, {14.0, M1}, {21.0, S3}, {30.0, M2}};
    REQUIRE(lines.size() == want.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
      CAPTURE(i);
      CHECK(lines[i].first == doctest::Approx(want[i].first));
      CHECK(lines[i].second == want[i].second);
    }
    for (std::size_t i = 1; i < lines.size(); ++i) CHECK(lines[i].first - lines[i - 1].first >= 2.5 - 1e-9);
  }
}

TEST_CASE("pacer: a refusal names its rule and when that rule lets go by itself") {
  Pacer p;
  Pacing pace;
  pace.gap_s = 6;
  pace.group_gap_s = 12;
  pace.fight_max = 2;
  p.set(pace);
  const auto ask = [](std::string key, std::uint64_t group, std::uint64_t speaker) {
    return combat(0, std::move(key), group, speaker, 1000);
  };
  CHECK(p.why(ask("struck|a", 1, 1), at(0)) == PaceWhy{});
  PaceRequest first = ask("struck|a", 1, 1);
  p.add(first);
  REQUIRE(p.step(at(0), kAll));
  // The key first, then the gap, then the group's gap, then the window.
  CHECK(p.why(ask("struck|a", 1, 1), at(1)) == PaceWhy{PaceHold::Cooldown, 20'000});
  CHECK(p.why(ask("struck|b", 2, 2), at(1)) == PaceWhy{PaceHold::Gap, 6'000});
  CHECK(p.why(ask("struck|b", 1, 2), at(7)) == PaceWhy{PaceHold::GroupGap, 12'000});
  CHECK(p.why(ask("struck|b", 2, 2), at(7)) == PaceWhy{});
  p.add(ask("struck|b", 2, 2));
  REQUIRE(p.step(at(7), kAll));
  CHECK(p.why(ask("struck|c", 3, 3), at(14)) == PaceWhy{PaceHold::Window, 60'000});  // the first line's slot frees
  CHECK(p.why(ask("struck|c", 3, 3), at(60)) == PaceWhy{});
  // A call out holds its key and a slot, for as long as it takes: no time is known.
  Pacer q;
  q.set(pace);
  const PaceRequest own = ask("greet|p", 0, 9);
  REQUIRE(q.reserve(own, at(0)));
  CHECK(q.why(ask("greet|p", 0, 9), at(1)) == PaceWhy{PaceHold::Asked, 0});
  // admissible() and why() are one answer.
  for (double t = 0; t < 70; t += 0.5) {
    const PaceRequest r = ask("struck|a", 1, 1);
    CHECK(p.admissible(r, at(t)) == (p.why(r, at(t)).hold == PaceHold::None));
  }
  CHECK(std::string(to_string(PaceHold::GroupGap)) == "group_gap");
}

TEST_CASE("pacer: a step says which waiting requests it let go, and why") {
  using Why = Pacer::Gone::Why;
  Pacer p;
  Pacing pace;
  pace.gap_s = 6;
  p.set(pace);
  p.add(combat(0, "", 1, 1));
  const PaceRequest beaten = combat(0, "", 1, 2);  // its group's second
  p.add(beaten);
  REQUIRE(p.step(at(0), kAll));
  REQUIRE(p.gone().size() == 1);
  CHECK(p.gone()[0].id == beaten.id);
  CHECK(p.gone()[0].why == Why::Beaten);
  const PaceRequest late = combat(1, "", 2, 3);
  p.add(late);
  CHECK_FALSE(p.step(at(1), kAll));
  CHECK(p.gone().empty());  // it waits
  CHECK_FALSE(p.step(at(4), kAll));
  REQUIRE(p.gone().size() == 1);
  CHECK(p.gone()[0].id == late.id);
  CHECK(p.gone()[0].why == Why::Late);
  CHECK(p.gone()[0].pace == PaceWhy{PaceHold::Gap, 6'000});  // what kept it waiting
  p.add(combat(4, "", 2, 3));
  CHECK_FALSE(p.step(at(4), [](const PaceRequest&) { return false; }));
  REQUIRE(p.gone().size() == 1);
  CHECK(p.gone()[0].why == Why::Held);
  CHECK_FALSE(p.step(at(5), kAll));
  CHECK(p.gone().empty());  // each told once
}
