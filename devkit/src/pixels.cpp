#include "en/dk/pixels.hpp"

#include <algorithm>
#include <string_view>

namespace en::dk {
namespace {

// A block's bits from its first byte's lowest on.
class Bits {
 public:
  explicit Bits(std::span<const std::byte, 16> block) noexcept {
    for (std::size_t i = 0; i < 8; ++i) {
      low_ |= std::to_integer<std::uint64_t>(block[i]) << (8 * i);
      high_ |= std::to_integer<std::uint64_t>(block[8 + i]) << (8 * i);
    }
  }
  // The next `n` bits, 0 to 8 of them.
  std::uint32_t take(std::uint32_t n) noexcept {
    if (n == 0) return 0;
    const auto v = static_cast<std::uint32_t>(low_ & ((1u << n) - 1));
    low_ = low_ >> n | high_ << (64 - n);
    high_ >>= n;
    return v;
  }

 private:
  std::uint64_t low_ = 0, high_ = 0;
};

struct Mode {
  std::uint8_t subsets, partition, rotation, selector;  // how many; the bits that name each choice
  std::uint8_t colour, alpha;                           // bits of an end's part; no alpha: 255
  std::uint8_t own_low, shared_low;                     // lowest bits: one an end, or one a subset
  std::uint8_t index, second;                           // bits of a pixel's number, and of its second one
};
constexpr std::array<Mode, 8> kModes = {{
    {3, 4, 0, 0, 4, 0, 1, 0, 3, 0},
    {2, 6, 0, 0, 6, 0, 0, 1, 3, 0},
    {3, 6, 0, 0, 5, 0, 0, 0, 2, 0},
    {2, 6, 0, 0, 7, 0, 1, 0, 2, 0},
    {1, 0, 2, 1, 5, 6, 0, 0, 2, 3},
    {1, 0, 2, 0, 7, 8, 0, 0, 2, 2},
    {1, 0, 0, 0, 7, 7, 1, 0, 4, 0},
    {2, 6, 0, 0, 5, 5, 1, 0, 2, 0},
}};

// Which subset each of the 16 pixels belongs to, for each way to part a block in two and in three.
constexpr std::array<std::string_view, 64> kTwo = {
    "0011001100110011", "0001000100010001", "0111011101110111", "0001001100110111", "0000000100010011",
    "0011011101111111", "0001001101111111", "0000000100110111", "0000000000010011", "0011011111111111",
    "0000000101111111", "0000000000010111", "0001011111111111", "0000000011111111", "0000111111111111",
    "0000000000001111", "0000100011101111", "0111000100000000", "0000000010001110", "0111001100010000",
    "0011000100000000", "0000100011001110", "0000000010001100", "0111001100110001", "0011000100010000",
    "0000100010001100", "0110011001100110", "0011011001101100", "0001011111101000", "0000111111110000",
    "0111000110001110", "0011100110011100", "0101010101010101", "0000111100001111", "0101101001011010",
    "0011001111001100", "0011110000111100", "0101010110101010", "0110100101101001", "0101101010100101",
    "0111001111001110", "0001001111001000", "0011001001001100", "0011101111011100", "0110100110010110",
    "0011110011000011", "0110011010011001", "0000011001100000", "0100111001000000", "0010011100100000",
    "0000001001110010", "0000010011100100", "0110110010010011", "0011011011001001", "0110001110011100",
    "0011100111000110", "0110110011001001", "0110001100111001", "0111111010000001", "0001100011100111",
    "0000111100110011", "0011001111110000", "0010001011101110", "0100010001110111"};
constexpr std::array<std::string_view, 64> kThree = {
    "0011001102212222", "0001001122112221", "0000200122112211", "0222002200110111", "0000000011221122",
    "0011001100220022", "0022002211111111", "0011001122112211", "0000000011112222", "0000111111112222",
    "0000111122222222", "0012001200120012", "0112011201120112", "0122012201220122", "0011011211221222",
    "0011200122002220", "0001001101121122", "0111001120012200", "0000112211221122", "0022002200221111",
    "0111011102220222", "0001000122212221", "0000001101220122", "0000110022102210", "0122012200110000",
    "0012001211222222", "0110122112210110", "0000011012211221", "0022110211020022", "0110011020022222",
    "0011012201220011", "0000200022112221", "0000000211221222", "0222002200120011", "0011001200220222",
    "0120012001200120", "0000111122220000", "0120120120120120", "0120201212010120", "0011220011220011",
    "0011112222000011", "0101010122222222", "0000000021212121", "0022112200221122", "0022001100220011",
    "0220122102201221", "0101222222220101", "0000212121212121", "0101010101012222", "0222011102220111",
    "0002111200021112", "0000211221122112", "0222011101110222", "0002111211120002", "0110011001102222",
    "0000000021122112", "0110011022222222", "0022001100110022", "0022112211220022", "0000000000002112",
    "0002000100020001", "0222122202221222", "0101222222222222", "0111201122012220"};

// The pixel of a subset whose number has its highest bit left out, since it is 0. In the first subset it is pixel 0;
// here are the second's of two, and the second's and the third's of three.
constexpr std::array<std::uint8_t, 64> kSecondOfTwo = {
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15,  2,  8,  2,  2,  8,  8, 15,  2,  8,  2,  2,  8,  8,  2,  2,
    15, 15,  6,  8,  2,  8, 15, 15,  2,  8,  2,  2,  2, 15, 15,  6,
     6,  2,  6,  8, 15, 15,  2,  2, 15, 15, 15, 15, 15,  2,  2, 15};
constexpr std::array<std::uint8_t, 64> kSecondOfThree = {
     3,  3, 15, 15,  8,  3, 15, 15,  8,  8,  6,  6,  6,  5,  3,  3,
     3,  3,  8, 15,  3,  3,  6, 10,  5,  8,  8,  6,  8,  5, 15, 15,
     8, 15,  3,  5,  6, 10,  8, 15, 15,  3, 15,  5, 15, 15, 15, 15,
     3, 15,  5,  5,  5,  8,  5, 10,  5, 10,  8, 13, 15, 12,  3,  3};
constexpr std::array<std::uint8_t, 64> kThirdOfThree = {
    15,  8,  8,  3, 15, 15,  3,  8, 15, 15, 15, 15, 15, 15, 15,  8,
    15,  8, 15,  3, 15,  8, 15,  8,  3, 15,  6, 10, 15, 15, 10,  8,
    15,  3, 15, 10, 10,  8,  9, 10,  6, 15,  8, 15,  3,  6,  6,  8,
    15,  3, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,  3, 15, 15,  8};

constexpr bool parts_hold() {
  for (std::size_t p = 0; p < 64; ++p) {
    if (kTwo[p].size() != 16 || kThree[p].size() != 16 || kTwo[p][0] != '0' || kThree[p][0] != '0' ||
        kTwo[p][kSecondOfTwo[p]] != '1' || kThree[p][kSecondOfThree[p]] != '1' || kThree[p][kThirdOfThree[p]] != '2') {
      return false;
    }
  }
  return true;
}
static_assert(parts_hold());

std::uint32_t subset_of(std::uint32_t subsets, std::uint32_t partition, std::uint32_t pixel) noexcept {
  if (subsets == 1) return 0;
  return static_cast<std::uint32_t>((subsets == 2 ? kTwo : kThree)[partition][pixel] - '0');
}

bool left_out(std::uint32_t subsets, std::uint32_t partition, std::uint32_t pixel) noexcept {
  return pixel == 0 || (subsets == 2 && pixel == kSecondOfTwo[partition]) ||
         (subsets == 3 && (pixel == kSecondOfThree[partition] || pixel == kThirdOfThree[partition]));
}

// `bits` of a part, 4 to 8 of them, as a byte: its highest bits stand again below it.
std::uint32_t widened(std::uint32_t v, std::uint32_t bits) noexcept {
  v <<= 8 - bits;
  return v | v >> bits;
}

std::uint8_t between(std::uint32_t a, std::uint32_t b, std::uint32_t index, std::uint32_t bits) noexcept {
  constexpr std::array<std::uint32_t, 4> k2 = {0, 21, 43, 64};
  constexpr std::array<std::uint32_t, 8> k3 = {0, 9, 18, 27, 37, 46, 55, 64};
  constexpr std::array<std::uint32_t, 16> k4 = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
  const std::uint32_t w = bits == 2 ? k2[index] : bits == 3 ? k3[index] : k4[index];
  return static_cast<std::uint8_t>(((64 - w) * a + w * b + 32) >> 6);
}

// The mean of a picture's pixels from (x0, y0) to before (x1, y1), a colour counted by its alpha; nothing at all where
// none is seen. The picture is `width` pixels wide.
void mean_of(std::span<const std::uint8_t> pixels, std::uint64_t width, std::uint64_t x0, std::uint64_t y0,
             std::uint64_t x1, std::uint64_t y1, std::uint8_t* to) noexcept {
  std::uint64_t sum[3] = {}, seen = 0;
  for (std::uint64_t y = y0; y < y1; ++y) {
    const std::uint8_t* p = pixels.data() + (y * width + x0) * 4;
    for (std::uint64_t x = x0; x < x1; ++x, p += 4) {
      for (std::size_t part = 0; part < 3; ++part) sum[part] += std::uint64_t{p[part]} * p[3];
      seen += p[3];
    }
  }
  const std::uint64_t each = (x1 - x0) * (y1 - y0);
  for (std::size_t part = 0; part < 3; ++part) {
    to[part] = seen == 0 ? std::uint8_t{0} : static_cast<std::uint8_t>((sum[part] + seen / 2) / seen);
  }
  to[3] = static_cast<std::uint8_t>((seen + each / 2) / each);
}

}  // namespace

void read_bc7(std::span<const std::byte, 16> block, BlockPixels& out) noexcept {
  out.fill(0);
  Bits bits(block);
  std::uint32_t number = 0;
  while (number < 8 && bits.take(1) == 0) ++number;
  if (number == 8) return;
  const Mode& m = kModes[number];
  const std::uint32_t partition = bits.take(m.partition), rotation = bits.take(m.rotation);
  const std::uint32_t selector = bits.take(m.selector);

  // Every end's red, then every end's green, blue and alpha, then the lowest bits.
  const std::uint32_t ends = m.subsets * 2u;
  std::array<std::array<std::uint32_t, 4>, 6> end{};
  for (std::uint32_t part = 0; part < 4; ++part) {
    for (std::uint32_t e = 0; e < ends; ++e) end[e][part] = bits.take(part < 3 ? m.colour : m.alpha);
  }
  const std::uint32_t low = m.own_low + m.shared_low;
  std::uint32_t bit = 0;
  for (std::uint32_t e = 0; e < ends; ++e) {
    if (m.own_low != 0 || (m.shared_low != 0 && e % 2 == 0)) bit = bits.take(1);
    for (std::uint32_t part = 0; part < 4; ++part) {
      const std::uint32_t width = part < 3 ? m.colour : m.alpha;
      end[e][part] = width == 0 ? 255 : widened(end[e][part] << low | (low != 0 ? bit : 0), width + low);
    }
  }

  std::array<std::uint32_t, 16> first{}, second{};
  for (std::uint32_t i = 0; i < 16; ++i) first[i] = bits.take(m.index - (left_out(m.subsets, partition, i) ? 1u : 0u));
  if (m.second != 0) {
    for (std::uint32_t i = 0; i < 16; ++i) second[i] = bits.take(m.second - (i == 0 ? 1u : 0u));
  }
  for (std::uint32_t i = 0; i < 16; ++i) {
    const std::uint32_t s = subset_of(m.subsets, partition, i);
    const auto &a = end[2 * s], &b = end[2 * s + 1];
    // One number does for all four parts, or one for the colour and one for alpha; the selector swaps the two.
    const bool swapped = selector != 0;
    const std::uint32_t colour = swapped ? second[i] : first[i], colour_bits = swapped ? m.second : m.index;
    const std::uint32_t alpha = m.second == 0 || swapped ? first[i] : second[i];
    const std::uint32_t alpha_bits = m.second == 0 || swapped ? m.index : m.second;
    std::uint8_t* const p = out.data() + std::size_t{4} * i;
    for (std::uint32_t part = 0; part < 3; ++part) p[part] = between(a[part], b[part], colour, colour_bits);
    p[3] = between(a[3], b[3], alpha, alpha_bits);
    if (rotation != 0) std::swap(p[3], p[rotation - 1]);
  }
}

void read_bc1(std::span<const std::byte, 8> block, BlockPixels& out) noexcept {
  const auto at = [&](std::size_t i) { return std::to_integer<std::uint32_t>(block[i]); };
  const std::uint32_t a = at(0) | at(1) << 8, b = at(2) | at(3) << 8;
  const bool four = a > b;  // four colours, or three and none at all
  std::array<std::array<std::uint8_t, 4>, 4> colour{};
  constexpr std::array<std::uint32_t, 3> kShift = {11, 5, 0}, kMost = {31, 63, 31};
  for (std::size_t part = 0; part < 3; ++part) {
    const std::uint32_t x = a >> kShift[part] & kMost[part], y = b >> kShift[part] & kMost[part];
    // (x * p + y * q) / (p + q) of the most there can be, as the nearest of 0 to 255.
    const auto mixed = [&](std::uint32_t p, std::uint32_t q) {
      const std::uint32_t whole = (p + q) * kMost[part];
      return static_cast<std::uint8_t>((2 * 255 * (x * p + y * q) + whole) / (2 * whole));
    };
    colour[0][part] = mixed(1, 0);
    colour[1][part] = mixed(0, 1);
    colour[2][part] = four ? mixed(2, 1) : mixed(1, 1);
    colour[3][part] = four ? mixed(1, 2) : std::uint8_t{0};
  }
  for (std::size_t c = 0; c < 4; ++c) colour[c][3] = c < 3 || four ? 255 : 0;
  for (std::size_t i = 0; i < 16; ++i) {
    const auto& c = colour[at(4 + i / 4) >> (2 * (i % 4)) & 3];
    std::copy(c.begin(), c.end(), out.begin() + static_cast<std::ptrdiff_t>(4 * i));
  }
}

proto::Expected<std::vector<std::uint8_t>, Fault> to_rgba(const Image& image, const PixelLimits& limits) {
  return to_rgba(image, PixelArea{0, 0, image.width, image.height}, limits);
}

proto::Expected<std::vector<std::uint8_t>, Fault> to_rgba(const Image& image, const PixelArea& area,
                                                          const PixelLimits& limits) {
  const bool bc1 = image.format == PixelFormat::Bc1;
  if (!bc1 && image.format != PixelFormat::Bc7) {
    return proto::Unexpected(Fault{FaultKind::Unsupported, 0, static_cast<std::uint64_t>(image.format), 0});
  }
  const std::uint64_t bytes = std::uint64_t{area.width} * area.height * 4;
  if (image.width > 0x10000 || image.height > 0x10000 || bytes > limits.max_bytes) {
    return proto::Unexpected(Fault{FaultKind::TooLarge, 0, bytes, limits.max_bytes});
  }
  const std::uint64_t right = std::uint64_t{area.x} + area.width, bottom = std::uint64_t{area.y} + area.height;
  if (right > image.width || bottom > image.height) {
    return proto::Unexpected(Fault{FaultKind::Malformed, 0, std::max(right, bottom), 0});
  }
  const std::uint64_t across = (std::uint64_t{image.width} + 3) / 4, down = (std::uint64_t{image.height} + 3) / 4;
  const std::uint64_t size = bc1 ? 8 : 16;
  if (image.pixels.size() < across * down * size) {
    return proto::Unexpected(Fault{FaultKind::Malformed, 0, image.pixels.size(), across * down * size});
  }
  std::vector<std::uint8_t> out(static_cast<std::size_t>(bytes));
  if (out.empty()) return out;
  BlockPixels block;
  for (std::uint64_t y = area.y / 4 * 4; y < bottom; y += 4) {
    for (std::uint64_t x = area.x / 4 * 4; x < right; x += 4) {
      const auto from = image.pixels.subspan(static_cast<std::size_t>((y / 4 * across + x / 4) * size));
      if (bc1) {
        read_bc1(from.first<8>(), block);
      } else {
        read_bc7(from.first<16>(), block);
      }
      // The first and the last blocks may reach over the piece's edges, and the last over the image's too.
      const std::uint64_t left = std::max<std::uint64_t>(x, area.x), end = std::min(x + 4, right);
      for (std::uint64_t line = std::max<std::uint64_t>(y, area.y); line < std::min(y + 4, bottom); ++line) {
        const auto* const first = block.data() + 4 * ((line - y) * 4 + left - x);
        std::copy(first, first + 4 * (end - left),
                  out.begin() + static_cast<std::ptrdiff_t>(((line - area.y) * area.width + left - area.x) * 4));
      }
    }
  }
  return out;
}

proto::Expected<PictureTile, Fault> picture_tile(const Image& image, std::uint32_t level, std::uint32_t column,
                                                 std::uint32_t row, std::uint32_t side) {
  const std::uint32_t held = std::min(level, std::max(image.levels, 1u) - 1);
  const Image from = level_of(image, held);
  const std::uint64_t left = std::uint64_t{column} * side, top = std::uint64_t{row} * side;
  const std::uint64_t width = level > 31 ? 0 : std::max(image.width >> level, 1u);
  const std::uint64_t height = level > 31 ? 0 : std::max(image.height >> level, 1u);
  if (side == 0 || side > 0x1000 || left >= width || top >= height) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, std::max(left, top), std::max(width, height)}};
  }
  const std::uint64_t by = std::uint64_t{1} << (level - held);  // pixels of `from` along one of the tile's
  // Where a pixel of the level begins, and where the last of a row or a column ends.
  const auto at = [by](std::uint64_t n, std::uint64_t all, std::uint32_t whole) { return n == all ? whole : n * by; };
  const std::uint64_t right = std::min(left + side, width), bottom = std::min(top + side, height);
  const std::uint64_t x0 = left * by, x1 = at(right, width, from.width);
  PictureTile out;
  out.pixels.resize(std::size_t{side} * side * 4);
  const std::uint64_t strip = std::max<std::uint64_t>(4 / by, 1);  // rows of the tile that take whole blocks
  for (std::uint64_t begin = top; begin < bottom; begin += strip) {
    const std::uint64_t end = std::min(begin + strip, bottom), y0 = begin * by, y1 = at(end, height, from.height);
    const PixelArea area{static_cast<std::uint32_t>(x0), static_cast<std::uint32_t>(y0),
                         static_cast<std::uint32_t>(x1 - x0), static_cast<std::uint32_t>(y1 - y0)};
    const auto pixels = to_rgba(from, area);
    if (!pixels) return proto::Unexpected{pixels.error()};
    for (std::uint64_t y = begin; y < end; ++y) {
      for (std::uint64_t x = left; x < right; ++x) {
        std::uint8_t* const to = out.pixels.data() + ((y - top) * side + x - left) * 4;
        if (by == 1) {  // as it is stored, and a colour that can't be seen with it
          std::copy_n(pixels->data() + ((y - y0) * area.width + x - x0) * 4, 4, to);
        } else {
          mean_of(*pixels, area.width, x * by - x0, y * by - y0, at(x + 1, width, from.width) - x0,
                  at(y + 1, height, from.height) - y0, to);
        }
        if (to[3] != 0) ++out.seen;
      }
    }
  }
  return out;
}

proto::Expected<std::vector<std::uint8_t>, Fault> shrink_rgba(std::span<const std::uint8_t> pixels,
                                                              std::uint32_t width, std::uint32_t height,
                                                              std::uint32_t by) {
  const std::uint64_t bytes = std::uint64_t{width} * height;  // of a quarter
  if (by == 0 || width % by != 0 || height % by != 0 || pixels.size() % 4 != 0 || pixels.size() / 4 != bytes) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, pixels.size(), by}};
  }
  if (by == 1) return std::vector<std::uint8_t>(pixels.begin(), pixels.end());
  const std::size_t across = width / by, down = height / by;
  std::vector<std::uint8_t> out(across * down * 4);
  for (std::size_t y = 0; y < down; ++y) {
    for (std::size_t x = 0; x < across; ++x) {
      mean_of(pixels, width, x * by, y * by, (x + 1) * by, (y + 1) * by, out.data() + (y * across + x) * 4);
    }
  }
  return out;
}

}  // namespace en::dk
