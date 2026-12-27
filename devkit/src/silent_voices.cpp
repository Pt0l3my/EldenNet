#include "en/dk/silent_voices.hpp"

#include <algorithm>
#include <optional>
#include <tuple>

#include "en/dk/paths.hpp"
#include "en/dk/sound_bank.hpp"

namespace en::dk {
namespace {

constexpr std::uint32_t kMostTried = 200;  // names undone in one question, each some milliseconds

// How long all that an event plays is silent for; none when something in it can be heard, or isn't known.
std::optional<std::uint32_t> silence_of(const VoiceBanks& banks, const VoiceBanks::Plays& plays) {
  if (plays.more || !plays.recordings.empty() || plays.made.empty()) return std::nullopt;
  std::uint32_t shortest = kLongestSilence + 1;
  for (const std::uint32_t m : plays.made) {
    const VoiceBanks::Made& made = banks.made()[m];
    if (made.maker != kSilenceMaker || !made.settings.seconds) return std::nullopt;
    if (const float s = *made.settings.seconds; s * 1'000 < static_cast<float>(shortest)) {
      shortest = static_cast<std::uint32_t>(s * 1'000);
    }
  }
  return shortest == 0 || shortest > kLongestSilence ? std::nullopt : std::optional(shortest);
}

struct Found {
  std::uint32_t millis = 0;
  bool own = false;
  std::uint32_t event = 0;
};

}  // namespace

std::vector<SilentVoice> silent_voices(const VoiceBanks& banks, std::int32_t of, std::size_t most,
                                       std::span<const std::int32_t> known) {
  const VoiceBanks::Plays* const theirs = banks.plays(of);
  std::vector<std::uint32_t> own, common;
  for (std::uint32_t b = 0; b < banks.banks().size(); ++b) {
    if (theirs != nullptr && theirs->in(b)) own.push_back(b);
    if (banks.banks()[b].number == kMainVoiceBank) common.push_back(b);
  }
  std::vector<Found> found;
  for (const auto& [event, plays] : banks.every()) {
    const auto in = [&plays = plays](std::uint32_t b) { return plays.in(b); };
    const bool near = std::any_of(own.begin(), own.end(), in);
    if (!near && std::none_of(common.begin(), common.end(), in)) continue;
    if (const auto millis = silence_of(banks, plays)) found.push_back({*millis, near, event});
  }
  std::sort(found.begin(), found.end(), [](const Found& a, const Found& b) {
    return std::tuple(b.millis, b.own, a.event) < std::tuple(a.millis, a.own, b.event);
  });
  std::vector<SilentVoice> out;
  std::uint32_t tried = 0;
  for (const Found& f : found) {
    if (out.size() == most) break;
    if (!out.empty() && out.back().millis == f.millis && out.back().own == f.own) continue;
    if (++tried > kMostTried) break;
    if (const auto voice = banks.number_of(f.event, known)) out.push_back({*voice, f.millis, f.own});
  }
  return out;
}

}  // namespace en::dk
