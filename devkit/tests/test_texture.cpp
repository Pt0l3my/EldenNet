#include <doctest.h>

#include <algorithm>
#include <optional>

#include "en/dk/texture.hpp"
#include "invented_map.hpp"

using namespace en::dk;
using invented::Bytes;

namespace {

template <class T>
std::optional<FaultKind> kind(const T& result) {
  return result ? std::nullopt : std::optional(result.error().kind);
}
bool same(std::span<const std::byte> a, std::span<const std::byte> b) {
  return std::equal(a.begin(), a.end(), b.begin(), b.end());
}
std::uint32_t colour(Image::Colour c) { return (c.red * 0x1'0000u) + (c.green * 0x100u) + c.blue; }

}  // namespace

TEST_CASE("texture: an image's format, its size and exactly its bytes, by either header") {
  invented::Rng rng(320);
  struct Case {
    std::uint32_t dxgi;
    const char* letters;
    PixelFormat format;
    std::uint32_t row, bytes;  // of 10 by 6 pixels
  };
  const Case cases[] = {{71, "DXT1", PixelFormat::Bc1, 24, 48},   {74, "DXT3", PixelFormat::Bc2, 48, 96},
                        {77, "DXT5", PixelFormat::Bc3, 48, 96},   {80, "ATI1", PixelFormat::Bc4, 24, 48},
                        {83, "ATI2", PixelFormat::Bc5, 48, 96},   {95, "", PixelFormat::Bc6, 48, 96},
                        {98, "", PixelFormat::Bc7, 48, 96},       {99, "", PixelFormat::Bc7, 48, 96},
                        {28, "", PixelFormat::Rgba8, 40, 240},    {91, "", PixelFormat::Bgra8, 40, 240}};
  for (const Case& c : cases) {
    for (const bool longer : {true, false}) {
      if (!longer && c.letters[0] == 0) continue;
      invented::DdsSpec s{.width = 10, .height = 6, .dxgi = longer ? c.dxgi : 0, .letters = c.letters};
      s.pixels = invented::random_bytes(rng, c.bytes + 7);  // something may follow
      const Bytes file = invented::dds(s);
      const auto image = read_dds(file);
      REQUIRE(image);
      CHECK(image->format == c.format);
      if (longer) CHECK(image->code == c.dxgi);
      CHECK(image->width == 10);
      CHECK(image->height == 6);
      CHECK(image->levels == 1);
      CHECK_FALSE(image->from_below);
      CHECK(image->row_bytes == c.row);
      CHECK(same(image->pixels, std::span(s.pixels).first(c.bytes)));
      s.pixels.resize(c.bytes - 1);
      CHECK(kind(read_dds(invented::dds(s))) == FaultKind::Malformed);
    }
  }
}

TEST_CASE("texture: an image's smaller levels are counted, each at least one block") {
  invented::Rng rng(321);
  // 16 by 4: 16x4, 8x2, 4x1, 2x1, 1x1 are 4, 2, 1, 1 and 1 blocks.
  invented::DdsSpec s{.width = 16, .height = 4, .levels = 5, .dxgi = 98, .pixels = invented::random_bytes(rng, 9 * 16)};
  const Bytes file = invented::dds(s);
  const auto image = read_dds(file);
  REQUIRE(image);
  CHECK(image->levels == 5);
  CHECK(image->pixels.size() == 9 * 16);
  // Each of them as an image of its own.
  const std::uint32_t sides[5][2] = {{16, 4}, {8, 2}, {4, 1}, {2, 1}, {1, 1}}, blocks[5] = {4, 2, 1, 1, 1};
  std::size_t at = 0;
  for (std::uint32_t i = 0; i < 5; ++i) {
    const Image level = level_of(*image, i);
    CHECK(level.width == sides[i][0]);
    CHECK(level.height == sides[i][1]);
    CHECK(level.levels == 5 - i);
    CHECK(level.row_bytes == (i == 0 ? 64 : i == 1 ? 32 : 16));
    CHECK(level.format == PixelFormat::Bc7);
    CHECK(level.pixels.data() == image->pixels.data() + at);
    CHECK(level.pixels.size() == 9 * 16 - at);
    at += blocks[i] * 16;
  }
  CHECK(level_of(*image, 5).width == 0);
  CHECK(level_of(*image, 0xffff'ffff).pixels.empty());
  Image other = *image;
  other.format = PixelFormat::Other;
  CHECK(level_of(other, 1).width == 0);
  other = *image;
  other.pixels = other.pixels.first(4 * 16 - 1);
  CHECK(level_of(other, 1).width == 0);
  s.pixels.resize(9 * 16 - 1);
  CHECK(kind(read_dds(invented::dds(s))) == FaultKind::Malformed);
  s.levels = 6;  // more than the size has
  s.pixels.resize(500);
  CHECK(kind(read_dds(invented::dds(s))) == FaultKind::Malformed);
}

TEST_CASE("texture: pixels stored one by one are read from the top left") {
  const Bytes pixels = {std::byte{1}, std::byte{2}, std::byte{3}, std::byte{9},
                        std::byte{4}, std::byte{5}, std::byte{6}, std::byte{9}};
  struct Case {
    std::uint32_t red, blue;
    PixelFormat format;
    std::uint32_t first, second;
  };
  for (const Case& c : {Case{0xff, 0xff'0000, PixelFormat::Rgba8, 0x010203, 0x040506},
                        Case{0xff'0000, 0xff, PixelFormat::Bgra8, 0x030201, 0x060504}}) {
    const Bytes file = invented::dds({.width = 2, .height = 1, .dxgi = 0, .bits = 32, .red = c.red, .green = 0xff00,
                                      .blue = c.blue, .pixels = pixels});
    const auto image = read_dds(file);
    REQUIRE(image);
    CHECK(image->format == c.format);
    CHECK(colour(image->at(0, 0)) == c.first);
    CHECK(colour(image->at(1, 0)) == c.second);
    CHECK(colour(image->at(2, 0)) == 0);  // outside
    CHECK(colour(image->at(0, 1)) == 0);
  }
  invented::Rng rng(322);
  for (const std::uint32_t bits : {24u, 32u}) {
    for (const bool below : {true, false}) {
      invented::BmpSpec s{.width = 7, .height = 5, .bits = bits, .from_below = below};
      for (int i = 0; i < 35; ++i) s.pixels.push_back(static_cast<std::uint32_t>(rng() & 0xff'ffff));
      const Bytes file = invented::bmp(s);
      const auto image = read_bmp(file);
      REQUIRE(image);
      CHECK(image->format == (bits == 24 ? PixelFormat::Bgr8 : PixelFormat::Bgra8));
      CHECK(image->from_below == below);
      CHECK(image->row_bytes == (bits == 24 ? 24 : 28));
      for (std::uint32_t y = 0; y < 5; ++y) {
        for (std::uint32_t x = 0; x < 7; ++x) CHECK(colour(image->at(x, y)) == s.pixels[y * 7 + x]);
      }
    }
  }
  const Bytes blocks = invented::dds({.width = 4, .height = 4, .dxgi = 98, .pixels = invented::random_bytes(rng, 16)});
  CHECK(colour(read_dds(blocks)->at(0, 0)) == 0);  // of blocks no single pixel is given
}

TEST_CASE("texture: an image that is none, is cut short, or isn't one flat picture") {
  invented::Rng rng(323);
  const Bytes whole = invented::dds({.pixels = invented::random_bytes(rng, 64)});
  const Bytes flat = invented::bmp({.pixels = std::vector<std::uint32_t>(16, 0x123456)});
  for (std::size_t n = 0; n < whole.size(); ++n) CHECK(kind(read_dds(std::span(whole).first(n))) == FaultKind::Malformed);
  for (std::size_t n = 0; n < flat.size(); ++n) CHECK(kind(read_bmp(std::span(flat).first(n))) == FaultKind::Malformed);
  const auto dds = [&](std::size_t at, std::uint64_t v) {
    Bytes b = whole;
    invented::set(b, at, v, 4);
    return kind(read_dds(b));
  };
  const auto bmp = [&](std::size_t at, std::uint64_t v, unsigned n) {
    Bytes b = flat;
    invented::set(b, at, v, n);
    return kind(read_bmp(b));
  };
  CHECK(dds(0, 0) == FaultKind::Malformed);
  CHECK(dds(4, 100) == FaultKind::Malformed);
  CHECK(dds(76, 0) == FaultKind::Malformed);
  CHECK(dds(12, 0) == FaultKind::Malformed);
  CHECK(dds(16, 20'000) == FaultKind::TooLarge);
  CHECK(dds(112, 0x200) == FaultKind::Unsupported);  // a cube
  CHECK(dds(128 + 4, 4) == FaultKind::Unsupported);  // a volume
  CHECK(dds(128 + 12, 6) == FaultKind::Unsupported);  // six pictures
  Bytes unknown = whole;
  invented::set(unknown, 128, 2, 4);  // a format this reader doesn't know is told by its number
  const auto image = read_dds(unknown);
  REQUIRE(image);
  CHECK(image->format == PixelFormat::Other);
  CHECK(image->code == 2);
  CHECK(image->row_bytes == 0);
  CHECK(image->pixels.size() == 64);
  CHECK(bmp(0, 0, 2) == FaultKind::Malformed);
  CHECK(bmp(14, 12, 4) == FaultKind::Unsupported);
  CHECK(bmp(18, 0, 4) == FaultKind::Malformed);
  CHECK(bmp(18, 0xffff'ffff, 4) == FaultKind::TooLarge);
  CHECK(bmp(22, 0x8000'0000, 4) == FaultKind::TooLarge);
  CHECK(bmp(28, 8, 2) == FaultKind::Unsupported);
  CHECK(bmp(30, 1, 4) == FaultKind::Unsupported);
  CHECK(bmp(10, 53, 4) == FaultKind::Malformed);
  CHECK(bmp(10, 0xffff'fff0, 4) == FaultKind::Malformed);
}

TEST_CASE("texture: a pack gives every texture's name and file") {
  invented::Rng rng(324);
  for (const bool wide : {true, false}) {
    std::vector<invented::PackedTexture> list;
    for (std::size_t i = 0; i < 6; ++i) {
      list.push_back({"tile_" + std::to_string(i), invented::random_bytes(rng, rng() % 90), i % 3 == 1});
    }
    const Bytes pack = invented::textures(list, wide);
    CHECK(looks_like_textures(pack));
    const auto out = open_textures(pack);
    REQUIRE(out);
    REQUIRE(out->size() == list.size());
    for (std::size_t i = 0; i < list.size(); ++i) {
      CHECK((*out)[i].name == list[i].name);
      CHECK(same((*out)[i].file, list[i].file));
    }
  }
  CHECK(open_textures(invented::textures({}))->empty());
}

TEST_CASE("texture: a pack that is none, is cut short, or was made another way") {
  invented::Rng rng(325);
  const Bytes whole = invented::textures(
      {{"one", invented::random_bytes(rng, 40), true}, {"two", invented::random_bytes(rng, 30), false}});
  for (std::size_t n = 0; n < whole.size(); ++n) {
    CHECK(kind(open_textures(std::span(whole).first(n))) == FaultKind::Malformed);
  }
  const auto with = [&](std::size_t at, std::uint64_t v, unsigned n) {
    Bytes b = whole;
    invented::set(b, at, v, n);
    return kind(open_textures(b));
  };
  CHECK(with(0, 'X', 1) == FaultKind::Malformed);
  CHECK(with(12, 4, 1) == FaultKind::Unsupported);           // another machine's
  CHECK(with(8, 0xffff'ffff, 4) == FaultKind::TooLarge);
  CHECK(with(8, 4000, 4) == FaultKind::Malformed);
  CHECK(with(16, 0xffff'fff0, 4) == FaultKind::Malformed);   // a file outside the pack
  CHECK(with(20, 0xffff'fff0, 4) == FaultKind::Malformed);
  CHECK(with(16 + 11, 2, 1) == FaultKind::Unsupported);      // packed once more
  CHECK(with(28, 0xffff'fff0, 4) == FaultKind::Malformed);   // a name outside it
  CHECK(with(32, 2, 4) == FaultKind::Unsupported);
  CHECK(with(40, 0xffff'fff0, 4) == FaultKind::Malformed);   // the numbers behind the record
  CHECK(kind(open_textures(whole, {.max_textures = 1})) == FaultKind::TooLarge);
}
