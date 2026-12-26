#include "en/voice/mixer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace en::voice {
namespace {

constexpr double kWidth = 0.7;       // how far to one side a voice goes: never quite out of the other ear
constexpr double kAroundM = 1.0;     // nearer than this it has less and less of a side
constexpr std::size_t kBlock = 64;   // frames between two looks at a voice's place
constexpr float kEase = 0.03f;       // of the way to it, each block: a tenth of a second or so in all
constexpr std::size_t kEndedMost = 256;

// The value at `at` between the samples of a sound, on a curve through the four around it.
float between(const std::vector<std::int16_t>& s, double at) noexcept {
  const auto i = static_cast<std::ptrdiff_t>(at);
  const auto f = static_cast<float>(at - static_cast<double>(i));
  const auto n = static_cast<std::ptrdiff_t>(s.size());
  const auto v = [&](std::ptrdiff_t k) {
    return k < 0 || k >= n ? 0.0f : static_cast<float>(s[static_cast<std::size_t>(k)]) / 32768.0f;
  };
  const float a = v(i - 1), b = v(i), c = v(i + 1), d = v(i + 2);
  return b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - d + f * (3.0f * (b - c) + d - a)));
}

}  // namespace

double loud_at(double m) noexcept {
  if (!(m < kGoneM)) return 0;  // a place that is no number too
  const double near_by = m <= kNearM ? 1.0 : 1.0 / (1.0 + kFarther * (m - kNearM));
  return m <= kFadesM ? near_by : near_by * (kGoneM - m) / (kGoneM - kFadesM);
}

std::array<double, 2> sides(const Ear& ear, const std::array<float, 3>& from) noexcept {
  const double x = static_cast<double>(from[0]) - static_cast<double>(ear.at[0]);
  const double z = static_cast<double>(from[2]) - static_cast<double>(ear.at[2]);
  const double level = std::hypot(x, z);
  if (!(level > 0.01) || !std::isfinite(level)) return {1, 1};
  const double right = (x * static_cast<double>(ear.right[0]) + z * static_cast<double>(ear.right[2])) / level;
  const double side = std::clamp(right, -1.0, 1.0) * kWidth * std::min(1.0, level / kAroundM);
  constexpr double kQuarter = 0.78539816339744831;
  const double a = (side + 1.0) * kQuarter;
  return {std::sqrt(2.0) * std::cos(a), std::sqrt(2.0) * std::sin(a)};
}

Mixer::Voice* Mixer::find(std::uint64_t id) {
  const auto it = std::find_if(voices_.begin(), voices_.end(), [&](const Voice& v) { return v.id == id; });
  return it == voices_.end() ? nullptr : &*it;
}

void Mixer::end(std::size_t index, bool cut) {
  const Voice& v = voices_[index];
  if (ended_.size() >= kEndedMost) ended_.erase(ended_.begin());  // nobody asks
  ended_.push_back({v.id, v.sounds, v.heard_s, false, true, cut});
  voices_.erase(voices_.begin() + static_cast<std::ptrdiff_t>(index));
}

void Mixer::add(std::uint64_t voice, Sound sound, int pause_ms) {
  Piece p;
  p.step = static_cast<double>(std::clamp(sound.rate, kRateMin, kRateMax)) / kMixRate;
  p.gain = static_cast<float>(gain_to(sound));
  p.silence = static_cast<std::size_t>(std::clamp(pause_ms, 0, 5000)) * (kMixRate / 1000);
  p.samples = std::move(sound.samples);
  const std::lock_guard lock(mutex_);
  Voice* v = find(voice);
  if (v == nullptr) {
    voices_.emplace_back();
    v = &voices_.back();
    v->id = voice;
  }
  if (v->fade == 0) v->pieces.push_back(std::move(p));  // one that is being stopped says no more
}

void Mixer::close(std::uint64_t voice) {
  const std::lock_guard lock(mutex_);
  if (Voice* v = find(voice)) v->closed = true;
}

void Mixer::stop_one(Voice& v, int fade_ms) {
  if (v.fade != 0) return;
  v.fade = std::max<std::size_t>(1, static_cast<std::size_t>(std::clamp(fade_ms, 0, 5000)) * (kMixRate / 1000));
  v.fading = v.fade;
}

void Mixer::stop(std::uint64_t voice, int fade_ms) {
  const std::lock_guard lock(mutex_);
  if (Voice* v = find(voice)) stop_one(*v, fade_ms);
}

void Mixer::stop_all(int fade_ms) {
  const std::lock_guard lock(mutex_);
  for (Voice& v : voices_) stop_one(v, fade_ms);
}

void Mixer::place(std::uint64_t voice, std::optional<std::array<float, 3>> from) {
  const std::lock_guard lock(mutex_);
  if (Voice* v = find(voice)) v->from = from;
}

void Mixer::listen(const Ear& ear) {
  const std::lock_guard lock(mutex_);
  ear_ = ear;
}

void Mixer::volume(double volume) {
  const std::lock_guard lock(mutex_);
  volume_ = static_cast<float>(std::clamp(volume, 0.0, 1.0));
}

std::vector<VoiceState> Mixer::states() {
  const std::lock_guard lock(mutex_);
  std::vector<VoiceState> out = std::exchange(ended_, {});
  for (const Voice& v : voices_) out.push_back({v.id, v.sounds, v.heard_s, v.pieces.empty(), false, false});
  return out;
}

bool Mixer::silent() const {
  const std::lock_guard lock(mutex_);
  return voices_.empty();
}

void Mixer::render(float* out, std::size_t frames) {
  std::fill(out, out + frames * 2, 0.0f);
  const std::lock_guard lock(mutex_);
  for (std::size_t k = 0; k < voices_.size();) {
    Voice& v = voices_[k];
    bool done = false;
    for (std::size_t from = 0; from < frames && !done; from += kBlock) {
      std::array<float, 2> to{1, 1};
      if (v.from) {
        const double dx = static_cast<double>((*v.from)[0]) - static_cast<double>(ear_.at[0]);
        const double dy = static_cast<double>((*v.from)[1]) - static_cast<double>(ear_.at[1]);
        const double dz = static_cast<double>((*v.from)[2]) - static_cast<double>(ear_.at[2]);
        const double loud = loud_at(std::sqrt(dx * dx + dy * dy + dz * dz));
        const std::array<double, 2> side = sides(ear_, *v.from);
        to = {static_cast<float>(loud * side[0]), static_cast<float>(loud * side[1])};
      }
      for (std::size_t c = 0; c < 2; ++c) {
        v.now[c] = v.begun ? v.now[c] + (to[c] * volume_ - v.now[c]) * kEase : to[c] * volume_;
      }
      v.begun = true;
      for (std::size_t i = from; i < std::min(frames, from + kBlock); ++i) {
        float fade = 1;
        if (v.fade != 0) {
          if (v.fading == 0) {
            done = true;
            break;
          }
          fade = static_cast<float>(v.fading--) / static_cast<float>(v.fade);
        }
        if (v.pieces.empty()) continue;
        Piece& p = v.pieces.front();
        if (p.silence > 0) {
          --p.silence;
          continue;
        }
        const float s = between(p.samples, v.at) * p.gain * fade;
        out[i * 2] += s * v.now[0];
        out[i * 2 + 1] += s * v.now[1];
        v.at += p.step;
        v.heard_s += 1.0 / kMixRate;
        if (v.at >= static_cast<double>(p.samples.size())) {
          v.pieces.pop_front();
          v.at = 0;
          ++v.sounds;
        }
      }
    }
    if (done || (v.closed && v.pieces.empty())) {
      end(k, done);
    } else {
      ++k;
    }
  }
  for (std::size_t i = 0; i < frames * 2; ++i) out[i] = std::clamp(out[i], -1.0f, 1.0f);
}

}  // namespace en::voice
