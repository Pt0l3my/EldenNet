#include "kernels.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#if defined(__x86_64__) || defined(_M_X64)
#define EN_RECALL_X64 1
#include <cpuid.h>
#include <immintrin.h>
#endif

namespace en::recall {
namespace {

float dot_plain(const float* a, const float* b, std::size_t n) {
  float s0 = 0, s1 = 0, s2 = 0, s3 = 0;
  std::size_t i = 0;
  for (; i + 4 <= n; i += 4) {
    s0 += a[i] * b[i];
    s1 += a[i + 1] * b[i + 1];
    s2 += a[i + 2] * b[i + 2];
    s3 += a[i + 3] * b[i + 3];
  }
  for (; i < n; ++i) s0 += a[i] * b[i];
  return s0 + s1 + s2 + s3;
}

void multiply_plain(const float* x, std::size_t n, std::size_t in, const std::int8_t* w, const float* scale,
                    const float* bias, std::size_t out, float* y) {
  for (std::size_t o = 0; o < out; ++o) {
    const std::int8_t* row = w + o * in;
    for (std::size_t t = 0; t < n; ++t) {
      const float* at = x + t * in;
      float s0 = 0, s1 = 0, s2 = 0, s3 = 0;
      std::size_t i = 0;
      for (; i + 4 <= in; i += 4) {
        s0 += at[i] * static_cast<float>(row[i]);
        s1 += at[i + 1] * static_cast<float>(row[i + 1]);
        s2 += at[i + 2] * static_cast<float>(row[i + 2]);
        s3 += at[i + 3] * static_cast<float>(row[i + 3]);
      }
      for (; i < in; ++i) s0 += at[i] * static_cast<float>(row[i]);
      y[t * out + o] = (s0 + s1 + s2 + s3) * scale[o] + bias[o];
    }
  }
}

void blocks_plain(const float* x, std::size_t n, std::size_t in, const std::int8_t* w, const float* scale,
                  std::size_t out, float* y) {
  const std::size_t blocks = in / kBlock;
  for (std::size_t o = 0; o < out; ++o, w += in, scale += blocks) {
    for (std::size_t t = 0; t < n; ++t) {
      float all = 0;
      for (std::size_t b = 0; b < blocks; ++b) {
        const float* at = x + t * in + b * kBlock;
        const std::int8_t* row = w + b * kBlock;
        float s = 0;
        for (std::size_t i = 0; i < kBlock; ++i) s += at[i] * static_cast<float>(row[i]);
        all += s * scale[b];
      }
      y[t * out + o] = all;
    }
  }
}

#ifdef EN_RECALL_X64
#define EN_RECALL_FAST __attribute__((target("avx2,fma")))

EN_RECALL_FAST float sum_of(__m256 v) {
  const __m128 half = _mm_add_ps(_mm256_castps256_ps128(v), _mm256_extractf128_ps(v, 1));
  const __m128 two = _mm_add_ps(half, _mm_movehl_ps(half, half));
  return _mm_cvtss_f32(_mm_add_ss(two, _mm_shuffle_ps(two, two, 1)));
}

EN_RECALL_FAST float dot_fast(const float* a, const float* b, std::size_t n) {
  __m256 s0 = _mm256_setzero_ps();
  __m256 s1 = _mm256_setzero_ps();
  std::size_t i = 0;
  for (; i + 16 <= n; i += 16) {
    s0 = _mm256_fmadd_ps(_mm256_loadu_ps(a + i), _mm256_loadu_ps(b + i), s0);
    s1 = _mm256_fmadd_ps(_mm256_loadu_ps(a + i + 8), _mm256_loadu_ps(b + i + 8), s1);
  }
  float s = sum_of(_mm256_add_ps(s0, s1));
  for (; i < n; ++i) s += a[i] * b[i];
  return s;
}

// A row of x as whole numbers of 16 bits, its largest 32,000: as good as the float for a product with one byte, and
// twice as many fit in a register. The two products of a pair are 2 * 127 * 32,000 at most, and a row of kInMax adds
// 256 of them into each sum of 32 bits, which holds 264; the sums are added up in 64. Answers what one step of them is
// worth.
constexpr float kMost = 32000.0F;
constexpr std::size_t kInMax = 4096;

EN_RECALL_FAST float whole_numbers(const float* x, std::size_t n, std::int16_t* to) {
  float most = 0;
  for (std::size_t i = 0; i < n; ++i) most = std::max(most, std::fabs(x[i]));
  if (!(most > 0) || !std::isfinite(most)) {
    std::fill(to, to + n, std::int16_t{0});
    return 0;
  }
  const float by = kMost / most;
  for (std::size_t i = 0; i < n; ++i) to[i] = static_cast<std::int16_t>(_mm_cvtss_si32(_mm_set_ss(x[i] * by)));
  return most / kMost;
}

EN_RECALL_FAST __m256i sixteen(const std::int8_t* w) {
  // SAFETY: an unaligned load of 16 of the row's bytes; the callers' loops end 16 or more before the row's end.
  return _mm256_cvtepi8_epi16(_mm_loadu_si128(reinterpret_cast<const __m128i*>(w)));
}

EN_RECALL_FAST __m256i add_products(__m256i sum, __m256i w, const std::int16_t* x) {
  // SAFETY: an unaligned load of 16 numbers, as above.
  return _mm256_add_epi32(sum, _mm256_madd_epi16(w, _mm256_loadu_si256(reinterpret_cast<const __m256i*>(x))));
}

// The eight sums together: each fits in 32 bits, but all of them needn't from a row of 529 on.
EN_RECALL_FAST std::int64_t sum_of(__m256i v) {
  const __m256i four = _mm256_add_epi64(_mm256_cvtepi32_epi64(_mm256_castsi256_si128(v)),
                                        _mm256_cvtepi32_epi64(_mm256_extracti128_si256(v, 1)));
  const __m128i two = _mm_add_epi64(_mm256_castsi256_si128(four), _mm256_extracti128_si256(four, 1));
  return _mm_cvtsi128_si64(_mm_add_epi64(two, _mm_unpackhi_epi64(two, two)));
}

// Four rows of x at a time: a row of W is widened once for all four.
EN_RECALL_FAST void multiply_fast(const float* x, std::size_t n, std::size_t in, const std::int8_t* w,
                                  const float* scale, const float* bias, std::size_t out, float* y) {
  if (in > kInMax) return multiply_plain(x, n, in, w, scale, bias, out, y);
  std::vector<std::int16_t> whole(n * in);
  std::vector<float> step(n);
  for (std::size_t t = 0; t < n; ++t) step[t] = whole_numbers(x + t * in, in, whole.data() + t * in);
  const std::size_t wide = in - in % 16;
  for (std::size_t o = 0; o < out; ++o) {
    const std::int8_t* row = w + o * in;
    std::size_t t = 0;
    for (; t + 4 <= n; t += 4) {
      const std::int16_t* a = whole.data() + t * in;
      const std::int16_t* b = a + in;
      const std::int16_t* c = b + in;
      const std::int16_t* d = c + in;
      __m256i sa = _mm256_setzero_si256(), sb = sa, sc = sa, sd = sa;
      for (std::size_t i = 0; i < wide; i += 16) {
        const __m256i v = sixteen(row + i);
        sa = add_products(sa, v, a + i);
        sb = add_products(sb, v, b + i);
        sc = add_products(sc, v, c + i);
        sd = add_products(sd, v, d + i);
      }
      std::int64_t ra = sum_of(sa), rb = sum_of(sb), rc = sum_of(sc), rd = sum_of(sd);
      for (std::size_t i = wide; i < in; ++i) {
        ra += a[i] * row[i];
        rb += b[i] * row[i];
        rc += c[i] * row[i];
        rd += d[i] * row[i];
      }
      y[t * out + o] = static_cast<float>(ra) * step[t] * scale[o] + bias[o];
      y[(t + 1) * out + o] = static_cast<float>(rb) * step[t + 1] * scale[o] + bias[o];
      y[(t + 2) * out + o] = static_cast<float>(rc) * step[t + 2] * scale[o] + bias[o];
      y[(t + 3) * out + o] = static_cast<float>(rd) * step[t + 3] * scale[o] + bias[o];
    }
    for (; t < n; ++t) {
      const std::int16_t* a = whole.data() + t * in;
      __m256i s = _mm256_setzero_si256();
      for (std::size_t i = 0; i < wide; i += 16) s = add_products(s, sixteen(row + i), a + i);
      std::int64_t r = sum_of(s);
      for (std::size_t i = wide; i < in; ++i) r += a[i] * row[i];
      y[t * out + o] = static_cast<float>(r) * step[t] * scale[o] + bias[o];
    }
  }
}

// A block's products with x's whole numbers, brought to their size and added to what is there.
EN_RECALL_FAST __m256 add_block(__m256 sum, __m256i low, __m256i high, __m256 scale, const std::int16_t* x) {
  const __m256i s = add_products(add_products(_mm256_setzero_si256(), low, x), high, x + 16);
  return _mm256_fmadd_ps(_mm256_cvtepi32_ps(s), scale, sum);
}

EN_RECALL_FAST void blocks_fast(const float* x, std::size_t n, std::size_t in, const std::int8_t* w,
                                const float* scale, std::size_t out, float* y) {
  const std::size_t blocks = in / kBlock;
  std::vector<std::int16_t> whole(n * in);
  std::vector<float> step(n);
  for (std::size_t t = 0; t < n; ++t) step[t] = whole_numbers(x + t * in, in, whole.data() + t * in);
  for (std::size_t o = 0; o < out; ++o, w += in, scale += blocks) {
    std::size_t t = 0;
    for (; t + 4 <= n; t += 4) {
      const std::int16_t* a = whole.data() + t * in;
      __m256 sa = _mm256_setzero_ps(), sb = sa, sc = sa, sd = sa;
      for (std::size_t b = 0; b < blocks; ++b, a += kBlock) {
        const __m256i low = sixteen(w + b * kBlock), high = sixteen(w + b * kBlock + 16);
        const __m256 by = _mm256_set1_ps(scale[b]);
        sa = add_block(sa, low, high, by, a);
        sb = add_block(sb, low, high, by, a + in);
        sc = add_block(sc, low, high, by, a + in * 2);
        sd = add_block(sd, low, high, by, a + in * 3);
      }
      y[t * out + o] = sum_of(sa) * step[t];
      y[(t + 1) * out + o] = sum_of(sb) * step[t + 1];
      y[(t + 2) * out + o] = sum_of(sc) * step[t + 2];
      y[(t + 3) * out + o] = sum_of(sd) * step[t + 3];
    }
    for (; t < n; ++t) {
      const std::int16_t* a = whole.data() + t * in;
      __m256 s = _mm256_setzero_ps();
      for (std::size_t b = 0; b < blocks; ++b, a += kBlock) {
        s = add_block(s, sixteen(w + b * kBlock), sixteen(w + b * kBlock + 16), _mm256_set1_ps(scale[b]), a);
      }
      y[t * out + o] = sum_of(s) * step[t];
    }
  }
}

// AVX2 and FMA, and a system that keeps their registers (XCR0's bits 1 and 2).
__attribute__((target("xsave"))) bool keeps_wide() { return (_xgetbv(0) & 6) == 6; }

bool fast_here() {
  unsigned a = 0, b = 0, c = 0, d = 0;
  if (__get_cpuid(1, &a, &b, &c, &d) == 0) return false;
  constexpr unsigned kFma = 1u << 12, kOsXsave = 1u << 27, kAvx = 1u << 28, kAvx2 = 1u << 5;
  if ((c & (kFma | kOsXsave | kAvx)) != (kFma | kOsXsave | kAvx)) return false;
  if (__get_cpuid_count(7, 0, &a, &b, &c, &d) == 0 || (b & kAvx2) == 0) return false;
  return keeps_wide();
}

constexpr Kernels kFast{multiply_fast, dot_fast, blocks_fast};
#endif

constexpr Kernels kPlain{multiply_plain, dot_plain, blocks_plain};

}  // namespace

const Kernels& plain_kernels() noexcept { return kPlain; }

const Kernels& best_kernels() noexcept {
#ifdef EN_RECALL_X64
  if (fast_here()) return kFast;
#endif
  return kPlain;
}

}  // namespace en::recall
