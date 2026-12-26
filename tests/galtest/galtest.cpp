// galtest.dll (CMakeLists.txt): EldenNet's T1 and task in miniature, for the game-access layer's tests in the fake
// game. DllMain only starts a thread (ARCH §3.1); that thread gates the image, runs discovery with its retries,
// registers the task once (or, with EN_GALTEST_FRAME=own, starts a reader thread of its own and registers nothing)
// and then reports, every 500 ms, numbers only: what was found, what the snapshots hold, the groups' states, the
// task's cost. Its settings come from the environment, which the harness sets:
//   EN_GALTEST_DIR      the gal/ folder (builds.toml, patterns.toml, layouts/; recipes.toml and ids.toml if there)
//                       (required)
//   EN_GALTEST_FRAME    game (default): the game's task, registered once, as the probe's R1 round does; own: the frame
//                       service's own-thread provider, as EldenNet v1 starts (proposal 0005 §9.4; O101): a reader
//                       thread, no registration, no call into the game
//   EN_GALTEST_STATUS   a file the lines are appended to as well (a run with no console, on Windows)
//   EN_GALTEST_BUSY_FILES  1: a thread that opens and closes a file beside the status file without a pause, so that
//                       the game ends in the middle of one (the C++ runtime at the process's end: ARCH §1.7)
//   EN_GALTEST_COPY     seh (default) or rpm: the copy primitive (ARCH §6.5, S0-D)
//   EN_GALTEST_FAULT    <group>:<every>: the probe's fault injection, from EN_GALTEST_FAULT_AFTER s in the world
//   EN_GALTEST_FAULT_AFTER  seconds (default 2)
//   EN_GALTEST_LOOK     A,B: a look for the launcher's pictures every tenth of a second, the menus' system page up from
//                       the A-th to before the B-th (default: no look is told)
//   EN_GALTEST_WATCHER  the launcher, started as the watcher (`--watch <pid>` and EN_GALTEST_WATCHER_ARGS) when no
//                       launcher made a watch block: what EldenNet does under another loader (O71)
// With the launcher's watch block (part 7), it also does EldenNet's part there (watch_client.hpp): T1's states, the
// status, a chained crash filter and a crash on request; and it steps en-core's slice (part 5) on its snapshots, as
// the core thread will, and reports the lifecycle, the gate and the level there and in its GALTEST core lines.
// Everything it reads and prints belongs to the fake game, whose every fact is invented.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <array>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <new>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "en/core/core.hpp"
#include "en/gal/discovery.hpp"
#include "en/gal/native_sys.hpp"
#include "en/gal/probe.hpp"
#include "en/gal/task.hpp"
#include "en/proto/ffi_guard.hpp"
#include "watch_client.hpp"

using namespace en::gal;
using en::proto::GameCommand;
using en::proto::Group;

// ---- The allocation watch (R6): this DLL's own operator new and delete, counted on the game thread when armed ----
namespace {
thread_local bool t_armed = false;
constinit std::atomic<std::uint64_t> g_news{0};
constinit std::atomic<std::uint64_t> g_deletes{0};
}  // namespace

namespace {

void count_new() noexcept {
  if (t_armed) g_news.fetch_add(1, std::memory_order_relaxed);
}
void count_delete(void* p) noexcept {
  if (p != nullptr && t_armed) g_deletes.fetch_add(1, std::memory_order_relaxed);
}

void* allocate(std::size_t size) noexcept {
  count_new();
  return std::malloc(size == 0 ? 1 : size);
}

void* allocate(std::size_t size, std::align_val_t alignment) noexcept {
  count_new();
  const auto align = static_cast<std::size_t>(alignment);
#ifdef _WIN32
  return _aligned_malloc(size == 0 ? 1 : size, align);
#else
  void* p = nullptr;
  return posix_memalign(&p, align, size == 0 ? 1 : size) == 0 ? p : nullptr;
#endif
}

void release(void* p) noexcept {
  count_delete(p);
  std::free(p);
}

void release_aligned(void* p) noexcept {
  count_delete(p);
#ifdef _WIN32
  _aligned_free(p);
#else
  std::free(p);
#endif
}

template <class P>
P* or_throw(P* p) {
  if (p == nullptr) throw std::bad_alloc();
  return p;
}

}  // namespace

// All twenty forms, so that no memory passes between this program's allocator and a runtime's (a sanitizer's nothrow
// or aligned new freed here by free() would be a mismatch).
void* operator new(std::size_t size) { return or_throw(allocate(size)); }
void* operator new[](std::size_t size) { return or_throw(allocate(size)); }
void* operator new(std::size_t size, std::align_val_t a) { return or_throw(allocate(size, a)); }
void* operator new[](std::size_t size, std::align_val_t a) { return or_throw(allocate(size, a)); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { return allocate(size); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return allocate(size); }
void* operator new(std::size_t size, std::align_val_t a, const std::nothrow_t&) noexcept { return allocate(size, a); }
void* operator new[](std::size_t size, std::align_val_t a, const std::nothrow_t&) noexcept { return allocate(size, a); }
void operator delete(void* p) noexcept { release(p); }
void operator delete[](void* p) noexcept { release(p); }
void operator delete(void* p, std::size_t) noexcept { release(p); }
void operator delete[](void* p, std::size_t) noexcept { release(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { release(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { release(p); }
void operator delete(void* p, std::align_val_t) noexcept { release_aligned(p); }
void operator delete[](void* p, std::align_val_t) noexcept { release_aligned(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { release_aligned(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { release_aligned(p); }

namespace {

// ---- Output ----

char g_status_file[1024] = {};  // set once on T1, before any line is printed

void line(const char* fmt, ...) {
  char buf[2048];
  int n = std::snprintf(buf, sizeof buf, "GALTEST ");
  va_list args;
  va_start(args, fmt);
  const int m = std::vsnprintf(buf + n, sizeof buf - static_cast<std::size_t>(n) - 2, fmt, args);
  va_end(args);
  n += m < 0 ? 0 : std::min(m, static_cast<int>(sizeof buf) - n - 2);
  buf[n++] = '\n';
  DWORD written = 0;
  WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), buf, static_cast<DWORD>(n), &written, nullptr);
  if (g_status_file[0] != '\0') {
    std::ofstream f(g_status_file, std::ios::app | std::ios::binary);
    f.write(buf, n);
  }
}

std::string env(const char* name) {
  char* value = nullptr;
  std::size_t len = 0;
  std::string out;
  if (_dupenv_s(&value, &len, name) == 0 && value != nullptr) out = value;
  std::free(value);
  return out;
}

std::optional<std::string> read_file(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return std::nullopt;
  std::ostringstream s;
  s << f.rdbuf();
  return s.str();
}

// ---- The core's side, in miniature: commands in, snapshots summarised into atomics ----

struct Summary {
  std::atomic<std::int64_t> chars{-1}, level{-1}, runes{-1}, hp{-1}, max_hp{-1}, slot{-1}, place{-1}, hour{-1},
      minute{-1}, lobby{-1}, role{-1}, screen{-1}, hud{-1}, mode{-1}, near_handle{0}, near_param{-1}, dead_chars{-1},
      boss_bars{-1}, subtitles{-1}, player_set{-1}, play_ms{-1}, gap{0};
  std::atomic<std::uint64_t> flag_frames{0}, flag_bits{0}, flag_valid{0}, flag_version{0};
  std::atomic<std::uint64_t> texts{0}, text_named{0}, text_empty{0}, params{0}, param_name_id{0};
  std::uint8_t name_field = 0xFF;  // the name id's place among an NpcParam row's fields; set before the first reading
  std::atomic<std::uint64_t> renders{0}, render_present{0};
  std::atomic<std::uint64_t> data_ready{0}, playthroughs{0}, trips{0}, trip_groups{0}, name_len{0};
  std::atomic<std::uint64_t> published{0}, dropped{0}, full{0};
};

class Io final : public TaskIo {
 public:
  explicit Io(Summary& s)
      : s_(s),
        building_(std::make_unique<en::proto::WorldSnapshot>()),
        mail_(std::make_unique<en::proto::WorldSnapshot>()) {}

  // The newest snapshot for the core's stand-in (the reporter thread): copied under a sequence count, retried when
  // the game thread wrote meanwhile. Answers false when nothing newer than `seen` has been published.
  bool take(en::proto::WorldSnapshot& out, std::uint64_t& seen) {
    for (int tries = 0; tries < 8; ++tries) {
      const std::uint64_t before = mail_seq_.load(std::memory_order_acquire);
      if (before == seen) return false;
      if (before % 2 != 0) continue;
      out = *mail_;
      std::atomic_thread_fence(std::memory_order_acquire);
      if (mail_seq_.load(std::memory_order_relaxed) == before) {
        seen = before;
        return true;
      }
    }
    return false;
  }

  bool pop_command(GameCommand& out) noexcept override {
    const std::size_t head = head_.load(std::memory_order_relaxed);
    if (head == tail_.load(std::memory_order_acquire)) return false;
    out = std::move(ring_[head % ring_.size()]);
    head_.store(head + 1, std::memory_order_release);
    return true;
  }
  // From the reporter thread (the only producer).
  bool push_command(GameCommand c) {
    const std::size_t tail = tail_.load(std::memory_order_relaxed);
    if (tail - head_.load(std::memory_order_acquire) >= ring_.size()) return false;
    ring_[tail % ring_.size()] = std::move(c);
    tail_.store(tail + 1, std::memory_order_release);
    return true;
  }
  en::proto::WorldSnapshot* begin_snapshot() noexcept override { return building_.get(); }
  void end_snapshot(bool built) noexcept override {
    if (!built) {
      s_.dropped.fetch_add(1, std::memory_order_relaxed);
      return;
    }
    s_.published.fetch_add(1, std::memory_order_relaxed);
    const en::proto::WorldSnapshot& w = *building_;
    // The core's copy (trivially copyable: no allocation on the game thread).
    mail_seq_.fetch_add(1, std::memory_order_acq_rel);
    *mail_ = w;
    mail_seq_.fetch_add(1, std::memory_order_release);
    s_.gap.fetch_add(w.gap ? 1 : 0, std::memory_order_relaxed);
    s_.screen.store(static_cast<std::int64_t>(w.life.screen));
    s_.full.fetch_add(w.player ? 1 : 0, std::memory_order_relaxed);
    // What a snapshot holds depends on how much it read (backend.hpp's ReadMode): while loading only the lifecycle
    // subset (R11), so its session and world fields are empty, which means "not read"; at the title or online, the
    // session too; in the world, solo, everything. Each field is kept from the last snapshot that read it, so a run
    // that ends on a loading screen still shows the session and the world it left.
    if (w.life.screen != en::proto::Screen::Loading) {
      s_.lobby.store(static_cast<std::int64_t>(w.session.lobby));
      s_.role.store(static_cast<std::int64_t>(w.session.role));
      s_.player_set.store(w.session.player_set_len);
    }
    if (w.player) {
      s_.chars.store(static_cast<std::int64_t>(w.chars.size()));
      std::int64_t dead = 0;
      for (const auto& c : w.chars) dead += c.dead ? 1 : 0;
      s_.dead_chars.store(dead);
      if (!w.chars.empty()) {
        s_.near_handle.store(static_cast<std::int64_t>(w.chars[0].handle.raw));
        s_.near_param.store(w.chars[0].param);
      }
      s_.level.store(w.player->level);
      s_.runes.store(w.player->runes_held);
      s_.hp.store(w.player->hp.cur);
      s_.max_hp.store(w.player->hp.max);
      s_.slot.store(w.player->save_slot);
      s_.play_ms.store(static_cast<std::int64_t>(w.player->play_time_ms));
      if (w.place && w.place->place_id) s_.place.store(*w.place->place_id);
      if (w.clock) {
        s_.hour.store(w.clock->h);
        s_.minute.store(w.clock->m);
      }
      s_.hud.store(static_cast<std::int64_t>(w.ui.hud));
      s_.subtitles.store(w.ui.subtitles_on ? 1 : 0);
      s_.boss_bars.store(static_cast<std::int64_t>(w.boss.bars.size()));
    }
    if (w.flags) {
      s_.flag_frames.fetch_add(1, std::memory_order_relaxed);
      std::uint64_t bits = 0, valid = 0;
      for (std::size_t i = 0; i < 8; ++i) {
        bits |= static_cast<std::uint64_t>(w.flags->bits[i]) << i;
        valid |= static_cast<std::uint64_t>(w.flags->valid[i]) << i;
      }
      s_.flag_bits.store(bits);
      s_.flag_valid.store(valid);
      s_.flag_version.store(w.flags->watch_version);
    }
    for (const auto& t : w.new_text) {
      s_.texts.fetch_add(1, std::memory_order_relaxed);
      (t.text ? s_.text_named : s_.text_empty).fetch_add(1, std::memory_order_relaxed);
    }
    for (const auto& p : w.new_params) {
      s_.params.fetch_add(1, std::memory_order_relaxed);
      for (const auto& f : p.fields) {
        if (f.index == s_.name_field) s_.param_name_id.store(static_cast<std::uint64_t>(f.value));
      }
    }
  }
  bool push_lifecycle(const en::proto::Lifecycle& l) noexcept override {
    const std::size_t lt = life_tail_.load(std::memory_order_relaxed);
    if (lt - life_head_.load(std::memory_order_acquire) < life_.size()) {
      life_[lt % life_.size()] = l;
      life_tail_.store(lt + 1, std::memory_order_release);
    }
    if (std::holds_alternative<en::proto::Lifecycle::DataReady>(l.payload)) s_.data_ready.fetch_add(1);
    if (const auto* p = std::get_if<en::proto::Lifecycle::PlaythroughReady>(&l.payload)) {
      s_.playthroughs.fetch_add(1);
      s_.name_len.store(p->name.size());  // its length only: the name is never printed
    }
    if (const auto* g = std::get_if<en::proto::Lifecycle::GroupTripped>(&l.payload)) {
      s_.trips.fetch_add(1);
      s_.trip_groups.fetch_or(1ull << static_cast<unsigned>(g->group));
    }
    return true;
  }
  bool retire(std::shared_ptr<const std::vector<std::uint32_t>>& list) noexcept override {
    // Kept until the reporter thread drops it: never freed on the game thread (C5).
    for (auto& r : retired_) {
      if (!r) {
        r = std::move(list);
        return true;
      }
    }
    return false;
  }
  void push_render(const en::proto::RenderFeed& f) noexcept override {
    s_.renders.fetch_add(1, std::memory_order_relaxed);
    if (!f.heads.empty() && f.heads[0].present) s_.render_present.fetch_add(1, std::memory_order_relaxed);
  }

 private:
  Summary& s_;
  std::unique_ptr<en::proto::WorldSnapshot> building_;
  std::unique_ptr<en::proto::WorldSnapshot> mail_;
  std::atomic<std::uint64_t> mail_seq_{0};
  std::array<GameCommand, 16> ring_{};
  std::atomic<std::size_t> head_{0};
  std::atomic<std::size_t> tail_{0};
  std::array<std::shared_ptr<const std::vector<std::uint32_t>>, 4> retired_{};
  std::array<en::proto::Lifecycle, 16> life_{};
  std::atomic<std::size_t> life_head_{0};
  std::atomic<std::size_t> life_tail_{0};

 public:
  // C2 for the core's stand-in: the lifecycle messages, in order.
  bool pop_lifecycle(en::proto::Lifecycle& out) {
    const std::size_t h = life_head_.load(std::memory_order_relaxed);
    if (h == life_tail_.load(std::memory_order_acquire)) return false;
    out = life_[h % life_.size()];
    life_head_.store(h + 1, std::memory_order_release);
    return true;
  }
};

// ---- The task, wrapped: the probe's searches and injection, and the allocation watch ----

struct Probe final : TaskBody {
  Probe(GalTask& t, NativeSys& sys, const Discovery& d) : task(t), sys(sys) {
    for (const roles::Cls c : {roles::Cls::SaveData, roles::Cls::GameState, roles::Cls::FieldArea}) {
      searches.push_back(std::make_unique<probe::SlotSearch>(sys, d, c));
    }
  }
  void run(const en::proto::GameThread& gt, const FrameCtx& frame) override {
    if (!thread_named) {
      thread_named = true;
      galtest::watch::game_thread(GetCurrentThreadId());
    }
    const bool warm = task.status().snapshots.load(std::memory_order_relaxed) >= 3;
    t_armed = warm;
    task.run(gt, frame);
    if (task.status().state.load(std::memory_order_relaxed) == TaskState::Running) {
      if (inject_now.load(std::memory_order_acquire) && !injected) {
        injected = true;
        task.backend().reader().inject(injection);
      }
      // The static-slot searches, within what the tick's budget has left: watched for allocations too.
      for (auto& s : searches) {
        if (!s->step(gt, task.backend().reader(), 32)) break;
      }
    }
    t_armed = false;
  }
  GalTask& task;
  NativeSys& sys;
  std::vector<std::unique_ptr<probe::SlotSearch>> searches;
  std::atomic<bool> inject_now{false};
  Injection injection;
  bool injected = false;
  bool thread_named = false;
};

std::string groups_text(const Discovery& d) {
  std::string out;
  for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
    if (!out.empty()) out += ",";
    out += en::proto::to_string(static_cast<Group>(g));
    out += ":";
    out += to_string(d.report().groups[g]);
  }
  return out;
}

std::string groups_text(const TaskStatus& st) {
  std::string out;
  for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
    if (!out.empty()) out += ",";
    out += en::proto::to_string(static_cast<Group>(g));
    out += ":";
    out += en::proto::to_string(st.groups[g].load(std::memory_order_relaxed));
  }
  return out;
}

std::optional<Group> group_named(const std::string& name) {
  for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
    if (name == en::proto::to_string(static_cast<Group>(g))) return static_cast<Group>(g);
  }
  return std::nullopt;
}

// The reader thread of EN_GALTEST_FRAME=own: en-gal's ReaderLoop, stepped for the life of the process.
struct ReaderStart {
  SysLayer* sys = nullptr;
  TaskBody* body = nullptr;
};

DWORD WINAPI reader_main(void* arg) noexcept {
  return en::proto::ffi_guard(en::proto::Component::Task, DWORD{1}, [&]() -> DWORD {
    const ReaderStart start = *static_cast<const ReaderStart*>(arg);
    ReaderLoop loop(*start.sys, *start.body);
    for (;;) {
      const std::uint64_t wait_us = loop.step();
      Sleep(static_cast<DWORD>((wait_us + 999) / 1000));
    }
  });
}

// EN_GALTEST_BUSY_FILES=1: a file opened and closed for the life of the process, so that wherever the game ends, the C++
// runtime was most likely opening one (en-gal's src/sys/entry.cpp).
DWORD WINAPI busy_files(void*) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, DWORD{1}, [] {
    const std::string path = std::string(g_status_file) + ".busy";
    for (;;) {
      std::ofstream f(path, std::ios::app | std::ios::binary);
      f.put('.');
    }
    return DWORD{0};
  });
}

DWORD WINAPI t1(void*) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, DWORD{1}, [] {
    const std::string status_file = env("EN_GALTEST_STATUS");
    if (status_file.size() < sizeof g_status_file) std::memcpy(g_status_file, status_file.c_str(), status_file.size() + 1);
    const std::string dir = env("EN_GALTEST_DIR");
    const bool rpm = env("EN_GALTEST_COPY") == "rpm";
    if (g_status_file[0] != '\0' && env("EN_GALTEST_BUSY_FILES") == "1") {
      const HANDLE busy = CreateThread(nullptr, 0, busy_files, nullptr, 0, nullptr);
      if (busy != nullptr) CloseHandle(busy);
    }
    line("boot pid=%lu copy=%s", GetCurrentProcessId(), rpm ? "rpm" : "seh");
    using IS = en::proto::watch::InitState;
    if (const std::string watcher = env("EN_GALTEST_WATCHER"); !watcher.empty()) {
      line("watcher started=%d", galtest::watch::start_watcher(watcher, env("EN_GALTEST_WATCHER_ARGS")) ? 1 : 0);
    }
    const bool watched = galtest::watch::attach();
    line("watch attached=%d", watched ? 1 : 0);
    galtest::watch::state(IS::Gate);
    // NativeSys and its task live for the life of the process (R14): made here, never destroyed.
    auto* sys = new NativeSys(rpm ? CopyKind::Rpm : CopyKind::Seh);
    line("stacks n=%zu", sys->stacks().size());
    const auto builds = read_file(dir + "\\builds.toml");
    const auto patterns = read_file(dir + "\\patterns.toml");
    if (!builds || !patterns) {
      line("error files");
      return DWORD{2};
    }
    // The gate, at once; discovery and readiness wait for the game's statics (ARCH §3.2's WaitEngine).
    const std::uint64_t t0 = sys->now_us();
    const auto stop = [&](IS s) {
      galtest::watch::ready_ms(static_cast<std::uint32_t>((sys->now_us() - t0) / 1000));
      galtest::watch::state(s);
    };
    const auto gated = gate_image(*sys, *builds);
    if (!gated) {
      line("gate failed what=%d", static_cast<int>(gated.error().what));
      stop(IS::Banner);
      return DWORD{3};
    }
    galtest::watch::state(IS::Discover);
    line("gate ok key=%s", gated->profile.entry().key.c_str());
    const auto layout = read_file(dir + "\\" + gated->profile.entry().layout);
    if (!layout) {
      line("error layout");
      return DWORD{2};
    }
    DiscoveryOptions options;
    options.mode = LayoutMode::Release;
    if (const auto recipes = read_file(dir + "\\recipes.toml")) options.recipes = *recipes;  // the accessor's shape
    if (const auto ids = read_file(dir + "\\ids.toml")) options.ids = *ids;  // the catalogue, for a layout's table
    const bool own = env("EN_GALTEST_FRAME") == "own";
    if (own) options.frame = FrameProvider::OwnThread;
    line("frame provider=%s", own ? "own_thread" : "game_task");
    Retried found = discover_with_retries(*sys, *gated, *patterns, *layout, options, [&](std::uint64_t at_ms) {
      while (sys->now_us() - t0 < at_ms * 1000) Sleep(100);
    });
    if (!found.last) {
      line("discovery refused problems=%zu", found.last.error().size());
      for (const auto& e : found.last.error()) line("problem %s", describe(e).c_str());
      stop(IS::Banner);
      return DWORD{4};
    }
    auto* d = new Discovery(std::move(*found.last));
    const DiscoveryReport& r = d->report();
    std::size_t resolved = 0;
    for (const ItemResult& item : r.items) resolved += item.status == ItemStatus::Resolved ? 1 : 0;
    line("discovery passes=%u ready=%d items=%zu/%zu fd4_hits=%llu fd4_names=%llu getter_calls=%llu rtti_classes=%u "
         "rtti_missing=%u unscanned=%llu unreadable=%llu pass_us=%llu groups=%s",
         found.passes, r.ready ? 1 : 0, resolved, r.items.size(), static_cast<unsigned long long>(r.fd4_hits),
         static_cast<unsigned long long>(r.fd4_names), static_cast<unsigned long long>(r.getter_calls), r.rtti_classes,
         r.rtti_missing, static_cast<unsigned long long>(r.unscanned), static_cast<unsigned long long>(r.image_unreadable),
         static_cast<unsigned long long>(r.pass_us), groups_text(*d).c_str());
    for (std::size_t i = 0; i < r.items.size(); ++i) {
      line("item label=%s status=%s rva=0x%X sites=%u", roles::info(static_cast<roles::Item>(i)).label.data(),
           to_string(r.items[i].status), r.items[i].rva, r.items[i].sites);
    }
    galtest::watch::items(static_cast<std::uint32_t>(resolved), static_cast<std::uint32_t>(r.items.size()),
                          found.passes);
    if (!r.ready) {
      line("not-ready failure=%s", r.failure);
      stop(IS::Banner);
      return DWORD{5};
    }
    galtest::watch::state(IS::WaitEngine);
    // Readiness: the task hub's instance non-null (polled every 100 ms for at most 30 s), then those of the three
    // statics the probe looks for: its searches take their candidates once, when they are made, and the game sets the
    // hub first.
    const auto set = [&](roles::Item item) {
      const std::uint64_t rva = d->address(item).value_or(d->module_base()) - d->module_base();
      if (rva == 0) return true;
      std::array<std::byte, 8> v{};
      std::uint64_t inst = 0;
      if (sys->image().read(rva, v)) std::memcpy(&inst, v.data(), 8);
      return inst != 0;
    };
    int polls = 0;
    for (const roles::Item item : {roles::Item::TaskHub, roles::Item::SaveData, roles::Item::GameState, roles::Item::FieldArea}) {
      for (; polls < 300 && !set(item); ++polls) Sleep(100);
    }
    static Summary summary;  // constant-initialised atomics; lives for the process
    if (const auto* npc = d->layout().find_param("NpcParam")) {
      for (std::size_t i = 0; i < npc->fields.size() && i < 8; ++i) {
        if (npc->fields[i].name == "name_id") summary.name_field = static_cast<std::uint8_t>(i);
      }
    }
    auto* io = new Io(summary);
    auto* task = own ? new GalTask(*sys, *d, *io, own_thread_options(), own_thread_backend({}))
                     : new GalTask(*sys, *d, *io);
    auto* body = new Probe(*task, *sys, *d);
    const std::string fault = env("EN_GALTEST_FAULT");
    if (const std::size_t colon = fault.find(':'); colon != std::string::npos) {
      if (const auto g = group_named(fault.substr(0, colon))) {
        body->injection = Injection{*g, static_cast<std::uint32_t>(std::atoi(fault.c_str() + colon + 1)),
                                    rpm ? 0 : sys->no_access_page()};
      }
    }
    galtest::watch::install_filter();
    if (own) {
      // As EldenNet's T1 does: the reader made suspended, the stack table made again with its stack in it and without
      // this thread's, then let go. Nothing is registered with the game and nothing of it is called.
      galtest::watch::state(IS::Reader);
      auto* start = new ReaderStart{sys, body};
      const HANDLE reader = CreateThread(nullptr, 0, &reader_main, start, CREATE_SUSPENDED, nullptr);
      const std::size_t stacks = reader != nullptr ? sys->rescan_stacks() : 0;
      const bool started = reader != nullptr && ResumeThread(reader) != static_cast<DWORD>(-1);
      if (reader != nullptr) CloseHandle(reader);
      line("reader started=%d stacks=%zu", started ? 1 : 0, stacks);
      if (!started) {
        stop(IS::Banner);
        return DWORD{6};
      }
      galtest::watch::state(IS::FirstReading);
    } else {
      galtest::watch::state(IS::Register);
      const auto registered = install_task(*sys, *d, *body);
      line("registered ok=%d error=%s", registered ? 1 : 0, registered ? "none" : to_string(registered.error()));
      if (!registered) {
        stop(IS::Banner);
        return DWORD{6};
      }
      galtest::watch::state(IS::FirstTick);
    }
    // The core's first commands: a watch list, look-ups of text and rows.
    io->push_command(GameCommand{GameCommand::SetWatchFlags{
        9, std::make_shared<const std::vector<std::uint32_t>>(std::vector<std::uint32_t>{100, 7005, 4321010, 999000})}});
    GameCommand::ResolveText npc;
    npc.fmg = 7;
    (void)npc.ids.try_push_back(1100);
    (void)npc.ids.try_push_back(1103);
    io->push_command(GameCommand{npc});
    GameCommand::ResolveText place;
    place.fmg = 9;
    (void)place.ids.try_push_back(6100100);
    io->push_command(GameCommand{place});
    GameCommand::ResolveParams rows;
    rows.param = en::proto::ParamKind::NpcParam;
    (void)rows.ids.try_push_back(81100);
    (void)rows.ids.try_push_back(81999);
    io->push_command(GameCommand{rows});

    // Report every 500 ms, for ever (the fake game ends the process).
    const double fault_after = env("EN_GALTEST_FAULT_AFTER").empty() ? 2.0 : std::atof(env("EN_GALTEST_FAULT_AFTER").c_str());
    const std::string look = env("EN_GALTEST_LOOK");
    char* comma = nullptr;
    const auto look_from = static_cast<std::uint32_t>(std::strtoul(look.c_str(), &comma, 10));
    const auto look_to = *comma == ',' ? static_cast<std::uint32_t>(std::strtoul(comma + 1, nullptr, 10)) : 0u;
    std::uint64_t world_since = 0;
    bool tracked = false;
    // The core's stand-in: en-core's slice stepped on the newest snapshot and the lifecycle messages, as T6 will.
    auto* core = new en::core::Core();
    auto* latest = new en::proto::WorldSnapshot();
    std::uint64_t seen = 0;
    bool terminal = false;
    std::string core_changes;
    for (unsigned tick = 1;; ++tick) {
      Sleep(100);
      en::proto::Lifecycle life;
      while (io->pop_lifecycle(life)) {
        for (const auto& c : core->step(en::core::CoreInput{life}, sys->now_us() / 1000).changes) {
          core_changes += std::string(core_changes.empty() ? "" : ",") + en::core::to_string(c.what);
        }
      }
      if (io->take(*latest, seen)) {
        const auto out = core->step(en::core::CoreInput{std::make_unique<en::proto::WorldSnapshot>(*latest)},
                                    sys->now_us() / 1000);
        for (const auto& c : out.changes) {
          core_changes += std::string(core_changes.empty() ? "" : ",") + en::core::to_string(c.what);
          if (c.what == en::core::Change::What::Phase) core_changes += std::string(":") + en::core::to_string(
                                                                           static_cast<en::core::Phase>(c.to));
        }
      }
      const en::core::State& cs = core->state();
      namespace ew = en::proto::watch;
      galtest::watch::core(static_cast<std::uint32_t>(cs.phase) + 1, static_cast<std::uint32_t>(cs.level) + 1,
                           cs.banner ? static_cast<std::uint32_t>(*cs.banner) + 1 : 0,
                           ew::kFlagCore | (cs.gate_open ? ew::kFlagGateOpen : 0u) |
                               (cs.dormant ? ew::kFlagDormant : 0u) | (cs.badge ? ew::kFlagBadge : 0u));
      galtest::watch::look(look_from, look_to);
      if (!terminal) {
        const TaskState ts = task->status().state.load();
        if (ts == TaskState::Running && task->status().snapshots.load() >= 1) {
          terminal = true;
          stop(IS::Ready);
        } else if (ts == TaskState::Inert) {
          terminal = true;
          stop(IS::Inert);
        }
      }
      if (galtest::watch::crash_requested()) {
        line("crash requested=1 thread=init");
        RaiseException(EXCEPTION_ACCESS_VIOLATION, EXCEPTION_NONCONTINUABLE, 0, nullptr);
      }
      if (tick % 5 != 0) continue;
      line("core phase=%s level=%s gate=%d why=%s dormant=%d badge=%d banner=%s playthroughs=%llu snapshots=%llu "
           "changes=%s",
           en::core::to_string(cs.phase), en::core::to_string(cs.level), cs.gate_open ? 1 : 0,
           en::core::to_string(cs.gate_why), cs.dormant ? 1 : 0, cs.badge ? 1 : 0,
           cs.banner ? en::core::to_string(*cs.banner) : "none", static_cast<unsigned long long>(cs.playthroughs),
           static_cast<unsigned long long>(cs.snapshots), core_changes.empty() ? "none" : core_changes.c_str());
      core_changes.clear();
      const TaskStatus& st = task->status();
      const auto now = sys->now_us();
      if (summary.screen.load() == static_cast<std::int64_t>(en::proto::Screen::InGame)) {
        if (world_since == 0) world_since = now;
      }
      if (!tracked && summary.near_handle.load() != 0) {
        GameCommand::SetTracked t;
        (void)t.handles.try_push_back(en::proto::ChrHandle{static_cast<std::uint64_t>(summary.near_handle.load())});
        tracked = io->push_command(GameCommand{t});
      }
      if (world_since != 0 && body->injection.every != 0 && static_cast<double>(now - world_since) / 1e6 >= fault_after) {
        body->inject_now.store(true, std::memory_order_release);
      }
      std::string slots;
      const char* labels[] = {"save_data", "game_state", "field_area"};
      for (std::size_t i = 0; i < body->searches.size(); ++i) {
        const auto& s = *body->searches[i];
        char b[96];
        std::snprintf(b, sizeof b, "%s%s:%zu/%zu:0x%X", slots.empty() ? "" : ",", labels[i], s.checked(), s.candidates(),
                      s.found().empty() ? 0u : s.found()[0]);
        slots += b;
      }
      const GuardedReader& reader = task->backend().reader();
      const std::uint64_t first = st.first_tick_us.load();
      const std::uint64_t elapsed_ms = first == 0 || now < first ? 0 : (now - first) / 1000;
      galtest::watch::counts(st.snapshots.load(), reader.faults(FaultKind::Copy) + reader.faults(FaultKind::Injected),
                             summary.trip_groups.load(), static_cast<std::uint32_t>(st.task_us.percentile_us(990)));
      if (galtest::watch::attached()) line("watch marks=%u", galtest::watch::marks());
      line("status state=%s inert_why=%s group_ok=%d group_found_at=%d elapsed_ms=%llu invocations=%llu snapshots=%llu "
           "abandoned=%llu "
           "flag_frames=%llu loading_only=%llu dormant=%llu commands=%llu renders=%llu render_present=%llu "
           "throttled=%d task_p50=%llu task_p99=%llu task_max=%llu build_p99=%llu build_max=%llu copies=%llu "
           "fault_copy=%llu fault_injected=%llu fault_stack=%llu fault_budget=%llu vtable_skips=%llu "
           "slot_calls=%llu,%llu,%llu allocs=%llu frees=%llu groups=%s mode=%s torn=%llu held=%llu unconfirmed=%llu",
           to_string(st.state.load()), to_string(st.inert_why.load()), st.group_ok.load() ? 1 : 0,
           st.group_found_at.load(), static_cast<unsigned long long>(elapsed_ms),
           static_cast<unsigned long long>(st.invocations.load()),
           static_cast<unsigned long long>(st.snapshots.load()), static_cast<unsigned long long>(st.abandoned.load()),
           static_cast<unsigned long long>(st.flag_frames.load()), static_cast<unsigned long long>(st.loading_only.load()),
           static_cast<unsigned long long>(st.dormant.load()), static_cast<unsigned long long>(st.commands.load()),
           static_cast<unsigned long long>(summary.renders.load()),
           static_cast<unsigned long long>(summary.render_present.load()), st.throttled.load() ? 1 : 0,
           static_cast<unsigned long long>(st.task_us.percentile_us(500)),
           static_cast<unsigned long long>(st.task_us.percentile_us(990)),
           static_cast<unsigned long long>(st.task_us.max_us()),
           static_cast<unsigned long long>(st.build_us.percentile_us(990)),
           static_cast<unsigned long long>(st.build_us.max_us()),
           static_cast<unsigned long long>(reader.total_copies()),
           static_cast<unsigned long long>(reader.faults(FaultKind::Copy)),
           static_cast<unsigned long long>(reader.faults(FaultKind::Injected)),
           static_cast<unsigned long long>(reader.faults(FaultKind::Stack)),
           static_cast<unsigned long long>(reader.faults(FaultKind::Budget)),
           static_cast<unsigned long long>(st.vtable_skips.load()),
           static_cast<unsigned long long>(sys->slot_calls(0)), static_cast<unsigned long long>(sys->slot_calls(1)),
           static_cast<unsigned long long>(sys->slot_calls(2)), static_cast<unsigned long long>(g_news.load()),
           static_cast<unsigned long long>(g_deletes.load()), groups_text(st).c_str(),
           to_string(st.mode.load()), static_cast<unsigned long long>(st.torn.load()),
           static_cast<unsigned long long>(st.held.load()),
           static_cast<unsigned long long>(st.unconfirmed_faults.load()));
      line("world screen=%lld lobby=%lld role=%lld player_set=%lld chars=%lld dead=%lld near_param=%lld level=%lld "
           "runes=%lld hp=%lld/%lld slot=%lld play_ms=%lld place=%lld hour=%lld minute=%lld hud=%lld subtitles=%lld "
           "boss_bars=%lld gaps=%lld published=%llu dropped=%llu full=%llu",
           static_cast<long long>(summary.screen.load()), static_cast<long long>(summary.lobby.load()),
           static_cast<long long>(summary.role.load()), static_cast<long long>(summary.player_set.load()),
           static_cast<long long>(summary.chars.load()), static_cast<long long>(summary.dead_chars.load()),
           static_cast<long long>(summary.near_param.load()), static_cast<long long>(summary.level.load()),
           static_cast<long long>(summary.runes.load()), static_cast<long long>(summary.hp.load()),
           static_cast<long long>(summary.max_hp.load()), static_cast<long long>(summary.slot.load()),
           static_cast<long long>(summary.play_ms.load()), static_cast<long long>(summary.place.load()),
           static_cast<long long>(summary.hour.load()), static_cast<long long>(summary.minute.load()),
           static_cast<long long>(summary.hud.load()), static_cast<long long>(summary.subtitles.load()),
           static_cast<long long>(summary.boss_bars.load()), static_cast<long long>(summary.gap.load()),
           static_cast<unsigned long long>(summary.published.load()),
           static_cast<unsigned long long>(summary.dropped.load()), static_cast<unsigned long long>(summary.full.load()));
      line("stores flag_version=%llu flag_bits=0x%llX flag_valid=0x%llX texts=%llu text_named=%llu text_empty=%llu "
           "params=%llu param_name_id=%llu data_ready=%llu playthroughs=%llu name_len=%llu trips=%llu trip_groups=0x%llX "
           "slots=%s",
           static_cast<unsigned long long>(summary.flag_version.load()),
           static_cast<unsigned long long>(summary.flag_bits.load()),
           static_cast<unsigned long long>(summary.flag_valid.load()),
           static_cast<unsigned long long>(summary.texts.load()), static_cast<unsigned long long>(summary.text_named.load()),
           static_cast<unsigned long long>(summary.text_empty.load()), static_cast<unsigned long long>(summary.params.load()),
           static_cast<unsigned long long>(summary.param_name_id.load()),
           static_cast<unsigned long long>(summary.data_ready.load()),
           static_cast<unsigned long long>(summary.playthroughs.load()),
           static_cast<unsigned long long>(summary.name_len.load()), static_cast<unsigned long long>(summary.trips.load()),
           static_cast<unsigned long long>(summary.trip_groups.load()), slots.c_str());
    }
    return DWORD{0};
  });
}

}  // namespace

// The loader's call (ARCH §3.1): one thread started, nothing else under the loader lock; detach does nothing (R14).
BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, FALSE, [&] {
    if (reason == DLL_PROCESS_ATTACH) {
      DisableThreadLibraryCalls(instance);
      HANDLE t = CreateThread(nullptr, 0, t1, nullptr, 0, nullptr);
      if (t != nullptr) CloseHandle(t);
    }
    return TRUE;
  });
}
