// GraceUI through en-overlay (dll.hpp; part 12; ARCH §1.4, §3.2's Connect and ConnectB; GraceUI eldennet-changes §14 to
// §18): T1's connect, then T6's part after each step of the core.
//
// - T1: find GraceUI and connect (`connect_overlay`), one log line either way. A failed connect leaves EldenNet
//   headless at L2 at most, nothing drawn (ARCH §10.3, "Overlay failed to install"); the launcher's hint the next time
//   it runs is its GraceUI pre-flight.
// - T6, once the link is published: the banner (ARCH §5.4, §10.3's texts, en-core's banner_text) and the pause badge
//   as notices; EldenNet's claims as a world-state provider (en-overlay's world.hpp); the Mark's hotkey on Pause when
//   the launcher's console holds Pause or debug.panel is on, and, once it is bound, the hand-over of the Marks' ring
//   (watch.hpp's MarkSource): registered unbound (GraceUI D164, another mod's hotkey took Pause first), the launcher's
//   Pause stays the Mark; the F11 view (debug.panel), whose status is filled here from the core, the task and the
//   block; and EldenNet's space (its pages, GraceUI D169; en-overlay's space.hpp): registered on T1 at the connect, and
//   on T6 its facts filled from the same sources, its events handled at each step, every command answered at once,
//   and what a command changed applied (the log's detail now) and handed to T11 for settings.toml after 300 ms of
//   quiet (D14). The space holds the log's lines from T1's first, through T11's tail, whether GraceUI answered or not.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "dll.hpp"
#include "en/augur/words.hpp"
#include "en/gal/guarded.hpp"
#include "en/gal/sys_boot.hpp"
#include "en/overlay/encyclopedia.hpp"
#include "en/overlay/overlay.hpp"
#include "en/overlay/space.hpp"
#include "en/overlay/world.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/proto/graceui_pin.hpp"
#include "en/shell/record.hpp"
#include "en/shell/types_facts.hpp"
#include "search_model.hpp"

namespace eldennet {

namespace w = en::proto::watch;
using en::shell::Line;
using en::shell::LogLevel;

constexpr int kPageUpsMost = 40;  // log lines a session for a page whose height over its speaker changed alone

struct OverlayLink {
  en::overlay::Overlay* overlay = nullptr;
  bool steps_only = false;  // a read round's: the list of steps in the picture, and nothing beside it
  // T6's own, from here on.
  bool banner_known = false;
  std::optional<en::core::BannerReason> banner;
  bool badge = false;
  std::wstring grace_logs;  // the folder of GraceUI's own logs (D84), for the archive of them all; empty: not known
  std::uint32_t world = 0xFFFFFFFFu;
  bool mark_tried = false;  // the Mark's hotkey asked for once on T6 (a GraceUI without hotkeys answers not_yet)
  bool mark_asked = false;
  bool marks_ours = false;
  bool mark_kept_told = false;  // "the launcher keeps Pause" logged, for an unbound Mark
  bool lost = false;
  bool invite = false;  // First light has asked to be shown: its invitation waits for the title or the world
  GraceUiStatus refused = GRACEUI_OK;
  GraceUiStatus page_refused = GRACEUI_OK;
  std::uint32_t plain_changes = 0;  // the surfaces' changes of Plain text logged (D268)
  bool heights_told = false;        // whether the log has what the known rows' heights came to
  std::string_view page_at;         // Floating Text: where a page was last logged to be, and its state (literals)
  std::string_view floating_state;
  bool beside_shown = false;  // the screen beside somebody, as the log last had it
  en::overlay::floating::Statures statures;  // how tall those near are, kept over a snapshot that doesn't say it
  long page_up_cm = 0;                       // how high over its speaker the page was last logged to stand
  int page_ups = 0;                          // how often that was told because it had changed alone; kPageUpsMost
  std::uint32_t choice_shown = 0;   // the rollback choice's panel last logged as shown, by its id
  std::size_t choice_focus = 0;     // and its focus as last logged
  // The journey's pictures: each answer of capture's but ok and busy, and each end but ok, logged once a session.
  std::uint32_t capture_told = 0;  // a bit by GraceUiStatus
  std::uint32_t ended_told = 0;    // a bit by GRACEUI_CAPTURE_*
  std::uint32_t portrait_told = 0;  // the portrait beside the box: each GRACEUI_PICTURE_* once a session, a bit by it
  // The browser view as last looked at (overlay_served): once a second, a change logged.
  std::uint64_t served_ms = 0;
  en::overlay::Overlay::Served served;
  bool steps_shown = false;  // a package's test steps are in the picture, as last logged
};

namespace {

#if EN_PROBE
// The section in which the launcher keeps a package's test steps for the game's picture (en-proto's steps_view.hpp), or
// null: this start runs none. Looked for once, from T1 as it connects: the launcher makes it before we are loaded. The
// view stays open for the life of the process, as the watch block's does.
en::proto::steps::Share* steps_share() noexcept {
  namespace st = en::proto::steps;
  static constinit std::atomic<st::Share*> g_share{nullptr};
  static constinit std::atomic<bool> g_looked{false};
  if (g_looked.load(std::memory_order_acquire)) return g_share.load(std::memory_order_acquire);
  const DWORD pid = GetCurrentProcessId();
  const std::wstring name = std::wstring(st::kSharePrefix) + std::to_wstring(pid);
  if (HANDLE mapping = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, name.c_str()); mapping != nullptr) {
    if (void* view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, st::kShareSize); view != nullptr) {
      auto* s = static_cast<st::Share*>(view);
      if (st::valid(*s) && s->game_pid == pid) g_share.store(s, std::memory_order_release);
    }
  }
  g_looked.store(true, std::memory_order_release);
  return g_share.load(std::memory_order_acquire);
}

// A list runs and the Pause key is the launcher's: it stays so, since GraceUI's hotkeys rest while its menu is open and a
// step may ask for that menu (WHY§1984).
bool steps_waiting() noexcept { return steps_share() != nullptr; }

// A read round (not an observer's run): EldenNet itself sleeps in it.
bool read_round(const Shell& s) noexcept {
  return s.settings.probe.round == en::shell::ProbeRound::Read && !w::observer_run(block::spike());
}

bool steps_hold_pause() noexcept {
  const en::proto::steps::Share* s = steps_share();
  return s != nullptr && s->pause_held.load(std::memory_order_acquire) != 0;
}
#else
constexpr bool steps_waiting() noexcept { return false; }
constexpr bool read_round(const Shell&) noexcept { return false; }
constexpr bool steps_hold_pause() noexcept { return false; }
#endif

}  // namespace

// journey.pictures' bounds in settings.toml are the rules' own (pictures.hpp).
static_assert(en::shell::kJourneyPictures.lo == en::overlay::Pictures::kMinLimit &&
              en::shell::kJourneyPictures.hi == en::overlay::Pictures::kMaxLimit);
// The chat box's in settings.toml are the box's own (surfaces.hpp, proposal 0012 §3.6).
static_assert(en::shell::kChatSize.lo == en::overlay::surfaces::kBoxSizePct.lo &&
              en::shell::kChatSize.hi == en::overlay::surfaces::kBoxSizePct.hi &&
              en::shell::kChatWidth.lo == en::overlay::surfaces::kBoxWidthPct.lo &&
              en::shell::kChatWidth.hi == en::overlay::surfaces::kBoxWidthPct.hi &&
              en::shell::kChatRows.lo == en::overlay::surfaces::kBoxRowsRange.lo &&
              en::shell::kChatRows.hi == en::overlay::surfaces::kBoxRowsRange.hi &&
              en::shell::kChatOpacity.lo == en::overlay::surfaces::kBoxOpacityPct.lo &&
              en::shell::kChatOpacity.hi == en::overlay::surfaces::kBoxOpacityPct.hi);
// Floating Text's are its own (floating.hpp, O257).
static_assert(en::shell::kFloatingSize.lo == en::overlay::floating::kSizeMin &&
              en::shell::kFloatingSize.hi == en::overlay::floating::kSizeMax &&
              en::shell::kFloatingHeight.lo == en::overlay::floating::kHeightMin &&
              en::shell::kFloatingHeight.hi == en::overlay::floating::kHeightMax);
static_assert(en::shell::kOffersScreen[static_cast<std::size_t>(en::overlay::beside::When::Near)] == "near" &&
              en::shell::kOffersScreen[static_cast<std::size_t>(en::overlay::beside::When::Key)] == "key" &&
              en::shell::kOffersScreen[static_cast<std::size_t>(en::overlay::beside::When::Never)] == "never");

namespace {

// The core's newest changes and Augur's newest events, for the view (T6 alone): rings of the last kViewChanges and
// kViewEvents, which fill_view copies into the view's fixed status (nothing allocated, here or on the present thread).
constinit en::overlay::ChangeRing g_changes{};
constinit en::overlay::EventRing g_events{};
// The gear's sheet (proposal 0012 §3.6) as last logged: its opening and closing are told at debug.
constinit bool g_sheet_open = false;

#if EN_PROBE
// The tests' hits file (a probe build's alone, at the path ELDENNET_TEST_HITS names): what the chat box's pointer can
// click now, on the screen, for the fake game's pointer to aim at (tests/fakegame's --pointer), written again when it
// changes. Kinds, indexes and pixels only: no name, no text.
constinit std::array<char, 8192> g_hits_last{};
constinit std::size_t g_hits_len = 0;

void write_hits(const en::overlay::Surfaces& sf) {
  wchar_t path[1024];
  const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_HITS", path, 1024);
  if (n == 0 || n >= 1024) return;
  std::string text;
  const auto rect = [&](const char* what, const en::overlay::surfaces::BoxRect& r) {
    text += what;
    text += ' ' + std::to_string(std::lround(r.left)) + ' ' + std::to_string(std::lround(r.top)) + ' ' +
            std::to_string(std::lround(r.left + r.width)) + ' ' + std::to_string(std::lround(r.top + r.height)) + '\n';
  };
  const auto hits = [&](const en::overlay::surfaces::HitMap& m, const en::overlay::surfaces::BoxRect& at) {
    for (std::size_t i = 0; i < m.count; ++i) {
      const en::overlay::surfaces::Hit& h = m.hits[i];
      text += std::string(en::overlay::surfaces::to_string(h.kind)) + ' ' + std::to_string(h.index) + ' ' +
              std::to_string(std::lround(at.left + h.x0)) + ' ' + std::to_string(std::lround(at.top + h.y0)) + ' ' +
              std::to_string(std::lround(at.left + h.x1)) + ' ' + std::to_string(std::lround(at.top + h.y1)) + '\n';
    }
  };
  text += sf.mouse() ? "mouse 1\n" : "mouse 0\n";
  if (sf.holding()) {
    rect("box", sf.box_on_screen());
    hits(sf.hits(), sf.box_on_screen());
  }
  if (sf.sheet_open()) {
    rect("sheet", sf.sheet_on_screen());
    hits(sf.sheet_hits(), sf.sheet_on_screen());
  }
  // The screen beside somebody, by its panel's number: GraceUI's test build tells the stand-in game how it stands.
  if (sf.beside_shown()) text += "beside " + std::to_string(sf.beside_panel()) + '\n';
  if (text.size() > g_hits_last.size()) return;
  if (text.size() == g_hits_len && std::equal(text.begin(), text.end(), g_hits_last.begin())) return;
  if (!write_text(std::wstring(path, n), text)) return;
  std::copy(text.begin(), text.end(), g_hits_last.begin());
  g_hits_len = text.size();
}
#endif

en::overlay::EventFrom from_of(en::augur::SourceId s) noexcept {
  switch (s) {
    case en::augur::SourceId::Lifecycle: return en::overlay::EventFrom::Lifecycle;
    case en::augur::SourceId::SnapshotDiff:
    case en::augur::SourceId::FlagWatch:
    case en::augur::SourceId::Timer:
    case en::augur::SourceId::Hook: return en::overlay::EventFrom::World;
    case en::augur::SourceId::Pipeline:
    case en::augur::SourceId::Subscriber: break;
  }
  return en::overlay::EventFrom::Other;
}

// An event as the view lists it: Augur's words and numbers only (words.hpp), never a handle, a key or a name.
en::overlay::ViewEvent view_event(const en::augur::Event& ev) noexcept {
  namespace a = en::augur;
  en::overlay::ViewEvent v;
  v.kind = a::kind_word(ev.kind);
  v.cls = a::to_string(ev.event_class);
  v.from = from_of(ev.source);
  if (ev.subject) {
    v.subject = a::to_string(ev.subject->kind);
    v.subject_id = ev.subject->kind == a::ActorRef::Kind::Persona || ev.subject->kind == a::ActorRef::Kind::Card;
    v.id = ev.subject->id;
  }
  const a::Reason r = a::reason(ev);
  v.reason = r.word;
  v.reason_number = r.has_number;
  v.number = r.number;
  v.count = ev.count;
  v.merged = ev.merged;
  v.radius = a::to_string(ev.radius);
  v.audience = static_cast<std::uint32_t>(ev.audience.size());
  if (!ev.audience.empty()) {
    v.first = en::overlay::ViewAudienceRow{ev.audience.front().persona.index, a::to_string(ev.audience.front().how)};
  }
  v.at_ms = ev.t_mono_ms;
  return v;
}


const char* how_word(std::uint32_t how) noexcept {
  switch (how) {
    case GRACEUI_SYS_BY_NAME: return "name";
    case GRACEUI_SYS_BY_SCAN: return "scan";
    case GRACEUI_SYS_BY_PATH: return "path";
    default: return "none";
  }
}

std::string version_word(std::uint32_t v) {
  return std::to_string(GRACEUI_VERSION_MAJOR(v)) + "." + std::to_string(GRACEUI_VERSION_MINOR(v)) + "." +
         std::to_string(GRACEUI_VERSION_PATCH(v));
}

en::overlay::WorldInputs::Where where_of(en::core::Phase p) noexcept {
  using Where = en::overlay::WorldInputs::Where;
  switch (p) {
    case en::core::Phase::Title: return Where::Title;
    case en::core::Phase::Loading: return Where::Loading;
    case en::core::Phase::Playthrough:
    case en::core::Phase::InWorld: return Where::World;
    case en::core::Phase::Banner: return Where::Stopped;
    case en::core::Phase::Gate:
    case en::core::Phase::Ready: break;
  }
  return Where::Starting;
}

void fill_view(const Shell& s, const en::core::Core& core, const en::proto::WorldSnapshot* latest,
               std::uint64_t tripped, const en::overlay::Overlay& o, en::overlay::ViewStatus& v) {
  const en::core::State& cs = core.state();
  v.version = kVersion;
  v.label = kVersionLabel.data();  // a string literal (EN_DLL_VERSION_LABEL), NUL-terminated
  v.probe_build = kProbeBuild;
  v.init = w::to_string(block::init_state());
  const block::Items items = block::items_seen();
  v.items_resolved = items.resolved;
  v.items_total = items.total;
  v.passes = items.passes;
  v.phase = en::core::to_string(cs.phase);
  v.level = en::core::to_string(cs.level);
  v.banner = cs.banner ? en::core::to_string(*cs.banner) : "none";
  v.gate_open = cs.gate_open;
  v.gate_why = en::core::to_string(cs.gate_why);
  v.dormant = cs.dormant;
  v.badge = cs.badge;
  if (const en::gal::GalTask* task = s.task_set.load(std::memory_order_acquire) ? s.task : nullptr) {
    const en::gal::TaskStatus& st = task->status();
    const en::gal::GuardedReader& reader = task->backend().reader();
    v.snapshots = st.snapshots.load(std::memory_order_relaxed);
    v.task_p99_us = static_cast<std::uint32_t>(st.task_us.percentile_us(990));
    v.read_mode = en::gal::to_string(st.mode.load(std::memory_order_relaxed));
    v.throttled = st.throttled.load(std::memory_order_relaxed);
    v.copies = reader.total_copies();
    static_assert(en::gal::kFaultKinds == en::overlay::kViewFaultKinds);
    for (std::size_t k = 0; k < en::gal::kFaultKinds; ++k) {
      const auto kind = static_cast<en::gal::FaultKind>(k);
      v.fault_names[k] = en::gal::to_string(kind);
      v.faults[k] = reader.faults(kind);
    }
  }
  v.have_health = latest != nullptr;
  if (latest != nullptr) v.health = latest->health;
  v.tripped = tripped;
  v.marks = block::marks();
  v.mark_source = w::to_string(block::mark_source());
  v.graceui_version = o.graceui_version();
  g_events.copy_to(v.events);
  v.events_seen = g_events.seen();
  g_changes.copy_to(v.changes);
  v.now_ms = mono_ms();
}

// EldenNet's space and what its commands changed, T6's alone, made at its first wake and never destroyed (R14).
// The chat box's settings as the surfaces take them (proposal 0012 §3.6).
en::overlay::surfaces::BoxStyle box_style(const en::shell::ChatBoxSettings& c) noexcept {
  en::overlay::surfaces::BoxStyle b;
  b.size_pct = c.size;
  b.width_pct = c.width;
  b.rows = c.rows;
  b.text = c.text_size;
  b.opacity_pct = c.opacity;
  b.times = c.times;
  b.stay = c.stay;
  b.x = c.x;  // where the player left it (§3.9)
  b.y = c.y;
  b.attach_x = static_cast<en::overlay::surfaces::AttachX>(c.attach_x);
  b.attach_y = static_cast<en::overlay::surfaces::AttachY>(c.attach_y);
  return en::overlay::surfaces::clamped(b);
}

en::overlay::floating::Style floating_style(const en::shell::FloatingSettings& f) noexcept {
  return en::overlay::floating::Style{f.size, f.height, f.name, f.bold};
}

// What this build does with the game's own talk (O267), for the pages: from debug.game_talk or the test build's own way.
en::overlay::GameTalk talk_shown(const Shell& s) noexcept {
  switch (s.settings.behaviour.game_talk) {
    case en::core::TakenWay::Off: return en::overlay::GameTalk::None;
    case en::core::TakenWay::Dry: return en::overlay::GameTalk::Tries;
    case en::core::TakenWay::After:
    case en::core::TakenWay::Over: return en::overlay::GameTalk::Speaks;
  }
  return en::overlay::GameTalk::None;
}

// The parts that not every build has (O261, O286): a switch is on the pages only where something answers to it.
en::overlay::Does does_shown(const Shell& s) noexcept {
  return {.talk = talk_shown(s),
#if EN_HAND_TURN
          .turns = true,
#endif
#if EN_ANSWERS
          .answers = true,
#ifdef GRACEUI_TAP_ON_GOODS  // GraceUI's header knows of presses on a page of goods (D556)
          .buys = true,
#endif
#endif
  };
}

struct SpaceState {
  explicit SpaceState(const en::overlay::Does& does) : space(en::overlay::described(false, does).settings) {}

  en::overlay::Space space;
  std::map<std::string, en::shell::SettingsEdit> edits;  // every edit of the session, by key
  std::uint64_t changed_ms = 0;                           // the last change, for D14's 300 ms of quiet
  bool unwritten = false;
  std::uint64_t posted_ms = 0;  // when T11 was last given them
  en::shell::ChatBoxSettings chat;  // the chat box's settings: settings.toml's at the start, the pages' since
  en::shell::FloatingSettings floating;  // Floating Text's, likewise
  std::uint8_t offers_screen = 1;  // when the screen beside somebody shows, likewise (kOffersScreen's index)
  std::uint32_t offers_size = 100;  // how large it is
  bool offers_faces_me = true;      // and whether it always turns to the Tarnished
  en::shell::Settings file;  // settings.toml as last read (the defaults if it was refused), for what changes by hand
  bool file_read = false;    // whether it was ever read without a problem: a refused edit then keeps what it held
};
constinit SpaceState* g_space = nullptr;

// A setting's value as the space keeps it.
nlohmann::json page_value(const en::shell::SettingsEdit& e) {
  if (e.is_text) return e.text;
  if (!e.is_number) return e.flag;
  if (e.number == std::floor(e.number)) return static_cast<std::int64_t>(e.number);
  return e.number;
}

SpaceState& space_state(const Shell& s) {
  if (g_space == nullptr) {
    g_space = new SpaceState(does_shown(s));
    // The values settings.toml gave at Settings (the defaults if it was refused).
    en::overlay::Space& sp = g_space->space;
    for (const en::shell::SettingsEdit& v : en::shell::page_values(s.settings)) {  // the space keeps its own keys alone
      if (!v.allow) sp.set_value(v.key, page_value(v));
    }
    g_space->file = s.settings;
    g_space->file_read = !s.settings_refused;
    sp.set_setup_done(s.settings.setup_done);
    sp.set_book_whole(s.settings.book_whole);
    g_space->chat = s.settings.chat;
    g_space->floating = s.settings.floating;
    g_space->offers_screen = s.settings.offers_screen;
    g_space->offers_size = s.settings.offers_size;
    g_space->offers_faces_me = s.settings.offers_faces_me;
  }
  return *g_space;
}

en::overlay::Level level_of(en::core::Level l) noexcept {
  switch (l) {
    case en::core::Level::Starting: return en::overlay::Level::Starting;
    case en::core::Level::L1: return en::overlay::Level::Inactive;
    case en::core::Level::L2: return en::overlay::Level::Observing;
    case en::core::Level::L3: return en::overlay::Level::SpeakingInPart;
    case en::core::Level::L4: return en::overlay::Level::Speaking;
  }
  return en::overlay::Level::Starting;
}

en::overlay::Stop stop_of(const std::optional<en::core::BannerReason>& r) noexcept {
  using S = en::overlay::Stop;
  if (!r) return S::None;
  switch (*r) {
    case en::core::BannerReason::UnknownBuild: return S::UnknownBuild;
    case en::core::BannerReason::AntiCheat: return S::AntiCheat;
    case en::core::BannerReason::NotStarted: return S::NotStarted;
    case en::core::BannerReason::DiscoveryFailed: return S::DiscoveryFailed;
    case en::core::BannerReason::RegisterFaulted: return S::RegisterFaulted;
    case en::core::BannerReason::Inert: return S::Inert;
    case en::core::BannerReason::SessionFailed: return S::SessionFailed;
    case en::core::BannerReason::TaskTripped: return S::TaskTripped;
    case en::core::BannerReason::SpikeRun: return S::SpikeRun;
    case en::core::BannerReason::CoreFault: return S::CoreFault;
  }
  return S::None;
}

en::overlay::Where place_of(en::core::Phase p) noexcept {
  using W = en::overlay::Where;
  switch (p) {
    case en::core::Phase::Gate:
    case en::core::Phase::Ready: return W::Starting;
    case en::core::Phase::Banner: return W::Stopped;
    case en::core::Phase::Title: return W::Title;
    case en::core::Phase::Playthrough:
    case en::core::Phase::InWorld: return W::World;
    case en::core::Phase::Loading: return W::Loading;
  }
  return W::Starting;
}

en::overlay::Unclean unclean_of(en::core::Unclean u) noexcept {
  using U = en::overlay::Unclean;
  switch (u) {
    case en::core::Unclean::None: return U::None;
    case en::core::Unclean::Gap: return U::Gap;
    case en::core::Unclean::SessionFailed: return U::SessionFailed;
    case en::core::Unclean::AntiCheat: return U::AntiCheat;
    case en::core::Unclean::CoopMod: return U::CoopMod;
    case en::core::Unclean::NotSolo: return U::NotSolo;
    case en::core::Unclean::Lobby: return U::Lobby;
    case en::core::Unclean::Loading: return U::Loading;
    case en::core::Unclean::Unread: return U::Unread;
  }
  return U::Loading;
}

en::overlay::Reading reading_of(en::gal::TaskState t) noexcept {
  using R = en::overlay::Reading;
  switch (t) {
    case en::gal::TaskState::Registered: return R::Registered;
    case en::gal::TaskState::PhaseA: return R::PhaseA;
    case en::gal::TaskState::Running: return R::Running;
    case en::gal::TaskState::Inert: return R::Inert;
  }
  return R::None;
}

// A line's level, as the logger kept it, for its row in System › Logs (its Level filter, GraceUI D257).
en::overlay::LogLevel log_level_of(en::shell::LogLevel l) noexcept {
  using L = en::overlay::LogLevel;
  switch (l) {
    case en::shell::LogLevel::Error: return L::Error;
    case en::shell::LogLevel::Warn: return L::Warning;
    case en::shell::LogLevel::Info: return L::Info;
    case en::shell::LogLevel::Debug: return L::Debug;
  }
  return L::Info;
}

// What the space shows, from the core, the task, the block and the shell; `banner` keeps the banner's words alive.
void fill_space(const Shell& s, const en::core::Core& core, const en::proto::WorldSnapshot* latest,
                std::uint64_t tripped, std::uint32_t graceui, std::string& banner, en::overlay::SpaceFacts& f) {
  const en::core::State& cs = core.state();
  f.version = kVersion;
  f.label = kVersionLabel;  // the build's label (EN_VERSION_LABEL): Docs' About, the bug report
  f.graceui = graceui;
  f.floor = en::proto::graceui_pin::kFloor;
  f.init = block::init_state();
  f.level = level_of(cs.level);
  f.stop = stop_of(cs.banner);
  banner = cs.banner ? en::core::banner_text(*cs.banner, build_word(s), core.banner_detail()) : std::string();
  f.stop_text = banner;
  f.stop_own_files = cs.banner == en::core::BannerReason::DiscoveryFailed && en::core::own_files_reason(core.banner_detail());
  f.where = place_of(cs.phase);
  f.gate_open = may_call(s, core);
  f.gate_why = unclean_of(cs.gate_why);
  f.dormant = cs.dormant;
  f.waits_long = cs.waits_long;
  f.no_reading = s.no_reading;
  f.badge = cs.badge;
  f.build_known = s.game_version_known;
  f.build = s.game_version;
  f.build_supported = s.build_supported;
  if (const en::gal::GalTask* task = s.task_set.load(std::memory_order_acquire) ? s.task : nullptr) {
    const en::gal::TaskStatus& st = task->status();
    f.reading = reading_of(st.state.load(std::memory_order_relaxed));
    f.snapshots = st.snapshots.load(std::memory_order_relaxed);
    f.task_p99_us = static_cast<std::uint32_t>(st.task_us.percentile_us(990));
  }
  f.have_health = latest != nullptr;
  if (latest != nullptr) f.health = latest->health;
  f.tripped = tripped;
  f.watcher = s.watcher_started.load(std::memory_order_relaxed);
  f.logger = s.logger_started;
  f.log_dropped = log_dropped();
  // Asked to write now: by the setting at the start, an S0 session, or Workshop's Record this session (stopped there:
  // not asked; a file that could not be opened: asked, and not writing).
  using Why = en::proto::RecordingWhy;
  f.recording_asked = s.record.why == Why::AtStart || s.record.why == Why::TestRun || s.record.why == Why::StartedHere ||
                      s.record.why == Why::Failed;
  f.recording = s.recording.load(std::memory_order_relaxed);
  f.recorded = s.recorded.load(std::memory_order_relaxed);
  f.launcher = block::attached();
  f.settings_refused = s.settings_refused;
  const Unsaved left = unsaved();
  f.unsaved_settings = left.settings;
  f.unsaved_providers = left.providers;
  f.unsaved_keys = left.secrets;
  for (en::core::MemoryTrouble& t : core.part_troubles()) {
    f.part_troubles.push_back({std::move(t.words), std::move(t.fix), t.off});
  }
  f.talk_off = core.off(en::core::Part::Conversation);
  for (en::core::MemoryTrouble& t : core.memory_troubles()) {
    f.memory_troubles.push_back({std::move(t.words), std::move(t.fix), t.off});
  }
  f.session_ms = since_ms();
}

// A capture's end in the log's words (GraceUI D369).
const char* capture_word(std::uint32_t status) noexcept {
  switch (status) {
    case GRACEUI_CAPTURE_OK: return "ok";
    case GRACEUI_CAPTURE_OVERLAID: return "overlaid";
    case GRACEUI_CAPTURE_FAILED: return "failed";
    case GRACEUI_CAPTURE_OFF: return "off";
    default: return "other";
  }
}

// How the portrait beside the chat box went, likewise (GraceUI D434).
const char* portrait_word(std::uint32_t status) noexcept {
  switch (status) {
    case GRACEUI_PICTURE_READY: return "ready";
    case GRACEUI_PICTURE_NOT_THERE: return "not_there";
    case GRACEUI_PICTURE_OFF: return "off";
    case GRACEUI_PICTURE_GONE: return "gone";
    default: return "other";
  }
}

// O243: the portrait of one whom the Tarnished may later speak with where they have no body, taken once a journey from
// the player's own screen while the character stands in it: the core says whose is due (Core::portrait_due), the square
// is head and shoulders whole and near enough, nobody before them (portrait_of), and it lay in the same place in the
// snapshot before (Portraits::still). A capture asked is tried again two seconds later at the soonest, whatever became
// of it. Nothing where GraceUI cannot draw it.
void portrait(Shell& s, const en::core::Core& core, en::overlay::Overlay& o, const en::proto::WorldSnapshot* latest,
              std::uint64_t now) {
  const en::overlay::Surfaces* sf = o.surfaces();
  if (latest == nullptr || !o.portraits() || sf == nullptr || !sf->display().known() || !s.portraits.ready(now)) return;
  const std::optional<en::core::Core::PortraitDue> due = core.portrait_due();
  if (!due) return;
  const std::optional<en::overlay::Crop> crop =
      en::overlay::portrait_of(due->at.camera, due->at.feet, {due->low_m, due->high_m}, due->player,
                               sf->display().width, sf->display().height);
  if (!crop || !s.portraits.still(*crop, latest->mono_ms)) return;
  s.portraits.tried(now);
  std::uint64_t ticket = 0;
  const GraceUiStatus st = o.capture(en::overlay::Portraits::key(due->journey, due->persona), crop, ticket, true);
  if (st != GRACEUI_OK) return;
  s.portraits.asked(ticket, due->journey, due->persona);
  log(Line("portrait").word("capture", "asked"));
}

const char* note_word(en::overlay::SpaceNote::What w) noexcept {
  switch (w) {
    case en::overlay::SpaceNote::What::Watched: return "watched";
    case en::overlay::SpaceNote::What::Unwatched: return "unwatched";
    case en::overlay::SpaceNote::What::Command: return "command";
  }
  return "none";
}

// What the commands changed: the log's detail at once (its effect "now"); the rest at the next launch. Each change
// joins the session's edits, which T11 writes once the pages have been quiet for 300 ms (D14). The AI pages' preset and
// each job's model are providers.toml's (ai.cpp): made at once, the next request taking them.
// One of the chat box's settings changed from the pages: `c` with it applied, or false for a key or a value outside its
// description (which the space refuses before this).
bool chat_edit(en::shell::ChatBoxSettings& c, const en::shell::SettingsEdit& e) noexcept {
  const auto whole = [&](en::core::WholeBounds b, std::uint32_t& to) {
    if (!e.is_number || e.number != std::floor(e.number) || e.number < b.lo || e.number > b.hi) return false;
    to = static_cast<std::uint32_t>(e.number);
    return true;
  };
  if (e.key == "chat.size") return whole(en::shell::kChatSize, c.size);
  if (e.key == "chat.width") return whole(en::shell::kChatWidth, c.width);
  if (e.key == "chat.rows") return whole(en::shell::kChatRows, c.rows);
  if (e.key == "chat.text_size") return whole(en::shell::kChatTextSize, c.text_size);
  if (e.key == "chat.opacity") return whole(en::shell::kChatOpacity, c.opacity);
  if (e.key == "chat.times" || e.key == "chat.stay") {
    if (e.is_number || e.is_text) return false;
    (e.key == "chat.times" ? c.times : c.stay) = e.flag;
    return true;
  }
  return false;
}

// The same for one of Floating Text's settings (O257).
bool floating_edit(en::shell::FloatingSettings& f, const en::shell::SettingsEdit& e) noexcept {
  if (e.key == "floating.size") {
    if (!e.is_number || e.number != std::floor(e.number) || e.number < en::shell::kFloatingSize.lo ||
        e.number > en::shell::kFloatingSize.hi) {
      return false;
    }
    f.size = static_cast<std::uint32_t>(e.number);
    return true;
  }
  if (e.key == "floating.height") {
    if (!e.is_number || !(e.number >= en::shell::kFloatingHeight.lo) || !(e.number <= en::shell::kFloatingHeight.hi)) {
      return false;
    }
    f.height = static_cast<float>(e.number);
    return true;
  }
  if (e.is_number || e.is_text || (e.key != "floating.name" && e.key != "floating.bold")) return false;
  (e.key == "floating.name" ? f.name : f.bold) = e.flag;
  return true;
}

// Proposal 0012 §3.9: the chat box's place, kept as the pages' settings are (D14: written once they have been quiet
// for 300 ms): where the player left it, or its first place for Reset place and size. Its width and rows go to the page
// too; the box takes all of it back through style() at the next tick.
void keep_place(SpaceState& st, std::uint64_t now) {
  const en::shell::ChatBoxSettings& c = st.chat;
  const auto number = [&](const char* key, double v) {
    en::shell::SettingsEdit e;
    e.key = key;
    e.is_number = true;
    e.number = v;
    st.edits[key] = std::move(e);
  };
  const auto word = [&](const char* key, std::string_view v) {
    en::shell::SettingsEdit e;
    e.key = key;
    e.is_text = true;
    e.text = std::string(v);
    st.edits[key] = std::move(e);
  };
  number("chat.x", std::round(static_cast<double>(c.x) * 10000.0) / 10000.0);
  number("chat.y", std::round(static_cast<double>(c.y) * 10000.0) / 10000.0);
  word("chat.attach_x", en::shell::kChatAttachX[c.attach_x % en::shell::kChatAttachX.size()]);
  word("chat.attach_y", en::shell::kChatAttachY[c.attach_y % en::shell::kChatAttachY.size()]);
  st.changed_ms = now;
  st.unwritten = true;
}

// §3.6: the gear's sheet sets the same keys as their page (their one home), and they are kept as the pages' edits are.
void placed(SpaceState& st, const en::overlay::surfaces::BoxStyle& b, std::uint64_t now) {
  en::shell::ChatBoxSettings& c = st.chat;
  c.size = b.size_pct;
  c.width = b.width_pct;
  c.rows = b.rows;
  c.text_size = b.text;
  c.opacity = b.opacity_pct;
  c.times = b.times;
  c.x = b.x;
  c.y = b.y;
  c.attach_x = static_cast<std::uint8_t>(b.attach_x);
  c.attach_y = static_cast<std::uint8_t>(b.attach_y);
  st.space.set_value("chat.size", c.size);
  st.space.set_value("chat.width", c.width);
  st.space.set_value("chat.rows", c.rows);
  st.space.set_value("chat.text_size", c.text_size);
  st.space.set_value("chat.opacity", c.opacity);
  st.space.set_value("chat.times", c.times);
  for (const auto& [key, value] :
       {std::pair{"chat.size", c.size}, std::pair{"chat.width", c.width}, std::pair{"chat.rows", c.rows},
        std::pair{"chat.text_size", c.text_size}, std::pair{"chat.opacity", c.opacity}}) {
    en::shell::SettingsEdit e;
    e.key = key;
    e.is_number = true;
    e.number = value;
    st.edits[key] = std::move(e);
  }
  en::shell::SettingsEdit times;
  times.key = "chat.times";
  times.flag = c.times;
  st.edits[times.key] = std::move(times);
  keep_place(st, now);
  log(Line("setting").word("key", "chat.place").word("effect", "now"));
}

// The session's edits to settings.toml, once they have been quiet for 300 ms (D14).
void flush_settings(SpaceState& st, std::uint64_t now) {
  if (st.unwritten && now - st.changed_ms >= 300) {
    std::vector<en::shell::SettingsEdit> all;
    for (const auto& [key, e] : st.edits) all.push_back(e);
    post_settings_write(std::move(all));
    st.unwritten = false;
    st.posted_ms = now;
  }
}

// One changed setting put into effect, from the pages or from the player's own edit of settings.toml; false, logged by
// its key alone, for one outside its bounds.
bool apply_edit(Shell& s, SpaceState& st, const en::shell::SettingsEdit& e, bool by_hand) {
  const auto said = [&](const char* effect, LogLevel level = LogLevel::Info) {
    Line l("setting");
    l.word("key", e.key).word("effect", effect);
    if (by_hand) l.word("by", "hand");
    log(l, level);
  };
  // A behaviour key (features.*, range.*, pacing.*; ARCH §11.5, WHY§476) goes to the core at the next step (ARCH
  // §11.6); one the core would refuse (out of its bounds, or of the wrong type) is neither applied nor written.
  if (en::shell::is_behaviour_key(e.key)) {
    en::core::Behaviour b;
    if (!en::shell::edit_behaviour(b, e) || en::core::check_behaviour(b)) {
      said("refused", LogLevel::Warn);
      return false;
    }
    s.behaviour_edits.push_back(e);
    said("next_step");
    return true;
  }
  if (e.key == "debug.log_level") {
    constexpr std::array<std::string_view, 4> kLevels = {"error", "warn", "info", "debug"};
    for (std::size_t i = 0; i < kLevels.size(); ++i) {
      if (e.text == kLevels[i]) set_log_level(static_cast<LogLevel>(i));
    }
  }
  // The chat box's settings (proposal 0012 §3.6): the surfaces take them at the next tick, the box open or not. The
  // space checked each against its description; anything else is neither applied nor written.
  if (e.key.rfind("chat.", 0) == 0) {
    if (!chat_edit(st.chat, e)) {
      said("refused", LogLevel::Warn);
      return false;
    }
    said("now");
    return true;
  }
  if (e.key == en::overlay::kSearchModelKey) {  // the bigger search model (O284), likewise: picked, it is fetched
    if (!search_model_pick(e)) {
      said("refused", LogLevel::Warn);
      return false;
    }
    said("now");
    return true;
  }
  if (e.key.rfind("voice.", 0) == 0) {  // the spoken voices' (O260), likewise
    if (!voice_change(s, e)) {
      said("refused", LogLevel::Warn);
      return false;
    }
    said("now");
    return true;
  }
  if (e.key.rfind("floating.", 0) == 0) {  // Floating Text's (O257), likewise
    if (!floating_edit(st.floating, e)) {
      said("refused", LogLevel::Warn);
      return false;
    }
    said("now");
    return true;
  }
  if (e.key == en::shell::kOffersKey) {  // when the screen beside somebody shows (proposal 0024 §4), likewise
    const auto at = std::ranges::find(en::shell::kOffersScreen, std::string_view(e.text));
    if (!e.is_text || at == en::shell::kOffersScreen.end()) {
      said("refused", LogLevel::Warn);
      return false;
    }
    st.offers_screen = static_cast<std::uint8_t>(at - en::shell::kOffersScreen.begin());
    said("now");
    return true;
  }
  if (e.key == en::shell::kOffersSizeKey) {  // ...and how large it is
    if (!e.is_number || e.number < en::shell::kOffersSize.lo || e.number > en::shell::kOffersSize.hi) {
      said("refused", LogLevel::Warn);
      return false;
    }
    st.offers_size = static_cast<std::uint32_t>(e.number);
    said("now");
    return true;
  }
  if (e.key == en::shell::kOffersFacesKey) {  // ...and whether it turns to the Tarnished wherever they stand
    if (e.is_text || e.is_number) {
      said("refused", LogLevel::Warn);
      return false;
    }
    st.offers_faces_me = e.flag;
    said("now");
    return true;
  }
  // The journey's pictures (S14.3.e): the next moment's capture reads the limit. The space checked it is a whole
  // number within its bounds; anything else is neither applied nor written.
  if (e.key == "journey.pictures") {
    if (!e.is_number || e.number < en::shell::kJourneyPictures.lo || e.number > en::shell::kJourneyPictures.hi) {
      said("refused", LogLevel::Warn);
      return false;
    }
    s.pictures.set_limit(static_cast<std::uint32_t>(e.number));
  }
  // EldenNet itself (PAGES §4.5): off, no model is called from now on, and the next start stops at the settings; on again,
  // that pause ends. With the game closed nothing speaks, and the dashboard's own checks of a server stay as they are.
  if (e.key == "enabled" && s.host == nullptr) ai_pause(s, !e.flag);
  const bool now_key = e.key == "debug.log_level" || e.key == "journey.pictures" ||
                       e.key == en::overlay::kSetupDone || e.key == en::overlay::kBookWhole;
  said(now_key ? "now" : "next_launch");
  return true;
}

void apply_changes(Shell& s, SpaceState& st, std::uint64_t now) {
  for (en::overlay::Space::Change& c : st.space.take_changes()) {
    if (c.key == "ai.where" || c.key.rfind("slots.", 0) == 0) {
      ai_change(s, st.space, c);
      continue;
    }
    en::shell::SettingsEdit e;
    e.key = c.key;
    if (c.value.is_object()) {  // Characters › NPC types: a row's whole set of allowances
      std::optional<en::shell::SettingsEdit> set = en::shell::allow_edit(c.key, c.value);
      if (!set) continue;
      e = std::move(*set);
    } else if (c.value.is_boolean()) {
      e.flag = c.value.get<bool>();
    } else if (c.value.is_string()) {
      e.is_text = true;
      e.text = c.value.get<std::string>();
    } else if (c.value.is_number()) {
      e.is_number = true;
      e.number = c.value.get<double>();
    } else {
      continue;
    }
    // Reset place and size (§3.9): the box's place back to its first, beside its width and rows.
    if (c.key == en::overlay::kChatPlace) {
      const en::shell::ChatBoxSettings home;
      st.chat.x = home.x;
      st.chat.y = home.y;
      st.chat.attach_x = home.attach_x;
      st.chat.attach_y = home.attach_y;
      keep_place(st, now);
      log(Line("setting").word("key", c.key).word("effect", "now"));
      continue;
    }
    if (!apply_edit(s, st, e, false)) continue;
    st.edits[c.key] = std::move(e);
    st.changed_ms = now;
    st.unwritten = true;
  }
  flush_settings(st, now);
}

// The config folder's files as T10 read them again (watcher.cpp; ARCH §11.6): what the player changed in settings.toml
// by hand takes effect as the pages' own change does, and is shown on them; it is in the file already, so it isn't
// written again. A file that is refused changes nothing: the pages say so, and change none of its settings until it is
// mended.
void take_config(Shell& s, SpaceState& st) {
  const std::unique_ptr<ConfigAgain> again(s.config_next.exchange(nullptr, std::memory_order_acq_rel));
  if (!again) return;
  ai_files_again(*again, s);
  // Read before the pages' last change was written: that write brings another reading.
  if (!again->settings || st.unwritten || (st.posted_ms != 0 && again->at_ms <= st.posted_ms)) return;
  if (const Unsaved left = unsaved(); left.settings || (left.saved_ms != 0 && again->at_ms <= left.saved_ms)) return;
  const en::shell::LoadedSettings now =
      en::shell::parse_settings(*again->settings, kProbeBuild, en::shell::game_talk_of(kGameTalk));
  const bool was_refused = std::exchange(s.settings_refused, now.refused);
  std::size_t taken = 0;
  if (now.refused) {
    for (const en::shell::SettingsProblem& p : now.problems) {
      log(Line("settings_problem").word("where", p.where.empty() ? "file" : p.where), LogLevel::Warn);
    }
  } else {
    for (const en::shell::SettingsEdit& e : en::shell::changed_by_hand(st.file, now.settings)) {
      const auto written = st.edits.find(e.key);
      if (written != st.edits.end() && written->second == e) continue;  // the pages' own
      if (st.space.has_setting(e.key)) {
        const nlohmann::json value = page_value(e);
        if (const auto held = st.space.values().find(e.key); held != st.space.values().end() && *held == value) continue;
        if (!st.space.set_by_hand(e.key, value)) {
          log(Line("setting").word("key", e.key).word("effect", "refused").word("by", "hand"), LogLevel::Warn);
          continue;
        }
      }
      if (!apply_edit(s, st, e, true)) continue;
      if (written != st.edits.end()) st.edits.erase(written);  // never written over with the pages' older value
      ++taken;
    }
    st.file = now.settings;
    st.file_read = true;
    if (!st.edits.count(std::string(en::overlay::kBookWhole))) st.space.set_book_whole(now.settings.book_whole);
  }
  if (taken != 0 || now.refused || was_refused) {
    log(Line("settings_again").flag("refused", now.refused).num("taken", taken),
        now.refused ? LogLevel::Warn : LogLevel::Info);
  }
}

// GraceUI's own folder: that of the module that holds `table`'s connect, the copy EldenNet connects to, never another
// module of that name (an idle second copy, D72; Grace's ABI review, point 8).
std::wstring grace_folder(const GraceUiApi1* table) {
  if (table == nullptr || table->connect == nullptr) return {};
  wchar_t path[MAX_PATH];
  namespace sb = en::gal::sys::boot;  // the address's cast is en-gal's sys's (ARCH §2.4)
  const std::size_t n = sb::module_path(sb::address_of_function(table->connect), path, MAX_PATH);
  std::wstring folder(path, n);
  const std::size_t at = folder.find_last_of(L"\\/");
  folder.resize(at == std::wstring::npos ? 0 : at);
  return folder;
}

// GraceUI's own font files, from its folder's `fonts`: the surfaces' faces are GraceUI's (WHY§364 (2)), registered by
// EldenNet as its scaled faces, of the type connect chooses (O134: EB Garamond Regular and Italic with Noto Sans
// Regular, or, with GraceUI's Plain text on, Noto Sans Regular and SemiBold), each read only when that type names it.
// Empty where GraceUI ships none: the italic below GraceUI 0.2.36
// (D241), when the Tarnished's lines are drawn upright. No reader without GraceUI's folder.
en::overlay::Surfaces::Fonts grace_fonts(const GraceUiApi1* table) {
  const std::wstring folder = grace_folder(table);
  if (folder.empty()) return {};
  return [folder](std::string_view file) {
    std::wstring wide(file.begin(), file.end());  // faces_of's names: ASCII, under GraceUI's folder
    return read_text(folder + L"\\" + wide, GRACEUI_FACE_BYTES_MAX).value_or(std::string());
  };
}

const char* close_word(en::proto::CloseReason r) noexcept { return en::proto::to_string(r); }

// What the player did on the surfaces and what they raised, in the log: words and numbers, never the text.
void log_ui(const en::proto::UiEvent& e) {
  namespace p = en::proto;
  if (const auto* o = std::get_if<p::UiEvent::OpenChat>(&e.event)) {
    log(Line("chat").word("what", "open_key").word("via", p::to_string(o->via)));
  } else if (const auto* m = std::get_if<p::UiEvent::Submit>(&e.event)) {
    log(Line("chat").word("what", "submit").num("chars", m->text.size()).word("to", m->to.empty() ? "pick" : "named"));
  } else if (const auto* sh = std::get_if<p::UiEvent::PageShown>(&e.event)) {
    log(Line("chat").word("what", "page_shown").num("conv", sh->page.conv).num("reply", sh->page.reply)
            .num("index", sh->page.index).num("t_ms", sh->t_ms));
  } else if (const auto* c = std::get_if<p::UiEvent::Close>(&e.event)) {
    log(Line("chat").word("what", "close").word("reason", close_word(c->reason)).num("draft", c->draft.size())
            .word("detail", c->detail.empty() ? std::string("none") : c->detail));
  } else if (const auto* k = std::get_if<p::UiEvent::Skip>(&e.event)) {
    log(Line("chat").word("what", "skip").num("index", k->page.index));
  } else if (const auto* a = std::get_if<p::UiEvent::Choose>(&e.event)) {
    log(Line("choice").word("what", "answer").num("panel", a->panel).word("answer", p::to_string(a->answer)));
  } else if (const auto* x = std::get_if<p::UiEvent::ChoiceClosed>(&e.event)) {
    log(Line("choice").word("what", "closed").num("panel", x->panel).word("reason", close_word(x->reason))
            .word("detail", x->detail.empty() ? std::string("none") : x->detail));
  }
}

}  // namespace

// System › Performance's figures (en-proto's perf.hpp): the reader's steps and its readings (the task's histograms, on
// T2), the core's steps (shell.cpp's, on T6), the frames with words over heads (GraceUI's measure of the callback, on
// the game's own drawing thread), and the conversations' log the core keeps in memory: EldenNet's own.
en::proto::PerfView perf_view(const Shell& s, const en::core::Core& core) noexcept {
  en::proto::PerfView p;
  if (const en::gal::GalTask* task = s.task_set.load(std::memory_order_acquire) ? s.task : nullptr) {
    p.reader = en::gal::step_times(task->status().task_us);
    p.reading = en::gal::step_times(task->status().build_us);
  }
  p.core = en::gal::step_times(s.core_us);
  const OverlayLink* link = s.overlay.load(std::memory_order_acquire);
  const en::overlay::Surfaces* sf = link != nullptr ? link->overlay->surfaces() : nullptr;
  if (sf != nullptr && sf->follower() != nullptr) p.frame = en::proto::step_times(sf->follower()->cost());
  p.log_known = true;
  p.log_entries = core.log().events().size();
  p.log_dropped = core.log().dropped();
  p.log_capacity = en::core::MemoryLog::kCapacity;
  return p;
}

void connect_overlay(Shell& s, bool banner_path) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const bool off_game = s.host != nullptr;  // the dashboard alone (proposal 0014 §4): the browser's view, no Mark, no F11
    if (!s.settings.overlay_connect && !off_game) {
      log(Line("connect").flag("skipped", true).word("why", "off"));
      return;
    }
    // A read round connects for its list of steps alone, and only where the launcher handed one over: without it no
    // GraceUI is looked for, so that nothing of it is loaded into the game. (A start that is refused shows its banner
    // in a read round as in any other.)
    const bool steps_only = !off_game && !banner_path && read_round(s);
    if (steps_only && !steps_waiting()) {
      log(Line("connect").flag("skipped", true).word("why", "read_round"));
      return;
    }
    const en::overlay::Found found = en::overlay::find();
    en::overlay::Options options;
    options.version = kVersion;
    options.label = kVersionLabel;
    options.view = s.settings.debug_panel && !off_game;
    // The Mark's hotkey: in a development session (debug.panel), or when the launcher's console holds Pause, which
    // then hands the Marks over to it (later launchers' consoles are taken up on T6).
    options.mark = (s.settings.debug_panel || block::mark_source() == w::MarkSource::Launcher) && !off_game &&
                   !steps_hold_pause();
    // EldenNet's space for both views; on the banner path (ConnectB, a refused gate or anti-cheat) for the game's view
    // alone, so that the browser never gets it there (PAGES §4.4, GraceUI §7.2 item 1).
    options.space_views = off_game      ? GRACEUI_VIEW_BROWSER
                          : banner_path ? GRACEUI_VIEW_GAME
                                        : GRACEUI_VIEW_GAME | GRACEUI_VIEW_BROWSER;
    options.closed = off_game;
    options.does = does_shown(s);
    options.steps_only = steps_only;
    // The conversation's surfaces (WHY§364, part C), on the main path alone: at L1 nothing speaks.
    if (!banner_path && !off_game && found.api) {
      options.surfaces = true;
      options.fonts = grace_fonts(found.api.table());
    }
    en::overlay::Report r;
    en::overlay::Overlay* o = en::overlay::Overlay::connect(found.api, options, r);
    Line l("connect");
    l.flag("ok", o != nullptr).word("outcome", en::overlay::to_string(r.outcome));
    l.word("path", off_game ? "off_game" : steps_only ? "steps" : banner_path ? "banner" : "main");
    l.word("how", how_word(found.how)).num("looks", found.attempts);
    l.num("look_ms", found.ms).flag("installed", found.installed).word("graceui", version_word(r.graceui_version));
    l.num("status", r.status).num("reason", r.reason).word("view", r.view).flag("mark", r.mark);
    l.flag("mark_bound", r.mark_bound).flag("world", r.world).num("pages", r.pages);
    log(l, o != nullptr ? LogLevel::Info : LogLevel::Warn);
    if (o == nullptr) return;  // headless: nothing can be drawn this session (ARCH §10.3)
    if (options.surfaces) {
      const en::overlay::SurfacesReport& sr = r.surfaces;
      log(Line("surfaces")
              .word("state", sr.state)
              .num("faces", sr.faces)
              .num("edges", sr.edges)
              .num("sizes", sr.sizes)
              .num("face_status", sr.face_status)
              .flag("fonts", sr.files != 0)
              .flag("italic", sr.italic)
              .word("talk", sr.talk)
              .word("chord", sr.chord)
              .flag("wake", sr.wake),
          std::string_view(sr.state) == "ready" ? LogLevel::Info : LogLevel::Warn);
      // The faces chosen for the session (O134), by their files' names: the serif's, or Plain text's with GraceUI's
      // Plain text on at connect; "graceui" where GraceUI's notices' face stands in.
      if (std::string_view(sr.state) == "ready") {
        log(Line("faces").word("type", en::overlay::surfaces::to_string(sr.type)).flag("plain_cap", sr.plain_cap)
                .num("files", sr.files).word("text", sr.text).word("name", sr.name).word("tarnished", sr.tarnished)
                .word("ui", sr.ui));
      }
    }
    // F11 taken first (D164): the view is made, but nothing opens it until the player binds its hotkey in GraceUI.
    if (o->view_ready() && !o->view_bound()) log(Line("view").word("hotkey", "unbound"), LogLevel::Warn);
    auto* link = new OverlayLink();  // lives for the process (R14)
    link->overlay = o;
    link->steps_only = steps_only;
    if (en::overlay::Surfaces* sf = o->surfaces()) {  // before T6's first show
      sf->heads(&s.heads);
      sf->stand(&s.stand);
      sf->on_goods_tab([](std::string_view tab) { wares_turn(tab); });
    }
    if (std::wstring own = grace_folder(found.api.table()); !own.empty()) link->grace_logs = own + L"\\user";
    s.overlay.store(link, std::memory_order_release);
    SetEvent(s.wake);  // T6 shows what it has at once
  });
}

void overlay_change(const char* what, const char* to, std::uint64_t at_ms) noexcept {
  g_changes.push(en::overlay::ViewChange{what, to, at_ms});
}

void overlay_event(const en::augur::Event& ev) noexcept { g_events.push(view_event(ev)); }

std::uint64_t overlay_events_seen() noexcept { return g_events.seen(); }

// Those near whose head is not where most people's is: taller, by the game's own table, or sitting, kneeling or lying
// where they are found, by our own (personas.toml's `pose`), as long as they fight nobody.
std::vector<en::overlay::floating::Tall> tall_ones(const en::core::Core& core, const en::proto::WorldSnapshot* w,
                                                   en::overlay::floating::Statures& kept, std::uint64_t now) {
  namespace fl = en::overlay::floating;
  kept.look(now);  // whether anybody is in it or not: the log says who the newest one had
  if (w == nullptr) return kept.list(now);
  for (const en::proto::Chr& c : w->chars) {
    fl::Stature is{core.height_of(c).value_or(0.0f), 1.0f};
    switch (core.pose_of(c)) {
      case en::core::Pose::Stands:
      case en::core::Pose::Free: break;
      case en::core::Pose::Ground: is.share = fl::kGround; break;
      case en::core::Pose::Seat: is.share = fl::kSeat; break;
      case en::core::Pose::Kneels: is.share = fl::kKneels; break;
      case en::core::Pose::Lies: is.share = fl::kLies; break;
    }
    kept.seen(c.handle, is, now);
  }
  return kept.list(now);
}

void overlay_tick(Shell& s, const en::core::Core& core, const en::proto::WorldSnapshot* latest, std::uint64_t tripped,
                  std::uint64_t now, std::vector<en::proto::UiEvent>& ui) noexcept {
  // The space's logs stream takes every line T11 wrote, from T1's first, whether GraceUI is there or not.
  SpaceState* space = nullptr;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    space = &space_state(s);
    en::shell::LogEntry e;
    while (take_log_tail(e)) {
      const std::string_view line(e.text.data(), e.len);
      if (!en::shell::is_step_note(line)) space->space.log_line(line, e.at_ms, log_level_of(e.level));
    }
    take_config(s, *space);
  });
  OverlayLink* link = s.overlay.load(std::memory_order_acquire);
  if (link == nullptr || link->lost) return;
  const bool done = en::proto::ffi_guard(en::proto::Component::Overlay, false, [&] {
    en::overlay::Overlay& o = *link->overlay;
    if (link->steps_only) {  // the display's events, and whether GraceUI is still there: no notice, no claim, no key
      if (o.step(en::overlay::ViewStatus{}, nullptr, nullptr, now).lost) {
        link->lost = true;
        log(Line("overlay").flag("lost", true), LogLevel::Warn);
      }
      return true;
    }
    const en::core::State& cs = core.state();

    // The banner, replaced in place when its reason changes (it stays once shown: en-core keeps it), and the badge.
    if (!link->banner_known || cs.banner != link->banner) {
      const std::string text =
          cs.banner ? en::core::banner_text(*cs.banner, build_word(s), core.banner_detail()) : std::string();
      // A test run's banner is a plain note; every other is a warning (boot.cpp's show_banner).
      const bool test_run = cs.banner && *cs.banner == en::core::BannerReason::SpikeRun;
      const GraceUiStatus st = o.banner(text, test_run ? GRACEUI_TONE_NORMAL : GRACEUI_TONE_WARNING);
      // Recorded only once GraceUI took it: a full answer is not shown, so the next tick posts it again (WHY§900), as
      // the content notice below is. Overlay::banner keeps its text only on GRACEUI_OK, so the retry calls GraceUI.
      if (st != GRACEUI_FULL) {
        if (cs.banner || link->banner_known) {
          log(Line("notice").word("what", "banner").word("reason", cs.banner ? en::core::to_string(*cs.banner) : "none")
                  .num("status", st),
              st == GRACEUI_OK ? LogLevel::Info : LogLevel::Warn);
        }
        link->banner_known = true;
        link->banner = cs.banner;
      }
    }
    if (cs.badge != link->badge) {
      const GraceUiStatus st = o.badge(cs.badge ? en::core::kBadgeMultiplayer : std::string_view());
      if (st != GRACEUI_FULL) {  // likewise
        log(Line("notice").word("what", "badge").flag("up", cs.badge).num("status", st));
        link->badge = cs.badge;
      }
    }
    // The content's first problem, once, for 15 s (NPC §4.7: the file, the key and the line, never the text).
    if (!s.content_notice.empty()) {
      const GraceUiStatus st = o.note(en::overlay::kContentKey, s.content_notice, 15000);
      if (st != GRACEUI_FULL) {
        log(Line("notice").word("what", "content").num("status", st));
        s.content_notice.clear();
      }
    }
    if (o.notices_only()) return true;  // the anti-cheat's notice-only mode: nothing else works (D88)

    // First light's invitation (en-overlay's setup.hpp): once, at the title or in the world, for 20 s, when the setup
    // asked to be shown. GraceUI's menu then opens on it.
    using In = en::overlay::WorldInputs::Where;
    if (link->invite && (where_of(cs.phase) == In::Title || where_of(cs.phase) == In::World)) {
      const GraceUiStatus st =
          o.note(en::overlay::kSetupKey, en::overlay::setup_invite(o.names_menu_key()), 20000);
      if (st != GRACEUI_FULL) {
        log(Line("notice").word("what", "setup").num("status", st));
        link->invite = false;
      }
    }

    // EldenNet's claims as a world-state provider.
    en::overlay::WorldInputs in;
    in.where = where_of(cs.phase);
    in.multiplayer = cs.badge || cs.gate_why == en::core::Unclean::NotSolo || cs.gate_why == en::core::Unclean::Lobby;
    in.anticheat = s.anticheat.load(std::memory_order_relaxed) || (latest != nullptr && latest->session.anticheat);
    in.danger = core.conversation().danger();
    in.latest = latest;
    const std::uint32_t flags = en::overlay::world_flags(in);
    if (flags != link->world) {
      const GraceUiStatus st = o.world(flags);
      log(Line("world").hex("flags", flags).num("status", st));
      link->world = flags;
    }
    if (en::overlay::Surfaces* sf = o.surfaces(); sf != nullptr) {
      if (const auto& proof = core.names().proof(); proof && !link->heights_told) {
        link->heights_told = true;  // whether the game's table says how tall people are, by the rows we know
        log(Line("heights").num("rows", proof->of).num("agree", proof->agree).flag("used", proof->holds()));
      }
      sf->tall(tall_ones(core, latest, link->statures, now));
      // The talk and skip keys: the game's own wherever nobody can be talked with (keys_live).
      const bool live = en::overlay::keys_live(in);
      if (sf->keys(live)) log(Line("keys").flag("live", live), LogLevel::Debug);
    }

    // The Mark: GraceUI's hotkey on Pause, once a console holds Pause (or debug.panel asked for it at connect), and,
    // bound, the ring asked for until it is EldenNet's. Unbound (D164), the launcher is never asked: its Pause stays
    // the Mark, and the session's Marks are its own.
    if (!o.mark_registered() && !link->mark_tried && block::mark_source() == w::MarkSource::Launcher &&
        !steps_hold_pause()) {
      link->mark_tried = true;
      const GraceUiStatus st = o.register_mark();
      log(Line("mark_hotkey").num("status", st).flag("bound", st == GRACEUI_OK),
          st == GRACEUI_OK || st == GRACEUI_UNBOUND ? LogLevel::Info : LogLevel::Warn);
    }
    if (o.mark_registered() && !o.mark_bound() && !link->mark_kept_told &&
        block::mark_source() == w::MarkSource::Launcher) {
      link->mark_kept_told = true;
      log(Line("marks").word("source", w::to_string(block::mark_source())).flag("bound", false));
    }
    if (o.mark_bound() && !link->marks_ours) {
      link->marks_ours = block::take_marks();
      if (!link->mark_asked || link->marks_ours) {
        log(Line("marks").word("source", w::to_string(block::mark_source())));
      }
      link->mark_asked = true;
    }

    // The view, the hotkeys' presses and the space's events: what the views watch published, each command answered.
    en::overlay::ViewStatus view;
    if (o.view_ready()) fill_view(s, core, latest, tripped, o, view);
    en::overlay::SpaceFacts facts;
    en::proto::PerfView perf;
    en::proto::PoolsView pools;
    std::string banner_words;
    const bool pages = o.pages() && space != nullptr;
    if (pages) {
      fill_space(s, core, latest, tripped, o.graceui_version(), banner_words, facts);
      facts.files = o.files();
      facts.settings_kept = space->file_read;
      if (const en::overlay::Surfaces* sf = o.surfaces()) {
        facts.talk_key = sf->key_words();
        facts.talk_pad = sf->pad_words();
      }
      facts.ai = ai_tick(s, facts.gate_open, space->space);
      facts.characters = profiles_facts(s, core, facts.gate_open);  // Characters › Named NPCs (profiles.cpp)
      facts.types = types_facts(core);  // Characters › NPC types, from the same content and the player's [allow]
      facts.memory = memory_facts();  // the memory pages (memory.cpp), from the store and the core
      facts.saved = saved_facts(s);   // and, with the game closed, whose they may be
      // Content packs (PAGES §4.6.9): the loads recorded so far (conversation.cpp, profiles.cpp); none before one.
      facts.content = s.content_view.revision != 0 ? &s.content_view : nullptr;
      // AI › Payloads and Home's line on the calls (the record, ai.cpp), and Pause AI's state as the core holds it
      // (D15).
      facts.calls = &ai_calls(s);
      facts.ai_paused = ai_paused(s);
      // AI › Payloads (O183): the kept rows' payloads, joined to the record as it stands now.
      facts.payloads = &ai_payloads(s);
      // System › Traces (the same record's lines) and System › Performance (EldenNet's own steps and its log).
      facts.traces = &ai_traces(s);
      perf = perf_view(s, core);
      facts.perf = &perf;
      facts.voice = voice_facts(s);  // Voice › Text-to-speech (voice.cpp)
      facts.samples = voice_samples(s);  // Voice › Voice samples (samples.cpp)
      facts.search_model = search_model_tick(s);  // Behaviour › Awareness' search model (search_model.cpp)
      // AI › Models and servers' Combat lines card (PAGES §4.6.2): the pools' state and counts, as the core holds
      // them now.
      pools = core.pools_view();
      facts.pools = &pools;
      // Tools › Workshop (workshop.cpp): null while Developer views are off.
      facts.workshop = workshop_tick(s, core, latest, space->space, now);
      // Tools › Bug report (report.cpp): the day, and what a report must not hold.
      report_facts(s, core, facts);
      // Tools › Devkit (devkit.cpp): null in the game.
      facts.devkit = devkit_tick(s, space->space, now);
    }
    // The chat box's settings (proposal 0012 §3.6): settings.toml's at the start, the pages' changes since.
    if (en::overlay::Surfaces* sf = o.surfaces()) {
      sf->style(box_style(space != nullptr ? space->chat : s.settings.chat));
      sf->floating(floating_style(space != nullptr ? space->floating : s.settings.floating));  // and Floating Text's
      sf->beside(
          static_cast<en::overlay::beside::When>(space != nullptr ? space->offers_screen : s.settings.offers_screen),
          space != nullptr ? space->offers_size : s.settings.offers_size,
          space != nullptr ? space->offers_faces_me : s.settings.offers_faces_me);
    }
    en::overlay::Overlay::Step step =
        pages ? o.step(view, &space->space, &facts, now) : o.step(view, nullptr, nullptr, now);
    for (en::proto::UiEvent& e : step.ui) {
      log_ui(e);
      ui.push_back(std::move(e));
    }
    // Where the player left the chat box (§3.9), kept as the pages' settings are, and settings.toml written once
    // quiet, with the pages or without them.
    if (en::overlay::Surfaces* sf = o.surfaces(); sf != nullptr && space != nullptr) {
      if (const auto b = sf->take_placed()) placed(*space, *b, now);
    }
    if (const en::overlay::Surfaces* sf = o.surfaces(); sf != nullptr && sf->sheet_open() != g_sheet_open) {
      g_sheet_open = sf->sheet_open();
      log(Line("chat").word("what", "sheet").num("open", g_sheet_open ? 1 : 0)
              .num("focus", g_sheet_open ? sf->sheet_focus() : 0), LogLevel::Debug);
    }
    // §3.6: the sheet's link asked GraceUI to open the box's settings' page (open_page, D375): its status, answer
    // (0 granted, 1 refused, 2 not now), why not now and the holder's kind when refused; never its words.
    if (en::overlay::Surfaces* sf = o.surfaces()) {
      if (const auto op = sf->take_opened_page()) {
        log(Line("chat").word("what", "open_page").num("status", op->status).num("answer", op->answer.answer)
                .num("why", op->answer.why).num("holder_kind", op->answer.holder_kind), LogLevel::Debug);
      }
    }
    // NPC §5.6: Steam's floating keyboard asked of GraceUI on a pad (pad_keyboard, D276): its answer alone.
    if (en::overlay::Surfaces* sf = o.surfaces()) {
      if (const auto k = sf->take_keyboard()) {
        log(Line("chat").word("what", "keyboard").num("status", *k), LogLevel::Debug);
      }
    }
#if EN_PROBE
    if (const en::overlay::Surfaces* sf = o.surfaces()) write_hits(*sf);
#endif
    if (space != nullptr) flush_settings(*space, now);
    if (pages) {
      if (space->space.take_setup_invite()) link->invite = true;
      if (const auto what = space->space.take_voice_try()) voice_try(s, *what);
      voice_samples_asked(s, space->space);
      if (const auto what = space->space.take_search_ask()) search_model_asked(*what);
      for (const en::overlay::SpaceNote& n : space->space.take_notes()) {
        Line l("page");
        l.word("what", note_word(n.what)).word(n.what == en::overlay::SpaceNote::What::Command ? "name" : "topic",
                                                n.topic);
        if (!n.key.empty()) l.word("key", n.key);
        if (!n.result.empty()) l.word("result", n.result);
        log(l);
      }
      apply_changes(s, *space, now);
      for (en::overlay::AiRequest& r : space->space.take_requests()) ai_request(s, r);
      // Workshop's Record this session: for core_main, after this tick (shell.cpp), the newest press winning.
      for (const en::overlay::RecordingRequest& r : space->space.take_recording_requests()) s.record_asked = r.on;
      // The profile editor's commands (profiles.cpp): a check answered now, a write or a draft once made.
      for (en::overlay::ProfileRequest& r : space->space.take_profile_requests()) {
        profiles_request(s, core, space->space, std::move(r));
      }
      report_tick(s, space->space, link->grace_logs);  // the report the player saves, and the logs' folder and archive
      memory_requests(s, space->space);  // the memory pages' forgets, for the core, and their transcripts (memory.cpp)
      (void)o.answer_later(space->space);
      devkit_tiles(space->space, o, now);
      if (step.page_refused != GRACEUI_OK && step.page_refused != link->page_refused) {
        Line said("page");
        said.word("refused", "publish_or_answer").num("status", step.page_refused);
        if (!step.refused_topic.empty()) said.word("topic", step.refused_topic).num("bytes", step.refused_bytes);
        log(said, LogLevel::Warn);
      }
      link->page_refused = step.page_refused;
    }
    for (std::uint32_t i = 0; i < step.marks; ++i) {
      if (block::add_own_mark(now) == 0) log(Line("mark").flag("taken", false).word("why", "not_handed_over"));
    }
    if (step.view_presses != 0) {
      log(Line("view").num("presses", step.view_presses).flag("open", o.view_open()).num("events", view.events.size()));
    }
    if (step.refused != GRACEUI_OK && step.refused != link->refused) {
      log(Line("view").word("refused", "submit_or_panel").num("status", step.refused), LogLevel::Warn);
    }
    link->refused = step.refused;
    // The journey's pictures (S14.3.e): each capture's end; a picture taken goes to the core, which records it. An end
    // other than ok is logged once a session by its status (off: the player's switch on GraceUI's page).
    for (const en::overlay::Overlay::Step::Captured& c : step.captured) {
      if (auto p = s.portraits.ended(c.ticket, c.status)) {
        s.portraits_taken.push_back(en::core::CoreInput::PortraitTaken{p->journey, std::move(p->persona)});
        log(Line("portrait").word("capture", "taken"));
      } else if (const auto t = s.pictures.ended(c.ticket, c.status, c.width, c.height)) {
        s.pictures_taken.push_back(en::core::CoreInput::Picture{t->journey, t->event, t->width, t->height});
      } else if (c.status < 32 && (link->ended_told & (1u << c.status)) == 0) {
        link->ended_told |= 1u << c.status;
        log(Line("pictures").word("ended", capture_word(c.status)));
      }
    }
#if EN_ANSWERS
    for (const en::overlay::Overlay::Step::Tapped& t : step.tapped) answer_over(t.ticket, t.end);
#endif
    if (step.portrait && *step.portrait < 32 && (link->portrait_told & (1u << *step.portrait)) == 0) {
      link->portrait_told |= 1u << *step.portrait;
      log(Line("portrait").word("shown", portrait_word(*step.portrait)));
    }
    portrait(s, core, o, latest, now);
    // GraceUI's Plain text changed in the session (D268): the faces stay the type chosen at connect until the next
    // launch (O134), so nothing is registered or uploaded for it (GraceUI's invariant 11).
    const en::overlay::Surfaces* sf = o.surfaces();
    if (sf != nullptr && sf->plain_text_changes() != link->plain_changes) {
      link->plain_changes = sf->plain_text_changes();
      const bool same = sf->plain_text_now() == (sf->type() == en::overlay::surfaces::Type::Plain);
      log(Line("plain_text").flag("on", sf->plain_text_now())
              .word("faces", en::overlay::surfaces::to_string(sf->type()))
              .word("effect", same ? "none" : "next_launch"));
    }
    if (step.lost) {
      s.pictures.reset();
      s.portraits.reset();
      link->lost = true;
      log(Line("overlay").flag("lost", true), LogLevel::Warn);
    }
    return true;
  });
  if (!done) {
    // A fault in the overlay's code: the box's input given back first (NPC §5.5), then the log says so.
    link->overlay->fault();
    log(Line("overlay").word("fault", "tick"), LogLevel::Error);
  }
}

void overlay_pictures(Shell& s, const en::core::Core& core, const std::vector<en::proto::DbRequest>& db,
                      const std::vector<en::core::Outputs::Forgot>& forgot,
                      std::optional<std::uint64_t> play_ms) noexcept {
  OverlayLink* link = s.overlay.load(std::memory_order_acquire);
  const bool done = en::proto::ffi_guard(en::proto::Component::Overlay, false, [&] {
    en::overlay::Overlay* o = link != nullptr && !link->lost ? link->overlay : nullptr;
    const bool on = o != nullptr && o->pictures();
    // A journey's forget, once the store has done it (one it could not do keeps them): its pictures go by its prefix,
    // which no other journey's keys share; an NPC's forget leaves its pictures to the journey's (one key may be
    // another's prefix, WHY§1129).
    for (const en::core::Outputs::Forgot& f : forgot) {
      if (f.end != en::core::Outputs::Forgot::End::Done || !f.persona.empty()) continue;
      s.pictures.forgotten(f.journey);
      s.portraits.forgotten(f.journey);
      if (on) {
        const GraceUiStatus st = o->forget_pictures(en::overlay::Pictures::prefix(f.journey));
        log(Line("pictures").word("forgot", "journey").num("status", st),
            st == GRACEUI_OK ? LogLevel::Info : LogLevel::Warn);
      }
    }
    for (const en::proto::DbRequest& r : db) {
      const auto* a = std::get_if<en::proto::db::Append>(&r.op);
      if (!on || a == nullptr || !play_ms) continue;
      const std::optional<en::overlay::Pictures::Ask> ask =
          s.pictures.want(a->event, *play_ms, [&core](std::string_view persona, std::string_view stage) {
            return stage_line(core, persona, stage);
          });
      if (!ask) continue;
      s.pictures.tried(*ask);
      // The moment's character framed (WHY§1164): its position and the camera at the core's newest snapshot, at the
      // display's aspect (the camera's own is not confirmed); the whole frame without any of them, or for a great foe.
      std::optional<en::overlay::Crop> crop;
      if (const auto f = core.framing(ask->persona)) {
        const en::overlay::Surfaces* sf = o->surfaces();
        if (sf != nullptr && sf->display().known()) {
          crop = en::overlay::crop_of(f->camera, f->feet, sf->display().width / sf->display().height);
        }
      }
      std::uint64_t ticket = 0;
      const GraceUiStatus st = o->capture(ask->key, crop, ticket);
      if (st == GRACEUI_OK) {
        s.pictures.asked(*ask, ticket);
        log(Line("pictures").word("capture", "asked").flag("crop", crop.has_value()));
      } else if (st != GRACEUI_BUSY && st < 32 && (link->capture_told & (1u << st)) == 0) {
        // Dropped, never asked again (GR31a); a refusal or another answer logged once a session. Busy is GraceUI's
        // three waiting, met by a burst of moments: expected, and not logged.
        link->capture_told |= 1u << st;
        log(Line("pictures").word("capture", "dropped").num("status", st), LogLevel::Warn);
      }
    }
    return true;
  });
  if (!done) log(Line("pictures").word("fault", "capture"), LogLevel::Error);
}

void overlay_goods(Shell& s, WaresNew news) noexcept {
  if (!news.sheet && !news.body) return;
  OverlayLink* link = s.overlay.load(std::memory_order_acquire);
  if (link == nullptr || link->lost) return;
  en::proto::ffi_guard(en::proto::Component::Overlay, [&] {
    en::overlay::Surfaces* const sf = link->overlay->surfaces();
    if (sf == nullptr) return;
    if (news.sheet && news.sheet->rgba.empty()) {
      (void)sf->goods_pictures(nullptr);
    } else if (news.sheet) {
      GraceUiPictureSheet sheet{};
      sheet.size = sizeof sheet;
      sheet.width = news.sheet->width;
      sheet.height = news.sheet->height;
      sheet.row_bytes = news.sheet->width * 4;
      sheet.cell_width = sheet.cell_height = en::shell::kWaresCell;
      sheet.pixels = news.sheet->rgba.data();
      (void)sf->goods_pictures(&sheet);  // without them the goods stand there by name
    }
    if (news.body) sf->goods(std::move(*news.body));
  });
}

#if EN_ANSWERS
TapSaid overlay_tap(const Shell& s, std::uint32_t action, std::uint32_t key, bool on_goods) noexcept {
  const OverlayLink* const link = s.overlay.load(std::memory_order_acquire);
  GraceUiTapAnswer a{};
  if (link == nullptr || link->lost || link->overlay->tap_list(action, key, a, on_goods) != GRACEUI_OK) return {};
  return {a.answer, a.ticket};
}

std::uint32_t overlay_hold_back(const Shell& s) noexcept {
  const OverlayLink* const link = s.overlay.load(std::memory_order_acquire);
  GraceUiTapAnswer a{};
  if (link == nullptr || link->lost || link->overlay->hold_back_player(a) != GRACEUI_OK) return kNoTaps;
  return a.answer;
}

Holds overlay_holds(const Shell& s) noexcept {
  const OverlayLink* const link = s.overlay.load(std::memory_order_acquire);
  const en::overlay::Surfaces* const sf = link != nullptr && !link->lost ? link->overlay->surfaces() : nullptr;
  if (sf == nullptr) return {};
  constexpr std::uint32_t kHands = GRACEUI_WANT_KEYBOARD | GRACEUI_WANT_PAD;
  const std::uint32_t beside = sf->beside_holds();
  const bool keys = (beside & kHands) == kHands;
  // With Ctrl held, or a box opened with the pad, the mouse is the game's.
  return {keys || sf->holding(), (keys && (beside & GRACEUI_WANT_MOUSE) != 0) || (sf->holding() && sf->mouse()),
          beside == 0 && sf->turns()};
}
#endif

std::vector<en::proto::UiEvent> overlay_show(Shell& s, const en::proto::UiModel& model, std::uint64_t now,
                                             const en::proto::RenderFeed* feed, bool camera_up) noexcept {
  std::vector<en::proto::UiEvent> out;
  OverlayLink* link = s.overlay.load(std::memory_order_acquire);
  if (link == nullptr || link->lost) return out;
  const bool done = en::proto::ffi_guard(en::proto::Component::Overlay, false, [&] {
    en::overlay::Overlay& o = *link->overlay;
    // The render feed's stamp on the shared mono clock (QPC), for the labels' freshness.
    const en::overlay::barks::Camera camera{feed, feed != nullptr ? feed->qpc_us / 1000 : 0, camera_up};
    if (!link->steps_only) out = o.show(model, now, camera);
    for (const en::proto::UiEvent& e : out) log_ui(e);
#if EN_PROBE
    if (en::proto::steps::Share* const steps = steps_share(); steps != nullptr && o.surfaces() != nullptr) {
      o.surfaces()->show_steps(*steps, now, mono_ms());
      if (o.surfaces()->steps_shown() != link->steps_shown) {
        link->steps_shown = o.surfaces()->steps_shown();
        log(Line("steps").flag("shown", link->steps_shown));
      }
    }
#endif
    if (link->steps_only) return true;
    // The own-initiative lines: each one's first frame with what it had there (a label, a chevron or its feed line
    // alone), and each one dropped unshown, by its id and reason; never its text.
    if (en::overlay::Surfaces* sf = o.surfaces()) {
      const std::vector<en::overlay::barks::ShownNote> notes = sf->take_bark_notes();
      for (const en::proto::UiEvent& e : out) {
        if (const auto* b = std::get_if<en::proto::UiEvent::BarkShown>(&e.event)) {
          const auto n = std::find_if(notes.begin(), notes.end(), [&](const auto& x) { return x.id == b->id; });
          const bool label = n != notes.end() && n->label;
          const bool chevron = n != notes.end() && n->chevron;
          log(Line("bark").word("what", "shown").num("id", b->id).num("t_ms", b->t_ms).flag("label", label)
                  .flag("chevron", chevron).flag("render", feed != nullptr && feed->camera_ok));
        } else if (const auto* x = std::get_if<en::proto::UiEvent::BarkDropped>(&e.event)) {
          log(Line("bark").word("what", "dropped").num("id", x->id).word("reason", en::proto::to_string(x->reason)));
        }
      }
    }
    // The rollback choice's panel, once per time it is asked (MEM §9.1): its id, its bullets' count, and whether its
    // panel holds input; never its words.
    if (en::overlay::Surfaces* sf = o.surfaces(); sf != nullptr && model.choice && sf->choice_holding()) {
      if (model.choice->id != link->choice_shown) {
        link->choice_shown = model.choice->id;
        link->choice_focus = sf->choice_focus();
        log(Line("choice").word("what", "shown").num("panel", model.choice->id)
                .num("bullets", model.choice->bullets.size()).num("answers", model.choice->answers.size()));
      } else if (sf->choice_focus() != link->choice_focus) {
        link->choice_focus = sf->choice_focus();  // EldenNet's own focus, moved by the player's keys or pad
        log(Line("choice").word("what", "focus").num("panel", model.choice->id).num("focus", link->choice_focus));
      }
    }
    if (en::overlay::Surfaces* sf = o.surfaces()) {
      // ... and once nothing stands over a head any more, how many frames drew it and in how many it moved.
      if (const auto run = sf->take_floating_run()) {
        log(Line("floating_run").num("frames", run->frames).num("moved", run->moved).num("on_head", run->on_head).num("spent_us", run->spent_us)
                .num("mean_us", run->mean_us).num("gap_us", run->gap_us));
      }
    }
    if (const en::overlay::Surfaces* sf = o.surfaces(); sf != nullptr && sf->beside_shown() != link->beside_shown) {
      // The screen beside somebody (proposal 0024 §4): shown and gone, how many entries, never one; how many places the
      // reader has given it in this session, some thirty a second; and from how far and at what angle they are seen.
      link->beside_shown = sf->beside_shown();
      const auto n = s.stand.counts();
      Line l("beside");
      l.word("state", link->beside_shown ? "shown" : "gone");
      if (model.person) l.num("entries", model.person->entries.size()).flag("talking", model.person->talking);
      const auto v = s.stand.view();
      log(l.num("placed", n.placed)
              .num("refused", n.refused)
              .num("camera_cm", v.cm)
              .num("fov_tenths", v.tenths_deg)
              .num("looks", sf->counts().looks));  // times the camera was turned with the mouse button, so far
    }
    if (en::overlay::Surfaces* sf = o.surfaces(); sf != nullptr && model.page) {
      // Floating Text: where the page is now, over its speaker's head or at the foot of the screen, and why it can't be
      // over one where GraceUI draws no frames for it; told as it changes, once a page is up.
      const std::string_view at = sf->page_over_head() ? "head" : "foot";
      const long up_cm = std::lround(sf->page_lift() * 100.0f);
      const bool moved = at != link->page_at || sf->floating_state() != link->floating_state;
      if (moved || (up_cm != link->page_up_cm && link->page_ups < kPageUpsMost)) {
        if (!moved) ++link->page_ups;
        link->page_at = at;
        link->floating_state = sf->floating_state();
        link->page_up_cm = up_cm;
        log(Line("floating").word("page", at).word("state", link->floating_state).flag("body", model.page->body.raw != 0)
                .num("up_cm", up_cm)
                .flag("seen", link->statures.newest_has(model.page->body)));
      }
    }
    if (en::overlay::Surfaces* sf = o.surfaces()) {
      // The talk key to the box's first submitted frame (NPC §5.1's 50 ms): T6's part, from the hotkey's poll.
      if (const auto opened = sf->take_opened()) {
        log(Line("chat").word("what", "opened").num("pressed_ms", opened->pressed).num("submitted_ms", opened->submitted)
                .num("ms", opened->submitted - opened->pressed));
      }
    }
    return true;
  });
  if (!done) {
    link->overlay->fault();
    log(Line("overlay").word("fault", "show"), LogLevel::Error);
  }
  return out;
}

en::overlay::Space* overlay_space() noexcept { return g_space != nullptr ? &g_space->space : nullptr; }

void overlay_served(Shell& s, std::uint64_t now) noexcept {
  OverlayLink* link = s.overlay.load(std::memory_order_acquire);
  if (link == nullptr || link->steps_only || (link->served_ms != 0 && now - link->served_ms < 1000)) return;
  link->served_ms = now;
  const en::overlay::Overlay::Served v = link->lost ? en::overlay::Overlay::Served{} : link->overlay->served();
  if (v.port != link->served.port) log(Line("served").num("port", v.port).num("tabs", v.tabs));
  link->served = v;
  if (s.host != nullptr) {
    s.host->tabs.store(v.tabs, std::memory_order_release);
    s.host->port.store(v.port, std::memory_order_release);
  } else {
    block::dashboard(v.port, v.tabs);
  }
}

void overlay_stop(Shell& s, std::uint64_t now) noexcept {
  devkit_stop(now);
  recordings_stop(now);
  // Two guards: whatever becomes of the last write, GraceUI is told that nothing is served any more.
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (g_space == nullptr || !g_space->unwritten) return;
    g_space->changed_ms = 0;  // written now, without the quiet wait
    flush_settings(*g_space, now);
  });
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    OverlayLink* link = s.overlay.load(std::memory_order_acquire);
    if (link == nullptr || link->lost) return;
    const GraceUiStatus st = link->overlay->stop_serving();
    link->lost = true;
    link->served_ms = 0;  // and the next look says that nothing is served
    log(Line("served").word("what", "stopped").num("status", st), st == GRACEUI_OK ? LogLevel::Info : LogLevel::Warn);
  });
}

HANDLE overlay_wake(Shell& s) noexcept {
  OverlayLink* link = s.overlay.load(std::memory_order_acquire);
  return link != nullptr && !link->lost ? static_cast<HANDLE>(link->overlay->wake()) : nullptr;
}

}  // namespace eldennet
