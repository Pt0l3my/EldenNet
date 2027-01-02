#pragma once
// The task (ARCH §3.2's Register and FirstTick, §6.4, §7.3; R10, R11; C13): registration once through the derived
// register_task with its argument registers as data, and the body the trampoline runs on the game thread. Its first
// tick checks the group at the layout's index by name (else inert); phase A's self-tests follow over at most 8 ticks
// (a structural failure: inert); then each invocation drains at most 16 commands, stamps the render feed while the core
// tracks anyone, and builds a snapshot every 250 ms of accumulated monotonic time (500 ms while throttled), never more
// than one an invocation and never in a burst after a hitch, with a flag frame on every fourth. Three builds in a row
// over 0.5 ms throttle it; 60 s with every build at most 0.5 ms end the throttle. Frame counts are never used. Nothing
// it does on the game thread allocates or blocks after warm-up (R6); an inert task returns after one load.
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "en/gal/backend.hpp"
#include "en/gal/discovery.hpp"
#include "en/gal/health.hpp"
#include "en/gal/sys.hpp"
#include "en/proto/command.hpp"
#include "en/proto/lifecycle.hpp"
#include "en/proto/render.hpp"
#include "en/proto/snapshot.hpp"
#include "en/proto/talk_read.hpp"
#include "en/proto/wares_read.hpp"

namespace en::gal {

// The task's channels to the core (ARCH §1.3: C1 to C5), which the DLL wires to its rings and the tests to fakes. Every
// call comes on the game thread; none may block or allocate.
class TaskIo {
 public:
  virtual ~TaskIo() = default;
  virtual bool pop_command(proto::GameCommand& out) noexcept = 0;   // C4
  virtual proto::WorldSnapshot* begin_snapshot() noexcept = 0;      // C1: a preallocated slot, or null when none is free
  virtual void end_snapshot(bool built) noexcept = 0;               // C1: publish it, or drop an abandoned one
  virtual bool push_lifecycle(const proto::Lifecycle& l) noexcept = 0;  // C2; false when full (the core rebuilds)
  // C5: a watch list a newer one replaced. On true the channel has taken it (`list` is left null); false when the ring
  // is full, and the task holds it back for the next tick: it never frees one on the game thread.
  virtual bool retire(std::shared_ptr<const std::vector<std::uint32_t>>& list) noexcept = 0;
  virtual void push_render(const proto::RenderFeed& feed) noexcept = 0;  // C3
  // The talk's asks and what they were told (en/proto/talk_read.hpp; O267): a channel of their own, for the words are
  // the game's, and commands and snapshots are recorded. False: there is none, or no room, and it is told later.
  virtual bool pop_talk(proto::TalkAsk&) noexcept { return false; }
  virtual bool push_talk(const proto::TalkTold&) noexcept { return true; }
  // The same for a merchant's goods (en/proto/wares_read.hpp; O285).
  virtual bool pop_wares(proto::WaresAsk&) noexcept { return false; }
  virtual bool push_wares(const proto::WaresTold&) noexcept { return true; }
  // The end of each invocation of a task that runs, never of an inert one: for a consumer that must look at the game as
  // often as the task does (the lines hidden while EldenNet says them, O267). It waits for nothing and allocates nothing.
  virtual void after_step(const proto::GameThread&, ErBackend&, std::uint64_t /*now_us*/) noexcept {}
};

struct TaskOptions {
  // Who runs the body (sys.hpp): the game's own task, whose first tick checks its group, or a thread of our own,
  // which is in no group. own_thread_options() gives the latter's settings.
  FrameProvider provider = FrameProvider::GameTask;
  std::uint64_t period_us = 250'000;            // 4 Hz
  std::uint64_t throttled_period_us = 500'000;  // 2 Hz
  std::uint64_t max_dt_us = 1'000'000;          // a hitch never counts for more than 1 s
  std::uint64_t slow_build_us = 500;            // a build over this is slow
  std::uint32_t slow_builds_to_throttle = 3;
  std::uint64_t calm_to_unthrottle_us = 60'000'000;
  std::uint32_t max_commands = 16;              // per invocation (ARCH §7.2, impl)
  std::uint32_t flag_frame_every = 4;           // snapshots
  std::uint32_t torn_steps = 0;                 // a reading torn each time is read again at so many steps more
  // The render feed's own beat, for a reader on a thread of our own: 0, a feed at each run and no more. Else the camera
  // and those tracked are looked at so often, and a feed goes out once the game has moved the camera: one for each of
  // its frames, at an even distance, however the runs fall between them (GraceUI's D526; WHY§2119).
  std::uint64_t look_us = 0;
  std::uint64_t still_us = 40'000;  // a camera that hasn't moved for so long is still: then whoever else moves is the clock
  std::uint64_t others_us = 4'000;  // ... this long after they were seen to, past the frame's own writing
  std::uint64_t rest_us = 100'000;  // where nothing moves
};

// The task's and the backend's options for a reader on a thread of our own (proposal 0005 §10; O101 (b)): a snapshot
// about ten times a second (five while throttled), no group to check, and steady reading (backend.hpp).
[[nodiscard]] TaskOptions own_thread_options() noexcept;
[[nodiscard]] BackendOptions own_thread_backend(const BackendOptions& base = {}) noexcept;

enum class TaskState : std::uint8_t {
  Registered,  // waiting for the first tick
  PhaseA,      // the first ticks: phase A's self-tests
  Running,     // reading
  Inert,       // L1: the closure returns at once and reads nothing
};
[[nodiscard]] const char* to_string(TaskState s) noexcept;

enum class InertWhy : std::uint8_t { None, GroupMismatch, PhaseA, Structural, Tripped };
[[nodiscard]] const char* to_string(InertWhy w) noexcept;

// The task's status (C13 and the status block): written on the game thread, read by any.
struct TaskStatus {
  std::atomic<TaskState> state{TaskState::Registered};
  std::atomic<InertWhy> inert_why{InertWhy::None};
  std::atomic<bool> group_ok{false};
  std::atomic<std::int32_t> group_found_at{-1};  // where the layout's group name is, when not at its index
  std::atomic<std::uint64_t> invocations{0};
  std::atomic<std::uint64_t> first_tick_us{0};   // the clock at the first tick
  std::atomic<std::uint64_t> snapshots{0};       // built and published
  std::atomic<std::uint64_t> abandoned{0};       // the budget ran out, or a structural read faulted
  std::atomic<std::uint64_t> no_slot{0};         // C1 had no free slot
  std::atomic<std::uint64_t> flag_frames{0};
  std::atomic<std::uint64_t> loading_only{0};    // snapshots of the lifecycle subset (R11)
  std::atomic<std::uint64_t> dormant{0};
  std::atomic<std::uint64_t> commands{0};
  std::atomic<std::uint64_t> render_feeds{0};
  std::atomic<std::uint64_t> throttle_entries{0};
  std::atomic<bool> throttled{false};
  std::array<std::atomic<proto::GroupState>, proto::kGroupCount> groups{};  // each group's state, after every tick
  std::array<std::atomic<GroupWhy>, proto::kGroupCount> whys{};  // why it is off, before its GroupTripped goes out
  std::atomic<std::uint64_t> objects{0};                         // ErBackend::objects, after every snapshot
  std::atomic<std::uint32_t> in_world{0};                        // the groups that have passed phase B in this world, a bit each
  std::atomic<std::uint64_t> odd_screen{0}, odd_hud{0};          // ErBackend::odd_screen and odd_hud, bit 32 set; 0: none met
  std::atomic<ReadMode> mode{ReadMode::Dormant};  // the last snapshot's
  std::atomic<std::uint64_t> vtable_skips{0};
  // Steady reading (a reader on a thread of our own): readings dropped because the structure changed while they were
  // read, or while a change of the lifecycle waited for its second sighting; and group faults not seen twice running.
  std::atomic<std::uint64_t> torn{0};
  std::atomic<std::uint64_t> held{0};
  std::atomic<std::uint64_t> put_off{0};  // torn each time it was read, and read again at the next step
  std::atomic<std::uint64_t> unconfirmed_faults{0};
  std::atomic<std::uint64_t> flags_short{0};  // flag frames given up for want of budget, their readings standing
  std::atomic<std::uint64_t> odd_slots{0};    // ErBackend::odd_slots
  std::atomic<std::uint64_t> talk_asks{0};    // the talk's, taken up
  std::atomic<std::uint64_t> wares_asks{0};   // and the wares'
  std::array<std::atomic<std::uint64_t>, kJointLooks> joint_looks{};  // ErBackend::joint_looks
  std::array<std::atomic<std::int32_t>, kJointSeen.size()> joint_seen{};  // ErBackend::joint_seen
  std::array<std::atomic<std::uint64_t>, kFigureLooks> figure_looks{};    // ErBackend::figure_looks
  std::array<std::atomic<float>, 2> view_ends{};                          // ErBackend::view_ends
  std::atomic<std::uint64_t> looks{0};        // the camera's, between the runs
  std::atomic<std::uint64_t> looks_torn{0};   // the camera changed while it was read: looked at again
  Histogram task_us;   // every invocation, µs
  Histogram look_us;   // every look, µs
  Histogram build_us;  // every snapshot build, µs
};

class GalTask final : public TaskBody {
 public:
  GalTask(SysLayer& sys, const Discovery& discovery, TaskIo& io, const TaskOptions& options = {},
          const BackendOptions& backend = {});
  GalTask(const GalTask&) = delete;
  GalTask& operator=(const GalTask&) = delete;

  void run(const proto::GameThread& gt, const FrameCtx& frame) override;
  [[nodiscard]] std::uint64_t look_us() const noexcept override;
  void look(const proto::GameThread& gt, const FrameCtx& frame) override;

  [[nodiscard]] const TaskStatus& status() const noexcept { return status_; }
  [[nodiscard]] ErBackend& backend() noexcept { return backend_; }
  [[nodiscard]] const ErBackend& backend() const noexcept { return backend_; }

 private:
  void go_inert(InertWhy why) noexcept;
  void tick_running(const proto::GameThread& gt, const FrameCtx& frame);
  void give(const FrameCtx& frame);  // feed_ out to its channel
  void build(const proto::GameThread& gt, const FrameCtx& frame);
  void talk() noexcept;
  void wares() noexcept;
  void flush(const proto::GameThread& gt);

  SysLayer& sys_;
  const Discovery& d_;
  TaskIo& io_;
  TaskOptions opts_;
  ErBackend backend_;
  TaskStatus status_;
  std::uint64_t last_us_ = 0;
  std::uint64_t acc_us_ = 0;
  std::uint64_t seq_ = 0;
  bool gap_ = false;
  proto::TalkAsk talk_ask_;    // the one taken up last
  std::size_t talk_told_ = 0;  // of the last reading's answers, those the channel has taken
  proto::WaresAsk wares_ask_;
  std::size_t wares_told_ = 0;
  std::uint32_t later_ = 0;  // the steps running at which a torn reading was put off to the next
  std::uint32_t slow_in_row_ = 0;
  bool throttled_ = false;
  std::uint64_t calm_since_us_ = 0;
  std::array<std::shared_ptr<const std::vector<std::uint32_t>>, 4> holdback_{};  // C5's holdback
  proto::GameCommand cmd_;  // the drain's one slot, kept so that taking a command allocates nothing
  proto::RenderFeed feed_;            // as last given
  proto::RenderFeed seen_, again_;    // a look's
  std::uint64_t given_us_ = 0;        // when feed_ was
  std::uint64_t turned_us_ = 0;       // when the camera was last seen to have moved
  std::uint64_t others_since_us_ = 0;  // somebody has moved since, the camera hasn't: when that was seen first
};

// The frame service's own-thread provider (proposal 0005 §9.4, §10; O101 (b)): the loop a thread of EldenNet's own
// runs. Each step runs the body once, as the game's task would be run once a frame, through the same guarded entry
// (run_task, which alone issues the reading thread's token), with the clock's time and the time since the last step.
// Between two steps it lets the body look, as often as the body asks for it (look_task).
// It calls nothing of the game and writes nothing to it. Portable: the DLL owns the thread, the tests step it.
class ReaderLoop {
 public:
  ReaderLoop(SysLayer& sys, TaskBody& body, std::uint64_t tick_us = 33'333) noexcept
      : sys_(sys), body_(body), tick_us_(tick_us < 1'000 ? 1'000 : tick_us) {}
  ReaderLoop(const ReaderLoop&) = delete;
  ReaderLoop& operator=(const ReaderLoop&) = delete;

  // One step: a run when it is due, else a look. Answers how long to wait before the next, in µs: to the next run (the
  // tick less what this one took) or to the next look, whichever comes first, 1 ms at least, so a slow step never starts
  // a burst.
  [[nodiscard]] std::uint64_t step() noexcept;
  [[nodiscard]] std::uint64_t steps() const noexcept { return steps_; }

 private:
  SysLayer& sys_;
  TaskBody& body_;
  std::uint64_t tick_us_;
  std::uint64_t last_us_ = 0;  // the last run's
  std::uint64_t due_us_ = 0;   // the next one's
  std::uint64_t steps_ = 0;
};

// Registers the task (ARCH §3.2's Register): the task hub's instance read from its static through the image, then the
// SysLayer's one call into the game, with the layout's shape and argument registers. Called once, from T1.
[[nodiscard]] proto::Expected<void, SysError> install_task(SysLayer& sys, const Discovery& discovery, TaskBody& body);

}  // namespace en::gal
