// A merchant's goods, to look at (O285; proposal 0024 §6; dll.hpp): en-shell's Wares between the game's thread, which
// reads the goods and their words in the game's memory (en-gal's ask_wares, over two rings of Shell), the devkit's
// reader beside the game, which makes their pictures (talk_scripts.hpp; its process is game_lines.cpp's), and the screen
// beside the merchant, which overlay_goods gives what wares_tick hands out.
//
// - Nothing is asked of the game before somebody at hand has a shop, and nothing is bought here.
// - The goods are put in the game's own order where it can be told that they can (wares_order.hpp).
// - A probe build shows one shop by itself for a test, ELDENNET_TEST_WARES="first,last,ms", once the reader is open.
// - Names, words and pictures are the game's: in memory alone, gone when the shop closes, never in a log. The log has
//   counts alone: which shop it was isn't told either.
#include <algorithm>
#include <array>
#include <charconv>
#include <string>
#include <utility>
#include <vector>

#include "dll.hpp"
#include "en/proto/ffi_guard.hpp"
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
constinit bool g_body = false;       // the screen has a list of ours
constinit WaresOrder* g_order = nullptr;  // never destroyed
constinit bool g_order_over = false;
constinit Wares::Kinds g_ordered{};  // the kinds whose goods can be put in the game's order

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
  for (const auto& w : g_order->worths()) write(w);
  for (const auto& n : g_order->notes()) write(n);
  for (const auto& a : g_order->aparts()) write(a);
  if (const auto a = g_order->across()) write(*a);
}

#if EN_PROBE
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
void test_shop(Wares& w, const en::shell::TalkScripts* reader, std::uint64_t now) {
  static constinit std::uint64_t from = 0;
  static constinit unsigned first = 0, last = 0, ms = 0;
  if (from != 0) {
    if (now - from >= ms) w.show(false, now);
    return;
  }
  if (last == 0) {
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
  w.open(first, last, "A test's shop", now);
  if (reader == nullptr || !reader->open()) return;
  w.show(true, now);
  from = now;
}
#endif

}  // namespace

void wares_turn(std::string_view tab) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (g_wares != nullptr) g_wares->turn(tab);
  });
}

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
    if (g_wares == nullptr && GetEnvironmentVariableW(L"ELDENNET_TEST_WARES", nullptr, 0) != 0) g_wares = new Wares;
#endif
    write_tables(s);
    // The goods of the person at hand are read ahead, so that they stand at once when they are asked for.
    const bool wanted = in_world && person != nullptr && person->open;
    std::optional<en::shell::ShopRows> shop = wanted ? rows_shop(person->open) : std::nullopt;
    const bool shown = shop.has_value();
    if (!shop && in_world) shop = rows_shop();
    if (shop && g_wares == nullptr) g_wares = new Wares;
    if (g_wares == nullptr) return;
    Wares& w = *g_wares;
    w.ordered(g_ordered);
    if (shop) {
      w.open(shop->first, shop->last, person != nullptr ? person->name : std::string(), now);
      w.show(shown, now);
    } else if (g_open || !in_world) {
      w.close(now);
    }
    g_open = shop.has_value();
#if EN_PROBE
    if (in_world) test_shop(w, reader, now);
#endif
    if (snapshot != nullptr) {
      w.held(snapshot->player ? std::optional(snapshot->player->runes_held) : std::nullopt);
    }
    for (const en::proto::WaresTold& told : tolds) w.told(told, now);
    if (reader != nullptr) {
      for (auto& p : reader->take_pictures()) w.drawn(p.ref, std::move(p.picture), now);
    }
    w.tick(now);
    if (auto ask = w.ask()) (void)s.wares_asks.try_push(*ask);  // one that finds no room is late, and asked again
    if (const auto p = w.picture()) {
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
