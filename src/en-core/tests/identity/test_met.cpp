// Whom the Tarnished has met (met.hpp; S15.1.c): someone who can be talked to, by a name of their own and after two
// seconds in reach; a great foe as its bar shows; never a nameless one, a foe, the dead or the mount. Invented rows.
#include <bit>
#include <doctest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "../snapshots.hpp"
#include "en/core/met.hpp"
#include "en/core/profile.hpp"
#include "en/core/stubs.hpp"
#include "names_rig.hpp"
#include "who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::uint32_t kReed = 70100, kSoldier = 70200, kGiant = 70300;
constexpr std::int32_t kGiantBar = 905123;

proto::Chr someone(std::uint64_t handle, std::uint32_t param, float dist) {
  proto::Chr c;
  c.handle = proto::ChrHandle{handle};
  c.param = param;
  c.team = kFriendly;
  c.kind = 5;
  c.pos = {dist, 0, 0};
  c.dist_m = dist;
  c.hp = proto::Meter{100, 100};
  c.on_screen = true;
  return c;
}

struct World {
  stubs::StubSpeech speech;
  Core core{speech.parts()};
  Game game;
  Mono t = 0;
  std::vector<proto::Chr> chars;
  std::vector<proto::BossBar> bars;

  explicit World(bool tables = true) {
    REQUIRE(core.load_content(content_with_overrides(), Realm::Eval).empty());
    game.rows = {{81100, 1101}, {kReed, 1201}, {kSoldier, 0}, {kGiant, 1301}};
    game.texts = {{7, 1101, "Brine Keeper"}, {7, 1201, "Reed Cutter"}, {7, 1301, "Hollow Giant"},
                  {7, static_cast<std::uint32_t>(kGiantBar), "Giant of the Fen"}};
    if (tables) core.set_name_tables(NameTables{{7}, std::uint8_t{1}});
    feed(test::in(test::data_ready()));
    feed(CoreInput{proto::NetHealth{true}});
    feed(test::in(test::playthrough_ready()));
  }
  void feed(CoreInput in) { game.take(core.step(std::move(in), t).game); }
  void snaps(int n) {
    for (int i = 0; i < n; ++i) {
      t += 250;
      proto::WorldSnapshot s = test::world(t);
      s.ui.hud = proto::HudState::Default;
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      for (const proto::Chr& c : chars) (void)s.chars.try_push_back(c);
      for (const proto::BossBar& b : bars) (void)s.boss.bars.try_push_back(b);
      s.boss.active = !bars.empty();
      s.new_text = game.next.new_text;
      s.new_params = game.next.new_params;
      game.next = proto::WorldSnapshot{};
      feed(test::in(s));
    }
  }
  std::vector<std::string> names() const {
    std::vector<std::string> out;
    for (const MetPerson& m : core.met()) out.push_back(m.name);
    return out;
  }
};

using Names = std::vector<std::string>;

}  // namespace

TEST_CASE("met: someone who can be talked to, by the game's name, after two seconds in reach") {
  World w;
  w.snaps(4);  // in the world, and no one near
  w.chars = {someone(0x700, kReed, 12)};
  w.snaps(20);
  CHECK(w.names().empty());  // out of reach
  w.chars = {someone(0x700, kReed, 5)};
  w.snaps(6);  // 1.5 s
  CHECK(w.names().empty());
  w.chars.clear();
  w.snaps(1);  // gone for a moment: the stay begins again
  w.chars = {someone(0x700, kReed, 5)};
  w.snaps(6);
  CHECK(w.names().empty());
  w.snaps(4);
  REQUIRE(w.names() == Names{"Reed Cutter"});
  const MetPerson reed = w.core.met()[0];
  CHECK(reed.seen.param == kReed);
  CHECK(reed.seen.name_id == 1201);
  CHECK(reed.seen.bar == 0);
  CHECK_FALSE(reed.seen.foe);
  CHECK_FALSE(reed.persona.has_value());  // no profile of ours binds them
  w.snaps(20);
  CHECK(w.core.met() == std::vector<MetPerson>{reed});  // once, by the first time
}

TEST_CASE("met: a persona of ours is met too, and named as theirs") {
  World w;
  w.chars = {someone(0x500, 81100, 2)};
  w.snaps(16);
  REQUIRE(w.names() == Names{"Brine Keeper"});
  CHECK(w.core.met()[0].persona.has_value());
}

TEST_CASE("met: never a soldier, a foe, the dead or the mount") {
  World w;
  proto::Chr foe = someone(0x701, kReed, 3);
  foe.team = 6;
  proto::Chr dead = someone(0x702, kReed, 3);
  dead.dead = true;
  proto::Chr mount = someone(0x703, kReed, 3);
  mount.model = kMountModel;
  w.chars = {someone(0x700, kSoldier, 3), foe, dead, mount};
  w.snaps(30);
  CHECK(w.names().empty());
}

TEST_CASE("met: a great foe as its bar shows, named by the bar") {
  World w;
  proto::Chr giant = someone(0x710, kGiant, 25);
  giant.team = 6;
  w.chars = {giant};
  w.snaps(16);
  CHECK(w.names().empty());  // seen, and not yet named to the Tarnished
  w.bars = {proto::BossBar{giant.handle, kGiantBar, 0}};
  w.snaps(4);
  REQUIRE(w.names() == Names{"Giant of the Fen"});
  const proto::SightingRow row = w.core.met()[0].seen;
  CHECK(row.param == kGiant);
  CHECK(row.name_id == 1301);
  CHECK(row.bar == static_cast<std::uint32_t>(kGiantBar));
  CHECK(row.foe);
}

TEST_CASE("met: with no name tables a bar is kept by its numbers, and no one is listed") {
  World w(false);
  proto::Chr giant = someone(0x710, kGiant, 25);
  giant.team = 6;
  w.chars = {giant, someone(0x700, kReed, 3)};
  w.bars = {proto::BossBar{giant.handle, kGiantBar, 0}};
  w.snaps(16);
  CHECK(w.names().empty());
  CHECK(w.game.asked_rows == 0);
}

TEST_CASE("met: a character of the player's own speaks for whom it was written, by the game's name") {
  World w;
  w.chars = {someone(0x700, kReed, 3)};
  w.snaps(20);
  REQUIRE(w.names() == Names{"Reed Cutter"});
  const proto::SightingRow seen = w.core.met()[0].seen;
  std::vector<ContentFile> files = content_with_overrides();
  files.push_back(ContentFile{layer_path(own_id({seen.param, seen.name_id, seen.entity, seen.bar}), LayerOf::Own),
                              "schema = 1\nid = \"p70100\"\nseen = [{ param = 70100, name_id = 1201 }]\n"
                              "identity = \"You cut reeds by the lake.\"\n",
                              ContentOrigin::Override});
  REQUIRE(w.core.load_content(files, Realm::Eval).empty());
  const std::size_t own = w.core.directory().find("p70100").value();
  w.snaps(6);
  CHECK(w.core.shown_name(own) == "Reed Cutter");
  CHECK(w.core.met()[0].persona == own);  // no longer one without a profile
  CHECK(w.core.other_names(own, "Reed Cutter") == std::vector<std::string>{});  // the id is no name of theirs (O278)
  w.chars.clear();
  w.snaps(4);
  CHECK(w.core.shown_name(own) == "Reed Cutter");  // out of sight, and still by whom it was written for
}

TEST_CASE("met: a line sent beside somebody who is mute comes back saying they have nothing to say (rule (e), O255)") {
  // The box with nobody in it, a line sent in it, and what comes back with the line.
  const auto say = [](World& w) {
    w.t += 100;
    (void)w.core.step(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}}, w.t);
    CHECK_FALSE(w.core.conversation().partner().has_value());
    const Outputs out = w.core.step(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Good evening."}}}, w.t);
    CHECK(out.ui.chat.returned_text == "Good evening.");
    const std::string note = out.ui.chat.returned_note;
    (void)w.core.step(CoreInput{proto::UiEvent{proto::UiEvent::Close{}}}, w.t);
    return note;
  };
  constexpr const char* kMute = "They have nothing to say to you.";
  constexpr const char* kNobody = "No one is near enough to hear you.";
  World w;
  w.chars = {someone(0x700, kReed, 3)};
  w.snaps(30);  // past the gate's five seconds and the talk's rest
  REQUIRE(w.names() == Names{"Reed Cutter"});
  CHECK(say(w) == kMute);
  w.chars = {someone(0x701, kSoldier, 3)};  // no name of its own in the game: as with no one there
  w.snaps(20);
  CHECK(say(w) == kNobody);
  w.chars = {someone(0x700, kReed, 30)};  // out of reach
  w.snaps(20);
  CHECK(say(w) == kNobody);
}

TEST_CASE("heights: the game's table holds for a body of its own, and not for the people of the common one") {
  const auto bits = [](float m) { return std::int64_t{std::bit_cast<std::uint32_t>(m)}; };
  World w;
  NameTables tables{{7}, std::uint8_t{1}, std::uint8_t{2}};
  tables.known_heights = {{81100, 190}};
  w.core.set_name_tables(tables);
  w.game.heights = {{81100, bits(1.9f)}, {kReed, bits(2.1f)}, {kGiant, bits(7.25f)}};
  proto::Chr reed = someone(0x700, kReed, 5), giant = someone(0x701, kGiant, 9);
  reed.model = 0, giant.model = 7030;
  w.chars = {reed, giant};
  w.snaps(12);
  CHECK(w.core.names().height_of(kReed) == 2.1f);  // what the table says of one built like the Tarnished
  CHECK_FALSE(w.core.height_of(reed).has_value());
  CHECK(w.core.height_of(giant) == 7.25f);
}
