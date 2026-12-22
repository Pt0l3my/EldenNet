// The names the game shows (names.hpp; NPC §2.7): a row's name id and its text asked once, table by table, asked again
// when nothing comes and given up after three; what counts as a name; and in the core, the hint and the chat box's
// header by the game's name while the prompt keeps the record's. Invented names.
#include <doctest.h>

#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "../snapshots.hpp"
#include "en/core/names.hpp"
#include "en/core/stubs.hpp"
#include "who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

using Params = proto::GameCommand::ResolveParams;
using Texts = proto::GameCommand::ResolveText;

// The game's side: what each command asks for, answered on the next snapshot.
struct Game {
  std::vector<std::pair<std::uint32_t, std::int64_t>> rows;                       // row id, its name id
  std::vector<std::tuple<std::uint16_t, std::uint32_t, std::string>> texts;  // table, id, text
  bool off = false;  // the params group: no row is answered
  std::size_t asked_rows = 0, asked_texts = 0;
  proto::WorldSnapshot next;

  void take(const std::vector<proto::GameCommand>& cmds) {
    for (const proto::GameCommand& c : cmds) {
      if (const auto* p = std::get_if<Params>(&c.payload)) {
        CHECK(p->param == proto::ParamKind::NpcParam);
        for (const std::uint32_t id : p->ids) {
          ++asked_rows;
          if (off) continue;
          proto::ParamRowInfo r;
          r.id = id;  // a row the param lacks is answered with no fields (the backend's)
          for (const auto& [row, name_id] : rows) {
            if (row != id) continue;
            (void)r.fields.try_push_back(proto::ParamField{0, 77});
            (void)r.fields.try_push_back(proto::ParamField{1, name_id});
          }
          (void)next.new_params.try_push_back(r);
        }
      } else if (const auto* t = std::get_if<Texts>(&c.payload)) {
        for (const std::uint32_t id : t->ids) {
          ++asked_texts;
          proto::TextEntry e;
          e.fmg = t->fmg;
          e.id = id;
          for (const auto& [table, tid, text] : texts) {
            if (table == t->fmg && tid == id) e.text = proto::FixedString<256>::from(text);
          }
          (void)next.new_text.try_push_back(e);
        }
      }
    }
  }
};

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

TEST_CASE("names: no answer is asked for again, three times in all, and a row with no name keeps none") {
  Rig r;
  r.game.off = true;
  r.names.want(81100);
  CHECK(r.names.known(81100) == NpcNames::Known::Waiting);
  r.step(300);  // 30 s
  CHECK(r.game.asked_rows == 3);
  CHECK(r.names.of_row(81100).empty());
  CHECK(r.names.known(81100) == NpcNames::Known::NoAnswer);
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
  r.step(10);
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
  r.names.want(81100);
  r.step(3);
  CHECK(r.names.of_row(81100) == "Brine Keeper");
  CHECK(r.game.asked_rows == 1);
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
