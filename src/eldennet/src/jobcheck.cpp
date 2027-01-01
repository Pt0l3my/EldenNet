// A job file's questions and their answers (jobcheck.hpp).
#include "en/shell/jobcheck.hpp"

#include <algorithm>
#include <utility>

namespace en::shell {

namespace job = gal::job;
namespace w = proto::watch;

JobCopy take_job(const std::optional<std::string>& text, const w::Job& told) {
  JobCopy out;
  if (!job::is_job_id(told.id)) {
    out.why = "id";
  } else if (!text) {
    out.why = "file";
  } else if (w::job_sum(*text) != told.sum) {
    out.why = "sum";
  } else if (auto read = job::read_job(*text, job::ReadOptions{told.sheet, told.write}); !read) {
    out.why = "refused";
    out.problems = read.error().size();
  } else if (read->id != told.id) {
    out.why = "id";
  } else {
    out.job = std::move(*read);
  }
  return out;
}

std::array<std::uint32_t, kJobSpans> job_late_ms(const job::JobFile& file) {
  std::array<std::uint32_t, kJobSpans> out{};
  std::uint32_t mark = 0;
  for (std::size_t i = 0; i < file.steps.size(); ++i) {
    if (!file.steps[i].mark) continue;
    if (mark >= out.size()) break;
    std::uint32_t ms = kJobLateMs;
    for (std::size_t j = i + 1; j < file.steps.size() && file.steps[j].wait && !file.steps[j].mark; ++j) {
      ms += file.steps[j].seconds * 1000;
    }
    out[mark++] = ms;
  }
  return out;
}

std::vector<JobTrial> job_trials(const job::JobFile& file) {
  std::vector<JobTrial> out;
  std::uint32_t mark = 0, after_ms = 0;
  for (const job::Step& step : file.steps) {
    const std::uint32_t ms = step.wait ? step.seconds * 1000 : 0;
    if (step.trial != job::Trial::None && mark != 0) {
      out.push_back({step.trial, mark, after_ms, step.wait ? after_ms + ms : kUntilPress});
    }
    after_ms += ms;
    if (step.mark) {
      ++mark;
      after_ms = 0;
    }
  }
  return out;
}

std::uint32_t JobSigns::spans(std::uint32_t marks, std::uint64_t ms) noexcept {
  const std::uint32_t span = std::min(marks, kJobSpans - 1);
  if (span != span_) {
    span_ = span;
    since_ms_ = ms;
  }
  std::uint32_t bits = 1u << span;
  if (span != 0 && ms - since_ms_ <= late_ms_[span - 1]) bits |= 1u << (span - 1);
  return bits;
}

void JobSigns::look(std::uint32_t marks, std::uint64_t ms, bool line, bool bar, bool struck, bool fewer) noexcept {
  const std::uint32_t bits = spans(marks, ms);
  if (line) lines_.fetch_or(bits, std::memory_order_release);
  if (bar) bars_.fetch_or(bits, std::memory_order_release);
  if (struck) blows_.fetch_or(bits, std::memory_order_release);
  if (fewer) fewer_.fetch_or(bits, std::memory_order_release);
}

void JobSigns::points(std::uint32_t marks, std::uint64_t ms, bool player, bool talker) noexcept {
  const std::uint32_t bits = spans(marks, ms);
  if (player) players_.fetch_or(bits, std::memory_order_release);
  if (talker) talkers_.fetch_or(bits, std::memory_order_release);
}

void JobSigns::turned(std::uint32_t marks, std::uint64_t ms, std::uint32_t stage) noexcept {
  const std::uint32_t bits = spans(marks, ms);
  for (std::uint32_t s = 0; s < stage && s < stages_.size(); ++s) stages_[s].fetch_or(bits, std::memory_order_release);
}

JobSigns::Stages JobSigns::stages() const noexcept {
  Stages out{};
  for (std::size_t s = 0; s < out.size(); ++s) out[s] = stages_[s].load(std::memory_order_acquire);
  return out;
}

std::uint32_t job_verdicts(const job::JobFile& file, const JobFacts& facts) {
  std::uint32_t word = 0, mark = 0;
  const auto looked = [](std::span<const std::uint32_t> by, std::uint32_t span) {
    return span < by.size() && by[span] != 0;
  };
  const auto read = [&](std::uint32_t span) {
    return (file.watches.empty() || looked(facts.looks_by, span)) &&
           (file.fields.empty() || looked(facts.fields_by, span));
  };
  for (const job::Step& step : file.steps) {
    if (!step.mark) continue;
    if (++mark > facts.marks || mark > w::kGatherMarks) break;
    const std::uint32_t span = mark - 1;
    if (span == 0 && facts.marks == 1 && !read(0) && !read(1)) continue;  // the reader is not awake yet: no answer
    const auto answer = [&](const job::Ask& ask) {
      switch (ask.what) {
        case job::Expect::Looks:
          return read(span) || (span == 0 && read(1));
        case job::Expect::Changed:
          return ask.watch < facts.moved.size() && ((facts.moved[ask.watch] >> span) & 1u) != 0;
        case job::Expect::Field:
          return ask.watch < facts.fields.size() && ((facts.fields[ask.watch] >> span) & 1u) != 0;
        case job::Expect::Line:
          return ((facts.lines >> span) & 1u) != 0;
        case job::Expect::Bar:
          return ((facts.bars >> span) & 1u) != 0;
        case job::Expect::Struck:
          return ((facts.blows >> span) & 1u) != 0;
        case job::Expect::Fewer:
          return ((facts.fewer >> span) & 1u) != 0;
        case job::Expect::Player:
          return ((facts.players >> span) & 1u) != 0;
        case job::Expect::Talker:
          return ((facts.talkers >> span) & 1u) != 0;
        case job::Expect::Turned:
        case job::Expect::Marker: {
          // Beside the view's search a marker's stages are a switch's, which come after the view's.
          const std::uint32_t stage = ask.watch + (ask.what == job::Expect::Marker && file.turns ? job::kTurnStages : 0);
          return stage >= 1 && stage <= facts.stages.size() && ((facts.stages[stage - 1] >> span) & 1u) != 0;
        }
      }
      return false;
    };
    const bool yes = ((facts.idle >> span) & 1u) == 0 &&
                     (step.expect.empty() ? answer(job::Ask{}) : std::all_of(step.expect.begin(), step.expect.end(), answer));
    const auto walks = [](const job::Ask& a) {
      return a.what == job::Expect::Player || a.what == job::Expect::Talker || a.what == job::Expect::Turned ||
             a.what == job::Expect::Marker;
    };
    if (!yes && ((facts.open >> span) & 1u) != 0 && std::any_of(step.expect.begin(), step.expect.end(), walks)) continue;
    word = w::with_gathered(word, mark, yes ? w::kGathered : w::kNotGathered);
  }
  return word;
}

}  // namespace en::shell
