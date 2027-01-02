// The task (task.hpp; ARCH §3.2, §6.4, §7.3): the trampoline's body call, the one place in en-gal that issues the game
// thread's token (R1's CI grep allows GameThread::issue here and in en-tools' replay alone), the cadence with its
// throttle, the first tick, phase A, and registration.
#include "en/gal/task.hpp"

#include <algorithm>
#include <array>
#include <cstring>

#include "en/proto/ffi_guard.hpp"

namespace en::gal {

using proto::GameThread;

void run_task(TaskBody& body, const FrameCtx& frame) noexcept {
  if (proto::tripped(proto::Component::Task)) return;  // an exception escaped once: inert for the session (R3)
  proto::ffi_guard(proto::Component::Task, [&] {
    const GameThread gt = GameThread::issue();
    body.run(gt, frame);
  });
}

void look_task(TaskBody& body, const FrameCtx& frame) noexcept {
  if (proto::tripped(proto::Component::Task)) return;
  proto::ffi_guard(proto::Component::Task, [&] {
    const GameThread gt = GameThread::issue();
    body.look(gt, frame);
  });
}

TaskOptions own_thread_options() noexcept {
  TaskOptions o;
  o.provider = FrameProvider::OwnThread;
  o.period_us = 100'000;            // about ten snapshots a second
  o.throttled_period_us = 200'000;  // five while throttled
  o.torn_steps = 2;                 // some 33 and 67 ms after the first, still within the period
  o.look_us = 2'000;                // a few looks in each of the game's frames, at 120 of them a second too
  return o;
}

BackendOptions own_thread_backend(const BackendOptions& base) noexcept {
  BackendOptions o = base;
  o.steady = true;
  // Room for the fullest reading there is. The default was set for the game's own frame: a flag frame alone walks the
  // game's tree of 11,928 groups once for each group watched, some 500 copies, and a budget spent drops the reading,
  // whose gap shuts the gate for five seconds. With everything as large as the game's the fullest reading measured took
  // 1,358 copies and 101 KiB, and with the deepest tree there can be it would be some 2,300. No reading is slower for
  // the room: the proofs, which take what is left, stop at a share of their own.
  o.budget = ReadBudget{4096, 1u << 20};
  // Ten readings a second: three seconds of what can't be, half a minute of a world, half a second of the same name.
  o.test_misses = 30;
  o.world_readings = 300;
  o.same_identity = 5;
  return o;
}

std::uint64_t ReaderLoop::step() noexcept {
  const std::uint64_t now = sys_.now_us();
  const std::uint64_t dt = last_us_ == 0 || now < last_us_ ? 0 : now - last_us_;
  const FrameCtx frame{now, static_cast<std::uint32_t>(dt > 0xFFFF'FFFFu ? 0xFFFF'FFFFu : dt)};
  // A clock that went back is no reason to wait.
  if (last_us_ == 0 || now >= due_us_ || now < last_us_) {
    last_us_ = now;
    due_us_ = now + tick_us_;
    ++steps_;
    run_task(body_, frame);
  } else {
    look_task(body_, frame);
  }
  const std::uint64_t done = sys_.now_us();
  const std::uint64_t look = body_.look_us();
  std::uint64_t wait = done + 1'000 >= due_us_ ? 1'000 : due_us_ - done;
  if (look != 0) wait = std::min(wait, std::max<std::uint64_t>(look, 1'000));
  return wait;
}

const char* to_string(TaskState s) noexcept {
  switch (s) {
    case TaskState::Registered: return "registered";
    case TaskState::PhaseA: return "phase_a";
    case TaskState::Running: return "running";
    case TaskState::Inert: return "inert";
  }
  return "registered";
}

const char* to_string(InertWhy w) noexcept {
  switch (w) {
    case InertWhy::None: return "none";
    case InertWhy::GroupMismatch: return "group_mismatch";
    case InertWhy::PhaseA: return "phase_a";
    case InertWhy::Structural: return "structural";
    case InertWhy::Tripped: return "tripped";
  }
  return "none";
}

GalTask::GalTask(SysLayer& sys, const Discovery& discovery, TaskIo& io, const TaskOptions& options,
                 const BackendOptions& backend)
    : sys_(sys), d_(discovery), io_(io), opts_(options), backend_(sys, discovery, backend) {}

void GalTask::go_inert(InertWhy why) noexcept {
  backend_.make_inert();
  status_.inert_why.store(why, std::memory_order_relaxed);
  status_.state.store(TaskState::Inert, std::memory_order_release);
}

void GalTask::run(const GameThread& gt, const FrameCtx& frame) {
  const TaskState state = status_.state.load(std::memory_order_relaxed);
  if (state == TaskState::Inert) return;  // after one load: zero reads (L1)
  status_.invocations.fetch_add(1, std::memory_order_relaxed);
  const std::uint64_t t0 = sys_.now_us();
  switch (state) {
    case TaskState::Registered: {
      // The first tick: the group at the layout's index must carry the layout's name (ARCH §3.2's FirstTick).
      status_.first_tick_us.store(frame.qpc_now_us, std::memory_order_relaxed);
      const GroupCheck check = backend_.first_tick(gt, opts_.provider == FrameProvider::GameTask);
      status_.group_ok.store(check.ok, std::memory_order_relaxed);
      if (check.found_at) status_.group_found_at.store(static_cast<std::int32_t>(*check.found_at), std::memory_order_relaxed);
      last_us_ = frame.qpc_now_us;
      if (!check.ok) {
        go_inert(InertWhy::GroupMismatch);
        return;
      }
      status_.state.store(TaskState::PhaseA, std::memory_order_release);
      break;
    }
    case TaskState::PhaseA: {
      const PhaseA r = backend_.phase_a(gt);
      last_us_ = frame.qpc_now_us;
      flush(gt);
      if (r == PhaseA::Failed) {
        go_inert(InertWhy::PhaseA);
        return;
      }
      if (r == PhaseA::Passed) {
        (void)io_.push_lifecycle(proto::Lifecycle{proto::Lifecycle::DataReady{d_.profile().key(), backend_.probe(gt)}});
        status_.state.store(TaskState::Running, std::memory_order_release);
      }
      break;
    }
    case TaskState::Running:
      tick_running(gt, frame);
      break;
    case TaskState::Inert:
      return;
  }
  for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
    status_.groups[g].store(backend_.book().state(static_cast<proto::Group>(g)), std::memory_order_relaxed);
  }
  status_.task_us.record(sys_.now_us() - t0);
}

void GalTask::tick_running(const GameThread& gt, const FrameCtx& frame) {
  // Commands first: at most 16 an invocation (ARCH §7.2).
  for (std::uint32_t n = 0; n < opts_.max_commands && io_.pop_command(cmd_); ++n) {
    status_.commands.fetch_add(1, std::memory_order_relaxed);
    const auto applied = backend_.apply(gt, cmd_);
    if (!applied) {
      // A watch list the backend could not take goes back to the core with the retired ones: never freed here (C5).
      if (auto* w = std::get_if<proto::GameCommand::SetWatchFlags>(&cmd_.payload); w != nullptr && w->ids) {
        auto ids = std::move(w->ids);
        if (!io_.retire(ids)) {
          const auto room = std::find_if(holdback_.begin(), holdback_.end(), [](const auto& h) { return !h; });
          if (room != holdback_.end()) *room = std::move(ids);
        }
      }
    }
  }
  // The render feed while the core tracks anyone (ARCH §7.4): every invocation, or on the looks' own beat.
  if (opts_.look_us != 0) {
    look(gt, frame);
  } else if (!backend_.tracked().empty() && backend_.render_feed(gt, backend_.tracked(), feed_)) {
    give(frame);
  }
  // R10: time-based cadence. A hitch counts for at most 1 s, and at most one snapshot is built an invocation.
  const std::uint64_t now = frame.qpc_now_us;
  const std::uint64_t dt = std::min<std::uint64_t>(now >= last_us_ ? now - last_us_ : 0, opts_.max_dt_us);
  last_us_ = now;
  acc_us_ += dt;
  const std::uint64_t period = throttled_ ? opts_.throttled_period_us : opts_.period_us;
  if (acc_us_ >= period) {
    acc_us_ = std::min(acc_us_ - period, period);
    talk();
    wares();
    build(gt, frame);
    talk();
    wares();
  }
  flush(gt);
  if (backend_.inert()) {
    go_inert(InertWhy::Structural);
  } else {
    io_.after_step(gt, backend_, now);
  }
}

void GalTask::give(const FrameCtx& frame) {
  feed_.seq = status_.render_feeds.fetch_add(1, std::memory_order_relaxed) + 1;
  feed_.qpc_us = frame.qpc_now_us;
  given_us_ = frame.qpc_now_us;
  others_since_us_ = 0;
  io_.push_render(feed_);
}

std::uint64_t GalTask::look_us() const noexcept {
  return status_.state.load(std::memory_order_relaxed) == TaskState::Running && !backend_.tracked().empty()
             ? opts_.look_us
             : 0;
}

// A feed for each frame of the game's: it moves the camera once in one, so the camera is the clock. Whatever else has
// moved goes with it, or by itself after a while where the camera stands still.
void GalTask::look(const GameThread& gt, const FrameCtx& frame) {
  if (look_us() == 0) return;
  const std::uint64_t t0 = sys_.now_us();
  const auto camera = [](const proto::RenderFeed& a, const proto::RenderFeed& b) {
    return a.camera_ok == b.camera_ok && a.view == b.view && a.fov_rad == b.fov_rad && a.aspect == b.aspect;
  };
  const std::uint64_t now = frame.qpc_now_us;
  if (backend_.render_feed(gt, backend_.tracked(), seen_)) {
    bool due = given_us_ == 0 || now < given_us_ || now - given_us_ >= opts_.rest_us;
    if (!due && !camera(seen_, feed_)) {
      // The game writes it while we read: one that isn't the same twice is half of each, and is looked at again.
      due = backend_.render_feed(gt, backend_.tracked(), again_).has_value() && camera(seen_, again_);
      if (!due) status_.looks_torn.fetch_add(1, std::memory_order_relaxed);
      if (due) turned_us_ = now;
    } else if (!due && !(seen_.heads == feed_.heads && seen_.self == feed_.self && seen_.self_ok == feed_.self_ok &&
                         seen_.figure == feed_.figure)) {
      if (others_since_us_ == 0) others_since_us_ = now;
      due = now - others_since_us_ >= opts_.others_us && now - turned_us_ >= opts_.still_us;
    }
    if (due) {
      feed_ = seen_;
      give(frame);
    }
  }
  status_.looks.fetch_add(1, std::memory_order_relaxed);
  status_.look_us.record(sys_.now_us() - t0);
}

// The talk's channel: what a reading told goes out, and the next ask goes in once the one before is answered.
void GalTask::talk() noexcept {
  const auto told = backend_.talk_told();
  while (talk_told_ < told.size() && io_.push_talk(told[talk_told_])) ++talk_told_;
  if (talk_told_ < told.size()) return;  // the channel is full: the rest goes out at the next reading
  if (!told.empty()) backend_.talk_taken();
  talk_told_ = 0;
  if (!backend_.talk_busy() && io_.pop_talk(talk_ask_) && backend_.ask_talk(talk_ask_)) {
    status_.talk_asks.fetch_add(1, std::memory_order_relaxed);
  }
}

// The wares' channel, in the same way.
void GalTask::wares() noexcept {
  const auto told = backend_.wares_told();
  while (wares_told_ < told.size() && io_.push_wares(told[wares_told_])) ++wares_told_;
  if (wares_told_ < told.size()) return;
  if (!told.empty()) backend_.wares_taken();
  wares_told_ = 0;
  if (!backend_.wares_busy() && io_.pop_wares(wares_ask_) && backend_.ask_wares(wares_ask_)) {
    status_.wares_asks.fetch_add(1, std::memory_order_relaxed);
  }
}

void GalTask::build(const GameThread& gt, const FrameCtx& frame) {
  proto::WorldSnapshot* snap = io_.begin_snapshot();
  if (snap == nullptr) {
    status_.no_slot.fetch_add(1, std::memory_order_relaxed);
    gap_ = true;
    return;
  }
  ++seq_;
  const bool flag_frame = opts_.flag_frame_every != 0 && seq_ % opts_.flag_frame_every == 0;
  backend_.set_flag_frame_due(flag_frame);
  backend_.set_throttled(throttled_);
  const std::uint64_t t0 = sys_.now_us();
  // A reading whose structure changed under it is read again at once, twice at the most: dropped, it would leave a gap,
  // and a gap shuts the gate for five seconds (ARCH §5.1). One held back for its second sighting is not: read again at
  // once, a blip would be its own second sighting.
  std::uint64_t torn = backend_.steady().torn;
  auto built = backend_.snapshot(gt, *snap);
  std::uint64_t last_t0 = t0;
  for (int more = 2; !built && more > 0 && backend_.steady().torn != torn; --more) {
    torn = backend_.steady().torn;
    last_t0 = sys_.now_us();
    built = backend_.snapshot(gt, *snap);
  }
  const bool torn_out = !built && backend_.steady().torn != torn;
  const std::uint64_t done = sys_.now_us();
  const std::uint64_t us = done - t0;
  status_.build_us.record(us);
  // The throttle (R10): three slow builds in a row halve the rate and the cap; 60 s of builds all within the bound end
  // it. It asks how long one reading takes on this PC, so a step's last one alone counts, and none of a step torn to the
  // end: read again and again, a busy moment of the game's would pass for a slow PC, and slow the reader for a minute.
  if (torn_out) {
    // Neither slow nor calm.
  } else if (done - last_t0 > opts_.slow_build_us) {
    calm_since_us_ = frame.qpc_now_us;
    if (++slow_in_row_ >= opts_.slow_builds_to_throttle && !throttled_) {
      throttled_ = true;
      status_.throttle_entries.fetch_add(1, std::memory_order_relaxed);
    }
  } else {
    slow_in_row_ = 0;
    if (throttled_ && frame.qpc_now_us - calm_since_us_ >= opts_.calm_to_unthrottle_us) throttled_ = false;
  }
  status_.throttled.store(throttled_, std::memory_order_relaxed);
  status_.mode.store(backend_.last_mode(), std::memory_order_relaxed);
  status_.vtable_skips.store(backend_.vtable_skips(), std::memory_order_relaxed);
  status_.objects.store(backend_.objects(), std::memory_order_relaxed);
  const auto odd = [](std::optional<std::uint32_t> n) { return n ? 1ull << 32 | *n : 0ull; };
  status_.odd_screen.store(odd(backend_.odd_screen()), std::memory_order_relaxed);
  status_.odd_hud.store(odd(backend_.odd_hud()), std::memory_order_relaxed);
  std::uint32_t in_world = 0;
  for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
    in_world |= backend_.passed_in_world(static_cast<proto::Group>(g)) ? 1u << g : 0u;
  }
  status_.in_world.store(in_world, std::memory_order_relaxed);
  status_.torn.store(backend_.steady().torn, std::memory_order_relaxed);
  status_.held.store(backend_.steady().held, std::memory_order_relaxed);
  status_.flags_short.store(backend_.flags_short(), std::memory_order_relaxed);
  status_.odd_slots.store(backend_.odd_slots(), std::memory_order_relaxed);
  for (std::size_t i = 0; i < kJointLooks; ++i) {
    status_.joint_looks[i].store(backend_.joint_looks()[i], std::memory_order_relaxed);
  }
  for (std::size_t i = 0; i < kJointSeen.size(); ++i) {
    status_.joint_seen[i].store(backend_.joint_seen()[i], std::memory_order_relaxed);
  }
  for (std::size_t i = 0; i < kFigureLooks; ++i) {
    status_.figure_looks[i].store(backend_.figure_looks()[i], std::memory_order_relaxed);
  }
  for (std::size_t i = 0; i < 2; ++i) status_.view_ends[i].store(backend_.view_ends()[i], std::memory_order_relaxed);
  status_.unconfirmed_faults.store(backend_.steady().unconfirmed, std::memory_order_relaxed);
  snap->seq = seq_;
  snap->mono_ms = frame.qpc_now_us / 1000;
  snap->build = d_.profile().key();
  snap->gap = gap_;
  snap->health.task_us_last = static_cast<std::uint32_t>(std::min<std::uint64_t>(us, 0xFFFF'FFFF));
  snap->health.task_us_p99 =
      static_cast<std::uint32_t>(std::min<std::uint64_t>(status_.task_us.percentile_us(990), 0xFFFF'FFFF));
  if (built) {
    later_ = 0;
    gap_ = false;
    status_.snapshots.fetch_add(1, std::memory_order_relaxed);
    if (snap->flags) status_.flag_frames.fetch_add(1, std::memory_order_relaxed);
    if (backend_.last_mode() == ReadMode::Loading) status_.loading_only.fetch_add(1, std::memory_order_relaxed);
    if (backend_.last_mode() == ReadMode::Dormant) status_.dormant.fetch_add(1, std::memory_order_relaxed);
    io_.end_snapshot(true);
  } else if (torn_out && later_ < opts_.torn_steps) {
    // Torn each time it was read: what the game is changing takes longer than three readings, so the next step reads
    // again, not the next period, and nothing is said to be lost while it does.
    ++later_;
    --seq_;  // the same reading, its turn for the flags with it
    acc_us_ = throttled_ ? opts_.throttled_period_us : opts_.period_us;
    status_.put_off.fetch_add(1, std::memory_order_relaxed);
    io_.end_snapshot(false);
  } else {
    // Abandoned (the budget, or a structural fault): the next one carries gap (ARCH §6.5).
    later_ = 0;
    gap_ = true;
    status_.abandoned.fetch_add(1, std::memory_order_relaxed);
    io_.end_snapshot(false);
  }
}

void GalTask::flush(const GameThread&) {
  proto::Lifecycle l;
  while (backend_.pop_lifecycle(l)) {
    if (const auto* t = std::get_if<proto::Lifecycle::GroupTripped>(&l.payload)) {
      status_.whys[static_cast<std::size_t>(t->group)].store(backend_.book().why(t->group), std::memory_order_release);
    }
    (void)io_.push_lifecycle(l);
  }
  for (auto& h : holdback_) {
    if (h && !io_.retire(h)) return;
  }
  while (auto list = backend_.take_retired()) {
    if (!io_.retire(list)) {
      const auto room = std::find_if(holdback_.begin(), holdback_.end(), [](const auto& h) { return !h; });
      if (room == holdback_.end()) return;  // the backend keeps the rest until the ring drains
      *room = std::move(list);
    }
  }
}

proto::Expected<void, SysError> install_task(SysLayer& sys, const Discovery& discovery, TaskBody& body) {
  const auto& task = discovery.layout().task();
  const auto function = discovery.address(roles::Item::RegisterTask);
  const auto hub_static = discovery.address(roles::Item::TaskHub);
  if (!task || task->partial || !function || !hub_static) return proto::Unexpected{SysError::BadShape};
  // The hub's instance, from its static: a read of the image's own data section, on T1 (ARCH §1.2).
  std::array<std::byte, 8> bytes{};
  const std::uint64_t rva = *hub_static - discovery.module_base();
  if (!sys.image().read(rva, bytes)) return proto::Unexpected{SysError::Unreadable};
  std::uint64_t instance = 0;
  std::memcpy(&instance, bytes.data(), sizeof instance);
  if (instance == 0) return proto::Unexpected{SysError::Unreadable};
  const TaskShape shape{task->vtable_slots, task->run_slot, task->object_size, task->group_index, task->register_abi};
  const auto called = sys.register_task(*function, instance, shape, body);  // what it answers is R1's alone
  if (!called) return proto::Unexpected{called.error()};
  return {};
}

}  // namespace en::gal
