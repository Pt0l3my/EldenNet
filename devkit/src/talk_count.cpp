#include "en/dk/talk_count.hpp"

#include <algorithm>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>

#include "en/dk/talk_rows.hpp"
#include "talk_calls.hpp"
#include "talk_near.hpp"
#include "talk_through.hpp"
#include "talk_words.hpp"

namespace en::dk {
namespace {

using Numbers = std::span<const std::int32_t>;
using Given = TalkWords::Given;

constexpr std::int64_t kSmall = 100;       // the largest number that is told
constexpr std::uint32_t kPlaces = 8;       // of a call's numbers, that are looked at

bool holds(Numbers sorted, std::int64_t n) {
  return n >= INT32_MIN && n <= INT32_MAX && std::binary_search(sorted.begin(), sorted.end(), static_cast<std::int32_t>(n));
}

// Of a counted value: how many scripts have it.
template <class Key>
using Scripts = std::map<Key, std::uint32_t>;

// The numbers of a script's machines that no call leads to, but for the one that it starts with.
std::set<std::int64_t> parts_of(const Talk& talk, const TalkMachines& machines) {
  std::set<std::int64_t> parts;
  for (const Talk::Machine& m : talk.machines()) parts.insert(m.number);
  if (const auto first = first_machine(talk, machines)) parts.erase(talk.machines()[*first].number);
  for (const Talk::Call& c : talk.calls()) {
    if (const auto m = machines.of(c)) parts.erase(talk.machines()[*m].number);
  }
  return parts;
}

class Kinds {
 public:
  Kinds(const TalkCountAsk& ask, TalkCount& out) : ask_(ask), out_(out) {}

  void take(const Talk& talk) {
    const TalkMachines machines(talk);
    out_.lost += machines.lost();
    out_.calls += static_cast<std::uint32_t>(talk.calls().size());
    std::map<std::pair<std::int32_t, std::int32_t>, TalkCount::Kind> here;
    for (const Talk::Call& c : talk.calls()) {
      if (c.bank == kTalkMachines) continue;
      auto& k = here.try_emplace({c.bank, c.kind}, TalkCount::Kind{c.bank, c.kind, 1, 0, c.numbers.count, 0}).first->second;
      ++k.times, k.least = std::min(k.least, c.numbers.count), k.most = std::max(k.most, c.numbers.count);
    }
    for (const auto& [which, k] : here) {
      auto& all = kinds_.try_emplace(which, TalkCount::Kind{k.bank, k.kind, 0, 0, k.least, 0}).first->second;
      ++all.scripts, all.times += k.times, all.least = std::min(all.least, k.least), all.most = std::max(all.most, k.most);
    }
    std::map<Place, std::set<std::int64_t>> known;
    std::set<Place> unknown;
    std::map<std::int64_t, std::pair<std::uint32_t, std::uint32_t>> asked;
    std::map<std::int64_t, std::set<std::int64_t>> compared;
    std::set<std::int64_t> parted;  // questions held against a number with a part behind the point
    go_through_talk(
        talk, machines,
        [&](std::uint32_t which, const Given& numbers) {
          const Talk::Call& c = talk.calls()[which];
          for (std::uint32_t n = 0; n < numbers.size() && n < kPlaces; ++n) {
            const Place place{c.bank, c.kind, n + 1};
            if (numbers[n]) {
              known[place].insert(*numbers[n]);
            } else {
              unknown.insert(place);
            }
          }
        },
        [&](const TalkWords& words) {
          for (const auto& [question, with] : words.questions) {
            auto& [least, most] = asked.try_emplace(question, with, with).first->second;
            least = std::min(least, with), most = std::max(most, with);
          }
          for (const auto& [question, with] : words.compared) {
            if (with) {
              compared[question].insert(*with);
            } else {
              parted.insert(question);
            }
          }
        });
    const std::set<std::int64_t> parts = parts_of(talk, machines);
    for (const auto& [place, numbers] : known) {
      TalkCount::Number& all = number(place);
      for (const std::int64_t n : numbers) {
        ++all.known, all.rows += holds(ask_.rows, n), all.texts += holds(ask_.texts, n);
        all.small += n >= 0 && n <= kSmall, all.parts += parts.contains(n);
      }
    }
    for (const Place& place : unknown) ++number(place).unknown;
    for (const auto& [question, with] : asked) {
      auto& all = questions_.try_emplace(question, TalkCount::Question{question, 0, with.first, 0, 0}).first->second;
      ++all.scripts, all.least = std::min(all.least, with.first), all.most = std::max(all.most, with.second);
    }
    for (const auto& [question, numbers] : compared) {
      std::set<std::int32_t> told;
      for (const std::int64_t n : numbers) {
        told.insert(n >= 0 && n <= kSmall ? static_cast<std::int32_t>(n) : TalkCount::kLarger);
      }
      for (const std::int32_t n : told) ++compared_[{question, n}];
    }
    for (const std::int64_t question : parted) ++compared_[{question, TalkCount::kPart}];
    fit(known, compared);
  }

  void done() {
    for (const auto& [which, k] : kinds_) out_.kinds.push_back(k);
    for (const auto& [which, n] : numbers_) out_.numbers.push_back(n);
    for (const auto& [which, q] : questions_) out_.questions.push_back(q);
    for (const auto& [what, scripts] : compared_) out_.compared.push_back({what.first, what.second, scripts});
    for (const auto& [which, f] : fits_) out_.fits.push_back(f);
  }

  [[nodiscard]] bool asks(std::int64_t question) const { return questions_.contains(question); }

  // What else than yes or no a question's answer may be: what the scripts hold it against, the most frequent first.
  [[nodiscard]] std::vector<std::int32_t> candidates(std::int64_t question) const {
    std::vector<std::pair<std::uint32_t, std::int32_t>> others;
    for (auto at = compared_.lower_bound({question, 2}); at != compared_.end() && at->first.first == question; ++at) {
      others.emplace_back(at->second, at->first.second);
    }
    std::sort(others.begin(), others.end(),
              [](const auto& a, const auto& b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
    std::vector<std::int32_t> out{0, 1};
    for (std::size_t i = 0; i < others.size() && i < kMostOthers; ++i) out.push_back(others[i].second);
    const bool beyond = compared_.contains({question, TalkCount::kLarger}) || compared_.contains({question, TalkCount::kPart});
    if ((beyond || !others.empty()) && std::find(out.begin(), out.end(), kSmall) == out.end()) out.push_back(kSmall);
    return out;
  }

 private:
  using Place = std::tuple<std::int32_t, std::int32_t, std::uint32_t>;  // a bank, a kind, which number
  static constexpr std::size_t kMostOthers = 4;

  TalkCount::Number& number(const Place& place) {
    const auto& [bank, kind, which] = place;
    return numbers_.try_emplace(place, TalkCount::Number{bank, kind, which, 0, 0, 0, 0, 0}).first->second;
  }

  void fit(const std::map<Place, std::set<std::int64_t>>& known,
           const std::map<std::int64_t, std::set<std::int64_t>>& compared) {
    const auto& choices = ask_.leads.choices;
    for (std::uint32_t c = 0; c < choices.size(); ++c) {
      const TalkChoice& its = choices[c];
      std::set<std::int64_t> offered(its.always.begin(), its.always.end());
      bool there = false;
      const auto take = [&](std::int32_t bank, std::uint32_t place) {
        const auto at = known.find({bank, its.offers, place});
        if (at == known.end()) return;
        there = true;
        if (its.always.empty()) offered.insert(at->second.begin(), at->second.end());
      };
      take(its.offers_bank, 1);
      if (ask_.leads.if_bank != 0 && its.offers_bank == kTalkDoes) take(ask_.leads.if_bank, 2);
      if (!there) continue;
      for (const auto& [question, numbers] : compared) {
        auto& f = fits_.try_emplace({c, question}, TalkCount::Fit{c, question, 0, 0, 0}).first->second;
        ++f.scripts, f.compared += static_cast<std::uint32_t>(numbers.size());
        for (const std::int64_t n : numbers) f.offered += offered.contains(n);
      }
    }
  }

  const TalkCountAsk& ask_;
  TalkCount& out_;
  std::map<std::pair<std::int32_t, std::int32_t>, TalkCount::Kind> kinds_;
  std::map<Place, TalkCount::Number> numbers_;
  std::map<std::int64_t, TalkCount::Question> questions_;
  Scripts<std::pair<std::int64_t, std::int32_t>> compared_;
  std::map<std::pair<std::uint32_t, std::int64_t>, TalkCount::Fit> fits_;
};

std::uint32_t mixed(std::uint32_t flag, std::uint32_t seed) {
  std::uint32_t h = flag * 0x9e37'79b1u + seed * 0x85eb'ca77u;
  h ^= h >> 15, h *= 0x2c1b'3c6du, h ^= h >> 12;
  return h & 7;
}

// Runs every script with the flags in each of the ways, and looks for the answers that its questions need.
class Runs {
 public:
  Runs(std::span<const TalkToCount> talks, const TalkCountAsk& ask, const Kinds& kinds, const TalkCountLimits& limits,
       TalkCount& out)
      : talks_(talks), ask_(ask), kinds_(kinds), limits_(limits), out_(out), left_(limits.max_work) {}

  void all() {
    Answers answers = ask_.leads.answers;
    std::vector<Run> runs;
    for (std::uint32_t t = 0; t < talks_.size(); ++t) {
      for (std::uint32_t way = 0; way < kTalkFlagWays; ++way) runs.push_back(run({t, way, {}}, answers));
    }
    look_for(runs, answers, 0);
    settle(runs, answers);
    tell(runs, 0);
    std::vector<Followed> follow = stir(runs, answers);
    for (std::uint32_t f = 0; f < follow.size(); ++f) {
      look_for(follow[f].runs, follow[f].answers, f + 1);
      tell(follow[f].runs, f + 1);
    }
    if (!follow.empty()) {
      const auto key = std::find_if(follow.begin(), follow.end(), [](const Followed& f) { return f.question == kTalkKeyAsked; });
      behind(key == follow.end() ? follow.front() : *key, TalkCount::kBehind);
      if (key != follow.end()) {
        const std::uint64_t left = std::exchange(left_, 0);
        seek(*key, static_cast<std::uint32_t>(key - follow.begin()) + 1);
        left_ = left;
      }
    }
    for (TalkCount::Question& q : out_.questions) {
      q.before = static_cast<std::uint32_t>(
          std::count_if(before_.begin(), before_.end(), [&](const auto& b) { return b.first == q.question; }));
    }
    out_.work = limits_.max_work - left_ + sought_;
  }

 private:
  using Answers = std::vector<TalkAnswer>;
  struct Of {  // one way through one script
    std::uint32_t talk = 0, way = 0;
    std::vector<std::int64_t> chosen;
  };
  struct Run {
    Of of;
    TalkHalt why = TalkHalt::TooLong;
    std::int64_t asks = 0;
    std::uint32_t lines = 0;
    std::set<std::int64_t> answered;
    std::vector<std::int64_t> offered;
    std::vector<std::uint32_t> out, round;  // as in NextLines
    std::uint32_t before = 0;               // lines before the last thing that the player chose
  };
  struct Followed {
    std::int64_t question = 0;
    std::vector<Run> runs;
    Answers answers;
  };
  struct Score {
    std::uint32_t lines = 0;    // that the runs say more than before
    std::uint32_t louder = 0;   // runs that say more
    std::uint32_t on = 0;       // runs that ask on
    std::uint32_t still = 0;    // of them, those that say nothing more before
    std::uint32_t unclear = 0;  // runs that stop as something isn't read here
    std::uint32_t stuck = 0;    // runs that wait for what never comes
  };

  [[nodiscard]] bool flag(std::uint32_t way, std::uint32_t which) const {
    if (way + 1 != kTalkFlagWays) {
      for (const auto& [fixed, on] : ask_.fixed) {
        if (fixed == which) return on;
      }
    }
    switch (way) {
      case 1: return true;
      case 2: return mixed(which, 1) % 2 == 0;
      case 3: return mixed(which, 2) == 0;
      case 4: return mixed(which, 3) == 0;
      case 5: return mixed(which, 4) != 0;
      default: return false;
    }
  }

  [[nodiscard]] TalkNow now_for(const Of& of, const Answers& answers) const {
    TalkNow now;
    now.says_bank = ask_.leads.says_bank, now.says_kind = ask_.leads.says_kind, now.if_bank = ask_.leads.if_bank;
    now.choices = ask_.leads.choices, now.clocks = ask_.leads.clocks, now.parts = ask_.leads.parts;
    now.flag = [this, way = of.way](std::uint32_t f) -> std::optional<bool> { return flag(way, f); };
    now.answers = answers, now.chosen = of.chosen;
    return now;
  }
  NextLines go(const Of& of, const TalkNow& now) {
    NextLines lines = next_lines(*talks_[of.talk].talk, now, {.max_work = std::min(limits_.max_run, left_)});
    left_ -= std::min(left_, lines.work + 1);
    return lines;
  }

  Run run(Of of, const Answers& answers, std::uint32_t before = 0) {
    Run out;
    out.of = std::move(of), out.before = before;
    if (left_ == 0) return out_.cut_short = true, out;
    const bool last = left_ < limits_.max_run;  // what is left bounds the run
    NextLines lines = go(out.of, now_for(out.of, answers));
    if (last && lines.why == TalkHalt::TooLong) out_.cut_short = true, left_ = 0;
    out.why = lines.why, out.asks = lines.asks, out.lines = static_cast<std::uint32_t>(lines.lines.size());
    out.answered = std::move(lines.answered), out.out = std::move(lines.out), out.round = std::move(lines.round);
    for (const TalkOffer& o : lines.offered) out.offered.push_back(o.answer);
    return out;
  }
  Run again(const Run& r, const Answers& answers) { return run(r.of, answers, r.before); }

  // Behind the choice that a run stops at: one run for each answer.
  void behind(const Followed& from, std::uint32_t stir) {
    std::vector<Run> runs;
    Answers answers = from.answers;
    for (const Run& r : from.runs) {
      if (r.why != TalkHalt::Choice) continue;
      for (const std::int64_t answer : r.offered) {
        Of of = r.of;
        of.chosen.push_back(answer);
        runs.push_back(run(std::move(of), answers, r.lines));
      }
    }
    look_for(runs, answers, stir);
    tell(runs, stir);
  }

  // Until no run stops at a question that wasn't looked at.
  void look_for(std::vector<Run>& runs, Answers& answers, std::uint32_t stir) {
    std::set<std::int64_t> looked;
    for (std::uint32_t turn = 1;; ++turn) {
      std::map<std::int64_t, std::vector<std::uint32_t>> stopped;
      for (std::uint32_t r = 0; r < runs.size(); ++r) {
        if (runs[r].why == TalkHalt::Asks && !looked.contains(runs[r].asks)) stopped[runs[r].asks].push_back(r);
      }
      if (stopped.empty()) return;
      if (left_ == 0 || turn > limits_.max_questions) {
        out_.cut_short = true;
        return;
      }
      const auto most = std::max_element(stopped.begin(), stopped.end(), [](const auto& a, const auto& b) {
        return a.second.size() < b.second.size();
      });
      const std::int64_t question = most->first;
      const std::vector<std::uint32_t> those = most->second;
      looked.insert(question);
      std::optional<Score> best;
      std::vector<Run> kept;
      std::size_t taken = 0;
      answers.push_back({question, 0});
      for (const std::int32_t with : kinds_.candidates(question)) {
        answers.back().with = with;
        std::vector<Run> now;
        Score s;
        for (const std::uint32_t r : those) {
          now.push_back(again(runs[r], answers));
          const Run& n = now.back();
          s.lines += n.lines - std::min(n.lines, runs[r].lines), s.louder += n.lines > runs[r].lines;
          s.on += n.why == TalkHalt::Asks, s.unclear += odd(n.why);
          s.still += n.why == TalkHalt::Asks && n.lines <= runs[r].lines;
          s.stuck += n.why == TalkHalt::Waits;
        }
        out_.answers.push_back({stir, turn, question, with, static_cast<std::uint32_t>(those.size()), s.louder, s.on, false});
        if (best && !better(s, *best, stir == 0)) continue;
        best = s, kept = std::move(now), taken = out_.answers.size() - 1;
      }
      out_.answers[taken].taken = true;
      answers.back().with = out_.answers[taken].with;
      for (std::size_t i = 0; i < those.size(); ++i) runs[those[i]] = std::move(kept[i]);
    }
  }

  static bool at_key(const Run& r) { return r.answered.contains(kTalkKeyAsked); }

  // Two answers that lead on only together leave each of them without a merit. So where scripts don't come to where the
  // talk's key is asked for, which nearly all have, all answers that they were given are tried with one another, on some
  // of the scripts, until nothing better is found.
  void settle(std::vector<Run>& runs, Answers& answers) {
    const Answers alone = answers;
    for (std::uint32_t turn = 0; turn < kMostTurns; ++turn) {
      std::vector<std::uint32_t> stuck;
      std::map<std::int64_t, std::set<std::uint32_t>> asked;
      for (std::uint32_t r = 0; r < runs.size(); ++r) {
        if (at_key(runs[r]) || !kinds_.asks(kTalkKeyAsked)) continue;
        stuck.push_back(r);
        for (const std::int64_t q : runs[r].answered) asked[q].insert(runs[r].of.talk);
      }
      if (stuck.empty() || asked.empty()) break;
      // The questions that most of them ask, as many as can be tried with one another.
      std::vector<std::size_t> which;
      for (std::size_t a = 0; a < answers.size(); ++a) {
        if (asked.contains(answers[a].question)) which.push_back(a);
      }
      std::stable_sort(which.begin(), which.end(), [&](std::size_t a, std::size_t b) {
        return asked[answers[a].question].size() > asked[answers[b].question].size();
      });
      std::vector<std::vector<std::int32_t>> tried;
      std::size_t all = 1;
      for (const std::size_t a : which) {
        const std::vector<std::int32_t> its = kinds_.candidates(answers[a].question);
        if (all * its.size() > limits_.max_together) break;
        all *= its.size(), tried.push_back(its);
      }
      which.resize(tried.size());
      std::vector<std::uint32_t> some;
      const std::size_t most = std::min(stuck.size(), kMostSample);
      for (std::size_t i = 0; i < most; ++i) some.push_back(stuck[i * stuck.size() / most]);
      using Merit = std::array<std::uint32_t, 3>;  // runs that come to the key, that ask on, answers that stay as they were
      const auto merit = [&](const Answers& with, std::uint32_t same) {
        Merit m{0, 0, same};
        for (const std::uint32_t r : some) {
          const Run n = again(runs[r], with);
          m[0] += at_key(n) && n.lines == 0, m[1] += n.why == TalkHalt::Asks;
        }
        return m;
      };
      Merit best = merit(answers, static_cast<std::uint32_t>(which.size()));
      Answers taken = answers;
      for (std::size_t n = 0; n < all && left_ != 0; ++n) {
        Answers with = answers;
        std::uint32_t same = 0;
        for (std::size_t i = 0, rest = n; i < which.size(); rest /= tried[i].size(), ++i) {
          with[which[i]].with = tried[i][rest % tried[i].size()];
          same += with[which[i]].with == answers[which[i]].with;
        }
        const Merit m = merit(with, same);
        if (m > best) best = m, taken = std::move(with);
      }
      if (taken == answers) break;
      std::vector<Run> then;
      std::uint32_t before = 0, now = 0;
      for (const Run& r : runs) then.push_back(again(r, taken)), before += at_key(r), now += at_key(then.back());
      if (now < before) break;
      answers = std::move(taken), runs = std::move(then);
      look_for(runs, answers, 0);
    }
    for (std::size_t a = 0; a < answers.size(); ++a) {
      std::set<std::uint32_t> scripts;
      for (const Run& r : runs) {
        if (r.answered.contains(answers[a].question)) scripts.insert(r.of.talk);
      }
      out_.settled.push_back({answers[a].question, static_cast<std::int32_t>(answers[a].with),
                              static_cast<std::uint32_t>(scripts.size()), a < alone.size() && alone[a].with != answers[a].with});
    }
  }

  // What is asked where a run stays, each script once for the same.
  void tell_stays(const std::vector<Run>& runs, std::uint32_t stir) {
    Stayed all;
    for (const Run& r : runs) {
      if (r.why != TalkHalt::Waits && r.why != TalkHalt::Round) continue;
      if (stir == 0 ? at_key(r) : r.lines > r.before) continue;
      take_stays(r.of.talk, asked_where_it_stays(*talks_[r.of.talk].talk, r.out, r.round), std::nullopt, all);
    }
    tell_stays(all, stir);
  }
  // By where it is asked, the question, what it is held against, and how: the scripts.
  using Stayed = std::map<std::tuple<std::uint32_t, std::int64_t, std::int32_t, std::uint32_t>, std::set<std::uint32_t>>;
  static std::int32_t held_with(std::int64_t question, const std::optional<double>& with) {
    if (!with || question == kAsksFlag) return TalkCount::kOther;
    if (*with != std::floor(*with)) return TalkCount::kPart;
    return *with < 0 || *with > kSmall ? TalkCount::kLarger : static_cast<std::int32_t>(*with);
  }
  static void take_stays(std::uint32_t talk, const std::vector<TalkStay>& stays, std::optional<std::uint32_t> calling, Stayed& all) {
    for (const TalkStay& s : stays) {
      const std::int32_t with = held_with(s.question, s.with);
      all[{calling.value_or(s.calling ? 1U : 0U), s.question, with, column(s.how)}].insert(talk);
    }
  }
  void tell_stays(const Stayed& all, std::uint32_t stir) {
    for (const auto& [what, scripts] : all) {
      const auto& [calling, question, with, column] = what;
      auto* last = out_.stays.empty() ? nullptr : &out_.stays.back();
      if (last == nullptr || last->stir != stir || last->calling != calling || last->question != question || last->with != with) {
        out_.stays.push_back({stir, calling, question, with, {}});
        last = &out_.stays.back();
      }
      last->scripts[column] = static_cast<std::uint32_t>(scripts.size());
    }
  }
  static std::uint32_t column(TalkHow how) {
    switch (how) {
      case TalkHow::Same: return 0;
      case TalkHow::NotSame: return 1;
      case TalkHow::Above:
      case TalkHow::AtLeast: return 2;
      case TalkHow::Below:
      case TalkHow::AtMost: return 3;
      default: return 4;
    }
  }
  static bool odd(TalkHalt why) { return why == TalkHalt::Unclear || why == TalkHalt::Odd || why == TalkHalt::TooLong; }
  static bool better(const Score& a, const Score& b, bool idle) {
    if (idle) {
      // To go on asking comes first: where nobody can ever speak is quiet too, and leads nowhere.
      if (a.still != b.still) return a.still > b.still;
      if (a.unclear != b.unclear) return a.unclear < b.unclear;
      return a.louder < b.louder;  // to wait is what somebody idle does
    }
    if (a.lines != b.lines) return a.lines > b.lines;
    if (a.on != b.on) return a.on > b.on;
    if (a.unclear != b.unclear) return a.unclear < b.unclear;
    return a.stuck < b.stuck;
  }

  // From where nobody does anything, one answer at a time is another one. Gives those after which most scripts speak, or
  // ask what they didn't ask before: a line may well lie behind that. And the talk's key, whatever comes of it.
  std::vector<Followed> stir(const std::vector<Run>& idle, const Answers& answers) {
    struct Stirred {
      std::size_t which;  // in out_.stirs
      std::vector<Run> runs;
      Answers answers;
    };
    std::vector<Stirred> best;
    for (std::size_t a = 0; a < answers.size(); ++a) {
      for (const std::int32_t with : kinds_.candidates(answers[a].question)) {
        if (with == answers[a].with) continue;
        Stirred s{out_.stirs.size(), idle, answers};
        s.answers[a].with = with;
        TalkCount::Stir told{answers[a].question, with, 0, 0, 0, 0, 0};
        std::set<std::uint32_t> asked, louder, on;
        for (std::uint32_t r = 0; r < idle.size(); ++r) {
          if (!idle[r].answered.contains(told.question)) continue;
          asked.insert(idle[r].of.talk);
          s.runs[r] = again(idle[r], s.answers);
          if (s.runs[r].why == TalkHalt::Asks && idle[r].why != TalkHalt::Asks) on.insert(idle[r].of.talk);
          if (s.runs[r].lines <= idle[r].lines) continue;
          louder.insert(idle[r].of.talk), told.lines += s.runs[r].lines - idle[r].lines;
        }
        told.asked = static_cast<std::uint32_t>(asked.size()), told.scripts = static_cast<std::uint32_t>(louder.size());
        told.on = static_cast<std::uint32_t>(on.size());
        out_.stirs.push_back(told);
        // The talk's key is always followed: that it brings no line has reasons to look for.
        const bool key = told.question == kTalkKeyAsked && with == 1 && told.asked != 0;
        if (told.scripts == 0 && told.on == 0 && !key) continue;
        best.push_back(std::move(s));
        std::stable_sort(best.begin(), best.end(), [&](const Stirred& x, const Stirred& y) {
          const auto& p = out_.stirs[x.which];
          const auto& q = out_.stirs[y.which];
          return p.scripts + p.on > q.scripts + q.on;
        });
        if (best.size() > limits_.max_followed) {
          const auto& last = out_.stirs[best.back().which];
          const bool keep = last.question == kTalkKeyAsked && last.with == 1 && best.size() > 1;
          best.erase(best.end() - (keep ? 2 : 1));
        }
      }
    }
    std::vector<Followed> out;
    for (Stirred& s : best) {
      TalkCount::Stir& told = out_.stirs[s.which];
      told.followed = static_cast<std::uint32_t>(out.size()) + 1;
      out.push_back({told.question, std::move(s.runs), std::move(s.answers)});
      // It happens once: when a script asks for it again, what it would say now is over.
      for (TalkAnswer& a : out.back().answers) a.once = a.question == told.question;
      for (Run& r : out.back().runs) {
        if (r.answered.contains(told.question)) r = again(r, out.back().answers);
      }
    }
    return out;
  }

  // Flags and answers that are otherwise than in a run.
  struct Wish {
    std::map<std::uint32_t, bool> flags;
    std::map<std::int64_t, std::int64_t> answers;
    friend auto operator<=>(const Wish&, const Wish&) = default;
  };
  struct Found {
    Wish wish;
    NextLines lines;
  };
  // How far a wish is from how things stand: flags are the player's own and cost nothing; an answer that is another one than
  // it should be says that something is misread. What becomes of the two last of all: a line that somebody says who is
  // struck, dead or left is no talk.
  static std::uint32_t cost(const Wish& w) {
    std::uint32_t all = 0;
    for (const auto& [question, with] : w.answers) {
      const bool fares = question == 1 || question == 3 || question == 5 || question == 6 || question == 12;
      all += fares ? kFares : 1;
    }
    return all;
  }
  static constexpr std::uint32_t kFares = 100;
  NextLines wished(const Run& r, const Answers& answers, const Wish& wish, bool looks_back = false) {
    TalkNow now = now_for(r.of, answers);
    now.flag = [&, way = r.of.way](std::uint32_t f) -> std::optional<bool> {
      const auto its = wish.flags.find(f);
      return its != wish.flags.end() ? its->second : flag(way, f);
    };
    for (const auto& [question, with] : wish.answers) now.then.push_back({question, with});
    now.looks_aside = true, now.looks_back = looks_back;
    return go(r.of, now);
  }

  // The nearest that a script's runs come to a line.
  struct Nearest {
    explicit Nearest(const TalkMap& its_map) : map(its_map) {}
    const TalkMap& map;
    std::uint32_t steps = TalkMap::kNone;
    Wish wish;
    std::set<TalkPlace> met = {};
    void take(const TalkSince& since, const Wish& its) {
      for (const TalkPlace& p : since.places) {
        if (!met.insert(p).second) continue;
        if (const std::uint32_t s = map.steps(p); s < steps) steps = s, wish = its;
      }
    }
  };
  using Nears = std::map<std::tuple<TalkCount::Near::What, bool, std::int64_t, std::uint32_t, std::int32_t>, std::array<std::uint32_t, 4>>;

  // What keeps a script from going on from its nearest place, once with the flags as they stand and once of all runs.
  void tell_near(const Run& r, const Answers& answers, const Nearest& near, bool sought, std::uint32_t shut, Nears& all) {
    using What = TalkCount::Near::What;
    using Stands = TalkLook::Stands;
    const bool none = near.steps == TalkMap::kNone;
    ++all[{What::Steps, sought, none ? TalkCount::kNoWay : std::min<std::int64_t>(near.steps, 9), 0, static_cast<std::int32_t>(shut)}][0];
    if (none) return;
    const Talk& talk = *talks_[r.of.talk].talk;
    const TalkSince since = wished(r, answers, near.wish, true).since_then;
    std::map<Nears::key_type, std::uint32_t> its;  // each once for a script, with which other number of its goes up
    const auto asks = [&](What what, const TalkPlace& at, std::uint32_t branch, std::uint32_t how_it_came_out) {
      const std::vector<TalkHeld> held = asked_by(talk, at, branch);
      if (held.empty()) its.emplace(Nears::key_type{what, sought, TalkCount::kNothing, 4, TalkCount::kOther}, how_it_came_out);
      for (const TalkHeld& h : held) {
        its.emplace(Nears::key_type{what, sought, h.question, column(h.how), held_with(h.question, h.with)}, how_it_came_out);
      }
    };
    for (const TalkPlace& p : since.places) {
      if (near.map.steps(p) != near.steps) continue;
      for (const std::vector<std::uint32_t>& on : near.map.nearer(p)) {
        for (const std::uint32_t branch : on) {
          const auto look = since.looks.find({p, branch});
          const bool looked = look != since.looks.end(), held = looked && look->second.held;
          asks(What::On, p, branch, !looked ? 3 : held ? 1 : 2);
          if (looked && look->second.stands != Stands::None) {
            const TalkLook& l = look->second;
            its.emplace(Nears::key_type{What::Stood, sought,
                                        l.stands == Stands::Out ? TalkCount::kStillOut
                                        : !l.with               ? std::int64_t{TalkCount::kOther}
                                        : *l.with < 0 || *l.with > kSmall ? std::int64_t{TalkCount::kLarger} : *l.with,
                                        0, 0}, 0);
          }
          if (!held) break;
        }
      }
      const auto left = since.left.find(p);
      if (left == since.left.end() || !left->second) {
        its.emplace(Nears::key_type{What::Else, sought, left == since.left.end() ? 2 : 1, 0, 0}, 0);
      } else {
        const auto& [by, look] = *left->second;
        asks(by.state == p.state ? What::Own : What::Callers, by, look.branch, 0);
      }
      const Talk::Range& calls = talk.states()[p.state].begins;
      for (std::uint32_t i = 0; i < calls.count; ++i) {
        const Talk::Call& c = talk.calls()[calls.first + i];
        its.emplace(Nears::key_type{What::Calls, sought, c.bank, 0, c.bank == kTalkMachines ? 0 : c.kind}, 0);
      }
    }
    for (const auto& [what, besides] : its) {
      auto& n = all[what];
      ++n[0];
      if (besides != 0) ++n[besides];
    }
  }

  // The nearest flags and answers with which a script says a line behind the talk's key. A run tells what would have led it
  // elsewhere; each of these is tried in turn, and those that lead to something new are gone on from.
  // `near` is the place nearest to a line that any of them came to.
  std::optional<Found> nearest(const Run& r, const Answers& answers, const TalkSince& first, std::uint32_t& runs, bool& gave_up,
                               Nearest& near) {
    // What it costs; the more states a run came to, the sooner it is gone on from; and the turn.
    using Next = std::tuple<std::uint32_t, std::size_t, std::uint32_t>;
    std::map<Next, Wish> next;
    std::set<Wish> met{Wish{}};
    std::set<std::uint32_t> states(first.states.begin(), first.states.end());
    std::set<TalkAside> asides;
    std::uint32_t turn = 0;
    const auto go_on = [&](const Wish& from, const TalkSince& since) {
      for (const TalkAside& a : since.aside) {
        asides.insert(a);
        Wish w = from;
        for (const auto& [f, on] : a.flags) w.flags[f] = on;
        for (const TalkAnswer& x : a.answers) w.answers[x.question] = x.with;
        if (met.size() >= kMostWishes || !met.insert(w).second) continue;
        const Next at{cost(w), SIZE_MAX - since.states.size(), turn++};
        next.emplace(at, std::move(w));
      }
    };
    go_on({}, first);
    while (!next.empty()) {
      if (runs >= limits_.max_sought || left_ == 0) return gave_up = true, std::nullopt;
      const Wish wish = std::move(next.begin()->second);
      next.erase(next.begin());
      NextLines lines = wished(r, answers, wish);
      ++runs;
      const TalkSince& since = lines.since_then;
      if (since.lines != 0) return Found{wish, std::move(lines)};
      near.take(since, wish);
      bool fresh = false;
      for (const std::uint32_t s : since.states) fresh |= states.insert(s).second;
      for (const TalkAside& a : since.aside) fresh |= !asides.contains(a);
      if (fresh) go_on(wish, since);
    }
    return std::nullopt;
  }

  // Whether a script that comes back to the talk's key without a line says one with other flags, or with another answer.
  void seek(const Followed& key, std::uint32_t stir) {
    using What = TalkCount::Sought::What;
    std::map<std::tuple<What, std::int64_t, std::int64_t>, std::array<std::uint32_t, 4>> all;
    std::map<std::pair<std::int32_t, std::int32_t>, std::uint32_t> done;
    Stayed stayed;
    Nears near;
    std::uint32_t runs = 0;
    const std::uint64_t share = limits_.max_seek / std::max<std::size_t>(talks_.size(), 1);
    for (const Run& r : key.runs) {
      if (r.of.way != 0 || r.why != TalkHalt::Again || r.asks != kTalkKeyAsked) continue;
      left_ = share;
      const NextLines first = wished(r, key.answers, {});
      if (first.since_then.lines != 0) continue;
      auto& silent = all[{What::Silent, 0, 0}];
      ++silent[0];
      take_stays(r.of.talk, asked_where_it_stays(*talks_[r.of.talk].talk, {}, first.since_then.states), TalkCount::kSince, stayed);
      for (const auto& [what, times] : first.since_then.done) ++done[what];
      for (const std::int64_t variant : {1, 2}) {
        TalkNow now = now_for(r.of, key.answers);
        if (variant == 1) now.patience = kPatience;
        if (variant == 2) now.goes_on = true;
        all[{What::Variant, variant, 0}][0] += go(r.of, now).since_then.lines != 0;
      }
      std::uint32_t its = 0;
      bool gave_up = false;
      std::uint32_t shut = 0;
      std::optional<TalkMap> map;
      for (; shut < kMostShut; ++shut) {
        map.emplace(*talks_[r.of.talk].talk, ask_.leads, ask_.fixed, static_cast<TalkMap::Shut>(shut));
        Nearest any(*map);
        any.take(first.since_then, {});
        if (any.steps != TalkMap::kNone) break;
      }
      Nearest here(*map), there(*map);
      here.take(first.since_then, {}), there.take(first.since_then, {});
      const auto found = nearest(r, key.answers, first.since_then, its, gave_up, there);
      runs += its, silent[2] += gave_up, sought_ += share - left_;
      if (!found) {
        left_ = 2 * limits_.max_run;  // for one run more of each
        tell_near(r, key.answers, here, false, std::min(shut, kMostShut - 1), near);
        tell_near(r, key.answers, there, true, std::min(shut, kMostShut - 1), near);
        sought_ += 2 * limits_.max_run - left_;
        continue;
      }
      const std::uint32_t lines = found->lines.since_then.lines;
      const auto& answers = found->wish.answers;
      const std::size_t changed = cost(found->wish) >= kFares ? 4 : std::min<std::size_t>(answers.size(), 3);
      auto& n = all[{What::Answers, static_cast<std::int64_t>(changed), 0}];
      ++n[0], ++n[lines == 1 ? 1 : lines <= 5 ? 2 : 3];
      ++all[{What::Flags, static_cast<std::int64_t>(std::min<std::size_t>(found->wish.flags.size(), 8)), 0}][0];
      for (const auto& [question, with] : answers) {
        auto& one = all[{What::Answer, question, with >= 0 && with <= kSmall ? with : TalkCount::kLarger}];
        ++one[0], one[1] += answers.size() == 1;
      }
      const TalkHalt why = found->lines.why;
      const bool names = why == TalkHalt::Asks || why == TalkHalt::Again || why == TalkHalt::Choice || why == TalkHalt::Unclear ||
                         why == TalkHalt::Odd;
      ++all[{What::Then, static_cast<std::int64_t>(why), names ? found->lines.asks : 0}][0];
    }
    if (const auto silent = all.find({What::Silent, 0, 0}); silent != all.end()) silent->second[1] = runs;
    for (const auto& [which, n] : all) out_.sought.push_back({std::get<0>(which), std::get<1>(which), std::get<2>(which), n});
    for (const auto& [which, n] : near) {
      const auto& [what, sought, of, how, with] = which;
      out_.near.push_back({what, sought, of, how, with, n});
    }
    for (const auto& [which, scripts] : done) out_.done.push_back({which.first, which.second, scripts});
    tell_stays(stayed, stir);
  }

  void tell(const std::vector<Run>& runs, std::uint32_t stir) {
    tell_stays(runs, stir);
    std::map<std::tuple<std::uint32_t, TalkHalt, std::int64_t>, std::pair<std::uint32_t, std::uint32_t>> halts;
    std::array<TalkCount::Said, kTalkFlagWays> said{};
    for (const Run& its : runs) {
      const std::uint32_t way = its.of.way, lines = its.lines - std::min(its.lines, its.before);
      const bool names = its.why == TalkHalt::Asks || its.why == TalkHalt::Again || its.why == TalkHalt::Choice ||
                         its.why == TalkHalt::Unclear || its.why == TalkHalt::Odd;
      auto& [scripts, spoke] = halts[{way, its.why, names ? its.asks : 0}];
      ++scripts, spoke += lines != 0;
      if (its.lines != 0) {
        for (const std::int64_t question : its.answered) before_.emplace(question, its.of.talk);
      }
      TalkCount::Said& s = said[way];
      ++(lines == 0 ? s.none : lines == 1 ? s.one : lines <= 5 ? s.few : s.many);
    }
    for (const auto& [what, times] : halts) {
      const auto& [way, why, question] = what;
      out_.halts.push_back({stir, way, why, question, times.first, times.second});
    }
    for (std::uint32_t way = 0; way < kTalkFlagWays; ++way) {
      said[way].stir = stir, said[way].flags = way;
      out_.said.push_back(said[way]);
    }
  }

  static constexpr std::uint32_t kMostTurns = 4, kMostShut = 4;  // each of TalkMap::Shut
  static constexpr std::size_t kMostSample = 24, kMostWishes = 20'000;
  static constexpr double kPatience = 5;  // seconds, for a key that isn't pressed at once

  std::span<const TalkToCount> talks_;
  const TalkCountAsk& ask_;
  const Kinds& kinds_;
  const TalkCountLimits& limits_;
  TalkCount& out_;
  std::uint64_t left_, sought_ = 0;
  std::set<std::pair<std::int64_t, std::uint32_t>> before_;  // a question and a script, for TalkCount::Question::before
};

std::vector<TalkCount::Own> whose(const SpokenRows& spoken, std::span<const PersonsTalk> people, std::uint32_t& shared) {
  std::map<std::int32_t, std::vector<std::uint32_t>> speakers;
  for (const auto& [talk, rows] : spoken.of) {
    for (const std::int32_t row : rows) speakers[row].push_back(talk);
  }
  for (const auto& [row, talks] : speakers) shared += talks.size() > 1;
  std::vector<TalkCount::Own> out;
  for (const PersonsTalk& p : people) {
    using Own = TalkCount::Own;
    const auto at = spoken.of.find(p.talk);
    Own own = at == spoken.of.end() ? Own::NoTalk : at->second.empty() ? Own::NoRow : Own::Yes;
    if (own == Own::Yes) {
      for (const std::int32_t row : at->second) {
        for (const std::uint32_t talk : speakers[row]) {
          if (talk == p.talk) continue;
          const bool same = std::any_of(people.begin(), people.end(), [&](const PersonsTalk& other) {
            return other.person == p.person && other.talk == talk;
          });
          own = std::min(own, same ? Own::Persons : Own::No);
        }
      }
    }
    out.push_back(own);
  }
  return out;
}

}  // namespace

SpokenRows spoken_rows(std::span<const TalkToCount> talks, std::span<const std::int32_t> rows, const TalkNow& leads) {
  SpokenRows out;
  std::set<std::int32_t> starts;
  std::set<std::int64_t> no_row;
  std::map<std::uint32_t, std::set<std::int32_t>> of;
  for (const TalkToCount& t : talks) {
    std::set<std::int32_t>& its = of[t.number];
    const NamedRows named = named_rows(*t.talk, leads);
    for (const std::int64_t n : named.rows) {
      if (holds(rows, n)) its.insert(static_cast<std::int32_t>(n));
      else no_row.insert(n);
    }
    out.unknown += named.unknown;
    starts.insert(its.begin(), its.end());
  }
  std::map<std::int32_t, std::span<const std::int32_t>> run;  // by its start
  std::set<std::int32_t> behind;
  for (const std::int32_t start : starts) {
    const auto at = static_cast<std::size_t>(std::lower_bound(rows.begin(), rows.end(), start) - rows.begin());
    std::size_t end = at + 1;
    while (end < rows.size() && end - at < kLongestTalkRun && std::int64_t{rows[end]} == std::int64_t{rows[end - 1]} + 1) {
      if (starts.contains(rows[end])) behind.insert(rows[end]);
      ++end;
    }
    run[start] = rows.subspan(at, end - at);
    ++out.runs[std::min(end - at, out.runs.size()) - 1];
  }
  for (auto& [talk, its] : of) {
    std::set<std::int32_t> all;
    for (const std::int32_t start : its) all.insert(run[start].begin(), run[start].end());
    out.of[talk].assign(all.begin(), all.end());
  }
  out.starts = static_cast<std::uint32_t>(starts.size()), out.no_row = static_cast<std::uint32_t>(no_row.size());
  out.within = static_cast<std::uint32_t>(behind.size());
  return out;
}

TalkCount count_talks(std::span<const TalkToCount> talks, const TalkCountAsk& ask, const TalkCountLimits& limits) {
  TalkCount out;
  out.scripts = static_cast<std::uint32_t>(talks.size());
  Kinds kinds(ask, out);
  for (const TalkToCount& t : talks) kinds.take(*t.talk);
  kinds.done();
  out.rows = static_cast<std::uint32_t>(ask.rows.size());
  out.spoken = spoken_rows(talks, ask.rows, ask.leads);
  std::set<std::int32_t> spoken;
  for (const auto& [talk, rows] : out.spoken.of) spoken.insert(rows.begin(), rows.end());
  out.silent = out.rows - static_cast<std::uint32_t>(spoken.size());
  out.people = whose(out.spoken, ask.people, out.shared);
  out.spoken.of.clear();
  Runs(talks, ask, kinds, limits, out).all();
  return out;
}

}  // namespace en::dk
