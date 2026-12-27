// The names the game shows (names.hpp; NPC §2.7): a row's name id and its text asked once, table by table, asked again
// when nothing comes and given up after three; what counts as a name; and in the core, the hint and the chat box's
// header by the game's name while the prompt keeps the record's. Invented names.
#include <doctest.h>

#include <algorithm>
#include <bit>
#include <functional>
#include <limits>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "../snapshots.hpp"
#include "en/core/names.hpp"
#include "en/core/stubs.hpp"
#include "names_rig.hpp"
#include "who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

struct Rig {
  NpcNames names;
  Game game;
  Mono t = 1000;

  explicit Rig(NameTables tables = NameTables{{7, 17}, std::uint8_t{1}}) { names.set_tables(std::move(tables)); }
  void step(int n = 1) {
    for (int i = 0; i < n; ++i) {
      const proto::WorldSnapshot s = game.next;
      game.next = proto::WorldSnapshot{};
      std::vector<proto::GameCommand> out;
      names.step(s, t, out);
      game.take(out);
      t += 100;
    }
  }
};

}  // namespace

TEST_CASE("names: a row's name id, then its text, each asked once") {
  Rig r;
  r.game.rows = {{81100, 1101}, {81200, 1102}, {81300, 1101}};
  r.game.texts = {{7, 1101, "Brine Keeper"}, {17, 1102, "Cinder Monk"}};
  for (const std::uint32_t row : {81100u, 81200u, 81300u, 81100u, 0u}) r.names.want(row);
  CHECK(r.names.of_row(81100).empty());
  r.step(6);
  CHECK(r.names.of_row(81100) == "Brine Keeper");
  CHECK(r.names.of_row(81200) == "Cinder Monk");  // the second table's: the first has none
  CHECK(r.names.of_row(81300) == "Brine Keeper");
  CHECK(r.names.name_id_of(81100) == 1101u);
  CHECK(r.game.asked_rows == 3);
  CHECK(r.game.asked_texts == 3);  // 1101 once, 1102 in each table
  r.step(200);
  CHECK(r.game.asked_rows == 3);
  CHECK(r.game.asked_texts == 3);
  // A bar's own name id needs no row.
  r.game.texts.emplace_back(7, 9001, "The Drowned Reeve");
  r.names.want_id(9001);
  r.step(2);
  CHECK(r.names.of_id(9001) == "The Drowned Reeve");
  CHECK(r.names.of_id(0).empty());
}

TEST_CASE("item names: by kind and number, each asked once, table by table; a weapon's level is no part of it") {
  ItemNames names;
  Game game;
  Mono t = 1000;
  NameTables tables;
  tables.items[0] = {40, 41};
  tables.items[1] = {50};
  names.set_tables(tables);
  using K = proto::ItemKind;
  CHECK(names.readable(K::Goods));
  CHECK_FALSE(names.readable(K::Ash));
  game.texts = {{40, 300, "Tin Whistle"}, {41, 310, "Bent Spoon"}, {50, 300, "Oar"}, {50, 1001000, "Long Oar"},
                {40, 320, "<b>Odd</b>"}};
  const auto step = [&](int n) {
    for (int i = 0; i < n; ++i) {
      const proto::WorldSnapshot s = game.next;
      game.next = proto::WorldSnapshot{};
      std::vector<proto::GameCommand> out;
      names.step(s, t, out);
      game.take(out);
      t += 100;
    }
  };
  for (const std::uint32_t goods : {300u, 310u, 320u, 330u, 300u, 0u}) names.want(K::Goods, goods);
  names.want(K::Weapon, 300);
  names.want(K::Weapon, 1001012);
  names.want(K::Weapon, 1001000);
  names.want(K::Ash, 300);
  CHECK(names.of(K::Goods, 300).empty());
  step(8);
  CHECK(names.of(K::Goods, 300) == "Tin Whistle");
  CHECK(names.of(K::Weapon, 300) == "Oar");  // one number, two kinds
  CHECK(names.of(K::Goods, 310) == "Bent Spoon");
  CHECK(names.of(K::Goods, 320).empty());  // the game's own markup is no name to say
  CHECK(names.of(K::Goods, 330).empty());
  CHECK(names.of(K::Weapon, 1001012) == "Long Oar");
  CHECK(names.of(K::Weapon, 1001000) == "Long Oar");
  CHECK(names.of(K::Ash, 300).empty());
  CHECK(game.asked_texts == 9);  // 300 once; 310, 320 and 330 in both; the two weapons once each
  step(200);
  CHECK(game.asked_texts == 9);
  names.set_tables(NameTables{});
  CHECK(names.of(K::Goods, 300).empty());
}

TEST_CASE("names: no answer is asked for again, three times in all, and a row with no name keeps none") {
  Rig r;
  r.game.off = true;
  r.names.want(81100);
  CHECK(r.names.known(81100) == NpcNames::Known::Waiting);
  r.step(300);  // 30 s
  CHECK(r.game.asked_rows == 3);
  CHECK(r.names.of_row(81100).empty());
  CHECK(r.names.known(81100) == NpcNames::Known::NoAnswer);
  CHECK(r.names.settled(81100));
  // A row the param lacks is answered so, once.
  r.game.off = false;
  r.names.want(81150);
  r.step(100);
  CHECK(r.game.asked_rows == 4);
  CHECK(r.names.known(81150) == NpcNames::Known::Missing);
  // A row that gives no name id, and an id no table names.
  r.game.rows = {{81200, -1}, {81300, 1103}};
  r.names.want(81200);
  r.names.want(81300);
  CHECK_FALSE(r.names.settled(81200));
  r.step(10);
  CHECK(r.names.settled(81200));
  CHECK(r.names.settled(81300));  // every table was asked
  CHECK_FALSE(r.names.settled(81400));  // never wanted
  CHECK(r.names.of_row(81200).empty());
  CHECK_FALSE(r.names.name_id_of(81200).has_value());
  CHECK(r.names.name_id_of(81300) == 1103u);
  CHECK(r.names.of_row(81300).empty());
  CHECK(r.game.asked_texts == 2);
}

TEST_CASE("names: a row wanted for its name id alone has no text asked, until its name is wanted") {
  Rig r;
  r.game.rows = {{81100, 1101}};
  r.game.texts = {{7, 1101, "Brine Keeper"}};
  r.names.want_row(81100);
  r.step(6);
  CHECK(r.names.known(81100) == NpcNames::Known::Read);
  CHECK(r.names.name_id_of(81100) == 1101u);
  CHECK(r.game.asked_texts == 0);
  CHECK_FALSE(r.names.settled(81100));
  r.names.want(81100);
  r.step(3);
  CHECK(r.names.of_row(81100) == "Brine Keeper");
  CHECK(r.game.asked_rows == 1);
}

TEST_CASE("names: a row tells how tall its characters are, where the layout knows the place and the number is a height") {
  const auto bits = [](float m) { return std::int64_t{std::bit_cast<std::uint32_t>(m)}; };
  NameTables tables{{7, 17}, std::uint8_t{1}, std::uint8_t{2}};
  tables.known_heights = {{81100, 725}, {81200, 150}};
  Rig r(tables);
  r.game.rows = {{81100, 1101}, {81200, 0}, {81300, 0}, {81400, 0}, {81500, 0}, {81600, 0}};
  r.game.heights = {{81100, bits(7.25f)}, {81200, bits(1.5f)}, {81300, bits(0.0f)}, {81400, bits(-2.0f)},
                    {81500, bits(std::numeric_limits<float>::quiet_NaN())}, {81600, bits(500.0f)}};
  CHECK_FALSE(r.names.height_of(81100).has_value());  // never asked
  for (const auto& [row, name] : r.game.rows) r.names.want_row(row);
  r.step(4);
  CHECK(r.names.height_of(81100) == 7.25f);
  CHECK(r.names.height_of(81200) == 1.5f);
  for (const std::uint32_t none : {81300u, 81400u, 81500u, 81600u}) {
    CHECK(r.names.known(none) == NpcNames::Known::Read);
    CHECK_FALSE(r.names.height_of(none).has_value());
  }
  REQUIRE(r.names.proof().has_value());
  CHECK(r.names.proof()->holds());
  // One known row that reads otherwise, or that the game no longer has: the place is another, and no height is told.
  for (const auto& wrong : {std::pair{81200u, 160u}, std::pair{81999u, 160u}}) {
    tables.known_heights = {{81100, 725}, wrong};
    Rig moved(tables);
    moved.game.rows = r.game.rows;
    moved.game.heights = r.game.heights;
    for (const auto& [row, name] : r.game.rows) moved.names.want_row(row);
    moved.step(4);
    REQUIRE(moved.names.proof().has_value());
    CHECK(moved.names.proof()->agree == 1);
    CHECK(moved.names.proof()->of == 2);
    CHECK_FALSE(moved.names.height_of(81100).has_value());
    CHECK(moved.names.name_id_of(81100) == 1101u);  // the names have a proof of their own
  }
  // Nothing to check it by: not told, and nobody is asked for it.
  tables.known_heights.clear();
  CHECK_FALSE(Rig(tables).names.heights());
  // A layout that has no place for it: the name alone, as before.
  Rig old;
  old.game.rows = r.game.rows;
  old.game.heights = r.game.heights;
  old.names.want_row(81100);
  old.step(4);
  CHECK(old.names.name_id_of(81100) == 1101u);
  CHECK_FALSE(old.names.height_of(81100).has_value());
}

TEST_CASE("names: a whole roster's rows are read in seconds, those of the people in sight first") {
  Rig r;
  for (std::uint32_t i = 0; i < 600; ++i) {
    r.game.rows.emplace_back(81000 + i, static_cast<std::int64_t>(2000 + i));
    r.names.want_row(81000 + i);
  }
  r.game.texts = {{7, 2599, "Brine Keeper"}};
  r.names.want(81599);  // the last by its number, and the one who stands there
  r.step(2);
  CHECK(r.names.known(81599) == NpcNames::Known::Read);
  CHECK(r.names.known(81598) == NpcNames::Known::Waiting);
  r.step(48);  // 5 s in all, at sixteen an ask
  for (std::uint32_t i = 0; i < 600; ++i) CHECK(r.names.known(81000 + i) == NpcNames::Known::Read);
  CHECK(r.names.of_row(81599) == "Brine Keeper");
  CHECK(r.game.asked_rows == 600);
}

TEST_CASE("names: at most 2,048 rows and 512 items are known at once; past them no new one is asked (ARCH §10.2)") {
  Rig r;
  for (std::uint32_t i = 0; i < NpcNames::kMaxRows + 50; ++i) {
    r.game.rows.emplace_back(1000 + i, 1);
    r.names.want(1000 + i);
  }
  r.game.texts = {{7, 1, "Brine Keeper"}};
  r.step(400);
  CHECK(r.game.asked_rows == NpcNames::kMaxRows);
  CHECK(r.names.of_row(1000) == "Brine Keeper");
  CHECK(r.names.of_row(1000 + NpcNames::kMaxRows).empty());

  NameTables t;
  t.items[static_cast<std::size_t>(proto::ItemKind::Goods)] = {10};
  ItemNames items;
  items.set_tables(t);
  REQUIRE(items.readable(proto::ItemKind::Goods));
  Game game;
  for (std::uint32_t i = 1; i <= ItemNames::kMaxItems + 50; ++i) {
    game.texts.emplace_back(10, i, "Reed Salve");
    items.want(proto::ItemKind::Goods, i);
  }
  Mono now = 1000;
  for (int i = 0; i < 400; ++i, now += 100) {
    const proto::WorldSnapshot s = game.next;
    game.next = proto::WorldSnapshot{};
    std::vector<proto::GameCommand> out;
    items.step(s, now, out);
    game.take(out);
  }
  CHECK(game.asked_texts == ItemNames::kMaxItems);
  CHECK(items.of(proto::ItemKind::Goods, 1) == "Reed Salve");
  CHECK(items.of(proto::ItemKind::Goods, ItemNames::kMaxItems + 1).empty());
}

TEST_CASE("names: with no tables nothing is asked, and new tables forget the old ones' names") {
  Rig none{NameTables{}};
  none.game.rows = {{81100, 1101}};
  none.names.want(81100);
  none.step(5);
  CHECK(none.game.asked_rows == 0);
  Rig r;
  r.game.rows = {{81100, 1101}};
  r.game.texts = {{7, 1101, "Brine Keeper"}, {9, 1101, "Salt Warden"}};
  r.names.want(81100);
  r.step(4);
  REQUIRE(r.names.of_row(81100) == "Brine Keeper");
  r.names.set_tables(NameTables{{9}, std::uint8_t{1}});
  CHECK(r.names.of_row(81100).empty());
  r.step(4);
  CHECK(r.names.of_row(81100) == "Salt Warden");
}

TEST_CASE("names: what counts as a name") {
  CHECK(NpcNames::shows("Brine Keeper"));
  CHECK(NpcNames::shows("\xE7\x8E\x8B"));  // one character of another script
  CHECK(NpcNames::shows(std::string(NpcNames::kMaxChars, 'a')));
  CHECK_FALSE(NpcNames::shows(std::string(NpcNames::kMaxChars + 1, 'a')));
  CHECK_FALSE(NpcNames::shows(""));
  CHECK_FALSE(NpcNames::shows("   "));
  CHECK_FALSE(NpcNames::shows("two\nlines"));
  CHECK_FALSE(NpcNames::shows("<img src='x'>"));
}

TEST_CASE("names: only a name in letters EldenNet's faces have is drawn") {
  CHECK(NpcNames::drawable("Brine Keeper"));
  CHECK(NpcNames::drawable("Gardi\xC3\xA8re d\xE2\x80\x99\xC5\x81\xC3\xB3" "d\xC5\xBA"));  // French and Polish letters
  CHECK_FALSE(NpcNames::drawable("\xD0\xA5\xD1\x80\xD0\xB0\xD0\xBD"));                   // Russian
  CHECK_FALSE(NpcNames::drawable("\xE7\x8E\x8B"));                                          // Chinese
  CHECK_FALSE(NpcNames::drawable("\xD8\xAD\xD8\xA7\xD8\xB1\xD8\xB3"));                   // Arabic
  CHECK_FALSE(NpcNames::drawable("Brine \xE7\x8E\x8B"));                                    // one letter is enough
  CHECK_FALSE(NpcNames::drawable("\xE2\x80\xAE" "Brine"));  // a mark that turns the text round
}

TEST_CASE("names: a list's search has what else somebody may be looked for by, and never what is on screen (O278)") {
  stubs::StubSpeech speech;
  Core core(speech.parts());
  REQUIRE(core.load_content(pilot_content(), Realm::Eval).empty());
  const auto others = [&](std::string_view id, std::string_view shown) {
    const auto i = core.directory().find(id);
    REQUIRE(i.has_value());
    return core.other_names(*i, shown);
  };
  const auto listed = [&](std::string_view id) {
    const auto i = core.directory().find(id);
    REQUIRE(i.has_value());
    return core.directory().persona(*i).display_name_fallback;
  };
  using Words = std::vector<std::string>;
  // Another name told later on.
  CHECK(others("ranni", "Renna") == Words{"Ranni"});
  CHECK(others("ranni", "Ranni") == Words{"Renna"});  // once told, the first one still finds her
  CHECK(others("rya", "Rya") == Words{"Zorayas"});
  // Listed by how they look until the game has named them: the id's words.
  CHECK(others("devin", listed("devin")) == Words{"devin"});
  CHECK(others("radahn", listed("radahn")) == Words{"radahn"});
  CHECK(others("fire_giant", listed("fire_giant")) == Words{"fire giant"});
  // The game's own name on screen, and nothing twice.
  CHECK(others("radahn", "Starscourge Radahn") == Words{listed("radahn")});
  CHECK(others("melina", "Melina").empty());
  CHECK(core.other_names(core.directory().size(), "").empty());
  // Whoever is on the list is found by the name of their file.
  for (std::size_t i = 0; i < core.directory().size(); ++i) {
    const Persona& p = core.directory().persona(i);
    std::string id = p.id;
    std::replace(id.begin(), id.end(), '_', ' ');
    std::string all = p.display_name_fallback;
    for (const std::string& n : core.other_names(i, p.display_name_fallback)) all += "\n" + n;
    std::transform(all.begin(), all.end(), all.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
    CAPTURE(p.id);
    CHECK(all.find(id) != std::string::npos);
  }
}

TEST_CASE("names: on screen the game's own name, in the prompt the record's") {
  stubs::StubSpeech speech;
  Core core(speech.parts());
  REQUIRE(core.load_content(content_with_overrides(), Realm::Eval).empty());
  const auto keeper = core.directory().index().resolve([] {
    proto::Chr c;
    c.param = 81100;
    return c;
  }());
  REQUIRE(keeper.has_value());
  const std::string ours = core.directory().persona(keeper->persona).display_name_fallback;
  REQUIRE(ours != "Brine Keeper");
  Game game;
  game.rows = {{81100, 1101}};
  game.texts = {{7, 1101, "Brine Keeper"}};
  Mono t = 0;
  std::vector<proto::LlmRequest> requests;
  std::vector<std::string> hints;
  Outputs last;
  std::function<void(proto::WorldSnapshot&)> dress;  // a case's own touch on each snapshot
  const auto feed = [&](CoreInput in) {
    last = core.step(std::move(in), t);
    game.take(last.game);
    for (const proto::LlmRequest& r : last.requests) requests.push_back(r);
    if (last.ui.hint && (hints.empty() || hints.back() != last.ui.hint->name)) hints.push_back(last.ui.hint->name);
  };
  const auto snaps = [&](int n) {
    for (int i = 0; i < n; ++i) {
      t += 250;
      proto::WorldSnapshot s = test::world(t);
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      s.ui.hud = proto::HudState::Default;
      s.ui.subtitles_on = true;
      proto::Chr k;
      k.handle = proto::ChrHandle{0x500};
      k.param = 81100;
      k.team = kFriendly;
      k.pos = {2, 0, 0};
      k.dist_m = 2;
      k.hp = proto::Meter{100, 100};
      k.on_screen = true;
      k.kind = 5;
      (void)s.chars.try_push_back(k);
      if (dress) dress(s);
      s.new_text = game.next.new_text;
      s.new_params = game.next.new_params;
      game.next = proto::WorldSnapshot{};
      feed(test::in(s));
    }
  };
  SUBCASE("the layout knows the tables") {
    core.set_name_tables(NameTables{{7}, std::uint8_t{1}});
    feed(test::in(test::data_ready()));
    feed(CoreInput{proto::NetHealth{true}});
    feed(test::in(test::playthrough_ready()));
    snaps(30);
    REQUIRE_FALSE(hints.empty());
    CHECK(hints.back() == "Brine Keeper");
    CHECK(core.shown_name(keeper->persona) == "Brine Keeper");
    feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{}}});
    CHECK(last.ui.chat.partner == "Brine Keeper");
    feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"What do you keep here?"}}});
    REQUIRE_FALSE(requests.empty());
    for (const proto::LlmRequest& r : requests) {
      const auto* chat = std::get_if<proto::ChatRequest>(&r.body);
      REQUIRE(chat != nullptr);
      for (const proto::Message& m : chat->messages) CHECK(m.joined().find("Brine Keeper") == std::string::npos);
    }
    CHECK(game.asked_rows == 1 + core.directory().index().checks().size());  // the identity pack's check asks its own
    CHECK(game.asked_texts == 1);
  }
  SUBCASE("the prompt says how the Tarnished looks, by the names of the gear") {
    dress = [](proto::WorldSnapshot& s) {
      s.player->body = proto::BodyType::B;
      s.player->hp = proto::Meter{240, 400};
      s.player->gear.right_weapon = 9000125;  // its level is no part of the name's number
      s.player->gear.chest = 510100;
      s.clock = proto::Clock{18, 30};
      proto::Chr mute = s.chars[0];
      mute.handle = proto::ChrHandle{0x501};
      mute.param = 1;
      mute.pos = {4, 0, 0};
      (void)s.chars.try_push_back(mute);
    };
    game.texts.push_back({11, 9000100, "Reed-cutter"});
    game.texts.push_back({12, 510100, "Ferryman's Coat (Altered)"});
    NameTables tables{{7}, std::uint8_t{1}};
    tables.items[static_cast<std::size_t>(proto::ItemKind::Weapon)] = {11};
    tables.items[static_cast<std::size_t>(proto::ItemKind::Armour)] = {12};
    core.set_name_tables(tables);
    feed(test::in(test::data_ready()));
    feed(CoreInput{proto::NetHealth{true}});
    feed(test::in(test::playthrough_ready()));
    snaps(30);
    feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{}}});
    feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"What do you keep here?"}}});
    REQUIRE_FALSE(requests.empty());
    const Scene& scene = speech.prompt.scene;
    CHECK(scene.tarnished == "she, in Ferryman's Coat, carrying Reed-cutter, bloodied");
    CHECK(scene.time_word == "at dusk");
    CHECK(scene.nearby.empty());  // a mute has no name to give
  }
  SUBCASE("in a script EldenNet has no letters for, the record's own stands") {
    game.texts = {{7, 1101, "\xD8\xAD\xD8\xA7\xD8\xB1\xD8\xB3"}};
    core.set_name_tables(NameTables{{7}, std::uint8_t{1}});
    feed(test::in(test::data_ready()));
    feed(CoreInput{proto::NetHealth{true}});
    feed(test::in(test::playthrough_ready()));
    snaps(30);
    CHECK(hints == std::vector<std::string>{ours});
    CHECK(game.asked_texts == 1);
    feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{}}});
    CHECK(last.ui.chat.partner == ours);
  }
  SUBCASE("it doesn't") {
    feed(test::in(test::data_ready()));
    feed(CoreInput{proto::NetHealth{true}});
    feed(test::in(test::playthrough_ready()));
    snaps(30);
    REQUIRE_FALSE(hints.empty());
    CHECK(hints == std::vector<std::string>{ours});
    CHECK(game.asked_rows == 0);
  }
}
