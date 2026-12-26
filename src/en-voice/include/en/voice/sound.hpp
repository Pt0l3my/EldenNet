#pragma once
// A piece of speech as plain samples: one channel, 16 bits. Read from what a server sends (WAV or raw samples), written
// as WAV for a sample, and brought to the loudness the mixer plays (SN09 §4, §6.2). Pure.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace en::voice {

inline constexpr int kRateMin = 8000;
inline constexpr int kRateMax = 48000;
// One sentence is never this long: what a server sends beyond it is a fault of its model, which didn't stop.
inline constexpr double kSoundMaxS = 60.0;

struct Sound {
  int rate = 0;
  std::vector<std::int16_t> samples;

  [[nodiscard]] double seconds() const noexcept {
    return rate > 0 ? static_cast<double>(samples.size()) / static_cast<double>(rate) : 0.0;
  }
};

// A WAV file's sound: PCM of 16, 24 or 32 bits or 32-bit floats, one or two channels (two are averaged), 8 to 48 kHz.
// Nothing when it is no such file, is empty, or is longer than kSoundMaxS. A size of 0xFFFFFFFF or 0, which a server
// that streams writes for one it doesn't know yet, or one past the end, means the rest of the file.
[[nodiscard]] std::optional<Sound> read_wav(std::string_view file);

// Raw 16-bit samples, low byte first, one channel; an odd byte at the end is left out. Nothing when there are none, the
// rate is out of range or it is longer than kSoundMaxS.
[[nodiscard]] std::optional<Sound> read_pcm(std::string_view bytes, int rate);

[[nodiscard]] std::string write_wav(const Sound& sound);

// The loudness of a sound where it speaks: the root mean square of the 20 ms frames that aren't near silence, from 0 to
// 1; 0 for a silent sound.
[[nodiscard]] double loudness(const Sound& sound) noexcept;

// How loud each `frame_ms` of it is, from 0 to 1, the last one as short as it is.
[[nodiscard]] std::vector<float> loudness_by(const Sound& sound, int frame_ms);

// What brings a sound to `target` loudness: at most `most` (a whisper stays one) and never so much that its highest
// sample leaves the range. 1 for a silent sound.
[[nodiscard]] double gain_to(const Sound& sound, double target = 0.1, double most = 4.0) noexcept;

// Takes the near silence off both ends, but for `keep_ms` of it: servers pad a sentence, and the pauses between two are
// ours. A sound that is silent throughout becomes empty.
void trim_silence(Sound& sound, int keep_ms = 60);

}  // namespace en::voice
