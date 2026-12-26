#include <doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "en/dk/material.hpp"
#include "en/dk/model.hpp"
#include "en/dk/picture_packs.hpp"
#include "en/dk/texture.hpp"
#include "invented_game.hpp"

// Materials, pictures and models made up here.
using namespace en::dk;
using invented::Bytes;

namespace {

Bytes picture(std::uint32_t side = 8) {
  invented::DdsSpec d{.width = side, .height = side};
  d.pixels.resize(std::size_t{side} * side);
  return invented::dds(d);
}

Bytes pack(std::vector<std::string> names) {
  std::vector<invented::PackedTexture> list;
  for (std::string& n : names) list.push_back({std::move(n), picture()});
  return invented::textures(std::move(list));
}

Bytes binder(std::vector<std::pair<std::string, Bytes>> files) {
  invented::BinderSpec b;
  for (auto& [name, bytes] : files) {
    b.files.push_back({static_cast<std::int32_t>(b.files.size()), name, std::move(bytes), false});
  }
  return invented::binder(b);
}

invented::Mesh triangle() {
  invented::Mesh m;
  m.corners = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
  invented::Set s;
  s.numbers = {0, 1, 2};
  m.sets = {s};
  return m;
}

}  // namespace

TEST_CASE("a material: its pictures, each with its kind and its path") {
  const Bytes file = invented::material({.pictures = {{"One_Albedo_0", "x:\\chr\\c0007\\tex\\c0007_Coat_A.tif"}, {"Two", ""}}});
  CHECK(looks_like_material(file));
  const auto read = read_material(file);
  REQUIRE(read);
  REQUIRE(read->size() == 2);
  CHECK((*read)[0].kind == "One_Albedo_0");
  CHECK((*read)[0].path == "x:\\chr\\c0007\\tex\\c0007_Coat_A.tif");
  CHECK((*read)[1].kind == "Two");
  CHECK((*read)[1].path.empty());

  CHECK(read_material(Bytes(80)).error().kind == FaultKind::Malformed);
  CHECK(read_material({file.data(), 40}).error().kind == FaultKind::Malformed);
  CHECK(read_material(invented::material({.version = 3})).error().kind == FaultKind::Unsupported);
  Bytes more = file;
  invented::set(more, 28, 5'000, 4);
  CHECK(read_material(more).error().kind == FaultKind::TooLarge);
  more = file;
  invented::set(more, 32, 200, 4);
  CHECK(read_material(more).error().kind == FaultKind::Malformed);
  invented::set(more, 32, 300, 4);
  CHECK(read_material(more).error().kind == FaultKind::TooLarge);
  more = file;
  invented::set(more, 56 + 3 * 40, more.size(), 8);  // the first picture's kind lies past the end
  CHECK(read_material(more).error().kind == FaultKind::Malformed);
  invented::set(more, 56 + 3 * 40, 0, 8);  // and nowhere is no fault
  REQUIRE(read_material(more));
  CHECK(read_material(more)->front().kind.empty());
}

TEST_CASE("a material: which of its pictures are its colours") {
  CHECK(bare_name("X\\A\\b/C_D.matxml") == "c_d");
  CHECK(bare_name("C_D") == "c_d");
  CHECK(bare_name("a\\b.c.tif") == "b.c");
  CHECK(bare_name("").empty());
  const auto signs = [](std::string kind, std::string path) {
    const ColourSigns s = colour_signs({std::move(kind), std::move(path)});
    return (s.by_kind ? 1 : 0) + (s.by_name ? 2 : 0);
  };
  CHECK(signs("x_ALBEDOmap", "a\\b_n.tif") == 1);
  CHECK(signs("x", "a\\b_A.tif") == 2);
  CHECK(signs("albedo", "b_a") == 3);
  CHECK(signs("albed", "a_a\\b_an.tif") == 0);
  CHECK(signs("", "") == 0);

  const std::vector<MaterialPicture> several{{"x", "b_n.tif"}, {"albedo", ""}, {"x", "c_a.tif"}, {"albedo", "d.tif"}, {"albedo", "e_a.tif"}};
  CHECK(colour_picture(several) == 3);                         // the first by its kind that has a path
  CHECK(colour_picture(std::span(several).first(3)) == 2);     // a path is worth more than a kind
  CHECK(colour_picture(std::span(several).first(2)) == 1);
  CHECK_FALSE(colour_picture(std::span(several).first(1)));
}

TEST_CASE("the materials: found by their names, the last expansion's first") {
  invented::Game game;
  const auto file = [](std::string path) { return invented::material({.pictures = {{"albedo", std::move(path)}}}); };
  game.put(materials_path(0), binder({{"n:\\mat\\Coat.matbin", file("old_a.tif")}, {"n:\\mat\\hat.matbin", file("hat_a.tif")},
                                      {"n:\\mat\\list.txt", Bytes(80)}}));
  game.put(materials_path(2), binder({{"n:\\new\\coat.matbin", file("new_a.tif")}}));
  const GameFiles files = game.open();
  const auto all = Materials::open(files);
  REQUIRE(all);
  CHECK(all->all().size() == 4);
  CHECK(all->bytes(0) > 0);
  CHECK(all->bytes(1) == 0);
  const auto coats = all->find("coat");
  REQUIRE(coats.size() == 2);
  CHECK(all->read(files, coats[0])->front().path == "new_a.tif");
  CHECK(all->read(files, coats[1])->front().path == "old_a.tif");
  CHECK(all->read(files, all->find("hat").front())->front().path == "hat_a.tif");
  CHECK(all->read(files, all->find("list").front()).error().kind == FaultKind::NotFound);
  CHECK(all->find("coa").empty());
  CHECK(all->find("zzz").empty());

  invented::Game none;
  none.put("/other", Bytes(4));
  CHECK(Materials::open(none.open()).error().kind == FaultKind::NotFound);
  invented::Game broken;
  broken.put(materials_path(1), Bytes(90));
  CHECK(Materials::open(broken.open()).error().kind == FaultKind::Malformed);
}

TEST_CASE("a material's picture: whose it is, by the path it was made at") {
  const auto aim = [](std::string_view path) {
    const PictureAim a = aim_of(path);
    return std::to_string(static_cast<int>(a.home)) + " " + std::to_string(a.character) + " " + a.name;
  };
  CHECK(aim("\\X\\CHR\\C1234\\tex\\C1234_Coat_a.tif") == "0 1234 c1234_coat_a");
  CHECK(aim("n:/x/chr/c0007/c0007_a.png") == "0 7 c0007_a");
  CHECK(aim("c1234_coat_a.tif") == "0 1234 c1234_coat_a");
  CHECK(aim("n:\\x\\chr\\shared\\c1234.tif") == "4 0 c1234");
  CHECK(aim("n:\\x\\parts\\body\\bd_a.tif") == "1 0 bd_a");
  CHECK(aim("n:\\x\\asset\\aet\\aet012\\aet012_345_a.tif") == "2 0 aet012_345_a");
  CHECK(aim("n:\\x\\map\\m10\\wall_a.tif") == "3 0 wall_a");
  CHECK(aim("").starts_with("4 0 "));
}

TEST_CASE("a material's picture: the packs it is looked for in") {
  invented::Game game;
  game.put(character_images_path(7, 0), binder({{"c0007.tpf", pack({"c0007_Coat_a", "both_a"})}}));
  game.put(character_images_path(7, 1), binder({{"c0007.tpf", pack({"low_a", "both_a"})}}));
  game.put(character_images_path(8, 0), pack({"c0008_a"}));
  game.put(character_images_path(8, 1), pack({"c0008_low_a", "c0008_a"}));
  game.put(character_images_path(9, 0), Bytes(90));
  game.put("/parts/common_body.tpf.dcx", pack({"bd_a"}));
  game.put("/parts/bd_m_1010.partsbnd.dcx", pack({"BD_M_1010_a", "bd_m_1010_coat_a"}));
  game.put("/asset/aet/aet012/aet012_345.tpf.dcx", pack({"aet012_345_a"}));
  const GameFiles files = game.open();
  const Bytes own = binder({{"c0007.flver", invented::model({})}, {"c0007.tpf", pack({"beside_a"})}});
  PicturePacks packs(files, 7, own);
  const auto place = [&](std::string_view path) {
    const auto found = packs.find(aim_of(path));
    if (!found) return -1 - static_cast<int>(found.error().kind);
    CHECK(read_dds(found->image));
    return static_cast<int>(found->place);
  };
  CHECK(place("x\\beside_a.tif") == static_cast<int>(PackPlace::Model));
  CHECK(packs.bytes() == 0);
  CHECK(place("chr\\c0007\\c0007_coat_a.tif") == static_cast<int>(PackPlace::OwnHigh));
  CHECK(packs.bytes() > 0);
  CHECK(place("chr\\c0007\\both_a.tif") == static_cast<int>(PackPlace::OwnHigh));
  CHECK(place("chr\\c0007\\low_a.tif") == static_cast<int>(PackPlace::OwnLow));
  CHECK(place("chr\\c0008\\c0008_a.tif") == static_cast<int>(PackPlace::OtherHigh));
  CHECK(place("chr\\c0008\\c0008_low_a.tif") == static_cast<int>(PackPlace::OtherLow));
  CHECK(place("parts\\bd_a.tif") == static_cast<int>(PackPlace::Parts));
  CHECK(place("asset\\aet012_345_a.tif") == static_cast<int>(PackPlace::Asset));
  CHECK(place("parts\\BD_M_1010_a.tif") == static_cast<int>(PackPlace::Garment));
  CHECK(place("x\\bd_m_1010_coat_a.tif") == static_cast<int>(PackPlace::Garment));
  constexpr int kNot = -1 - static_cast<int>(FaultKind::NotFound), kBroken = -1 - static_cast<int>(FaultKind::Malformed);
  CHECK(place("chr\\c0007\\nothing_a.tif") == kNot);
  CHECK(place("asset\\aet012_346_a.tif") == kNot);
  CHECK(place("parts\\bd_m_101_a.tif") == kNot);
  CHECK(place("parts\\bd_m_1011_a.tif") == kNot);
  CHECK(place("bd_a.tif") == kNot);  // nothing says that it is the bodies'
  CHECK(place("chr\\c0009\\c0009_a.tif") == kBroken);
}

TEST_CASE("a model with its colours: each corner's spot, and the materials") {
  invented::ModelSpec spec;
  spec.meshes.assign(4, triangle());
  spec.meshes[0].spots = {0, 0, 2048, -1024, 4096, 1};
  spec.meshes[0].before = 8, spec.meshes[0].after = 4, spec.meshes[0].material = 1;
  spec.meshes[1].spots = {0, 512, 9, 9, 1, 2, 9, 9, 3, 4, 9, 9}, spec.meshes[1].spots_each = 2;
  spec.meshes[1].spot_form = 0x16, spec.meshes[1].spots_apart = true, spec.meshes[1].other_first = true;
  spec.meshes[2].spots = {1, 2, 3, 4, 5, 6}, spec.meshes[2].spot_form = 0x77;
  spec.worn = {{"n:\\a.matxml", {{"kind", "path_a.tif"}, {"other", ""}}}, {"n:\\B.matxml", {}}};
  const Bytes file = invented::model(spec);
  const auto model = read_model(file, {}, ModelParts::Colours);
  REQUIRE(model);
  for (const Model::Mesh& m : model->meshes) CHECK_FALSE(m.fault);
  const Model::Mesh* mesh = &model->meshes[0];
  CHECK(mesh->spots == std::vector<Spot>{{0, 0}, {1, -0.5f}, {2, 1.f / 2048}});
  CHECK(mesh->spot_form == 0x15);
  CHECK(mesh->spots_each == 1);
  CHECK_FALSE(mesh->spots_apart);
  CHECK(mesh->material == 1);
  mesh = &model->meshes[1];
  CHECK(mesh->spots == std::vector<Spot>{{0, 0.25f}, {1.f / 2048, 2.f / 2048}, {3.f / 2048, 4.f / 2048}});
  CHECK(mesh->spots_each == 2);
  CHECK(mesh->spots_apart);
  mesh = &model->meshes[2];
  CHECK(mesh->spots.empty());
  CHECK(mesh->spot_form == 0x77);
  CHECK(mesh->corners.size() == 3);
  mesh = &model->meshes[3];
  CHECK(mesh->spots.empty());
  CHECK(mesh->spot_form == 0);
  CHECK(mesh->spots_each == 0);
  REQUIRE(model->materials.size() == 2);
  CHECK(model->materials_broken == 0);
  CHECK(model->materials[0].file == "n:\\a.matxml");
  REQUIRE(model->materials[0].pictures.size() == 2);
  CHECK(model->materials[0].pictures[0].kind == "kind");
  CHECK(model->materials[0].pictures[0].path == "path_a.tif");
  CHECK(model->materials[0].pictures[1].path.empty());
  CHECK(model->materials[1].file == "n:\\B.matxml");
  CHECK(model->materials[1].pictures.empty());

  const auto plain = read_model(file);
  REQUIRE(plain);
  CHECK(plain->materials.empty());
  CHECK(plain->meshes[0].spots.empty());
  CHECK(plain->meshes[0].corners == model->meshes[0].corners);

  SUBCASE("a name that isn't there leaves its material empty") {
    Bytes broken = file;
    invented::set(broken, 0x80 + 4, broken.size(), 4);  // the first material's file
    const auto read = read_model(broken, {}, ModelParts::Colours);
    REQUIRE(read);
    CHECK(read->materials_broken == 1);
    CHECK(read->materials[0].file.empty());
    CHECK(read->materials[1].file == "n:\\B.matxml");
  }
  SUBCASE("pictures that aren't there") {
    Bytes broken = file;
    invented::set(broken, 0x80 + 12, 1, 4);  // the first of two is the second of two
    CHECK(read_model(broken, {}, ModelParts::Colours)->materials_broken == 1);
    broken = file;
    invented::set(broken, 0x58, 60'000, 4);  // a table that runs past the end is none
    const auto read = read_model(broken, {}, ModelParts::Colours);
    REQUIRE(read);
    CHECK(read->materials_broken == 1);
    CHECK(read->materials[1].file == "n:\\B.matxml");
  }
  SUBCASE("the limits, and names of another kind") {
    CHECK(read_model(file, {.max_materials = 1}, ModelParts::Colours)->materials_broken == 1);
    CHECK(read_model(file, {.max_pictures = 1}, ModelParts::Colours)->materials_broken == 1);
    CHECK(read_model(file, {.max_name = 4}, ModelParts::Colours)->materials[0].file == "n:\\a");
    Bytes narrow = file;
    invented::set(narrow, 0x49, 0, 1);
    CHECK(read_model(narrow, {}, ModelParts::Colours)->materials_broken == 2);
  }
}
