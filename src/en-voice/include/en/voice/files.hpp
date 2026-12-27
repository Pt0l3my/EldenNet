#pragma once
// A voice file of the player's own (O277; proposal 0022), once the devkit's reader has made a sound of it: the
// stretches that a voice is best made from, and the sample of one, in the form a speech server takes. Whose files there
// are and which one is in use is own_voices.hpp's. Pure.
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "en/voice/client.hpp"
#include "en/voice/sound.hpp"

namespace en::voice {

inline constexpr double kVoiceKeptS = 60.0;  // so much of a longer file is kept, round its best stretch
static_assert(kVoiceKeptS <= kSoundMaxS);    // what is kept is read again as any sound is

// A part of a sound, in milliseconds from its beginning.
struct Stretch {
  std::uint32_t from_ms = 0, to_ms = 0;
  bool operator==(const Stretch&) const = default;
};
inline constexpr std::uint32_t kStretchLeastMs = 3'000, kStretchMostMs = 10'000, kStretchNearMs = 8'000;
inline constexpr std::size_t kStretches = 6;  // so many of a file are offered

// The stretches a voice is best made from, the best one first, at most kStretches, none over another: 3 to 10 seconds,
// the nearest to 8, that begin and end where the speaker pauses and hold as little silence as may be. A sound without
// such a pause gives the first eight seconds of its longest speech; one with less than three seconds gives nothing.
[[nodiscard]] std::vector<Stretch> best_stretches(const Sound& sound);

// The sample of a stretch: the near silence off its ends, one loudness. Nothing for less than three seconds or more
// than thirty.
[[nodiscard]] std::shared_ptr<const Sample> sample_of_stretch(const Sound& sound, Stretch part, std::string_view words);

// A file as EldenNet keeps it: a minute at most, and the stretches in it.
struct VoiceFile {
  Sound sound;
  std::vector<Stretch> parts;  // one at least
};
[[nodiscard]] std::optional<VoiceFile> kept_voice(Sound sound);

}  // namespace en::voice
