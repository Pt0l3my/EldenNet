#pragma once
// Where the map's files and the text lie in the game's archives, made from a map's own numbers: a few patterns, and no
// list of paths (0013 §12.1; each found its files on the owner's PC, §12.3).
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace en::dk {

// A map's four numbers. In the open world (area 60 and 61) the second and the third are a square's column and row, and
// the last says how large the square is: 0 for 256 m, 1 for 512 m, 2 for 1,024 m; 99 holds the far view.
struct MapId {
  std::uint8_t area = 0, column = 0, row = 0, last = 0;  // each two digits
  friend constexpr bool operator==(const MapId&, const MapId&) = default;
};

[[nodiscard]] std::string placement_path(MapId map);
// A character's number, out of the name a placement file gives its model: "c" and four digits.
[[nodiscard]] std::optional<std::uint16_t> character_number(std::string_view model) noexcept;
// The binder of one model of a map, by the name its placement file gives it: "m" and 4 to 10 digits. None for any other
// name: a model of another kind lies elsewhere.
[[nodiscard]] std::optional<std::string> piece_path(MapId map, std::string_view model);
[[nodiscard]] std::string area_image_path(MapId map);  // the binder of an open-world square's area images

// A map's event script, and the two that belong to no map (ER08 §4.1; 0013 §12.3).
[[nodiscard]] std::string script_path(MapId map);
inline constexpr std::string_view kCommonScriptPath = "/event/common.emevd.dcx";
inline constexpr std::string_view kSharedScriptPath = "/event/common_func.emevd.dcx";

// The binder with the talk scripts of a map, and the number of a talk by its script's name in there, "t123456789.esd" with
// folders before it or none (ER08 §4.1: a lead that en/dk/talk.hpp's file bears out).
[[nodiscard]] std::string talks_path(MapId map);
[[nodiscard]] std::optional<std::uint32_t> talk_number(std::string_view name) noexcept;

inline constexpr std::string_view kTileMasksPath = "/menu/71_maptile.mtmskbnd.dcx";
inline constexpr std::string_view kTilesPath = "/menu/71_maptile.tpfbhd";  // the binder in two: its list, and its bytes
inline constexpr std::string_view kTileBytesPath = "/menu/71_maptile.tpfbdt";

// Images that a tool is to show (0013 §18.1): the icons in one binder in two, and each character's pack by its number.
// Three places each, all of them leads, and the count of what lies there bears them out or not (§18.5).
inline constexpr std::uint8_t kPackPlaces = 3;
[[nodiscard]] std::string icons_path(std::uint8_t place, bool bytes);  // the binder's list, or its bytes
[[nodiscard]] std::string character_images_path(std::uint16_t number, std::uint8_t place);
// The binder with a character's model, likewise a lead (0013 §19.4).
[[nodiscard]] std::string character_model_path(std::uint16_t number);
// The binders with a character's movements (0013 §26): one that every character may have, a hundred for one that is split,
// and those that the human body's are split into by their sets. All of them leads: which are there bears them out.
inline constexpr std::uint8_t kSplitMovements = 101;  // the places from here on are by sets
inline constexpr std::uint8_t kMovementPlaces = kSplitMovements + 6 + 20;
[[nodiscard]] std::string character_movements_path(std::uint16_t number, std::uint8_t place);
// "a012_003456.hkx", with any folders before it and either case: set and number in one, 12003456. And a table's set, by
// "a012.tae", or 0 by a name of the character's own, "c0123.tae". Leads likewise.
[[nodiscard]] std::optional<std::uint32_t> movement_number(std::string_view file) noexcept;
[[nodiscard]] std::optional<std::uint32_t> movement_table_set(std::string_view file) noexcept;
// "MENU_Knowledge_00010.tpf.dcx", with any folders before it and either case: an icon's number, a lead likewise.
[[nodiscard]] std::optional<std::uint32_t> icon_number(std::string_view file) noexcept;

// What people say, as sound (0013 §21.2; ER03 §4): a bank by its number of three digits, or the one that is always there,
// and a recording that lies in a file of its own, by its number. Four folders each, all of them leads; past these the
// recording's places are the same without the folder that is made of its number's first two digits.
inline constexpr std::uint8_t kVoiceFolders = 4;
inline constexpr std::uint16_t kVoiceBanks = 1001;  // 0 to 999, and
inline constexpr std::uint16_t kMainVoiceBank = 1000;
[[nodiscard]] std::string voice_bank_path(std::uint16_t number, std::uint8_t folder);
[[nodiscard]] std::string recording_path(std::uint32_t number, std::uint8_t place);  // below twice kVoiceFolders
// The name of the event that plays the voice of a row of the talk sheet: this, and the number with nine digits at least.
inline constexpr std::string_view kVoiceEvent = "Play_v";
[[nodiscard]] std::string voice_event_name(std::uint32_t voice);

enum class TextBinder : std::uint8_t { Items, Menus };  // names and descriptions; talk, menus and events
enum class TextLayer : std::uint8_t { Base, First, Second };  // each expansion's binder stands beside the base game's
// `language` is the game's own five letters for one, "engus" for English.
[[nodiscard]] std::string text_path(std::string_view language, TextBinder binder, TextLayer layer);

// A map tile's numbers, out of its file's name.
struct TileName {
  std::uint8_t sheet = 0, level = 0, column = 0, row = 0;
  std::uint32_t variant = 0;  // the pieces drawn in, one bit each
  friend constexpr bool operator==(const TileName&, const TileName&) = default;
};
// The name may have folders before it and endings after it; upper and lower case are the same.
[[nodiscard]] std::optional<TileName> tile_name(std::string_view file) noexcept;
// The sheet a mask file is for, out of its name.
[[nodiscard]] std::optional<std::uint8_t> mask_sheet(std::string_view file) noexcept;

// The small tile a ground piece of the open world stands in, out of its model's name: the last six digits are the
// tile's column, its row and the piece's own number (WHY§90). None for a name of another form.
struct PieceNumber {
  std::uint8_t column = 0, row = 0, piece = 0;
};
[[nodiscard]] std::optional<PieceNumber> piece_number(std::string_view model) noexcept;

}  // namespace en::dk
