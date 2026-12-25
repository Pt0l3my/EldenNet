#include <doctest.h>

#include "en/dk/paths.hpp"

using namespace en::dk;

TEST_CASE("paths: a map's files by its numbers") {
  const MapId square{60, 1, 9, 2};
  CHECK(placement_path(square) == "/map/mapstudio/m60_01_09_02.msb.dcx");
  CHECK(placement_path({61, 0, 0, 99}) == "/map/mapstudio/m61_00_00_99.msb.dcx");
  CHECK(script_path(square) == "/event/m60_01_09_02.emevd.dcx");
  CHECK(talks_path(square) == "/script/talk/m60_01_09_02.talkesdbnd.dcx");
  CHECK(area_image_path(square) == "/other/mapinfotex/m60_01_09_02.mapinfotexbnd.dcx");
  CHECK(piece_path(square, "m12345678") == "/map/m60/m60_01_09_02/m60_01_09_02_12345678.mapbnd.dcx");
  CHECK(piece_path({12, 3, 0, 0}, "M000001") == "/map/m12/m12_03_00_00/m12_03_00_00_000001.mapbnd.dcx");
  for (const char* other : {"", "m", "m123", "c1234", "m12a4", "m12345678901", "m1234/../5", "AEG099_001"}) {
    CAPTURE(other);
    CHECK_FALSE(piece_path(square, other));
  }
  CHECK(text_path("engus", TextBinder::Items, TextLayer::Base) == "/msg/engus/item.msgbnd.dcx");
  CHECK(text_path("engus", TextBinder::Menus, TextLayer::First) == "/msg/engus/menu_dlc01.msgbnd.dcx");
  CHECK(text_path("deude", TextBinder::Items, TextLayer::Second) == "/msg/deude/item_dlc02.msgbnd.dcx");
}

TEST_CASE("paths: a talk's number out of its script's name") {
  for (const char* name :
       {"t123000789.esd", "T123000789.esd", "some\\folder\\t123000789.esd", "some/t123000789.esd"}) {
    CAPTURE(name);
    CHECK(talk_number(name) == 123'000'789);
  }
  CHECK(talk_number("t000001000.esd") == 1000);
  for (const char* name : {"", "t.esd", "t12300078.esd", "t1230007891.esd", "t12300078x.esd", "123000789.esd",
                           "t123000789.txt", "t123000789.esd\\"}) {
    CAPTURE(name);
    CHECK_FALSE(talk_number(name));
  }
}

TEST_CASE("paths: a tile's and a ground piece's numbers out of their names") {
  const TileName want{1, 2, 3, 47, 0x00a0b1c2};
  for (const char* name : {"MENU_MapTile_M01_L2_03_47_00A0B1C2", "menu_maptile_m01_l2_03_47_00a0b1c2.tpf.dcx",
                           "some\\folder/MENU_MapTile_M01_L2_03_47_00a0B1c2.dds"}) {
    CAPTURE(name);
    CHECK(tile_name(name) == want);
  }
  for (const char* name : {"", "MENU_MapTile_M01_L2_03_47_00A0B1C", "MENU_MapTile_M01_L2_03_47_00A0B1C2A",
                           "MENU_MapTile_M1_L2_03_47_00A0B1C2", "MENU_MapTile_M01_L2_03_4x_00A0B1C2",
                           "MENU_MapTile_M01_L2_03_47_00A0B1G2", "MENU_MapTile_M01.mtmsk", "tile"}) {
    CAPTURE(name);
    CHECK_FALSE(tile_name(name));
  }
  CHECK(mask_sheet("some\\folder\\MENU_MapTile_M10.mtmsk") == 10);
  for (const char* name : {"MENU_MapTile_M1.mtmsk", "MENU_MapTile_M10", "MENU_MapTile_M10.mtmsk2"}) {
    CHECK_FALSE(mask_sheet(name));
  }
  CHECK(character_number("c1230") == 1230);
  CHECK(character_number("C0000") == 0);
  for (const char* name : {"", "c", "c123", "c12345", "m1230", "c12x0", "c-123", "AEG099_060"}) {
    CHECK_FALSE(character_number(name));
  }
  const auto small = piece_number("m313702"), large = piece_number("m05313702");
  REQUIRE(small);
  REQUIRE(large);
  for (const PieceNumber& n : {*small, *large}) {
    CHECK(n.column == 31);
    CHECK(n.row == 37);
    CHECK(n.piece == 2);
  }
  for (const char* name : {"", "m31370", "m3137021", "c313702", "m31370x", "m0531370x", "m053137021"}) {
    CHECK_FALSE(piece_number(name));
  }
}
