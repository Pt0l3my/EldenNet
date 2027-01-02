// A merchant's goods as they are now, and a thing's words (O285; ErBackend::ask_wares, wares.cpp), on invented tables: the
// rows between two numbers, with what the flags say of each; things that stand in no shop; a kind that EldenNet doesn't know; a table that fails its
// proof; a shop of more rows than are told; and the channel.
#include <doctest.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "fake_world.hpp"
#include "rig_gal.hpp"

using namespace en;
using namespace en::gal;
using namespace en::gal::test;
using proto::Group;
using proto::GroupState;
using proto::ItemKind;
using proto::WaresAsk;
using proto::WaresTold;
using Got = WaresTold::Got;
using What = WaresTold::What;
using Seen = ErBackend::WaresSeen;

namespace {

template <class T>
void put(std::vector<std::byte>& row, std::size_t at, T value) {
  std::memcpy(row.data() + at, &value, sizeof(T));
}

struct Good {
  std::uint32_t id = 0;
  std::int32_t thing = 0, price = 0;
  std::uint32_t stock = 0, offer = 0;
  std::int16_t amount = -1;
  std::uint8_t kind = 3;
  std::uint16_t set = 1;
  std::int32_t icon = -1;
};

// Nine rows. Two whistles, one always there and one for a flag; a spoon of which three are had; an oar with its level's
// digits; a thing with its own picture; a kind nobody knows; and a neighbour's rows before and after.
const std::vector<Good> kGoods = {
    {.id = 90, .thing = 300, .price = 1},
    {.id = 100, .thing = 300, .price = 50, .set = 5},
    {.id = 101, .thing = 300, .price = 60, .offer = 1234'001},
    {.id = 102, .thing = 310, .price = 70, .stock = 1234'008, .amount = 3},
    {.id = 104, .thing = 1001003, .price = 900, .amount = 1, .kind = 0},
    {.id = 105, .thing = 300, .price = 5, .offer = 777'003, .icon = 77},
    {.id = 106, .thing = 5, .price = 8, .kind = 9},
    {.id = 107, .thing = 999, .price = 0},
    {.id = 200, .thing = 310, .price = 3},
};

std::vector<FakeWorld::RawRow> shop_rows(const std::vector<Good>& goods) {
  std::vector<FakeWorld::RawRow> out;
  for (const Good& g : goods) {
    std::vector<std::byte> row(0x34);
    put(row, 0x0, g.thing);
    put(row, 0x4, g.price);
    put(row, 0xC, g.stock);
    put(row, 0x10, g.offer);
    put(row, 0x14, g.amount);
    put(row, 0x17, g.kind);
    put(row, 0x1A, g.set);
    put(row, 0x24, g.icon);
    out.emplace_back(g.id, std::move(row));
  }
  return out;
}

std::vector<FakeWorld::RawRow> things(std::size_t size, std::size_t at,
                                      const std::vector<std::pair<std::uint32_t, std::uint16_t>>& icons) {
  std::vector<FakeWorld::RawRow> out;
  for (const auto& [id, icon] : icons) {
    std::vector<std::byte> row(size);
    put(row, at, icon);
    out.emplace_back(id, std::move(row));
  }
  return out;
}

void put_wares(FakeWorld& w, const std::vector<Good>& goods = kGoods) {
  w.put_table(4, w.make_rows(shop_rows(goods), "SHOPS_ST"));
  auto sheet = things(0x20, 0x10, {{300, 41}, {310, 42}, {320, 43}});
  put(sheet[1].second, 0x13, std::uint8_t{9});  // the spoon is of the ninth group
  put(sheet[0].second, 0x18, std::int32_t{2200});  // what they are put in order by; the third has none
  put(sheet[1].second, 0x18, std::int32_t{1100});
  put(sheet[2].second, 0x18, std::int32_t{-1});
  put(sheet[0].second, 0x1C, std::int32_t{10});  // and what they sell for; the third nobody takes
  put(sheet[2].second, 0x1C, std::int32_t{-1});
  w.put_table(1, w.make_rows(sheet, "GOODS_ST"));
  auto arms = things(0x40, 0x2E, {{1000000, 60}, {1001000, 61}});
  put(arms[0].second, 0x30, std::int32_t{-1});
  put(arms[1].second, 0x30, std::int32_t{100});
  w.put_table(2, w.make_rows(arms, "ARMS_ST"));
  w.put_texts(11, 300, std::vector<std::u16string>{u"A whistle <?icon@2?>of tin."});
  w.put_texts(12, 300, std::vector<std::u16string>{u"Blown by the ferryman.\n\nNobody  answers.\n", u"b"});
  w.put_texts(13, 310, std::vector<std::u16string>{std::u16string(950, u'a')});
  w.put_texts(14, 1001000, std::vector<std::u16string>{u"It has a crack."});
}

WaresAsk goods_of(std::uint32_t first, std::uint32_t last, std::uint32_t ref = 1) {
  WaresAsk a;
  a.ref = ref;
  a.first = first;
  a.last = last;
  return a;
}

WaresAsk words_of(ItemKind thing, std::uint32_t number, std::uint32_t ref = 1) {
  WaresAsk a;
  a.ref = ref;
  a.kind = WaresAsk::Kind::Words;
  a.thing = thing;
  a.number = number;
  return a;
}

WaresAsk things_of(const std::vector<proto::WareThing>& some, std::uint32_t ref = 1) {
  WaresAsk a;
  a.ref = ref;
  a.kind = WaresAsk::Kind::Things;
  a.how_many = static_cast<std::uint32_t>(some.size());
  std::ranges::copy(some.begin(), some.begin() + static_cast<std::ptrdiff_t>(std::min(some.size(), a.some.size())), a.some.begin());
  return a;
}

struct Shop {
  explicit Shop(const std::vector<Good>& goods = kGoods) : r(options(goods.size())) {
    put_wares(r.w, goods);
    begin();
  }
  static WorldOptions options(std::size_t rows = kGoods.size()) {
    WorldOptions o;
    o.wares = true;
    o.ware_rows = static_cast<std::uint32_t>(rows);
    return o;
  }
  void begin() {
    r.start();
    r.w.world();
    r.run(1.0, 60);
  }
  std::vector<WaresTold> told(const WaresAsk& a, double seconds = 3.0) {
    r.io.wares_count = 0;
    r.io.wares_ask = a;
    AllocWatch::news = 0;
    AllocWatch::deletes = 0;
    r.run(seconds, 60, true);
    CHECK(AllocWatch::news.load() == 0);  // the game's thread neither takes memory nor gives it back (R6)
    CHECK(AllocWatch::deletes.load() == 0);
    return {r.io.wares.begin(), r.io.wares.begin() + static_cast<std::ptrdiff_t>(r.io.wares_count)};
  }
  bool all_ok() {
    for (const Group g : {Group::Text, Group::Params, Group::Flags, Group::Player, Group::World}) {
      if (r.task.status().groups[static_cast<std::size_t>(g)].load() != GroupState::Ok) return false;
      if (r.task.backend().book().breaker_total(g) != 0) return false;
    }
    return true;
  }
  Running r;
};

}  // namespace

TEST_CASE("a shop's goods: the rows between its two numbers in their order, each as it is now") {
  Shop s;
  CHECK(s.r.task.backend().wares_seen().state == Seen::State::Unasked);
  s.r.w.set_flag(1234'009, true);  // one spoon is sold
  auto got = s.told(goods_of(100, 199, 7));
  REQUIRE(got.size() == 8);
  for (const WaresTold& t : got) {
    CHECK(t.ref == 7);
    CHECK(t.got == Got::Read);
  }
  const auto row = [&](std::size_t i) { return got[i].row; };
  CHECK(std::vector<std::uint32_t>{row(0), row(1), row(2), row(3), row(4), row(5), row(6)} ==
        std::vector<std::uint32_t>{100, 101, 102, 104, 105, 106, 107});
  CHECK(got[7].what == What::End);
  // Always there, never sold out, five at a time; with the thing's own picture and name.
  CHECK(got[0].what == What::Good);
  CHECK(got[0].thing == ItemKind::Goods);
  CHECK(got[0].number == 300);
  CHECK(got[0].price == 50);
  CHECK(got[0].coin == std::uint8_t{0});
  CHECK(got[0].amount == -1);
  CHECK(got[0].set == std::uint16_t{5});
  CHECK(got[0].offered == true);
  CHECK_FALSE(got[0].sold.has_value());
  CHECK(got[0].icon == 41u);
  CHECK(got[0].tab == proto::WareTab::Tools);
  CHECK(got[0].offer_flag == 0);
  CHECK(got[0].text.view() == "Tin Whistle");
  CHECK(got[2].tab == proto::WareTab::Keys);
  CHECK(got[0].group == 0u);
  CHECK(got[2].group == 9u);
  CHECK(got[0].order == 2200u);
  CHECK(got[2].order == 1100u);
  CHECK(got[3].group == 1u);
  CHECK_FALSE(got[3].order.has_value());  // the layout has no place for a weapon's
  CHECK(got[0].sell == 10);
  CHECK(got[2].sell == 0);
  CHECK(got[3].sell == 100);  // one made stronger: the plain one's
  CHECK_FALSE(got[6].sell.has_value());  // the table has no such thing
  CHECK_FALSE(got[6].order.has_value());
  CHECK(got[3].tab == proto::WareTab::Shields);  // by its number
  CHECK_FALSE(got[5].tab.has_value());
  CHECK(got[1].offer_flag == 1234'001);
  CHECK(got[2].stock_flag == 1234'008);
  // For a flag that isn't set; and with the flags that count it, the second of which is.
  CHECK(got[1].offered == false);
  CHECK(got[2].sold == std::uint8_t{0b0100'0000});
  CHECK(got[2].amount == 3);
  CHECK(got[2].text.view() == "Bent Spoon");
  // A weapon goes by its number without its level, for its name and for its picture.
  CHECK(got[3].thing == ItemKind::Weapon);
  CHECK(got[3].number == 1001003);
  CHECK(got[3].icon == 61u);
  CHECK(got[3].text.view() == "Oar");
  // A flag of a group that the game doesn't hold is not set; the shop's own picture comes before the thing's.
  CHECK(got[4].offered == false);
  CHECK(got[4].icon == 77u);
  // A kind that EldenNet doesn't know, and a thing that the game's tables don't have.
  CHECK_FALSE(got[5].thing.has_value());
  CHECK(got[5].text.empty());
  CHECK(got[6].thing == ItemKind::Goods);
  CHECK_FALSE(got[6].icon.has_value());
  CHECK(got[6].text.empty());
  CHECK(s.r.task.backend().wares_seen().state == Seen::State::Ready);
  // As it is now, each time anew.
  s.r.w.set_flag(1234'001, true);
  got = s.told(goods_of(101, 101));
  REQUIRE(got.size() == 2);
  CHECK(got[0].offered == true);
  got = s.told(goods_of(108, 199));
  REQUIRE(got.size() == 1);
  CHECK(got[0].got == Got::Read);
  CHECK(s.all_ok());
  CHECK(s.r.task.status().wares_asks.load() == 3);
}

TEST_CASE("things that stand in no shop: what each is, in the order asked, and what it sells for") {
  Shop s;
  auto got = s.told(things_of({{ItemKind::Goods, 310}, {ItemKind::Weapon, 1001000}, {ItemKind::Weapon, 1001007},
                               {ItemKind::Weapon, 1000002}, {ItemKind::Goods, 320}, {ItemKind::Goods, 999}, {ItemKind::Ash, 300},
                               {static_cast<ItemKind>(200), 300}, {ItemKind::Goods, 300}}, 9));
  REQUIRE(got.size() == 10);
  for (std::uint32_t i = 0; i < 9; ++i) {
    CHECK(got[i].what == What::Good);
    CHECK(got[i].ref == 9);
    CHECK(got[i].row == i);
    CHECK(got[i].got == (i == 6 || i == 7 ? Got::Unread : Got::Read));  // kinds that the layout doesn't have
    CHECK_FALSE(got[i].price.has_value());
    CHECK_FALSE(got[i].amount.has_value());
    CHECK_FALSE(got[i].offered.has_value());
  }
  CHECK(got[9].what == What::End);
  CHECK(got[9].got == Got::Read);
  CHECK(got[0].thing == ItemKind::Goods);
  CHECK(got[0].number == 310);
  CHECK(got[0].icon == 42u);
  CHECK(got[0].tab == proto::WareTab::Keys);
  CHECK(got[0].group == 9u);
  CHECK(got[0].order == 1100u);
  CHECK(got[0].sell == 0);
  CHECK(got[0].text.view() == "Bent Spoon");
  CHECK(got[1].sell == 100);
  CHECK(got[1].text.view() == "Oar");
  // Made stronger it is the same thing, and its sum the plain one's, or that nobody takes it.
  CHECK(got[2].number == 1001007);
  CHECK(got[2].icon == 61u);
  CHECK(got[2].text.view() == "Oar");
  CHECK(got[2].sell == 100);
  CHECK(got[3].sell == -1);
  CHECK(got[4].sell == -1);
  // A thing that the tables don't have, and kinds that the layout doesn't.
  CHECK(got[5].number == 999);
  CHECK(got[5].text.empty());
  CHECK_FALSE(got[5].sell.has_value());
  CHECK_FALSE(got[6].thing.has_value());
  CHECK(got[6].number == 300);
  CHECK(got[8].text.view() == "Tin Whistle");
  CHECK(got[8].sell == 10);
  // With the bytes of their own rows, where a build asks for them: of a stronger one the plain one's.
  for (const WaresTold& t : got) CHECK(t.bytes == 0);
  auto with = things_of({{ItemKind::Goods, 310}, {ItemKind::Weapon, 1001007}, {ItemKind::Goods, 999}}, 10);
  with.raw = true;
  const auto rows = s.told(with);
  REQUIRE(rows.size() == 4);
  CHECK(rows[0].text.view() == "Bent Spoon");
  CHECK(rows[0].bytes >= 0x20);
  CHECK(rows[1].bytes >= 0x20);
  CHECK(rows[0].bytes != rows[1].bytes);
  CHECK(std::ranges::any_of(rows[0].raw, [](std::byte b) { return b != std::byte{0}; }));
  CHECK(rows[2].bytes == 0);
  CHECK(rows[3].what == What::End);
  // As many as an ask has room for, whatever it says; and none.
  auto many = things_of(std::vector<proto::WareThing>(proto::kWareThings, {ItemKind::Goods, 300}));
  many.how_many = 5000;
  got = s.told(many, 1.1);  // at four readings a second
  REQUIRE(got.size() == proto::kWareThings + 1);
  CHECK(got[proto::kWareThings - 1].row == proto::kWareThings - 1);
  CHECK(got.back().what == What::End);
  got = s.told(things_of({}));
  REQUIRE(got.size() == 1);
  CHECK(got[0].what == What::End);
  CHECK(s.all_ok());
}

TEST_CASE("a thing's words: the short ones, then the long ones, each on one line, in the tables' order") {
  Shop s;
  auto got = s.told(words_of(ItemKind::Goods, 300, 4));
  REQUIRE(got.size() == 3);
  CHECK(got[0].what == What::Short);
  CHECK(got[0].text.view() == "A whistle of tin.");
  CHECK(got[1].what == What::Long);
  CHECK(got[1].text.view() == "Blown by the ferryman. Nobody answers.");
  CHECK(got[2].what == What::End);
  CHECK(got[2].ref == 4);
  // Words longer than any are not cut but not told; a weapon's go by its number without its level; a kind with no
  // tables has none.
  got = s.told(words_of(ItemKind::Goods, 310));
  REQUIRE(got.size() == 1);
  CHECK(got[0].what == What::End);
  got = s.told(words_of(ItemKind::Weapon, 1001003));
  REQUIRE(got.size() == 2);
  CHECK(got[0].what == What::Long);
  CHECK(got[0].text.view() == "It has a crack.");
  got = s.told(words_of(ItemKind::Ash, 1));
  REQUIRE(got.size() == 1);
  CHECK(got[0].got == Got::Unread);
  CHECK(s.all_ok());
}

TEST_CASE("the words of several things with one question: each thing's by its place in it") {
  Shop s;
  const std::vector<proto::WareThing> some = {{ItemKind::Goods, 300}, {ItemKind::Ash, 300}, {ItemKind::Goods, 310},
                                              {static_cast<ItemKind>(200), 1}, {ItemKind::Goods, 999},
                                              {ItemKind::Weapon, 1001007}, {ItemKind::Goods, 300}};
  auto ask = things_of(some, 7);
  ask.kind = WaresAsk::Kind::Words;
  auto got = s.told(ask);
  // Alone, each of them is told the same.
  std::vector<WaresTold> want;
  for (std::uint32_t i = 0; i < some.size(); ++i) {
    for (WaresTold t : s.told(words_of(some[i].kind, some[i].number, 7))) {
      if (t.what == What::End) continue;
      t.row = i;
      want.push_back(t);
    }
  }
  REQUIRE(want.size() == 5);  // one's long text is longer than what can be told
  REQUIRE(got.size() == want.size() + 1);
  for (std::size_t i = 0; i < want.size(); ++i) CHECK(got[i] == want[i]);
  CHECK(got.back().what == What::End);
  CHECK(got.back().got == Got::Read);
  // As many as an ask has room for, whatever it says.
  ask = things_of(std::vector<proto::WareThing>(proto::kWareThings, {ItemKind::Goods, 300}));
  ask.kind = WaresAsk::Kind::Words;
  ask.how_many = 5000;
  got = s.told(ask, 2.1);  // sixty-five answers, twelve a reading
  REQUIRE(got.size() == 2 * proto::kWareThings + 1);
  CHECK(got[2 * proto::kWareThings - 1].row == proto::kWareThings - 1);
  CHECK(got.back().what == What::End);
  CHECK(s.all_ok());
}

TEST_CASE("a kind's own rows as they stand, for a build that finds out what is where") {
  Shop s;
  WaresAsk a;
  a.kind = WaresAsk::Kind::Rows;
  a.thing = ItemKind::Goods;
  a.first = 1;
  a.last = 9;
  a.number = 40;
  auto got = s.told(a);
  REQUIRE(got.size() == 3);
  CHECK(got[0].what == What::Raw);
  CHECK(got[0].row == 310);
  CHECK(got[0].bytes == 0x20);
  CHECK(got[0].raw[0x10] == std::byte{42});
  CHECK(got[0].raw[0x13] == std::byte{9});
  CHECK(got[0].tab == proto::WareTab::Keys);
  CHECK(got[0].group == 9u);
  CHECK(got[0].order == 1100u);
  CHECK(got[0].sell == 0);
  CHECK(got[1].row == 320);
  CHECK(got[1].sell == -1);
  CHECK(got[1].tab == proto::WareTab::Tools);
  CHECK_FALSE(got[1].order.has_value());
  CHECK(got[2].what == What::End);
  a.first = 0;
  a.last = 0xFFFF'FFFF;
  a.number = 1;  // spread: one of three
  got = s.told(a);
  REQUIRE(got.size() == 2);
  CHECK(got[0].row == 300);
  a.thing = ItemKind::Ash;
  got = s.told(a);
  REQUIRE(got.size() == 1);
  CHECK(got[0].got == Got::Unread);
  CHECK(s.all_ok());
}

TEST_CASE("a shop with more rows than are told says so") {
  std::vector<Good> many;
  for (std::uint32_t i = 0; i < 230; ++i) many.push_back({.id = 1000 + i, .thing = 300, .price = 1});
  Shop s(many);
  const auto got = s.told(goods_of(1000, 1999), 20.0);
  REQUIRE(got.size() == proto::kWaresMost + 1);
  CHECK(got.back().what == What::End);
  CHECK(got.back().got == Got::More);
  CHECK(s.all_ok());
}

TEST_CASE("a table that isn't in its form costs the wares alone, and a kind's its pictures alone") {
  Running r(Shop::options());
  put_wares(r.w);
  Seen want;
  SUBCASE("the shops' own has another count of rows") {
    auto fewer = kGoods;
    fewer.pop_back();
    r.w.put_table(4, r.w.make_rows(shop_rows(fewer), "SHOPS_ST"));
    want.state = Seen::State::Off;
    want.miss = ParamMiss::Count;
  }
  SUBCASE("the goods' has") {
    r.w.put_table(1, r.w.make_rows(things(0x20, 0x10, {{300, 41}, {310, 42}}), "GOODS_ST"));
    want.state = Seen::State::Ready;
    want.miss = ParamMiss::Count;
    want.table = 1;
  }
  r.start();
  r.w.world();
  r.run(1.0, 60);
  r.io.wares_ask = goods_of(100, 104);
  r.run(4.0, 60, true);
  const Seen seen = r.task.backend().wares_seen();
  CHECK(seen.state == want.state);
  CHECK(seen.miss == want.miss);
  CHECK(seen.table == want.table);
  if (want.state == Seen::State::Off) {
    REQUIRE(r.io.wares_count == 1);
    CHECK(r.io.wares[0].got == Got::Unread);
  } else {
    REQUIRE(r.io.wares_count == 5);
    CHECK_FALSE(r.io.wares[0].icon.has_value());
    CHECK_FALSE(r.io.wares[0].order.has_value());
    CHECK(r.io.wares[0].tab == proto::WareTab::Tools);
    CHECK(r.io.wares[0].text.view() == "Tin Whistle");
    CHECK(r.io.wares[3].icon == 61u);
  }
  for (const Group g : {Group::Text, Group::Params, Group::Flags}) {
    CHECK(r.task.status().groups[static_cast<std::size_t>(g)].load() == GroupState::Ok);
    CHECK(r.task.backend().book().breaker_total(g) == 0);
  }
}

TEST_CASE("the table of shops alone: each row's number and its thing's, the kind in front, some of it a tick") {
  std::vector<Good> many = kGoods;
  for (std::uint32_t i = 0; i < 3000; ++i) many.push_back({.id = 1000 + i, .thing = static_cast<std::int32_t>(300 + i)});
  const auto read = [](Running& r, int most) {
    const auto gt = proto::GameThread::issue();
    std::vector<ErBackend::ShopRow> rows;
    PhaseA how = PhaseA::Running;
    int ticks = 0;
    while (how == PhaseA::Running && ticks < most) {
      how = r.task.backend().shops_alone(gt, rows);
      ++ticks;
    }
    return std::tuple(how, std::move(rows), ticks);
  };
  Shop s(many);
  const auto [how, rows, ticks] = read(s.r, 200);
  CHECK(how == PhaseA::Passed);
  CHECK(ticks > 1);
  REQUIRE(rows.size() == many.size());
  using Row = ErBackend::ShopRow;
  CHECK(rows[0] == Row{90, 0x4000'0000 + 300});
  CHECK(rows[4] == Row{104, 1001003});  // arms have nothing in front
  CHECK(rows[6] == Row{106, 0});        // a kind nobody knows is told as none
  CHECK(rows[9] == Row{1000, 0x4000'0000 + 300});
  CHECK(rows.back() == Row{3999, 0x4000'0000 + 3299});
  CHECK(s.all_ok());

  // A table that isn't there, and one that isn't what the layout says: no row of it.
  Running none;
  none.start();
  none.w.world();
  none.run(1.0, 60);
  CHECK(std::get<0>(read(none, 5)) == PhaseA::Failed);
  Running other(Shop::options());
  put_wares(other.w);
  auto fewer = kGoods;
  fewer.pop_back();
  other.w.put_table(4, other.w.make_rows(shop_rows(fewer), "SHOPS_ST"));
  other.start();
  other.w.world();
  other.run(1.0, 60);
  const auto [failed, left, after] = read(other, 50);
  CHECK(failed == PhaseA::Failed);
  CHECK(left.empty());
  for (const Group g : {Group::Text, Group::Params}) CHECK(other.task.backend().book().breaker_total(g) == 0);
}

TEST_CASE("a layout that names no wares answers that nothing can be read") {
  Running r;
  r.start();
  r.w.world();
  r.run(1.0, 60);
  r.io.wares_ask = goods_of(100, 104);
  r.run(1.0, 60, true);
  REQUIRE(r.io.wares_count == 1);
  CHECK(r.io.wares[0].what == What::End);
  CHECK(r.io.wares[0].got == Got::Unread);
}

TEST_CASE("the wares' channel: what it can't take is told once it can, whole and in order; nothing at the title") {
  Shop s;
  s.r.io.wares_full = true;
  CHECK(s.told(goods_of(100, 199)).empty());
  s.r.io.wares_ask = goods_of(200, 200, 2);
  s.r.run(1.0, 60);
  CHECK(s.r.io.wares_ask.has_value());  // the one before comes first
  s.r.io.wares_full = false;
  s.r.run(3.0, 60, true);
  REQUIRE(s.r.io.wares_count == 10);
  const std::vector<std::uint32_t> want = {100, 101, 102, 104, 105, 106, 107, 0, 200, 0};
  for (std::size_t i = 0; i < want.size(); ++i) CHECK(s.r.io.wares[i].row == want[i]);
  CHECK(s.r.io.wares[9].ref == 2);
  s.r.w.title();
  s.r.run(0.5, 60);
  CHECK(s.told(goods_of(100, 100)).empty());
}
