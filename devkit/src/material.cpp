#include "en/dk/material.hpp"

#include <algorithm>
#include <utility>

#include "little.hpp"

namespace en::dk {
namespace {

using little::Bytes;
using little::fits;
using little::u32;
using little::u64;

constexpr std::string_view kMagic{"MAB\0", 4};
constexpr std::uint64_t kHeader = 56, kNumber = 40, kPicture = 48;
constexpr std::uint32_t kVersion = 2;

constexpr char small(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

bool by_name(const Materials::Place& a, const Materials::Place& b) noexcept {
  return a.name != b.name ? a.name < b.name : a.binder > b.binder;
}

}  // namespace

bool looks_like_material(Bytes file) noexcept { return little::begins(file, kMagic); }

proto::Expected<std::vector<MaterialPicture>, Fault> read_material(Bytes b, const MaterialLimits& limits) {
  if (b.size() < kHeader || !looks_like_material(b)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, b.size(), kHeader}};
  }
  if (u32(b, 4) != kVersion) return proto::Unexpected{Fault{FaultKind::Unsupported, 4, u32(b, 4), kVersion}};
  const std::uint32_t numbers = u32(b, 28), pictures = u32(b, 32);
  if (numbers > limits.max_numbers) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, 28, numbers, limits.max_numbers}};
  }
  if (pictures > limits.max_pictures) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, 32, pictures, limits.max_pictures}};
  }
  const std::uint64_t first = kHeader + numbers * kNumber;
  if (!fits(b, first, pictures, kPicture)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 32, pictures, b.size()}};
  }
  std::vector<MaterialPicture> out;
  out.reserve(pictures);
  for (std::uint64_t i = 0; i < pictures; ++i) {
    const std::uint64_t at = first + i * kPicture;
    std::string words[2];
    for (std::uint64_t k = 0; k < 2; ++k) {
      const std::uint64_t lies = u64(b, at + k * 8);
      if (lies == 0) continue;
      if (lies < kHeader || lies >= b.size()) {
        return proto::Unexpected{Fault{FaultKind::Malformed, at + k * 8, lies, b.size()}};
      }
      words[k] = little::wide_text(b, lies, limits.max_name);
    }
    out.push_back({std::move(words[0]), std::move(words[1])});
  }
  return out;
}

std::string bare_name(std::string_view path) {
  if (const auto folder = path.find_last_of("/\\"); folder != path.npos) path.remove_prefix(folder + 1);
  path = path.substr(0, path.rfind('.'));
  std::string out(path);
  std::transform(out.begin(), out.end(), out.begin(), small);
  return out;
}

ColourSigns colour_signs(const MaterialPicture& picture) {
  constexpr std::string_view kKind = "albedo", kEnding = "_a";
  const std::string name = bare_name(picture.path);
  const auto same = [](char a, char b) { return small(a) == b; };
  return {std::search(picture.kind.begin(), picture.kind.end(), kKind.begin(), kKind.end(), same) !=
              picture.kind.end(),
          name.ends_with(kEnding)};
}

std::optional<std::size_t> colour_picture(std::span<const MaterialPicture> pictures) {
  std::optional<std::size_t> out;
  int best = 0;
  for (std::size_t i = 0; i < pictures.size(); ++i) {
    const ColourSigns signs = colour_signs(pictures[i]);
    if (!signs.by_kind && !signs.by_name) continue;
    const int worth = (pictures[i].path.empty() ? 0 : 2) + (signs.by_kind ? 2 : 1);
    if (worth > best) best = worth, out = i;
  }
  return out;
}

std::string materials_path(std::uint8_t place) {
  constexpr std::string_view kEndings[kMaterialPlaces] = {"", "_dlc01", "_dlc02"};
  std::string out = "/material/allmaterial";
  out += kEndings[place % kMaterialPlaces];
  return out + ".matbinbnd.dcx";
}

proto::Expected<Materials, Fault> Materials::open(const GameFiles& files) {
  Materials out;
  for (std::uint8_t i = 0; i < kMaterialPlaces; ++i) {
    auto bytes = files.read(materials_path(i));
    if (!bytes && bytes.error().kind == FaultKind::NotFound) continue;
    if (!bytes) return proto::Unexpected{bytes.error()};
    auto list = open_binder(*bytes);
    if (!list) return proto::Unexpected{list.error()};
    const auto all = list->files();
    for (std::uint32_t f = 0; f < all.size(); ++f) {
      std::string name = bare_name(list->name(all[f]));
      if (!name.empty()) out.places_.push_back({std::move(name), i, f});
    }
    out.binders_[i] = Held{std::move(*bytes), std::move(*list)};  // the list points into bytes that stay
  }
  if (std::none_of(out.binders_.begin(), out.binders_.end(), [](const auto& b) { return b.has_value(); })) {
    return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, kMaterialPlaces}};
  }
  std::stable_sort(out.places_.begin(), out.places_.end(), by_name);
  return out;
}

std::span<const Materials::Place> Materials::find(std::string_view bare) const noexcept {
  const auto first = std::lower_bound(places_.begin(), places_.end(), bare,
                                      [](const Place& p, std::string_view name) { return p.name < name; });
  auto last = first;
  while (last != places_.end() && last->name == bare) ++last;
  return {first, last};
}

proto::Expected<std::vector<MaterialPicture>, Fault> Materials::read(const GameFiles& files, const Place& place) const {
  const auto& held = binders_[place.binder % kMaterialPlaces];
  if (!held || place.file >= held->list.files().size()) {
    return proto::Unexpected{Fault{FaultKind::NotFound, place.binder, place.file, 0}};
  }
  const Binder::File& f = held->list.files()[place.file];
  if (!f.packed) {
    if (!looks_like_material(f.bytes)) return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, 0}};
    return read_material(f.bytes);
  }
  const auto inner = files.opened({f.bytes.begin(), f.bytes.end()});
  if (!inner) return proto::Unexpected{inner.error()};
  if (!looks_like_material(*inner)) return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, 0}};
  return read_material(*inner);
}

std::uint64_t Materials::bytes(std::uint8_t binder) const noexcept {
  const auto& held = binders_[binder % kMaterialPlaces];
  return held ? held->bytes.size() : 0;
}

}  // namespace en::dk
