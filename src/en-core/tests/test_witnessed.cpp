// What a persona has just seen (witnessed.hpp; MEM §1.4; DESIGN §6.4): each kind's line, with and without a name; the
// aged form past 10 s; who gets a line (the frozen audience, by sight, sure enough, never about oneself); one line for
// all the Tarnished's kills; a fall told leaves its fight untold; a great foe's fall and its own kill are one deed;
// heard and seen lines share three slots, the moment's own first. Invented names.
#include <doctest.h>

#include <map>
#include <string>

#include "en/core/heard.hpp"
#include "en/core/witnessed.hpp"
#include "en/prompt/messages.hpp"  // estimate_tokens

using namespace en;
using namespace en::core;

namespace {

using augur::ActorRef;

ActorRef soldier(std::uint64_t h) { return ActorRef{ActorRef::Kind::Card, proto::ChrHandle{h}, 0, 0}; }
ActorRef knight(std::uint64_t h) { return ActorRef{ActorRef::Kind::Card, proto::ChrHandle{h}, 1, 0}; }
ActorRef mute(std::uint64_t h) { return ActorRef{ActorRef::Kind::Mute, proto::ChrHandle{h}, 0, 0}; }
ActorRef persona(std::uint64_t h, std::uint32_t i) { return ActorRef{ActorRef::Kind::Persona, proto::ChrHandle{h}, i, 0}; }

std::string names(const ActorRef& a) {
  switch (a.kind) {
    case ActorRef::Kind::Player:
      return "the Tarnished";
    case ActorRef::Kind::Persona:
      return a.id == 0 ? "Keeper" : "Warden";
    case ActorRef::Kind::Card:
      return a.id == 0 ? "a castle soldier" : "a road knight";
    case ActorRef::Kind::Mute:
      break;
  }
  return {};
}

struct Seen {
  augur::KStore live;
  Deeds deeds;
  std::uint64_t next = 1;

  augur::Event event(augur::EventKind kind, Mono at, std::optional<ActorRef> subject = std::nullopt,
                     std::vector<std::uint32_t> audience = {0}) {
    augur::Event e;
    e.id = augur::EventId{next++, 0};
    e.kind = std::move(kind);
    e.t_mono_ms = at;
    e.subject = subject;
    for (const std::uint32_t p : audience) e.audience.push_back(augur::AudienceEntry{augur::PersonaId{p}});
    return e;
  }
  // As the store keeps a K event: by its key, for ttl_s.
  augur::EventId live_event(augur::Event e, std::uint32_t ttl_s = 120) {
    e.event_class = augur::Class::K;
    e.key = std::make_shared<const std::string>(std::string(augur::kind_name(e.kind)) + ":" + std::to_string(e.id.step));
    const augur::EventId id = e.id;
    live.put(e, 0, e.t_mono_ms, 0, ttl_s);
    e.id = id;
    live.freeze(e);
    return id;
  }
  augur::EventId kill(ActorRef who, Mono at, std::vector<std::uint32_t> audience = {0}) {
    return live_event(event(augur::KilledNear{{}, {}}, at, who, std::move(audience)));
  }
  std::vector<std::string> told(std::uint32_t p, Mono now, bool sees = true) const {
    return just_now_lines({}, seen_lately(augur::PersonaId{p}, now, live, deeds, names, sees));
  }
};

const ActorRef kTarnished = ActorRef::player();

}  // namespace

TEST_CASE("seen_line: each kind's words, by name and without one") {
  Seen s;
  const auto line = [&](augur::EventKind k, std::optional<ActorRef> subject = std::nullopt, std::size_t kills = 1) {
    return seen_line(s.event(std::move(k), 0, subject), names, kills);
  };
  augur::Struck st;
  st.att = kTarnished;
  st.vic = soldier(1);
  CHECK(line(st) == "the Tarnished is trading blows with a castle soldier close by");
  st.vic = mute(1);
  CHECK(line(st) == "the Tarnished is trading blows close by");
  st.att = soldier(1);
  st.vic = kTarnished;
  CHECK(line(st).empty());  // a blow the Tarnished took is told only when it is hard
  st.hard = true;
  CHECK(line(st) == "a castle soldier just dealt the Tarnished a heavy blow");
  st.att = mute(1);
  CHECK(line(st) == "the Tarnished just took a heavy blow");
  st.att = soldier(1);
  st.vic = knight(2);
  CHECK(line(st) == "a castle soldier and a road knight are trading blows close by");
  st.vic = mute(2);
  CHECK(line(st).empty());
  st.att.reset();
  CHECK(line(st).empty());  // no attacker read

  augur::Engaged en;
  en.subject = soldier(1);
  en.opponent = kTarnished;
  CHECK(line(en) == "a castle soldier just attacked the Tarnished nearby");
  en.subject = mute(1);
  CHECK(line(en) == "the Tarnished was just set upon nearby");
  en.subject = soldier(1);
  en.opponent = knight(2);
  CHECK(line(en) == "a castle soldier just attacked a road knight nearby");
  augur::Disengaged dis;
  dis.subject = soldier(1);
  dis.opponent = kTarnished;
  CHECK(line(dis).empty());
  dis.fled = true;
  CHECK(line(dis) == "the Tarnished just broke away from a castle soldier");
  dis.subject = mute(1);
  CHECK(line(dis) == "the Tarnished just broke away from a fight");

  CHECK(line(augur::KilledNear{}, soldier(1)) == "the Tarnished just killed a castle soldier nearby");
  CHECK(line(augur::KilledNear{}, mute(1)) == "the Tarnished just killed a foe nearby");
  CHECK(line(augur::KilledNear{}, soldier(1), 3) == "the Tarnished just killed three nearby, the last a castle soldier");
  CHECK(line(augur::KilledNear{}, mute(1), 2) == "the Tarnished just killed two foes nearby");
  CHECK(line(augur::KilledNear{}, mute(1), 14) == "the Tarnished just killed many foes nearby");
  CHECK(line(augur::CritLanded{soldier(1)}) == "the Tarnished just struck a castle soldier a crushing blow");
  CHECK(line(augur::CritLanded{mute(1)}) == "the Tarnished just struck a crushing blow");
  augur::AllyDied ad;
  ad.victim = soldier(1);
  CHECK(line(ad) == "a castle soldier just fell nearby");
  ad.victim = mute(1);
  CHECK(line(ad).empty());
  augur::FoeKilled fk;
  fk.victim = soldier(1);
  fk.by = knight(2);
  CHECK(line(fk) == "a road knight just killed a castle soldier nearby");
  fk.victim = mute(1);
  CHECK(line(fk) == "a road knight just killed someone nearby");
  fk.by = mute(2);
  CHECK(line(fk).empty());
  augur::MountChanged mc;
  mc.riding = true;
  CHECK(line(mc) == "the Tarnished just rode up on a spectral steed");
  mc.riding = false;
  CHECK(line(mc) == "the Tarnished just stepped down from a spectral steed");
  augur::BossFightEnded be;
  be.outcome = augur::BossOutcome::Victory;
  CHECK(line(be) == "the Tarnished just brought down a great foe nearby");
  be.outcome = augur::BossOutcome::Left;
  CHECK(line(be).empty());
  CHECK(line(augur::LowHp{}).empty());  // block 9's own words of the Tarnished carry it
  // Every line fits a heard line's 25 tokens.
  CHECK(prompt::estimate_tokens(line(augur::KilledNear{}, soldier(1), 3)) <= kHeardLineTokens);
}

TEST_CASE("late_line: a great foe's fall as one told of it later has it; from no other line") {
  CHECK(late_line("the Tarnished just brought down a great foe nearby") ==
        "since you last stood beside them, the Tarnished has brought down a great foe");
  CHECK(late_line("the Tarnished just brought down a great foe nearby, by the name of Old Tusk") ==
        "since you last stood beside them, the Tarnished has brought down a great foe, by the name of Old Tusk");
  CHECK(late_line("the Tarnished just killed a castle soldier nearby").empty());
  CHECK(late_line({}).empty());
}

TEST_CASE("aged_line: a moment ago, and no \"just\"; an aged line stays as it is") {
  const std::string aged = aged_line("the Tarnished just killed a castle soldier nearby");
  CHECK(aged == "a moment ago the Tarnished killed a castle soldier nearby");
  CHECK(aged_line(aged) == aged);
  CHECK(aged_line("the Tarnished was just set upon nearby") == "a moment ago the Tarnished was set upon nearby");
  CHECK(aged_line("the Tarnished is trading blows with a castle soldier close by") ==
        "a moment ago the Tarnished was trading blows with a castle soldier close by");
  CHECK(aged_line("a castle soldier and a road knight are trading blows close by") ==
        "a moment ago a castle soldier and a road knight were trading blows close by");
  CHECK(aged_line("").empty());
}

TEST_CASE("seen_lately: to those that saw it, sure enough, while it lives; never what happened to oneself") {
  Seen s;
  s.kill(soldier(1), 1000, {0, 1});
  CHECK(s.told(0, 2000) == std::vector<std::string>{"the Tarnished just killed a castle soldier nearby"});
  CHECK(s.told(1, 2000).size() == 1);
  CHECK(s.told(2, 2000).empty());  // did not see it
  CHECK(s.told(0, 1000 + kJustNowMs) == s.told(0, 2000));
  CHECK(s.told(0, 1001 + kJustNowMs) ==
        std::vector<std::string>{"a moment ago the Tarnished killed a castle soldier nearby"});
  CHECK(s.told(0, 1000 + 120000).empty());  // the K event's own life
  s.live.forget(augur::PersonaId{0});  // made to forget (MEM §9.5): the other still knows
  s.deeds.forget(augur::PersonaId{0});
  CHECK(s.told(0, 2000).empty());
  CHECK(s.told(1, 2000).size() == 1);
  // By ear alone, or unsure: nothing.
  Seen t;
  augur::Event heard = t.event(augur::MountChanged{true}, 1000);
  heard.audience[0].how = augur::How::Overheard;
  t.live_event(heard);
  augur::Event unsure = t.event(augur::CritLanded{soldier(1)}, 1000);
  unsure.confidence = 0.3f;
  t.live_event(unsure);
  CHECK(t.told(0, 1500).empty());
  // About the persona itself: its own state is not a "just now" line, though another that saw it is told.
  augur::Engaged en;
  en.subject = persona(0x500, 0);
  en.opponent = kTarnished;
  t.live_event(t.event(en, 1100, en.subject, {0, 1}));
  CHECK(t.told(0, 1500).empty());
  CHECK(t.told(1, 1500) == std::vector<std::string>{"Keeper just attacked the Tarnished nearby"});
}

TEST_CASE("seen_lately: the kills are one line, and a fall told leaves its fight untold") {
  Seen s;
  augur::Engaged en;
  en.subject = soldier(1);
  en.opponent = kTarnished;
  s.live_event(s.event(en, 1000, en.subject));
  augur::Struck st;
  st.att = kTarnished;
  st.vic = soldier(1);
  s.live_event(s.event(st, 1500, st.vic));
  CHECK(s.told(0, 1600) == std::vector<std::string>{"the Tarnished is trading blows with a castle soldier, who still stands",
                                                    "a castle soldier just attacked the Tarnished nearby"});
  // It falls: its friends' line and its fight give way to the kill.
  augur::AllyDied ad;
  ad.victim = soldier(1);
  s.live_event(s.event(ad, 2000, ad.victim));
  CHECK(s.told(0, 2100) == std::vector<std::string>{"a castle soldier just fell nearby"});
  s.kill(soldier(1), 2000);
  CHECK(s.told(0, 2100) == std::vector<std::string>{"the Tarnished just killed a castle soldier nearby"});
  s.kill(mute(2), 2500);
  s.kill(knight(3), 3000);
  CHECK(s.told(0, 3100) == std::vector<std::string>{"the Tarnished just killed three nearby, the last a road knight"});
  const auto lines = seen_lately(augur::PersonaId{0}, 3100, s.live, s.deeds, names);
  REQUIRE(lines.size() == 1);
  CHECK(lines[0].events.size() == 3);
}

TEST_CASE("seen_lately: one the Tarnished only struck still stands, beside a death or not (WHY§1633)") {
  using Lines = std::vector<std::string>;
  Seen s;
  augur::Struck st;
  st.att = kTarnished;
  st.vic = knight(3);
  s.live_event(s.event(st, 1000, st.vic));
  const Mono then = 1001 + kJustNowMs;
  CHECK(s.told(0, then) == Lines{"a moment ago the Tarnished was trading blows with a road knight, who still stands"});
  s.kill(soldier(1), 2000);
  CHECK(s.told(0, 2100) == Lines{"the Tarnished just killed a castle soldier nearby",
                                 "the Tarnished is trading blows with a road knight, who still stands"});
  const Lines both = s.told(0, then);
  REQUIRE(both.size() == 2);
  CHECK(both[1] == "a moment ago the Tarnished was trading blows with a road knight, who still stands");
  // Its own death seen too: the blow is not told, as before. One with no name for it keeps the plain words.
  s.kill(knight(3), 2500);
  CHECK(s.told(0, then).size() == 1);
}

TEST_CASE("seen_lately: who fell is one of the living, or of those who live in death, to one who can tell") {
  Seen s;
  const ActorRef guard = soldier(41), rider = knight(42), foe = mute(43);
  const auto told = [&](Mono now, bool tells) {
    return just_now_lines({}, seen_lately(augur::PersonaId{0}, now, s.live, s.deeds, names, true, tells));
  };
  s.kill(guard, 1000);
  s.deeds.fell(guard.handle, Life::InDeath, 1000);
  CHECK(told(1100, true) == std::vector<std::string>{
                                "the Tarnished just killed a castle soldier nearby, one of those who live in death"});
  CHECK(told(1100, false) == std::vector<std::string>{"the Tarnished just killed a castle soldier nearby"});
  CHECK(told(20000, true) ==
        std::vector<std::string>{
            "a moment ago the Tarnished killed a castle soldier nearby, one of those who live in death"});
  SUBCASE("of several, it is said of the last; a type that doesn't say adds nothing") {
    s.kill(rider, 1200);
    CHECK(told(1300, true) ==
          std::vector<std::string>{"the Tarnished just killed two nearby, the last a road knight"});
    s.deeds.fell(rider.handle, Life::Living, 1200);
    CHECK(told(1300, true) ==
          std::vector<std::string>{"the Tarnished just killed two nearby, the last a road knight, one of the living"});
  }
  SUBCASE("of several whose last has no name, nothing is said") {
    s.kill(foe, 1200);
    s.deeds.fell(foe.handle, Life::InDeath, 1200);
    CHECK(told(1300, true) == std::vector<std::string>{"the Tarnished just killed two foes nearby"});
  }
  SUBCASE("a foe with no name, alone") {
    Seen other;
    other.kill(foe, 1200);
    other.deeds.fell(foe.handle, Life::InDeath, 1200);
    CHECK(just_now_lines({}, seen_lately(augur::PersonaId{0}, 1300, other.live, other.deeds, names, true, true)) ==
          std::vector<std::string>{"the Tarnished just killed a foe nearby, one of those who live in death"});
  }
  SUBCASE("kept as long as a deed, and gone with the rest") {
    s.deeds.expire(1000 + kDeedKeptMs - 1);
    CHECK(s.deeds.life_of(guard.handle) == Life::InDeath);
    s.deeds.expire(1000 + kDeedKeptMs);
    CHECK(s.deeds.life_of(guard.handle) == Life::Unsaid);
    s.deeds.fell(guard.handle, Life::Living, 2000);
    s.deeds.clear();
    CHECK(s.deeds.life_of(guard.handle) == Life::Unsaid);
  }
}

TEST_CASE("seen_line: a great foe that fell is told by its name: a character's, else the one its bar showed") {
  Seen s;
  augur::BossFightEnded be;
  be.outcome = augur::BossOutcome::Victory;
  const auto one = [](std::uint32_t id) { return ActorRef{ActorRef::Kind::Persona, proto::ChrHandle{}, id, 0}; };
  REQUIRE(be.bars.try_push_back(augur::BossRef{one(1), 1}));
  REQUIRE(be.bars.try_push_back(augur::BossRef{one(1), 2}));  // its second bar: told once
  const std::string plain = "the Tarnished just brought down a great foe nearby";
  // By what the one who is told of it calls them, before what the game shows.
  CHECK(seen_line(s.event(be, 0), names, 1, "An Invented Name") == plain + ", Warden");
  REQUIRE(be.bars.try_push_back(augur::BossRef{one(0), 3}));
  CHECK(seen_line(s.event(be, 0), names) == plain + ", Warden and Keeper");
  // One with no profile, or a card's: the bar's name, where the game has given it.
  augur::BossFightEnded other;
  other.outcome = augur::BossOutcome::Victory;
  REQUIRE(other.bars.try_push_back(augur::BossRef{soldier(9), 4}));
  CHECK(seen_line(s.event(other, 0), names) == plain);
  CHECK(seen_line(s.event(other, 0), names, 1, "An Invented Name") == plain + ", by the name of An Invented Name");
  // The deed keeps it for the prompts, then in the past.
  const augur::Event won = s.event(other, 5000);
  s.deeds.add(Deed{won, plain, 5000, "An Invented Name"});
  CHECK(s.told(0, 5100) == std::vector<std::string>{plain + ", by the name of An Invented Name"});
  CHECK(s.told(0, 5000 + kJustNowMs + 1) ==
        std::vector<std::string>{"a moment ago the Tarnished brought down a great foe nearby, by the name of An Invented Name"});
  other.outcome = augur::BossOutcome::Left;
  CHECK(seen_line(s.event(other, 0), names, 1, "An Invented Name").empty());
}

TEST_CASE("seen_lately: a great foe's fall is kept as long as a kill, and its own death is the same deed") {
  Seen s;
  augur::BossFightEnded be;
  be.outcome = augur::BossOutcome::Victory;
  REQUIRE(be.bars.try_push_back(augur::BossRef{mute(9), 1}));
  augur::Event won = s.event(be, 5000);
  s.deeds.add(Deed{won, seen_line(won, names), 5000});
  s.kill(mute(9), 4000);
  CHECK(s.told(0, 5100) == std::vector<std::string>{"the Tarnished just brought down a great foe nearby"});
  CHECK(s.told(1, 5100).empty());
  s.kill(soldier(1), 3000);
  CHECK(s.told(0, 5100) == std::vector<std::string>{"the Tarnished just brought down a great foe nearby",
                                                    "the Tarnished just killed a castle soldier nearby"});
  s.deeds.expire(5000 + kDeedKeptMs);
  CHECK(s.deeds.deeds().empty());
  // A deed nobody saw, or with no words, is not kept; the ring is bounded.
  s.deeds.add(Deed{s.event(be, 6000, std::nullopt, {}), "a line", 6000});
  s.deeds.add(Deed{s.event(be, 6000), "", 6000});
  CHECK(s.deeds.deeds().empty());
  for (int i = 0; i < 20; ++i) s.deeds.add(Deed{s.event(be, 6000 + i), "a line", Mono{6000} + i});
  CHECK(s.deeds.deeds().size() == kDeedsMax);
  CHECK(s.deeds.deeds().front().at == 6004);
}

TEST_CASE("seen_lately: one who cannot see is told what is heard, in one line, and never who fought or fell") {
  using Lines = std::vector<std::string>;
  Seen s;
  augur::MountChanged up{true};
  s.live_event(s.event(up, 900));
  CHECK(s.told(0, 950, false).empty());  // nothing to hear in it
  augur::Engaged en;
  en.subject = soldier(1);
  en.opponent = kTarnished;
  s.live_event(s.event(en, 1000, en.subject));
  CHECK(s.told(0, 1100, false) == Lines{"fighting has just broken out nearby"});
  CHECK(s.told(0, 1001 + kJustNowMs, false) == Lines{"a moment ago fighting broke out nearby"});
  augur::Struck st;
  st.att = kTarnished;
  st.vic = soldier(1);
  s.live_event(s.event(st, 1500, st.vic));
  CHECK(s.told(0, 1600, false) == Lines{"there is fighting close by"});
  s.kill(soldier(1), 2000);
  CHECK(s.told(0, 2100, false) == Lines{"there was fighting nearby, and it has stopped"});
  CHECK(s.told(0, 2001 + kJustNowMs, false) == Lines{"a moment ago there was fighting nearby, and it has stopped"});
  const auto lines = seen_lately(augur::PersonaId{0}, 2100, s.live, s.deeds, names, false);
  REQUIRE(lines.size() == 1);
  CHECK(lines[0].events.size() == 1);  // the fight of the one who fell is over
  // Another fights on: that is what is heard, though the fall is newer.
  st.vic = knight(3);
  s.live_event(s.event(st, 1900, st.vic));
  CHECK(s.told(0, 2100, false) == Lines{"there is fighting close by"});
  // By ear alone is enough for one who cannot see.
  Seen t;
  augur::Event far = t.event(augur::KilledNear{{}, {}}, 1000, soldier(1));
  far.audience[0].how = augur::How::Overheard;
  t.live_event(far);
  CHECK(t.told(0, 1100).empty());
  CHECK(t.told(0, 1100, false).size() == 1);
  // An aged line of these stays as it is too.
  const std::string aged = aged_line("there was fighting nearby, and it has stopped");
  CHECK(aged_line(aged) == aged);
}

TEST_CASE("just_now_lines: heard and seen share three, newest first; what the line is about always leads") {
  const auto l = [](std::string text, Mono at, std::uint64_t id) {
    return JustNow{std::move(text), at, 50, {augur::EventId{id, 0}}};
  };
  const std::vector<JustNow> heard = {l("Warden just called out", 4000, 1), l("Smith just called out", 1000, 2)};
  const std::vector<JustNow> seen = {l("a kill", 3000, 3), l("a fight", 2000, 4)};
  CHECK(just_now_lines(heard, seen) == std::vector<std::string>{"Warden just called out", "a kill", "a fight"});
  const augur::EventId smith{2, 0};
  CHECK(just_now_lines(heard, seen, &smith) ==
        std::vector<std::string>{"Smith just called out", "Warden just called out", "a kill"});
  const augur::EventId gone{9, 0};
  CHECK(just_now_lines(heard, seen, &gone) == just_now_lines(heard, seen));
  CHECK(just_now_lines({}, {}).empty());
}
