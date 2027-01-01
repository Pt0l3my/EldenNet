// The game's own lines hidden while EldenNet says them (O267; proposal 0018 §9; hand.hpp): only in the eldennet.dll of
// a build with EN_HAND. The core names the lines and for how long (Outputs::hide_lines, on T6); en-shell's Hushed, on
// the thread that reads the game, makes orders of them, a row at a time; and eldennet-hand.dll alone writes, on a thread
// of its own, looks at each place again before it does, and puts everything back a second after nobody has called.
//
// - The file is loaded when the switch is first on in a world, and never before: with it off, nothing here runs.
// - The two silent sounds are asked of the devkit's reader once, then: those of the bank that is loaded everywhere,
//   since they stand for everybody's voice. Without one nothing is ever hidden, and the game's lines go on as they are.
// - Another world, the switch, the page for quitting, or anybody else in this world (the gate): all goes back at once,
//   whatever the core names. A core that has stopped names nothing any more: what it named last is over in a second.
//
// Numbers of lines and sounds stand in memory alone. The log has words, counts and lengths.
#include <algorithm>
#include <atomic>
#include <string>
#include <utility>
#include <vector>

#include "dll.hpp"
#include "en/hand/loader.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/proto/latest.hpp"
#include "en/shell/hushed.hpp"
#include "en/shell/silent_ask.hpp"
#include "reader_process.hpp"

namespace eldennet {

using en::gal::ErBackend;
using en::shell::Hushed;
using en::shell::HushOrder;
using en::shell::HushTold;
using en::shell::Line;
using en::shell::LogLevel;
using en::shell::SilentAsk;

namespace {

// The reader answers for whoever has the voice asked about, their own bank first. Nobody has this one, so what it
// names lies in the bank of everybody.
constexpr std::uint32_t kNobodysVoice = 999'999'999;

// The reading thread's: a line's row found in the game, and handed over.
class Rows final : public en::shell::RowHand {
 public:
  explicit Rows(const en::hand::Api& api) noexcept : api_(api), lines_(*api.lines) {}
  void at(const en::proto::GameThread* gt, ErBackend* backend) noexcept {
    gt_ = gt;
    backend_ = backend;
  }

  std::int32_t hold(std::uint32_t line, std::uint32_t sound) noexcept override {
    if (gt_ == nullptr || backend_ == nullptr) return kNoRow;
    const auto row = backend_->line_place(*gt_, line);
    if (!row) return kNoRow;
    const auto number = [](const ErBackend::LinePlace::Number& n) { return en::ledger::RowPlace::Number{n.at, n.is}; };
    const en::ledger::RowPlace place{row->id,          row->id_at,         row->offset,         row->offset_at,
                                     number(row->text), number(row->voice), number(row->text_f), number(row->voice_f)};
    return lines_.hold(&place, sound);
  }
  void change(std::int32_t id, std::uint32_t sound) noexcept override { (void)lines_.change(id, sound); }
  void let_go(std::int32_t id) noexcept override { lines_.let_go(id); }
  Now now(std::int32_t id) noexcept override {
    en::ledger::RowNow is;
    if (lines_.row(id, &is) == 0) return {};
    return {is.at == en::ledger::RowNow::At::Held ? Now::At::Held : Now::At::Asked, is.sound, is.busy != 0};
  }
  void heard() noexcept override { api_.heard(); }
  bool stopped() noexcept override { return api_.stopped() != 0; }

 private:
  static constexpr std::int32_t kNoRow = -100;  // not found in the game's list, or the list not proved yet

  const en::hand::Api& api_;
  const en::hand::Lines& lines_;
  const en::proto::GameThread* gt_ = nullptr;  // of the step under way
  ErBackend* backend_ = nullptr;
};

struct Hand {
  const en::hand::Api& api;
  // The reading thread's.
  Rows rows{api};
  Hushed hushed{rows};
  // Between the two.
  en::proto::Latest<HushOrder> orders;  // T6's
  en::proto::Latest<HushTold> tolds;    // the reading thread's
  // T6's.
  HushOrder order;
  en::shell::HushCount logged;  // what the log has of the rows
  bool asked = false, stopped = false;
  bool given = false;  // the core has named its lines since the last order
  ReaderPipe pipe;
  SilentAsk ask;

  Hand(const en::hand::Api& file, std::wstring reader, std::string game)
      : api(file), pipe(std::move(reader)), ask(pipe, std::string(kVersionLabel), std::move(game)) {}
};
// Made on T6 when the switch is first on, and never destroyed: the reading thread may be in it.
constinit std::atomic<Hand*> g_hand{nullptr};
constinit bool g_tried = false;  // T6's

Hand* open_hand(const Shell& s) {
  if (std::exchange(g_tried, true)) return g_hand.load(std::memory_order_relaxed);
  const en::hand::Loaded file = en::hand::load(s.paths.dll_dir);
  if (file.api == nullptr || file.api->lines == nullptr) {
    log(Line("hand").word("what", "missing").word("why", file.api != nullptr ? "kind" : file.why), LogLevel::Warn);
    return nullptr;
  }
  log(Line("hand").word("what", "loaded").num("abi", file.api->abi));
  Hand* const h = new Hand(*file.api, s.paths.dll_dir + L"\\eldennet-devkit.exe", reader_game(s));
  g_hand.store(h, std::memory_order_release);
  return h;
}

// The two sounds, once: into the order, for the reading thread and the file.
void ask_sounds(Hand& h, std::uint64_t now) {
  if (h.asked) return;
  h.ask.want(kNobodysVoice);
  h.ask.step(now);
  if (!h.ask.over()) return;
  h.asked = true;
  std::uint32_t ms[2] = {0, 0};
  std::size_t n = 0;
  for (const SilentAsk::Sound* const sound : {&h.ask.longest(), &h.ask.shorter()}) {
    if (sound->number == 0 || sound->own) continue;
    ms[n] = sound->ms;
    h.order.sounds[n++] = {sound->number, sound->ms};
  }
  if (n != 0 && h.api.lines->give(h.order.sounds[0].number, h.order.sounds[1].number) == 0) {
    h.order.sounds = {};
    n = 0;
  }
  Line l("hand");
  l.word("what", "sounds")
      .word("how", h.ask.state() == SilentAsk::State::Failed ? "failed" : n != 0 ? "found" : "none")
      .num("told", h.ask.told()).num("long_ms", ms[0]).num("short_ms", ms[1]).num("starts", h.ask.starts())
      .num("open_ms", h.ask.open_ms()).num("took_ms", h.ask.took_ms());
  if (!h.ask.why().empty()) l.word("why", h.ask.why());
  log(l, n != 0 ? LogLevel::Info : LogLevel::Warn);
}

// What came of a talk's rows, once none is held any more.
void write_rows(Hand& h, const HushTold& told) {
  if (told.stopped && !std::exchange(h.stopped, true)) log(Line("hand").word("what", "stopped"), LogLevel::Warn);
  if (told.rows != 0 || told.count == h.logged) return;
  const en::shell::HushCount &now = told.count, &was = h.logged;
  log(Line("hand").word("what", "rows").num("held", now.held - was.held).num("changed", now.changed - was.changed)
          .num("refused", now.refused - was.refused).num("lost", now.lost - was.lost).num("late", now.late - was.late)
          .num("most", now.most));
  h.logged = told.count;
}

#if EN_PROBE
// The tests': so long after the first row was held this thread falls silent for good, as if EldenNet had been stopped
// there. What it held must be put back by the file alone.
bool test_silent(const Hand& h, std::uint64_t now) {
  static const std::uint32_t after = [] {
    wchar_t text[16];
    const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_HAND_SILENT", text, 16);
    return n == 0 || n >= 16 ? 0u : static_cast<std::uint32_t>(std::wcstoul(text, nullptr, 10));
  }();
  static std::uint64_t first = 0;
  static bool said = false;
  if (after == 0) return false;
  if (first == 0 && h.hushed.told().count.held != 0) first = now;
  if (first == 0 || now - first < after) return false;
  if (!std::exchange(said, true)) log(Line("hand").word("what", "test_silent"));
  return true;
}
#endif

}  // namespace

void hand_want(const std::vector<en::core::Hush>& lines) noexcept {
  Hand* const h = g_hand.load(std::memory_order_relaxed);
  if (h == nullptr) return;
  h->order.count = static_cast<std::uint32_t>(std::min(lines.size(), h->order.rows.size()));
  std::copy_n(lines.begin(), h->order.count, h->order.rows.begin());
  h->given = true;
}

std::optional<en::core::HushNow> hand_tick(const Shell& s, const en::core::Core& core,
                                           const en::proto::WorldSnapshot* snapshot, std::uint64_t now) noexcept {
  std::optional<en::core::HushNow> out;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const bool on = s.host == nullptr && snapshot != nullptr && snapshot->life.screen == en::proto::Screen::InGame &&
                    core.state().gate_open && core.behaviour().talk_way() == en::core::TakenWay::Over;
    Hand* const h = on ? open_hand(s) : g_hand.load(std::memory_order_relaxed);
    if (h == nullptr) return;
    if (on) ask_sounds(*h, now);
    if (!on) h->order.count = 0;
    h->order.on = on;
    // The core is asked ten times a second at least; an order that isn't given again is over within a second (Hushed).
    if (std::exchange(h->given, false) || !on) h->orders.publish(h->order);
    HushTold told;
    if (!h->tolds.take(told)) return;
    write_rows(*h, told);
    out = en::shell::now_of(told);
  });
  return out;
}

void hand_step(const en::proto::GameThread& gt, ErBackend& backend, std::uint64_t now_us) noexcept {
  Hand* const h = g_hand.load(std::memory_order_acquire);
  if (h == nullptr) return;
  en::proto::ffi_guard(en::proto::Component::Task, [&] {
    const std::uint64_t now = now_us / 1'000;
#if EN_PROBE
    if (test_silent(*h, now)) return;
#endif
    HushOrder order;
    if (h->orders.take(order)) h->hushed.order(order, now);
    h->rows.at(&gt, &backend);
    if (h->hushed.step(h->hushed.busy() ? backend.line_now(gt) : 0, now)) h->tolds.publish(h->hushed.told());
    h->rows.at(nullptr, nullptr);
  });
}

}  // namespace eldennet
