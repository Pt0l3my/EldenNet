// The person one talks with turned to the player (O261, the owner's "Add turning people"): only in the eldennet.dll of
// a build with EN_HAND_TURN. The core names who, and until when (Outputs::turn, on T6); en-shell's Facing, on the
// thread that reads the game, makes of it which way and when anew, from where the two stand (en-gal's body_facing); and
// eldennet-hand.dll alone writes, looks at the place again before each step, and gives them back two seconds after
// nobody has called.
//
// - That thread is the game's own frame, so nothing it calls may wait: the file takes an order and looks at the place
//   by itself. Until 2027-01-01 the frame waited for those looks, up to 24 ms twenty times a second.
// - The file is loaded when the switch is first on in a world, and never before: with it off, nothing here runs.
// - An order that T6 doesn't give again within a second is over, and so is everything out of the world.
//
// Where a body stands in memory is told to that file and to nobody else. The log has words, counts, angles and times.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cwchar>
#include <string>
#include <utility>

#include "dll.hpp"
#include "en/hand/loader.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/proto/latest.hpp"
#include "en/shell/facing.hpp"
#include "en/shell/rings.hpp"

namespace eldennet {

using en::gal::ErBackend;
using en::ledger::TurnEnd;
using en::shell::Facing;
using en::shell::FacingAsk;
using en::shell::Line;
using en::shell::LogLevel;

namespace {

constexpr std::uint64_t kLookUs = 50'000;      // how often the two are looked at while somebody is turned or may be
constexpr std::uint64_t kOrderUs = 1'000'000;  // an order not given again for so long is over

struct Want {
  en::core::TurnOrder order;
  std::optional<std::array<float, 3>> self;
};
struct News {
  std::int32_t id = 0;  // of the turn; below 0 the file's reason not to begin it
  bool over = false;
  std::uint32_t aside = 0, head_cm = 0;  // as it began: degrees to go, and the head's height where it is known
  const char* why = "none";              // once over: who ended it, for what
  en::ledger::TurnTold told{};           // once over
};

struct Turned {
  const en::hand::Api& api;
  const en::hand::Turn& turn;
  // Between the two threads.
  en::proto::Latest<Want> wants;              // T6's
  en::shell::SpscRing<News, 16> news;         // the reading thread's
  // T6's.
  Want want_now;
  bool stopped = false;
  // The reading thread's.
  Facing facing;
  Want want;
  std::uint64_t want_us = 0, looked_us = 0;
  std::int32_t held = -1;  // the turn under way
  std::optional<News> begun;  // asked for, and not yet looked at by the file
  bool late = false;       // the order ran out
  const char* why = "file";  // what ended it: the file by itself, unless one of ours did

  explicit Turned(const en::hand::Api& file) noexcept : api(file), turn(*file.turn) {}
};
// Made on T6 when the switch is first on, and never destroyed: the reading thread may be in it.
constinit std::atomic<Turned*> g_turned{nullptr};
constinit bool g_tried = false;  // T6's

Turned* open_file(const Shell& s) {
  if (std::exchange(g_tried, true)) return g_turned.load(std::memory_order_relaxed);
  const en::hand::Loaded file = en::hand::load(s.paths.dll_dir);
  if (file.api == nullptr || file.api->turn == nullptr) {
    log(Line("turn").word("what", "missing").word("why", file.api != nullptr ? "kind" : file.why), LogLevel::Warn);
    return nullptr;
  }
  log(Line("turn").word("what", "loaded").num("abi", file.api->abi));
  Turned* const t = new Turned(*file.api);
  g_turned.store(t, std::memory_order_release);
  return t;
}

std::string_view word_of(TurnEnd end) noexcept {
  switch (end) {
    case TurnEnd::Open: return "open";
    case TurnEnd::Leaving: return "leaving";
    case TurnEnd::Back: return "back";
    case TurnEnd::Taken: return "taken";
    case TurnEnd::Gone: return "gone";
  }
  return "none";
}

void write(const News& n) {
  Line l("turn");
  if (n.over) {
    const en::ledger::TurnTold& t = n.told;
    l.word("what", "over").num("turn", static_cast<std::uint32_t>(n.id)).word("how", word_of(t.end)).word("why", n.why)
        .num("ms", t.open_ms)
        .num("back_ms", t.leaving_ms).num("aims", t.aims).num("far_deg", (t.farthest + 5) / 10).num("looks", t.looks)
        .num("writes", t.writes).num("ours", t.held[0]).num("as_before", t.at_rest[0]).num("other", t.other[0]);
  } else if (n.id >= 0) {
    l.word("what", "begun").num("turn", static_cast<std::uint32_t>(n.id)).num("deg", n.aside).num("head_cm", n.head_cm);
  } else {
    l.word("what", "refused").num("why", static_cast<std::uint32_t>(-n.id)).num("deg", n.aside);
  }
  log(l);
}

// The reading thread's look at the two, and what comes of it.
void look(Turned& t, const en::proto::GameThread& gt, ErBackend& backend) noexcept {
  t.api.heard();
  Facing::In in;
  in.order = t.want.order;
  in.self = t.want.self;
  std::optional<en::gal::BodyFacing> body;
  if (in.order.body) body = backend.body_facing(gt, *in.order.body);
  if (body) in.body = Facing::In::Body{body->feet, body->is, body->head_m};
  in.open = t.turn.open_now() != 0;
  if (t.held >= 0 && (t.begun || !in.open)) {
    News over{.id = t.held, .over = true, .why = t.why};
    const std::int32_t no = t.turn.refused(t.held);           // the file's own look spoke against it
    const bool known = t.turn.told(t.held, &over.told) != 0;  // or it is under way, or over
    if (t.begun && (known || no != 0)) {
      if (no != 0) t.begun->id = no;
      (void)t.news.try_push(*t.begun);
      t.begun.reset();
    }
    if (!in.open) {
      if (known) (void)t.news.try_push(over);
      t.begun.reset();
      t.held = -1;
    }
  }
  const FacingAsk ask = t.facing.step(in);
  if (ask.what == FacingAsk::What::Back || ask.what == FacingAsk::What::BackNow) {
    t.why = t.late ? "late" : in.order.body ? "body" : en::core::kTurnNot[static_cast<std::size_t>(in.order.why)];
  }
  switch (ask.what) {
    case FacingAsk::What::Nothing: break;
    case FacingAsk::What::Aim: t.turn.aim(ask.to); break;
    case FacingAsk::What::Back: t.turn.back(0); break;
    case FacingAsk::What::BackNow: t.turn.back(1); break;
    case FacingAsk::What::Open: {
      if (!body) break;  // it is asked for of a body alone
      en::ledger::TurnAsk place;
      place.guards = static_cast<std::uint32_t>(body->guard.size());
      for (std::size_t i = 0; i < body->guard.size(); ++i) {
        place.guard[i] = {body->guard[i].address, body->guard[i].value, 8, 0};
      }
      place.copies = 1;
      place.address[0] = body->address;
      place.rest[0] = {body->is[0], body->is[1], body->is[2], body->is[3]};
      place.to = ask.to;
      News begun{.id = t.turn.open(&place)};
      begun.aside = static_cast<std::uint32_t>(
          std::lround(std::abs(en::shell::aside(en::shell::way_of(body->is), ask.to)) / en::shell::kDegree));
      if (body->head_m && *body->head_m > 0) {
        begun.head_cm = static_cast<std::uint32_t>(std::lround(*body->head_m * 100.0f));
      }
      if (begun.id < 0) {
        (void)t.news.try_push(begun);
        break;
      }
      t.begun = begun;
      t.held = begun.id;
      t.why = "file";
      break;
    }
  }
}

#if EN_HAND
// The tests' DLL alone: ELDENNET_TEST_TURN=FROM,OVER in the environment names the nearest one between these two
// milliseconds of the world, as a talk with them would (the fake game can hold no talk of ours without GraceUI).
void tests_order(const en::proto::WorldSnapshot& now, en::core::TurnOrder& order) {
  static const std::array<std::uint32_t, 2> span = [] {
    wchar_t text[32];
    const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_TURN", text, 32);
    if (n == 0 || n >= 32) return std::array<std::uint32_t, 2>{};
    wchar_t* rest = nullptr;
    const auto from = static_cast<std::uint32_t>(std::wcstoul(text, &rest, 10));
    return std::array{from, *rest == L',' ? static_cast<std::uint32_t>(std::wcstoul(rest + 1, nullptr, 10)) : 0u};
  }();
  static const std::uint64_t first = now.mono_ms;
  if (span[1] == 0) return;
  const std::uint64_t ms = now.mono_ms - first;
  const auto nearest = std::min_element(now.chars.begin(), now.chars.end(),
                                        [](const auto& a, const auto& b) { return a.dist_m < b.dist_m; });
  order = {};
  if (ms >= span[0] && ms < span[1] && nearest != now.chars.end()) order.body = nearest->handle;
}
#endif

}  // namespace

void turn_want(const en::core::TurnOrder& order) noexcept {
  if (Turned* const t = g_turned.load(std::memory_order_relaxed)) t->want_now.order = order;
}

void turn_tick(const Shell& s, const en::core::Core& core, const en::proto::WorldSnapshot* snapshot) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const bool on = s.host == nullptr && snapshot != nullptr && snapshot->life.screen == en::proto::Screen::InGame &&
                    snapshot->player && core.state().gate_open && core.behaviour().features.turns;
    Turned* const t = on ? open_file(s) : g_turned.load(std::memory_order_relaxed);
    if (t == nullptr) return;
    if (!on) t->want_now.order = {};
    t->want_now.self.reset();
    if (on) t->want_now.self = snapshot->player->pos;
#if EN_HAND
    if (on) tests_order(*snapshot, t->want_now.order);
#endif
    t->wants.publish(t->want_now);
    for (News n; t->news.try_pop(n);) write(n);
    if (t->api.stopped() != 0 && !std::exchange(t->stopped, true)) {
      log(Line("turn").word("what", "stopped"), LogLevel::Warn);
    }
  });
}

void turn_step(const en::proto::GameThread& gt, ErBackend& backend, std::uint64_t now_us) noexcept {
  Turned* const t = g_turned.load(std::memory_order_acquire);
  if (t == nullptr) return;
  en::proto::ffi_guard(en::proto::Component::Task, [&] {
    if (t->wants.take(t->want)) t->want_us = now_us;
    t->late = now_us - t->want_us > kOrderUs;
    if (t->late) t->want.order = {};
    if (!t->want.order.body && t->held < 0) return t->facing.clear();  // nobody, or whoever was is back: the next may come
    if (now_us - t->looked_us < kLookUs) return;
    t->looked_us = now_us;
    look(*t, gt, backend);
  });
}

}  // namespace eldennet
