#include <doctest.h>

#include <optional>
#include <string>

#include "en/dk/tile_mask.hpp"

using namespace en::dk;

namespace {

auto read(const std::string& text, const TileMaskLimits& limits = {}) {
  return read_tile_masks(std::as_bytes(std::span(text)), limits);
}
std::optional<FaultKind> refused(const std::string& text, const TileMaskLimits& limits = {}) {
  const auto m = read(text, limits);
  return m ? std::nullopt : std::optional(m.error().kind);
}
const std::string kHead = "<?xml version=\"1.0\" encoding=\"utf-8\" ?>\r\n<MapTileMaskList id=\"10\">\r\n";
const std::string kFoot = "</MapTileMaskList>\r\n";
const std::string kOne = "  <MapTileMask exists=\"1\" id=\"20307\" mask=\"4294967295\" />\r\n";

}  // namespace

TEST_CASE("tile mask: every tile's place and pieces") {
  const auto m = read("\xef\xbb\xbf" + kHead + kOne +
                      "<MapTileMask exists=\"0\" id=\"4\" mask=\"0\"/>"
                      "<MapTileMask exists=\"1\" id=\"13109\" mask=\"6\"/>" + kFoot + std::string(3, '\0'));
  REQUIRE(m);
  CHECK(m->number == 10);
  REQUIRE(m->tiles.size() == 3);
  const TileMask &a = m->tiles[0], &b = m->tiles[1], &c = m->tiles[2];
  CHECK(a.level == 2);
  CHECK(a.column == 3);
  CHECK(a.row == 7);
  CHECK(a.exists);
  CHECK(a.pieces == 0xffff'ffff);
  CHECK(b.level == 0);
  CHECK(b.column == 0);
  CHECK(b.row == 4);
  CHECK_FALSE(b.exists);
  CHECK(c.level == 1);
  CHECK(c.column == 31);
  CHECK(c.row == 9);
  CHECK(c.pieces == 6);
  CHECK(read("<MapTileMaskList id=\"0\"></MapTileMaskList>")->tiles.empty());
}

TEST_CASE("tile mask: anything else is refused, wherever the file is cut") {
  const std::string whole = kHead + kOne + kOne + "</MapTileMaskList>";
  REQUIRE(read(whole));
  for (std::size_t n = 0; n < whole.size(); ++n) CHECK(refused(whole.substr(0, n)));
  CHECK(refused("") == FaultKind::Malformed);
  CHECK(refused("<Other id=\"1\"></Other>") == FaultKind::Malformed);
  CHECK(refused("<?xml version=\"1.0\"") == FaultKind::Malformed);
  CHECK(refused("<MapTileMaskList id=\"1\" more=\"2\"></MapTileMaskList>") == FaultKind::Unsupported);
  for (const char* line :
       {"<MapTileMask id=\"1\" exists=\"1\" mask=\"1\"/>", "<MapTileMask exists=\"2\" id=\"1\" mask=\"1\"/>",
        "<MapTileMask exists=\"1\" id=\"1000000\" mask=\"1\"/>", "<MapTileMask exists=\"1\" id=\"1\" mask=\"4294967296\"/>",
        "<MapTileMask exists=\"1\" id=\"1\" mask=\"\"/>", "<MapTileMask exists=\"1\" id=\"1\" mask=\"-1\"/>",
        "<MapTileMask exists=\"1\" id=\"1\" mask=\"1\">", "<MapTileMask exists=\"1\"id=\"1\" mask=\"1\"/>",
        "<MapTileMask exists=\"1\" id=\"1\" mask=\"1\" more=\"1\"/>", "<!-- a word -->", "words"}) {
    CAPTURE(line);
    CHECK(refused(kHead + line + kFoot) == FaultKind::Unsupported);
  }
  CHECK(refused(whole + "<more/>") == FaultKind::Unsupported);
  CHECK(refused(whole, {.max_bytes = 100}) == FaultKind::TooLarge);
  CHECK(refused(whole, {.max_tiles = 1}) == FaultKind::TooLarge);
  CHECK_FALSE(refused(whole, {.max_tiles = 2}));
}
