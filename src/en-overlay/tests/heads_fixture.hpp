#pragma once
// What the tests of text over people's heads share (test_barks.cpp, test_floating.cpp): an invented face, three
// speakers, and a camera at the origin.
#include <cstdint>
#include <vector>

#include "en/overlay/barks.hpp"

namespace heads_fixture {

namespace barks = en::overlay::barks;
namespace proto = en::proto;
namespace sf = en::overlay::surfaces;

inline constexpr std::uint64_t kAtlas = 0xA71A5;
inline constexpr std::uint64_t kWhite = 0x7E01;

// An invented face: printable ASCII, 10 px wide at a baked 20 px, its quad 1 to 9 across and 2 to 18 down; the space
// has no quad; no chevron glyphs, so a chevron draws U+FFFD's.
struct FakeFace {
  std::vector<GraceUiGlyph> glyphs;
  GraceUiGlyphTable table{};
  FakeFace() {
    std::vector<char32_t> cps;
    for (char32_t c = 0x20; c < 0x7F; ++c) cps.push_back(c);
    cps.push_back(U'…');
    cps.push_back(0xFFFD);
    for (const char32_t c : cps) {
      GraceUiGlyph g{};
      g.code_point = c;
      g.advance = 10.0f;
      if (c != U' ') {
        g.x0 = 1;
        g.y0 = 2;
        g.x1 = 9;
        g.y1 = 18;
        g.u0 = 0.1f;
        g.v0 = 0.2f;
        g.u1 = 0.3f;
        g.v1 = 0.4f;
      }
      glyphs.push_back(g);
    }
    table.size = sizeof table;
    table.generation = 1;
    table.face_id = 16;
    table.glyph_count = static_cast<std::uint32_t>(glyphs.size());
    table.pixel_height = 20.0f;
    table.ascent = 16.0f;
    table.descent = -4.0f;
    table.atlas = kAtlas;
    table.glyphs = glyphs.data();
  }
  barks::Faces faces() const {
    barks::Faces f;
    f.text = sf::Face::of(table);
    f.ui = sf::Face::of(table);
    return f;
  }
};

inline const barks::Display kHd{1920, 1080, 1.0f, 1.0f};
inline constexpr proto::ChrHandle kA{0xA1};
inline constexpr proto::ChrHandle kB{0xB2};
inline constexpr proto::ChrHandle kC{0xC3};

// The camera at the origin looking along +z, up +y, right +x (the reading barks.hpp states), 0.9 rad tall.
inline proto::RenderFeed camera_feed() {
  proto::RenderFeed f;
  f.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  f.fov_rad = 0.9f;
  f.aspect = 16.0f / 9.0f;
  f.camera_ok = true;
  return f;
}

// A head whose label anchor (2 m above it) is at (x, y, z).
inline void head(proto::RenderFeed& f, proto::ChrHandle h, float x, float y, float z, bool present = true) {
  (void)f.heads.try_push_back(proto::Head{h, {x, y - barks::kLabelHeightM, z}, present});
}

}  // namespace heads_fixture
