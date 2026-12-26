#include "en/dk/colour_count.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "en/dk/bnd4.hpp"
#include "en/dk/characters.hpp"
#include "en/dk/model.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/pixels.hpp"
#include "spread.hpp"

namespace en::dk {
namespace {

using Clock = std::chrono::steady_clock;

std::size_t of(const Fault& f) { return static_cast<std::size_t>(f.kind); }
std::uint32_t since(Clock::time_point began) {
  return static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - began).count());
}
void add(Share& share, std::uint64_t triangles) { ++share.pieces, share.triangles += triangles; }

void count_files(const GameFiles& files, const Materials& materials, ColourCount& out) {
  std::string_view last;
  for (const Materials::Place& place : materials.all()) {
    ++out.files, ++out.binders[place.binder].files;
    out.names_again += place.name == last, last = place.name;
    const auto pictures = materials.read(files, place);
    if (!pictures) {
      ++out.files_unread, ++out.file_why[of(pictures.error())];
      continue;
    }
    std::uint32_t kinds = 0;
    for (const MaterialPicture& p : *pictures) {
      const ColourSigns signs = colour_signs(p);
      ++out.pictures, out.with_path += !p.path.empty();
      out.by_kind += signs.by_kind, out.by_name += signs.by_name, out.by_both += signs.by_kind && signs.by_name;
      kinds += signs.by_kind;
    }
    out.files_plain += !colour_picture(*pictures), out.files_layered += kinds > 1;
  }
}

// What a model's one picture of colours turned out to be.
struct Picture {
  ColourEnd end = ColourEnd::Found;
  PackPlace place = PackPlace::Nowhere;
};

class Character {
 public:
  Character(const GameFiles& files, const Materials* materials, ColourCount& out) noexcept
      : files_(&files), materials_(materials), out_(&out) {}

  std::optional<Fault> take(std::uint16_t number) {
    const auto bytes = files_->read(character_model_path(number));
    if (!bytes) return bytes.error();
    const auto model = model_in(*bytes, ModelParts::Colours);
    if (!model) {
      if (model.error().kind != FaultKind::NotFound) return model.error();
      return ++out_->without, std::nullopt;
    }
    out_->materials += static_cast<std::uint32_t>(model->materials.size());
    out_->materials_broken += model->materials_broken;
    for (const Model::Material& m : model->materials) {
      out_->own_pictures += static_cast<std::uint32_t>(m.pictures.size());
      for (const MaterialPicture& p : m.pictures) out_->own_paths += !p.path.empty();
    }
    PicturePacks packs(*files_, number, *bytes);
    std::map<std::string, Picture> pictures;
    std::array<bool, kColourEnds> ended{};
    for (const Model::Mesh& mesh : model->meshes) {
      ++out_->pieces;
      if (mesh.fault) {
        ++out_->broken;
        continue;
      }
      const std::uint64_t triangles = mesh.triangles.size() / 3;
      spots(mesh, triangles);
      const auto end = static_cast<std::size_t>(piece(*model, mesh, triangles, packs, pictures));
      add(out_->ends[end], triangles);
      ended[end] = true;
    }
    for (std::size_t i = 0; i < kColourEnds; ++i) out_->ends[i].characters += ended[i];
    out_->most_bytes = std::max(out_->most_bytes, packs.bytes());
    return std::nullopt;
  }

 private:
  void spots(const Model::Mesh& mesh, std::uint64_t triangles) {
    add(out_->spots[{mesh.spot_form, mesh.spots_apart, mesh.spots_each}], triangles);
    if (mesh.spots.empty()) return;
    Spot low = mesh.spots.front(), high = low;
    for (const Spot& s : mesh.spots) {
      low = {std::min(low.across, s.across), std::min(low.down, s.down)};
      high = {std::max(high.across, s.across), std::max(high.down, s.down)};
    }
    const float most = std::max({std::abs(low.across), std::abs(low.down), std::abs(high.across), std::abs(high.down)});
    const auto step = [](float whole) {
      std::size_t i = 0;
      for (float bound = 0.5f; i < 5 && whole > bound; bound *= 2) ++i;
      return i;
    };
    ++out_->reach[step(most)], ++out_->span[step(std::max(high.across - low.across, high.down - low.down))];
  }

  ColourEnd piece(const Model& model, const Model::Mesh& mesh, std::uint64_t triangles, PicturePacks& packs,
                  std::map<std::string, Picture>& known) {
    if (mesh.material >= model.materials.size()) return ColourEnd::NoMaterial;
    const Model::Material& own = model.materials[mesh.material];
    const std::string name = bare_name(own.file);
    if (name.empty()) return ColourEnd::NoMaterial;
    const auto files = materials_ == nullptr ? std::span<const Materials::Place>() : materials_->find(name);
    if (files.empty()) return ColourEnd::NoFile;
    auto pictures = materials_->read(*files_, files.front());
    if (!pictures) return ColourEnd::BrokenFile;
    // What the model names itself stands in the place of the file's.
    for (const MaterialPicture& p : own.pictures) {
      if (p.path.empty()) continue;
      const auto same = std::find_if(pictures->begin(), pictures->end(), [&](const auto& q) { return q.kind == p.kind; });
      if (same != pictures->end()) same->path = p.path;
    }
    std::size_t kinds = 0, by_name = pictures->size(), by_kind = by_name;
    for (std::size_t i = pictures->size(); i-- > 0;) {
      const ColourSigns signs = colour_signs((*pictures)[i]);
      if (signs.by_kind) ++kinds, by_kind = i;
      if (signs.by_name) by_name = i;
    }
    add(out_->layers[std::min<std::size_t>(kinds, 3)], triangles);
    out_->signs_differ += by_kind < pictures->size() && by_name < pictures->size() && by_kind != by_name;
    const auto chosen = colour_picture(*pictures);
    if (!chosen) return ColourEnd::NoColour;
    const std::string& path = (*pictures)[*chosen].path;
    if (path.empty()) return ColourEnd::NoPath;
    const PictureAim aim = aim_of(path);
    const auto [it, first] = known.try_emplace(path);
    if (first) it->second = picture(aim, packs);
    const Picture& p = it->second;
    add(out_->homes[{aim.home, p.place}], triangles);
    return p.end == ColourEnd::Found && mesh.spots.empty() ? ColourEnd::NoSpots : p.end;
  }

  Picture picture(const PictureAim& aim, PicturePacks& packs) {
    const auto found = packs.find(aim);
    if (!found) {
      return {found.error().kind == FaultKind::NotFound ? ColourEnd::NotThere : ColourEnd::BrokenPack,
              PackPlace::Nowhere};
    }
    const auto image = read_dds(found->image);
    if (!image) return {ColourEnd::BrokenImage, found->place};
    ++out_->forms[{image->format, image->width, image->height, image->levels}];
    const std::size_t clear = how_clear(*image);
    ++out_->clear[image->format][clear];
    return {clear == 4 ? ColourEnd::BrokenImage : ColourEnd::Found, found->place};
  }

  // Looks at the first copy in the file that has no more than 64 pixels a side, or at the smallest there is.
  static std::size_t how_clear(const Image& image) {
    std::uint32_t level = 0;
    while (level + 1 < image.levels && std::max(image.width, image.height) >> level > 64) ++level;
    const auto pixels = to_rgba(level_of(image, level));
    if (!pixels || pixels->empty()) return 4;
    std::size_t clear = 0;
    for (std::size_t i = 3; i < pixels->size(); i += 4) clear += (*pixels)[i] < 128;
    const std::size_t all = pixels->size() / 4;
    return clear == 0 ? 0 : clear * 10 <= all ? 1 : clear * 2 <= all ? 2 : 3;
  }

  const GameFiles* files_;
  const Materials* materials_;
  ColourCount* out_;
};

}  // namespace

proto::Expected<std::unique_ptr<const ColourCount>, Fault> count_colours(const GameFiles& files, std::uint32_t most) {
  auto counted = std::make_unique<ColourCount>();
  ColourCount& out = *counted;
  const auto numbers = characters_with_model(files);
  if (!numbers) return proto::Unexpected{numbers.error()};
  out.there = static_cast<std::uint32_t>(numbers->size());
  if (out.there == 0 || most == 0) return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, most}};
  auto began = Clock::now();
  const auto materials = Materials::open(files);
  for (std::uint8_t i = 0; i < kMaterialPlaces; ++i) {
    if (const auto there = files.find(materials_path(i)); !there) out.binders[i].fault = there.error();
    else if (!materials) out.binders[i].fault = materials.error();
    else out.binders[i].bytes = materials->bytes(i);
  }
  if (materials) count_files(files, *materials, out);
  out.took_materials = since(began), began = Clock::now();
  Character character(files, materials ? &*materials : nullptr, out);
  for (const std::uint32_t i : spread(out.there, most)) {
    ++out.taken;
    if (const auto fault = character.take((*numbers)[i])) ++out.unread, ++out.why[of(*fault)];
  }
  out.took_models = since(began);
  return std::unique_ptr<const ColourCount>(std::move(counted));
}

}  // namespace en::dk
