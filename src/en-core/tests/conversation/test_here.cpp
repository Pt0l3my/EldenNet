// Block 9's eyes (here.hpp; NPC §7.2, §7.3): the hour's words, the wounds' bands, the Tarnished as seen, the others
// near counted and named, and through the core, who is near enough and on the same floor. Invented pieces of gear.
#include <doctest.h>

#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "../identity/who_rig.hpp"
#include "../snapshots.hpp"
#include "../test_files.hpp"
#include "en/core/core.hpp"
#include "en/core/here.hpp"
#include "en/core/stubs.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

using Lines = std::vector<std::string>;

NearOne one(const char* name, float at, bool card = false) {
  NearOne n;
  n.name = name;
  n.card = card;
  n.dist_m = at;
  return n;
}
NearOne dead(NearOne n) {
  n.dead = true;
  return n;
}
NearOne fighting(NearOne n) {
  n.fights = true;
  return n;
}
NearOne foe(NearOne n) {
  n.foe = true;
  return n;
}

}  // namespace

TEST_CASE("here: the hour in words, and the wounds by their bands") {
  CHECK(time_word({4, 59}) == "at night");
  CHECK(time_word({5, 0}) == "at dawn");
  CHECK(time_word({8, 0}) == "by day");
  CHECK(time_word({17, 0}) == "at dusk");
  CHECK(time_word({20, 0}) == "at night");
  CHECK(wound_word({300, 400}) == "unhurt");
  CHECK(wound_word({299, 400}) == "bloodied");
  CHECK(wound_word({199, 400}) == "badly hurt");
  CHECK(wound_word({99, 400}) == "barely standing");
  CHECK(wound_word({0, 0}) == "unhurt");      // not read
  CHECK(wound_word({500, 400}) == "unhurt");  // over the full, as under a blessing
}

TEST_CASE("here: a piece's name without what stands in brackets at its end") {
  CHECK(spoken_piece("Ferryman's Coat (Altered)") == "Ferryman's Coat");
  CHECK(spoken_piece("Ferryman's Coat") == "Ferryman's Coat");
  CHECK(spoken_piece("(Altered)") == "(Altered)");
  CHECK(spoken_piece("Coat (of a kind) worn") == "Coat (of a kind) worn");
  CHECK(spoken_piece(")") == ")");
  CHECK(spoken_piece("").empty());
}

TEST_CASE("here: the Tarnished as one who stands there sees them") {
  TarnishedLook t;
  t.hp = {400, 400};
  CHECK(tarnished_look(t).empty());  // unhurt, and nothing else known: nothing to say
  t.body = proto::BodyType::A;
  CHECK(tarnished_look(t) == "he, unhurt");
  t.body = proto::BodyType::B;
  t.worn = "Ferryman's Coat (Altered)";
  t.held = "Reed-cutter";
  t.hp = {120, 400};
  CHECK(tarnished_look(t) == "she, in Ferryman's Coat, carrying Reed-cutter, badly hurt");
  t.body = proto::BodyType::Unknown;  // the player's own bio says how anyone sees them
  CHECK(tarnished_look(t) == "in Ferryman's Coat, carrying Reed-cutter, badly hurt");
  t.worn = {};
  t.held = {};
  CHECK(tarnished_look(t) == "badly hurt");
  t.hp = {};
  CHECK(tarnished_look(t).empty());
  t.body = proto::BodyType::B;
  t.worn = "Ferryman's Coat";
  t.hp = {120, 400};
  t.seen = false;  // told by the voice alone
  CHECK(tarnished_look(t) == "she");
}

TEST_CASE("here: what was otherwise at the last meeting is said where both names are known") {
  TarnishedLook t;
  t.worn = "Ferryman's Coat";
  t.held = "Reed-cutter";
  CHECK(look_before(t, "Ferryman's Coat (Altered)", "Reed-cutter").empty());  // the same, let out at the seams
  CHECK(look_before(t, "Weir Mail", "Reed-cutter") == "in other armour");
  CHECK(look_before(t, "Ferryman's Coat", "Eel Spear") == "carrying another weapon");
  CHECK(look_before(t, "Weir Mail", "Eel Spear") == "in other armour, carrying another weapon");
  CHECK(look_before(t, {}, {}).empty());  // none worn then, or its name not read
  t.held = {};
  CHECK(look_before(t, "Weir Mail", "Eel Spear") == "in other armour");
  t.seen = false;  // told by the voice alone
  CHECK(look_before(t, "Weir Mail", "Eel Spear").empty());
}

TEST_CASE("here: the weapon carried is the right hand's, else the left's") {
  proto::Gear g;
  CHECK(weapon_shown(g) == 0);
  g.left_weapon = 30000000;
  CHECK(weapon_shown(g) == 30000000);
  g.right_weapon = 9000000;
  CHECK(weapon_shown(g) == 9000000);
}

TEST_CASE("here: the others near, the nearest first, a card's counted, the dead after the living, four at most") {
  CHECK(near_words({}).empty());
  CHECK(near_words({one("", 1, true)}).empty());  // no name to give
  CHECK(near_words({one("Mire", 3), one("Castle soldier", 2, true)}) == Lines{"a castle soldier", "Mire"});
  CHECK(near_words({one("Castle soldier", 5, true), one("Mire", 3), one("Castle soldier", 2, true)}) ==
        Lines{"two castle soldiers", "Mire"});
  const NearOne watch = one("Ragged watchman", 5, true);
  CHECK(near_words({watch, watch, watch}) ==
        Lines{"three ragged watchmen"});
  CHECK(near_words({dead(one("Castle soldier", 1, true)), fighting(one("Castle soldier", 2, true)),
                    one("Castle soldier", 3, true), dead(one("Mire", 4))}) ==
        Lines{"a castle soldier, fighting the Tarnished", "a castle soldier", "a castle soldier, dead", "Mire, dead"});
  const NearOne soldier = foe(one("Castle soldier", 1, true));
  CHECK(near_words({soldier, soldier, foe(fighting(one("Mire", 3)))}) ==
        Lines{"two castle soldiers, hostile to the Tarnished", "Mire, fighting the Tarnished"});
  NearOne wolf = one("Lone wolf", 2, true);
  wolf.spirit = true;
  CHECK(near_words({wolf}) == Lines{"a lone wolf, a summoned spirit"});
  CHECK(near_words({wolf, wolf}) == Lines{"two lone wolves, summoned spirits"});
  CHECK(near_words({one("Mire", 1), one("Mire", 2)}) == Lines{"Mire", "Mire"});  // persons are never counted together
  std::vector<NearOne> crowd;
  for (int i = 0; i < 8; ++i) crowd.push_back(one("Castle soldier", static_cast<float>(i), true));
  for (const char* n : {"Mire", "Brannoc", "Oda", "Wren"}) crowd.push_back(one(n, 9));
  CHECK(near_words(crowd) == Lines{"many castle soldiers", "Mire", "Brannoc", "Oda"});
}

TEST_CASE("here: one who is no persona and no card is named by the words for the kind, or not at all") {
  const auto kind = [](const char* brief, bool spirit = false) {
    NearOne n = one("", 2);
    n.spirit = spirit;
    name_kind(n, brief);
    return n;
  };
  CHECK(near_words({kind("a troll")}) == Lines{"a troll"});
  CHECK(near_words({kind("a travelling merchant"), kind("a travelling merchant")}) == Lines{"two travelling merchants"});
  CHECK(near_words({kind("an old hound")}) == Lines{"an old hound"});
  CHECK(near_words({foe(kind("a troll")), dead(kind("a troll"))}) ==
        Lines{"a troll, hostile to the Tarnished", "a troll, dead"});
  CHECK(near_words({kind("the keeper's mule"), kind("the keeper's mule")}) ==
        Lines{"the keeper's mule", "the keeper's mule"});  // no article: a name, never counted
  CHECK(near_words({kind("")}).empty());
  CHECK(near_words({kind("", true)}) == Lines{"a summoned spirit"});
  CHECK(near_words({kind("", true), kind("", true)}) == Lines{"two summoned spirits"});
  CHECK(near_words({kind("a troll", true)}) == Lines{"a troll, a summoned spirit"});
}

TEST_CASE("here: through the core, whoever stands within ten metres on the same floor is near") {
  stubs::StubSpeech speech;
  Core core(speech.parts());
  REQUIRE(core.load_content(verified_godrick(), Realm::Eval).empty());
  Mono t = 0;
  Outputs last;
  const auto feed = [&](CoreInput in) { last = core.step(std::move(in), t); };
  std::vector<proto::Chr> others;
  const auto soldier = [&](std::uint64_t handle, float x, float y, bool fell = false) {
    proto::Chr c = npc(handle, 43110010, kFriendly);
    c.pos = {x, y, 0};
    c.dist_m = x;
    c.hp = proto::Meter{fell ? 0u : 100u, 100};
    c.dead = fell;
    c.on_screen = true;
    others.push_back(c);
  };
  const auto snaps = [&](int n) {
    for (int i = 0; i < n; ++i) {
      t += 250;
      proto::WorldSnapshot s = test::world(t);
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      s.ui.hud = proto::HudState::Default;
      s.ui.subtitles_on = true;
      s.clock = proto::Clock{9, 0};
      proto::Chr keeper = npc(0x500, 81100, kFriendly);
      keeper.pos = {2, 0, 0};
      keeper.dist_m = 2;
      keeper.hp = proto::Meter{100, 100};
      keeper.on_screen = true;
      (void)s.chars.try_push_back(keeper);
      for (const proto::Chr& c : others) (void)s.chars.try_push_back(c);
      feed(test::in(s));
    }
  };
  soldier(0x601, 5, 0);
  soldier(0x602, 6, 1);
  soldier(0x603, 4, 8);         // a floor above
  soldier(0x604, 30, 0);        // far off
  soldier(0x605, 7, 0, true);  // fallen before the talk
  const auto kind = [&](std::uint64_t handle, std::uint32_t param, std::uint32_t model, float x) {
    proto::Chr c = npc(handle, param, kFriendly, model);
    c.pos = {x, 0, 0};
    c.dist_m = x;
    c.hp = proto::Meter{100, 100};
    c.on_screen = true;
    others.push_back(c);
  };
  kind(0x606, 46000100, 4600, 8);   // speech.toml's words for the kind
  kind(0x607, 990000000, 4300, 3);  // nobody EldenNet knows: never in a prompt
  feed(test::in(test::data_ready()));
  feed(CoreInput{proto::NetHealth{true}});
  feed(test::in(test::playthrough_ready()));
  snaps(30);
  feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{}}});
  REQUIRE(last.ui.chat.view == proto::BoxView::Open);
  feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"What do you keep here?"}}});
  REQUIRE_FALSE(last.requests.empty());
  const Scene& s = speech.prompt.scene;
  CHECK(s.time_word == "by day");
  CHECK(s.nearby == Lines{"two castle soldiers", "a troll", "a castle soldier, dead"});
}

TEST_CASE("here: the mount is told while the game draws it, for it stays loaded near when it is sent away") {
  const auto told = [](bool drawn_now) {
    stubs::StubSpeech speech;
    Core core(speech.parts());
    REQUIRE(core.load_content(verified_godrick(), Realm::Eval).empty());
    Mono t = 0;
    Outputs last;
    const auto feed = [&](CoreInput in) { last = core.step(std::move(in), t); };
    const auto snaps = [&](int n, bool drawn) {
      for (int i = 0; i < n; ++i) {
        t += 250;
        proto::WorldSnapshot s = test::world(t);
        s.player->handle = proto::ChrHandle{1};
        s.player->hp = proto::Meter{400, 400};
        s.ui.hud = proto::HudState::Default;
        s.ui.subtitles_on = true;
        proto::Chr keeper = npc(0x500, 81100, kFriendly);
        keeper.pos = {2, 0, 0};
        keeper.dist_m = 2;
        keeper.hp = proto::Meter{100, 100};
        keeper.on_screen = true;
        proto::Chr horse = npc(0x700, 80000000, kFriendly, kMountModel);
        horse.pos = {4, 0, 0};
        horse.dist_m = 4;
        horse.hp = proto::Meter{100, 100};
        horse.on_screen = drawn;
        (void)s.chars.try_push_back(keeper);
        (void)s.chars.try_push_back(horse);
        feed(test::in(s));
      }
    };
    feed(test::in(test::data_ready()));
    feed(CoreInput{proto::NetHealth{true}});
    feed(test::in(test::playthrough_ready()));
    snaps(30, true);
    snaps(2, drawn_now);
    feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{}}});
    REQUIRE(last.ui.chat.view == proto::BoxView::Open);
    feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"What do you keep here?"}}});
    REQUIRE_FALSE(last.requests.empty());
    return speech.prompt.scene.nearby;
  };
  CHECK(told(true) == Lines{"a ghostly horse"});
  CHECK(told(false).empty());
}

TEST_CASE("here: a character is named only by one who knows the name, and seen by anyone else") {
  // The Lantern-Keeper talks, with Kalé four metres off: what the prompt calls Kalé.
  const auto called = [](std::string_view of_keeper, std::string_view of_kale) {
    std::vector<ContentFile> files = test::pilot_content();
    const auto write = [&](std::string_view path, std::string_view more) {
      for (ContentFile& f : files) {
        // What the shipped file sees in him is not this test's.
        if (const std::size_t own = f.path == path ? f.text.find("\nseen_as = ") : std::string::npos; own != std::string::npos) {
          f.text.erase(own, f.text.find('\n', own + 1) - own);
        }
        const std::size_t at = f.path == path ? f.text.find("schema = 1\n") : std::string::npos;
        if (at != std::string::npos) f.text.insert(at, more);
      }
    };
    write("personas/lantern_keeper.toml", of_keeper);
    write("personas/kale.toml", of_kale);
    stubs::StubSpeech speech;
    Core core(speech.parts());
    REQUIRE(core.load_content(files, Realm::Eval).empty());
    Mono t = 0;
    Outputs last;
    const auto feed = [&](CoreInput in) { last = core.step(std::move(in), t); };
    feed(test::in(test::data_ready()));
    feed(CoreInput{proto::NetHealth{true}});
    feed(test::in(test::playthrough_ready()));
    for (int i = 0; i < 30; ++i) {
      t += 250;
      proto::WorldSnapshot s = test::world(t);
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      s.ui.hud = proto::HudState::Default;
      s.ui.subtitles_on = true;
      for (const auto& [handle, param, x] : {std::tuple{0x500u, 81100u, 2.0f}, std::tuple{0x600u, 81200u, 6.0f}}) {
        proto::Chr c = npc(handle, param, kFriendly);
        c.pos = {x, 0, 0};
        c.dist_m = x;
        c.hp = proto::Meter{100, 100};
        c.on_screen = true;
        (void)s.chars.try_push_back(c);
      }
      feed(test::in(s));
    }
    feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{}}});
    REQUIRE(last.ui.chat.view == proto::BoxView::Open);
    feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Who is that over there?"}}});
    REQUIRE_FALSE(last.requests.empty());
    return speech.prompt.scene.nearby;
  };
  const std::string_view seen = "seen_as = \"a merchant beside a small fire\"\n";
  CHECK(called("", "") == Lines{"Kalé"});  // nothing written yet: the name, as before
  CHECK(called("", seen) == Lines{"a merchant beside a small fire"});
  CHECK(called("calls = [{ who = \"kale\", name = \"the peddler\" }]\n", seen) == Lines{"the peddler"});
}
