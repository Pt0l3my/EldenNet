#include "en/dk/voice_pick.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>
#include <utility>

namespace en::dk {
namespace {

constexpr std::size_t kStart = 1024;    // of a recording, for its head
constexpr std::size_t kMostJoined = 64;  // samples of several recordings that `nth` may ask for

using Part = VoicePick::Part;

struct Joined {
  std::vector<std::size_t> parts;  // which of all
  double seconds = 0;
};

// From the `first` on, the longest that fits before the others, until there is enough: of one rate, and each row once, as
// its two voices LIKELY say the same.
Joined join(const std::vector<Part>& all, std::size_t first, const VoiceWish& wish) {
  Joined out;
  std::set<std::uint32_t> rows;
  for (std::size_t n = 0; n < all.size() && out.seconds < wish.least; ++n) {
    const std::size_t i = (first + n) % all.size();
    const double with = out.seconds + (out.parts.empty() ? 0 : kVoicePause) + all[i].head.seconds();
    if (with > wish.most || rows.contains(all[i].row)) continue;
    if (!out.parts.empty() && all[i].head.rate != all[out.parts.front()].head.rate) continue;
    rows.insert(all[i].row);
    out.parts.push_back(i), out.seconds = with;
  }
  return out;
}

}  // namespace

proto::Expected<VoicePick, Fault> pick_voice(const Install& game, const VoiceBanks& banks, const VoiceWish& wish) {
  if (wish.rows.size() > kMostVoicedRows) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, 0, wish.rows.size(), kMostVoicedRows}};
  }
  const bool can_be = wish.least > 0 && wish.least <= wish.best && wish.best <= wish.most && wish.most <= 60;
  if (!can_be) return proto::Unexpected{Fault{FaultKind::Malformed, 0, 0, 0}};

  std::vector<Part> all;  // those that could be a part, each recording once
  std::set<std::uint32_t> seen;
  for (std::size_t i = 0; i < wish.rows.size(); ++i) {
    for (std::uint8_t which = 0; which < 2; ++which) {
      const auto plays = banks.played(wish.rows[i].voices[which]);
      if (!plays) continue;
      for (const std::uint32_t r : *plays) {
        if (!seen.insert(r).second) continue;
        auto place = banks.place(game, banks.recordings()[r]);
        if (!place && place.error().kind == FaultKind::NotFound) continue;
        if (!place) return proto::Unexpected{place.error()};
        const auto start = game.read_piece(place->entry, place->at, std::min<std::uint64_t>(place->bytes, kStart));
        if (!start) continue;
        const auto head = read_recording(*start, place->bytes);
        if (!head || head->channels != 1 || !head->vorbis) continue;
        if (head->seconds() < kShortestPart || head->seconds() > wish.most) continue;
        all.push_back({.row = static_cast<std::uint32_t>(i), .which = which, .alone = plays->size() == 1, .recording = r,
                       .place = std::move(*place), .head = *head});
      }
    }
  }

  // A recording whose words are told goes before one whose words aren't.
  const auto end = std::partition(all.begin(), all.end(), [&](const Part& p) { return p.head.seconds() >= wish.least; });
  if (const auto fit = static_cast<std::size_t>(end - all.begin()); fit != 0) {
    const auto rank = [&](const Part& p) {
      return std::tuple(!p.alone, std::abs(p.head.seconds() - wish.best), p.recording);
    };
    std::sort(all.begin(), end, [&](const Part& a, const Part& b) { return rank(a) < rank(b); });
    VoicePick out;
    out.choices = static_cast<std::uint32_t>(fit);
    out.parts.push_back(std::move(all[wish.nth % fit]));
    out.seconds = out.parts.front().head.seconds();
    return out;
  }
  const auto rank = [](const Part& p) { return std::tuple(!p.alone, -p.head.seconds(), p.recording); };
  std::sort(all.begin(), all.end(), [&](const Part& a, const Part& b) { return rank(a) < rank(b); });
  std::vector<Joined> enough;  // one that begins with each of them, and no two of the same parts
  std::set<std::vector<std::size_t>> known;
  for (std::size_t first = 0; first < std::min(all.size(), kMostJoined); ++first) {
    Joined j = join(all, first, wish);
    std::vector<std::size_t> parts = j.parts;
    std::sort(parts.begin(), parts.end());
    if (j.seconds >= std::min(kShortestSample, wish.least) && known.insert(std::move(parts)).second) {
      enough.push_back(std::move(j));
    }
  }
  VoicePick out;
  if (enough.empty()) return out;
  // Those that have as much as is wished go before those that are only long enough for a voice.
  std::stable_partition(enough.begin(), enough.end(), [&](const Joined& j) { return j.seconds >= wish.least; });
  const Joined& taken = enough[wish.nth % enough.size()];
  for (const std::size_t i : taken.parts) out.parts.push_back(std::move(all[i]));
  out.seconds = taken.seconds, out.choices = static_cast<std::uint32_t>(enough.size());
  return out;
}

}  // namespace en::dk
