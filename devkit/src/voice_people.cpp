#include "en/dk/voice_people.hpp"

#include <algorithm>
#include <cmath>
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

void VoicePeople::stand(std::span<const TalkingBody> bodies) {
  for (const TalkingBody& b : bodies) {
    const Person* const known = find(b.talk / kVoicesOfOne);
    if (known == nullptr) continue;
    Person& p = people_[static_cast<std::size_t>(known - people_.data())];
    add_once(p.talks, b.talk);
    if (b.row > 0) add_once(p.rows, b.row);
  }
}

}  // namespace en::dk
