// The counts over talk scripts (en/dk/talk_count.hpp), over arbitrary bytes taken for two scripts at once: the sums hold
// together, no number of an answer that is told is larger than 100, and no number of a row is told at all.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numeric>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/talk.hpp"
#include "en/dk/talk_count.hpp"

namespace {

void check(bool right) {
  if (!right) std::abort();
}

bool small(std::int32_t with) { return with >= 0 && with <= 100; }

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  using namespace en::dk;
  constexpr TalkLimits kLimits{.max_machines = 64, .max_states = 512, .max_branches = 1024, .max_calls = 1024};
  const auto talk = Talk::open(std::as_bytes(std::span(data, size)), kLimits);
  if (!talk) return 0;
  std::vector<std::int32_t> rows(300);
  std::iota(rows.begin(), rows.end(), 0);
  std::erase_if(rows, [](std::int32_t r) { return r % 11 == 10; });
  const std::vector<TalkToCount> talks{{1, &*talk}, {2, &*talk}};
  const std::vector<PersonsTalk> people{{1, 1}, {1, 2}, {2, 3}};
  TalkCountAsk ask;
  ask.rows = rows, ask.texts = rows, ask.people = people;
  ask.leads.says_bank = 1, ask.leads.says_kind = 5, ask.leads.if_bank = 5;
  ask.leads.choices = {{3, 1, 7, 8, {}}, {4, 1, 9, 0, {1, 2}}};
  ask.fixed = {{6000, false}, {6001, true}};
  const TalkCountLimits limits{.max_questions = 6, .max_followed = 2, .max_run = 20'000, .max_work = 1'000'000};
  const TalkCount c = count_talks(talks, ask, limits);

  check(c.scripts == 2 && c.calls == 2 * talk->calls().size() && c.work <= limits.max_work);
  check(c.rows == rows.size() && c.silent <= c.rows && c.silent + c.shared == c.rows);  // both speak the same rows
  check(c.spoken.of.empty() && c.spoken.within <= c.spoken.starts);
  check(std::accumulate(c.spoken.runs.begin(), c.spoken.runs.end(), 0u) == c.spoken.starts);
  check(c.people.size() == 3 && c.people[0] == c.people[1] && c.people[2] == TalkCount::Own::NoTalk);
  check(c.people[0] == TalkCount::Own::NoRow || c.people[0] == TalkCount::Own::Persons);
  for (const auto& k : c.kinds) check(k.scripts == 2 && k.times >= 2 && k.least <= k.most);
  for (const auto& n : c.numbers) {
    check(n.place >= 1 && n.place <= 8 && n.rows <= n.known && n.texts <= n.known && n.small <= n.known);
  }
  for (const auto& q : c.questions) check(q.scripts == 2 && q.least <= q.most && q.before <= 2);
  for (const auto& x : c.compared) check(x.with == TalkCount::kLarger || small(x.with));
  for (const auto& f : c.fits) check(f.choice < 2 && f.offered <= f.compared);
  for (const auto& a : c.answers) check(small(a.with) && a.lines <= a.runs && a.on <= a.runs);
  for (const auto& s : c.stirs) check(small(s.with) && s.scripts <= s.asked && s.followed <= limits.max_followed);
  std::vector<std::uint32_t> halted(3 * kTalkFlagWays);
  for (const auto& h : c.halts) {
    check(h.stir <= limits.max_followed && h.flags < kTalkFlagWays && h.spoke <= h.scripts);
    halted[h.stir * kTalkFlagWays + h.flags] += h.scripts;
  }
  for (const auto& s : c.said) check(s.none + s.one + s.few + s.many == 2 && halted[s.stir * kTalkFlagWays + s.flags] == 2);
  return 0;
}
