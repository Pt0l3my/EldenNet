// Packed pixels: a block of each of BC7's eight modes with values worked out by hand from the format's description, and
// every way to part a block against the digest of what another decoder makes of the same blocks (pixels_check.py).
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "en/dk/pixels.hpp"
#include "en/dk/sha256.hpp"

using namespace en::dk;

namespace {

using Pixel = std::array<int, 4>;

// Writes a block's fields in their order, each from its lowest bit on.
struct Fields {
  std::array<std::byte, 16> block{};
  unsigned at = 0;
  Fields& put(unsigned bits, unsigned value) {
    for (unsigned i = 0; i < bits; ++i, ++at) {
      if (value >> i & 1) block[at / 8] |= static_cast<std::byte>(1u << (at % 8));
    }
    return *this;
  }
  Fields& each(unsigned bits, std::initializer_list<unsigned> values) {
    for (const unsigned v : values) put(bits, v);
    return *this;
  }
};

Pixel pixel(const Fields& f, std::size_t i) {
  BlockPixels out;
  read_bc7(f.block, out);
  return {out[4 * i], out[4 * i + 1], out[4 * i + 2], out[4 * i + 3]};
}

std::vector<std::byte> blocks_of(std::uint64_t seed, std::size_t count, std::size_t size) {
  std::vector<std::byte> out;
  for (std::size_t i = 0; i < count * size; ++i) {
    seed = seed * 6364136223846793005u + 1442695040888963407u;
    out.push_back(static_cast<std::byte>(seed >> 56));
  }
  return out;
}

}  // namespace

TEST_CASE("bc7: mode 0, three subsets, four bits and one of its own") {
  Fields f;
  f.put(1, 1).put(4, 0);  // parted 0011 0011 0221 2222; pixels 0, 3 and 15 have a bit less
  f.each(4, {15, 0, 8, 0, 1, 0}).each(4, {0, 0, 0, 0, 0, 0}).each(4, {0, 0, 0, 0, 0, 0}).each(1, {1, 0, 0, 1, 1, 1});
  f.put(2, 0).put(3, 7).put(3, 4).put(2, 0).put(3, 0).put(3, 0).put(3, 0).put(3, 0).put(3, 0).put(3, 7);
  CHECK(pixel(f, 0) == Pixel{255, 8, 8, 255});  // 11111; 00001 is 00001000
  CHECK(pixel(f, 1) == Pixel{0, 0, 0, 255});
  CHECK(pixel(f, 2) == Pixel{60, 5, 5, 255});   // 10000 is 10000100, 132: (27 * 132 + 37 * 8 + 32) / 64
  CHECK(pixel(f, 9) == Pixel{8, 8, 8, 255});    // the third subset's other end
}

TEST_CASE("bc7: mode 1, two subsets, six bits and one that a subset's ends share") {
  Fields f;
  f.put(2, 2).put(6, 17);  // 0111 0001 0000 0000; pixels 0 and 2 have a bit less
  f.each(6, {63, 0, 32, 1}).each(6, {0, 0, 0, 0}).each(6, {0, 0, 0, 0}).each(1, {1, 0});
  f.put(2, 0).put(3, 7).put(2, 2).put(3, 0).put(3, 7);
  CHECK(pixel(f, 0) == Pixel{255, 2, 2, 255});  // 0000001 is 00000010
  CHECK(pixel(f, 1) == Pixel{4, 0, 0, 255});
  CHECK(pixel(f, 2) == Pixel{94, 0, 0, 255});   // 1000000 is 10000001, 129: (46 * 129 + 18 * 4 + 32) / 64
  CHECK(pixel(f, 4) == Pixel{2, 2, 2, 255});
}

TEST_CASE("bc7: mode 2, three subsets, five bits") {
  Fields f;
  f.put(3, 4).put(6, 63);  // 0111 2011 2201 2220; pixels 0, 3 and 8 have a bit less
  f.each(5, {0, 0, 0, 0, 0, 0}).each(5, {0, 0, 0, 0, 0, 0}).each(5, {31, 0, 16, 1, 8, 0});
  f.put(1, 1).put(2, 3).put(2, 0).put(1, 1).put(2, 2);
  CHECK(pixel(f, 0) == Pixel{0, 0, 171, 255});  // (43 * 255 + 32) / 64
  CHECK(pixel(f, 1) == Pixel{0, 0, 8, 255});
  CHECK(pixel(f, 2) == Pixel{0, 0, 132, 255});
  CHECK(pixel(f, 3) == Pixel{0, 0, 91, 255});   // (43 * 132 + 21 * 8 + 32) / 64
  CHECK(pixel(f, 4) == Pixel{0, 0, 22, 255});   // 01000 is 01000010, 66: (21 * 66 + 32) / 64
}

TEST_CASE("bc7: mode 3, two subsets, seven bits and one of its own") {
  Fields f;
  f.put(4, 8).put(6, 0);  // 0011 0011 0011 0011; pixels 0 and 15 have a bit less
  f.each(7, {0, 0, 0, 0}).each(7, {127, 0, 64, 16}).each(7, {0, 0, 0, 0}).each(1, {1, 0, 1, 0});
  f.put(1, 0).put(2, 1).put(2, 2);
  for (int i = 3; i < 15; ++i) f.put(2, 0);
  f.put(1, 1);
  CHECK(f.at == 128);
  CHECK(pixel(f, 0) == Pixel{1, 255, 1, 255});
  CHECK(pixel(f, 1) == Pixel{1, 171, 1, 255});  // (43 * 1 + 32) / 64
  CHECK(pixel(f, 2) == Pixel{0, 64, 0, 255});   // (21 * 129 + 43 * 32 + 32) / 64
  CHECK(pixel(f, 15) == Pixel{1, 97, 1, 255});  // (43 * 129 + 21 * 32 + 32) / 64
}

TEST_CASE("bc7: mode 4, colour and alpha apart, and which of them has the finer numbers") {
  const auto with = [](unsigned rotation, unsigned selector) {
    Fields f;
    f.put(5, 16).put(2, rotation).put(1, selector).each(5, {31, 0, 0, 31, 0, 0}).each(6, {63, 0});
    f.put(1, 1);
    for (int i = 1; i < 16; ++i) f.put(2, 0);
    f.put(2, 3);
    for (int i = 1; i < 16; ++i) f.put(3, i == 7 ? 7 : 0);
    CHECK(f.at == 128);
    return f;
  };
  CHECK(pixel(with(0, 0), 0) == Pixel{171, 84, 0, 147});  // 21 of 64 on the way, and 27 of 64
  CHECK(pixel(with(0, 1), 0) == Pixel{147, 108, 0, 171});
  CHECK(pixel(with(2, 0), 0) == Pixel{171, 147, 0, 84});  // green and alpha change places
  CHECK(pixel(with(0, 0), 7) == Pixel{255, 0, 0, 0});
  CHECK(pixel(with(0, 1), 7) == Pixel{0, 255, 0, 255});
}

TEST_CASE("bc7: mode 5, colour and alpha apart, with eight bits of alpha") {
  const auto with = [](unsigned rotation) {
    Fields f;
    f.put(6, 32).put(2, rotation).each(7, {127, 0, 0, 0, 0, 0}).each(8, {200, 100});
    f.put(1, 0);
    for (int i = 1; i < 16; ++i) f.put(2, i == 5 ? 2 : 0);
    f.put(1, 1);
    for (int i = 1; i < 16; ++i) f.put(2, i == 5 ? 3 : 0);
    CHECK(f.at == 128);
    return f;
  };
  CHECK(pixel(with(0), 0) == Pixel{255, 0, 0, 167});  // (43 * 200 + 21 * 100 + 32) / 64
  CHECK(pixel(with(1), 0) == Pixel{167, 0, 0, 255});
  CHECK(pixel(with(3), 0) == Pixel{255, 0, 167, 0});
  CHECK(pixel(with(0), 5) == Pixel{84, 0, 0, 100});
}

TEST_CASE("bc7: mode 6, one subset with sixteen steps") {
  Fields f;
  f.put(7, 64).each(7, {127, 0, 0, 0, 0, 0, 64, 0}).each(1, {1, 0}).put(3, 5).put(4, 15).put(4, 8);
  CHECK(pixel(f, 0) == Pixel{171, 1, 1, 87});   // (43 * 129 + 32) / 64
  CHECK(pixel(f, 1) == Pixel{0, 0, 0, 0});
  CHECK(pixel(f, 2) == Pixel{120, 0, 0, 60});   // 34 of 64 on the way
  CHECK(pixel(f, 3) == Pixel{255, 1, 1, 129});
}

TEST_CASE("bc7: mode 7, two subsets with alpha") {
  Fields f;
  f.put(8, 128).put(6, 19);  // 0111 0011 0001 0000; pixels 0 and 2 have a bit less
  f.each(5, {31, 0, 16, 0}).each(5, {0, 0, 0, 0}).each(5, {0, 0, 0, 0}).each(5, {31, 0, 0, 31}).each(1, {1, 0, 1, 1});
  f.put(1, 0).put(2, 2).put(1, 1);
  CHECK(pixel(f, 0) == Pixel{255, 4, 4, 255});
  CHECK(pixel(f, 1) == Pixel{47, 4, 4, 173});  // 100001 is 10000110, 134: (21 * 134 + 43 * 4 + 32) / 64
  CHECK(pixel(f, 2) == Pixel{91, 4, 4, 86});   // (43 * 4 + 21 * 255 + 32) / 64
}

TEST_CASE("bc7: the reserved mode is nothing at all") {
  Fields f;
  f.block.fill(std::byte{0xff});
  f.block[0] = std::byte{0};
  for (std::size_t i = 0; i < 16; ++i) CHECK(pixel(f, i) == Pixel{0, 0, 0, 0});
}

TEST_CASE("bc7: every mode, partition, rotation and selector, as another decoder has them") {
  // For each mode, its 64 choices of the bits that follow, eight blocks each: what they give is the digest that
  // pixels_check.py takes of Pillow's result for the same blocks.
  std::vector<std::byte> blocks = blocks_of(7, 8 * 64 * 8, 16);
  Sha256 all;
  for (std::size_t i = 0; i < blocks.size() / 16; ++i) {
    const std::span<std::byte, 16> block(blocks.data() + 16 * i, 16);
    const std::size_t mode = i / 512, choice = i / 8 % 64;
    const std::size_t head = (std::size_t{1} << mode) | choice << (mode + 1), keep = ~((std::size_t{128} << mode) - 1);
    const std::size_t old = std::to_integer<std::size_t>(block[0]) | std::to_integer<std::size_t>(block[1]) << 8;
    const std::size_t now = (old & keep) | head;
    block[0] = static_cast<std::byte>(now & 0xff);
    block[1] = static_cast<std::byte>(now >> 8 & 0xff);
    BlockPixels out;
    read_bc7(block, out);
    all.add(std::as_bytes(std::span(out)));
  }
  std::string hex;
  for (const std::byte b : all.finish()) {
    hex += "0123456789abcdef"[std::to_integer<int>(b) >> 4];
    hex += "0123456789abcdef"[std::to_integer<int>(b) & 15];
  }
  CHECK(hex == "a65bfe697dc62d3680b7e3aa7a92eaaeeb1840047f26fa53c40acb08e1eb0e37");
}

TEST_CASE("bc1: four colours, or three and nothing") {
  const auto pixels = [](unsigned a, unsigned b) {
    // Pixels 0 to 3 have the numbers 0 to 3; the other rows, number 1.
    const std::array<std::byte, 8> block = {std::byte(a & 255), std::byte(a >> 8), std::byte(b & 255),
                                            std::byte(b >> 8),  std::byte{0xe4},   std::byte{0x55},
                                            std::byte{0x55},    std::byte{0x55}};
    BlockPixels out;
    read_bc1(block, out);
    std::array<Pixel, 5> p{};
    for (std::size_t i = 0; i < 5; ++i) p[i] = {out[4 * i], out[4 * i + 1], out[4 * i + 2], out[4 * i + 3]};
    return p;
  };
  const auto four = pixels(31u << 11 | 32u << 5 | 3, 0);
  CHECK(four[0] == Pixel{255, 130, 25, 255});  // 32 of 63 is 129.5; 3 of 31 is 24.7
  CHECK(four[1] == Pixel{0, 0, 0, 255});
  CHECK(four[2] == Pixel{170, 86, 16, 255});   // two thirds: 86.3 and 16.5, just below
  CHECK(four[3] == Pixel{85, 43, 8, 255});     // one third: 43.2 and 8.2
  CHECK(four[4] == Pixel{0, 0, 0, 255});
  const auto three = pixels(0, 31u << 11 | 32u << 5 | 3);
  CHECK(three[2] == Pixel{128, 65, 12, 255});  // the half: 127.5, 64.8 and 12.3
  CHECK(three[3] == Pixel{0, 0, 0, 0});
  CHECK(pixels(5, 5)[3] == Pixel{0, 0, 0, 0});  // two ends alike are the three-colour kind
}

TEST_CASE("pixels: a whole image, also one whose sides are no multiples of four") {
  std::vector<std::byte> blocks = blocks_of(3, 6, 16);
  Image image{.format = PixelFormat::Bc7, .code = 98, .width = 9, .height = 5, .row_bytes = 48, .pixels = blocks};
  const auto all = to_rgba(image);
  REQUIRE(all);
  REQUIRE(all->size() == 9 * 5 * 4);
  for (std::size_t y = 0; y < 5; ++y) {
    for (std::size_t x = 0; x < 9; ++x) {
      BlockPixels one;
      read_bc7(std::span(blocks).subspan((y / 4 * 3 + x / 4) * 16).first<16>(), one);
      for (std::size_t part = 0; part < 4; ++part) {
        CHECK((*all)[(y * 9 + x) * 4 + part] == one[(y % 4 * 4 + x % 4) * 4 + part]);
      }
    }
  }
  CHECK(to_rgba(image, {.max_bytes = 179}).error().kind == FaultKind::TooLarge);
  CHECK(to_rgba(image, {.max_bytes = 180}));
  image.pixels = std::span(blocks).first(95);
  CHECK(to_rgba(image).error().kind == FaultKind::Malformed);
  image.format = PixelFormat::Bc1;  // half as long
  CHECK(to_rgba(image));
  image.width = 0;
  CHECK(to_rgba(image)->empty());
  image.width = 0xffffffff;
  CHECK(to_rgba(image).error().kind == FaultKind::TooLarge);
  image.format = PixelFormat::Bc3;
  CHECK(to_rgba(image).error().kind == FaultKind::Unsupported);
}

TEST_CASE("pixels: a picture made smaller, each colour counted by its alpha") {
  // Four by two: a black and a white half, one pixel that can't be seen, and one that is half seen.
  const std::vector<std::uint8_t> in = {0, 0, 0, 255, 0, 0,   0, 255, 200, 100, 50, 255, 9, 9, 9, 0,
                                        0, 0, 0, 255, 255, 255, 255, 255, 200, 100, 50, 255, 10, 20, 30, 128};
  const auto half = shrink_rgba(in, 4, 2, 2);
  REQUIRE(half);
  // 255 / 4 is 63.75; (2 * 255 * 200 + 128 * 10) / 638 is 161.9; the alpha is 638 / 4, 159.5.
  CHECK(*half == std::vector<std::uint8_t>{64, 64, 64, 255, 162, 84, 46, 160});
  CHECK(*shrink_rgba(in, 4, 2, 1) == in);
  CHECK(*shrink_rgba(std::vector<std::uint8_t>(16, 0), 2, 2, 2) == std::vector<std::uint8_t>(4, 0));
  CHECK(shrink_rgba({}, 0, 0, 2)->empty());
  for (const std::uint32_t by : {0u, 3u, 4u}) CHECK(shrink_rgba(in, 4, 2, by).error().kind == FaultKind::Malformed);
  CHECK(shrink_rgba(std::span(in).first(31), 4, 2, 2).error().kind == FaultKind::Malformed);
  CHECK(shrink_rgba(std::span(in).first(28), 4, 2, 2).error().kind == FaultKind::Malformed);
}

TEST_CASE("pixels: a piece of an image is what the whole has there") {
  const std::vector<std::byte> blocks = blocks_of(5, 12, 16);
  const Image image{
      .format = PixelFormat::Bc7, .code = 98, .width = 14, .height = 10, .row_bytes = 64, .pixels = blocks};
  const auto all = to_rgba(image);
  REQUIRE(all);
  for (const PixelArea& area : {PixelArea{0, 0, 14, 10}, PixelArea{3, 2, 6, 7}, PixelArea{13, 9, 1, 1},
                                PixelArea{4, 4, 4, 4}, PixelArea{5, 5, 2, 2}, PixelArea{2, 0, 12, 1}}) {
    const auto piece = to_rgba(image, area);
    REQUIRE(piece);
    REQUIRE(piece->size() == std::size_t{area.width} * area.height * 4);
    bool same = true;
    for (std::size_t y = 0; y < area.height; ++y) {
      for (std::size_t i = 0; i < area.width * 4; ++i) {
        same = same && (*piece)[y * area.width * 4 + i] == (*all)[((area.y + y) * 14 + area.x) * 4 + i];
      }
    }
    CHECK(same);
  }
  CHECK(to_rgba(image, {14, 10, 0, 0})->empty());
  for (const PixelArea& past : {PixelArea{0, 0, 15, 1}, PixelArea{0, 0, 1, 11}, PixelArea{0xffff'ffff, 0, 2, 1},
                                PixelArea{0, 0xffff'ffff, 1, 2}}) {
    CHECK(to_rgba(image, past).error().kind == FaultKind::Malformed);
  }
  CHECK(to_rgba(image, {0, 0, 4, 4}, {.max_bytes = 63}).error().kind == FaultKind::TooLarge);
}

TEST_CASE("pixels: a picture tile by tile, each level made from the one it has") {
  // 33 by 18, one level: the tiles of 8 by 8 of each level are those of the whole picture made smaller.
  const std::vector<std::byte> blocks = blocks_of(9, 9 * 5, 16);
  const Image image{
      .format = PixelFormat::Bc7, .code = 98, .width = 33, .height = 18, .row_bytes = 144, .pixels = blocks};
  const auto all = to_rgba(image);
  REQUIRE(all);
  std::uint32_t tiles = 0;
  for (std::uint32_t level = 0; level < 7; ++level) {
    const std::uint32_t by = 1u << level, width = std::max(33u >> level, 1u), height = std::max(18u >> level, 1u);
    for (std::uint32_t row = 0; row * 8 < height; ++row) {
      for (std::uint32_t column = 0; column * 8 < width; ++column, ++tiles) {
        const auto tile = picture_tile(image, level, column, row, 8);
        REQUIRE(tile);
        REQUIRE(tile->pixels.size() == 8 * 8 * 4);
        std::uint32_t seen = 0;
        bool same = true;
        for (std::uint32_t y = 0; y < 8; ++y) {
          for (std::uint32_t x = 0; x < 8; ++x) {
            const std::uint32_t px = column * 8 + x, py = row * 8 + y;
            std::array<std::uint64_t, 4> sum{};
            std::uint64_t each = 0;
            if (px < width && py < height) {
              // The last of a row or a column has the odd ones too.
              const std::uint32_t right = px + 1 == width ? 33 : (px + 1) * by;
              const std::uint32_t end = py + 1 == height ? 18 : (py + 1) * by;
              for (std::uint32_t v = py * by; v < end; ++v) {
                for (std::uint32_t u = px * by; u < right; ++u, ++each) {
                  const std::uint8_t* const p = all->data() + (v * 33 + u) * 4;
                  const std::uint64_t counts = level == 0 ? 1 : p[3];
                  for (std::size_t part = 0; part < 3; ++part) sum[part] += p[part] * counts;
                  sum[3] += p[3];
                }
              }
            }
            const std::uint64_t weight = level == 0 ? 1 : sum[3];
            const std::uint8_t* const got = tile->pixels.data() + (y * 8 + x) * 4;
            for (std::size_t part = 0; part < 3; ++part) {
              same = same && got[part] == (weight == 0 ? 0 : (sum[part] + weight / 2) / weight);
            }
            same = same && got[3] == (each == 0 ? 0 : (sum[3] + each / 2) / each);
            seen += got[3] != 0 ? 1 : 0;
          }
        }
        CAPTURE(level);
        CHECK(same);
        CHECK(tile->seen == seen);
      }
    }
  }
  CHECK(tiles == 5 * 3 + 2 * 2 + 1 * 1 * 5);
  CHECK(picture_tile(image, 0, 5, 0, 8).error().kind == FaultKind::Malformed);
  CHECK(picture_tile(image, 0, 0, 3, 8).error().kind == FaultKind::Malformed);
  CHECK(picture_tile(image, 6, 1, 0, 8).error().kind == FaultKind::Malformed);
  CHECK(picture_tile(image, 32, 0, 0, 8).error().kind == FaultKind::Malformed);
  CHECK(picture_tile(image, 0, 0, 0, 0).error().kind == FaultKind::Malformed);
  CHECK(picture_tile(image, 31, 0, 0, 8));
}

TEST_CASE("pixels: a level the image has itself is the one shown, and what past the last is made from that") {
  // 16 by 8 with two levels that have nothing in common, as BC1 blocks of one colour: red, then blue.
  std::vector<std::byte> blocks(10 * 8);
  for (std::size_t i = 0; i < 10; ++i) blocks[i * 8 + (i < 8 ? 1 : 0)] = static_cast<std::byte>(i < 8 ? 0xf8 : 0x1f);
  Image image{.format = PixelFormat::Bc1, .code = 71, .width = 16, .height = 8, .levels = 2, .row_bytes = 32,
              .pixels = blocks};
  const auto first = [&](std::uint32_t level) {
    const auto tile = picture_tile(image, level, 0, 0, 16);
    REQUIRE(tile);
    CHECK(tile->seen == (16u >> level) * (8u >> level));
    return Pixel{tile->pixels[0], tile->pixels[1], tile->pixels[2], tile->pixels[3]};
  };
  CHECK(first(0) == Pixel{255, 0, 0, 255});
  CHECK(first(1) == Pixel{0, 0, 255, 255});
  CHECK(first(2) == Pixel{0, 0, 255, 255});
  image.levels = 1;
  CHECK(first(1) == Pixel{255, 0, 0, 255});
  image.format = PixelFormat::Bc3;
  CHECK(picture_tile(image, 0, 0, 0, 16).error().kind == FaultKind::Unsupported);
}
