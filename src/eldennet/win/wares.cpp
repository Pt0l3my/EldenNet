// A merchant's goods, to look at (O285; proposal 0024 §6; dll.hpp): en-shell's Wares between the game's thread, which
// reads the goods and their words in the game's memory (en-gal's ask_wares, over two rings of Shell), the devkit's
// reader beside the game, which makes their pictures (talk_scripts.hpp; its process is game_lines.cpp's), and the screen
// beside the merchant, which overlay_goods gives what wares_tick hands out.
//
// - Nothing is asked of the game before somebody at hand has a shop, or buys from the player, and nothing is bought or
//   sold here.
// - The player's own goods (own_goods.hpp; the owner, 2027-01-01) stand in a shop's place when they are asked for. What the
//   player carries is read from the game's own list, over the same rings.
// - The goods are put in the game's own order where it can be told that they can (wares_order.hpp).
// - A probe build shows one shop by itself for a test, ELDENNET_TEST_WARES="first,last,ms", once the reader is open;
//   with 0 for both, the player's own goods.
// - Names, words and pictures are the game's: in memory alone, where what was read once stays until the game ends (the
//   owner, 2027-01-02), and never in a file or a log. The log has counts alone: which shop it was isn't told either.
#include <algorithm>
#include <array>
#include <charconv>
#include <string>
#include <utility>
#include <vector>

#include "dll.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/for_sale.hpp"
#include "en/shell/own_goods.hpp"
#include "en/shell/page_check.hpp"
#include "en/shell/page_order.hpp"
#include "en/shell/wares_order.hpp"

namespace eldennet {

using en::shell::Line;
using en::shell::LogLevel;
using en::shell::Wares;
using en::shell::WaresCensus;
using en::shell::WaresOrder;

namespace {

#if EN_PROBE
constexpr bool kSearch = true;  // for places that the layout has as leads only
#else
constexpr bool kSearch = false;
#endif
constexpr std::array<std::string_view, en::proto::kItemKinds> kKinds{"goods", "weapons", "armour", "talismans", "ashes"};

constinit Wares* g_wares = nullptr;  // T6's alone: made for the first shop, never destroyed
constinit std::uint8_t g_seen = 0;   // how the game's tables stood, as last logged
constinit bool g_open = false;       // a shop of the person at hand's, not a test's
struct ForSale {
  std::vector<en::core::WareNow> wares, own;
  // What each of them is, of the last that there were: our screen has gone by the time the game's page is up.
  std::vector<std::pair<std::uint32_t, en::shell::GoodsDeal::What>> are, own_are;
};
constinit ForSale* g_for_sale = nullptr;  // as the core has it; never destroyed
constinit bool g_body = false;       // the screen has a list of ours
constinit WaresOrder* g_order = nullptr;  // never destroyed
constinit bool g_order_over = false;
constinit Wares::Kinds g_ordered{};  // the kinds whose goods can be put in the game's order
constinit Wares::Kinds g_valued{};   // those whose sums are known to be ones
constinit Wares::Kinds g_judged{};   // those of which it is known by now whether they are
// What the player carries, from when somebody at hand buys from them: T6's alone, never destroyed.
struct Own {
  en::shell::OwnList list;
  en::shell::OwnGoods goods;
  std::optional<en::shell::OwnGoods::News> news;  // the newest, for the screen whenever it opens
  bool given = false;                             // the screen that is open has it
  OwnListRead newest;  // the newest list itself, which the game's page is held against
  bool read = false;   // it was read since they are open
  bool keep = false;   // one of them is being sold: read on, whoever is at hand
  // What each tab of the game's page should show of it, in our order: of the newest whole news, by those kinds' numbers.
  std::vector<en::shell::PageCheck::Row> rows;
  std::optional<Wares::Kinds> rows_by;
};
constinit Own* g_own = nullptr;
constinit en::shell::PageCheck* g_page = nullptr;  // the game's own page of goods: made with the first, never destroyed

void write(const en::shell::PageCheck::Note& n) {
  using Side = en::shell::PageCheck::Side;
  Line l("wares");
  l.word("what", "page").word("side", n.side == Side::Buy ? "buy" : n.side == Side::Sell ? "sell" : "unknown")
      .num("looks", n.looks).num("untold", n.untold).num("cells", n.cells).num("things", n.things)
      .num("counted", n.counted).num("count_ours", n.count_ours).num("orders", n.orders)
      .num("orders_ours", n.orders_ours);
  if (n.other != 0) l.num("lacks", n.lacks).num("extra", n.extra).num("turned", n.turned).num("other", n.other);
  l.num("lit", n.lit).num("ours", n.ours);
  // Only a merchant's are held against their places one by one: a 0 for the player's own said that none was right.
  if (n.side == Side::Buy) l.num("in_order", n.in_order).num("kinds", n.kinds).num("kinds_ours", n.kinds_ours);
  log(l.num("empty", n.empty).num("strange", n.strange).num("unheld", n.unheld).num("tabs", n.tabs).num("boxes", n.boxes)
          .num("ms", n.ms));
}

void write(const Wares::Note& n) {
  Line l("wares");
  l.word("what", n.what).num("asked", n.asked).num("rows", n.rows).num("held", n.held)
      .num("unsure", n.unsure).num("nameless", n.nameless).num("strange", n.strange).num("flagged", n.flagged)
      .num("finite", n.finite).num("odd", n.odd).num("bare", n.bare).num("icons", n.icons).num("sells", n.sells)
      .num("dear", n.dear);
  for (std::size_t k = 0; k < std::size(n.things); ++k) {
    constexpr std::string_view kNames[] = {"goods", "weapons", "armour", "talismans", "ashes", "unknown"};
    static_assert(std::size(kNames) == std::size(Wares::Note{}.things));
    if (n.things[k] != 0) l.num(kNames[k], n.things[k]);
  }
  if (n.what == "shown") l.num("words", n.words).num("pictures", n.pictures).num("blank", n.blank).num("turns", n.turns);
  if (n.sold_out != 0) l.num("sold_out", n.sold_out);
  if (n.more) l.flag("more", true);
  l.num("ms", n.ms);
  log(l, n.what == "unread" ? LogLevel::Warn : LogLevel::Info);
}

// Whether the game's tables of goods can be read, when that changes.
void write_tables(const Shell& s) {
  const en::gal::GalTask* const task = s.task_set.load(std::memory_order_acquire) ? s.task : nullptr;
  if (task == nullptr) return;
  using Seen = en::gal::ErBackend::WaresSeen;
  const Seen seen = task->backend().wares_seen();
  const auto state = static_cast<std::uint8_t>(seen.state);
  if (state == std::exchange(g_seen, state)) return;
  Line l("wares");
  l.word("what", "tables");
  switch (seen.state) {
    case Seen::State::Unasked: l.word("state", "unasked"); break;
    case Seen::State::Proving: l.word("state", "proving"); break;
    case Seen::State::Ready: l.word("state", "ready"); break;
    case Seen::State::Off: l.word("state", "off"); break;
  }
  if (seen.miss != en::gal::ParamMiss::None) l.num("miss", static_cast<std::uint32_t>(seen.miss)).num("table", seen.table);
  log(l, seen.state == Seen::State::Off ? LogLevel::Warn : LogLevel::Info);
}

void write(const en::shell::OwnList::Note& n) {
  Line l("wares");
  l.word("what", n.read ? "list" : "no_list");
  if (n.miss != en::proto::OwnMiss::None) l.word("why", to_string(n.miss));
  l.num("things", n.things).num("lost", n.lost).num("ms", n.ms);
  log(l, n.read ? LogLevel::Info : LogLevel::Warn);
}

void write(const en::shell::OwnGoods::Note& n) {
  log(Line("wares").word("what", "own").num("carried", n.carried).num("held", n.held).num("unread", n.unread)
          .num("nameless", n.nameless).num("kept", n.kept).num("unsummed", n.unsummed).num("twice", n.twice)
          .num("worn", n.worn).num("may_be_worn", n.may_be_worn).num("stronger", n.stronger).num("by_hand", n.by_hand)
          .num("unjudged", n.unjudged).num("asked", n.asked).num("ms", n.ms));
}

void write_pictures(en::shell::TalkScripts& reader) {
  if (const auto n = reader.take_picture_count()) {
    log(Line("wares").word("what", "pictures").num("drawn", n->drawn).num("blank", n->blank).num("missing", n->missing)
            .num("ms", n->ms).num("most_ms", n->most_ms));
  }
}

void write(const WaresOrder::Note& n) {
  Line l("wares");
  l.word("what", "order").word("of", kKinds[static_cast<std::size_t>(n.thing)]).num("place", n.place).flag("own", n.own)
      .flag("holds", n.holds).num("rows", n.rows).num("held", n.held).num("numbers", n.numbers).num("sorts", n.sorts)
      .num("runs", n.runs).num("chance", n.chance).num("back", n.back);
  log(l);
}

void write(const WaresOrder::Worth& w) {
  log(Line("wares").word("what", "worth").word("of", kKinds[static_cast<std::size_t>(w.thing)]).num("place", w.place)
          .flag("own", w.own).flag("holds", w.holds).num("rows", w.rows).num("none", w.none).num("zero", w.zero)
          .num("some", w.some).num("odd", w.odd).num("sums", w.sums).num("round", w.round));
}

void write(const WaresOrder::Apart& a) {
  log(Line("wares").word("what", "apart").word("of", kKinds[static_cast<std::size_t>(a.thing)]).num("by", a.by)
          .num("place", a.place).num("rows", a.rows).num("sorts", a.sorts).num("runs", a.runs).num("chance", a.chance));
}

// The tabs by their places: the first is 1.
void write(const WaresOrder::Across& a) {
  Line l("wares");
  l.word("what", "across").num("kinds", a.kinds).num("rows", a.rows).num("runs", a.runs).num("chance", a.chance);
  for (std::size_t i = 0; i < a.tabs.size(); ++i) l.num(to_string(a.tabs[i]), i + 1);
  log(l);
}

// Whether the goods can be put in the game's own order (wares_order.hpp): once a session, from when somebody with a shop
// first was at hand, a kind at a time and only while nothing else waits for the game's thread. A build that finds out what
// stands where begins as soon as the player is in the world, and looks at other places too.
void order_step(Shell& s, const std::vector<en::proto::WaresTold>& tolds) {
  if (g_order_over) return;
  if (g_order == nullptr) {
    const en::gal::GalTask* const task = s.task_set.load(std::memory_order_acquire) ? s.task : nullptr;
    if (task == nullptr) return;
    const auto& backend = task->backend();
    g_order = new WaresOrder(backend.ware_places("order"), kSearch, backend.ware_places("sell"));
  }
  for (const en::proto::WaresTold& t : tolds) g_order->told(t);
  if (s.wares_asks.size() != 0) return;  // a shop's question goes first
  g_order_over = g_order->step();
  if (auto a = g_order->ask()) (void)s.wares_asks.try_push(*a);
  for (const en::proto::ItemKind k : g_order->held()) g_ordered[static_cast<std::size_t>(k)] = true;
  for (const en::proto::ItemKind k : g_order->valued()) g_valued[static_cast<std::size_t>(k)] = true;
  for (const auto& w : g_order->worths()) {
    write(w);
    if (w.own) g_judged[static_cast<std::size_t>(w.thing)] = true;
  }
  if (g_order_over) g_judged.fill(true);
  for (const auto& n : g_order->notes()) write(n);
  for (const auto& a : g_order->aparts()) write(a);
  if (const auto a = g_order->across()) write(*a);
}

// The player's own goods: read while `open`, and on the screen `w`, which is theirs then, while `shown`.
// What the goods on our screen are, by the numbers that the core has them by.
std::vector<std::pair<std::uint32_t, en::shell::GoodsDeal::What>> what_are(const Wares& w) {
  std::vector<std::pair<std::uint32_t, en::shell::GoodsDeal::What>> out;
  out.reserve(w.goods().size());
  for (const Wares::Good& g : w.goods()) {
    if (g.thing) out.push_back({g.row, {{*g.thing, g.number}, g.tab}});
  }
  return out;
}

void own_step(Shell& s, Wares& w, const std::vector<en::proto::WaresTold>& tolds, bool open, bool shown,
              std::uint64_t now) {
  if (!open) {
    if (g_own == nullptr) return;
    g_own->list.close();
    g_own->goods.close();
    g_own->news.reset();
    g_own->read = false;
    return;
  }
  if (g_own == nullptr) g_own = new Own;
  Own& own = *g_own;
  own.list.open(now);
  own.list.shown(shown);
  own.goods.open(now);
  own.goods.valued(g_valued, g_judged, now);
  for (const en::proto::WaresTold& told : tolds) {
    own.list.told(told, now);
    own.goods.told(told, now);
  }
  own.list.tick(now);
  own.goods.tick(now);
  if (auto all = own.list.list()) {
    own.newest = {*all, own.list.begun_ms()};
    own.read = true;
    own.goods.carried(std::move(*all), now);
  }
  if (const auto n = own.list.note()) write(*n);
  if (const auto n = own.goods.note()) write(*n);
  // One that finds no room is late, and asked again.
  if (auto ask = own.list.ask()) (void)s.wares_asks.try_push(*ask);
  if (auto ask = own.goods.ask()) (void)s.wares_asks.try_push(*ask);
  if (auto news = own.goods.news()) {
    own.news = std::move(news);
    own.rows_by.reset();
    own.given = false;
  }
  if (!w.is_open() || !w.is_own()) {
    own.given = false;
    return;
  }
  if (own.news && !std::exchange(own.given, true)) w.own(own.news->goods, own.news->carried, own.news->whole, now);
  if (!own.news && own.list.unread()) w.own_unread(now);
}

// Whether the game's own page of goods sells or buys, by the entry of the person's list that led to it.
en::shell::PageCheck::Side page_side(const en::proto::Ui* ui) {
  using Side = en::shell::PageCheck::Side;
  if (ui == nullptr || !ui->talk_entry) return Side::Unknown;
  return rows_sell(*ui->talk_entry) ? Side::Sell : rows_shop(*ui->talk_entry) ? Side::Buy : Side::Unknown;
}

// That page, held against what we have for it: one line when it has gone (page_check.hpp).
void page_step(const Wares* w, const en::proto::WorldSnapshot* snapshot, std::uint64_t now) {
  using en::shell::PageCheck;
  const en::proto::Ui* const ui = snapshot != nullptr ? &snapshot->ui : nullptr;
  if (g_page == nullptr) {
    if (ui == nullptr || !ui->shop_page) return;
    g_page = new PageCheck;
  }
  PageCheck& page = *g_page;
  if (!page.up() && (ui == nullptr || !ui->shop_page)) return;
  const PageCheck::Side side = page_side(ui);
  const bool was_up = page.up();
  PageCheck::Ours ours;
  std::vector<en::proto::OwnThing> goods;
  std::vector<PageCheck::Row> rows;
  if (side == PageCheck::Side::Sell && g_own != nullptr) {
    ours = {g_own->read, g_own->newest.things};
    if (g_own->news && g_own->news->whole) {
      if (g_own->rows_by != g_ordered) {
        g_own->rows_by = g_ordered;
        g_own->rows.clear();
        std::vector<Wares::Good> in_order = g_own->news->goods;
        Wares::put_in_order(in_order, g_ordered);
        for (const Wares::Good& g : in_order) {
          if (g.tab && g.thing) g_own->rows.push_back({static_cast<std::uint8_t>(*g.tab), {*g.thing, g.number}, g.row});
        }
      }
      ours.rows = g_own->rows;
    }
  } else if (side == PageCheck::Side::Buy && w != nullptr && w->is_open() && !w->is_own() && w->known()) {
    for (const Wares::Good& g : w->goods()) {
      const en::proto::WareThing ware{g.thing.value_or(en::proto::ItemKind::Goods), g.thing ? g.number : 0u};
      goods.push_back({ware, 0, 1, false});
      if (g.tab) rows.push_back({static_cast<std::uint8_t>(*g.tab), ware, 0});
    }
    ours = {true, goods, rows};
  }
  page.look(ui, side, ours, now);
  // What was bought or used since the list was read is missing there.
  if (!was_up && page.up() && side == PageCheck::Side::Sell && g_own != nullptr) g_own->list.again();
  if (const auto n = page.note()) write(*n);
}

#if EN_PROBE
// What that page is in order by, where our leads say otherwise (page_order.hpp): asked about once it has gone.
using en::shell::PageOrder;
constinit PageOrder* g_sorted = nullptr;  // made with the first page, never destroyed

Line page_line(const char* what, const PageOrder::Of& of) {
  Line l("wares");
  l.word("what", what).word("side", of.sells ? "sell" : "buy").num("tab", of.tab)
      .word("of", kKinds[static_cast<std::size_t>(of.thing)]);
  return l;
}

void sorted_step(Shell& s, const en::proto::WorldSnapshot* snapshot, const std::vector<en::proto::WaresTold>& tolds) {
  using Side = en::shell::PageCheck::Side;
  const en::proto::Ui* const ui = snapshot != nullptr ? &snapshot->ui : nullptr;
  const bool up = ui != nullptr && ui->shop_page;
  if (g_sorted == nullptr) {
    if (!up) return;
    g_sorted = new PageOrder;
  }
  PageOrder& p = *g_sorted;
  const Side side = page_side(ui);
  if (!up || side != Side::Unknown) p.look(ui, side == Side::Sell);
  for (const en::proto::WaresTold& t : tolds) p.told(t);
  if (s.wares_asks.size() != 0) return;  // a shop's question goes first
  if (auto a = p.ask()) (void)s.wares_asks.try_push(*a);
  for (const PageOrder::Note& n : p.notes()) {
    log(page_line("sorted", n.of).num("things", n.things).num("pairs", n.pairs).num("lines", n.lines)
            .num("order_rises", n.by_order.rises).num("order_falls", n.by_order.falls)
            .num("number_rises", n.by_number.rises).num("number_falls", n.by_number.falls).num("group_off", n.group_off));
  }
  for (const PageOrder::Sorted& n : p.sorted()) {
    log(page_line("sorted_by", n.of).num("place", n.place).num("wide", n.wide).num("rises", n.run.rises)
            .num("falls", n.run.falls).flag("down", n.down));
  }
  for (const PageOrder::Lined& n : p.lined()) log(page_line("lined_by", n.of).num("place", n.place).num("off", n.off));
}

// Where the things' pictures stand (wares_census.hpp): once a session, from when the reader is open, for a layout that has
// them as leads only. The rows it asks for go over the wares' own ring, so only while no shop waits for its goods.
struct Census {
  std::optional<WaresCensus> census;
  bool over = false;
};
constinit Census* g_census = nullptr;

void write(const WaresCensus::Note& n) {
  log(Line("wares").word("what", "place").word("of", kKinds[static_cast<std::size_t>(n.thing)]).num("place", n.place)
          .flag("own", n.own).num("looked", n.looked).num("rows", n.rows).num("held", n.held).num("numbers", n.numbers)
          .num("pictured", n.pictured));
}

void census_step(Shell& s, en::shell::TalkScripts& reader, const std::vector<en::proto::WaresTold>& tolds) {
  if (g_census == nullptr) g_census = new Census;
  Census& c = *g_census;
  if (c.over) return;
  if (c.census) {  // what was asked before the reader was let go is still told
    for (const en::proto::WaresTold& t : tolds) c.census->told(t);
    for (const auto& h : reader.take_pictured()) c.census->found(h.ref, h.how_many);
  }
  if (!reader.open() || s.wares_asks.size() != 0) return;  // a shop's question goes first
  if (!c.census) {
    const en::gal::GalTask* const task = s.task_set.load(std::memory_order_acquire) ? s.task : nullptr;
    if (task == nullptr) return;
    c.census.emplace(task->backend().ware_places("icon"));
  }
  c.over = c.census->step();
  if (auto a = c.census->ask()) (void)s.wares_asks.try_push(*a);
  if (auto p = c.census->pictured()) reader.ask(std::move(*p));
  for (const auto& n : c.census->notes()) write(n);
}

// The tests' own shop: open while in the world, and shown for some seconds from when its pictures can be made.
// `own`: it is the player's own goods.
void test_shop(Wares& w, const en::shell::TalkScripts* reader, std::uint64_t now, bool& own) {
  static constinit std::uint64_t from = 0;
  static constinit unsigned first = 0, last = 0, ms = 0;
  own = ms != 0 && last == 0;
  if (from != 0) {
    if (now - from >= ms) w.show(false, now);
    return;
  }
  if (ms == 0) {
    wchar_t wide[64];
    const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_WARES", wide, static_cast<DWORD>(std::size(wide)));
    if (n == 0 || n >= std::size(wide)) return;
    char text[std::size(wide)];
    std::transform(wide, wide + n, text, [](wchar_t c) { return c < 0x80 ? static_cast<char>(c) : ' '; });
    const char* at = text;
    for (unsigned* const to : {&first, &last, &ms}) {
      if (at > text + n) return;
      const auto [past, wrong] = std::from_chars(at, text + n, *to);
      if (wrong != std::errc{}) return;
      at = past + 1;  // the comma
    }
  }
  own = last == 0;
  if (own) {
    w.open_own({}, now);
  } else {
    w.open(first, last, "A test's shop", now);
  }
  if (reader == nullptr || !reader->open()) return;
  w.show(true, now);
  from = now;
}
#endif

}  // namespace

unsigned long wares_wait() noexcept { return g_wares != nullptr && g_wares->soon() ? 10 : 100; }

void wares_turn(std::string_view tab) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (g_wares != nullptr) g_wares->turn(tab);
  });
}

void wares_pressed(std::uint32_t ware) noexcept {
  if (g_wares != nullptr) g_wares->pressed(ware);
}

std::optional<en::shell::GoodsDeal::What> ware_of(const en::core::BuyGood& good) noexcept {
  if (g_for_sale == nullptr) return std::nullopt;
  const auto& are = good.selling ? g_for_sale->own_are : g_for_sale->are;
  const auto it = std::ranges::find(are, good.ware, [](const auto& p) { return p.first; });
  return it != are.end() ? std::optional(it->second) : std::nullopt;
}

void own_keep(bool keep, bool again) noexcept {
  if (g_own == nullptr) return;
  g_own->keep = keep;
  if (again) g_own->list.again();
}

const OwnListRead* own_read() noexcept { return g_own != nullptr && g_own->read ? &g_own->newest : nullptr; }

WaresNew wares_tick(Shell& s, const en::proto::WorldSnapshot* snapshot, const en::proto::PersonMenu* person,
                    std::uint64_t now) noexcept {
  WaresNew out;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    en::shell::TalkScripts* const reader = talk_reader();
    std::vector<en::proto::WaresTold> tolds;
    for (en::proto::WaresTold told; s.wares_tolds.try_pop(told);) tolds.push_back(told);
    const bool in_world = snapshot != nullptr && snapshot->life.screen == en::proto::Screen::InGame;
    if (g_order != nullptr || (in_world && (kSearch || g_wares != nullptr))) order_step(s, tolds);
#if EN_PROBE
    if (reader != nullptr && g_order_over) census_step(s, *reader, tolds);
    sorted_step(s, in_world ? snapshot : nullptr, tolds);
    if (g_wares == nullptr && GetEnvironmentVariableW(L"ELDENNET_TEST_WARES", nullptr, 0) != 0) g_wares = new Wares;
#endif
    write_tables(s);
    page_step(g_wares, in_world ? snapshot : nullptr, now);
    // The goods of the person at hand are read ahead, so that they stand at once when they are asked for.
    const bool wanted = in_world && person != nullptr && person->open;
    std::optional<en::shell::ShopRows> shop = wanted ? rows_shop(person->open) : std::nullopt;
    const bool shown = shop.has_value();
    bool own = wanted && !shown && rows_sell(person->open);  // theirs to see
    const bool sells = own || (in_world && rows_sell());
    if (!shop && !own && in_world) shop = rows_shop();
    if ((shop || sells) && g_wares == nullptr) g_wares = new Wares;
    if (g_wares == nullptr) return;
    Wares& w = *g_wares;
    w.ordered(g_ordered);
    if (shop) {
      w.open(shop->first, shop->last, person != nullptr ? person->name : std::string(), now);
      w.show(shown, now);
    } else if (own) {
      w.open_own({}, now);
      w.show(true, now);
    } else if (g_open || !in_world) {
      w.close(now);
    }
    g_open = shop || own;
#if EN_PROBE
    bool test = false;
    if (in_world) test_shop(w, reader, now, test);
    own = own || test;
#endif
    // A merchant's goods are read first, where the same person has both.
    const bool selling = in_world && g_own != nullptr && g_own->keep;
    own_step(s, w, tolds, own || selling || (sells && (!shop || w.known())), own, now);
    if (snapshot != nullptr) {
      w.held(snapshot->player ? std::optional(snapshot->player->runes_held) : std::nullopt);
    }
    for (const en::proto::WaresTold& told : tolds) w.told(told, now);
    if (reader != nullptr) {
      for (auto& p : reader->take_pictures()) w.drawn(p.ref, std::move(p.picture), now);
    }
    w.tick(now);
    if (g_for_sale == nullptr) g_for_sale = new ForSale;
    if (auto now = en::shell::for_sale(w); now != g_for_sale->wares) {
      if (!now.empty()) g_for_sale->are = what_are(w);
      out.wares = g_for_sale->wares = std::move(now);
    }
    if (auto now = en::shell::own_for_sale(w); now != g_for_sale->own) {
      if (!now.empty()) g_for_sale->own_are = what_are(w);
      out.own_wares = g_for_sale->own = std::move(now);
    }
    if (auto ask = w.ask()) (void)s.wares_asks.try_push(*ask);  // one that finds no room is late, and asked again
    while (const auto p = w.picture()) {
      if (reader != nullptr && reader->open()) {
        reader->ask(*p);
      } else {
        w.drawn(p->ref, std::nullopt, now);
      }
    }
    out.sheet = w.sheet();
    out.body = w.body();
    if (out.body) {
      g_body = true;
    } else if (g_body && !w.shown()) {
      g_body = false;
      out.body = std::string();
    }
    for (const Wares::Note& n : w.notes()) {
      write(n);
      if (n.what == "shown" && reader != nullptr) write_pictures(*reader);
    }
  });
  return out;
}

}  // namespace eldennet
