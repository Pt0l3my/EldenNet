#include "en/dk/picture_packs.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include "en/dk/bnd4.hpp"
#include "en/dk/material.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/texture.hpp"

namespace en::dk {
namespace {

constexpr bool digits(std::string_view s) noexcept {
  return std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
}

// The folders of a path, in small letters and without its last part.
std::vector<std::string> folders(std::string_view path) {
  std::vector<std::string> out;
  for (std::size_t end = path.find_first_of("/\\"); end != path.npos; end = path.find_first_of("/\\")) {
    std::string one(path.substr(0, end));
    for (char& c : one) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    if (!one.empty()) out.push_back(std::move(one));
    path.remove_prefix(end + 1);
  }
  return out;
}

// "aet012_345_a": the pack of an asset's pictures, by the two numbers its name begins with.
std::optional<std::string> asset_path(std::string_view name) {
  if (name.size() < 10 || !name.starts_with("aet") || !digits(name.substr(3, 3)) || name[6] != '_' ||
      !digits(name.substr(7, 3))) {
    return std::nullopt;
  }
  std::string out = "/asset/aet/";
  out += name.substr(0, 6);
  out += '/';
  out += name.substr(0, 10);
  return out + ".tpf.dcx";
}

// "xx_y_1234_a": the binder of a piece of clothing, by the nine letters its pictures' names begin with.
std::optional<std::string> garment_path(std::string_view name) {
  const auto letter = [](char c) { return c >= 'a' && c <= 'z'; };
  if (name.size() < 9 || !letter(name[0]) || !letter(name[1]) || name[2] != '_' || !letter(name[3]) || name[4] != '_' ||
      !digits(name.substr(5, 4))) {
    return std::nullopt;
  }
  std::string out = "/parts/";
  out += name.substr(0, 9);
  return out + ".partsbnd.dcx";
}

constexpr std::string_view kSharedParts = "/parts/common_body.tpf.dcx";

}  // namespace

PictureAim aim_of(std::string_view path) {
  PictureAim out;
  out.name = bare_name(path);
  const auto all = folders(path);
  for (std::size_t i = 0; i < all.size(); ++i) {
    if (all[i] == "chr" && i + 1 < all.size()) {
      if (const auto number = character_number(all[i + 1])) {
        out.home = PictureHome::Character, out.character = *number;
        return out;
      }
    }
    if (all[i] == "parts") return out.home = PictureHome::Parts, out;
    if (all[i] == "asset") return out.home = PictureHome::Asset, out;
    if (all[i] == "map") return out.home = PictureHome::Map, out;
  }
  // Without folders that say so, the name itself may begin with a character's number.
  if (out.name.size() > 5 && out.name[5] == '_') {
    if (const auto number = character_number(std::string_view(out.name).substr(0, 5))) {
      out.home = PictureHome::Character, out.character = *number;
    }
  }
  return out;
}

proto::Expected<PicturePacks::Found, Fault> PicturePacks::find(const PictureAim& aim) {
  std::vector<std::pair<PackPlace, std::string>> places{{PackPlace::Model, ""},
                                                        {PackPlace::OwnHigh, character_images_path(character_, 0)},
                                                        {PackPlace::OwnLow, character_images_path(character_, 1)}};
  if (aim.home == PictureHome::Character && aim.character != character_) {
    places.emplace_back(PackPlace::OtherHigh, character_images_path(aim.character, 0));
    places.emplace_back(PackPlace::OtherLow, character_images_path(aim.character, 1));
  }
  if (aim.home == PictureHome::Parts) places.emplace_back(PackPlace::Parts, kSharedParts);
  if (auto garment = garment_path(aim.name)) places.emplace_back(PackPlace::Garment, std::move(*garment));
  if (auto asset = asset_path(aim.name)) places.emplace_back(PackPlace::Asset, std::move(*asset));
  Fault why{FaultKind::NotFound, 0, 0, places.size()};
  for (const auto& [place, path] : places) {
    const Pack& p = pack(path);
    if (const auto it = p.images.find(aim.name); it != p.images.end()) return Found{place, it->second};
    if (p.why && p.why->kind != FaultKind::NotFound && why.kind == FaultKind::NotFound) why = *p.why;
  }
  return proto::Unexpected{why};
}

const PicturePacks::Pack& PicturePacks::pack(const std::string& path) {
  if (const auto it = packs_.find(path); it != packs_.end()) return it->second;
  Pack& out = packs_[path];
  if (path.empty()) {
    out.why = opened(binder_, out);
    return out;
  }
  if (bytes_ > kMostBytes) {
    out.why = Fault{FaultKind::TooLarge, 0, bytes_, kMostBytes};
    return out;
  }
  auto bytes = files_->read(path);
  if (!bytes) {
    out.why = bytes.error();
    return out;
  }
  bytes_ += bytes->size();
  out.bytes.push_back(std::move(*bytes));
  out.why = opened(out.bytes.back(), out);
  return out;
}

// A pack of textures, or a binder with such packs among its files.
std::optional<Fault> PicturePacks::opened(std::span<const std::byte> bytes, Pack& out) {
  const auto textures = [&](std::span<const std::byte> pack) -> std::optional<Fault> {
    const auto list = open_textures(pack);
    if (!list) return list.error();
    for (const Texture& t : *list) out.images.try_emplace(bare_name(t.name), t.file);
    return std::nullopt;
  };
  if (looks_like_textures(bytes)) return textures(bytes);
  const auto binder = open_binder(bytes);
  if (!binder) return binder.error();
  for (const Binder::File& f : binder->files()) {
    std::span<const std::byte> inner = f.bytes;
    if (f.packed) {
      if (bytes_ > kMostBytes) return Fault{FaultKind::TooLarge, 0, bytes_, kMostBytes};
      auto plain = files_->opened({inner.begin(), inner.end()});
      if (!plain) return plain.error();
      bytes_ += plain->size();
      out.bytes.push_back(std::move(*plain));
      inner = out.bytes.back();
    }
    if (!looks_like_textures(inner)) continue;
    if (const auto why = textures(inner)) return why;
  }
  return std::nullopt;
}

}  // namespace en::dk
