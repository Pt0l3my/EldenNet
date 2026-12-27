#include "one_rate.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace en::dk {
namespace {

constexpr std::size_t kParts = 512;     // of a sample: between two, the table's numbers are drawn in a straight line
constexpr double kCrossings = 24;       // of the sinc on each side
constexpr double kKept = 0.9;           // of half the lower rate: what lies above fades out until there
constexpr double kBeta = 8;             // Kaiser's window: some 80 dB
constexpr float kLoudest = 16;          // a file of floats may hold anything
constexpr std::size_t kSpare = 1 << 15;  // samples behind that are let go together

double bessel(double x) {  // the modified one of the first kind, order 0
  double sum = 1, term = 1;
  for (int k = 1; term > sum * 1e-12; ++k) {
    term *= (x / (2 * k)) * (x / (2 * k));
    sum += term;
  }
  return sum;
}

float sum_of(const float* line, const float* a, const float* b, float between, std::size_t n) noexcept {
  float sums[4] = {};
  for (std::size_t i = 0; i < n; i += 4) {  // `n` is a multiple of four
    for (std::size_t k = 0; k < 4; ++k) sums[k] += line[i + k] * (a[i + k] + between * (b[i + k] - a[i + k]));
  }
  return (sums[0] + sums[1]) + (sums[2] + sums[3]);
}

}  // namespace

OneRate::OneRate(std::uint32_t from, std::uint32_t to, std::size_t most) : from_(from), to_(to), most_(most) {
  if (from == to) return;
  const double keep = kKept * std::min(1.0, static_cast<double>(to) / from);
  half_ = (static_cast<std::size_t>(std::ceil(kCrossings / keep)) + 1) / 2 * 2;
  const std::size_t wide = 2 * half_;
  table_.resize((kParts + 1) * wide);
  const double whole = bessel(kBeta);
  for (std::size_t part = 0; part <= kParts; ++part) {
    const auto row = std::span(table_).subspan(part * wide, wide);
    double sum = 0;
    for (std::size_t i = 0; i < wide; ++i) {
      // From the place that is made to the sample: `part` of one beyond the middle's left.
      const double t = static_cast<double>(i) - static_cast<double>(half_ - 1) - static_cast<double>(part) / kParts;
      const double x = std::numbers::pi * keep * t, edge = t / static_cast<double>(half_);
      const double window = std::abs(edge) >= 1 ? 0 : bessel(kBeta * std::sqrt(1 - edge * edge)) / whole;
      const double v = (std::abs(x) < 1e-9 ? 1 : std::sin(x) / x) * window;
      row[i] = static_cast<float>(v);
      sum += v;
    }
    for (float& v : row) v = static_cast<float>(v / sum);  // a level that stays the same comes out the same
  }
  line_.assign(half_, 0.0F);
}

bool OneRate::take(std::span<const float> samples, std::size_t channels) {
  if (longer_ || channels == 0) return !longer_;
  for (std::size_t i = 0; i + channels <= samples.size(); i += channels) {
    float sum = 0;
    for (std::size_t c = 0; c < channels; ++c) {
      const float s = samples[i + c];
      sum += std::isfinite(s) ? std::clamp(s, -kLoudest, kLoudest) : 0.0F;
    }
    const float mean = sum / static_cast<float>(channels);
    if (half_ == 0) put(mean);
    else line_.push_back(mean);
  }
  if (half_ != 0) make();
  return !longer_;
}

void OneRate::put(float sample) {
  if (out_.size() == most_) {
    longer_ = true;
    return;
  }
  out_.push_back(static_cast<std::int16_t>(std::clamp(std::lround(sample * 32768.0F), -32768L, 32767L)));
}

void OneRate::make() {
  const std::size_t wide = 2 * half_;
  while (!longer_) {
    // `line_` begins with half a width of silence, so the samples around place q begin at q + 1 of it.
    const std::uint64_t at = next_ * from_ / to_ + 1, over = next_ * from_ % to_;
    const auto begin = static_cast<std::size_t>(at - first_);
    if (begin + wide > line_.size()) break;
    const std::uint64_t parts = over * kParts;
    const auto part = static_cast<std::size_t>(parts / to_);
    const float between = static_cast<float>(parts % to_) / static_cast<float>(to_);
    const float* const row = table_.data() + part * wide;
    put(sum_of(line_.data() + begin, row, row + wide, between, wide));
    ++next_;
  }
  const auto done = static_cast<std::size_t>(next_ * from_ / to_ + 1 - first_);
  if (done < kSpare) return;
  const std::size_t gone = std::min(done, line_.size());
  line_.erase(line_.begin(), line_.begin() + static_cast<std::ptrdiff_t>(gone));
  first_ += gone;
}

std::vector<std::int16_t> OneRate::end() {
  if (half_ != 0 && !longer_) {
    const std::uint64_t taken = first_ + line_.size() - half_;           // of the sound's own samples
    const std::uint64_t all = (taken * to_ + from_ - 1) / from_;        // that begin before its end
    line_.insert(line_.end(), 2 * half_, 0.0F);
    make();
    longer_ = all > most_;  // the silence behind it is no sound
    if (out_.size() > all) out_.resize(static_cast<std::size_t>(all));
  }
  line_.clear();
  return std::move(out_);
}

}  // namespace en::dk
