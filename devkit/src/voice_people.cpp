#include "en/dk/voice_people.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>

namespace en::dk {
namespace {

template <class T>
void add_once(std::vector<T>& rising, T n) {
  const auto at = std::lower_bound(rising.begin(), rising.end(), n);
  if (at == rising.end() || *at != n) rising.insert(at, n);
}

}  // namespace

proto::Expected<VoicePeople, Fault> VoicePeople::open(const Install& game, const VoiceBanks& banks,
                                                      std::vector<std::int32_t> numbers) {
  std::sort(numbers.begin(), numbers.end());
  numbers.erase(std::unique(numbers.begin(), numbers.end()), numbers.end());
  VoicePeople out;
  std::vector<std::optional<std::uint32_t>> lengths(banks.recordings().size());  // milliseconds, 0 for one passed over
  const auto length = [&](std::uint32_t r) -> proto::Expected<std::uint32_t, Fault> {
    if (lengths[r]) return *lengths[r];
    lengths[r] = 0;
    const auto place = banks.place(game, banks.recordings()[r]);
    if (!place && place.error().kind == FaultKind::NotFound) return 0;
    if (!place) return proto::Unexpected{place.error()};
    const auto head = VoiceBanks::head(game, *place);
    if (!head || head->channels != 1 || !head->vorbis || head->seconds() > kLongestSaying) return 0;
    lengths[r] = static_cast<std::uint32_t>(std::lround(head->seconds() * 1'000));
    return *lengths[r];
  };
  for (const std::int32_t voice : numbers) {
    const auto plays = banks.played(voice);  // none for 0 and below
    if (!plays) continue;
    for (std::uint32_t which = 0; which < std::min<std::size_t>(plays->size(), kMostOfOneVoice); ++which) {
      const auto millis = length((*plays)[which]);
      if (!millis) return proto::Unexpected{millis.error()};
      if (*millis == 0) {
        ++out.passed_over_;
        continue;
      }
      const std::uint32_t key = static_cast<std::uint32_t>(voice) / kVoicesOfOne;
      if (out.people_.empty() || out.people_.back().key != key) {
        Person& next = out.people_.emplace_back();
        next.key = key, next.first = static_cast<std::uint32_t>(out.sayings_.size());
      }
      Person& p = out.people_.back();
      ++p.count, p.fitting += *millis > kFittingFrom && *millis < kFittingBelow;
      out.sayings_.push_back({voice, which, (*plays)[which], *millis, plays->size() == 1});
    }
  }
  return out;
}

const VoicePeople::Person* VoicePeople::find(std::uint32_t key) const noexcept {
  const auto at = std::lower_bound(people_.begin(), people_.end(), key,
                                   [](const Person& p, std::uint32_t k) { return p.key < k; });
  return at == people_.end() || at->key != key ? nullptr : &*at;
}

void VoicePeople::stand(std::span<const TalkingBody> bodies, const TalksOfVoices& talks) {
  std::map<std::uint32_t, std::map<std::uint32_t, std::uint32_t>> says;  // by the talk: how many voices of which key
  for (const auto& [voice, of] : talks) {
    if (voice <= 0) continue;
    for (const std::uint32_t talk : of) ++says[talk][static_cast<std::uint32_t>(voice) / kVoicesOfOne];
  }
  const auto whose = [&](std::uint32_t talk) -> Person* {
    const Person* known = find(talk / kVoicesOfOne);
    if (const auto at = says.find(talk); known == nullptr && at != says.end()) {
      const auto fewer = [](const auto& a, const auto& b) { return a.second < b.second; };
      known = find(std::max_element(at->second.begin(), at->second.end(), fewer)->first);
    }
    return known == nullptr ? nullptr : &people_[static_cast<std::size_t>(known - people_.data())];
  };
  std::map<std::uint32_t, std::set<std::int32_t>> rows;  // by the talk
  for (const TalkingBody& b : bodies) {
    std::set<std::int32_t>& its = rows[b.talk];
    if (b.row > 0) its.insert(b.row);
    Person* const p = whose(b.talk);
    if (p == nullptr) continue;
    add_once(p->talks, b.talk);
    if (b.row > 0) add_once(p->rows, b.row);
  }
  for (const auto& [talk, keys] : says) {
    if (rows.contains(talk)) continue;
    if (Person* const p = whose(talk); p != nullptr) add_once(p->talks, talk);
  }
  rows_.clear();
  for (const auto& [voice, of] : talks) {
    std::set<std::int32_t> all;
    for (const std::uint32_t talk : of) {
      if (const auto at = rows.find(talk); at != rows.end()) all.insert(at->second.begin(), at->second.end());
    }
    if (!all.empty()) rows_.emplace_back(voice, std::vector(all.begin(), all.end()));
  }
}

std::vector<std::int32_t> VoicePeople::rows_saying(std::int32_t voice) const {
  const auto at = std::lower_bound(rows_.begin(), rows_.end(), voice, [](const auto& r, std::int32_t v) { return r.first < v; });
  return at == rows_.end() || at->first != voice ? std::vector<std::int32_t>() : at->second;
}

std::vector<std::int32_t> VoicePeople::voices() const {
  std::vector<std::int32_t> out;
  for (const Saying& s : sayings_) {
    if (out.empty() || out.back() != s.voice) out.push_back(s.voice);
  }
  return out;
}

}  // namespace en::dk
