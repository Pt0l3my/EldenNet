#include "en/dk/talk_count.hpp"

#include <algorithm>
#include <cstddef>
#include <set>
#include <tuple>

#include "talk_calls.hpp"
#include "talk_through.hpp"
#include "talk_words.hpp"

namespace en::dk {
namespace {

using Numbers = std::span<const std::int32_t>;
using Given = TalkWords::Given;

constexpr std::int64_t kSmall = 100;       // the largest number that is told
constexpr std::uint32_t kPlaces = 8;       // of a call's numbers, that are looked at
constexpr std::size_t kLongestRun = 1000;  // rows

bool holds(Numbers sorted, std::int64_t n) {
  return n >= INT32_MIN && n <= INT32_MAX && std::binary_search(sorted.begin(), sorted.end(), static_cast<std::int32_t>(n));
}

// The place of a call's number when the call asks first (TalkNow::if_bank): one further on.
std::optional<std::size_t> first_of(const Talk::Call& c, const TalkNow& leads, std::int32_t bank, std::int32_t kind) {
  if (bank == 0 || c.kind != kind) return std::nullopt;
  if (c.bank == bank) return 0;
  return leads.if_bank != 0 && c.bank == leads.if_bank && bank == kTalkDoes ? std::optional<std::size_t>(1) : std::nullopt;
}

// Of a counted value: how many scripts have it.
template <class Key>
using Scripts = std::map<Key, std::uint32_t>;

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
    for (const auto& [place, numbers] : known) {
      TalkCount::Number& all = number(place);
      for (const std::int64_t n : numbers) {
        ++all.known, all.rows += holds(ask_.rows, n), all.texts += holds(ask_.texts, n);
        all.small += n >= 0 && n <= kSmall;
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
    tell(runs, 0);
    std::vector<Followed> follow = stir(runs, answers);
    for (std::uint32_t f = 0; f < follow.size(); ++f) {
      look_for(follow[f].runs, follow[f].answers, f + 1);
      tell(follow[f].runs, f + 1);
    }
    if (!follow.empty()) {
      const auto key = std::find_if(follow.begin(), follow.end(), [](const Followed& f) { return f.question == kTalkKeyAsked; });
      behind(key == follow.end() ? follow.front() : *key, TalkCount::kBehind);
    }
    for (TalkCount::Question& q : out_.questions) {
      q.before = static_cast<std::uint32_t>(
          std::count_if(before_.begin(), before_.end(), [&](const auto& b) { return b.first == q.question; }));
    }
    out_.work = limits_.max_work - left_;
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
    std::uint32_t before = 0;  // lines before the last thing that the player chose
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

  Run run(Of of, const Answers& answers, std::uint32_t before = 0) {
    Run out;
    out.of = std::move(of), out.before = before;
    if (left_ == 0) return out_.cut_short = true, out;
    const std::uint32_t way = out.of.way;
    TalkNow now;
    now.says_bank = ask_.leads.says_bank, now.says_kind = ask_.leads.says_kind, now.if_bank = ask_.leads.if_bank;
    now.choices = ask_.leads.choices, now.clocks = ask_.leads.clocks;
    now.flag = [this, way](std::uint32_t f) -> std::optional<bool> { return flag(way, f); };
    now.answers = answers, now.chosen = out.of.chosen;
    NextLines lines = next_lines(*talks_[out.of.talk].talk, now, {.max_work = std::min(limits_.max_run, left_)});
    left_ -= std::min(left_, lines.work + 1);
    out.why = lines.why, out.asks = lines.asks, out.lines = static_cast<std::uint32_t>(lines.lines.size());
    out.answered = std::move(lines.answered);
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
  // ask what they didn't ask before: a line may well lie behind that.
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
        if (told.scripts == 0 && told.on == 0) continue;
        best.push_back(std::move(s));
        std::stable_sort(best.begin(), best.end(), [&](const Stirred& x, const Stirred& y) {
          const auto& p = out_.stirs[x.which];
          const auto& q = out_.stirs[y.which];
          return p.scripts + p.on > q.scripts + q.on;
        });
        if (best.size() > limits_.max_followed) best.pop_back();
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

  void tell(const std::vector<Run>& runs, std::uint32_t stir) {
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

  std::span<const TalkToCount> talks_;
  const TalkCountAsk& ask_;
  const Kinds& kinds_;
  const TalkCountLimits& limits_;
  TalkCount& out_;
  std::uint64_t left_;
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

TalkNow talk_leads() {
  TalkNow out;
  out.says_bank = kTalkDoes, out.says_kind = 1, out.if_bank = 5;
  // The list of answers, in its two forms, and the box with a question of its own.
  out.choices = {{23, kTalkDoes, 19, 20, {}}, {23, kTalkDoes, 149, 20, {}}, {22, kTalkDoes, 17, 0, {1, 2}}};
  // Somebody stands near and does nothing: the one with the talk is alive, sound and struck by nobody, no line is being
  // said, and neither the box nor a list is open.
  out.answers = {{1, 1}, {3, 0}, {5, 0}, {6, 100}, {12, 0}, {kTalkKeyAsked, 0}, {57, 1}, {58, 0}, {59, 0}};
  // How long, in seconds and in the game's own steps, of which LIKELY 30 make a second.
  out.clocks = {{103, 1}, {102, 30}};
  return out;
}

SpokenRows spoken_rows(std::span<const TalkToCount> talks, std::span<const std::int32_t> rows, const TalkNow& leads) {
  SpokenRows out;
  std::set<std::int32_t> starts;
  std::set<std::int64_t> no_row;
  std::map<std::uint32_t, std::set<std::int32_t>> of;
  for (const TalkToCount& t : talks) {
    std::set<std::int32_t>& its = of[t.number];
    bool unknown = false;
    go_through_talk(
        *t.talk, TalkMachines(*t.talk),
        [&](std::uint32_t which, const Given& numbers) {
          const auto place = first_of(t.talk->calls()[which], leads, leads.says_bank, leads.says_kind);
          if (!place || *place >= numbers.size()) return;
          const auto& n = numbers[*place];
          if (!n) {
            unknown = true;
          } else if (holds(rows, *n)) {
            its.insert(static_cast<std::int32_t>(*n));
          } else {
            no_row.insert(*n);
          }
        },
        [](const TalkWords&) {});
    out.unknown += unknown;
    starts.insert(its.begin(), its.end());
  }
  std::map<std::int32_t, std::span<const std::int32_t>> run;  // by its start
  std::set<std::int32_t> behind;
  for (const std::int32_t start : starts) {
    const auto at = static_cast<std::size_t>(std::lower_bound(rows.begin(), rows.end(), start) - rows.begin());
    std::size_t end = at + 1;
    while (end < rows.size() && end - at < kLongestRun && std::int64_t{rows[end]} == std::int64_t{rows[end - 1]} + 1) {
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
