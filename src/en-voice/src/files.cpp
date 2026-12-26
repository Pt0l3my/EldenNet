#include "en/voice/files.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

namespace en::voice {
namespace {

constexpr int kFrameMs = 20;
constexpr std::uint32_t kPauseMs = 180;  // so much quiet is a pause between two sentences, and not one inside a word

struct Run {
  std::size_t from = 0, to = 0;  // frames, the last one not in it
};

// Where somebody speaks: runs of frames that aren't quiet, the shorter pauses inside them.
std::vector<Run> speech(const std::vector<float>& loud) {
  // Quiet is told by the file's own noise: a tenth of what its louder frames come to, and near silence at the least.
  std::vector<float> sorted = loud;
  std::sort(sorted.begin(), sorted.end());
  const float high = sorted.empty() ? 0.0f : sorted[sorted.size() * 9 / 10];
  const float quiet = std::max(0.01f, high * 0.1f);
  const std::size_t pause = kPauseMs / kFrameMs;
  std::vector<Run> out;
  for (std::size_t i = 0; i < loud.size(); ++i) {
    if (loud[i] < quiet) continue;
    if (!out.empty() && i - out.back().to < pause) {
      out.back().to = i + 1;
    } else {
      out.push_back({i, i + 1});
    }
  }
  return out;
}

std::uint32_t ms(std::size_t frames) noexcept { return static_cast<std::uint32_t>(frames * kFrameMs); }

}  // namespace

std::vector<Stretch> best_stretches(const Sound& sound) {
  const std::vector<Run> runs = speech(loudness_by(sound, kFrameMs));
  struct Found {
    Stretch at;
    double worth = 0;
  };
  std::vector<Found> all;
  for (std::size_t a = 0; a < runs.size(); ++a) {
    std::size_t spoken = 0;
    for (std::size_t b = a; b < runs.size(); ++b) {
      spoken += runs[b].to - runs[b].from;
      const std::uint32_t whole = ms(runs[b].to - runs[a].from);
      if (whole > kStretchMostMs) break;
      if (ms(spoken) < kStretchLeastMs) continue;
      // A second away from eight costs as much as a tenth of it silent.
      const double off = std::abs(static_cast<double>(whole) - static_cast<double>(kStretchNearMs)) / 1000.0;
      all.push_back({{ms(runs[a].from), ms(runs[b].to)}, static_cast<double>(ms(spoken)) / whole - 0.1 * off});
    }
  }
  std::stable_sort(all.begin(), all.end(), [](const Found& a, const Found& b) { return a.worth > b.worth; });
  std::vector<Stretch> out;
  for (const Found& f : all) {
    if (out.size() == kStretches) break;
    const bool over = std::any_of(out.begin(), out.end(),
                                  [&](const Stretch& o) { return f.at.from_ms < o.to_ms && o.from_ms < f.at.to_ms; });
    if (!over) out.push_back(f.at);
  }
  if (!out.empty()) return out;
  const auto longest = std::max_element(runs.begin(), runs.end(),
                                        [](const Run& a, const Run& b) { return a.to - a.from < b.to - b.from; });
  if (longest == runs.end() || ms(longest->to - longest->from) < kStretchLeastMs) return out;
  const std::uint32_t from = ms(longest->from);
  out.push_back({from, std::min(ms(longest->to), from + kStretchNearMs)});
  return out;
}

std::shared_ptr<const Sample> sample_of_stretch(const Sound& sound, Stretch part, std::string_view words) {
  if (sound.rate <= 0 || part.to_ms <= part.from_ms) return nullptr;
  const auto place = [&](std::uint32_t at) {
    return std::min(sound.samples.size(), static_cast<std::size_t>(static_cast<std::uint64_t>(at) *
                                                                   static_cast<std::uint64_t>(sound.rate) / 1000));
  };
  // A little on either side, where there is some: a word's first and last sound are quieter than the frames that count.
  const std::size_t from = place(part.from_ms > 80 ? part.from_ms - 80 : 0), to = place(part.to_ms + 80);
  if (from >= to) return nullptr;
  Sound cut{sound.rate,
            {sound.samples.begin() + static_cast<std::ptrdiff_t>(from),
             sound.samples.begin() + static_cast<std::ptrdiff_t>(to)}};
  trim_silence(cut);
  const double gain = gain_to(cut);
  for (std::int16_t& s : cut.samples) {
    s = static_cast<std::int16_t>(std::clamp(std::lround(static_cast<double>(s) * gain), -32768L, 32767L));
  }
  return make_sample(write_wav(cut), words);
}

std::optional<VoiceFile> kept_voice(Sound sound) {
  if (sound.rate <= 0 || sound.samples.empty()) return std::nullopt;
  // A stretch ends with a frame, and the sound may end within it: one of three seconds by its frames can be a little
  // less by its samples, and gives no voice.
  const auto useful = [&sound](std::vector<Stretch> of) {
    std::erase_if(of, [&](const Stretch& s) { return sample_of_stretch(sound, s, {}) == nullptr; });
    return of;
  };
  std::vector<Stretch> parts = best_stretches(sound);
  if (parts.empty()) return std::nullopt;
  const auto rate = static_cast<std::uint64_t>(sound.rate);
  const auto most = static_cast<std::uint32_t>(kVoiceKeptS * 1000.0);
  const auto whole = static_cast<std::uint32_t>(sound.samples.size() * 1000 / rate);
  if (sound.samples.size() > most * rate / 1000) {  // by samples, as read_wav counts: it has to be read again
    Stretch best = parts.front();
    const std::uint32_t middle = (best.from_ms + best.to_ms) / 2;
    const std::uint32_t from = std::min(middle > most / 2 ? middle - most / 2 : 0, whole - most);
    const auto first = static_cast<std::ptrdiff_t>(from * rate / 1000);
    const auto count = static_cast<std::ptrdiff_t>(most * rate / 1000);
    sound.samples = std::vector<std::int16_t>(sound.samples.begin() + first, sound.samples.begin() + first + count);
    best.from_ms -= from, best.to_ms -= from;
    parts = best_stretches(sound);  // of what is kept, whose quiet may be told a little otherwise
    if (parts.empty()) parts.push_back(best);
  }
  parts = useful(std::move(parts));
  if (parts.empty()) return std::nullopt;
  return VoiceFile{std::move(sound), std::move(parts)};
}

}  // namespace en::voice
