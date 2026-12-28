#pragma once
// The two loops nearly all of the model's time goes into, in two ways: for processors with AVX2 and FMA, and plain.
#include <cstddef>
#include <cstdint>

namespace en::recall {

inline constexpr std::size_t kBlock = 32;

struct Kernels {
  // y = x * W + b for `n` rows of x: W has `out` rows of `in` bytes, each row with its scale. y's rows are `out` wide.
  void (*multiply)(const float* x, std::size_t n, std::size_t in, const std::int8_t* w, const float* scale,
                   const float* bias, std::size_t out, float* y);
  float (*dot)(const float* a, const float* b, std::size_t n);
  // The same with a scale for every kBlock numbers of a row, `in` being so many times kBlock, and nothing added.
  void (*multiply_blocks)(const float* x, std::size_t n, std::size_t in, const std::int8_t* w, const float* scale,
                          std::size_t out, float* y);
};

[[nodiscard]] const Kernels& plain_kernels() noexcept;
// The fast ones when this processor and its system have what they need, else the plain ones.
[[nodiscard]] const Kernels& best_kernels() noexcept;

}  // namespace en::recall
