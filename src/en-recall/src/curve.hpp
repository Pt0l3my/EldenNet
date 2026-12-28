#pragma once
// The bend both nets have between their two steps.
#include <array>
#include <cmath>
#include <cstddef>

namespace en::recall {

// x's own normal curve ("gelu"), from a table: x times the share of a normal spread that lies below x.
class Curve {
 public:
  Curve() {
    for (std::size_t i = 0; i < at_.size(); ++i) {
      const double x = kLow + static_cast<double>(i) / kSteps;
      at_[i] = static_cast<float>(x * 0.5 * (1.0 + std::erf(x / std::sqrt(2.0))));
    }
  }
  [[nodiscard]] float operator()(float x) const noexcept {
    if (!(x > kLow)) return 0.0F;  // and what is no number
    if (x >= -kLow) return x;
    const float f = (x - kLow) * kSteps;
    const auto i = static_cast<std::size_t>(f);
    const float part = f - static_cast<float>(i);
    return at_[i] + part * (at_[i + 1] - at_[i]);
  }

 private:
  static constexpr float kLow = -8.0F, kSteps = 256.0F;
  std::array<float, static_cast<std::size_t>(16 * 256) + 2> at_{};
};

}  // namespace en::recall
