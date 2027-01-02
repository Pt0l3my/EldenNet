// What the player carries as GraceUI's grid (own_goods.hpp, and wares.hpp for what is seen of it): the names as they come
// in, what is left out, more goods than one list holds, and their pictures. The things are invented.
#include <doctest.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/shell/own_goods.hpp"
#include "en/shell/wares.hpp"

using namespace en;
using namespace en::shell;
using nlohmann::json;
using proto::ItemKind;
using proto::WareTab;
using proto::WareThing;
using proto::WaresAsk;
using proto::WaresTold;

namespace {

// What the game's tables say of a thing.
struct Row {
  std::string name;
  std::optional<WareTab> tab = WareTab::Tools;
  std::uint32_t icon = 0;
  std::optional<std::int32_t> sell = 10;
  bool read = true;
};

WareThing tool(std::uint32_t number) { return {ItemKind::Goods, number}; }

constexpr Wares::Kinds kAll{true, true, true, true, true}, kNone{};

struct Sack {
  OwnGoods own;
  Wares w;
  std::map<std::pair<ItemKind, std::uint32_t>, Row> tables;
  std::vector<Carried> all;
  std::uint64_t now = 1'000;
  std::vector<WaresAsk> asks;
  std::vector<std::uint32_t> pictures;  // asked for
  std::vector<json> bodies;
  std::vector<OwnGoods::Note> notes;
  std::optional<WareSheet> sheet;
  bool answers = true, ready = true;

  void add(const WareThing& thing, Row row, std::uint32_t many = 1, std::optional<bool> worn = false) {
    tables[{thing.kind, proto::item_name_id(thing.kind, thing.number)}] = std::move(row);
    all.push_back({thing, 500 + static_cast<std::uint32_t>(all.size()), many, worn});
  }
  void tell(const WaresAsk& a) {
    WaresTold end;
    end.ref = a.ref;
    if (!ready) {
      end.got = WaresTold::Got::Unread;
    } else if (a.kind == WaresAsk::Kind::Things) {
      REQUIRE(a.how_many != 0);
      for (std::uint32_t i = 0; i < a.how_many; ++i) {
        const WareThing& x = a.some[i];
        const Row& r = tables.at({x.kind, proto::item_name_id(x.kind, x.number)});
        WaresTold t;
        t.what = WaresTold::What::Good;
        t.ref = a.ref;
        t.row = i;
        t.got = r.read ? WaresTold::Got::Read : WaresTold::Got::Unread;
        t.thing = x.kind;
        t.number = x.number;
        t.tab = r.tab;
        if (r.icon != 0) t.icon = r.icon;
        t.sell = r.sell;
        REQUIRE(t.text.try_assign(r.name));
        give(t);
      }
    } else {
      REQUIRE(a.how_many != 0);
      for (std::uint32_t i = 0; i < a.how_many; ++i) {
        WaresTold t;
        t.what = WaresTold::What::Short;
        t.ref = a.ref;
        t.row = i;
        REQUIRE(t.text.try_assign("Words of " + std::to_string(a.some[i].number) + "."));
        give(t);
      }
    }
    give(end);
  }
  void give(const WaresTold& t) {
    own.told(t, now);
    w.told(t, now);
  }
  void step(std::uint64_t ms = 50) {
    now += ms;
    for (const auto& a : {own.ask(), w.ask()}) {
      if (!a) continue;
      asks.push_back(*a);
      if (answers) tell(*a);
    }
    own.tick(now);
    if (auto n = own.news()) w.own(std::move(n->goods), n->carried, n->whole, now);
    if (const auto n = own.note()) notes.push_back(*n);
    while (const auto p = w.picture()) {
      pictures.push_back(p->icon);
      w.drawn(p->ref, WarePicture{2, 2, marked(p->icon)}, now);
    }
    w.tick(now);
    if (auto s = w.sheet()) sheet = std::move(s);
    if (const auto b = w.body()) {
      bodies.push_back(json::parse(*b));
      for (const json& row : bodies.back().at("rows")) {  // no row ever has another's picture
        if (row.contains("picture")) CHECK(w.chosen(row.at("id").get<std::string>())->icon == icon_at(row.at("picture")));
      }
    }
  }
  void run(std::uint64_t ms) {
    for (const std::uint64_t end = now + ms; now < end;) step();
  }
  void open() {
    own.valued(kAll, kAll, now);
    own.open(now);
    w.open_own("", now);
    w.show(true, now);
    own.carried(all, now);
  }
  const json& last() {
    REQUIRE_FALSE(bodies.empty());
    return bodies.back();
  }
  // A picture that says which one it is.
  static std::string marked(std::uint32_t icon) {
    std::string one{static_cast<char>(icon & 0xFF), static_cast<char>(icon >> 8), '\x55', '\x7F'};
    return one + one + one + one;
  }
  std::uint32_t icon_at(std::size_t cell) const {
    const std::size_t across = sheet->width / kWaresCell, middle = (kWaresCell - 2) / 2;
    const std::size_t x = cell % across * kWaresCell + middle, y = cell / across * kWaresCell + middle;
    REQUIRE(y < sheet->height);
    const std::uint8_t* const p = sheet->rgba.data() + 4 * (y * sheet->width + x);
    REQUIRE(p[2] == 0x55);
    return p[0] | static_cast<std::uint32_t>(p[1]) << 8;
  }
};

std::vector<std::string> each(const json& list, const char* what) {
  std::vector<std::string> out;
  for (const json& x : list) out.push_back(x.at(what));
  return out;
}

}  // namespace

TEST_CASE("own goods: each thing is asked of the tables once, 32 at a time, and what is read already stands there") {
  Sack s;
  for (std::uint32_t i = 0; i < 70; ++i) s.add(tool(100 + i), {.name = "Spoon " + std::to_string(i)});
  s.all.push_back({tool(100), 900, 1, false});  // a second heap of the first
  s.all.insert(s.all.begin(), {tool(101), 901, 1, false});
  s.open();
  s.step();
  REQUIRE(s.asks.size() == 1);
  CHECK(s.asks[0].kind == WaresAsk::Kind::Things);
  CHECK((s.asks[0].ref & kOwnRefs) != 0);
  CHECK(s.asks[0].how_many == 32);
  CHECK(s.last().at("rows").size() == 34);  // the other heaps too
  CHECK(s.notes.empty());
  s.run(1'000);
  REQUIRE(s.last().at("rows").size() == 72);
  std::set<std::uint32_t> asked;
  std::size_t things = 0;
  for (const WaresAsk& a : s.asks) {
    if (a.kind != WaresAsk::Kind::Things) {
      CHECK(asked.size() == 70);  // their words only once all have their names
      continue;
    }
    for (std::uint32_t i = 0; i < a.how_many; ++i, ++things) asked.insert(a.some[i].number);
  }
  CHECK(things == 70);
  CHECK(asked.size() == 70);
  REQUIRE(s.notes.size() == 1);
  CHECK(s.notes[0].carried == 72);
  CHECK(s.notes[0].held == 72);
  CHECK(s.notes[0].asked == 70);
  // The same list again is nothing new, and asks for nothing.
  const std::size_t before = s.asks.size();
  s.own.carried(s.all, s.now);
  CHECK_FALSE(s.own.ask());
  CHECK_FALSE(s.own.news());
  s.run(30'000);
  CHECK(std::ranges::count(s.asks.begin() + static_cast<std::ptrdiff_t>(before), s.asks.end(), WaresAsk::Kind::Things,
                           &WaresAsk::kind) == 0);
}

TEST_CASE("own goods: how many, what one sells for, what is worn, and how often it was made stronger") {
  Sack s;
  s.add(tool(1), {.name = "Tin whistle", .sell = 1'250}, 14);
  s.add({ItemKind::Weapon, 2'000'007}, {.name = "Bread knife", .tab = WareTab::Melee, .sell = 300}, 1, true);
  s.add({ItemKind::Weapon, 2'000'100}, {.name = "Hot bread knife", .tab = WareTab::Melee, .sell = 400});
  s.add(tool(3), {.name = "Odd button", .sell = std::nullopt});
  s.add(tool(4), {.name = "Borrowed spade", .sell = -1});
  s.add(tool(5), {.name = "", .sell = 5});
  s.add(tool(6), {.name = "Blot", .read = false});
  s.add(tool(7), {.name = "Empty box", .sell = 0});
  s.add(tool(8), {.name = "None of them"}, 0);
  s.all.push_back({tool(7), 500, 1, false});  // with the whistle's own number
  s.w.held(40);
  s.open();
  s.run(500);
  const json& at = s.last();
  CHECK(at.at("title") == "Your goods");
  CHECK(each(at.at("rows"), "label") ==
        std::vector<std::string>{"Tin whistle", "Odd button", "Empty box", "Bread knife +7", "Hot bread knife"});
  const json& rows = at.at("rows");
  CHECK(rows[0].at("value") == "1,250");
  CHECK_FALSE(rows[0].contains("dear"));  // they are not to pay for it
  CHECK(rows[0].at("value_note") == "14");
  CHECK_FALSE(rows[1].contains("value"));
  CHECK(rows[1].at("facts") == json::array({{{"label", "Sells for"}, {"value", "not known"}}}));
  CHECK(rows[2].at("value") == "0");
  CHECK_FALSE(rows[2].contains("facts"));
  CHECK(rows[3].at("value") == "300");  // a stronger one sells as the plain one does
  CHECK(rows[3].at("facts") == json::array({{{"label", "In use"}, {"value", "now"}}}));
  CHECK(rows[4].at("value") == "400");
  CHECK(s.w.chosen("g501") != nullptr);
  CHECK(s.w.chosen("g501")->number == 2'000'007);
  REQUIRE(s.notes.size() == 1);
  const OwnGoods::Note& n = s.notes[0];
  CHECK(s.asks[0].how_many == 8);  // not the one they have none of
  CHECK(n.carried == 10);
  CHECK(n.held == 5);
  CHECK(n.unread == 1);
  CHECK(n.nameless == 1);
  CHECK(n.kept == 1);
  CHECK(n.twice == 1);
  CHECK(n.unsummed == 1);
  CHECK(n.worn == 1);
  CHECK(n.stronger == 1);
}

TEST_CASE("own goods: tables that can't be read yet, and a question that nobody answers, are asked again") {
  Sack s;
  s.add(tool(1), {.name = "Tin whistle"});
  s.ready = false;
  s.open();
  s.run(2'900);
  CHECK(s.asks.size() == 1);
  CHECK(s.last().at("rows").empty());
  CHECK(s.last().at("empty") == "Looking...");
  // A new list doesn't hurry it.
  s.add(tool(2), {.name = "Odd button", .sell = std::nullopt});
  s.own.carried(s.all, s.now);
  s.step();
  CHECK(s.asks.size() == 1);
  s.run(1'000);
  CHECK(s.asks.size() == 2);
  s.answers = false;
  s.ready = true;
  s.run(3'000);
  REQUIRE(s.asks.size() == 3);
  const WaresAsk late = s.asks.back();
  s.run(14'000);
  CHECK(s.asks.size() == 3);
  s.run(2'000);
  REQUIRE(s.asks.size() == 4);
  CHECK(s.asks[3].kind == WaresAsk::Kind::Things);
  s.tell(late);  // while the newer one is under way
  s.run(500);
  CHECK(s.last().at("rows").empty());
  s.tell(s.asks[3]);
  s.run(500);
  CHECK(s.last().at("rows").size() == 2);

  // Nor is an answer taken for a list that was put away and asked for anew.
  Sack t;
  t.add(tool(1), {.name = "Tin whistle"});
  t.answers = false;
  t.open();
  t.step();
  const WaresAsk before = t.asks.back();
  t.own.close();
  t.w.close(t.now);
  t.open();
  t.step();
  CHECK(t.asks.back().kind == WaresAsk::Kind::Things);
  CHECK(t.asks.back().ref != before.ref);
  t.tell(before);
  t.run(500);
  CHECK(t.last().at("rows").empty());
}

TEST_CASE("own goods: nothing is said about selling of a kind whose sums aren't known to be ones") {
  Sack s;
  s.add(tool(1), {.name = "Tin whistle", .sell = 1'250});
  s.add(tool(2), {.name = "Borrowed spade", .sell = -1});
  s.add({ItemKind::Weapon, 2'000'000}, {.name = "Bread knife", .tab = WareTab::Melee, .sell = -1});
  s.open();
  s.run(300);
  CHECK(each(s.last().at("rows"), "label") == std::vector<std::string>{"Tin whistle"});
  s.own.valued({false, true, true, true, true}, kAll, s.now);
  s.run(300);
  CHECK(each(s.last().at("rows"), "label") == std::vector<std::string>{"Tin whistle", "Borrowed spade"});
  CHECK_FALSE(s.last().at("rows")[0].contains("value"));
  CHECK(s.last().at("rows")[0].at("facts")[0].at("value") == "not known");
  // That stays so for the next time too.
  s.own.close();
  s.own.open(s.now);
  s.own.carried(s.all, s.now);
  s.run(300);
  CHECK(s.notes.back().unsummed == 2);
}

TEST_CASE("own goods: until it is known of a kind whether its things can be sold they wait, but not for ever") {
  const auto sack = [] {
    Sack s;
    s.add(tool(1), {.name = "Tin whistle", .sell = 1'250});
    s.add(tool(2), {.name = "Borrowed spade", .sell = -1});
    s.add({ItemKind::Weapon, 2'000'007}, {.name = "Bread knife", .tab = WareTab::Melee, .sell = std::nullopt});
    return s;
  };
  Sack s = sack();
  s.open();
  s.own.valued(kNone, {false, true, false, false, false}, s.now);  // nothing is known of goods yet
  s.run(2'000);
  CHECK(each(s.last().at("rows"), "label") == std::vector<std::string>{"Bread knife +7"});
  CHECK(s.notes.empty());  // not all of it is known
  s.own.valued({true, false, false, false, false}, {true, true, false, false, false}, s.now);
  s.run(300);
  CHECK(each(s.last().at("rows"), "label") == std::vector<std::string>{"Tin whistle", "Bread knife +7"});
  REQUIRE(s.notes.size() == 1);
  CHECK(s.notes[0].kept == 1);
  CHECK(s.notes[0].unjudged == 0);
  s.own.close();  // and that is known from then on
  s.own.open(s.now);
  s.own.carried(s.all, s.now);
  const auto news = s.own.news();
  REQUIRE(news);
  CHECK(news->goods.size() == 2);

  Sack t = sack();
  t.open();
  t.own.valued(kNone, kNone, t.now);
  t.run(kOwnWaitMs - 200);
  CHECK(t.last().at("rows").empty());
  CHECK(t.last().at("empty") == "Looking...");
  t.run(600);
  CHECK(t.last().at("rows").size() == 3);  // as they stand, with no word about a sum
  REQUIRE(t.notes.size() == 1);
  CHECK(t.notes[0].unjudged == 3);
  CHECK(t.notes[0].unsummed == 3);
  // It was waited for once; and when the word comes after all, it holds.
  t.own.close();
  t.w.close(t.now);
  t.own.valued(kNone, kNone, t.now);
  t.own.open(t.now);
  t.w.open_own("", t.now);
  t.w.show(true, t.now);
  t.own.carried(t.all, t.now);
  t.run(300);
  CHECK(t.last().at("rows").size() == 3);
  t.own.valued({true, false, false, false, false}, {true, false, false, false, false}, t.now);
  t.run(300);
  CHECK(each(t.last().at("rows"), "label") == std::vector<std::string>{"Tin whistle", "Bread knife +7"});
}

TEST_CASE("own goods: what was read once stands there at once the next time, and the rest is asked for again") {
  Sack s;
  for (std::uint32_t i = 0; i < 90; ++i) s.add(tool(100 + i), {.name = "Spoon " + std::to_string(i), .icon = 1 + i});
  s.add(tool(7), {.name = "Blot", .read = false});
  s.open();
  s.run(8'000);
  REQUIRE(s.last().at("rows").size() == 90);
  s.own.close();
  s.w.close(s.now);
  s.step();
  s.all.erase(s.all.begin());  // sold meanwhile
  s.add(tool(300), {.name = "New spoon", .icon = 400});  // and found
  s.all.back().one = 9'000;
  s.tables.at({ItemKind::Goods, 7}).read = true;
  const std::size_t asks = s.asks.size(), pictures = s.pictures.size(), bodies = s.bodies.size();
  s.open();
  s.step();
  s.step();
  REQUIRE(s.bodies.size() > bodies);
  CHECK(s.bodies[bodies].at("rows").size() >= 89);
  for (const json& row : s.bodies.back().at("rows")) {
    if (row.at("label") == "New spoon" || row.at("label") == "Blot") continue;
    CHECK((row.contains("picture") && row.contains("note")));
  }
  s.run(3'000);
  CHECK(s.last().at("rows").size() == 91);
  REQUIRE(s.asks.size() == asks + 2);  // the two things, and then their words
  CHECK(s.asks[asks].kind == WaresAsk::Kind::Things);
  CHECK(s.asks[asks].how_many == 2);
  CHECK(s.asks[asks + 1].kind == WaresAsk::Kind::Words);
  CHECK(s.asks[asks + 1].how_many == 2);
  CHECK(s.pictures.size() == pictures + 1);
  CHECK(s.pictures.back() == 400);
}

TEST_CASE("own goods: the pictures of what is seen first come first, then the other tabs' signs, and then the rest") {
  Sack s;
  for (std::uint32_t i = 0; i < 50; ++i) s.add(tool(100 + i), {.name = "Spoon " + std::to_string(i), .icon = 1 + i});
  s.add({ItemKind::Weapon, 1'000'000}, {.name = "Knife", .tab = WareTab::Melee, .icon = 90});
  s.add({ItemKind::Weapon, 1'000'100}, {.name = "Fork", .tab = WareTab::Melee, .icon = 91});
  for (std::uint32_t i = 0; i < 200; ++i) {
    s.add({ItemKind::Armour, 1'000'000 + 1000 * i}, {.name = "Hat " + std::to_string(i), .tab = WareTab::Head, .icon = 300 + i});
  }
  s.open();
  s.w.show(false, s.now);
  s.run(3'000);
  REQUIRE(s.pictures.empty());
  s.w.show(true, s.now);
  s.run(3'000);
  REQUIRE(s.pictures.size() == 52);  // no other tab's but its sign
  CHECK(s.pictures[kWaresSeen - 1] == kWaresSeen);
  CHECK(s.pictures[kWaresSeen] == 90);
  CHECK(s.pictures[kWaresSeen + 1] == 300);
  CHECK(s.pictures[kWaresSeen + 2] == kWaresSeen + 1);
  CHECK(s.pictures.back() == 50);
}

TEST_CASE("own goods: as more of them come in no cell moves, and the sheet on the screen is never taken away for it") {
  Sack s;
  for (std::uint32_t i = 0; i < 180; ++i) s.add(tool(100 + i), {.name = "Spoon " + std::to_string(i), .icon = 1 + i});
  s.open();
  std::map<std::string, int> cell;
  std::uint32_t sheets = 0;
  for (int i = 0; i < 200; ++i) {
    s.sheet.reset();
    s.now += 50;
    for (const auto& a : {s.own.ask(), s.w.ask()}) {
      if (a) s.tell(*a);
    }
    s.own.tick(s.now);
    if (auto n = s.own.news()) s.w.own(std::move(n->goods), n->carried, n->whole, s.now);
    while (const auto p = s.w.picture()) s.w.drawn(p->ref, WarePicture{2, 2, Sack::marked(p->icon)}, s.now);
    s.w.tick(s.now);
    if (const auto sheet = s.w.sheet()) {
      ++sheets;
      CHECK_FALSE(sheet->rgba.empty());
      CHECK(sheet->width == kWaresAcross * kWaresCell);
    }
    if (const auto b = s.w.body()) {
      const json body = json::parse(*b);
      for (const json& row : body.at("rows")) {
        if (!row.contains("picture")) continue;
        const auto [at, first] = cell.emplace(row.at("id"), row.at("picture"));
        CHECK(at->second == row.at("picture"));
      }
    }
  }
  CHECK(cell.size() == 180);
  CHECK(sheets >= 1);
}

TEST_CASE("own goods: what is left to the player's own hand, for no trader gives a thing back") {
  Sack s;
  const WareThing knife{ItemKind::Weapon, 2'000'000}, twin{ItemKind::Weapon, 3'000'000};
  s.add(tool(1), {.name = "Tin whistle", .sell = 5}, 7);
  s.add(tool(2), {.name = "Borrowed spade", .sell = 0});
  s.add(tool(3), {.name = "Odd button", .sell = std::nullopt});
  s.add(knife, {.name = "Bread knife", .tab = WareTab::Melee, .sell = 100}, 1, true);
  s.add({ItemKind::Weapon, 2'000'004}, {.name = "Bread knife", .tab = WareTab::Melee, .sell = 100});
  s.add(twin, {.name = "Butter knife", .tab = WareTab::Melee, .sell = 100});
  s.add(twin, {.name = "Butter knife", .tab = WareTab::Melee, .sell = 100});
  // The same number of another kind is another thing.
  s.add({ItemKind::Armour, 3'000'000}, {.name = "Tea cosy", .tab = WareTab::Head, .sell = 1});
  s.add({ItemKind::Talisman, 4}, {.name = "Lucky thimble", .tab = WareTab::Talismans, .sell = 50}, 1, std::nullopt);
  s.open();
  std::optional<OwnGoods::News> news;
  while (const auto a = s.own.ask()) s.tell(*a);
  while (auto n = s.own.news()) news = std::move(n);
  REQUIRE(news);
  REQUIRE(news->whole);
  std::vector<ByHand> how;
  for (const Wares::Good& g : news->goods) how.push_back(by_hand(g));
  CHECK(how == std::vector{ByHand::None, ByHand::Nothing, ByHand::Unsummed, ByHand::Worn, ByHand::Stronger, ByHand::Twin,
                           ByHand::Twin, ByHand::None, ByHand::MayBeWorn});
  const auto note = s.own.note();
  REQUIRE(note);
  CHECK(note->by_hand == 7);
  CHECK(note->worn == 1);
  CHECK(note->may_be_worn == 1);
  // One of the two gone: the other can be told from all else.
  s.all.erase(s.all.begin() + 5);
  s.own.carried(s.all, s.now);
  news = s.own.news();
  REQUIRE(news);
  CHECK(by_hand(news->goods.at(5)) == ByHand::None);
  CHECK(to_string(ByHand::Twin) == "twin");
}

namespace {

// The list as the game's thread tells it.
struct Asked {
  OwnList list;
  std::uint64_t now = 1'000;

  std::optional<WaresAsk> tick(std::uint64_t ms = 0) {
    now += ms;
    list.tick(now);
    return list.ask();
  }
  static std::vector<Carried> things(std::uint32_t n) {
    std::vector<Carried> out;
    for (std::uint32_t i = 0; i < n; ++i) out.push_back({tool(10 + i), 900 + i, 1 + i % 3, i % 7 == 0});
    return out;
  }
  void parts(std::uint32_t ref, const std::vector<Carried>& all, std::size_t lose = ~std::size_t{0}) {
    WaresTold t;
    for (std::size_t at = 0, part = 0; at < all.size(); ++part) {
      t = {};
      t.what = WaresTold::What::Own;
      t.ref = ref;
      t.got = WaresTold::Got::Read;
      t.row = static_cast<std::uint32_t>(at);
      while (at < all.size() && proto::put_own(t, all[at])) ++at;
      if (part != lose) list.told(t, now);
    }
  }
  void end(std::uint32_t ref, std::size_t n, proto::OwnMiss miss = proto::OwnMiss::None) {
    WaresTold t;
    t.ref = ref;
    t.got = miss == proto::OwnMiss::None ? WaresTold::Got::Read : WaresTold::Got::Unread;
    t.row = static_cast<std::uint32_t>(n);
    t.number = static_cast<std::uint32_t>(miss);
    list.told(t, now);
  }
};

}  // namespace

TEST_CASE("own list: read once when the goods are opened, and again and again only while they are shown") {
  Asked a;
  CHECK_FALSE(a.tick());  // nobody wants it
  a.list.open(a.now);
  const auto first = a.tick();
  REQUIRE(first);
  CHECK(first->kind == WaresAsk::Kind::Own);
  CHECK((first->ref & kListRefs) != 0);
  CHECK((first->ref & kOwnRefs) == 0);
  CHECK_FALSE(a.tick(100));  // one question at a time
  const auto all = Asked::things(130);  // in three parts
  a.parts(first->ref, all);
  CHECK_FALSE(a.list.list());  // not before its end
  a.now += 40;
  a.end(first->ref, all.size());
  CHECK(a.list.list() == all);
  CHECK_FALSE(a.list.list());
  const auto note = a.list.note();
  REQUIRE(note);
  CHECK(note->read);
  CHECK(note->things == 130);
  CHECK(note->ms == 140);
  CHECK_FALSE(a.tick(60'000));  // nobody sees it
  a.list.shown(true);
  const auto second = a.tick();
  REQUIRE(second);
  CHECK(second->ref != first->ref);
  a.parts(first->ref, all);  // an answer to the one before is nobody's
  a.end(first->ref, all.size());
  CHECK_FALSE(a.list.list());
  a.end(second->ref, 0);  // everything sold
  REQUIRE(a.list.list() == std::vector<Carried>{});
  CHECK_FALSE(a.list.note());  // read as before: nothing new for the log
  CHECK_FALSE(a.tick(kWaresLookMs - 1));
  a.list.open(a.now);  // as every step does, and it is open
  CHECK_FALSE(a.tick());
  CHECK(a.tick(1));
  a.list.close();
  CHECK_FALSE(a.tick(60'000));
}

TEST_CASE("own list: once more, seen or not, and told with the time at which its reading began") {
  Asked a;
  a.list.open(a.now);
  const auto first = a.tick();
  REQUIRE(first);
  const std::uint64_t at = a.now;
  a.list.again();  // while one is under way: after it
  CHECK_FALSE(a.tick(200));
  a.end(first->ref, 0);
  CHECK(a.list.begun_ms() == at);
  const auto second = a.tick();
  REQUIRE(second);
  const std::uint64_t then = a.now;
  CHECK(then > at);
  a.now += 90;
  CHECK(a.list.begun_ms() == at);  // the newest that was read whole
  a.end(second->ref, 0);
  CHECK(a.list.begun_ms() == then);
  CHECK_FALSE(a.tick(60'000));  // once, for nobody sees it
}

TEST_CASE("own list: an answer that comes too late, in part or whole, is nobody's") {
  Asked a;
  a.list.open(a.now);
  const auto one = a.tick();
  REQUIRE(one);
  const auto before = Asked::things(70);
  a.parts(one->ref, before);  // and no end of it
  const auto two = a.tick(kWaresLateMs);
  REQUIRE(two);
  a.end(one->ref, before.size());
  CHECK_FALSE(a.list.list());
  const auto all = Asked::things(12);
  a.parts(two->ref, all);
  a.end(two->ref, all.size());
  CHECK(a.list.list() == all);
  // Put away with a question on its way, and opened again.
  a.list.shown(true);
  const auto three = a.tick(kWaresLookMs);
  REQUIRE(three);
  a.list.close();
  a.list.open(a.now);
  const auto four = a.tick();
  REQUIRE(four);
  a.parts(three->ref, before);
  a.end(three->ref, before.size());
  CHECK_FALSE(a.list.list());
  a.parts(four->ref, all);
  a.end(four->ref, all.size());
  CHECK(a.list.list() == all);
}

TEST_CASE("own list: the very first answer, come after the goods were put away and opened anew, is nobody's") {
  Asked a;
  a.list.open(a.now);
  const auto one = a.tick();
  REQUIRE(one);
  a.list.close();
  a.list.open(a.now);
  const auto two = a.tick();
  REQUIRE(two);
  CHECK(two->ref != one->ref);
  a.end(one->ref, 0);
  CHECK_FALSE(a.list.list());
}

TEST_CASE("own list: one part twice and another never is no list, though the count is right") {
  Asked a;
  a.list.open(a.now);
  const auto ask = a.tick();
  REQUIRE(ask);
  const std::size_t part = proto::kOwnTold;
  const auto all = Asked::things(static_cast<std::uint32_t>(3 * part));
  for (const std::size_t at : {std::size_t{0}, std::size_t{0}, 2 * part}) {
    WaresTold t;
    t.what = WaresTold::What::Own;
    t.ref = ask->ref;
    t.got = WaresTold::Got::Read;
    t.row = static_cast<std::uint32_t>(at);
    for (std::size_t i = at; i < at + part; ++i) REQUIRE(proto::put_own(t, all[i]));
    a.list.told(t, a.now);
  }
  a.end(ask->ref, all.size());
  CHECK_FALSE(a.list.list());
  CHECK(a.list.unread());
}

TEST_CASE("own goods: a list that can't be read is said on the screen, once, and never of a shop") {
  Sack s;
  s.w.open_own({}, s.now);
  s.w.show(true, s.now);
  s.w.tick(s.now);
  (void)s.w.body();
  (void)s.w.notes();
  s.w.own_unread(s.now);
  s.w.tick(s.now);
  const auto body = s.w.body();
  REQUIRE(body);
  CHECK(json::parse(*body).at("empty") == "The goods can't be read.");
  REQUIRE(s.w.notes().size() == 1);
  s.w.own_unread(s.now);
  CHECK(s.w.notes().empty());
  s.w.open(100, 120, "Lamp keeper", s.now);
  (void)s.w.notes();
  s.w.own_unread(s.now);
  CHECK(s.w.notes().empty());
}

TEST_CASE("own list: one that lacks a part is none, and is asked for again") {
  Asked a;
  a.list.open(a.now);
  const auto all = Asked::things(130);
  for (const std::size_t lose : {std::size_t{0}, std::size_t{1}, std::size_t{2}}) {
    const auto ask = a.tick(kWaresLookMs);
    REQUIRE(ask);
    a.parts(ask->ref, all, lose);
    a.end(ask->ref, all.size());
    CHECK_FALSE(a.list.list());
    CHECK(a.list.unread());
  }
  const auto note = a.list.note();
  REQUIRE(note);
  CHECK_FALSE(note->read);
  CHECK(note->miss == proto::OwnMiss::None);
  CHECK(note->lost != 0);
  const auto ask = a.tick(kWaresLookMs);
  REQUIRE(ask);
  a.parts(ask->ref, all);
  a.end(ask->ref, all.size());
  CHECK(a.list.list() == all);
  CHECK_FALSE(a.list.unread());
  CHECK(a.list.note()->read);
}

TEST_CASE("own list: what can't be read is asked for again, but never where nobody knows its place") {
  Asked a;
  a.list.open(a.now);
  auto ask = a.tick();
  REQUIRE(ask);
  a.end(ask->ref, 0, proto::OwnMiss::Uncounted);
  CHECK(a.list.unread());
  CHECK(a.list.note()->miss == proto::OwnMiss::Uncounted);
  CHECK_FALSE(a.tick(kWaresLookMs - 1));
  ask = a.tick(1);
  REQUIRE(ask);
  a.end(ask->ref, 0, proto::OwnMiss::Uncounted);
  CHECK_FALSE(a.list.note());  // told once
  // Nobody answers: a loading. It is asked again after a while, and once more.
  ask = a.tick(kWaresLookMs);
  REQUIRE(ask);
  CHECK_FALSE(a.tick(kWaresLateMs - 1));
  ask = a.tick(1);
  REQUIRE(ask);
  a.end(ask->ref, 0, proto::OwnMiss::NoLayout);
  CHECK(a.list.note()->miss == proto::OwnMiss::NoLayout);
  CHECK_FALSE(a.tick(60'000));
  a.list.close();
  CHECK_FALSE(a.list.unread());
  a.list.open(a.now);
  CHECK_FALSE(a.tick(60'000));
  CHECK(a.list.unread());  // and the screen says so at once
}

TEST_CASE("own goods: an answer about another thing than was asked for is taken for none") {
  OwnGoods own;
  own.valued(kNone, kAll, 1'000);
  own.open(1'000);
  own.carried({{tool(1), 1, 1, false}, {tool(2), 2, 1, false}, {tool(3), 3, 1, false}}, 1'000);
  const auto a = own.ask();
  REQUIRE(a);
  WaresTold t;
  t.ref = a->ref;
  t.what = WaresTold::What::Good;
  t.thing = ItemKind::Goods;
  REQUIRE(t.text.try_assign("Tin whistle"));
  t.row = 0;
  t.number = 2;
  own.told(t, 1'050);
  t.row = 1;
  own.told(t, 1'050);
  t.row = 40;
  own.told(t, 1'050);
  t.what = WaresTold::What::End;
  own.told(t, 1'050);
  const auto n = own.news();
  REQUIRE(n);
  CHECK(n->whole);
  REQUIRE(n->goods.size() == 1);
  CHECK(n->goods[0].number == 2);
  CHECK(own.note()->unread == 2);
  CHECK_FALSE(own.ask());  // nor is it asked for again
}

TEST_CASE("own goods: with nothing to sell it says so, and only once that is known") {
  Sack s;
  s.own.open(s.now);
  s.w.open_own("", s.now);
  s.w.show(true, s.now);
  s.run(200);
  CHECK(s.last().at("empty") == "Looking...");
  s.own.carried({}, s.now);
  s.run(300);
  CHECK(s.last().at("empty") == "You have nothing to sell.");
  CHECK(s.last().at("tabs").size() == 1);
}

TEST_CASE("own goods: what was sold is gone, all else keeps its id, and only what is new is asked for") {
  Sack s;
  for (std::uint32_t i = 0; i < 5; ++i) s.add(tool(100 + i), {.name = "Spoon " + std::to_string(i)}, 3);
  s.open();
  s.run(1'000);
  const std::size_t asks = s.asks.size();
  s.all.erase(s.all.begin() + 1);
  s.all[1].many = 2;
  s.add(tool(200), {.name = "Ladle"});
  s.all.back().one = 77;
  s.own.carried(s.all, s.now);
  s.run(1'000);
  CHECK(each(s.last().at("rows"), "id") == std::vector<std::string>{"g500", "g502", "g503", "g504", "g77"});
  CHECK(s.last().at("rows")[1].at("value_note") == "2");
  CHECK(s.w.chosen("g501") == nullptr);
  REQUIRE(s.asks.size() > asks);
  CHECK(s.asks[asks].how_many == 1);
  CHECK(s.asks[asks].some[0] == tool(200));
  CHECK(s.notes.size() == 2);
}

TEST_CASE("own goods: more than one list holds stand in tabs of their own, each thing in one of them") {
  Sack s;
  for (std::uint32_t i = 0; i < 40; ++i) s.add(tool(100 + i), {.name = "Spoon " + std::to_string(i), .icon = 1 + i});
  for (std::uint32_t i = 0; i < 410; ++i) {
    s.add({ItemKind::Weapon, 1'000'000 + 100 * i}, {.name = "Knife " + std::to_string(i), .tab = WareTab::Melee, .icon = 100 + i});
  }
  for (std::uint32_t i = 0; i < 3; ++i) s.add(tool(900 + i), {.name = "Thing " + std::to_string(i), .tab = std::nullopt});
  s.open();
  s.run(5'000);
  CHECK(s.last().at("tab") == "tools");
  const auto tabs = each(s.last().at("tabs"), "id");
  CHECK(tabs == std::vector<std::string>{"tools", "weapons", "weapons_2", "weapons_3", "others"});
  CHECK(each(s.last().at("tabs"), "label")[2] == "Weapons 2");
  std::set<std::string> seen;
  for (const std::string& tab : tabs) {
    s.w.turn(tab);
    s.run(20'000);
    REQUIRE(s.last().at("tab") == tab);
    CHECK(s.last().at("rows").size() <= kWaresRows);
    for (const json& row : s.last().at("rows")) {
      CHECK(seen.insert(row.at("id")).second);
      const Wares::Good* const g = s.w.chosen(row.at("id").get<std::string>());
      REQUIRE(g != nullptr);
      // Its picture is its own, however often the sheet was laid out anew.
      if (g->icon) CHECK(s.icon_at(row.at("picture")) == *g->icon);
    }
    for (const json& one : s.last().at("tabs")) CHECK(one.contains("picture") == (one.at("id") != "others"));
    CHECK(s.sheet->width <= 2'048);
    CHECK(s.sheet->height <= 2'048);
  }
  CHECK(seen.size() == 453);
  // And back: the sheet has room for some of them again.
  for (const char* tab : {"tools", "weapons", "tools", "weapons_2"}) {
    s.w.turn(tab);
    s.run(2'000);
    for (const json& row : s.last().at("rows")) CHECK(row.contains("picture"));
  }
  // No picture was asked for twice: those that lost their cell were kept.
  std::ranges::sort(s.pictures);
  CHECK(std::ranges::adjacent_find(s.pictures) == s.pictures.end());
  CHECK(s.pictures.size() == 450);

  // The third tab of the knives goes with its last one: the second is the last that is left.
  s.w.turn("weapons_3");
  s.run(300);
  CHECK(s.last().at("rows").size() == 10);
  s.w.turn("weapons_4");  // there is none
  s.run(300);
  CHECK(s.last().at("tab") == "weapons_3");
  s.all.erase(s.all.begin() + 440, s.all.begin() + 450);
  s.own.carried(s.all, s.now);
  s.run(1'000);
  CHECK(s.last().at("tab") == "weapons_2");
  // Once few enough are left for one list there is a tab for all, and the open one stays.
  s.all.erase(s.all.begin() + 100, s.all.end());
  s.own.carried(s.all, s.now);
  s.run(1'000);
  CHECK(s.last().at("tab") == "weapons");
  CHECK(each(s.last().at("tabs"), "id") == std::vector<std::string>{"all", "tools", "weapons"});
}

TEST_CASE("own goods: until the player turns, the first tab is the open one, whatever comes in first") {
  for (const bool turns : {false, true}) {
    Sack s;
    for (std::uint32_t i = 0; i < 230; ++i) {
      s.add({ItemKind::Weapon, 1'000'000 + 100 * i}, {.name = "Knife " + std::to_string(i), .tab = WareTab::Melee});
    }
    for (std::uint32_t i = 0; i < 32; ++i) {
      s.add(tool(1 + i), {.name = "Key " + std::to_string(i), .tab = i < 16 ? WareTab::Keys : WareTab::Sorceries});
    }
    s.add(tool(90), {.name = "Tin whistle"});
    s.open();
    s.step();
    CHECK(s.last().at("tab") == "keys");  // the goods before the knives
    if (turns) s.w.turn("magic");
    s.run(3'000);
    CHECK(each(s.last().at("tabs"), "id") == std::vector<std::string>{"tools", "keys", "magic", "weapons", "weapons_2"});
    CHECK(s.last().at("tab") == (turns ? "magic" : "tools"));
  }
}

TEST_CASE("own goods: shown again soon, as after a sale, they come back on the same kind") {
  Sack s;
  for (std::uint32_t i = 0; i < 230; ++i) {
    s.add({ItemKind::Weapon, 1'000'000 + 100 * i}, {.name = "Knife " + std::to_string(i), .tab = WareTab::Melee});
  }
  s.add(tool(90), {.name = "Tin whistle"});
  for (std::uint32_t i = 0; i < 40; ++i) {
    s.add(tool(100 + i), {.name = "Root " + std::to_string(i), .tab = WareTab::Upgrading}, 3);
  }
  s.open();
  s.run(3'000);
  const auto tabs = each(s.last().at("tabs"), "id");
  REQUIRE(tabs.size() == 4);
  const std::string roots = tabs[1];
  CHECK(s.last().at("tab") == "tools");
  // A talk of the game's: they go, and the shop's goods are read ahead meanwhile.
  const auto away = [&s](std::uint64_t ms) {
    s.own.close();
    s.w.open(10, 20, "", s.now);
    s.answers = false;
    s.run(ms);
    s.answers = true;
  };
  // What is marked, by its words: GraceUI's light waits there.
  const auto lit = [&s] {
    std::string out;
    for (const json& r : s.last().at("rows")) {
      if (r.contains("marked")) out += r.at("label").get<std::string>() + ";";
    }
    return out;
  };
  s.w.turn(roots);
  s.run(300);
  CHECK(lit().empty());
  for (const Wares::Good& g : s.w.goods()) {
    if (g.name == "Root 39") s.w.pressed(g.row);
  }
  away(20'000);
  s.all.back().many = 2;
  s.open();
  s.step();  // the first of them
  CHECK(s.last().at("tab") == roots);
  s.run(3'000);
  CHECK(s.last().at("tab") == roots);
  CHECK(s.last().at("rows").size() == 40);
  CHECK(lit() == "Root 39;");
  // Once more, with no turn between; and then another kind, for the player's own turn counts.
  away(20'000);
  s.open();
  s.run(3'000);
  CHECK(s.last().at("tab") == roots);
  CHECK(lit() == "Root 39;");
  s.w.turn("weapons_2");
  s.run(300);
  CHECK(s.last().at("tab") == "weapons_2");
  CHECK(lit().empty());
  s.w.turn(roots);  // the player has looked elsewhere since
  s.run(300);
  CHECK(lit().empty());
  s.w.turn("weapons_2");
  s.run(300);
  away(20'000);
  s.open();
  s.run(3'000);
  CHECK(s.last().at("tab") == "weapons_2");
  // Long after that they begin as ever.
  away(kWaresBackMs);
  s.open();
  s.run(3'000);
  CHECK(s.last().at("tab") == "tools");
}

TEST_CASE("own goods: put away, nothing of them is left, and a shop after them is a shop") {
  Sack s;
  s.add(tool(1), {.name = "Tin whistle", .icon = 4}, 2);
  s.open();
  s.run(1'000);
  REQUIRE(s.sheet);
  s.own.close();
  s.w.close(s.now);
  s.step();
  CHECK(s.sheet->rgba.empty());
  CHECK(s.w.goods().empty());
  CHECK_FALSE(s.own.is_open());
  const auto notes = s.w.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].what == "shown");
  CHECK(notes[0].own);
  CHECK(notes[0].asked == 1);
  CHECK(notes[0].pictures == 1);
  // What they have isn't taken for an open list's.
  s.own.carried(s.all, s.now);
  CHECK_FALSE(s.own.ask());
  s.w.own({}, 0, true, s.now);
  CHECK_FALSE(s.w.is_open());

  s.w.open(10, 20, "Tinker", s.now);
  const auto a = s.w.ask();
  REQUIRE(a);
  CHECK(a->kind == WaresAsk::Kind::Goods);
  s.w.own({}, 0, true, s.now);  // none of its business
  WaresTold t;
  t.ref = a->ref;
  t.what = WaresTold::What::Good;
  t.row = 11;
  t.thing = ItemKind::Goods;
  t.tab = WareTab::Tools;
  t.price = 5;
  t.offered = true;
  REQUIRE(t.text.try_assign("Kettle"));
  s.w.told(t, s.now);
  t.what = WaresTold::What::End;
  s.w.told(t, s.now);
  CHECK(s.w.goods().size() == 1);
  CHECK_FALSE(s.w.notes().front().own);
  // And the other way about: their own goods take the shop's place.
  s.w.open_own("", s.now);
  CHECK(s.w.goods().empty());
  CHECK_FALSE(s.w.ask());
}
