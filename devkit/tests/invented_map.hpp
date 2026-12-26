#pragma once
// The map's files as the leads describe them, written by us with invented numbers and names (0013 §12).
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

#include "en/dk/geometry.hpp"
#include "en/dk/model.hpp"
#include "en/dk/placement.hpp"
#include "en/dk/script.hpp"
#include "invented.hpp"

namespace invented {

struct Set {
  std::vector<std::uint32_t> numbers = {};
  std::uint32_t flags = 0;
  bool strip = false;
  unsigned bits = 16;
  bool says_bits = true;  // else the set leaves it to the header
};
struct Mesh {
  std::vector<en::dk::Point> corners = {};
  std::vector<Set> sets = {};
  unsigned before = 0;     // bytes of a corner before its position, and after it
  unsigned after = 0;
  bool four = false;       // the position has a fourth number
  bool other_first = false;  // a buffer without positions stands before the one that has them
  std::uint32_t weighted = 0;
  std::int32_t joint = 0;
  // Behind the position: a corner's spots as they are stored, two numbers each, `spots_each` of them one after the other.
  std::vector<std::int16_t> spots = {};
  std::uint32_t spot_form = 0x15, spots_each = 1;  // the member's type; one of 16 or 0x16 holds two of them
  bool spots_apart = false;                        // in a buffer of their own, behind the one with the positions
  std::uint32_t material = 0;
};
struct ModelMaterial {
  std::string file;
  std::vector<en::dk::MaterialPicture> pictures = {};
};
struct ModelSpec {
  std::vector<Mesh> meshes = {};
  std::uint32_t version = 0x2001a;
  unsigned bits = 16;
  std::uint32_t dummies = 0, materials = 0, bones = 0;
  en::dk::Box box = {};
  std::vector<en::dk::Model::Joint> joints = {};  // these instead of `bones` empty ones
  std::vector<ModelMaterial> worn = {};           // these instead of `materials` empty ones
};
Bytes model(const ModelSpec& spec);

struct MaterialSpec {
  std::vector<en::dk::MaterialPicture> pictures = {};
  std::uint32_t numbers = 3, version = 2;
};
Bytes material(const MaterialSpec& spec);

struct PlacedModel {
  std::uint32_t type = 0;
  std::string name;  // ASCII
};
struct PlacedPart {
  std::uint32_t type = 0;
  std::int32_t model = -1;
  en::dk::Point position = {}, turn = {}, scale = {};
  std::uint32_t entity = 0;
  bool block = true;  // whether it has the block with the entity number
  // The fourth block, which the writer sets down for any type of part that has one here.
  std::optional<en::dk::Placement::Character> character = std::nullopt;
};
struct PlacementSpec {
  std::uint32_t version = 73;
  std::vector<PlacedModel> models;
  std::vector<PlacedPart> parts;
  bool parts_first = false;
  std::uint32_t others = 2;  // records in each list between them
  // Added to the number that the last model, and the last part, has within its type.
  std::uint32_t model_off = 0, part_off = 0;
};
Bytes placement(const PlacementSpec& spec);

struct DdsSpec {
  std::uint32_t width = 8, height = 8, levels = 1;
  std::uint32_t dxgi = 98;       // in the longer header; 0 for none, when the letters or the masks say what it is
  std::string letters = {};           // four of them
  std::uint32_t bits = 0, red = 0, green = 0, blue = 0;
  Bytes pixels = {};
};
Bytes dds(const DdsSpec& spec);
struct BmpSpec {
  std::uint32_t width = 4, height = 4, bits = 24;
  bool from_below = true;
  std::vector<std::uint32_t> pixels = {};  // 0xRRGGBB, from the top left
};
Bytes bmp(const BmpSpec& spec);
struct PackedTexture {
  std::string name;
  Bytes file;
  bool numbers = false;  // whether numbers of its own follow the record
};
Bytes textures(std::vector<PackedTexture> list, bool wide = true);

struct TextGroup {
  std::int32_t first = 0;
  std::vector<std::optional<std::u16string>> texts;
};
Bytes text_table(const std::vector<TextGroup>& groups);

// A script's numbers are given as they stand in the file: `numbers({{1, 1}, {77, 4}})` is one byte, then four, each at a
// place that its own size divides, as the game's are.
struct Wide {
  std::uint64_t value = 0;
  unsigned bytes = 4;
};
Bytes numbers(std::initializer_list<Wide> list);
struct ScriptStep {
  std::uint32_t bank = 0, kind = 0;
  Bytes numbers = {};
};
struct ScriptEvent {
  std::uint32_t number = 0;
  std::vector<ScriptStep> steps = {};
  std::vector<en::dk::Script::Put> puts = {};
};
Bytes script(const std::vector<ScriptEvent>& events);

// A little-endian number written over what stands there, for a file with one thing wrong.
void set(Bytes& bytes, std::size_t at, std::uint64_t value, unsigned length);

}  // namespace invented
