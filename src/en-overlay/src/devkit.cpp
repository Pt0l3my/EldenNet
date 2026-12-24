// Tools › Devkit's words (devkit.hpp).
#include "en/overlay/devkit.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <span>
#include <string>
#include <utility>

namespace en::overlay {
namespace {

using nlohmann::json;
using State = DevkitFacts::State;
using Why = DevkitFacts::Why;

// What went wrong with a kind of file, and what the player can do about it.
std::string_view fault_words(DevkitFault f) noexcept {
  switch (f) {
    case DevkitFault::None: return "";
    case DevkitFault::NotFound: return "Not found in your copy of the game.";
    case DevkitFault::Busy: return "Another program is using the file. Close it, then check again.";
    case DevkitFault::Io: return "Windows could not read the file.";
    case DevkitFault::Damaged: return "Damaged. Have Steam verify the game's files, then check again.";
    case DevkitFault::Malformed:
    case DevkitFault::TooLarge:
    case DevkitFault::Unsupported: return "In a form this EldenNet does not know. A newer one may.";
    case DevkitFault::NoKey: return "Its archive could not be opened.";
    case DevkitFault::NoOodle: return "It needs the game's own unpacker, which was not found in the game's folder.";
    case DevkitFault::Stopped:
    case DevkitFault::Failed: return "The devkit failed on it.";
  }
  return "";
}

std::string_view part_words(DevkitPart p) noexcept {
  switch (p) {
    case DevkitPart::Masks: return "How the map grows as you explore";
    case DevkitPart::Tiles: return "The list of map pictures";
    case DevkitPart::Tile: return "A map picture";
    case DevkitPart::Items: return "Item texts";
    case DevkitPart::Menus: return "Menu texts and spoken lines";
    case DevkitPart::Placement: return "Who and what stands on a map";
    case DevkitPart::Model: return "A model";
  }
  return "";
}

json row(std::string_view label, std::string_view state, std::string_view detail) {
  return json{{"label", label}, {"state", state}, {"detail", detail}};
}
std::string_view word_of(bool passed) noexcept { return passed ? "pass" : "fail"; }

json item(std::string_view label, std::string value) { return json{{"label", label}, {"value", std::move(value)}}; }

std::string count_of(std::uint32_t have, std::uint32_t all) {
  return have == all ? "All " + std::to_string(all) + " opened." :
                       std::to_string(have) + " of " + std::to_string(all) + " opened.";
}

bool whole(const DevkitFacts& f) noexcept {
  return f.usable == f.archives && f.oodle == DevkitFault::None &&
         std::all_of(f.parts.begin(), f.parts.end(), [](DevkitFault p) { return p == DevkitFault::None; });
}

// `button` is the page's own that opens the game again.
std::string stopped_words(const DevkitFacts& f, std::string_view button) {
  switch (f.why) {
    case Why::NoProgram:
      return "The devkit's own program, eldennet-devkit.exe, is not beside eldennet.dll. Unpack EldenNet again.";
    case Why::NoStart:
      return "Windows did not start eldennet-devkit.exe, the devkit's own program. Your security software may have "
             "stopped it.";
    case Why::NoGame:
      return f.game == DevkitFault::NotFound || f.game == DevkitFault::None
                 ? "The devkit found no copy of Elden Ring where the launcher starts it."
                 : "The devkit could not open your game. " + std::string(fault_words(f.game));
    case Why::Release: return "eldennet-devkit.exe is of another release than this EldenNet. Unpack EldenNet again.";
    case Why::NoAnswer:
      return "The devkit did not answer in time, and was stopped. Press " + std::string(button) + " to start it again.";
    case Why::None:
    case Why::Broken:
    case Why::Ended: break;
  }
  return "The devkit has stopped. Press " + std::string(button) + " to start it again.";
}

// How the reader stands, for both pages; empty once the game is open.
std::string standing(const DevkitFacts& f, bool agreed, std::string_view button) {
  if (!agreed) return "Nothing has been read. Read Safe use below; to go on, turn on I agree to Safe use at the top.";
  switch (f.state) {
    case State::Closed:
    case State::Opening: return "Opening your game's files.";
    case State::Stopped: return stopped_words(f, button);
    case State::Open: break;
  }
  return {};
}

std::string checked_words(const DevkitFacts& f) {
  if (f.checking || !f.checked) return "Checking your game's files.";
  return whole(f) ? "The devkit can read your copy of the game."
                  : "The devkit can read only a part of your copy of the game: see What it can read.";
}

// ---- Game texts.

std::string_view binder_words(DevkitBinder b) noexcept {
  return b == DevkitBinder::Items ? "item texts" : "menu texts and spoken lines";
}
std::string_view binder_word(DevkitBinder b) noexcept { return b == DevkitBinder::Items ? "items" : "menus"; }

std::string row_id(const DevkitTexts::Table& t) {
  return std::string(binder_word(t.binder)) + "/" + std::to_string(t.table);
}

std::string table_words(std::string_view table, const DevkitAsk& a) {
  return std::string(table) + " " + std::to_string(a.table) + " of the " + std::string(binder_words(a.binder));
}

std::string shown_words(const DevkitTexts::Shown& s) {
  using Has = DevkitTexts::Shown::Has;
  if (s.why != DevkitFault::None) return "The text could not be read. " + std::string(fault_words(s.why));
  if (!s.ask.number) return table_words("Table", s.ask) + " holds no text.";
  const std::string number = std::to_string(*s.ask.number);
  switch (s.has) {
    case Has::NoNumber: return table_words("Table", s.ask) + " has no number " + number + ".";
    case Has::NoText: return table_words("Table", s.ask) + " has the number " + number + ", without a text.";
    case Has::Text: break;
  }
  return "Number " + number + " in " + table_words("table", s.ask) + (s.text.empty() ? ": its text is empty." : ".");
}

std::string texts_words(const DevkitTexts& t) {
  if (std::none_of(t.binders.begin(), t.binders.end(), [](const auto& b) { return b.known; })) {
    return "Reading the list of your game's texts.";
  }
  if (std::all_of(t.binders.begin(), t.binders.end(), [](const auto& b) { return b.why != DevkitFault::None; })) {
    return "Your game's texts could not be read. " + std::string(fault_words(t.binders.front().why));
  }
  if (t.shown) return shown_words(*t.shown);
  return t.reading ? "Looking it up." : "Open a table below to see its first text.";
}

// The text as it stands, its line breaks kept, up to what is shown of one.
json text_part(const DevkitTexts::Shown& s) {
  std::size_t n = std::min(s.text.size(), kDevkitTextShown);
  while (n < s.text.size() && n > 0 && (static_cast<unsigned char>(s.text[n]) & 0xC0) == 0x80) --n;  // whole letters
  json fields = json::array({json{{"label", "As your game has it"}, {"value", s.text.substr(0, n)}, {"code", true}}});
  if (n < s.text.size()) fields.push_back(json{{"label", "Left out"}, {"value", "The rest: it is very long."}});
  return json{{"id", "text"},
              {"label", "The text"},
              {"optional", false},
              {"included", true},
              {"fields", std::move(fields)}};
}

// ---- Game map.

constexpr std::array<std::string_view, kDevkitMaps> kSheetWords = {"Above ground", "Below ground",
                                                                            "The expansion"};

std::string map_words(const DevkitMap& m) {
  if (!m.known) return "Reading the list of your game's map pictures.";
  if (m.why != DevkitFault::None) return "Your game's map could not be read. " + std::string(fault_words(m.why));
  if (std::all_of(m.places.begin(), m.places.end(), [](std::uint32_t n) { return n == 0; })) {
    return "The devkit found no map picture in your copy of the game.";
  }
  if (m.failed != 0) {
    return (m.failed == 1 ? "A piece" : std::to_string(m.failed) + " pieces") + " of the map could not be read. " +
           std::string(fault_words(m.last));
  }
  return "The map as your copy of the game has it, with every map fragment found.";
}

// ---- Game pictures.

std::string picture_words(const DevkitPictures& p) {
  const DevkitPictures::Shown& s = *p.shown;
  const std::string number = std::to_string(s.ask.number);
  if (s.why == DevkitFault::TooLarge) return "The pictures under number " + number + " are too large for the viewer.";
  if (s.why != DevkitFault::None) {
    return "Number " + number + " could not be read. " + std::string(fault_words(s.why));
  }
  if (!s.has) return "Your game has no picture under number " + number + ".";
  const DevkitPictures::Image* const image = devkit_picture(p);
  if (image == nullptr) {
    return s.images.empty() ? "Your game has number " + number + ", with no picture in it."
                            : "Number " + number + ": this picture is of a form that the viewer can't show.";
  }
  if (p.failed != 0) {
    return "Number " + number + ": " + (p.failed == 1 ? "a piece" : std::to_string(p.failed) + " pieces") +
           " of the picture could not be read. " + std::string(fault_words(p.last));
  }
  return "Number " + number + (s.images.size() == 1 && s.more == 0
                                   ? "."
                                   : ", picture " + std::to_string(s.ask.image + 1) + " of " +
                                         std::to_string(s.images.size() + s.more) + ".");
}

std::string pictures_words(const DevkitPictures& p) {
  if (!p.known) return "Reading the list of your game's pictures.";
  if (p.why != DevkitFault::None) return "Your game's pictures could not be read. " + std::string(fault_words(p.why));
  if (p.count == 0) return "The devkit found no item icon in your copy of the game.";
  if (p.shown) return picture_words(p);
  if (p.reading) return "Looking it up.";
  return "Your game has " + std::to_string(p.count) + (p.count == 1 ? " item icon." : " item icons.") +
         " Type a number, or press Next to see the first.";
}

std::string size_words(const DevkitPictures::Image& image) {
  if (image.width == 0 || image.height == 0) return "Not known";
  return std::to_string(image.width) + " by " + std::to_string(image.height) + " pixels";
}

std::optional<std::int32_t> whole_number(std::string_view typed) noexcept {
  std::int32_t number = 0;
  const auto [end, error] = std::from_chars(typed.data(), typed.data() + typed.size(), number);
  if (typed.empty() || error != std::errc() || end != typed.data() + typed.size()) return std::nullopt;
  return number;
}

// A word of a command's arguments, or of an event's frame; empty when it isn't there or is no word.
std::string_view word_in(const json& of, const char* key) {
  if (!of.is_object()) return {};
  const auto v = of.find(key);
  return v != of.end() && v->is_string() ? std::string_view(v->get_ref<const std::string&>()) : std::string_view();
}

}  // namespace

json devkit_body(const DevkitFacts& f, bool agreed) {
  std::string sentence = standing(f, agreed, "Check my game");
  json out{{"agreed", agreed}, {"sentence", sentence.empty() ? checked_words(f) : std::move(sentence)}};
  json checks = json::array(), items = json::array();
  if (agreed && f.state == State::Open) {
    checks.push_back(row("The game's archives", word_of(f.usable == f.archives), count_of(f.usable, f.archives)));
    checks.push_back(row("The game's own unpacker", word_of(f.oodle == DevkitFault::None),
                         f.oodle == DevkitFault::None      ? "Found in the game's folder."
                         : f.oodle == DevkitFault::NoOodle ? "Not found in the game's folder."
                                                           : fault_words(f.oodle)));
    for (std::size_t i = 0; i < kDevkitParts; ++i) {
      const DevkitFault p = f.parts[i];
      checks.push_back(row(part_words(static_cast<DevkitPart>(i)),
                           f.checked ? word_of(p == DevkitFault::None) : std::string_view("wait"),
                           !f.checked                ? "Not read yet."
                           : p == DevkitFault::None ? "Read."
                                                     : fault_words(p)));
    }
    if (f.version) {
      const auto& v = *f.version;
      items.push_back(item("Elden Ring", std::to_string(v[0]) + "." + std::to_string(v[1]) + "." +
                                             std::to_string(v[2]) + "." + std::to_string(v[3])));
    }
    if (f.checked) {
      char text[32];
      std::snprintf(text, sizeof text, "%.1f s", static_cast<double>(f.millis) / 1000.0);
      items.push_back(item("Checked in", text));
    }
    items.push_back(item("Can the devkit change a file?",
                         f.lowered ? "No: it gave up the right to before it read anything."
                                   : "It changes none, but Windows did not let it give up the right to."));
  }
  out["checks"] = std::move(checks);
  out["items"] = std::move(items);
  return out;
}

json devkit_texts_body(const DevkitFacts& f, bool agreed) {
  std::string sentence = standing(f, agreed, "Open my game again");
  json out{{"agreed", agreed}, {"sentence", sentence.empty() ? texts_words(f.texts) : std::move(sentence)}};
  json items = json::array(), rows = json::array(), parts = json::array();
  if (agreed && f.state == State::Open) {
    for (std::size_t i = 0; i < kDevkitBinders; ++i) {  // one of the two files that could not be read
      const DevkitFault why = f.texts.binders[i].why;
      if (why == DevkitFault::None) continue;
      items.push_back(item(i == 0 ? "Item texts" : "Menu texts and spoken lines", std::string(fault_words(why))));
    }
    const auto& shown = f.texts.shown;
    if (shown && shown->why == DevkitFault::None && shown->ask.number) {
      const auto beside = [](const std::optional<std::int32_t>& n) { return n ? std::to_string(*n) : "None"; };
      items.push_back(item("Text before", beside(shown->before)));
      items.push_back(item("Text after", beside(shown->after)));
      if (shown->has == DevkitTexts::Shown::Has::Text && !shown->text.empty()) parts.push_back(text_part(*shown));
    }
    for (const DevkitTexts::Table& t : f.texts.tables) {
      rows.push_back(json{{"id", row_id(t)},
                          {"kind", t.binder == DevkitBinder::Items ? "Items" : "Menus and spoken lines"},
                          {"table", std::to_string(t.table)},
                          {"numbers", std::to_string(t.numbers)},
                          {"texts", std::to_string(t.texts)}});
    }
  }
  const auto column = [](std::string_view id, std::string_view label) { return json{{"id", id}, {"label", label}}; };
  out["items"] = std::move(items);
  out["columns"] = json::array({column("table", "Table"), column("kind", "Texts of"), column("numbers", "Numbers"),
                                column("texts", "With a text")});
  out["rows"] = std::move(rows);
  out["parts"] = std::move(parts);
  return out;
}

json devkit_map_body(const DevkitFacts& f, bool agreed) {
  std::string sentence = standing(f, agreed, "Open my game again");
  json out{{"agreed", agreed}, {"sentence", sentence.empty() ? map_words(f.map) : std::move(sentence)}};
  json items = json::array();
  if (agreed && f.state == State::Open && f.map.known && f.map.why == DevkitFault::None) {
    for (std::size_t i = 0; i < kSheetWords.size(); ++i) {
      const std::uint32_t n = f.map.places[i];
      items.push_back(item(kSheetWords[i], n == 0 ? "Not in your copy of the game."
                                                  : std::to_string(n) + (n == 1 ? " picture" : " pictures") +
                                                        " at the finest size."));
    }
  }
  out["items"] = std::move(items);
  return out;
}

const DevkitPictures::Image* devkit_picture(const DevkitPictures& p) noexcept {
  if (!p.shown || p.shown->why != DevkitFault::None || !p.shown->has) return nullptr;
  const auto& images = p.shown->images;
  if (p.shown->ask.image >= images.size()) return nullptr;
  const DevkitPictures::Image& image = images[p.shown->ask.image];
  return image.shows ? &image : nullptr;
}

json devkit_pictures_body(const DevkitFacts& f, bool agreed) {
  std::string sentence = standing(f, agreed, "Open my game again");
  json out{{"agreed", agreed}, {"sentence", sentence.empty() ? pictures_words(f.pictures) : std::move(sentence)}};
  json items = json::array(), rows = json::array();
  const auto& shown = f.pictures.shown;
  if (agreed && f.state == State::Open && shown &&
      (shown->why == DevkitFault::None || shown->before || shown->after)) {  // the way on from one that can't be read
    if (shown->ask.image < shown->images.size()) {
      const DevkitPictures::Image& image = shown->images[shown->ask.image];
      items.push_back(item("Size", size_words(image)));
      items.push_back(item("Format", image.format));
      items.push_back(item("Mip levels in the file", std::to_string(image.stored)));
      items.push_back(item("Quality", shown->low ? "Low: your game has no high one." : "High"));
    }
    const auto beside = [](const std::optional<std::int32_t>& n) { return n ? std::to_string(*n) : "None"; };
    items.push_back(item("Number before", beside(shown->before)));
    items.push_back(item("Number after", beside(shown->after)));
    if (shown->more != 0) items.push_back(item("Not in the list", std::to_string(shown->more) + " more pictures"));
    for (std::size_t i = 0; i < shown->images.size(); ++i) {
      const DevkitPictures::Image& image = shown->images[i];
      rows.push_back(json{{"id", std::to_string(i)},
                          {"picture", std::to_string(i + 1)},
                          {"name", image.name},
                          {"size", size_words(image)},
                          {"format", image.format}});
    }
  }
  const auto column = [](std::string_view id, std::string_view label) { return json{{"id", id}, {"label", label}}; };
  out["items"] = std::move(items);
  out["columns"] = json::array({column("picture", "Picture"), column("name", "Name in the game"), column("size", "Size"),
                                column("format", "Format")});
  out["rows"] = std::move(rows);
  return out;
}

std::uint32_t devkit_shows(const DevkitFacts& f, DevkitSheet sheet) noexcept {
  if (sheet == DevkitSheet::Picture) {
    return f.state == State::Open && devkit_picture(f.pictures) != nullptr ? f.pictures.turn : 0;
  }
  const bool there = f.state == State::Open && f.map.known && f.map.why == DevkitFault::None &&
                     f.map.places[static_cast<std::size_t>(sheet)] != 0;
  return there ? f.opened : 0;
}

std::optional<DevkitTile> devkit_tile(const json& frame) {
  if (!frame.is_object()) return std::nullopt;
  const auto below = [&](const char* key, std::size_t bound) -> std::optional<std::uint8_t> {
    const auto v = frame.find(key);
    if (v == frame.end() || !v->is_number_unsigned() || v->get<std::uint64_t>() >= bound) return std::nullopt;
    return static_cast<std::uint8_t>(v->get<std::uint64_t>());
  };
  const auto found = std::find(kDevkitSheets.begin(), kDevkitSheets.end(), word_in(frame, "map"));
  if (found == kDevkitSheets.end() || word_in(frame, "kind") != "image") return std::nullopt;
  const auto sheet = static_cast<DevkitSheet>(found - kDevkitSheets.begin());
  const std::span<const std::uint32_t> places =
      sheet == DevkitSheet::Picture ? std::span<const std::uint32_t>(kDevkitPicturePlaces) : kDevkitPlaces;
  const auto level = below("level", places.size());
  if (!level) return std::nullopt;
  const auto column = below("x", places[*level]), row = below("y", places[*level]);
  if (!column || !row) return std::nullopt;
  return DevkitTile{sheet, *level, *column, *row};
}

DevkitAsked devkit_ask(std::string_view command, const json& args, const DevkitTexts& texts) {
  if (command == kDevkitText && args.is_object() && args.contains("id")) {
    const std::string_view id = word_in(args, "id");
    for (const DevkitTexts::Table& t : texts.tables) {
      if (row_id(t) == id) return {DevkitAsk{t.binder, t.table, std::nullopt}, {}, {}};
    }
    return {std::nullopt, "invalid_value", "That table is not in the list any more."};
  }
  if (!texts.shown) return {std::nullopt, "not_now", "Open a table below first."};
  DevkitAsk ask = texts.shown->ask;
  if (command == kDevkitText) {
    ask.number = whole_number(word_in(args, "number"));
    if (!ask.number) return {std::nullopt, "invalid_value", "Type a whole number, such as 1000."};
    return {ask, {}, {}};
  }
  if (texts.shown->why != DevkitFault::None) {
    return {std::nullopt, "not_now", "That text could not be read: type a number, or open a table."};
  }
  const bool before = command == kDevkitBefore;
  const auto& next = before ? texts.shown->before : texts.shown->after;
  if (!next) {
    return {std::nullopt, "not_now", before ? "This table has no text before it." : "This table has no text after it."};
  }
  ask.number = *next;
  return {ask, {}, {}};
}

DevkitPictureAsked devkit_picture_ask(std::string_view command, const json& args, const DevkitPictures& pictures) {
  const auto& shown = pictures.shown;
  if (command == kDevkitPicture && args.is_object() && args.contains("id")) {
    const auto image = whole_number(word_in(args, "id"));
    if (!shown || !image || *image < 0 || static_cast<std::size_t>(*image) >= shown->images.size()) {
      return {std::nullopt, "invalid_value", "That picture is not in the list any more."};
    }
    return {DevkitPictureAsk{shown->ask.number, static_cast<std::uint32_t>(*image)}, {}, {}};
  }
  if (command == kDevkitPicture) {
    const auto number = whole_number(word_in(args, "number"));
    if (!number || *number < 0) return {std::nullopt, "invalid_value", "Type a whole number, such as 100."};
    return {DevkitPictureAsk{*number, 0}, {}, {}};
  }
  const bool before = command == kDevkitPictureBefore;
  if (!shown) {
    if (before || !pictures.first) return {std::nullopt, "not_now", "Type a number below first."};
    return {DevkitPictureAsk{*pictures.first, 0}, {}, {}};
  }
  const auto& next = before ? shown->before : shown->after;  // also beside one that could not be read
  if (!next) {
    if (shown->why != DevkitFault::None) {
      return {std::nullopt, "not_now", "That number could not be read: type another."};
    }
    return {std::nullopt, "not_now", before ? "Your game has no picture before it." : "Your game has no picture after it."};
  }
  return {DevkitPictureAsk{*next, 0}, {}, {}};
}

}  // namespace en::overlay
