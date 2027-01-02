// A merchant's goods as GraceUI's grid (O285; wares.hpp): what stands for sale, the tabs, the words and the pictures as
// they come in, and that they are read once in a start of the game. The goods are invented.
#include <doctest.h>

#include <algorithm>
#include <functional>
#include <iterator>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "en/shell/for_sale.hpp"
#include "en/shell/wares.hpp"

using namespace en;
using namespace en::shell;
using nlohmann::json;
using proto::ItemKind;
using proto::WareTab;
using proto::WaresAsk;
using proto::WaresTold;

namespace {

struct Thing {
  std::uint32_t row = 0;
  std::string name;
  std::int32_t price = 10;
  WareTab tab = WareTab::Tools;
  std::uint32_t icon = 0;
  std::int32_t amount = -1;
  std::uint8_t sold = 0;
  bool offered = true;
  std::uint16_t set = 1;
  std::uint8_t coin = 0;
  std::uint32_t order = 0;
  bool counted = true;  // what runs out has a flag to count it
  std::optional<std::int32_t> sell{};
};

const std::vector<Thing> kStall = {
    {.row = 101, .name = "Copper kettle", .price = 40, .icon = 7},
    {.row = 102, .name = "Rough arrows", .price = 5, .tab = WareTab::Ammunition, .icon = 8, .set = 10},
    {.row = 103, .name = "Storm lantern", .price = 2000, .icon = 9, .amount = 3, .sold = 0b1000'0000},
    {.row = 104, .name = "Mail hood", .price = 900, .tab = WareTab::Head, .icon = 10, .amount = 1, .sold = 0b1000'0000},
    {.row = 105, .name = "Sealed note", .price = 1, .tab = WareTab::Keys, .icon = 7, .offered = false},
    {.row = 106, .name = "Bell without a tongue", .price = 3, .tab = WareTab::Keys, .icon = 11, .coin = 2},
};

// The game's thread and the reader, as they answer.
struct Stall {
  Wares w;
  std::vector<Thing> things = kStall;
  std::uint64_t now = 1000;
  std::vector<WaresAsk> asks;
  std::vector<Wares::PictureAsk> pictures;
  std::vector<json> bodies;
  std::vector<WareSheet> sheets;
  bool answers = true, draws = true, words = true;
  std::uint32_t slow = 0;  // steps that an answer takes more than one
  std::optional<WaresAsk> waiting;
  std::uint32_t waits = 0;
  std::uint32_t side = 64;                // of the reader's pictures
  std::size_t at_once = 100;              // that it makes in one step
  std::vector<Wares::PictureAsk> queue;  // what it has yet to make

  static WarePicture plain(std::uint32_t side, char shade) {
    return {side, side, std::string(std::size_t{4} * side * side, shade)};
  }
  void answer(const WaresAsk& a) {
    WaresTold t;
    t.ref = a.ref;
    if (a.kind == WaresAsk::Kind::Goods) {
      for (const Thing& x : things) {
        if (x.row < a.first || x.row > a.last) continue;
        t = {};
        t.ref = a.ref;
        t.what = WaresTold::What::Good;
        t.row = x.row;
        t.thing = ItemKind::Goods;
        t.tab = x.tab;
        t.number = 1000 + x.row;
        t.price = x.price;
        t.coin = x.coin;
        t.amount = x.amount;
        t.set = x.set;
        t.offered = x.offered;
        t.icon = x.icon;
        if (x.order != 0) t.order = x.order;
        t.sell = x.sell;
        if (x.amount >= 0 && x.counted) {
          t.stock_flag = 5000 + x.row;
          t.sold = x.sold;
        }
        REQUIRE(t.text.try_assign(x.name));
        w.told(t, now);
      }
    } else if (words) {
      REQUIRE(a.how_many != 0);
      REQUIRE(a.how_many <= a.some.size());
      for (t.row = 0; t.row < a.how_many; ++t.row) {
        const std::uint32_t number = a.some[t.row].number;
        t.what = WaresTold::What::Short;
        REQUIRE(t.text.try_assign("Words of " + std::to_string(number) + "."));
        if (number % 2 != 0) w.told(t, now);
        t.what = WaresTold::What::Long;
        REQUIRE(t.text.try_assign("The long tale of " + std::to_string(number) + "."));
        w.told(t, now);
      }
    }
    t = {};
    t.ref = a.ref;
    w.told(t, now);
  }
  void step(std::uint64_t ms = 50) {
    now += ms;
    if (const auto a = w.ask()) {
      asks.push_back(*a);
      if (answers) waiting = *a;
      waits = slow;
    }
    if (waiting && waits-- == 0) answer(*std::exchange(waiting, std::nullopt));
    while (const auto p = w.picture()) {
      pictures.push_back(*p);
      queue.push_back(*p);
    }
    for (std::size_t n = 0; draws && n < at_once && !queue.empty(); ++n) {
      const Wares::PictureAsk p = queue.front();
      queue.erase(queue.begin());
      w.drawn(p.ref, p.icon == 11 ? std::nullopt : std::optional(plain(side, static_cast<char>(p.icon))), now);
    }
    w.tick(now);
    if (auto s = w.sheet()) sheets.push_back(std::move(*s));
    if (auto b = w.body()) bodies.push_back(json::parse(*b));
  }
  void run(std::uint64_t ms) {
    for (const std::uint64_t end = now + ms; now < end;) step();
  }
  // Things whose words were asked for.
  [[nodiscard]] std::size_t worded() const {
    std::size_t n = 0;
    for (const WaresAsk& a : asks) n += a.kind == WaresAsk::Kind::Words ? a.how_many : 0;
    return n;
  }
  const json& last() {
    REQUIRE_FALSE(bodies.empty());
    return bodies.back();
  }
};

std::vector<std::string> ids(const json& list) {
  std::vector<std::string> out;
  for (const json& x : list) out.push_back(x.at("id"));
  return out;
}

}  // namespace

TEST_CASE("wares: read ahead, and nothing shown, no word and no picture asked for before the player asks") {
  Stall s;
  s.w.open(100, 199, "Tinker's wares", s.now);
  s.run(10'000);
  REQUIRE(s.asks.size() == 1);
  CHECK(s.asks[0].first == 100);
  CHECK(s.asks[0].last == 199);
  CHECK(s.pictures.empty());
  CHECK(s.bodies.empty());
  // What the game's page has: not the one whose flag isn't set; and the one that is sold out, with none left.
  REQUIRE(s.w.goods().size() == 5);
  CHECK(s.w.goods()[4].row == 104);
  CHECK(s.w.goods()[4].sold_out());
  CHECK_FALSE(s.w.goods()[1].sold_out());
  CHECK(s.w.goods()[1].left == 2u);  // one of three is sold
  CHECK_FALSE(s.w.goods()[0].left.has_value());
  const auto notes = s.w.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].what == "goods");
  CHECK(notes[0].rows == 6);
  CHECK(notes[0].held == 5);
  CHECK(notes[0].sold_out == 1);
  CHECK(notes[0].strange == 1);
  CHECK(notes[0].icons == 5);
  CHECK(notes[0].finite == 2);
  CHECK(notes[0].odd == 0);
  CHECK(notes[0].flagged == 0);
  CHECK(notes[0].things[static_cast<std::size_t>(ItemKind::Goods)] == 6);
  CHECK_FALSE(notes[0].more);
}

TEST_CASE("wares: what the goods sell for is counted, and where it would be more than they cost") {
  Stall s;
  s.things[0].sell = 40;   // as much as it costs is not more
  s.things[1].sell = 1;    // ten of them for five runes
  s.things[2].sell = -1;
  s.things[3].sell = 0;
  s.things[4].sell = 100;  // one that isn't for sale now counts too: it has a price
  s.things[5].sell = 100;  // paid with something else than runes
  s.w.open(100, 199, "Tinker's wares", s.now);
  s.run(1'000);
  const auto notes = s.w.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].sells == 4);
  CHECK(notes[0].dear == 2);
}

TEST_CASE("wares: the goods at once by their names, then their pictures and their words") {
  Stall s;
  s.w.held(1240);
  s.w.open(100, 199, "Tinker's wares", s.now);
  s.run(500);
  s.w.show(true, s.now);
  s.step();
  const json first = s.last();
  CHECK(first.at("title") == "Tinker's wares");
  CHECK(first.at("layout") == "grid");
  CHECK(first.at("choose") == false);
  CHECK(first.at("note") == "1,240");
  CHECK(first.at("tab") == "all");
  const std::vector<std::string> tabs = ids(first.at("tabs"));
  CHECK(tabs == std::vector<std::string>{"all", "tools", "keys", "arrows", "armour"});  // what there is something of
  // Kind after kind, and within one as the table has them.
  CHECK(ids(first.at("rows")) == std::vector<std::string>{"g101", "g103", "g106", "g102", "g104"});
  CHECK(first["rows"][0].at("label") == "Copper kettle");
  CHECK(first["rows"][0].at("value") == "40");
  CHECK_FALSE(first["rows"][0].contains("picture"));
  CHECK_FALSE(first["rows"][0].contains("value_note"));
  CHECK_FALSE(first["rows"][0].contains("dear"));
  CHECK(first["rows"][3].at("label") == "Rough arrows (10)");
  CHECK(first["rows"][1].at("value") == "2,000");
  CHECK(first["rows"][1].at("value_note") == "2");
  CHECK(first["rows"][1].at("dear") == true);
  CHECK(first["rows"][2].at("kind") == "Key item");
  CHECK_FALSE(first["rows"][2].contains("value"));  // paid with something that isn't runes
  CHECK(first["rows"][2].at("facts")[0].at("label") == "Paid with");
  // The one that is sold out is there to look at, as on the game's page.
  CHECK(first["rows"][4].at("value_note") == "0");
  CHECK(first["rows"][4].at("value") == "900");
  CHECK(first["rows"][4].at("press") == false);
  CHECK(first["rows"][4].at("why") == "Sold out");
  for (std::size_t i = 0; i < 4; ++i) CHECK_FALSE(first["rows"][i].contains("press"));

  s.run(3000);
  // Each number once, and none of a good that isn't there.
  std::vector<std::uint32_t> icons;
  for (const auto& p : s.pictures) icons.push_back(p.icon);
  std::ranges::sort(icons);
  CHECK(icons == std::vector<std::uint32_t>{7, 8, 9, 10, 11});
  const json& rows = s.last().at("rows");
  CHECK(rows[0].at("picture") == 0);
  CHECK(rows[1].at("picture") == 1);
  CHECK_FALSE(rows[2].contains("picture"));  // the game has none of that number: its name stays
  CHECK(rows[3].at("picture") == 3);
  const auto sign = [&](std::string_view tab) {
    const json& all = s.last().at("tabs");
    return std::ranges::find_if(all, [&](const json& t) { return t.at("id").get<std::string>() == tab; })->value("picture", -1);
  };
  CHECK(sign("arrows") == 3);
  CHECK(sign("tools") == 0);
  CHECK(sign("keys") == -1);
  CHECK(sign("all") == -1);
  CHECK(rows[0].at("note") == "Words of 1101.");
  CHECK(rows[3].at("note") == "The long tale of 1102.");  // with no short words
  // The sheet: three cells a side, each picture in the middle of its own.
  REQUIRE_FALSE(s.sheets.empty());
  const WareSheet& sheet = s.sheets.back();
  CHECK(sheet.width == 3 * kWaresCell);
  CHECK(sheet.height == 2 * kWaresCell);
  REQUIRE(sheet.rgba.size() == std::size_t{4} * sheet.width * sheet.height);
  const auto pixel = [&](std::uint32_t x, std::uint32_t y) { return sheet.rgba[4 * (y * sheet.width + x)]; };
  CHECK(pixel(64, 64) == 7);
  CHECK(pixel(128 + 64, 64) == 9);
  CHECK(pixel(2 * 128 + 64, 64) == 0);
  CHECK(pixel(64, 128 + 64) == 8);
  CHECK(pixel(128 + 64, 128 + 64) == 10);
  CHECK(pixel(10, 10) == 0);
  CHECK(s.sheets.size() <= 4);
}

TEST_CASE("wares: a tab has its own goods, and the open one stays when its last is gone, and says so") {
  Stall s;
  s.w.open(100, 199, "Tinker's wares", s.now);
  s.w.show(true, s.now);
  s.run(1000);
  s.w.turn("nowhere");
  s.w.turn("arrows");
  s.step();
  CHECK(s.last().at("tab") == "arrows");
  CHECK(ids(s.last().at("rows")) == std::vector<std::string>{"g102"});
  s.things[1].offered = false;
  s.run(kWaresLookMs + 500);
  CHECK(s.last().at("tab") == "arrows");
  CHECK(s.last().at("rows").empty());
  CHECK(s.last().at("empty") == "Nothing of this kind.");
  CHECK(ids(s.last().at("tabs")) == std::vector<std::string>{"all", "tools", "keys", "arrows", "armour"});
  s.w.turn("all");  // turned away from it: gone
  s.step();
  CHECK(ids(s.last().at("tabs")) == std::vector<std::string>{"all", "tools", "keys", "armour"});
}

TEST_CASE("wares: shown again soon, as after a purchase, the same shop comes back on the same kind") {
  Stall s;
  s.w.open(100, 199, "Tinker's wares", s.now);
  s.w.show(true, s.now);
  s.run(1000);
  const auto away = [&s](std::uint64_t ms) {
    s.w.show(false, s.now);
    s.run(ms);
    s.w.show(true, s.now);
    s.step();
  };
  // What is marked: GraceUI's light waits there.
  const auto lit = [&s] {
    std::vector<std::string> out;
    for (const json& r : s.last().at("rows")) {
      if (r.contains("marked")) out.push_back(r.at("id"));
    }
    return out;
  };
  using Ids = std::vector<std::string>;
  s.w.turn("arrows");
  s.step();
  s.w.pressed(102);
  away(20'000);
  CHECK(s.last().at("tab") == "arrows");
  CHECK(ids(s.last().at("rows")) == Ids{"g102"});
  CHECK(lit() == Ids{"g102"});
  away(20'000);  // and once more, with no turn between
  CHECK(s.last().at("tab") == "arrows");
  CHECK(lit() == Ids{"g102"});
  away(kWaresBackMs);
  CHECK(s.last().at("tab") == "all");
  CHECK(lit().empty());
  // One bought with all goods open; and after the player's own turn nothing is marked any more.
  s.w.pressed(101);
  away(20'000);
  CHECK(lit() == Ids{"g101"});
  // The last of its kind is there no more.
  s.w.turn("arrows");
  s.things[1].offered = false;
  s.run(kWaresLookMs + 500);
  CHECK(s.last().at("rows").empty());
  away(20'000);
  CHECK(s.last().at("tab") == "all");
  CHECK(ids(s.last().at("tabs")) == std::vector<std::string>{"all", "tools", "keys", "armour"});
  // Another shop begins with all of it.
  s.w.turn("tools");
  s.w.show(false, s.now);
  s.w.open(200, 299, "", s.now);
  s.w.show(true, s.now);
  s.step();
  CHECK(s.last().at("tab") == "all");
}

TEST_CASE("wares: once its last piece is bought a good keeps its place with a 0, and can't be bought any more") {
  Stall s;
  s.w.held(1240);
  s.w.open(100, 199, "Tinker's wares", s.now);
  s.w.show(true, s.now);
  s.run(1000);
  const auto at = [&s](std::size_t i) { return s.last().at("rows").at(i); };
  const auto buys = [&s] {
    std::vector<std::uint32_t> out;
    for (const core::WareNow& x : for_sale(s.w)) out.push_back(x.ware);
    return out;
  };
  CHECK(buys() == std::vector<std::uint32_t>{101, 103, 106, 102});
  CHECK(at(1).at("value_note") == "2");
  CHECK(at(1).at("dear") == true);
  s.w.pressed(103);
  s.w.show(false, s.now);
  s.things[2].sold = 0b1100'0000;  // all three
  s.run(1000);
  s.w.show(true, s.now);
  s.run(kWaresLookMs + 500);
  CHECK(at(1).at("id") == "g103");
  CHECK(at(1).at("marked") == true);
  CHECK(at(1).at("value_note") == "0");
  CHECK(at(1).at("press") == false);
  CHECK(at(1).at("why") == "Sold out");
  CHECK_FALSE(at(1).contains("dear"));
  CHECK(buys() == std::vector<std::uint32_t>{101, 106, 102});
  // One that isn't paid in runes has another button than the rest, and none at all once it is gone.
  CHECK(at(2).at("id") == "g106");
  CHECK(at(2).at("here") == false);
  s.things[5].amount = 1;
  s.things[5].sold = 0b1000'0000;
  s.run(kWaresLookMs + 500);
  CHECK(at(2).at("id") == "g106");
  CHECK(at(2).at("press") == false);
  CHECK_FALSE(at(2).contains("here"));
}

TEST_CASE("wares: a shop with all its goods of one kind has nothing to turn to") {
  Stall s;
  for (auto& t : s.things) t.tab = WareTab::Head;
  s.w.open(100, 199, "Tinker's wares", s.now);
  s.w.show(true, s.now);
  s.run(1000);
  CHECK(ids(s.last().at("tabs")) == std::vector<std::string>{"all"});
  CHECK(s.last().at("rows").size() == 5);
}

TEST_CASE("wares: every kind stands on one of nine tabs, in all of them one after the other, and an empty shop says so") {
  Stall s;
  s.things.clear();
  for (std::uint32_t i = 0; i < proto::kWareTabs.size(); ++i) {  // the last kind first
    const auto tab = static_cast<WareTab>(proto::kWareTabs.size() - 1 - i);
    s.things.push_back({.row = 100 + i, .name = "Thing " + std::to_string(i), .tab = tab});
  }
  s.w.open(100, 199, "", s.now);
  s.w.show(true, s.now);
  s.run(500);
  CHECK(s.last().at("title") == "Wares");
  const std::vector<std::string> all = ids(s.last().at("rows")), tabs = ids(s.last().at("tabs"));
  std::vector<std::string> by_kind;  // the tools first, the notes last
  for (std::size_t i = proto::kWareTabs.size(); i-- > 0;) by_kind.push_back("g" + std::to_string(100 + i));
  CHECK(all == by_kind);
  CHECK(tabs == std::vector<std::string>{"all", "tools", "upgrades", "keys", "magic", "ashes", "weapons", "arrows",
                                         "armour", "talismans"});
  std::vector<std::string> on_a_tab;
  for (const std::string& id : tabs) {
    s.w.turn(id);
    s.step();
    CHECK(s.last().at("tab") == id);
    if (id == "all") continue;
    const std::vector<std::string> here = ids(s.last().at("rows"));
    CHECK_FALSE(here.empty());
    CHECK(std::ranges::is_sorted(here, std::ranges::greater{}));  // as they follow each other among all
    std::ranges::copy(here, std::back_inserter(on_a_tab));
  }
  std::ranges::sort(on_a_tab, std::ranges::greater{});
  CHECK(on_a_tab == all);  // each on one of them
  s.w.turn("armour");
  s.step();
  CHECK(ids(s.last().at("rows")) ==
        std::vector<std::string>{"g105", "g104", "g103", "g102"});  // head, body, hands, legs
  s.w.turn("all");
  s.things.clear();
  s.run(kWaresLookMs + 500);
  CHECK(s.last().at("rows").empty());
  CHECK(s.last().at("empty") == "Nothing for sale now.");
}

TEST_CASE("wares: all goods follow each other as on the game's own page of a merchant, whatever tab of ours they are on") {
  // The kinds of the first merchant's page, as it was seen in play (2027-01-01): three tools, five that are kept, arrows
  // and bolts, a torch and a shield, a suit's four pieces, and the notes at the end. Here the shop has them turned round.
  const std::vector<WareTab> page{WareTab::Tools,      WareTab::Tools,   WareTab::Tools,   WareTab::Keys, WareTab::Keys,
                                  WareTab::Keys,       WareTab::Keys,    WareTab::Keys,    WareTab::Ammunition,
                                  WareTab::Ammunition, WareTab::Shields, WareTab::Shields, WareTab::Head, WareTab::Body,
                                  WareTab::Hands,      WareTab::Legs,    WareTab::Notes,   WareTab::Notes};
  Stall s;
  s.things.clear();
  for (std::uint32_t i = 0; i < page.size(); ++i) {
    s.things.push_back({.row = 100 + i, .name = "Thing " + std::to_string(i), .tab = page[page.size() - 1 - i]});
  }
  s.w.open(100, 199, "Someone", s.now);
  s.w.show(true, s.now);
  s.run(500);
  std::vector<WareTab> shown;
  for (const Wares::Good& g : s.w.goods()) shown.push_back(g.tab.value_or(WareTab::Upgrading));
  CHECK(shown == page);
}

TEST_CASE("wares: in a tab the goods go by the game's number, where their kind can be put in order by it") {
  Stall s;
  s.things = {
      {.row = 101, .name = "Kettle", .order = 30},
      {.row = 102, .name = "Broom", .amount = 1, .counted = false},
      {.row = 103, .name = "Anvil", .order = 20},
      {.row = 104, .name = "Almanac", .tab = WareTab::Keys, .order = 5},
      {.row = 105, .name = "Lantern", .order = 10},
      {.row = 106, .name = "Thimble"},
      {.row = 107, .name = "Bucket", .order = 20},
      {.row = 108, .name = "Thread", .tab = WareTab::Crafting, .order = 1},  // on the first ones' shelf, but behind them
  };
  const auto rows = [&] {
    std::vector<std::uint32_t> out;
    for (const Wares::Good& g : s.w.goods()) out.push_back(g.row);
    return out;
  };
  using Rows = std::vector<std::uint32_t>;
  const Rows shop{101, 102, 103, 105, 106, 107, 108, 104}, game{105, 103, 107, 101, 102, 106, 108, 104};
  Wares::Kinds goods{}, weapons{};
  goods[static_cast<std::size_t>(ItemKind::Goods)] = true;
  weapons[static_cast<std::size_t>(ItemKind::Weapon)] = true;
  s.w.ordered(weapons);
  s.w.open(101, 108, "Someone", s.now);
  s.run(200);
  CHECK(rows() == shop);  // theirs is not one of those
  auto notes = s.w.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].odd == 1);
  CHECK(notes[0].bare == 1);
  SUBCASE("found out, and taken back") {
    s.w.ordered(goods);
    CHECK(rows() == game);
    s.w.ordered(weapons);
    CHECK(rows() == shop);
  }
  SUBCASE("found out before they are shown") {
    s.w.ordered(goods);
    CHECK(rows() == game);  // those of one number, and those with none, as the shop has them; the last behind
    s.w.show(true, s.now);
    s.run(1'000);
    CHECK(rows() == game);
    s.w.ordered({});  // what is on the screen stays there
    CHECK(rows() == game);
  }
  SUBCASE("found out while they are shown") {
    s.w.show(true, s.now);
    s.run(1'000);
    s.w.ordered(goods);
    s.run(20'000);  // and read again in between
    CHECK(rows() == shop);
    s.w.show(false, s.now);
    s.w.ordered(goods);
    CHECK(rows() == game);
  }
}

TEST_CASE("wares: the player's own things of a kind with no number to sort by go by their own numbers, tab after tab") {
  std::vector<Wares::Good> goods;
  const auto have = [&goods](ItemKind kind, WareTab tab, std::uint32_t number, std::uint32_t order = 0) {
    Wares::Good g;
    g.at = static_cast<std::uint32_t>(goods.size());  // as the game's list of what they carry has them
    g.row = 0x9000'0000 + g.at;
    g.thing = kind;
    g.tab = tab;
    g.number = number;
    if (order != 0) g.order = order;
    g.many = 1;
    goods.push_back(g);
  };
  have(ItemKind::Ash, WareTab::WarAshes, 30'200);
  have(ItemKind::Goods, WareTab::Tools, 900, 7);
  have(ItemKind::Ash, WareTab::WarAshes, 10'100);
  have(ItemKind::Goods, WareTab::Tools, 901, 3);
  have(ItemKind::Ash, WareTab::WarAshes, 30'200);  // the same once more
  have(ItemKind::Goods, WareTab::Tools, 20);       // one with no number, where the others have one
  have(ItemKind::Ash, WareTab::WarAshes, 20'000);
  Wares::Kinds ordered{};
  const auto now = [&] {
    Wares::put_in_order(goods, ordered);
    std::vector<std::uint32_t> out;
    for (const Wares::Good& g : goods) out.push_back(g.at);
    return out;
  };
  using Ats = std::vector<std::uint32_t>;
  CHECK(now() == Ats{5, 1, 3, 2, 6, 0, 4});
  ordered[static_cast<std::size_t>(ItemKind::Goods)] = true;
  CHECK(now() == Ats{3, 1, 5, 2, 6, 0, 4});
  // A merchant's stand as the shop has them.
  for (Wares::Good& g : goods) g.many = 0;
  CHECK(now() == Ats{3, 1, 5, 0, 2, 4, 6});
}

TEST_CASE("wares: what can't be known isn't told: no flag, no count, no name") {
  Stall s;
  s.answers = false;
  s.w.open(100, 199, "Tinker's wares", s.now);
  s.step();
  REQUIRE(s.asks.size() == 1);
  const auto good = [&](std::uint32_t row) {
    WaresTold t;
    t.ref = s.asks[0].ref;
    t.what = WaresTold::What::Good;
    t.row = row;
    t.price = 5;
    t.offered = true;
    REQUIRE(t.text.try_assign("Kettle"));
    return t;
  };
  WaresTold t = good(101);
  t.offered.reset();
  s.w.told(t, s.now);
  t = good(102);
  t.amount = 2;
  t.stock_flag = 77;
  s.w.told(t, s.now);
  t = good(103);
  t.got = WaresTold::Got::Unread;
  s.w.told(t, s.now);
  t = good(104);
  t.text = {};
  s.w.told(t, s.now);
  s.w.told(good(105), s.now);
  t = {};
  t.ref = s.asks[0].ref + 1;  // of another question
  s.w.told(t, s.now);
  CHECK(s.w.goods().empty());
  t.ref = s.asks[0].ref;
  s.w.told(t, s.now);
  REQUIRE(s.w.goods().size() == 1);
  CHECK(s.w.goods()[0].row == 105);
  const auto notes = s.w.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].unsure == 3);
  CHECK(notes[0].nameless == 1);
}

TEST_CASE("wares: a shop that can't be read is asked for again only while it is shown, and says so") {
  Stall s;
  s.answers = false;
  s.w.open(100, 199, "Tinker's wares", s.now);
  s.step();
  WaresTold t;
  t.ref = s.asks.at(0).ref;
  t.got = WaresTold::Got::Unread;
  s.w.told(t, s.now);
  s.run(10'000);
  CHECK(s.asks.size() == 1);
  s.w.show(true, s.now);
  s.step();
  CHECK(s.last().at("empty") == "The goods can't be read.");
  s.step();
  CHECK(s.asks.size() == 2);
  // And one that nobody answers, after a while.
  s.run(kWaresLateMs + 200);
  CHECK(s.asks.size() == 3);
  CHECK(s.w.notes().size() == 1);
}

TEST_CASE("wares: once closed the pictures leave the screen, and stand there at once the next time, as the words do") {
  Stall s;
  s.w.open(100, 199, "Tinker's wares", s.now);
  s.w.show(true, s.now);
  s.run(3000);
  const std::size_t sheets = s.sheets.size(), asked = s.pictures.size();
  s.w.show(false, s.now);
  s.step();
  REQUIRE(s.sheets.size() == sheets + 1);
  CHECK(s.sheets.back().rgba.empty());
  const auto notes = s.w.notes();
  REQUIRE(notes.size() == 2);
  CHECK(notes[1].what == "shown");
  CHECK(notes[1].words == 5);
  CHECK(notes[1].pictures == 4);
  CHECK(notes[1].blank == 1);
  CHECK(notes[1].turns == 0);
  // Shown again, all of it is there with the first body, and only what didn't come is asked for again.
  const std::size_t read = s.worded();
  s.w.show(true, s.now);
  s.step();
  const std::size_t bodies = s.bodies.size();
  REQUIRE(s.sheets.size() == sheets + 2);
  const json& rows = s.last().at("rows");
  CHECK(rows[0].at("picture") == 0);
  CHECK(rows[3].at("picture") == 3);
  for (const json& row : rows) CHECK(row.contains("note"));
  s.run(2000);
  CHECK(s.sheets.size() == sheets + 2);
  CHECK(s.bodies.size() == bodies);
  CHECK(s.pictures.size() == asked + 1);
  CHECK(s.pictures.back().icon == 11);
  CHECK(s.worded() == read);
  // Another merchant's same things, likewise.
  s.w.open(101, 103, "Another stall", s.now);
  s.w.show(true, s.now);
  s.step();
  s.step();
  CHECK(s.last().at("title") == "Another stall");
  CHECK(s.last().at("rows").size() == 3);
  for (const json& row : s.last().at("rows")) CHECK((row.contains("picture") && row.contains("note")));
  CHECK(s.pictures.size() == asked + 1);
  s.w.close(s.now);
  s.step();
  CHECK(s.sheets.back().rgba.empty());
  CHECK(s.w.goods().empty());
  CHECK(s.w.chosen("g101") == nullptr);
}

TEST_CASE("wares: a few pictures are asked for ahead, those of the open tab first, and after a turn the new tab's") {
  Stall s;
  s.things.clear();
  for (std::uint32_t i = 0; i < 60; ++i) {
    s.things.push_back({.row = 100 + i, .name = "Thing " + std::to_string(i),
                        .tab = i < 40 ? WareTab::Tools : WareTab::Head, .icon = 200 + i});
  }
  s.draws = false;
  s.w.open(100, 199, "Stall", s.now);
  s.run(200);
  s.w.show(true, s.now);
  CHECK_FALSE(s.w.soon());
  s.step();
  CHECK(s.w.soon());
  s.step();
  const auto icons = [&] {
    std::vector<std::uint32_t> out;
    for (const auto& p : s.pictures) out.push_back(p.icon);
    return out;
  };
  REQUIRE(s.pictures.size() == kWaresAtOnce);
  for (std::uint32_t i = 0; i < kWaresAtOnce; ++i) CHECK(icons()[i] == 200 + i);
  s.run(1000);
  CHECK(s.pictures.size() == kWaresAtOnce);  // nothing more before one has come
  s.w.turn("armour");
  s.draws = true;
  s.at_once = 1;
  s.step();
  s.step();
  s.step();
  REQUIRE(s.pictures.size() == kWaresAtOnce + 2);
  CHECK(icons()[kWaresAtOnce] == 240);
  CHECK(icons()[kWaresAtOnce + 1] == 241);
  s.at_once = 100;
  s.run(1000);
  auto all = icons();
  CHECK(all.size() == 60);
  std::ranges::sort(all);
  CHECK(std::ranges::adjacent_find(all) == all.end());  // each once
  CHECK_FALSE(s.w.soon());
}

TEST_CASE("wares: a picture that comes once the goods are put away is kept, and one that nobody asked for isn't") {
  Stall s;
  s.draws = false;
  s.w.open(100, 199, "Stall", s.now);
  s.w.show(true, s.now);
  s.step();
  s.step();
  REQUIRE(s.queue.size() == 5);
  const std::size_t sheets = s.sheets.size();
  s.w.show(false, s.now);
  s.draws = true;
  s.step();
  CHECK(s.queue.empty());
  CHECK(s.sheets.size() == sheets);
  s.w.drawn(77, Stall::plain(64, 1), s.now);
  s.w.drawn(0, Stall::plain(64, 1), s.now);
  s.w.show(true, s.now);
  s.step();
  CHECK(s.sheets.size() == sheets + 1);
  CHECK(s.last().at("rows")[0].contains("picture"));
  s.run(500);
  CHECK(s.pictures.size() == 5);  // that there is none of 11 has come meanwhile
  // What wasn't given out yet when it closed is asked for anew.
  Stall t;
  t.w.open(100, 199, "Stall", t.now);
  t.run(200);
  t.w.show(true, t.now);
  t.w.tick(t.now);
  t.w.show(false, t.now);
  CHECK_FALSE(t.w.picture());
  t.w.show(true, t.now);
  t.run(500);
  CHECK(t.pictures.size() == 5);
}

TEST_CASE("wares: a thing of which no words came is asked for once more the next time that it is shown") {
  Stall s;
  s.words = false;
  s.w.open(101, 103, "Stall", s.now);
  s.w.show(true, s.now);
  s.run(3000);
  CHECK(s.worded() == 3);
  CHECK_FALSE(s.last().at("rows")[0].contains("note"));
  s.w.show(false, s.now);
  s.words = true;
  s.w.show(true, s.now);
  s.run(3000);
  CHECK(s.worded() == 6);
  for (const json& row : s.last().at("rows")) CHECK(row.contains("note"));
}

TEST_CASE("wares: with a slow reader the sheets come at longer and longer intervals, and after a turn soon again") {
  for (const bool turns : {false, true}) {
    Stall s;
    s.things.clear();
    for (std::uint32_t i = 0; i < 200; ++i) s.things.push_back({.row = 100 + i, .name = "Thing", .icon = 200 + i});
    s.w.open(100, 299, "Stall", s.now);
    s.run(3'000);
    s.w.show(true, s.now);
    std::vector<std::uint64_t> at;  // of each sheet, in ms from the first
    std::uint64_t first = 0;
    for (std::uint32_t i = 0; i < 620; ++i) {
      s.at_once = i % 3 == 0 ? 1 : 0;
      if (turns && i == 420) s.w.turn("tools");
      const std::size_t before = s.sheets.size();
      s.step();
      if (s.sheets.size() == before) continue;
      if (first == 0) first = s.now;
      at.push_back(s.now - first);
    }
    CHECK(s.pictures.size() == 200);
    for (const json& row : s.last().at("rows")) CHECK(row.contains("picture"));
    const std::vector<std::uint64_t> wanted = {0, 500, 1'500, 3'500, 7'500, 11'500, 15'500, 19'500};
    REQUIRE(at.size() > wanted.size());
    for (std::size_t i = 0; i < wanted.size(); ++i) CHECK(at[i] - wanted[i] <= 300);
    CHECK(at.size() == (turns ? 13 : 11));  // the last once all of them were there
  }
}

TEST_CASE("wares: while nothing comes but words the list is told anew once in a while, and the words have a bound") {
  Stall s;
  s.things.clear();
  for (std::uint32_t i = 0; i < 2'200; ++i) s.things.push_back({.row = 1'000 + i, .name = "Thing"});
  const auto look = [&](std::uint32_t shop, std::uint32_t slow = 0) {
    s.w.open(1'000 + 200 * shop, 1'199 + 200 * shop, "Stall", s.now);
    s.run(200);
    s.slow = slow;
    s.w.show(true, s.now);
    const std::size_t before = s.worded();
    s.run(6'000);
    for (const json& row : s.last().at("rows")) REQUIRE(row.contains("note"));
    s.slow = 0;
    return s.worded() - before;
  };
  CHECK(look(0, 7) == 200);
  // As many things' as one question takes, and a body each second for answers that come each 400 ms.
  CHECK(std::ranges::count(s.asks, WaresAsk::Kind::Words, &WaresAsk::kind) == 7);
  CHECK(s.bodies.size() >= 4);
  CHECK(s.bodies.size() <= 6);
  CHECK(look(1) == 200);
  CHECK(look(0) == 0);
  for (std::uint32_t i = 2; i < 10; ++i) CHECK(look(i) == 200);
  CHECK(look(0) == 0);
  static_assert(kWaresWords > 2'000 && kWaresWords < 2'200);
  CHECK(look(10) == 200);
  CHECK(look(0) == 200);
}

TEST_CASE("wares: the pictures kept have a bound: those longest not wanted go, and never one of the goods shown") {
  Stall s;
  s.things.clear();
  s.side = kWaresCell;
  for (std::uint32_t i = 0; i < 600; ++i) s.things.push_back({.row = 1000 + i, .name = "Thing", .icon = 2000 + i});
  const auto look = [&](std::uint32_t shop) {
    const std::size_t before = s.pictures.size();
    s.w.open(1000 + 200 * shop, 1199 + 200 * shop, "Stall", s.now);
    s.run(500);
    s.w.show(true, s.now);
    s.run(2000);
    for (const json& row : s.last().at("rows")) REQUIRE(row.contains("picture"));
    return s.pictures.size() - before;
  };
  constexpr std::size_t kRoom = kWaresKept / (std::size_t{4} * kWaresCell * kWaresCell);  // 512
  CHECK(look(0) == 200);
  CHECK(look(1) == 200);
  CHECK(look(0) == 0);
  CHECK(look(2) == 200);
  CHECK(look(2) == 0);
  CHECK(look(0) == 0);
  CHECK(look(1) == 600 - kRoom);  // the one longest away
  CHECK(look(0) == 0);
  CHECK(look(1) == 0);
  CHECK(look(2) == 600 - kRoom);  // for which the first's had to go, though the second's came in later
  CHECK(look(1) == 0);
}

TEST_CASE("wares: another merchant's pictures never stand under the numbers of the one before") {
  Stall s;
  s.w.open(100, 103, "One", s.now);
  s.w.show(true, s.now);
  s.run(2000);
  const std::size_t before = s.sheets.size();
  s.w.open(106, 106, "Two", s.now);
  s.w.show(true, s.now);
  s.things[5].icon = 12;
  s.run(2000);
  REQUIRE(s.sheets.size() >= before + 2);
  CHECK(s.sheets[before].rgba.empty());
  CHECK(s.sheets.back().rgba[4 * (64 * s.sheets.back().width + 64)] == 12);
  CHECK(s.last().at("title") == "Two");
}

TEST_CASE("wares: more goods come up for sale while it is open: a sheet with new numbers comes after the old is gone") {
  Stall s;
  s.things = {{.row = 101, .name = "One", .icon = 1}};
  for (std::uint32_t i = 2; i < 8; ++i) {
    s.things.push_back({.row = 100 + i, .name = "Thing " + std::to_string(i), .icon = i + 20, .offered = false});
  }
  s.w.open(100, 199, "Stall", s.now);
  s.w.show(true, s.now);
  s.run(1000);
  REQUIRE(s.sheets.size() == 1);
  CHECK(s.sheets[0].width == kWaresCell);
  for (Thing& t : s.things) t.offered = true;
  s.run(kWaresLookMs + 3000);
  REQUIRE(s.sheets.size() >= 3);
  CHECK(s.sheets[1].rgba.empty());
  CHECK(s.sheets.back().width == 3 * kWaresCell);
  for (const json& row : s.last().at("rows")) CHECK(row.contains("picture"));
}

TEST_CASE("wares: a body is never longer than GraceUI takes, and a word's cut stands at a sentence's end") {
  CHECK(cut_words("Short.", 400) == "Short.");
  CHECK(cut_words("One is here. Two is there. Three goes on and on", 30) == "One is here. Two is there.");
  CHECK(cut_words("no end in sight at all", 10) == "no end in\xE2\x80\xA6");
  CHECK(cut_words("\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9", 4) == "\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9");
  CHECK(cut_words("\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9", 4) == "\xC3\xA9\xC3\xA9\xC3\xA9\xE2\x80\xA6");
  CHECK(ware_sold(0b1000'0000, 1) == 1);
  CHECK(ware_sold(0b0100'0000, 1) == 0);  // another's flag
  CHECK(ware_sold(0b0100'0000, 3) == 2);
  CHECK(ware_sold(0b1111'1111, 5) == 5);

  Stall s;
  s.answers = false;
  s.w.open(1, 200, "Stall", s.now);
  s.step();
  for (std::uint32_t i = 1; i <= proto::kWaresMost; ++i) {
    WaresTold t;
    t.ref = s.asks[0].ref;
    t.what = WaresTold::What::Good;
    t.row = t.number = i;
    t.thing = ItemKind::Goods;
    t.price = 100;
    t.offered = true;
    REQUIRE(t.text.try_assign(std::string(60, 'n')));
    s.w.told(t, s.now);
  }
  WaresTold end;
  end.ref = s.asks[0].ref;
  s.w.told(end, s.now);
  s.w.show(true, s.now);
  std::size_t most = 0;
  for (std::size_t i = 0; i < 900; ++i) {
    s.now += 100;
    s.w.tick(s.now);
    if (const auto a = s.w.ask(); a && a->kind == WaresAsk::Kind::Words) {
      WaresTold t;
      t.ref = a->ref;
      t.what = WaresTold::What::Long;
      REQUIRE(t.text.try_assign(std::string(390, 'w')));
      for (t.row = 0; t.row < a->how_many + 1; ++t.row) s.w.told(t, s.now);  // one of them about nothing that was asked
      t.what = WaresTold::What::End;
      s.w.told(t, s.now);
    } else if (a) {
      WaresTold t;
      t.ref = a->ref;
      t.got = WaresTold::Got::Unread;
      s.w.told(t, s.now);
    }
    if (const auto b = s.w.body()) most = std::max(most, b->size());
  }
  CHECK(most <= kWaresBytes);
  CHECK(most > kWaresBytes / 2);
  CHECK(s.w.goods().size() == proto::kWaresMost);
}

TEST_CASE("wares: names too long for one body leave the last goods out of it, not the grid") {
  Stall s;
  s.things.clear();
  std::string name;
  for (int c = 0; c < 200; ++c) name += "\u3042";  // three bytes each
  for (std::uint32_t i = 1; i <= proto::kWaresMost; ++i) s.things.push_back({.row = i, .name = name});
  s.w.open(1, 400, "A shop", s.now);
  s.w.show(true, s.now);
  s.run(1000);
  REQUIRE(s.w.goods().size() == proto::kWaresMost);
  for (const json& b : s.bodies) CHECK(b.dump(-1, ' ', false).size() <= kWaresBytes);
  const auto rows = s.last().at("rows").size();
  CHECK(rows > 80);
  CHECK(rows < proto::kWaresMost);
}

TEST_CASE(
    "wares: what goes in one go: of the shop all with its price, of the player's own only what they have to spare") {
  Stall s;
  CHECK(for_sale(s.w).empty());
  // The rows whose button does something else than the rest's.
  const auto marked = [&](bool as) {
    std::vector<std::string> out;
    for (const json& row : s.last().at("rows"))
      if (row.contains("here") && row["here"] == as) out.push_back(row["id"]);
    std::ranges::sort(out);
    return out;
  };
  using Ids = std::vector<std::string>;
  s.w.open(100, 199, "Tinker's wares", s.now);
  s.w.show(true, s.now);
  s.run(1'000);
  CHECK(marked(false) == Ids{"g106"});
  CHECK(marked(true).empty());
  // The bell is paid with something else, so it has no price in runes; the note and the hood aren't for sale.
  using Now = std::vector<core::WareNow>;
  auto now = for_sale(s.w);  // in the order of the screen, which is no matter here
  std::ranges::sort(now, {}, &core::WareNow::ware);
  CHECK(now == Now{{101, 40}, {102, 5}, {103, 2000}, {106, 0}});
  s.w.close(s.now);
  CHECK(for_sale(s.w).empty());
  CHECK(own_for_sale(s.w).empty());
  s.w.open_own({}, s.now);
  Wares::Good kettle;
  kettle.row = 7;
  kettle.thing = ItemKind::Goods;
  kettle.tab = proto::WareTab::Tools;
  kettle.name = "Copper kettle";
  kettle.price = 4;
  kettle.many = 2;
  std::vector<Wares::Good> theirs{kettle};
  const auto with = [&](std::uint32_t row, auto&& change) {
    Wares::Good g = kettle;
    g.row = row;
    g.number = row;
    change(g);
    theirs.push_back(g);
  };
  with(8, [](Wares::Good& g) { g.many = 1; });
  with(9, [](Wares::Good& g) { g.worn = std::nullopt; });
  with(10, [](Wares::Good& g) { g.worn = true; });
  with(11, [](Wares::Good& g) { g.twin = true; });
  with(12, [](Wares::Good& g) { g.level = 1; });
  with(13, [](Wares::Good& g) { g.price = 0; });
  with(14, [](Wares::Good& g) { g.price = -1; });
  with(15, [](Wares::Good& g) { g.tab = proto::WareTab::Melee; });
  with(16, [](Wares::Good& g) { g.tab = std::nullopt; });
  with(17, [](Wares::Good& g) { g.tab = proto::WareTab::Crafting; });
  with(18, [](Wares::Good& g) { g.tab = proto::WareTab::Upgrading; });
  with(19, [](Wares::Good& g) { g.price = 90; });
  s.w.own(theirs, theirs.size(), true, s.now);
  s.w.show(true, s.now);
  s.run(500);
  CHECK(for_sale(s.w).empty());
  auto own = own_for_sale(s.w);
  std::ranges::sort(own, {}, &core::WareNow::ware);
  CHECK(own == Now{{7, 4}, {19, 90}});
  CHECK(marked(true) == Ids{"g19", "g7"});
  CHECK(marked(false).empty());
}
