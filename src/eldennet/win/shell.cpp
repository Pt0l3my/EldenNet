// The effect shell (dll.hpp; ARCH §1.2's T6, §1.3): the task's channels C1 to C5, and the core thread, which drains
// T1's banners, C2's lifecycle messages and C1's newest snapshot in that order, steps en-core's slice on each (and on
// a 100 ms tick, C16), sends its game commands on C4, and keeps the status block, the log and the recording.
// Nothing here runs on the game thread but Io's TaskIo calls, which never wait and never allocate (R6).
#include <algorithm>
#include <cstdio>
#include <deque>

#include "dll.hpp"
#include "search.hpp"

#include <psapi.h>

#include "en/proto/ffi_guard.hpp"
#include "en/shell/record.hpp"

namespace eldennet {

namespace w = en::proto::watch;
using en::shell::Line;
using en::shell::LogLevel;

class Io final : public en::gal::TaskIo {
 public:
  explicit Io(Shell& s) : s_(s) {}

  bool pop_command(en::proto::GameCommand& out) noexcept override { return cmds.try_pop(out); }
  en::proto::WorldSnapshot* begin_snapshot() noexcept override { return snaps.begin_write(); }
  void end_snapshot(bool built) noexcept override {
    snaps.end_write(built);
    if (built) SetEvent(s_.wake);
  }
  bool push_lifecycle(const en::proto::Lifecycle& l) noexcept override {
    en::proto::Lifecycle copy = l;
    if (!life.try_push(copy)) {
      overflow.store(true, std::memory_order_relaxed);  // the core rebuilds the lifecycle from snapshots (C2)
      return false;
    }
    SetEvent(s_.wake);
    return true;
  }
  bool retire(std::shared_ptr<const std::vector<std::uint32_t>>& list) noexcept override {
    return retired.try_push(list);
  }
  // C3: the newest render feed, for the labels (T6 takes it each wake, never waited for) and, each frame, for the text
  // over people's heads (GraceUI's present thread, floating.hpp).
  void push_render(const en::proto::RenderFeed& feed) noexcept override {
    render.publish(feed);
    s_.heads.publish(feed);
    s_.stand.frame(feed);  // the screen beside somebody, at the place this feed gives it
    renders.fetch_add(1, std::memory_order_relaxed);
  }

  // The game's own talk (O267): what T6 asks, and what the game says to it.
  bool pop_talk(en::proto::TalkAsk& out) noexcept override { return s_.talk_asks.try_pop(out); }
  bool push_talk(const en::proto::TalkTold& told) noexcept override {
    en::proto::TalkTold copy = told;
    if (!s_.talk_tolds.try_push(copy)) return false;  // told again at the next reading
    SetEvent(s_.wake);
    return true;
  }

  bool pop_wares(en::proto::WaresAsk& out) noexcept override { return s_.wares_asks.try_pop(out); }
  bool push_wares(const en::proto::WaresTold& told) noexcept override {
    en::proto::WaresTold copy = told;
    if (!s_.wares_tolds.try_push(copy)) return false;  // told again at the next reading
    SetEvent(s_.wake);
    return true;
  }

#if EN_HAND || EN_HAND_TURN
  void after_step(const en::proto::GameThread& gt, en::gal::ErBackend& backend, std::uint64_t now_us) noexcept override {
#if EN_HAND
    hand_step(gt, backend, now_us);
#endif
#if EN_HAND_TURN
    turn_step(gt, backend, now_us);
#endif
  }
#endif

  en::shell::SnapSlot snaps;
  en::shell::SpscRing<en::proto::Lifecycle, 64> life;
  en::shell::SpscRing<en::proto::GameCommand, 64> cmds;
  en::shell::SpscRing<std::shared_ptr<const std::vector<std::uint32_t>>, 64> retired;
  en::shell::Latest<en::proto::RenderFeed> render;
  std::atomic<bool> overflow{false};
  std::atomic<std::uint64_t> renders{0};

 private:
  Shell& s_;
};

namespace {

constinit std::atomic<Shell*> g_shell{nullptr};

// The recording (ARCH §7.5; debug.record_sessions): recordings\<date>-<time>-<pid>-<n>.ensnap.jsonl, plain JSON Lines
// of numbers-only records (record.hpp), rotated past 256 MB. Written by T6 alone. Opened at the core's start when the
// setting (or an S0 session) asks, and, since Tools › Workshop's Record this session (recording.set), opened or closed
// in the session too: each opening a new file of the session's stem, its header first.
class Recorder {
 public:
  explicit Recorder(const Shell& s) : s_(s) {}

  bool open() {
    if (folder_.empty()) {
      folder_ = s_.paths.data + L"\\recordings";
      SYSTEMTIME t{};
      GetLocalTime(&t);
      wchar_t stem[64];
      swprintf(stem, 64, L"%04u%02u%02u-%02u%02u%02u-%lu", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
               GetCurrentProcessId());
      stem_ = stem;
      if (!make_dirs(folder_)) return false;
    }
    ++file_;
    const std::wstring path = folder_ + L"\\" + stem_ + L"-" + std::to_wstring(file_) + L".ensnap.jsonl";
    f_ = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f_ == INVALID_HANDLE_VALUE) return false;
    bytes_ = 0;
    en::shell::RecordingHeader h;
    h.game_version = s_.game_version;
    h.region = s_.region;
    h.en_version = kVersion;
    h.spike = w::to_string(block::spike());
    h.probe_build = kProbeBuild;
    h.file = file_;
    put(en::shell::header_line(h, mono_ms()));
    log(Line("recording").flag("open", true).num("file", file_));
    return true;
  }

  void put(const std::string& line) {
    if (f_ == INVALID_HANDLE_VALUE) return;
    if (line.empty()) {
      ++refused_;
      return;
    }
    DWORD n = 0;
    WriteFile(f_, line.data(), static_cast<DWORD>(line.size()), &n, nullptr);
    bytes_ += n;
    ++lines_;
    if (bytes_ > en::shell::kRecordingRotateBytes) {
      CloseHandle(f_);
      f_ = INVALID_HANDLE_VALUE;
      (void)open();
    }
  }
  void flush() {
    if (f_ != INVALID_HANDLE_VALUE) FlushFileBuffers(f_);
  }
  // The file being written flushed and closed (Workshop's Record this session, turned off).
  void close() {
    if (f_ == INVALID_HANDLE_VALUE) return;
    FlushFileBuffers(f_);
    CloseHandle(f_);
    f_ = INVALID_HANDLE_VALUE;
    log(Line("recording").flag("open", false).word("why", "stopped").num("file", file_));
  }
  [[nodiscard]] bool on() const noexcept { return f_ != INVALID_HANDLE_VALUE; }
  [[nodiscard]] std::uint64_t lines() const noexcept { return lines_; }
  [[nodiscard]] std::uint64_t refused() const noexcept { return refused_; }
  [[nodiscard]] std::uint64_t file() const noexcept { return file_; }
  [[nodiscard]] std::uint64_t bytes() const noexcept { return bytes_; }

 private:
  const Shell& s_;
  std::wstring folder_;
  std::wstring stem_;
  HANDLE f_ = INVALID_HANDLE_VALUE;
  std::uint64_t bytes_ = 0;
  std::uint64_t file_ = 0;
  std::uint64_t lines_ = 0;
  std::uint64_t refused_ = 0;
};

// One of the bark scheduler's notes (en-core's BarkNote), by its words and numbers alone: never its text (PV rules).
void log_note(const en::core::BarkNote& n) {
  std::string why = n.why.empty() ? std::string("none") : n.why;
  std::replace(why.begin(), why.end(), ':', '.');  // "gate:scripted" as a word
  Line l = std::move(Line("bark_note").word("what", en::core::to_string(n.what)).num("id", n.id)
                         .word("trigger", n.trigger.empty() ? std::string_view("none") : std::string_view(n.trigger))
                         .word("class", en::core::to_string(n.cls)).flag("seed", n.seed).word("why", why));
  if (n.dist_m > 0) l.num("m", static_cast<std::uint64_t>(std::min(n.dist_m, 999.0f)));  // whole metres
  log(l);
}

const char* change_word(const en::core::Change& c) {
  switch (c.what) {
    case en::core::Change::What::Phase: return en::core::to_string(static_cast<en::core::Phase>(c.to));
    case en::core::Change::What::Level: return en::core::to_string(static_cast<en::core::Level>(c.to));
    case en::core::Change::What::Banner: return en::core::to_string(static_cast<en::core::BannerReason>(c.to));
    case en::core::Change::What::GateClosed: return en::core::to_string(static_cast<en::core::Unclean>(c.from));
    case en::core::Change::What::GateOpened: return "open";
    case en::core::Change::What::Badge: return c.to != 0 ? "up" : "down";
  }
  return "none";
}

// What the log says of the reader's start: each group as it passes its test, and each of the game's objects as it comes
// and goes, by our own labels. Several are not there until a save is loaded, and a start that waits for one must be
// readable from the log alone (the owner's first start, 2026-12-24). At most kObjectLines of the second kind.
constexpr std::uint32_t kObjectLines = 80;
constexpr std::uint32_t kOddLines = 16;
struct ReaderTold {
  std::array<bool, en::proto::kGroupCount> ok{};
  std::uint32_t in_world = 0;
  std::uint64_t objects = 0;
  std::uint32_t lines = 0;
  std::uint64_t odd_screen = 0, odd_hud = 0;
  std::uint32_t odd_lines = 0;
  bool waits_long = false;
  std::uint64_t readings_next = 0;
  bool played = false;
};

void tell_reader(const en::gal::TaskStatus& st, ReaderTold& told) {
  for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
    if (told.ok[g] || st.groups[g].load(std::memory_order_relaxed) != en::proto::GroupState::Ok) continue;
    told.ok[g] = true;
    log(Line("group").word("name", en::proto::to_string(static_cast<en::proto::Group>(g))).word("state", "ok"));
  }
  // The first time that each reads right in a world.
  const std::uint32_t in_world = st.in_world.load(std::memory_order_relaxed) & ~told.in_world;
  told.in_world |= in_world;
  for (std::size_t g = 0; in_world != 0 && g < en::proto::kGroupCount; ++g) {
    if ((in_world >> g & 1u) == 0) continue;
    log(Line("group").word("name", en::proto::to_string(static_cast<en::proto::Group>(g))).word("state", "in_world"));
  }
  // A number of the screen or the HUD that the layout has no word for: what the next layout needs to know.
  const auto odd = [&](const char* what, std::uint64_t now, std::uint64_t& before) {
    if (now == before || now == 0) return;
    before = now;
    if (++told.odd_lines <= kOddLines) log(Line("unknown").word("what", what).num("number", now & 0xFFFF'FFFFu), LogLevel::Warn);
  };
  odd("screen", st.odd_screen.load(std::memory_order_relaxed), told.odd_screen);
  odd("hud", st.odd_hud.load(std::memory_order_relaxed), told.odd_hud);
  const std::uint64_t now = st.objects.load(std::memory_order_relaxed);
  if (now == told.objects) return;
  const std::uint64_t before = told.objects;
  told.objects = now;
  for (std::size_t i = 0; i < en::gal::roles::kItemCount; ++i) {
    const bool there = (now >> i & 1u) != 0;
    if ((now >> (32 + i) & 1u) == 0 || (before != 0 && there == ((before >> i & 1u) != 0))) continue;
    if (told.lines >= kObjectLines) return;
    if (++told.lines == kObjectLines) {
      log(Line("object").word("name", "none").word("why", "no_more_lines"));
      return;
    }
    log(Line("object").word("name", en::gal::roles::info(static_cast<en::gal::roles::Item>(i)).label).flag("there", there));
  }
}

// How the readings went so far: a minute after the first world began, every ten minutes from then on, and each time the
// player goes back to the title. A real game's share of torn, held and lost ones is known only from a player's log, and
// a first session is short.
constexpr std::uint64_t kReadingsFirstMs = 60'000;
constexpr std::uint64_t kReadingsEveryMs = 600'000;
bool tell_readings(const en::gal::TaskStatus& st, std::uint64_t unread, std::uint64_t now, en::core::Phase phase,
                   ReaderTold& told) {
  const bool left = told.played && phase == en::core::Phase::Title;
  if (left) told.played = false;
  if (phase == en::core::Phase::InWorld) {
    told.played = true;
    if (told.readings_next == 0) told.readings_next = now + kReadingsFirstMs;
  }
  const bool due = told.readings_next != 0 && now >= told.readings_next;
  if (!left && !due) return false;
  if (due) told.readings_next = now + kReadingsEveryMs;
  const auto of = [](const std::atomic<std::uint64_t>& n) { return n.load(std::memory_order_relaxed); };
  log(Line("readings").num("good", of(st.snapshots)).num("torn", of(st.torn)).num("held", of(st.held))
          .num("lost", of(st.abandoned)).num("no_slot", of(st.no_slot)).num("unread", unread)
          .num("flags", of(st.flag_frames)).num("flags_short", of(st.flags_short))
          .num("odd_slots", of(st.odd_slots)));
  // How often the words over somebody's head hung from its own place, and what refused the other looks: a session that
  // drew none has none.
  std::uint64_t looks = 0;
  Line joints("joints");
  for (std::size_t i = 0; i < en::gal::kJointLooks; ++i) {
    const std::uint64_t n = of(st.joint_looks[i]);
    joints.num(en::gal::to_string(static_cast<en::gal::JointLook>(i)), n);
    looks += n;
  }
  if (looks != 0) log(joints);
  // And what stood in the table at the last of those whose rows were refused (WHY§2063).
  Line seen("joint_seen");
  bool any = false;
  for (std::size_t i = 0; i < en::gal::kJointSeen.size(); ++i) {
    const std::int32_t n = st.joint_seen[i].load(std::memory_order_relaxed);
    seen.sig(en::gal::kJointSeen[i], n);
    any = any || n != 0;
  }
  if (any) log(seen);
  // And how often the Tarnished's own outline was whole, for the screen that stands behind them.
  Line figure("figure");
  looks = 0;
  for (std::size_t i = 0; i < en::gal::kFigureLooks; ++i) {
    const std::uint64_t n = of(st.figure_looks[i]);
    figure.num(en::gal::to_string(static_cast<en::gal::FigureLook>(i)), n);
    looks += n;
  }
  if (looks != 0) log(figure);
  // The camera's two leads, as they are: GraceUI's own work on near and far has to know them (its G60).
  const float one = st.view_ends[0].load(std::memory_order_relaxed),
              two = st.view_ends[1].load(std::memory_order_relaxed);
  if (one != 0.0f || two != 0.0f) {
    char words[2][48];
    std::snprintf(words[0], sizeof words[0], "%.4f", static_cast<double>(one));
    std::snprintf(words[1], sizeof words[1], "%.4f", static_cast<double>(two));
    log(Line("view_ends").word("one", words[0]).word("two", words[1]));
  }
  return true;
}

// What the whole process holds, in MB; 0 where Windows doesn't say.
std::uint64_t process_mb() noexcept {
  PROCESS_MEMORY_COUNTERS memory{};
  return K32GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof memory) ? memory.PagefileUsage >> 20 : 0;
}

// At the same moments, what EldenNet's own steps took and how fast the session's lines came, since the start: the
// figures of System › Performance and System › Traces, which nobody writes down as they play (DESIGN §1.3's C3 and C5).
// With them the memory of the whole process, the game's own and every mod's: hours of play show there whether it only
// rises. A real game's are known only from a player's log.
void tell_measures(const Shell& s, const en::core::Core& core, bool local) {
  const auto mean = [](const en::proto::StepTimes& t) { return t.steps == 0 ? 0 : t.sum_us / t.steps; };
  const en::proto::PerfView p = perf_view(s, core);
  log(Line("cost").num("steps", p.reader.steps).num("mean_us", mean(p.reader)).num("p99_us", p.reader.p99_us)
          .num("max_us", p.reader.max_us).num("readings", p.reading.steps).num("reading_mean_us", mean(p.reading))
          .num("reading_p99_us", p.reading.p99_us).num("core_steps", p.core.steps).num("core_mean_us", mean(p.core))
          .num("core_p99_us", p.core.p99_us).num("core_max_us", p.core.max_us).num("frames", p.frame.steps)
          .num("frame_mean_us", mean(p.frame)).num("frame_p99_us", p.frame.p99_us)
          .num("frame_max_us", p.frame.max_us).num("process_mb", process_mb()));
  const en::proto::TraceSummary& t = ai_traces(s).summary;
  if (t.calls == 0) return;
  Line answers("answers");
  answers.num("calls", t.calls).num("shown", t.lines).num("unshown", t.unshown);
  const auto known = [&answers](std::string_view key, std::int64_t ms) {
    if (ms >= 0) answers.num(key, static_cast<std::uint64_t>(ms));
  };
  known("token_median_ms", t.first_token_median_ms);
  known("page_median_ms", t.first_page_median_ms);
  known("page_p90_ms", t.first_page_p90_ms);
  log(answers.flag("local", local));
}

// A world has stood for half a minute with a part of it still not read (en-core's State::waits_long): which, once as it
// begins, and a line as it ends.
void tell_waits(const en::gal::TaskStatus& st, bool waits, en::core::Unclean gate, ReaderTold& told) {
  if (waits == told.waits_long) return;
  told.waits_long = waits;
  log(Line("waits_long").flag("over", !waits), waits ? LogLevel::Warn : LogLevel::Info);
  if (!waits) return;
  log(Line("waits_for").word("gate", en::core::to_string(gate)));
  const std::uint32_t in_world = st.in_world.load(std::memory_order_relaxed);
  for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
    const en::proto::GroupState state = st.groups[g].load(std::memory_order_relaxed);
    if (state == en::proto::GroupState::Ok && (in_world >> g & 1u) != 0) continue;
    log(Line("waits_for").word("group", en::proto::to_string(static_cast<en::proto::Group>(g)))
            .word("state", en::proto::to_string(state)));
  }
}

// Where the probe's internal errors come up (settings.toml's `[probe]`): a part of the core's, or its whole step.
std::optional<en::core::Part> throw_part(en::shell::ProbeThrow in) noexcept {
  switch (in) {
    case en::shell::ProbeThrow::Conversation: return en::core::Part::Conversation;
    case en::shell::ProbeThrow::Remarks: return en::core::Part::Remarks;
    case en::shell::ProbeThrow::Memories: return en::core::Part::Memories;
    case en::shell::ProbeThrow::Lines: return en::core::Part::Lines;
    case en::shell::ProbeThrow::None:
    case en::shell::ProbeThrow::Core: break;
  }
  return std::nullopt;
}

DWORD core_loop(void* param) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, DWORD{1}, [&]() -> DWORD {
    Shell& s = *static_cast<Shell*>(param);
    Io& io = *s.io;
    auto core = std::make_unique<en::core::Core>();
    // An exception that left the core's step, or this loop's own work (ARCH R8, §10.3): the core ends for the session.
    // A new one takes its place for the banner alone, so the game has its input back and the pages say why; no step
    // reaches it again. The old one is freed at the next wake, for this one may still hold what it read of it.
    std::unique_ptr<en::core::Core> ended;
    bool stopped = false;
    std::uint32_t guards_told = 0;
    static_assert(en::proto::kComponentSlots <= 32);
    // The behaviour settings (features, range; ARCH §11.5, WHY§476) as settings.toml gave them, the defaults when it
    // was refused; one the core refuses keeps the old (its defaults), and the log names its key, never its value.
    const auto behaviour = [&](const en::core::Behaviour& b, std::string_view why) {
      if (const std::optional<std::string> bad = core->set_behaviour(b)) {
        log(Line("behaviour").word("from", why).flag("ok", false).word("key", *bad), LogLevel::Warn);
      } else {
        log(Line("behaviour").word("from", why).flag("ok", true));
      }
    };
    behaviour(s.settings.behaviour, "settings");
    // The game build's key chooses the checks record (v0.4; WHY§689's record per build): before it, and for a build
    // with no record, every check is unknown, so every line that rests on one stays held.
    if (!s.build_key.empty()) core->set_game_build(s.build_key);
    log(Line("checks").word("build", s.build_key.empty() ? std::string_view("none") : std::string_view(s.build_key)));
    auto latest = std::make_unique<en::proto::WorldSnapshot>();
    Recorder rec(s);
    // An S0 session (s0b, s0c, s0d) records whatever settings.toml says: its rules read the recording (spike.cpp).
    const bool s0 = en::shell::s0_session(block::spike());
    const bool off_game = s.host != nullptr;  // the dashboard with the game closed: there is nothing to record
    const bool record = (s.settings.record_sessions || s0) && !off_game;
    using Why = en::proto::RecordingWhy;
    s.record.why = Why::Off;
    if (record) {
      if (rec.open()) {
        s.record.why = s.settings.record_sessions ? Why::AtStart : Why::TestRun;
      } else {
        s.record.why = Why::Failed;
        log(Line("recording").flag("open", false), LogLevel::Warn);
      }
    }
    // Workshop's Record this session (recording.set, overlay.cpp): a recording opened now, or the one written closed;
    // a press that asks for what is already so changes nothing.
    const auto take_record = [&] {
      if (!s.record_asked) return;
      const bool on = *s.record_asked && !off_game;
      s.record_asked.reset();
      if (on && !rec.on()) {
        if (rec.open()) {
          s.record.why = Why::StartedHere;
          log(Line("recording").word("from", "workshop"));
        } else {
          s.record.why = Why::Failed;
          log(Line("recording").flag("open", false).word("from", "workshop"), LogLevel::Warn);
        }
      } else if (!on && rec.on()) {
        rec.close();
        s.record.why = Why::StoppedHere;
      }
    };
    std::deque<en::proto::GameCommand> outbox;
    std::uint64_t last_tick = mono_ms();
    std::uint64_t last_status = 0;
    std::uint64_t cam_looks_told = 0;
    std::uint64_t last_flush = 0;
    std::uint32_t marks_seen = 0;
#if EN_PROBE
    std::uint32_t looks_told = 0;
#endif
    std::uint64_t stall_snapshots = 0;
    std::uint64_t stall_since = 0;
    bool stalled = false;
    en::core::PackCheck pack_told;  // the identity pack's check, as last logged
    bool crashed = false;
    std::uint64_t tripped = 0;  // the groups whose breaker tripped (GroupTripped on C2), bit per group
    ReaderTold reader_told;
    // The first conversation (WHY§364, part C): the newest model for the surfaces (C6), the model client's health as
    // last told to the core, and the events of the surfaces (C7) and of the model client (C10) waiting for the core.
    en::proto::UiModel ui_model;
    // The newest render feed (C3), for the labels; none until the task has stamped one.
    auto render = std::make_unique<en::proto::RenderFeed>();
    bool have_render = false;
    en::proto::NetHealth net{};
    bool net_told = false;
    std::vector<en::proto::UiEvent> ui_in;
    std::vector<en::proto::LlmEvent> llm_in;
    // The model calls' record keeps 20 rows, 200 in developer mode (PAGES §4.6.2); Pause AI starts off, but for the
    // tests' switch in a probe build (ai.cpp).
    s.calls.set_kept(s.settings.debug_panel ? en::proto::kCallsKeptDeveloper : en::proto::kCallsKept);
    s.pictures.set_limit(s.settings.journey_pictures);  // journey.pictures (S14.3.e); the pages change it at once
    // AI › Payloads keeps what the record keeps, each text with the configured keys' values masked (ai.cpp).
    s.payloads.set_scrub([&s](std::string_view text) { return ai_mask_keys(s, text); });
    ai_test_pause(s);
    std::uint32_t throws = 0;       // the probe's internal errors so far,
    std::uint64_t throw_next = 0;   // and when the next is due, once a conversation has opened
    const auto stop_core = [&](std::string_view where, std::string_view word, std::uint64_t now) {
      stopped = true;
      log(Line("core_fault").word("where", where).word("kind", word), LogLevel::Error);
      ended = std::exchange(core, std::make_unique<en::core::Core>());
      if (rec.on()) rec.put(en::shell::banner_line(en::core::BannerReason::CoreFault, now));
      en::core::Outputs out = core->step(en::core::CoreInput{en::core::BootBanner{en::core::BannerReason::CoreFault, {}}},
                                         now);
      for (const en::core::Change& c : out.changes) {
        log(Line("change").word("what", en::core::to_string(c.what)).word("to", change_word(c)));
      }
      s.gate_open = false;
      s.dormant = true;
      ai_gate(s, false);  // and every call with it
      voice_core_gone(s);
      outbox.clear();
      outbox.push_back(en::proto::GameCommand{en::proto::GameCommand::SetTracked{}});
      ui_model = std::move(out.ui);
    };
    const auto step = [&](en::core::CoreInput in, std::uint64_t now) {
      if (stopped) return;
      // The core's step alone is timed (System › Performance): what the shell then does with its outputs is not.
      const std::uint64_t began = mono_us();
      en::core::Outputs out;
      try {
        out = core->step(std::move(in), now);
      } catch (...) {
        stop_core("step", en::core::fault_word(), now);
        return;
      }
      s.core_us.record(mono_us() - began);
      for (const en::core::Outputs::Fault& f : out.faults) {  // a part of the core threw, and was let go or turned off
        log(Line("part_fault").word("part", en::core::to_string(f.part)).flag("off", f.off).word("kind", f.word),
            LogLevel::Error);
      }
      s.gate_open = out.state.gate_open;  // for the DLL's own C4 refusals (ai_submit)
      s.dormant = out.state.dormant;
      for (const en::core::BarkNote& n : out.barks) log_note(n);
      for (const en::core::RemindNote& n : out.reminded) {  // counts alone: no memory's word, nor its number
        log(Line("memory_recall").num("all", n.all).num("weighty", n.weighty).num("brought", n.ids.size())
                .num("meaning", n.by[0]).num("words", n.by[1]).num("kin", n.by[2]).num("us", search_took_us()));
      }
      for (const en::core::AgainNote& n : out.again) {  // the same said twice: counts alone
        log(Line("said_again").word("what", en::core::to_string(n.what)).num("conv", n.conv).num("reply", n.reply)
                .num("n", n.n));
      }
      for (auto& c : out.game) {
        if (rec.on()) rec.put(en::shell::command_line(c, now));
        outbox.push_back(std::move(c));
      }
      for (const en::core::Change& c : out.changes) {
        log(Line("change").word("what", en::core::to_string(c.what)).word("to", change_word(c)));
        if (rec.on()) rec.put(en::shell::change_line(c, now));
        overlay_change(en::core::to_string(c.what), change_word(c), c.at);  // the F11 view's list
      }
      for (const en::core::StepSeen& n : out.steps) {  // the steps' numbers borne out or not (step_watch.hpp)
        const bool odd = n.reading == en::core::StepSeen::Reading::Wrong && !n.moved;  // of a rise it is Right
        log(en::shell::step_note(n), odd ? LogLevel::Warn : LogLevel::Info);
        if (rec.on()) rec.put(en::shell::step_line(n, now));
      }
      for (const en::augur::Event& e : out.events) overlay_event(e);  // Augur's events, for the F11 view's list
      workshop_events(s, out.events);  // and every one of them, unfiltered, for Tools › Workshop while it is on
      // Its requests to the model client, its cancels, its commits logged as numbers. The client hears of the gate in
      // the same step: opened before what this step asks, shut once its cancels are in.
      const bool allowed = may_call(s, *core);
      if (allowed) ai_gate(s, true);
      conversation_out(s, *core, out);
      if (!allowed) ai_gate(s, false);
      // The journey's pictures (S14.3.e): a capture for each moment the Journey draws, a journey's forget's deleted.
      overlay_pictures(s, *core, out.db, out.forgot,
                       latest->player ? std::optional<std::uint64_t>(latest->player->play_time_ms) : std::nullopt);
      s.forgets_ended.insert(s.forgets_ended.end(), out.forgot.begin(), out.forgot.end());  // for the pages' answers
      store_send(s, out.db);     // its requests to the store (T9), through the spill ring
      ui_model = std::move(out.ui);
    };
    // Off game, before anything else is told: from here on the core only reads (CoreInput::OffGame).
    if (off_game) step(en::core::CoreInput{en::core::CoreInput::OffGame{}}, mono_ms());
    std::uint64_t stop_since = 0;  // when the program asked EldenNet to finish; 0: not yet
    // The store (store.cpp): T9 started, and the account the core opens each playthrough's file under.
    std::vector<en::core::CoreInput> store_in;
    std::vector<en::proto::DbResult> db_in;
#if EN_PROBE
    // A read round (not an observer's run) starts no store, whether it shows its list or not: on the tester's
    // PC the core would open a playthrough's file and take a backup under EldenNet's saves folder at the first load,
    // which a read round's README never lists (Engine's ruling, 2026-11-28). The core then runs with no account, as
    // it does where no account folder is found.
    if (s.settings.probe.round == en::shell::ProbeRound::Read && !w::observer_run(block::spike())) {
      log(Line("store").word("state", "off").word("why", "read_round"));
    } else {
      store_start(s, store_in);
    }
#else
    store_start(s, store_in);
#endif
    // The search by meaning: the model that is open now, and the other one once it is chosen and has been read.
    std::uint32_t search_seen = 0;
    const auto take_search = [&] {
      const std::uint32_t turn = search_turn();
      if (turn == search_seen) return;
      search_seen = turn;
      core->set_meaning(search_for_core());
    };
    take_search();
    for (en::core::CoreInput& i : store_in) step(std::move(i), mono_ms());
    // Pause AI (D15): the pages' ask (ai_pause) or the tests' switch, taken by the core at once: the ladder to L2, or
    // back to what the rest of the state gives.
    const auto take_pause = [&](std::uint64_t now) {
      if (!s.pause_asked) return;
      const bool on = *s.pause_asked;
      s.pause_asked.reset();
      step(en::core::CoreInput{en::core::CoreInput::Pause{on}}, now);
      ai_pause_taken(s, core->state().ai_paused);
    };
    // "Write lines now" (PAGES §4.6.2): the pages' ask, for the core at once; it refuses while the pools are off,
    // AI is paused or no content is loaded, and the line says whether it started.
    const auto take_prebake = [&](std::uint64_t now) {
      if (!s.prebake_asked) return;
      s.prebake_asked = false;
      step(en::core::CoreInput{en::core::CoreInput::Prebake{}}, now);
      log(Line("pools_prebake").flag("started", core->pools_view().prebake));
    };
    for (;;) {
      // One wake signal, and GraceUI's wait handle once connected (ABI 1.5, D212): its events (the talk key, the box's
      // typing) wake T6 at once, so the box opens within NPC §5.1's 50 ms; 100 ms is the fallback either way, or less
      // while a sound file of the player's goes to its reader, or pictures of goods come from there.
      const DWORD wait = std::min(recordings_wait(), wares_wait());
      if (HANDLE grace = overlay_wake(s); grace != nullptr) {
        const HANDLE both[2] = {s.wake, grace};
        WaitForMultipleObjects(2, both, FALSE, wait);
      } else {
        WaitForSingleObject(s.wake, wait);
      }
      const std::uint64_t now = mono_ms();
      ended.reset();
      // The probe's internal errors (settings.hpp's throw_in; only a probe build's settings hold any).
      if (const en::shell::ProbeSettings& p = s.settings.probe;
          p.throw_in != en::shell::ProbeThrow::None && throws < p.throw_times) {
        if (throw_next == 0 && core->conversation().state() != en::proto::ConvState::Closed) {
          throw_next = now + std::uint64_t{p.throw_after_s} * 1000;
        }
        if (throw_next != 0 && now >= throw_next) {
          ++throws;
          throw_next = now + 1000;
          step(en::core::CoreInput{en::core::CoreInput::Break{throw_part(p.throw_in)}}, now);
        }
      }
      // A guard of this DLL's that caught an exception: what it guards goes on as it can, and the log says it once.
      for (std::size_t c = 0; c < en::proto::kComponentSlots; ++c) {
        const auto component = static_cast<en::proto::Component>(c);
        if ((guards_told >> c & 1u) != 0 || !en::proto::tripped(component)) continue;
        guards_told |= 1u << c;
        log(Line("guard").word("caught", en::proto::to_string(component)), LogLevel::Error);
      }
      take_search();
      take_pause(now);
      // Where the game keeps its NPCs' names, once discovery knows the layout (names.hpp).
      if (std::unique_ptr<en::core::NameTables> n{s.names.exchange(nullptr, std::memory_order_acq_rel)}) {
        core->set_name_tables(std::move(*n));
      }
      (void)content_tick(s, *core);  // the conversation's content, once T1 has read it
      en::core::BootBanner banner;
      while (s.banners.try_pop(banner)) {
        if (rec.on()) rec.put(en::shell::banner_line(banner.reason, now));
        step(en::core::CoreInput{std::move(banner)}, now);
      }
      en::proto::Lifecycle life;
      while (io.life.try_pop(life)) {
        if (rec.on()) rec.put(en::shell::lifecycle_line(life, now));
        if (const auto* g = std::get_if<en::proto::Lifecycle::GroupTripped>(&life.payload)) {
          tripped |= 1ull << static_cast<unsigned>(g->group);
          Line t("tripped");
          t.word("group", en::proto::to_string(g->group));
          if (const en::gal::GalTask* task = s.task_set.load(std::memory_order_acquire) ? s.task : nullptr) {
            const auto& why = task->status().whys[static_cast<std::size_t>(g->group)];
            t.word("why", en::gal::to_string(why.load(std::memory_order_acquire)));
          }
          log(t, LogLevel::Warn);
        }
        if (std::holds_alternative<en::proto::Lifecycle::PlaythroughReady>(life.payload)) {
          store_in.clear();
          store_account(s, store_in);  // MEM §8.2 again: a save written since the game started names its folder
          for (en::core::CoreInput& i : store_in) step(std::move(i), now);
        }
        step(en::core::CoreInput{life}, now);
      }
      if (io.snaps.take(*latest)) {
        // C14: the safety atomics, which the task does not read (ARCH §5.3), join the snapshot the core judges.
        latest->session.anticheat = latest->session.anticheat || s.anticheat.load(std::memory_order_relaxed);
        latest->session.ersc_loaded = latest->session.ersc_loaded || s.ersc.load(std::memory_order_relaxed);
        if (rec.on()) rec.put(en::shell::snapshot_line(*latest, latest->mono_ms));
#if EN_PROBE
        // For the pictures of a test's panel (O265), which the launcher takes: whether a page that shows the Tarnished's
        // name is up. Out of the world, where the saves are listed by name, and where it wasn't read, it counts as up. A
        // round of the reader's has a look of its own.
        if (block::probe_request() == w::ProbeRequest::None) {
          const std::optional<bool>& page = latest->ui.name_page;
          const bool in_world = latest->life.screen == en::proto::Screen::InGame;
          block::probe_look(++looks_told, !in_world || page.value_or(true)
                                              ? w::kLookSystem | (in_world && !page ? w::kLookBlind : 0u)
                                              : 0u);
        }
#endif
        step(en::core::CoreInput{std::make_unique<en::proto::WorldSnapshot>(*latest)}, now);
      }
      // The model client: its health when it changes (L3 and L4, ARCH §6.8), then its events (C10).
      if (const en::proto::NetHealth h = ai_health(s); !net_told || h != net) {
        net = h;
        net_told = true;
        log(Line("net").flag("dialogue", h.dialogue).flag("decisions", h.decisions).num("decisions_ms",
                                                                                   h.decisions_first_token_ms)
                .flag("dialogue_local", h.dialogue_local));
        step(en::core::CoreInput{h}, now);
      }
      llm_in.clear();
      ai_pump(s, may_call(s, *core), llm_in);
      for (en::proto::LlmEvent& e : llm_in) step(en::core::CoreInput{std::move(e)}, now);
      // The game's own lines for the talk at hand (O267), once they are read.
      if (auto lines = lines_tick(s, *core, core->state().snapshots > 0 ? latest.get() : nullptr, now)) {
        step(en::core::CoreInput{std::move(*lines)}, now);
      }
#if EN_HAND
      if (auto hidden = hand_tick(s, *core, core->state().snapshots > 0 ? latest.get() : nullptr, now)) {
        step(en::core::CoreInput{std::move(*hidden)}, now);
      }
#endif
#if EN_HAND_TURN
      turn_tick(s, *core, core->state().snapshots > 0 ? latest.get() : nullptr);
#endif
      // And what the person at hand can be asked (O285).
      if (auto rows = rows_tick(s, *core, core->state().snapshots > 0 ? latest.get() : nullptr, now)) {
        step(en::core::CoreInput{std::move(*rows)}, now);
      }
      // And which list or question of theirs waits for an answer (O286).
      if (auto question = question_news()) step(en::core::CoreInput{std::move(*question)}, now);
      // And a merchant's goods (O285), for the screen beside them.
      WaresNew goods = wares_tick(s, core->state().snapshots > 0 ? latest.get() : nullptr,
                                  ui_model.person ? &*ui_model.person : nullptr, now);
      if (goods.wares) step(en::core::CoreInput{en::core::CoreInput::WaresNow{*std::exchange(goods.wares, {})}}, now);
      if (goods.own_wares) {
        step(en::core::CoreInput{en::core::CoreInput::WaresNow{*std::exchange(goods.own_wares, {}), true}}, now);
      }
      overlay_goods(s, std::move(goods));
      // The voices (O260): how what was ordered stands.
      if (const en::proto::SpeechNow* v = voice_tick(s, *core, core->state().snapshots > 0 ? latest.get() : nullptr, now)) {
        step(en::core::CoreInput{*v}, now);
      }
      // The store's answers (C8), in order, then the spill ring drained and its state, when it changed.
      db_in.clear();
      store_poll(s, db_in);
      for (en::proto::DbResult& r : db_in) {
        if (!memory_result(s, *core, r)) step(en::core::CoreInput{std::move(r)}, now);  // the pages' own aside
      }
      if (const auto backlog = store_backlog(s)) step(en::core::CoreInput{*backlog}, now);
      if (now - last_tick >= 100) {
        last_tick = now;
        step(en::core::CoreInput{en::core::CoreInput::Tick{}}, now);
      }
      while (!outbox.empty()) {
        if (!io.cmds.try_push(outbox.front())) break;
        outbox.pop_front();
      }
      std::shared_ptr<const std::vector<std::uint32_t>> retired;
      while (io.retired.try_pop(retired)) retired.reset();  // freed here, never on the game thread (C5)
      // The Marks the launcher stamped (O90): into the recording on their own clock.
      for (const std::uint32_t n = block::marks(); marks_seen < n;) {
        ++marks_seen;
        log(Line("mark").num("n", marks_seen));
        if (rec.on()) rec.put(en::shell::mark_line(marks_seen, block::mark_ms(marks_seen)));
      }
      // The identity pack's check (NPC §2.6): its counts, never a name.
      if (const en::core::PackCheck& p = core->pack_check(); p.state != pack_told.state) {
        pack_told = p;
        log(Line("identity")
                .word("pack", en::core::to_string(p.state))
                .num("checked", p.checked)
                .num("missed", p.missed)
                .num("refused", p.refused.size()),
            p.state == en::core::PackCheck::State::Failed ? LogLevel::Warn : LogLevel::Info);
      }
      // The status block.
      const en::core::State& cs = core->state();
      block::core(static_cast<std::uint32_t>(cs.phase) + 1, static_cast<std::uint32_t>(cs.level) + 1,
                  cs.banner ? static_cast<std::uint32_t>(*cs.banner) + 1 : 0,
                  w::kFlagCore | (cs.gate_open ? w::kFlagGateOpen : 0u) | (cs.dormant ? w::kFlagDormant : 0u) |
                      (cs.badge ? w::kFlagBadge : 0u));
      const en::gal::GalTask* task = s.task_set.load(std::memory_order_acquire) ? s.task : nullptr;
      std::uint64_t snapshots = 0;
      if (task != nullptr) {
        const en::gal::TaskStatus& st = task->status();
        const en::gal::GuardedReader& reader = task->backend().reader();
        snapshots = st.snapshots.load(std::memory_order_relaxed);
        tell_reader(st, reader_told);
        tell_waits(st, cs.waits_long, cs.gate_why, reader_told);
        if (tell_readings(st, io.snaps.overwritten(), now, cs.phase, reader_told)) {
          tell_measures(s, *core, net.dialogue_local);
        }
        block::counts(snapshots,
                      reader.faults(en::gal::FaultKind::Copy) + reader.faults(en::gal::FaultKind::Injected),
                      tripped, static_cast<std::uint32_t>(st.task_us.percentile_us(990)));
        // The stall detector: a running task that has built no snapshot for 5 s. The gate shuts at the same time, by
        // the core's own tick (gate.hpp), so this only says it.
        if (stall_since == 0) stall_since = now;
        s.no_reading = false;
        if (st.state.load(std::memory_order_relaxed) == en::gal::TaskState::Running) {
          if (snapshots != stall_snapshots) {
            if (stalled) log(Line("stall").flag("over", true).num("ms", now - stall_since));
            stalled = false;
            stall_snapshots = snapshots;
            stall_since = now;
          } else if (!stalled && now - stall_since >= en::core::kGateSilenceMs) {
            stalled = true;
            log(Line("stall").flag("over", false).num("snapshots", snapshots), LogLevel::Warn);
          }
          s.no_reading = now - stall_since >= en::core::kWaitsLongMs;  // and the pages say it
        }
      }
      // GraceUI (overlay.cpp): the banner and the badge as notices, the world-state claims, the Mark, the F11 view and
      // EldenNet's space (its pages), which reads the recorder's state too.
      s.recording.store(rec.on(), std::memory_order_relaxed);
      s.recorded.store(rec.lines(), std::memory_order_relaxed);
      s.record.on = rec.on();
      s.record.file = rec.file();
      s.record.lines = rec.lines();
      s.record.refused = rec.refused();
      s.record.bytes = rec.on() ? rec.bytes() : 0;
      s.record.rotate_bytes = en::shell::kRecordingRotateBytes;
      ui_in.clear();
      if (off_game) {
        saved_tick(s, *core);
        if (s.browse_asked && stop_since == 0) {
          const en::core::CoreInput::Browse b = std::move(*s.browse_asked);
          s.browse_asked.reset();
          log(Line("browse").num("slot", b.slot));
          step(en::core::CoreInput{b}, now);
        }
      }
      const bool timed = cs.snapshots > 0 && latest && latest->player;
      // The memory pages' facts, and the store read again when due (memory.cpp).
      memory_tick(s, *core, now,
                  timed ? std::optional(static_cast<std::int64_t>(latest->player->play_time_ms)) : std::nullopt);
      overlay_tick(s, *core, cs.snapshots > 0 ? latest.get() : nullptr, tripped, now, ui_in);
#if EN_ANSWERS
      // The answer that the Tarnished's words gave, lit and chosen in the game's own window, and how that went (O286).
      if (const auto chosen = answer_tick(s, *core, cs.snapshots > 0 ? latest.get() : nullptr, now)) {
        step(en::core::CoreInput{*chosen}, now);
      }
      // And the game's own talk opened by its key, when an entry of their list was pressed on our screen.
      if (const auto opened = open_tick(s, *core, cs.snapshots > 0 ? latest.get() : nullptr, now)) {
        step(en::core::CoreInput{*opened}, now);
      }
      // And one good bought or sold for them on the game's own page.
      while (const auto over = goods_tick(s, *core, cs.snapshots > 0 ? latest.get() : nullptr, now)) {
        step(en::core::CoreInput{*over}, now);
      }
#endif
      // The memory pages' forgets, through the core alone (MEM §9.5).
      const std::uint64_t forgets = core->forgets();
      for (en::core::CoreInput::Forget& f : s.forgets_asked) step(en::core::CoreInput{std::move(f)}, now);
      s.forgets_asked.clear();
      for (en::core::CoreInput::ChangeMemory& c : s.memory_changes_asked) step(en::core::CoreInput{std::move(c)}, now);
      s.memory_changes_asked.clear();
      // The pictures GraceUI took (S14.3.e), through the core alone, which writes their records.
      for (const en::core::CoreInput::Picture& p : s.pictures_taken) step(en::core::CoreInput{p}, now);
      s.pictures_taken.clear();
      for (en::core::CoreInput::PortraitTaken& p : s.portraits_taken) step(en::core::CoreInput{std::move(p)}, now);
      s.portraits_taken.clear();
      // A forget the store took (this NPC's, or the journey's) takes every payload kept with it: the record's rows
      // name speakers as shown, never a persona, so no payload can be told to be another's (AI › Payloads, PV4).
      if (core->forgets() != forgets) {
        s.payloads.clear(s.calls);
        post_call_files_forget();  // and what the calls' two files hold of it (O240)
        workshop_forget(s);
      }
      // The pages' behaviour changes, each on the behaviour the core holds now, from the next step (ARCH §11.6).
      for (const en::shell::SettingsEdit& e : s.behaviour_edits) {
        en::core::Behaviour b = core->behaviour();
        if (en::shell::edit_behaviour(b, e)) behaviour(b, "pages");
      }
      s.behaviour_edits.clear();
      take_search();
      take_pause(now);    // asked by a command of this wake's
      take_prebake(now);  // likewise AI › Models and servers' Write lines now
      take_record();      // and Workshop's Record this session
      profiles_tick(s, *core);  // the profile editor's writes answered, and the content loaded again after one
      // What the player did goes to the core in the same wake, and the newest model to the surfaces; what they raise
      // (PageShown, Close) goes to the core at once, and the model is drawn again (a few rounds at most).
      if (io.render.take(*render)) have_render = true;
      // Whether the camera group reads (the newest snapshot's health): a label line waits for a first render feed.
      const bool camera_up = cs.snapshots > 0 && latest->health.of(en::proto::Group::Camera).state ==
                                                     en::proto::GroupState::Ok;
      for (int round = 0; round < 4; ++round) {
        for (en::proto::UiEvent& e : ui_in) step(en::core::CoreInput{std::move(e)}, now);
        ui_in = overlay_show(s, ui_model, now, have_render ? render.get() : nullptr, camera_up);
        if (ui_in.empty()) break;
      }
      recordings_tick(s, *core, now);  // for the voices and their page (recordings.cpp)
      overlay_served(s, now);  // the browser's view: its port and its tabs, once a second
      // The program ends the dashboard (offgame.hpp): GraceUI's server first, so that no command comes after it and its
      // port is free for the game's; the file read is closed, and once the store has nothing left and T11 has written
      // every setting, or two seconds later, it may end the process.
      if (off_game && s.host->stop.load(std::memory_order_acquire) != 0) {
        if (stop_since == 0) {
          step(en::core::CoreInput{en::core::CoreInput::Browse{}}, now);
          log(Line("off_game").word("state", "stopping"));
          overlay_stop(s, now);
          stop_since = mono_ms();
        } else if ((store_idle() && !logger_busy()) || now - stop_since >= 2000) {
          s.host->state.store(static_cast<std::uint32_t>(en::proto::offgame::State::Stopped), std::memory_order_release);
        }
      }
      if (now - last_status >= 10'000) {
        last_status = now;
        Line l("status");
        l.word("phase", en::core::to_string(cs.phase)).word("level", en::core::to_string(cs.level));
        l.flag("gate", cs.gate_open).word("why", en::core::to_string(cs.gate_why)).flag("dormant", cs.dormant);
        l.flag("badge", cs.badge).num("snapshots", snapshots).num("renders", io.renders.load());
        l.num("recorded", rec.lines()).num("refused", rec.refused()).num("log_dropped", log_dropped());
        l.num("events", overlay_events_seen());
        l.flag("ai_paused", s.ai_paused).num("calls", s.calls.view().usage.calls);  // Pause AI, the calls' record
        // C4 for own-initiative lines: the bark slots' requests sent, and refused while dormant or gated.
        l.num("bark_sent", s.bark_requests.sent).num("bark_refused", s.bark_requests.refused);
        log(l);
        if (task != nullptr) {
          const en::gal::GuardedReader& reader = task->backend().reader();
          Line f("reads");
          f.num("copies", reader.total_copies());
          for (std::size_t k = 0; k < en::gal::kFaultKinds; ++k) {
            f.num(en::gal::to_string(static_cast<en::gal::FaultKind>(k)), reader.faults(static_cast<en::gal::FaultKind>(k)));
          }
          f.num("stale_stacks", reader.stale_stacks()).num("vtable_skips", task->backend().vtable_skips()).num("soft_world", task->backend().soft_skips(en::proto::Group::World));
          f.num("kept_world", task->backend().near_kept());  // those near whom the game's list left out for a moment
          f.word("mode", en::gal::to_string(task->status().mode.load())).flag("throttled", task->status().throttled.load());
          // The param tables, where one of them is not the layout's: in what, and which one (its place in the layout).
          if (const auto miss = task->backend().param_miss(); miss != en::gal::ParamMiss::None) {
            f.word("params_off", en::gal::to_string(miss)).num("params_table", task->backend().param_missed());
          }
          // Likewise the text tables (the table's number in the game's list).
          if (const auto miss = task->backend().text_miss(); miss != en::gal::TextMiss::None) {
            f.word("text_off", en::gal::to_string(miss)).num("text_table", task->backend().text_missed());
          }
          log(f);
          // The camera's looks between the runs, once there were any: how many, half written ones, and what one costs.
          if (const en::gal::TaskStatus& ts = task->status(); ts.looks.load() != cam_looks_told) {
            cam_looks_told = ts.looks.load();
            log(Line("looks").num("all", cam_looks_told).num("torn", ts.looks_torn.load()).num("feeds", ts.render_feeds.load())
                    .num("p50_us", ts.look_us.percentile_us(500)).num("p99_us", ts.look_us.percentile_us(990)));
          }
        }
        store_status();          // the store's counts
        spike_tick(s, tripped);  // an S0 run's report, with the reader's counts (spike.cpp)
      }
      if (rec.on() && now - last_flush >= 1000) {
        last_flush = now;
        rec.flush();
      }
      // S0-D's crash on request, honoured by a probe build only (watch.hpp).
      if (kProbeBuild && !crashed && block::crash_requested()) {
        crashed = true;
        log(Line("crash").word("requested", "launcher").word("thread", "core"), LogLevel::Warn);
        Sleep(200);  // the log writer's turn
        RaiseException(EXCEPTION_ACCESS_VIOLATION, EXCEPTION_NONCONTINUABLE, 0, nullptr);
      }
    }
  });
}

// T6. Its loop has no end of its own: a return is an exception that nothing below held (core_loop's stop_core holds a
// step's), and the thread's end is told in the log, never silent.
DWORD WINAPI core_main(void* param) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, DWORD{1}, [&]() -> DWORD {
    const DWORD code = core_loop(param);
    log(Line("core_ended").num("code", code), LogLevel::Error);
    return code;
  });
}

}  // namespace

Shell* shell() noexcept { return g_shell.load(std::memory_order_acquire); }

Shell& make_shell() {
  Shell* s = g_shell.load(std::memory_order_acquire);
  if (s == nullptr) {
    s = new Shell();  // lives for the process (R14)
    s->wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_shell.store(s, std::memory_order_release);
  }
  return *s;
}

Io* make_io(Shell& s) { return new Io(s); }  // lives for the process (R14)

en::gal::TaskIo& task_io(Io& io) noexcept { return io; }

bool start_core(Shell& s) noexcept {
  // ARCH §10.2: 8 MB of stack, reserved and not committed.
  HANDLE t = CreateThread(nullptr, SIZE_T{8} << 20, &core_main, &s, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
  if (t == nullptr) return false;
  CloseHandle(t);
  return true;
}

void push_banner(Shell& s, en::core::BannerReason reason, std::string_view detail) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    en::core::BootBanner b{reason, std::string(detail)};
    if (s.banners.try_push(b)) SetEvent(s.wake);
  });
}

}  // namespace eldennet
