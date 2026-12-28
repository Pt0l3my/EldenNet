// A merchant's goods, to look at (O285; proposal 0024 §6; dll.hpp): en-shell's Wares between the game's thread, which
// reads the goods and their words in the game's memory (en-gal's ask_wares, over two rings of Shell), the devkit's
// reader beside the game, which makes their pictures (talk_scripts.hpp; its process is game_lines.cpp's), and the screen
// beside the merchant, which overlay_goods gives what wares_tick hands out.
//
// - Nothing is asked of the game before somebody at hand has a shop, and nothing is bought here.
// - A probe build shows one shop by itself for a test, ELDENNET_TEST_WARES="first,last,ms", once the reader is open.
// - Names, words and pictures are the game's: in memory alone, gone when the shop closes, never in a log. The log has
//   counts alone: which shop it was isn't told either.
#include <algorithm>
#include <charconv>
#include <string>
#include <utility>
#include <vector>

#include "dll.hpp"
#include "en/proto/ffi_guard.hpp"

namespace eldennet {

using en::shell::Line;
using en::shell::LogLevel;
using en::shell::Wares;
using en::shell::WaresCensus;

namespace {

constinit Wares* g_wares = nullptr;  // T6's alone: made for the first shop, never destroyed
constinit std::uint8_t g_seen = 0;   // how the game's tables stood, as last logged
constinit bool g_open = false;       // a shop of the person at hand's, not a test's
constinit bool g_body = false;       // the screen has a list of ours

void write(const Wares::Note& n) {
  Line l("wares");
  l.word("what", n.what).num("asked", n.asked).num("rows", n.rows).num("held", n.held)
      .num("unsure", n.unsure).num("nameless", n.nameless).num("strange", n.strange).num("flagged", n.flagged)
      .num("finite", n.finite).num("odd", n.odd).num("icons", n.icons);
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

#if EN_PROBE
// Where the things' pictures stand (wares_census.hpp): once a session, from when the reader is open, for a layout that has
// them as leads only. The rows it asks for go over the wares' own ring, so only while no shop waits for its goods.
struct Census {
  std::optional<WaresCensus> census;
  bool over = false;
};
constinit Census* g_census = nullptr;

void write(const WaresCensus::Note& n) {
  constexpr std::string_view kNames[] = {"goods", "weapons", "armour", "talismans", "ashes"};
  static_assert(std::size(kNames) == en::proto::kItemKinds);
  log(Line("wares").word("what", "place").word("of", kNames[static_cast<std::size_t>(n.thing)]).num("place", n.place)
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
    c.census.emplace(task->backend().ware_icons());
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
#if EN_PROBE
    if (reader != nullptr) census_step(s, *reader, tolds);
    if (g_wares == nullptr && GetEnvironmentVariableW(L"ELDENNET_TEST_WARES", nullptr, 0) != 0) g_wares = new Wares;
#endif
    write_tables(s);
    const bool in_world = snapshot != nullptr && snapshot->life.screen == en::proto::Screen::InGame;
    // The goods of the person at hand are read ahead, so that they stand at once when they are asked for.
    const bool wanted = in_world && person != nullptr && person->open;
    std::optional<en::shell::ShopRows> shop = wanted ? rows_shop(person->open) : std::nullopt;
    const bool shown = shop.has_value();
    if (!shop && in_world) shop = rows_shop();
    if (shop && g_wares == nullptr) g_wares = new Wares;
    if (g_wares == nullptr) return;
    Wares& w = *g_wares;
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
