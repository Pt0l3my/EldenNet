#include "en/dk/model_colours.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <utility>

#include "en/dk/texture.hpp"

namespace en::dk {

proto::Expected<std::vector<MaterialPicture>, ColourEnd> worn_pictures(const GameFiles& files,
                                                                       const Materials* materials,
                                                                       const Model& model, const Model::Mesh& mesh) {
  if (mesh.material >= model.materials.size()) return proto::Unexpected{ColourEnd::NoMaterial};
  const Model::Material& own = model.materials[mesh.material];
  const std::string name = bare_name(own.file);
  if (name.empty()) return proto::Unexpected{ColourEnd::NoMaterial};
  const auto places = materials == nullptr ? std::span<const Materials::Place>() : materials->find(name);
  if (places.empty()) return proto::Unexpected{ColourEnd::NoFile};
  auto pictures = materials->read(files, places.front());
  if (!pictures) return proto::Unexpected{ColourEnd::BrokenFile};
  for (const MaterialPicture& p : own.pictures) {
    if (p.path.empty()) continue;
    const auto same = std::find_if(pictures->begin(), pictures->end(), [&](const auto& q) { return q.kind == p.kind; });
    if (same != pictures->end()) same->path = p.path;
  }
  return std::move(*pictures);
}

ModelColours::ModelColours(const GameFiles& files, const Materials* materials, std::uint16_t character,
                           std::span<const std::byte> binder, const Model& model) {
  struct Known {
    ColourEnd end = ColourEnd::Found;
    std::uint32_t which = 0;
  };
  PicturePacks packs(files, character, binder);
  std::map<std::string, Known> known;  // by path
  std::uint64_t bytes = 0;
  const auto open = [&](const std::string& path) -> Known {
    const auto found = packs.find(aim_of(path));
    if (!found) return {found.error().kind == FaultKind::NotFound ? ColourEnd::NotThere : ColourEnd::BrokenPack, 0};
    if (found->image.size() > kMostBytes - bytes) return {ColourEnd::BrokenImage, 0};
    const auto which = wear({found->image.begin(), found->image.end()});  // a copy: the packs go with this function
    if (!which) return {ColourEnd::BrokenImage, 0};
    bytes += found->image.size();
    return {ColourEnd::Found, *which};
  };
  const auto piece = [&](const Model::Mesh& mesh) -> Known {
    const auto pictures = worn_pictures(files, materials, model, mesh);
    if (!pictures) return {pictures.error(), 0};
    const auto chosen = colour_picture(*pictures);
    if (!chosen) return {ColourEnd::NoColour, 0};
    const std::string& path = (*pictures)[*chosen].path;
    if (path.empty()) return {ColourEnd::NoPath, 0};
    const auto [it, first] = known.try_emplace(path);
    if (first) it->second = open(path);
    if (it->second.end == ColourEnd::Found && mesh.spots.empty()) return {ColourEnd::NoSpots, 0};
    return it->second;
  };
  for (const Model::Mesh& mesh : model.meshes) {
    const Known k = mesh.fault ? Known{ColourEnd::NoMaterial, 0} : piece(mesh);
    ends_.push_back(k.end), which_.push_back(k.which);
  }
}

ModelColours::ModelColours(std::vector<std::vector<std::byte>> pictures,
                           std::span<const std::optional<std::uint32_t>> which) {
  std::vector<std::optional<std::uint32_t>> places;
  for (auto& p : pictures) places.push_back(wear(std::move(p)));
  for (const auto& w : which) {
    const bool named = w && *w < places.size();
    ends_.push_back(!named ? ColourEnd::NoColour : places[*w] ? ColourEnd::Found : ColourEnd::BrokenImage);
    which_.push_back(named ? places[*w].value_or(0) : 0);
  }
}

std::optional<std::uint32_t> ModelColours::wear(std::vector<std::byte> bytes) {
  const auto image = read_dds(bytes);
  if (!image) return std::nullopt;
  Skin skin(*image);
  if (skin.levels() == 0) return std::nullopt;
  worn_.push_back(std::make_unique<Worn>(Worn{std::move(bytes), std::move(skin)}));
  return static_cast<std::uint32_t>(worn_.size() - 1);
}

Skin* ModelColours::of(std::size_t piece) const noexcept {
  return piece < ends_.size() && ends_[piece] == ColourEnd::Found ? &worn_[which_[piece]]->skin : nullptr;
}

void ModelColours::tidy() const noexcept {
  std::uint64_t all = 0;
  for (const auto& w : worn_) all += w->skin.bytes();
  if (all <= kMostUnpacked) return;
  for (const auto& w : worn_) w->skin.let_go();
}

}  // namespace en::dk
