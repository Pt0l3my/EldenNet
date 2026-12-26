// Tools › Devkit's words (devkit.hpp).
#include "en/overlay/devkit.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <map>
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

// ---- EldenNet's own texts.

json own_row(const DevkitOwnWords& o) {
  constexpr std::string_view kLabel = "EldenNet's own texts";
  if (!o.known) return row(kLabel, "wait", "Not compared yet.");
  if (o.why != DevkitFault::None) return row(kLabel, "fail", fault_words(o.why));
  if (o.lines == 0 && o.names == 0) {
    return row(kLabel, "pass", "None of them has six words on end that a text of your game has too.");
  }
  const std::size_t all = std::size_t{o.lines} + o.names;
  const std::string see = all <= o.places.size() ? " See Same words."
                                                 : " Same words lists the first " + std::to_string(o.places.size()) +
                                                       " of " + std::to_string(all) + ".";
  if (o.lines == 0) {
    return row(kLabel, "pass", "Nothing but " + (o.names == 1 ? "1 long name" : std::to_string(o.names) + " long names") +
                                   " of the game's stands in them." + see);
  }
  return row(kLabel, "warn", (o.lines == 1 ? "1 place has" : std::to_string(o.lines) + " places have") +
                                 " six words on end, or more, that a text of your game has too." + see);
}

std::string_view kind_words(DevkitOwnWords::Kind k) noexcept {
  switch (k) {
    case DevkitOwnWords::Kind::Part: return "Part of a text";
    case DevkitOwnWords::Kind::Whole: return "A whole text";
    case DevkitOwnWords::Kind::Name: return "A name";
  }
  return "";
}

json column(std::string_view id, std::string_view label) { return json{{"id", id}, {"label", label}}; }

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

// ---- Game models.

bool has_shape(const DevkitModels::Piece& p) noexcept { return p.why == DevkitFault::None && p.triangles != 0; }

// How a piece is drawn, or all of them.
std::string_view drawn_words(std::span<const DevkitModels::Piece> pieces) {
  const auto shapes = std::ranges::count_if(pieces, has_shape);
  const auto coloured = std::ranges::count_if(pieces, [](const auto& p) { return has_shape(p) && p.coloured; });
  if (shapes == 0) return "Not drawn";
  if (coloured == 0) return "As grey clay";
  return coloured == shapes ? "In its colours" : "Partly as grey clay";
}

std::string piece_words(const DevkitModels::Shown& s) {
  if (!s.ask.piece) return "the whole model";
  return "piece " + std::to_string(*s.ask.piece + 1) + " of " + std::to_string(s.pieces.size() + s.more);
}

std::string model_words(const DevkitModels& m) {
  const DevkitModels::Shown& s = *m.shown;
  const std::string number = std::to_string(s.ask.number);
  if (s.why == DevkitFault::TooLarge) return "The model under number " + number + " is too large for the viewer.";
  if (s.why != DevkitFault::None) {
    return "Number " + number + " could not be read. " + std::string(fault_words(s.why));
  }
  if (!s.has) return "Your game has no character's model under number " + number + ".";
  const std::string what = "Number " + number + ", " + piece_words(s);
  const auto is_broken = [](const DevkitModels::Piece& p) { return p.why != DevkitFault::None; };
  const auto broken = std::count_if(s.pieces.begin(), s.pieces.end(), is_broken);
  if (devkit_model(m) == nullptr) {
    DevkitFault why = DevkitFault::None;
    if (s.ask.piece) {
      if (*s.ask.piece < s.pieces.size()) why = s.pieces[*s.ask.piece].why;
    } else if (broken != 0) {
      why = std::find_if(s.pieces.begin(), s.pieces.end(), is_broken)->why;
    }
    return what + (why == DevkitFault::None ? ": there is no shape in it."
                                            : ": it could not be read. " + std::string(fault_words(why)));
  }
  if (m.failed != 0) {
    return what + ": " + (m.failed == 1 ? "a part" : std::to_string(m.failed) + " parts") +
           " of the picture could not be drawn. " + std::string(fault_words(m.last));
  }
  if (!s.ask.piece && broken != 0) {
    return what + ", without " + (broken == 1 ? "a piece" : std::to_string(broken) + " pieces") +
           " that could not be read.";
  }
  return what + ".";
}

std::string models_words(const DevkitModels& m) {
  if (!m.known) return "Reading the list of your game's models.";
  if (m.why != DevkitFault::None) return "Your game's models could not be read. " + std::string(fault_words(m.why));
  if (m.count == 0) return "The devkit found no character's model in your copy of the game.";
  if (m.reading) return "Looking up number " + std::to_string(m.reading->number) + ".";
  if (m.shown) return model_words(m);
  return "Your game has " + std::to_string(m.count) +
         (m.count == 1 ? " character with a model." : " characters with a model.") +
         " Choose somebody under By name, type a number, or press Next to see the first.";
}

std::string metres(std::uint32_t millimetres) {
  char text[32];
  std::snprintf(text, sizeof text, "%.2f m", static_cast<double>(millimetres) / 1000.0);
  return text;
}

std::string turned_words(std::uint32_t turn) {
  if (turn == 0) return "As the file has it";
  if (2 * turn == kDevkitTurns) return "Half round";
  const bool right = 2 * turn < kDevkitTurns;
  return std::to_string((right ? turn : kDevkitTurns - turn) * kDevkitDegrees) + " degrees to the " +
         (right ? "right" : "left");
}

std::string seen_words(std::int32_t tilt) {
  if (tilt == 0) return "The height of its middle";
  const bool above = tilt > 0;
  const std::int32_t steps = above ? tilt : -tilt;
  if (steps == kDevkitTilts) return above ? "Straight above" : "Straight below";
  return std::to_string(steps * static_cast<std::int32_t>(kDevkitDegrees)) + " degrees " + (above ? "above" : "below");
}

// The ways to turn a model, as the page lists them: each a button's row, and what it makes of a view.
struct Way {
  std::string_view id, words, by;
};
constexpr std::array<Way, 6> kWays = {{{"turn/left", "To the left", "15 degrees"},
                                       {"turn/right", "To the right", "15 degrees"},
                                       {"turn/half", "Half round", "180 degrees"},
                                       {"turn/higher", "Seen from higher up", "15 degrees"},
                                       {"turn/lower", "Seen from lower down", "15 degrees"},
                                       {"turn/first", "Back to how it stood first", "As the file has it"}}};
constexpr std::string_view kWhole = "piece/all", kPiece = "piece/", kPerson = "person/";

// The view after one of them; none for a height there isn't.
std::optional<DevkitModelAsk> turned(DevkitModelAsk ask, std::string_view way) noexcept {
  if (way == "turn/left") ask.turn = (ask.turn + kDevkitTurns - 1) % kDevkitTurns;
  if (way == "turn/right") ask.turn = (ask.turn + 1) % kDevkitTurns;
  if (way == "turn/half") ask.turn = (ask.turn + kDevkitTurns / 2) % kDevkitTurns;
  if (way == "turn/higher") ++ask.tilt;
  if (way == "turn/lower") --ask.tilt;
  if (way == "turn/first") ask.turn = 0, ask.tilt = 0;
  if (ask.tilt > kDevkitTilts || ask.tilt < -kDevkitTilts) return std::nullopt;
  return ask;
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
  json checks = json::array(), items = json::array(), rows = json::array();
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
    checks.push_back(own_row(f.own));
    for (const DevkitOwnWords::Place& p : f.own.places) {
      rows.push_back(json{{"id", std::to_string(rows.size())},
                          {"file", p.file},
                          {"line", std::to_string(p.line)},
                          {"word", std::to_string(p.word)},
                          {"words", std::to_string(p.words)},
                          {"texts", std::to_string(p.texts)},
                          {"kind", kind_words(p.kind)}});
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
  out["columns"] = json::array({column("file", "EldenNet's file"), column("line", "Line"), column("word", "From word"),
                                column("words", "Words on end"), column("texts", "In texts of the game"),
                                column("kind", "They are")});
  out["rows"] = std::move(rows);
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
  out["items"] = std::move(items);
  out["columns"] = json::array({column("picture", "Picture"), column("name", "Name in the game"), column("size", "Size"),
                                column("format", "Format")});
  out["rows"] = std::move(rows);
  return out;
}

const DevkitModelAsk* devkit_model(const DevkitModels& m) noexcept {
  if (!m.shown || m.shown->why != DevkitFault::None || !m.shown->has) return nullptr;
  const DevkitModels::Shown& s = *m.shown;
  if (s.ask.piece ? *s.ask.piece < s.pieces.size() && has_shape(s.pieces[*s.ask.piece]) : s.triangles != 0) return &s.ask;
  return nullptr;
}

std::optional<std::int32_t> devkit_model_of(std::uint32_t row) noexcept {
  constexpr std::uint32_t kNobodySeen = 1000;  // 10000000 and its like
  const std::uint32_t model = row / 10'000;
  if (row >= 100'000'000 || model == 0 || model == kNobodySeen) return std::nullopt;
  return static_cast<std::int32_t>(model);
}

std::vector<std::int32_t> devkit_models_of(std::span<const DevkitBody> bodies) {
  constexpr std::uint32_t kSharedBody = 100'000'000;  // from here on
  std::vector<std::int32_t> out;
  for (const DevkitBody& b : bodies) {
    if (b.row >= kSharedBody) return {};
    if (const auto model = devkit_model_of(b.row); model && b.first) out.push_back(*model);
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

json devkit_models_body(const DevkitFacts& f, bool agreed, const CharacterFacts* people) {
  std::string sentence = standing(f, agreed, "Open my game again");
  json out{{"agreed", agreed}, {"sentence", sentence.empty() ? models_words(f.models) : std::move(sentence)}};
  json items = json::array(), ways = json::array(), named = json::array(), pieces = json::array();
  const auto& shown = f.models.shown;
  std::string whose;  // of EldenNet's people, who has the model shown
  if (agreed && f.state == State::Open && people != nullptr) {
    std::map<std::int32_t, int> have;  // how many of them have it
    for (const ProfileRow& r : people->rows) {
      for (const std::int32_t n : r.models) ++have[n];
    }
    for (const ProfileRow& r : people->rows) {
      for (const std::int32_t n : r.models) {
        if (have[n] != 1) continue;
        named.push_back(json{{"id", std::string(kPerson) + std::to_string(n) + "/" + r.key},
                             {"name", r.name}, {"number", std::to_string(n)}});
        if (shown && shown->ask.number == n) whose = r.name;
      }
    }
  }
  if (agreed && f.state == State::Open && shown &&
      (shown->why == DevkitFault::None || shown->before || shown->after)) {  // the way on from one that can't be read
    if (!whose.empty()) items.push_back(item("Whose it is", whose));
    if (shown->has && shown->why == DevkitFault::None) {
      items.push_back(item("Size of the whole", metres(shown->size[0]) + " across, " + metres(shown->size[1]) +
                                                    " high, " + metres(shown->size[2]) + " from front to back"));
      items.push_back(item("Triangles", std::to_string(shown->triangles)));
      items.push_back(item("Pieces", std::to_string(shown->pieces.size() + shown->more)));
    }
    if (devkit_model(f.models) != nullptr) {
      items.push_back(item("Turned", turned_words(shown->ask.turn)));
      items.push_back(item("Seen from", seen_words(shown->ask.tilt)));
      for (const Way& w : kWays) ways.push_back(json{{"id", w.id}, {"way", w.words}, {"by", w.by}});
    }
    const auto beside = [](const std::optional<std::int32_t>& n) { return n ? std::to_string(*n) : "None"; };
    items.push_back(item("Number before", beside(shown->before)));
    items.push_back(item("Number after", beside(shown->after)));
    if (shown->more != 0) items.push_back(item("Not in the list", std::to_string(shown->more) + " more pieces"));
    if (shown->pieces.size() > 1) {
      pieces.push_back(json{{"id", kWhole}, {"piece", "The whole model"}, {"triangles", std::to_string(shown->triangles)},
                            {"drawn", drawn_words(shown->pieces)}});
    }
    for (std::size_t i = 0; i < shown->pieces.size(); ++i) {
      const DevkitModels::Piece& p = shown->pieces[i];
      pieces.push_back(json{{"id", std::string(kPiece) + std::to_string(i)},
                            {"piece", std::to_string(i + 1)},
                            {"triangles", p.why == DevkitFault::None ? std::to_string(p.triangles) : "Could not be read"},
                            {"drawn", drawn_words({&p, 1})}});
    }
  }
  out["items"] = std::move(items);
  out["ways"] = json{{"columns", json::array({column("way", "Turn it"), column("by", "By")})}, {"rows", std::move(ways)}};
  out["people"] = json{{"columns", json::array({column("name", "Name"), column("number", "Number")})},
                       {"rows", std::move(named)}};
  out["pieces"] = json{{"columns", json::array({column("piece", "Piece"), column("triangles", "Triangles"),
                                                     column("drawn", "Drawn")})},
                       {"rows", std::move(pieces)}};
  return out;
}

std::uint32_t devkit_shows(const DevkitFacts& f, DevkitSheet sheet) noexcept {
  if (sheet == DevkitSheet::Model) {
    return f.state == State::Open && devkit_model(f.models) != nullptr ? f.models.views : 0;
  }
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
      sheet == DevkitSheet::Picture || sheet == DevkitSheet::Model
          ? std::span<const std::uint32_t>(kDevkitPicturePlaces)
          : kDevkitPlaces;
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

DevkitModelAsked devkit_model_ask(std::string_view command, const json& args, const DevkitModels& models,
                                  const std::optional<DevkitModelAsk>& waiting) {
  const auto& shown = models.shown;
  // What the player will see next: another number keeps the side it is seen from.
  const DevkitModelAsk from = waiting          ? *waiting
                              : models.reading ? *models.reading
                              : shown          ? shown->ask
                                               : DevkitModelAsk{};
  const auto number = [&](std::int32_t n) { return DevkitModelAsk{n, std::nullopt, from.turn, from.tilt}; };
  if (command == kDevkitModel && args.is_object() && args.contains("id")) {
    const std::string_view id = word_in(args, "id");
    if (std::any_of(kWays.begin(), kWays.end(), [&](const Way& w) { return w.id == id; })) {
      if (devkit_model(models) == nullptr) return {std::nullopt, "not_now", "There is no model to turn."};
      const auto ask = turned(from, id);
      if (!ask) {
        return {std::nullopt, "not_now",
                from.tilt > 0 ? "It is seen from straight above already." : "It is seen from straight below already."};
      }
      return {ask, {}, {}};
    }
    if (id.starts_with(kPerson)) {  // "person/2010/persona.blaidd"
      const std::string_view rest = id.substr(kPerson.size());
      const auto of = whole_number(rest.substr(0, rest.find('/')));
      if (!of || *of < 0) return {std::nullopt, "invalid_value", "That name is not in the list any more."};
      return {number(*of), {}, {}};
    }
    // A piece is of the model shown: not of one that is on its way.
    const std::int32_t piece = id.starts_with(kPiece) ? whole_number(id.substr(kPiece.size())).value_or(-1) : -1;
    const bool known = shown && shown->ask.number == from.number &&
                       (id == kWhole || (piece >= 0 && static_cast<std::size_t>(piece) < shown->pieces.size()));
    if (!known) return {std::nullopt, "invalid_value", "That piece is not in the list any more."};
    DevkitModelAsk ask = from;
    ask.piece = piece >= 0 ? std::optional(static_cast<std::uint32_t>(piece)) : std::nullopt;
    return {ask, {}, {}};
  }
  if (command == kDevkitModel) {
    const auto typed = whole_number(word_in(args, "number"));
    if (!typed || *typed < 0) return {std::nullopt, "invalid_value", "Type a whole number, such as 1000."};
    return {number(*typed), {}, {}};
  }
  const bool before = command == kDevkitModelBefore;
  if (!shown) {
    if (before || !models.first) return {std::nullopt, "not_now", "Type a number below first."};
    return {number(*models.first), {}, {}};
  }
  const auto& next = before ? shown->before : shown->after;  // also beside one that could not be read
  if (!next) {
    if (shown->why != DevkitFault::None) {
      return {std::nullopt, "not_now", "That number could not be read: type another."};
    }
    return {std::nullopt, "not_now", before ? "Your game has no model before it." : "Your game has no model after it."};
  }
  return {number(*next), {}, {}};
}

}  // namespace en::overlay
