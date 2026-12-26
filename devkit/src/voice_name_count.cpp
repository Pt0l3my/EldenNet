#include "en/dk/voice_name_count.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "en/dk/paths.hpp"
#include "en/dk/sound_bank.hpp"
#include "en/dk/voice_names.hpp"

namespace en::dk {
namespace {

constexpr std::uint32_t kOfOne = 1'000'000;          // voices whose numbers differ below it are one speaker's
constexpr std::size_t kMostBeginnings = 64, kMostEndingNames = 32;

constexpr std::array<std::string_view, 10> kBeginnings = {"Play_",      "Play_v_",     "Play_vo",      "Play_dlc_v",   "Play_dlc01_v",
                                                          "Play_dlc02_v", "Play_v_dlc01_", "Play_v_dlc02_", "Play_vdlc01_", "Play_vdlc02_"};
constexpr std::array<std::string_view, 20> kEndings = {"",    "_dlc", "_dlc01", "_dlc02", "_dlc1", "_dlc2", "_00", "_01", "_02", "_1",
                                                       "_2",  "_m",   "_f",     "_a",     "_b",    "m",     "f",   "a",   "b",   "_en"};

struct Missing {
  std::int32_t row = 0, voice = 0;
};

std::string digits(std::uint64_t n, std::size_t least) {
  const std::string own = std::to_string(n);
  return std::string(own.size() < least ? least - own.size() : 0, '0') + own;
}

// What may stand behind the beginning: 0 to 19 the voice's nine digits and an ending; from 20 on another number.
std::string rest_of(std::uint32_t rest, const Missing& m) {
  const auto voice = static_cast<std::uint64_t>(static_cast<std::uint32_t>(m.voice));
  const auto row = static_cast<std::uint64_t>(static_cast<std::uint32_t>(m.row));
  if (rest < kEndings.size()) return digits(voice, 9) + std::string(kEndings[rest]);
  switch (rest) {
    case 20: return digits(voice % 100'000'000, 8);
    case 21: return digits(voice * 10, 9);
    case 22: return digits(voice / 10, 8);
    case 23: return digits(voice / 100, 7);
    case 24: return digits(voice % kOfOne, 6);
    case 25: return digits(voice / kOfOne, 3) + "_" + digits(voice % kOfOne, 6);
    case 26: return digits(row, 9);
    default: return digits(row, 8);
  }
}
static_assert(kEndings.size() + 8 == kNameRests);

std::uint32_t guessed(std::uint32_t hash) {
  for (std::uint32_t c = 0; c < 26; ++c) {
    const char name[] = {'P', 'l', 'a', 'y', '_', static_cast<char>('a' + c)};
    if (sound_name_hash({name, sizeof name}) == hash) return c + 1;
  }
  for (std::uint32_t i = 0; i < kBeginnings.size(); ++i) {
    if (sound_name_hash(kBeginnings[i]) == hash) return 27 + i;
  }
  return 0;
}

VoiceNameCount::Row standing(std::int32_t row, std::int32_t voice) {
  using Row = VoiceNameCount::Row;
  const std::int64_t r = row, v = voice;
  if (r == v) return Row::Same;
  if (r * 10 == v) return Row::TenTimes;
  if (r == v / 10) return Row::AllButTheLast;
  if (r / 10 == v / 100) return Row::AllButTheLastTwo;
  return digits(static_cast<std::uint64_t>(r), 3).substr(0, 3) == digits(static_cast<std::uint64_t>(v), 3).substr(0, 3)
             ? Row::SameBeginning
             : Row::None;
}

template <class T>
std::vector<T> thinned(const std::vector<T>& all, std::size_t most) {
  if (all.size() <= most) return all;
  std::vector<T> out;
  for (std::size_t i = 0; i < most; ++i) out.push_back(all[i * all.size() / most]);
  return out;
}

class Counting {
 public:
  Counting(const VoiceBanks& banks, const VoiceNameAsk& ask) : banks_(banks), ask_(ask) {}

  VoiceNameCount count() {
    for (const VoiceNameAsk::Texts& t : ask_.texts) {
      std::vector<Missing> without;
      for (const std::int32_t n : t.numbers) look(t.table, 0, n, without);
      missing_.emplace_back(t.table, std::move(without));
    }
    rows();
    archives();
    for (const auto& [set, without] : missing_) {
      if (without.empty() || free_.empty()) continue;
      beginnings(set, without);
      endings(set, without);
    }
    if (!free_.empty()) every();
    for (const auto& [key, n] : by_digits_) {
      out_.numbers.push_back({std::get<0>(key), std::get<1>(key), std::get<2>(key), n.first, n.second});
    }
    return std::move(out_);
  }

 private:
  bool has(std::int32_t voice) const {
    const auto plays = banks_.played(voice);
    return plays && !plays->empty();
  }

  void look(std::int32_t set, std::int32_t row, std::int32_t voice, std::vector<Missing>& without) {
    if (voice <= 0) return;
    const std::string own = std::to_string(voice);
    auto& n = by_digits_[{set, static_cast<std::uint32_t>(own.size()), static_cast<std::uint32_t>(own[0] - '0')}];
    const auto number = static_cast<std::uint32_t>(voice);
    if (has(voice)) {
      ++n.first, reached_.insert(sound_name_hash(voice_event_name(number))), speakers_.insert(number / kOfOne);
    } else {
      ++n.second, without.push_back({row, voice}), silent_.insert(number / kOfOne), numbers_.insert(number);
    }
  }

  void rows() {
    std::vector<Missing> without;
    std::set<std::int32_t> once;
    std::array<VoiceNameCount::Rows, 6> by{};
    for (const VoicedRow& r : ask_.rows) {
      for (const std::int32_t voice : r.voices) {
        if (voice <= 0) continue;
        if (once.insert(voice).second) look(VoiceNameCount::kSheet, r.row, voice, without);
      }
      if (r.row <= 0 || r.voices[0] <= 0) continue;
      const auto row = standing(r.row, r.voices[0]);
      VoiceNameCount::Rows& to = by[static_cast<std::size_t>(row)];
      to.row = row, ++(has(r.voices[0]) ? to.with : to.without);
    }
    for (const auto& r : by) {
      if (r.with + r.without > 0) out_.rows.push_back(r);
    }
    missing_.emplace_back(VoiceNameCount::kSheet, std::move(without));
  }

  void archives() {
    std::map<unsigned, VoiceNameCount::Archive> by;
    for (const VoiceBanks::Bank& b : banks_.banks()) {
      VoiceNameCount::Archive& a = by[b.archive];
      a.archive = b.archive, ++a.banks;
      a.of_reached += speakers_.contains(b.number), a.of_missing += silent_.contains(b.number);
    }
    for (const VoiceBanks::Event& e : banks_.events()) {
      const VoiceBanks::Bank& b = banks_.banks()[e.bank];
      VoiceNameCount::Archive& a = by[b.archive];
      ++a.events;
      if (reached_.contains(e.name)) {
        ++a.reached;
      } else {
        free_.push_back(e.name), silent_.insert(b.number);
      }
    }
    for (const auto& [archive, a] : by) out_.archives.push_back(a);
  }

  void beginnings(std::int32_t set, const std::vector<Missing>& without) {
    for (std::uint32_t rest = 0; rest < kNameRests; ++rest) {
      if (rest >= 26 && set != VoiceNameCount::kSheet) break;  // a row's number, which a text has none of
      std::vector<std::string> rests;
      for (const Missing& m : without) rests.push_back(rest_of(rest, m));
      std::sort(rests.begin(), rests.end());  // each once: the same rest leaves the same of an event, which is no agreement
      rests.erase(std::unique(rests.begin(), rests.end()), rests.end());
      const NameAgreed found = name_beginning(free_, rests);
      out_.beginnings.push_back({set, rest, static_cast<std::uint32_t>(rests.size()), found.most, found.second, guessed(found.hash)});
    }
  }

  void endings(std::int32_t set, const std::vector<Missing>& without) {
    for (std::uint32_t c = 0; c < 26; ++c) {
      const std::uint32_t start = sound_name_more(sound_name_hash("Play_"), std::string(1, static_cast<char>('a' + c)));
      std::vector<std::uint32_t> names;
      for (const Missing& m : thinned(without, kMostEndingNames)) names.push_back(sound_name_more(start, rest_of(0, m)));
      const NameEnding found = name_ending(free_, names, c == 'v' - 'a' ? 4 : 3);
      out_.endings.push_back({set, c + 1, static_cast<std::uint32_t>(names.size()), found.most, found.second,
                              static_cast<std::uint32_t>(found.letters.size())});
    }
  }

  void every() {
    std::set<std::uint32_t> tens, hundreds, thousands, ends;
    for (const std::uint32_t n : numbers_) {
      tens.insert(n / 10), hundreds.insert(n / 100), thousands.insert(n / 1'000), ends.insert(n % kOfOne);
    }
    std::vector<std::uint32_t> firsts;
    for (const std::uint32_t s : silent_) {
      if (s >= 100 && s < 1'000) firsts.push_back(s);
    }
    firsts = thinned(firsts, kMostBeginnings);
    for (std::uint32_t more = 5; more <= 7; ++more) {  // numbers of eight, nine and ten digits
      VoiceNameCount::Every e;
      e.digits = 3 + more, e.beginnings = static_cast<std::uint32_t>(firsts.size());
      std::uint64_t all = 1;
      for (std::uint32_t i = 0; i < more; ++i) all *= 10;
      const double chance = static_cast<double>(all) * static_cast<double>(free_.size()) / 4'294'967'296.0;  // of one beginning
      for (const std::uint32_t first : firsts) {
        const auto hits = named_numbers(free_, "Play_v", first, more);
        e.hits += static_cast<std::uint32_t>(hits.size());
        if (static_cast<double>(hits.size()) < 6 + 3 * chance) continue;
        ++e.dense, e.inside += static_cast<std::uint32_t>(hits.size());
        for (const std::uint64_t h : hits) {
          const auto at = [&](std::uint64_t by) { return static_cast<std::uint32_t>(h / by); };
          e.near[0] += tens.contains(at(10)), e.near[1] += hundreds.contains(at(100)), e.near[2] += thousands.contains(at(1'000));
          e.near[3] += ends.contains(static_cast<std::uint32_t>(h % kOfOne));
        }
      }
      e.chance = static_cast<std::uint32_t>(chance * static_cast<double>(firsts.size()) + 0.5);
      out_.every.push_back(e);
    }
  }

  const VoiceBanks& banks_;
  const VoiceNameAsk& ask_;
  VoiceNameCount out_;
  std::map<std::tuple<std::int32_t, std::uint32_t, std::uint32_t>, std::pair<std::uint32_t, std::uint32_t>> by_digits_;
  std::vector<std::pair<std::int32_t, std::vector<Missing>>> missing_;
  std::set<std::uint32_t> reached_, speakers_, silent_, numbers_;
  std::vector<std::uint32_t> free_;  // events that play a recording and that no number leads to, rising
};

}  // namespace

VoiceNameCount count_voice_names(const VoiceBanks& banks, const VoiceNameAsk& ask) { return Counting(banks, ask).count(); }

}  // namespace en::dk
