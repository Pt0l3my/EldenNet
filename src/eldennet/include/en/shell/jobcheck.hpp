#pragma once
// A job file's questions, answered while the tester still plays (JOB-FILES.md, section 3; Engine's K315): what each
// step with a mark was to gather, and whether it did. Portable, for the round in the game (probe_read.cpp) and its
// tests.
//
// The answer is for the panel alone: a "not gathered" stops nothing and takes no mark away, it tells the tester that
// the step can be done again in the same sitting. It is made anew at each judging, so that what comes a little late
// (a press before the thing itself) still turns a no into a yes: for as long as the waits after the step last, and
// two seconds more, and never into the next step the tester is asked for.
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "en/gal/job_file.hpp"
#include "en/proto/watch.hpp"

namespace en::shell {

inline constexpr std::uint32_t kJobSpans = 16;       // spans between marks: the marks passed, 0 first
inline constexpr std::uint32_t kJobLateMs = 2'000;   // a question stays open so long after its press, at the least

// The job as the round in the game takes it: the copy the launcher put into the run's folder (nothing: it could not be
// read), held to what the launcher told of it in the block, and read by the one reader. `why` is a word for the log:
// "none", "id" (the block names no job, or the file another), "file", "sum" (another file than the launcher read) or
// "refused", with the count of its problems and no word of them.
struct JobCopy {
  std::optional<gal::job::JobFile> job;
  const char* why = "none";
  std::size_t problems = 0;
};
[[nodiscard]] JobCopy take_job(const std::optional<std::string>& text, const proto::watch::Job& told);

// By the mark that ends a span (0 for the first mark): how long after it the span's questions stay open.
[[nodiscard]] std::array<std::uint32_t, kJobSpans> job_late_ms(const gal::job::JobFile& job);

// The steps of a trial (O268), each by the press before it and the milliseconds after that press in which it runs: a
// wait for its time, a step of the tester's until their next press (`to_ms` kUntilPress).
inline constexpr std::uint32_t kUntilPress = 0xFFFFFFFF;
struct JobTrial {
  gal::job::Trial trial = gal::job::Trial::None;
  std::uint32_t mark = 0, from_ms = 0, to_ms = kUntilPress;
  friend constexpr bool operator==(const JobTrial&, const JobTrial&) = default;
};
[[nodiscard]] std::vector<JobTrial> job_trials(const gal::job::JobFile& job);

// Which spans met a talk's line, a foe's bar, a blow that someone near lived through, and an item fewer in the job's list
// of goods, as the reader's thread sees its frames. A sign that is there in a span's first frame came with it from the
// span before: it counts for both.
class JobSigns {
 public:
  void late(const std::array<std::uint32_t, kJobSpans>& ms) noexcept { late_ms_ = ms; }  // before the thread runs
  void look(std::uint32_t marks, std::uint64_t ms, bool line, bool bar, bool struck = false,
            bool fewer = false) noexcept;  // the reader's
  // Whether the points of the player's body are followed, and those of somebody near who can speak; the reader's.
  void points(std::uint32_t marks, std::uint64_t ms, bool player, bool talker) noexcept;
  // The stage that the search for what turns with the view has come to (1 to 5, and a switch's after it to 10, as
  // those of a second marker's, and so on; 0: none yet); the reader's.
  void turned(std::uint32_t marks, std::uint64_t ms, std::uint32_t stage) noexcept;
  using Stages = std::array<std::uint32_t, gal::job::kTurnStages * gal::job::kMaxMarkers>;  // the spans in which each stage had been reached
  [[nodiscard]] Stages stages() const noexcept;
  [[nodiscard]] std::uint32_t lines() const noexcept { return lines_.load(std::memory_order_acquire); }  // any thread
  [[nodiscard]] std::uint32_t bars() const noexcept { return bars_.load(std::memory_order_acquire); }
  [[nodiscard]] std::uint32_t blows() const noexcept { return blows_.load(std::memory_order_acquire); }
  [[nodiscard]] std::uint32_t fewer() const noexcept { return fewer_.load(std::memory_order_acquire); }
  [[nodiscard]] std::uint32_t players() const noexcept { return players_.load(std::memory_order_acquire); }
  [[nodiscard]] std::uint32_t talkers() const noexcept { return talkers_.load(std::memory_order_acquire); }

 private:
  [[nodiscard]] std::uint32_t spans(std::uint32_t marks, std::uint64_t ms) noexcept;  // the bits a sign counts for now
  std::array<std::uint32_t, kJobSpans> late_ms_{};
  std::uint32_t span_ = 0;
  std::uint64_t since_ms_ = 0;  // the first frame of this span
  std::atomic<std::uint32_t> lines_{0}, bars_{0}, blows_{0}, fewer_{0}, players_{0}, talkers_{0};
  std::array<std::atomic<std::uint32_t>, std::tuple_size_v<Stages>> stages_{};
};

// What the round knows when it judges. Bits are by span.
struct JobFacts {
  std::uint32_t marks = 0;                   // seen so far
  std::span<const std::uint32_t> looks_by;   // the tape's looks by span; empty: no tape was made
  std::uint32_t lines = 0, bars = 0, blows = 0, fewer = 0, players = 0, talkers = 0;
  JobSigns::Stages stages{};
  std::uint32_t open = 0;                    // the spans whose late time is not over: a body's walk may still end
  std::span<const std::uint32_t> moved;      // by [[watch]], in the file's order: it read differently (none: no tape)
  std::span<const std::uint32_t> fields;     // by [seek] fields, likewise: it read differently through the table
  std::span<const std::uint32_t> fields_by;  // the looks at the fields by span; empty: no look was taken
  std::uint32_t idle = 0;                    // a trial's steps: it was to change something in this span, and did not
};
// The block's word (watch.hpp's kGather*) for the job's marks passed. A step that asks nothing is asked `looks`.
// `looks`: what the job reads was read in the step's span: the tape where the job has watches, the fields where it names
// some; a job with neither has the round's own watch alone, which runs or the round has stopped. What the survey of the
// tables found is not asked: it is the search's own result, the same whatever the step did, and the round tells it by itself
// (in packages 50 and 51 it was asked, the search found no text, and eight steps done well were said to be not gathered).
// The first press may come before the reader wakes, which it does within about ten seconds of the load: its `looks` are
// answered by the first ones after it, and while there are none the step has no answer, until the next press (package
// 57d: a press a third of a second too early was said to be not gathered).
// A walk through a body takes its time after the press, so a step that asks for a body's points and has none yet has no
// answer either while its span is open; nor has one that asks for a stage of the search for what turns with the view.
[[nodiscard]] std::uint32_t job_verdicts(const gal::job::JobFile& job, const JobFacts& facts);

}  // namespace en::shell
