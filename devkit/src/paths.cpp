#include "en/dk/paths.hpp"

#include <algorithm>
#include <cstddef>

namespace en::dk {
namespace {

constexpr bool digit(char c) noexcept { return c >= '0' && c <= '9'; }

void two(std::string& out, std::uint8_t n) {
  out.push_back(static_cast<char>('0' + n / 10 % 10));
  out.push_back(static_cast<char>('0' + n % 10));
}

std::string name(MapId map) {
  std::string out = "m";
  two(out, map.area);
  for (const std::uint8_t n : {map.column, map.row, map.last}) {
    out.push_back('_');
    two(out, n);
  }
  return out;
}

std::string_view without_folders(std::string_view file) noexcept {
  const std::size_t folder = file.find_last_of("/\\");
  return folder == std::string_view::npos ? file : file.substr(folder + 1);
}

// A name read from its front, piece by piece.
struct Walk {
  std::string_view rest;

  bool take(std::string_view lower) noexcept {
    if (rest.size() < lower.size()) return false;
    for (std::size_t i = 0; i < lower.size(); ++i) {
      const char c = rest[i];
      if ((c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c) != lower[i]) return false;
    }
    rest.remove_prefix(lower.size());
    return true;
  }
  bool digits(std::size_t count, std::uint8_t& out) noexcept {
    if (rest.size() < count || !std::all_of(rest.begin(), rest.begin() + static_cast<std::ptrdiff_t>(count), digit)) {
      return false;
    }
    out = 0;
    for (std::size_t i = 0; i < count; ++i) out = static_cast<std::uint8_t>(out * 10 + (rest[i] - '0'));
    rest.remove_prefix(count);
    return true;
  }
  bool hexadecimal(std::uint32_t& out) noexcept {
    if (rest.size() < 8) return false;
    out = 0;
    for (std::size_t i = 0; i < 8; ++i) {
      const char c = rest[i];
      const int v = digit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
      if (v < 0) return false;
      out = out << 4 | static_cast<std::uint32_t>(v);
    }
    rest.remove_prefix(8);
    return true;
  }
};

}  // namespace

std::string placement_path(MapId map) { return "/map/mapstudio/" + name(map) + ".msb.dcx"; }

std::optional<std::uint16_t> character_number(std::string_view model) noexcept {
  if (model.size() != 5 || (model[0] != 'c' && model[0] != 'C')) return std::nullopt;
  std::uint16_t out = 0;
  for (const char c : model.substr(1)) {
    if (!digit(c)) return std::nullopt;
    out = static_cast<std::uint16_t>(out * 10 + (c - '0'));
  }
  return out;
}

std::optional<std::string> piece_path(MapId map, std::string_view model) {
  if (model.size() < 5 || model.size() > 11 || (model[0] != 'm' && model[0] != 'M') ||
      !std::all_of(model.begin() + 1, model.end(), digit)) {
    return std::nullopt;
  }
  const std::string own = name(map);
  std::string out = "/map/" + own.substr(0, 3) + "/";
  out += own + "/" + own + "_";
  out += model.substr(1);
  out += ".mapbnd.dcx";
  return out;
}

std::string script_path(MapId map) { return "/event/" + name(map) + ".emevd.dcx"; }

std::string talks_path(MapId map) { return "/script/talk/" + name(map) + ".talkesdbnd.dcx"; }

std::optional<std::uint32_t> talk_number(std::string_view name) noexcept {
  if (const auto folder = name.find_last_of("/\\"); folder != name.npos) name.remove_prefix(folder + 1);
  if (name.size() != 14 || (name[0] != 't' && name[0] != 'T') || name.substr(10) != ".esd") return std::nullopt;
  std::uint32_t out = 0;
  for (const char c : name.substr(1, 9)) {
    if (!digit(c)) return std::nullopt;
    out = out * 10 + static_cast<std::uint32_t>(c - '0');
  }
  return out;
}

std::string area_image_path(MapId map) { return "/other/mapinfotex/" + name(map) + ".mapinfotexbnd.dcx"; }

std::string icons_path(std::uint8_t place, bool bytes) {
  constexpr std::string_view kFolders[kPackPlaces] = {"hi/", "", "low/"};
  std::string out = "/menu/";
  out += kFolders[place % kPackPlaces];
  return out + (bytes ? "00_solo.tpfbdt" : "00_solo.tpfbhd");
}

namespace {
std::string character(std::uint16_t number) {
  std::string out = "/chr/c";
  two(out, static_cast<std::uint8_t>(number / 100 % 100));
  two(out, static_cast<std::uint8_t>(number % 100));
  return out;
}
}  // namespace

std::string character_model_path(std::uint16_t number) { return character(number) + ".chrbnd.dcx"; }

std::string character_movements_path(std::uint16_t number, std::uint8_t place) {
  constexpr std::string_view kFine[] = {"hi", "md", "lo"};
  std::string out = character(number);
  if (place > 0 && place < kSplitMovements) {
    out += "_div";
    two(out, static_cast<std::uint8_t>(place - 1));
  } else if (place >= kSplitMovements) {
    const unsigned by = (place - kSplitMovements) % (kMovementPlaces - kSplitMovements);
    out += by < 3 ? "_a00_" : by < 6 ? "_a000_" : "_a";
    if (by < 6) {
      out += kFine[by % 3];
    } else {
      out.push_back(static_cast<char>('0' + (by - 6) % 10));
      out += by < 16 ? "x" : "xx";
    }
  }
  return out + ".anibnd.dcx";
}

namespace {
// So many digits at the front of a name, `least` to `most` of them.
std::optional<std::uint32_t> digits(std::string_view& rest, std::size_t least, std::size_t most) noexcept {
  std::uint32_t out = 0;
  std::size_t n = 0;
  for (; n < rest.size() && digit(rest[n]); ++n) {
    if (n == most) return std::nullopt;
    out = out * 10 + static_cast<std::uint32_t>(rest[n] - '0');
  }
  if (n < least) return std::nullopt;
  rest.remove_prefix(n);
  return out;
}
}  // namespace

std::optional<std::uint32_t> movement_number(std::string_view file) noexcept {
  Walk w{without_folders(file)};
  if (!w.take("a")) return std::nullopt;
  const auto set = digits(w.rest, 2, 3);
  if (!set || !w.take("_")) return std::nullopt;
  const auto own = digits(w.rest, 4, 6);
  if (!own || !w.take(".hkx") || !w.rest.empty()) return std::nullopt;
  return *set * 1'000'000 + *own;
}

std::optional<std::uint32_t> movement_table_set(std::string_view file) noexcept {
  Walk w{without_folders(file)};
  const bool whole = w.take("c");
  if (!whole && !w.take("a")) return std::nullopt;
  const auto set = digits(w.rest, whole ? 4 : 2, whole ? 4 : 3);
  if (!set || !w.take(".tae") || !w.rest.empty()) return std::nullopt;
  return whole ? 0 : *set;
}

std::string character_images_path(std::uint16_t number, std::uint8_t place) {
  constexpr std::string_view kEndings[kPackPlaces] = {"_h", "_l", ""};
  std::string out = character(number);
  out += kEndings[place % kPackPlaces];
  return out + ".texbnd.dcx";
}

std::optional<std::uint32_t> icon_number(std::string_view file) noexcept {
  Walk w{without_folders(file)};
  if (!w.take("menu_knowledge_")) return std::nullopt;
  const std::string_view number = w.rest.substr(0, w.rest.find('.'));
  if (number.empty() || number.size() > 9 || !std::all_of(number.begin(), number.end(), digit)) return std::nullopt;
  std::uint32_t out = 0;
  for (const char c : number) out = out * 10 + static_cast<std::uint32_t>(c - '0');
  return out;
}

namespace {
constexpr std::string_view kVoices[kVoiceFolders] = {"/enus/", "/sd/enus/", "/", "/sd/"};

std::string digits_of(std::uint32_t n, std::size_t least) {
  const std::string own = std::to_string(n);
  return std::string(own.size() < least ? least - own.size() : 0, '0') + own;
}
}  // namespace

std::string voice_bank_path(std::uint16_t number, std::uint8_t folder) {
  std::string out(kVoices[folder % kVoiceFolders]);
  out += number == kMainVoiceBank ? "vcmain" : "vc" + digits_of(number, 3);
  return out + ".bnk";
}

std::string recording_path(std::uint32_t number, std::uint8_t place) {
  const std::string own = std::to_string(number);
  std::string out(kVoices[place % kVoiceFolders]);
  out += "wem/";
  if (place < kVoiceFolders) out += own.substr(0, 2) + "/";
  return out + own + ".wem";
}

std::string voice_event_name(std::uint32_t voice) { return std::string(kVoiceEvent) + digits_of(voice, 9); }

std::string text_path(std::string_view language, TextBinder binder, TextLayer layer) {
  std::string out = "/msg/";
  out += language;
  out += binder == TextBinder::Items ? "/item" : "/menu";
  out += layer == TextLayer::Base ? "" : layer == TextLayer::First ? "_dlc01" : "_dlc02";
  return out + ".msgbnd.dcx";
}

std::optional<TileName> tile_name(std::string_view file) noexcept {
  Walk w{without_folders(file)};
  TileName out;
  if (!w.take("menu_maptile_m") || !w.digits(2, out.sheet) || !w.take("_l") || !w.digits(1, out.level) ||
      !w.take("_") || !w.digits(2, out.column) || !w.take("_") || !w.digits(2, out.row) || !w.take("_") ||
      !w.hexadecimal(out.variant) || (!w.rest.empty() && w.rest[0] != '.')) {
    return std::nullopt;
  }
  return out;
}

std::optional<std::uint8_t> mask_sheet(std::string_view file) noexcept {
  Walk w{without_folders(file)};
  std::uint8_t sheet = 0;
  if (!w.take("menu_maptile_m") || !w.digits(2, sheet) || !w.take(".mtmsk") || !w.rest.empty()) return std::nullopt;
  return sheet;
}

std::optional<PieceNumber> piece_number(std::string_view model) noexcept {
  if ((model.size() != 7 && model.size() != 9) || (model[0] != 'm' && model[0] != 'M')) return std::nullopt;
  Walk w{model.substr(1)};
  PieceNumber out;
  std::uint8_t before = 0;  // the tile's place in its square, on the larger squares (WHY§90)
  if ((model.size() == 9 && !w.digits(2, before)) || !w.digits(2, out.column) || !w.digits(2, out.row) ||
      !w.digits(2, out.piece)) {
    return std::nullopt;
  }
  return out;
}

}  // namespace en::dk
