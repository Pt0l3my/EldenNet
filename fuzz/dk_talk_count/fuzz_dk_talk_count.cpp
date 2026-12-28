// The counts over talk scripts (en/dk/talk_count.hpp), over arbitrary bytes taken for two scripts at once: the sums hold
// together, no number of an answer that is told is larger than 100, and no number of a row is told at all. The
// same for the steps of a few kinds (en/dk/talk_named.hpp), and for the ways to them (en/dk/talk_ways.hpp).
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "en/dk/talk.hpp"
#include "en/dk/talk_count.hpp"
#include "en/dk/talk_leads.hpp"
#include "en/dk/talk_named.hpp"
#include "en/dk/talk_ways.hpp"

namespace {

void check(bool right) {
  if (!right) std::abort();
}

bool a_row(std::int64_t n) { return n >= 0 && n < 300 && n % 11 != 10; }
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
  // As the game's own frame wants it, or else a script never comes to the talk's key and what is looked for behind it.
  const TalkNow leads = talk_leads();
  ask.leads.answers = leads.answers, ask.leads.clocks = leads.clocks, ask.leads.parts = leads.parts;
  ask.fixed = {{6000, false}, {6001, true}};
  const TalkCountLimits limits{
      .max_questions = 6, .max_followed = 2, .max_together = 20, .max_sought = 40, .max_run = 20'000, .max_work = 3'000'000,
      .max_seek = 1'000'000};
  const TalkCount c = count_talks(talks, ask, limits);

  check(c.scripts == 2 && c.calls == 2 * talk->calls().size());
  check(c.work <= limits.max_work + limits.max_seek + 4 * limits.max_run);  // a run more of each script, for what it stops at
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
  for (const auto& x : c.compared) check(x.with == TalkCount::kLarger || x.with == TalkCount::kPart || small(x.with));
  for (const auto& f : c.fits) check(f.choice < 2 && f.offered <= f.compared);
  for (const auto& a : c.answers) check(small(a.with) && a.lines <= a.runs && a.on <= a.runs);
  for (const auto& s : c.stirs) check(small(s.with) && s.scripts <= s.asked && s.on <= s.asked && s.followed <= limits.max_followed);
  std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> halted;
  for (const auto& x : c.near) {
    check(x.n[0] == 2 && x.n[1] + x.n[2] + x.n[3] <= x.n[0]);  // the two are alike
    check(x.with >= TalkCount::kOther && (x.with <= 100 || x.what == TalkCount::Near::What::Calls));
    check(x.what != TalkCount::Near::What::Steps || (x.of >= 0 && x.of <= TalkCount::kNoWay));
  }
  for (const auto& h : c.halts) {
    check((h.stir <= limits.max_followed || h.stir == TalkCount::kBehind) && h.flags < kTalkFlagWays && h.spoke <= h.scripts);
    halted[{h.stir, h.flags}] += h.scripts;
  }
  for (const auto& s : c.said) {
    const std::uint32_t runs = s.none + s.one + s.few + s.many;
    check(halted[{s.stir, s.flags}] == runs);
    check(s.stir == TalkCount::kBehind ? runs % 2 == 0 : runs == 2);  // behind a choice one for each answer, of two alike
  }

  const std::vector<StepKind> kinds{{1, 5}, {1, 6}, {5, 7}, {1, 11}, {1, 7}, {2, 6}};  // what speaks, sets or offers is no use
  const NamedSteps named =
      find_named_steps(talks, {.kinds = kinds, .rows = rows, .texts = {}, .people = people, .leads = ask.leads}, 1'000'000);
  check(named.scripts == 0 || named.scripts == 2 || (named.scripts == 1 && named.cut_short));
  for (const auto& [step, scripts, times] : named.steps) {
    check(step.turn == 1 && !step.another && step.person == 1 && times >= scripts);  // both scripts are theirs, and alike
    check(scripts == 2 || (scripts == 1 && named.cut_short));
    for (std::size_t n = 0; n < NamedStep::kNumbers; ++n) {
      check(!step.numbers[n] || !a_row(*step.numbers[n]));
      check(!step.numbers[n] || (step.held >> n & 1) == 0);
    }
  }

  const std::vector<std::int64_t> questions{2, 15, 22};
  const TalkWaysFound found = find_talk_ways(talks,
                                             {.steps = std::span(kinds).first(2),
                                              .questions = questions,
                                              .behind = kinds,
                                              .rows = rows,
                                              .texts = {},
                                              .people = std::span(people).first(1),
                                              .leads = ask.leads},
                                             1'000'000);
  check(found.scripts <= 2);
  for (const auto& [way, scripts, times] : found.ways) {
    const bool none = way.step == StepKind{0, 0};
    check(scripts == 1 && times >= 1 && way.another == (way.person == 0) && (none || way.step == StepKind{1, 6}));
    for (const auto& n : way.numbers) check(!n || (!none && !a_row(*n)));
    check(way.asks.size() <= TalkWay::kMostAsks);
    bool named_one = way.left_out != 0;
    std::set<std::uint32_t> flags;
    for (const WayAsk& a : way.asks) {
      named_one |= a.question == 2 || a.question == 22;
      if (a.question == 15) flags.insert(a.flag);
      check(a.question == 15 || a.flag == 0);
      check(a.number != WayAsk::Number::Whole || a.how == WayAsk::How::TooMany || !a_row(a.with) || a.with <= 1);
      check(a.with == 0 || a.number == WayAsk::Number::Whole || a.number == WayAsk::Number::Thousandths);
    }
    check(flags.size() <= TalkWay::kMostFlags);
    check(named_one || (!way.another && !none));  // what is told of others' scripts stands by a named question
  }
  return 0;
}
