#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "en/dk/colour_count.hpp"
#include "invented_game.hpp"

// Characters, materials and pictures made up here.
using namespace en::dk;
using invented::Bytes;

namespace {

// A picture of BC1 blocks: every pixel of the first `clear` blocks is clear, the others are of one colour.
Bytes picture(std::uint32_t side, std::uint32_t clear = 0, std::uint32_t dxgi = 71) {
  invented::DdsSpec d{.width = side, .height = side, .dxgi = dxgi};
  d.pixels.resize(std::size_t{side / 4} * (side / 4) * (dxgi == 71 ? 8 : 16));
  for (std::size_t i = 0; i < std::size_t{clear} * 8; ++i) d.pixels[i] = std::byte{0xff};
  for (std::size_t i = std::size_t{clear} * 8; dxgi == 71 && i < d.pixels.size(); i += 8) d.pixels[i] = std::byte{1};
  return invented::dds(d);
}

Bytes binder(std::vector<std::pair<std::string, Bytes>> files) {
  invented::BinderSpec b;
  for (auto& [name, bytes] : files) {
    b.files.push_back({static_cast<std::int32_t>(b.files.size()), name, std::move(bytes), false});
  }
  return invented::binder(b);
}

// A piece of so many triangles whose corners have spots up to `reach`, or none for 0.
invented::Mesh piece(std::uint32_t material, std::uint32_t triangles, std::int16_t reach) {
  invented::Mesh m;
  m.corners = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
  invented::Set s;
  for (std::uint32_t i = 0; i < triangles; ++i) s.numbers.insert(s.numbers.end(), {0, 1, 2});
  m.sets = {s};
  m.material = material;
  if (reach != 0) m.spots = {0, 0, reach, 0, 0, static_cast<std::int16_t>(-reach)};
  return m;
}

std::string mat(const std::string& name) { return "n:\\mat\\" + name + ".matxml"; }
std::pair<std::string, Bytes> file(const std::string& name, std::vector<MaterialPicture> pictures) {
  return {"n:\\mat\\" + name + ".matbin", invented::material({.pictures = std::move(pictures)})};
}

std::uint32_t pieces(const ColourCount& c, ColourEnd end) { return c.ends[static_cast<std::size_t>(end)].pieces; }

}  // namespace

TEST_CASE("the colours' count: how far each piece gets on the way to its picture") {
  invented::Game game;
  Bytes broken = invented::material({.pictures = {{"albedo", "a.tif"}}});
  invented::set(broken, 4, 9, 4);
  game.put(materials_path(0),
           binder({file("coat", {{"normal", "chr\\c0007\\coat_n.tif"}, {"albedo", "chr\\c0007\\coat_a.tif"}}),
                   file("hat", {{"x", "chr\\c0007\\hat_a.tif"}, {"albedo_1", "chr\\c0007\\hat_b.tif"}, {"albedo_2", ""}}),
                   file("plain", {{"x", "y"}}), file("open", {{"albedo", ""}}),
                   file("lost", {{"albedo", "map\\m10\\lost_a.tif"}}), file("odd", {{"albedo", "chr\\c0007\\odd_a.tif"}}),
                   file("other", {{"albedo", "chr\\c0008\\other_a.tif"}}),
                   file("damaged", {{"albedo", "chr\\c0009\\damaged_a.tif"}}), {"n:\\mat\\broken.matbin", broken}}));
  game.put(materials_path(1), binder({file("COAT", {{"albedo", "chr\\c0007\\new_a.tif"}})}));

  invented::ModelSpec first;
  first.worn = {{mat("Coat"), {{"albedo", ""}}}, {mat("hat"), {}},   {mat("plain"), {}},  {mat("open"), {}},
                {mat("lost"), {}},               {mat("odd"), {}},   {mat("other"), {}},  {mat("damaged"), {}},
                {mat("broken"), {}},             {mat("nobody"), {}}, {"", {}},
                {mat("open"), {{"albedo", "chr\\c0007\\own_a.tif"}}}};
  first.meshes = {piece(0, 2, 2048), piece(0, 3, 1000), piece(1, 1, 3000), piece(2, 1, 1),  piece(3, 1, 1),
                  piece(4, 1, 1),    piece(5, 1, 1),    piece(6, 5, 1),    piece(7, 1, 1),  piece(8, 1, 1),
                  piece(9, 1, 1),    piece(10, 1, 1),   piece(99, 1, 1),   piece(11, 1, 0), piece(0, 1, 1)};
  first.meshes.back().sets[0].numbers[2] = 9;  // a corner that isn't there
  game.put(character_model_path(7), binder({{"c0007.flver", invented::model(first)}}));
  game.put(character_images_path(7, 0),
           binder({{"c0007.tpf", invented::textures({{"new_a", picture(16)},
                                                    {"hat_b", picture(32, 60)},
                                                    {"own_a", picture(16, 1)},
                                                    {"odd_a", picture(16, 0, 80)}})}}));
  invented::ModelSpec second;
  second.worn = {{mat("other"), {}}};
  second.meshes = {piece(0, 7, 20'000)};
  game.put(character_model_path(8), binder({{"c0008.flver", invented::model(second)}}));
  game.put(character_images_path(8, 1), invented::textures({{"other_a", picture(16, 5)}}));
  game.put(character_images_path(9, 0), Bytes(90));
  game.put(character_model_path(9), binder({{"a.txt", Bytes(9)}}));
  game.put(character_model_path(10), Bytes(90));

  const GameFiles files = game.open();
  const auto read = count_colours(files, 200);
  REQUIRE(read);
  const ColourCount* const c = read->get();
  // The materials' files.
  CHECK_FALSE(c->binders[0].fault);
  CHECK(c->binders[0].files == 9);
  CHECK(c->binders[0].bytes > 0);
  CHECK(c->binders[1].files == 1);
  REQUIRE(c->binders[2].fault);
  CHECK(c->binders[2].fault->kind == FaultKind::NotFound);
  CHECK(c->files == 10);
  CHECK(c->files_unread == 1);
  CHECK(c->file_why[static_cast<std::size_t>(FaultKind::Unsupported)] == 1);
  CHECK(c->names_again == 1);
  CHECK(c->pictures == 12);
  CHECK(c->with_path == 10);
  CHECK(c->by_kind == 9);
  CHECK(c->by_name == 7);
  CHECK(c->by_both == 6);
  CHECK(c->files_plain == 1);
  CHECK(c->files_layered == 1);
  // Whoever draws a character gets as far with each piece as the count does.
  const auto materials = Materials::open(files);
  REQUIRE(materials);
  std::array<std::uint32_t, kColourEnds> ends{};
  for (const std::uint16_t number : {std::uint16_t{7}, std::uint16_t{8}}) {
    const auto own = files.read(character_model_path(number));
    REQUIRE(own);
    const auto model = model_in(*own, ModelParts::Colours);
    REQUIRE(model);
    const ModelColours colours(files, &*materials, number, *own, *model);
    REQUIRE(colours.ends().size() == model->meshes.size());
    for (std::size_t i = 0; i < model->meshes.size(); ++i) {
      CHECK((colours.of(i) != nullptr) == (colours.ends()[i] == ColourEnd::Found));
      if (!model->meshes[i].fault) ++ends[static_cast<std::size_t>(colours.ends()[i])];
    }
    const ModelColours without(files, nullptr, number, *own, *model);
    CHECK(std::ranges::none_of(without.ends(), [](ColourEnd e) { return e == ColourEnd::Found; }));
  }
  for (std::size_t i = 0; i < kColourEnds; ++i) {
    CAPTURE(i);
    CHECK(ends[i] == c->ends[i].pieces);
  }
  // The characters.
  CHECK(c->there == 4);
  CHECK(c->taken == 4);
  CHECK(c->unread == 1);
  CHECK(c->why[static_cast<std::size_t>(FaultKind::Malformed)] == 1);
  CHECK(c->without == 1);
  CHECK(c->pieces == 16);
  CHECK(c->broken == 1);
  CHECK(c->materials == 13);
  CHECK(c->materials_broken == 0);
  CHECK(c->own_pictures == 2);
  CHECK(c->own_paths == 1);
  CHECK(c->most_bytes > 0);

  CHECK(pieces(*c, ColourEnd::Found) == 5);  // the coat twice, the hat, and the other's picture for both
  CHECK(c->ends[static_cast<std::size_t>(ColourEnd::Found)].triangles == 2 + 3 + 1 + 5 + 7);
  CHECK(c->ends[static_cast<std::size_t>(ColourEnd::Found)].characters == 2);
  CHECK(pieces(*c, ColourEnd::NoMaterial) == 2);
  CHECK(pieces(*c, ColourEnd::NoFile) == 1);
  CHECK(pieces(*c, ColourEnd::BrokenFile) == 1);
  CHECK(pieces(*c, ColourEnd::NoColour) == 1);
  CHECK(pieces(*c, ColourEnd::NoPath) == 1);
  CHECK(pieces(*c, ColourEnd::NotThere) == 1);
  CHECK(pieces(*c, ColourEnd::BrokenPack) == 1);
  CHECK(pieces(*c, ColourEnd::BrokenImage) == 1);  // of a form that isn't unpacked
  CHECK(pieces(*c, ColourEnd::NoSpots) == 1);      // the model's own path stands in the place of the file's

  CHECK(c->spots.at({0x15, false, 1}).pieces == 14);
  CHECK(c->spots.at({0, false, 0}).pieces == 1);
  CHECK(c->reach == std::array<std::uint32_t, 6>{11, 1, 1, 0, 0, 1});
  CHECK(c->span == std::array<std::uint32_t, 6>{11, 1, 1, 0, 0, 1});
  CHECK(c->layers[0].pieces == 1);
  CHECK(c->layers[1].pieces == 9);
  CHECK(c->layers[2].pieces == 1);
  CHECK(c->layers[3].pieces == 0);
  CHECK(c->signs_differ == 1);
  CHECK(c->homes.at({PictureHome::Character, PackPlace::OwnHigh}).pieces == 5);
  CHECK(c->homes.at({PictureHome::Character, PackPlace::OwnLow}).triangles == 7);
  CHECK(c->homes.at({PictureHome::Character, PackPlace::OtherLow}).triangles == 5);
  CHECK(c->homes.at({PictureHome::Character, PackPlace::Nowhere}).pieces == 1);
  CHECK(c->homes.at({PictureHome::Map, PackPlace::Nowhere}).pieces == 1);
  CHECK(c->forms.at({PixelFormat::Bc1, 16, 16, 1}) == 4);  // the other's counts for each of the two
  CHECK(c->forms.at({PixelFormat::Bc1, 32, 32, 1}) == 1);
  CHECK(c->forms.at({PixelFormat::Bc4, 16, 16, 1}) == 1);
  CHECK(c->clear.at(PixelFormat::Bc1) == std::array<std::uint32_t, 5>{1, 1, 2, 1, 0});
  CHECK(c->clear.at(PixelFormat::Bc4)[4] == 1);

  const auto few = count_colours(files, 1);
  REQUIRE(few);
  CHECK((*few)->taken == 1);
  CHECK((*few)->pieces == 15);
  CHECK(count_colours(files, 0).error().kind == FaultKind::NotFound);
}

TEST_CASE("the colours' count: without the materials' files it says where they aren't") {
  invented::Game game;
  invented::ModelSpec spec;
  spec.worn = {{mat("coat"), {}}};
  spec.meshes = {piece(0, 1, 1)};
  game.put(character_model_path(7), binder({{"c0007.flver", invented::model(spec)}}));
  const auto read = count_colours(game.open(), 200);
  REQUIRE(read);
  const ColourCount* const c = read->get();
  for (const auto& b : c->binders) CHECK(b.fault);
  CHECK(c->files == 0);
  CHECK(pieces(*c, ColourEnd::NoFile) == 1);

  invented::Game broken;
  broken.put(character_model_path(7), binder({{"c0007.flver", invented::model(spec)}}));
  broken.put(materials_path(0), Bytes(90));
  const auto other = count_colours(broken.open(), 200);
  REQUIRE(other);
  const ColourCount* const b = other->get();
  CHECK(b->binders[0].fault->kind == FaultKind::Malformed);
  CHECK(b->binders[1].fault->kind == FaultKind::NotFound);

  invented::Game none;
  none.put("/other", Bytes(4));
  CHECK(count_colours(none.open(), 200).error().kind == FaultKind::NotFound);
}
