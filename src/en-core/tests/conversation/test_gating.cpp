// The gates (NPC §5.2 to §5.4, §5.8; DESIGN §8.7; ARCH §6.8): each clause alone, the target order, the fail-closed
// observer, the refusals' toasts, and no request while gated (C4). All data is invented.
#include <doctest.h>

#include <cmath>
#include <string>

#include "rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

Surroundings safe() {
  Surroundings w;
  w.active = true;
  w.caps_conversation = true;
  return w;
}

}  // namespace

TEST_CASE("safe_context: each clause alone, in order") {
  CHECK_FALSE(safe_context(safe()).has_value());
  auto w = safe();
  w.active = false;
  CHECK(safe_context(w) == Unsafe::NotActive);
  w = safe();
  w.player_dead = true;
  CHECK(safe_context(w) == Unsafe::Player);
  w = safe();
  w.riding = true;
  CHECK(safe_context(w) == Unsafe::Player);
  w = safe();
  w.boss = true;
  CHECK(safe_context(w) == Unsafe::Boss);
  w = safe();
  w.combat = true;
  w.sheltered = true;
  CHECK(safe_context(w) == Unsafe::Combat);  // never waived
  w = safe();
  w.engaged_hostile_m = 24.0f;
  CHECK(safe_context(w) == Unsafe::Hostiles);
  w.engaged_hostile_m = 26.0f;
  CHECK_FALSE(safe_context(w).has_value());
  w = safe();
  w.hostile_m = 12.0f;
  CHECK(safe_context(w) == Unsafe::Hostiles);
  w.hostile_m = 20.0f;
  CHECK_FALSE(safe_context(w).has_value());
  w.caps_combat = false;
  CHECK(safe_context(w) == Unsafe::Hostiles);  // stricter without the combat group
  w.sheltered = true;
  CHECK_FALSE(safe_context(w).has_value());  // sheltered waives the distance checks
  w = safe();
  w.menu = true;
  CHECK(safe_context(w) == Unsafe::Menu);
  w.menu = false;
  w.banner = true;  // O108: a banner fails the opening too
  CHECK(safe_context(w) == Unsafe::Menu);
  w.active = false;
  CHECK(safe_context(w) == Unsafe::NotActive);  // the first that fails
  CHECK(std::string(to_string(Unsafe::Hostiles)) == "hostiles");
}

TEST_CASE("conversable: each clause alone, in order") {
  auto pack = load_content(rig_content());
  REQUIRE(pack.has_value());
  const Persona& keeper = *pack->persona("lantern_keeper");
  proto::Chr c = character(kKeeper, 81100, 2.0f);
  PartnerFacts p;
  p.persona = &keeper;
  p.chr = &c;
  const Surroundings w = safe();
  CHECK_FALSE(conversable(p, w, 100000).has_value());
  c.dead = true;
  CHECK(conversable(p, w, 100000) == NotConversable::Dead);
  c.dead = false;
  p.muted = true;  // the player's `dialogue` allowance, before its stage and its side
  p.hostile = true;
  CHECK(conversable(p, w, 100000) == NotConversable::Muted);
  p.muted = false;
  CHECK(conversable(p, w, 100000) == NotConversable::Hostile);
  p.hostile = false;
  p.attacked_at = 80000;
  CHECK(conversable(p, w, 100000) == NotConversable::RecentlyAttacked);
  CHECK_FALSE(conversable(p, w, 110000).has_value());  // 30 s on
  p.attacked_at.reset();
  auto native = w;
  native.native = native.native_near = true;
  CHECK(conversable(p, native, 100000) == NotConversable::NativeTalk);
  p.summon = true;
  CHECK(conversable(p, w, 100000) == NotConversable::Busy);
  p.summon = false;
  p.holds_boss_bar = true;
  CHECK(conversable(p, w, 100000) == NotConversable::Busy);
  p.holds_boss_bar = false;
  auto blind = w;
  blind.caps_conversation = false;
  CHECK(conversable(p, blind, 100000) == NotConversable::Unavailable);
}

TEST_CASE("conversable: the stage's chat and state") {
  const std::string asleep = std::string(kWrenRecord) + "[[stages]]\nid = \"night\"\nwhen = \"runes_held >= 1\"\nstate = \"asleep\"\n";
  auto pack = load_content(rig_content(asleep));
  REQUIRE(pack.has_value());
  const Persona& wren = *pack->persona("wren");
  proto::Chr c = character(kWren, 4100, 2.0f);
  PartnerFacts p;
  p.persona = &wren;
  p.chr = &c;
  p.stage = 1;
  CHECK(conversable(p, safe(), 0) == NotConversable::Asleep);
  const std::string refusing = std::string(kWrenRecord) + "[[stages]]\nid = \"sulk\"\nwhen = \"runes_held >= 1\"\nchat = \"refuse\"\n";
  auto pack2 = load_content(rig_content(refusing));
  REQUIRE(pack2.has_value());
  p.persona = pack2->persona("wren");
  CHECK(conversable(p, safe(), 0) == NotConversable::Stage);
}

TEST_CASE("conversable: O219, a stage that stands in another region than the Tarnished's") {
  // Wren's base stands at limgrave; "away" stands at caelid; "drift" names no at and inherits it; "met" is at "here".
  const std::string record = std::string(kWrenRecord) +
                             "[[stages]]\nid = \"away\"\nwhen = \"runes_held >= 1\"\nat = \"caelid\"\n"
                             "[[stages]]\nid = \"drift\"\nwhen = \"runes_held >= 2\"\n"
                             "[[stages]]\nid = \"met\"\nwhen = \"runes_held >= 3\"\nat = \"here\"\n"
                             "[[stages]]\nid = \"sulk\"\nwhen = \"runes_held >= 4\"\nat = \"caelid\"\nchat = \"refuse\"\n";
  auto pack = load_content(rig_content(record));
  REQUIRE(pack.has_value());
  const Persona& wren = *pack->persona("wren");
  REQUIRE(wren.stages.size() == 5);
  CHECK(wren.stages[2].at == "caelid");  // inherited
  proto::Chr c = character(kWren, 4100, 2.0f);
  PartnerFacts p;
  p.persona = &wren;
  p.chr = &c;
  auto in = [](const char* region) {
    Surroundings w = safe();
    w.region = region;
    return w;
  };
  // The base at limgrave: talks in limgrave and while the region is unknown, not in caelid.
  p.stage = 0;
  CHECK_FALSE(conversable(p, in("limgrave"), 0).has_value());
  CHECK_FALSE(conversable(p, in(""), 0).has_value());
  CHECK(conversable(p, in("caelid"), 0) == NotConversable::Away);
  // The stage at caelid, and the one that inherits it.
  for (const std::size_t s : {std::size_t{1}, std::size_t{2}}) {
    p.stage = s;
    CHECK_FALSE(conversable(p, in("caelid"), 0).has_value());
    CHECK(conversable(p, in("limgrave"), 0) == NotConversable::Away);
    CHECK_FALSE(conversable(p, in(""), 0).has_value());
  }
  // "here" stands wherever the Tarnished is.
  p.stage = 3;
  CHECK_FALSE(conversable(p, in("caelid"), 0).has_value());
  CHECK_FALSE(conversable(p, in("limgrave"), 0).has_value());
  // A later stage whose condition can't be read yet: where it would have them on this ground and talking, or "here",
  // they may be at it already, and they talk. A stage that would refuse, sleep or stand elsewhere changes nothing.
  p.stage = 0;
  const std::vector<std::size_t> away{1}, met{3}, sulk{4}, both{4, 2}, none{9};
  p.unread = away;
  CHECK_FALSE(conversable(p, in("caelid"), 0).has_value());
  CHECK(conversable(p, in("liurnia"), 0) == NotConversable::Away);
  p.unread = met;
  CHECK_FALSE(conversable(p, in("liurnia"), 0).has_value());
  p.unread = sulk;
  CHECK(conversable(p, in("caelid"), 0) == NotConversable::Away);
  p.unread = both;
  CHECK_FALSE(conversable(p, in("caelid"), 0).has_value());
  p.unread = none;
  CHECK(conversable(p, in("caelid"), 0) == NotConversable::Away);
  Persona sleeper = wren;
  sleeper.stages[1].state = Conscious::Asleep;
  CHECK(wren.may_stand_in("caelid", away));
  CHECK_FALSE(sleeper.may_stand_in("caelid", away));
  p.unread = {};
  // In the open world the region is the nearest site of grace's, which may lie over a border: a stage in a region beside
  // it is not away, one further off is, and an unread stage counts the same way.
  auto near = [&](const char* region, std::vector<std::string> beside) {
    Surroundings w = in(region);
    w.beside = std::move(beside);
    return w;
  };
  p.stage = 0;
  CHECK_FALSE(conversable(p, near("caelid", {"limgrave", "dragonbarrow"}), 0).has_value());
  CHECK(conversable(p, near("dragonbarrow", {"caelid"}), 0) == NotConversable::Away);
  p.unread = away;
  CHECK_FALSE(conversable(p, near("dragonbarrow", {"caelid"}), 0).has_value());
  p.unread = {};
  // A refusing stage refuses as the stage first.
  p.stage = 4;
  CHECK(conversable(p, in("limgrave"), 0) == NotConversable::Stage);
  CHECK(to_string(NotConversable::Away) == std::string_view("away"));
  // An empty `at` is never away (the loader asks the first stage for one, so only code can make it).
  Persona bare = wren;
  for (PersonaStage& st : bare.stages) st.at.clear();
  CHECK_FALSE(bare.away_at(0, "caelid"));
  CHECK_FALSE(bare.away_at(2, "limgrave"));
}

TEST_CASE("the refusals at the talk key give their toasts, or none") {
  SUBCASE("O219: a stage in another region gives the hint line") {
    Rig r;
    r.flags = FlagState{};
    r.flags->region = "caelid";
    r.remove(kKeeper);
    r.add(character(kWren, 4100, 2.0f));
    r.wait(3250);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    CHECK(r.toasted("They have nothing to say to you."));
    CHECK(r.requests.empty());
  }
  SUBCASE("O219: a stage in another region opens where a later one can't be read, and the prompt names no place") {
    const std::string at = "at = \"limgrave\"\n";
    std::string record = kWrenRecord;
    REQUIRE(record.find(at) != std::string::npos);
    record.replace(record.find(at), at.size(), at + "where = \"by the broken cart on the hill\"\n");
    record += "[[stages]]\nid = \"moved\"\nwhen = \"runes_held >= 1\"\nat = \"caelid\"\n";
    for (const char* region : {"limgrave", "caelid"}) {
      CAPTURE(region);
      Rig r(record);
      r.flags = FlagState{};
      r.flags->region = region;
      r.knowledge.emplace().personas.resize(8);
      for (Grounding& g : r.knowledge->personas) g.unread = {1};
      r.remove(kKeeper);
      r.add(character(kWren, 4100, 2.0f));
      r.open_box();
      r.say("Hello.");
      REQUIRE_FALSE(r.requests.empty());
      CHECK(r.stub.prompt.left_its_place == (std::string_view(region) == "caelid"));
    }
  }
  SUBCASE("O219: the same stage in its own region opens") {
    Rig r;
    r.flags = FlagState{};
    r.flags->region = "limgrave";
    r.remove(kKeeper);
    r.add(character(kWren, 4100, 2.0f));
    r.wait(3250);
    r.open();
    CHECK(r.conv.state() != proto::ConvState::Closed);
  }
  SUBCASE("a refusing stage") {
    Rig r(std::string(kWrenRecord) + "[[stages]]\nid = \"sulk\"\nwhen = \"runes_held >= 1\"\nchat = \"refuse\"\n");
    r.facts.runes_held = 5;
    r.remove(kKeeper);
    r.add(character(kWren, 4100, 2.0f));
    r.wait(3250);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    CHECK(r.toasted("(Wren will not speak with you)"));
  }
  SUBCASE("asleep") {
    Rig r(std::string(kWrenRecord) + "[[stages]]\nid = \"night\"\nwhen = \"runes_held >= 1\"\nstate = \"asleep\"\n");
    r.facts.runes_held = 5;
    r.remove(kKeeper);
    r.add(character(kWren, 4100, 2.0f));
    r.wait(3250);
    r.open();
    CHECK(r.toasted("(Wren is asleep.)"));
  }
  SUBCASE("danger near") {
    Rig r;
    proto::Chr wolf = character(kWolf, 9900, 8.0f);
    wolf.team = 6;
    r.add(wolf);
    r.wait(3250);
    CHECK_FALSE(r.last.ui.hint.has_value());  // the key would not open chat: no hint
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    CHECK(r.toasted("Not now: danger is near."));
  }
  SUBCASE("nobody in range: no word, and the box with nobody in it (O255)") {
    Rig r;
    r.keeper(9.0f, 60.0f);
    r.wait(3250);
    r.open();
    CHECK(r.conv.box_open());
    CHECK_FALSE(r.conv.partner().has_value());
    CHECK(r.toasts.empty());
  }
  SUBCASE("struck by the Tarnished within 30 s: no generated speech, and no word") {
    Rig r;
    r.keeper(2.5f).last_hit_by = kPlayer;
    r.wait(3250);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    CHECK(r.toasts.empty());
  }
}

TEST_CASE("the fail-closed observer: the HUD at Default, 3 s free of native talk, 3 s since the persona came near") {
  SUBCASE("the HUD") {
    Rig r;
    r.snap.ui.hud = proto::HudState::ShowAll;
    r.wait(4000);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
  }
  SUBCASE("native talk within the last 3 s") {
    Rig r;
    r.wait(3250);
    r.snap.ui.popup_talk_id = 42;
    r.wait(250);
    r.snap.ui.popup_talk_id.reset();
    r.wait(2500);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    r.wait(750);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Open);
  }
  SUBCASE("the persona came within reach less than 3 s ago") {
    Rig r;
    r.keeper(20.0f);
    r.wait(5000);
    r.keeper(2.0f);
    r.wait(2750);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    r.wait(500);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Open);
  }
}

TEST_CASE("the observer and the game's talk record and offer: free 3 s after the offer returns, or 5 s after the talk") {
  SUBCASE("the talk record naming a speaker is native talk, as Augur's world reads it") {
    Rig r;
    r.wait(3250);
    r.snap.ui.talk_speaker = kKeeper;
    r.wait(250);
    r.snap.ui.talk_speaker.reset();
    r.wait(2750);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    r.wait(500);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Open);
  }
  const auto offer = [](Rig& r, bool on) {
    r.snap.ui.offer_shown = on;
    if (on) {
      r.snap.ui.offer_kind = 3u;
      r.snap.ui.offer_at_hand = kKeeper;
    } else {
      r.snap.ui.offer_kind.reset();
      r.snap.ui.offer_at_hand.reset();
    }
  };
  SUBCASE("where the offer is read, the 3 s start when it comes back, not at the record's rest") {
    Rig r;
    offer(r, true);
    r.wait(3500);
    r.snap.ui.talk_speaker = kKeeper;  // the talk: the offer goes
    offer(r, false);
    r.wait(1000);
    r.snap.ui.talk_speaker.reset();  // the record rests; the NPC's menu, the offer still gone
    r.wait(1750);
    offer(r, true);  // the player may act again
    r.wait(2750);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);  // 4.5 s after the rest, 2.75 s after the return
    r.wait(500);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Open);
  }
  SUBCASE("an offer that stayed up through the talk is no return: the talk counts as over 5 s after it") {
    Rig r;
    offer(r, true);
    r.wait(3500);
    r.snap.ui.talk_speaker = kKeeper;
    r.wait(1000);
    r.snap.ui.talk_speaker.reset();
    r.wait(7750);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    r.wait(500);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Open);
  }
  SUBCASE("an offer that never comes back (no one at hand): over 5 s after the talk, then the 3 s") {
    Rig r;
    offer(r, true);
    r.wait(3500);
    r.snap.ui.talk_speaker = kKeeper;
    offer(r, false);
    r.snap.ui.offer_shown = false;  // still read, nothing on screen
    r.wait(1000);
    r.snap.ui.talk_speaker.reset();
    r.wait(7750);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    r.wait(500);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Open);
  }
  SUBCASE("where the offer is not read, the record's rest starts the 3 s as before") {
    Rig r;
    r.wait(3500);
    r.snap.ui.talk_speaker = kKeeper;
    r.wait(1000);
    r.snap.ui.talk_speaker.reset();
    r.wait(3250);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Open);
  }
}

TEST_CASE("the observer passed: the key waits for the game's own talk alone, told by its record and its subtitle") {
  const auto offer = [](Rig& r, bool on) {
    r.snap.ui.offer_shown = on;
    r.snap.ui.offer_kind = on ? std::optional<std::uint32_t>(3u) : std::nullopt;
    r.snap.ui.offer_at_hand = on ? std::optional<proto::ChrHandle>(kKeeper) : std::nullopt;
  };
  Rig r;
  r.observer = true;
  SUBCASE("no wait for one who has just come near") {
    r.keeper(20.0f);
    r.wait(5000);
    r.keeper(2.0f);
    r.wait(250);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Open);
  }
  SUBCASE("the subtitle that outlasts the record's speaker is the talk still, and one second after it the key is free") {
    r.wait(3250);
    r.snap.ui.talk_speaker = kKeeper;
    r.snap.ui.subtitle = true;
    r.wait(500);
    r.snap.ui.talk_speaker.reset();
    r.wait(4000);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    r.snap.ui.subtitle = false;
    r.wait(750);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    r.wait(500);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Open);
  }
  SUBCASE("a talk that took the offer away is over when the offer is back") {
    offer(r, true);
    r.wait(3250);
    r.snap.ui.talk_speaker = kKeeper;
    offer(r, false);
    r.wait(1000);
    r.snap.ui.talk_speaker.reset();
    r.wait(2500);  // the character's own menu, for all the record knows
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Closed);
    offer(r, true);
    r.wait(1250);
    r.open();
    CHECK(r.conv.state() == proto::ConvState::Open);
  }
  SUBCASE("a line called out with the offer up all through it, or with none at hand, leaves nothing to wait for") {
    for (const bool up : {true, false}) {
      CAPTURE(up);
      Rig q;
      q.observer = true;
      offer(q, up);
      q.wait(3250);
      q.snap.ui.talk_speaker = kKeeper;
      q.wait(1000);
      q.snap.ui.talk_speaker.reset();
      q.wait(1250);
      q.open();
      CHECK(q.conv.state() == proto::ConvState::Open);
    }
  }
}

TEST_CASE("the target order: the game's offer after the lock-on and before the cone, while it is on screen") {
  Rig r;
  r.keeper(4.0f, 40.0f);                       // outside the cone, within 5 m
  r.add(character(kWren, 4100, 7.0f, 10.0f));  // in the cone
  r.wait(3500);
  REQUIRE(r.last.ui.hint.has_value());
  CHECK(r.last.ui.hint->target == kWren);
  r.snap.ui.offer_kind = 3u;
  r.snap.ui.offer_shown = true;
  r.snap.ui.offer_at_hand = kKeeper;  // the game's prompt is at the keeper
  r.wait(750);
  CHECK(r.last.ui.hint->target == kKeeper);
  r.snap.ui.offer_shown = false;  // read, and off screen: the rule stands aside
  r.wait(750);
  CHECK(r.last.ui.hint->target == kWren);
  r.snap.ui.offer_shown.reset();  // its showing not read: the character at hand still counts
  r.wait(750);
  CHECK(r.last.ui.hint->target == kKeeper);
  r.snap.player->locked_on = kWren;  // rule 3 before it
  r.wait(750);
  CHECK(r.last.ui.hint->target == kWren);
  r.snap.player->locked_on.reset();
  r.snap.ui.offer_at_hand = kWolf;  // a character no persona resolves to: no pick of its own
  r.wait(750);
  CHECK(r.last.ui.hint->target == kWren);
}

TEST_CASE("the target order: the lock-on, then the cone, then the nearest; a new best leads 500 ms in the hint") {
  Rig r;
  r.keeper(4.0f, 40.0f);                       // outside the cone, within 5 m
  r.add(character(kWren, 4100, 7.0f, 10.0f));  // in the cone
  r.wait(3500);
  REQUIRE(r.last.ui.hint.has_value());
  CHECK(r.last.ui.hint->target == kWren);  // rule 4 before rule 5
  r.snap.health.of(proto::Group::Camera).state = proto::GroupState::Tripped;  // no cone without the camera
  r.wait(250);
  CHECK(r.last.ui.hint->target == kWren);  // the new best has not led 500 ms yet
  r.wait(500);
  CHECK(r.last.ui.hint->target == kKeeper);
  r.snap.player->locked_on = kWren;  // rule 3
  r.wait(750);
  CHECK(r.last.ui.hint->target == kWren);
  r.open();
  CHECK(r.conv.partner() == "wren");
}

TEST_CASE("the target order: whoever the game has switched off is nobody's target and no foe near") {
  Rig r;
  r.keeper(2.0f);
  r.add(character(kWren, 4100, 7.0f, 10.0f));
  r.snap.chars[0].off = true;
  r.wait(3500);
  REQUIRE(r.last.ui.hint.has_value());
  CHECK(r.last.ui.hint->target == kWren);  // the nearer one is loaded, and not there
  r.snap.chars[1].off = true;
  r.wait(750);
  CHECK_FALSE(r.last.ui.hint.has_value());
  r.snap.chars[0].off = false;
  r.wait(3500);
  REQUIRE(r.last.ui.hint.has_value());
  CHECK(r.last.ui.hint->target == kKeeper);
}

TEST_CASE("C4: no request while gated, and none in a session whose gate never opens") {
  Rig r;
  r.open_box();
  r.speech = false;  // the ladder below L3: the box closes, and a line sends nothing
  r.wait(250);
  CHECK_FALSE(r.conv.box_open());
  r.speech = true;
  r.wait(250);
  r.open();
  REQUIRE(r.conv.box_open());
  r.speech = false;
  r.say("Is anyone there?");  // the step's own check, before the snapshot has closed the box
  CHECK(r.requests.empty());
  CHECK(r.toasted("No answer: no model is ready"));
}

TEST_CASE("danger, as EldenNet claims it to GraceUI: a fight or a blow, never a ride or a hostile that is only near") {
  Rig r;
  r.wait(500);
  CHECK_FALSE(r.conv.danger());
  const auto now_and_after = [&](bool& on) {
    on = true;
    r.wait(250);
    const bool during = r.conv.danger();
    on = false;
    r.wait(250);
    return during && !r.conv.danger();
  };
  CHECK(now_and_after(r.snap.boss.active));
  CHECK(now_and_after(r.snap.player->dead));
  CHECK(now_and_after(r.combat));
  r.snap.player->locked_on = kWren;
  r.wait(250);
  CHECK(r.conv.danger());
  r.snap.player->locked_on.reset();
  r.wait(250);
  CHECK_FALSE(r.conv.danger());
  // Riding, a menu and a hostile at 8 m close the chat box (NPC §5.4); none of them shuts the menu.
  r.snap.player->riding = true;
  proto::Chr wolf = character(kWolf, 9900, 8.0f);
  wolf.team = 6;
  r.add(wolf);
  r.wait(250);
  CHECK_FALSE(r.conv.danger());
  CHECK_FALSE(r.conv.calm());
  // Health lost, from anything: danger for three seconds after the last drop.
  r.snap.player->hp.cur -= 40;
  r.wait(250);
  CHECK(r.conv.danger());
  r.wait(2500);
  CHECK(r.conv.danger());
  r.wait(1000);
  CHECK_FALSE(r.conv.danger());
  // With the AI off or the gate closed it is still claimed; in no world it is not.
  r.combat = true;
  r.speech = false;
  r.dormant = true;
  r.wait(250);
  CHECK(r.conv.danger());
  r.in_world = false;
  r.wait(250);
  CHECK_FALSE(r.conv.danger());
}

TEST_CASE("the cancels: a cut-off, a regeneration and an ending each cancel the live request") {
  Rig r;
  r.open_box();
  r.say("One.");
  r.delta("Yes. And more. ");
  r.say("Two.");  // a cut-off
  REQUIRE(r.cancels.size() == 1);
  CHECK(r.cancels[0] == r.requests[0].id);
  r.delta("BANNED. ");  // a regeneration
  REQUIRE(r.cancels.size() == 2);
  CHECK(r.cancels[1] == r.requests[1].id);
  r.dormant = true;  // an ending, at once
  r.step();
  REQUIRE(r.cancels.size() == 3);
  CHECK(r.cancels[2] == r.requests[2].id);
  for (std::size_t i = 1; i < r.requests.size(); ++i) CHECK(r.requests[i].id == r.requests[i - 1].id + 1);
}
