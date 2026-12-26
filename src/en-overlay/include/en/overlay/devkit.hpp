#pragma once
// Tools › Devkit (O75, O78, O79; proposal 0013 §13, proposal 0014 §7): the devkit's tools in the browser while the game
// is closed, the install's self-test first. Pure data in, JSON out: the DLL fills the facts from the reader's process
// (en-shell's devkit.hpp), which en-overlay never sees.
//
// - The page is off game's alone (off_game.toml), in the browser, on this PC, while Developer views are on.
// - **Nothing is read before the player has agreed to Safe use**, which the page has in full (proposal 0002 §2.4):
//   devkit.agree, a switch at the page's top, which holds until the dashboard closes. The DLL starts the reader once
//   it is agreed to and a tool is open, and ends it when the last one is closed or the agreement is taken back.
// - devkit.check looks at the files again; it is also what starts the reader anew after it stopped, which nothing does
//   by itself.
//
// Tools › Game texts, the first viewer (O78): one text of the game's at a time, by its table and its number, and the next
// one with a text before or after it. It is shown and goes nowhere else: no log, no file, no copy.
//
// Tools › Game map, the second: the game's own three maps, on GraceUI's map block (its D298). A view asks for the tiles
// it shows, each is read then, and none is drawn before the reader has the game open. A map's revision is a number that
// only goes up: a new one each time the maps are there, and one more when they no longer are, so that GraceUI and the
// open views let their tiles go.
//
// Tools › Game pictures, the third: one picture at a time, an item's icon, by its number, and the next one before or
// after it. It lies on a map of its own, a square of 4,096 pixels, at the size that just fits it; the map's revision goes
// up with each picture shown. A picture's name in its pack is the game's own word: it stands on the page alone.
//
// Tools › Game models, the fourth and last: the shape of one character at a time, by its number, on a map like that one.
// The reader draws it in the game's own colours, or a piece whose colours aren't found as grey clay, and hands over a
// picture's tiles, never a shape. It is looked at from one of 24 sides and 13 heights, whole or by the piece, and each such
// view is a revision of its own.
//
// The pages say kinds of files and what to do, never a file's name or a path. Every word a player reads here is a draft
// for the owner's review.
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/overlay/characters.hpp"

namespace en::overlay {

inline constexpr std::string_view kDevkitTopic = "devkit";  // members agreed, sentence, checks, items
inline constexpr std::string_view kDevkitAgree = "devkit.agree";  // {"on": bool}: sensitive (D221)
inline constexpr std::string_view kDevkitCheck = "devkit.check";  // sensitive

inline constexpr std::string_view kDevkitTexts = "devkit.texts";  // members agreed, sentence, items, columns, rows, parts
// {"id": a row's}: the table's first text; or {"number": "1000"}, in the table shown; sensitive. One command for the
// two, as the pictures' is: GraceUI took 16 sensitive ones at most from a space (24 since 0.2.171, 32 since 0.2.184).
inline constexpr std::string_view kDevkitText = "devkit.text";
inline constexpr std::string_view kDevkitBefore = "devkit.before";  // sensitive
inline constexpr std::string_view kDevkitAfter = "devkit.after";    // sensitive

inline constexpr std::string_view kDevkitMap = "devkit.map";  // members agreed, sentence, items
enum class DevkitSheet : std::uint8_t { Base, Under, Expansion, Picture, Model };
// Each map's id in the page data, and its revision's topic, whose body is {"rev"}: the game's own maps, then the squares
// that Game pictures shows its picture on, and Game models its model.
inline constexpr std::array<std::string_view, 5> kDevkitSheets = {
    "devkit.map.base", "devkit.map.under", "devkit.map.expansion", "devkit.picture", "devkit.model"};
inline constexpr std::size_t kDevkitMaps = 3;
// The columns, and the rows, of each level of a map, the finest first: as the page data has them.
inline constexpr std::array<std::uint32_t, 3> kDevkitPlaces = {41, 31, 9};
inline constexpr std::array<std::uint32_t, 5> kDevkitPicturePlaces = {16, 8, 4, 2, 1};  // each half the one before; both squares'

inline constexpr std::string_view kDevkitPictures = "devkit.pictures";  // members agreed, sentence, items, columns, rows
// {"number": "100"}; or {"id": a row's}, of the pack shown; sensitive.
inline constexpr std::string_view kDevkitPicture = "devkit.picture";
inline constexpr std::string_view kDevkitPictureBefore = "devkit.picture.before";  // sensitive
inline constexpr std::string_view kDevkitPictureAfter = "devkit.picture.after";    // the first, if none is shown; sensitive

// members agreed, sentence, items, ways, people and pieces, each of the three with columns and rows
inline constexpr std::string_view kDevkitModels = "devkit.models";
// {"number": "1000"}; or {"id": a row's}, a person's model, a piece of the model shown, or a way to turn it: one command
// for the four, as GraceUI takes 24 sensitive ones at most from a space; sensitive.
inline constexpr std::string_view kDevkitModel = "devkit.model";
inline constexpr std::string_view kDevkitModelBefore = "devkit.model.before";  // sensitive
inline constexpr std::string_view kDevkitModelAfter = "devkit.model.after";    // the first, if none is shown; sensitive
// A model is seen from steps of 15 degrees round it, and from as many above and below its middle.
inline constexpr std::uint32_t kDevkitTurns = 24;
inline constexpr std::int32_t kDevkitTilts = 6;  // to straight above, and to straight below
inline constexpr std::uint32_t kDevkitDegrees = 15;

// How the reading of one kind of file went: the reader's own words (0013 §7), as the page tells them apart.
enum class DevkitFault : std::uint8_t {
  None, NotFound, Busy, Io, Malformed, Damaged, TooLarge, Unsupported, NoKey, NoOodle, Stopped, Failed
};

// What the tools need, a file of each kind tried, in the order of the reader's answer.
enum class DevkitPart : std::uint8_t { Masks, Tiles, Tile, Items, Menus, Placement, Model };
inline constexpr std::size_t kDevkitParts = 7;

enum class DevkitBinder : std::uint8_t { Items, Menus };  // the game's two files of texts
inline constexpr std::size_t kDevkitBinders = 2;
inline constexpr std::size_t kDevkitTextShown = 16 * 1024;  // the most of a text that is shown, in bytes

// A text the player asked for; without a number, the table's first.
struct DevkitAsk {
  DevkitBinder binder = DevkitBinder::Items;
  std::int32_t table = 0;
  std::optional<std::int32_t> number;
  friend bool operator==(const DevkitAsk&, const DevkitAsk&) = default;
};

struct DevkitTexts {
  struct Binder {
    bool known = false;  // its tables below, or `why` there are none
    DevkitFault why = DevkitFault::None;
  };
  struct Table {
    DevkitBinder binder = DevkitBinder::Items;
    std::int32_t table = 0;
    std::uint32_t numbers = 0, texts = 0;
  };
  struct Shown {  // the last answer
    enum class Has : std::uint8_t { NoNumber, NoText, Text };
    DevkitAsk ask;  // without a number: the table holds no text at all
    DevkitFault why = DevkitFault::None;
    Has has = Has::NoNumber;
    std::optional<std::int32_t> before, after;  // the nearest numbers with a text
    std::string text;
  };
  std::array<Binder, kDevkitBinders> binders{};
  std::vector<Table> tables;  // the items' first
  bool listing = false;       // a list of tables is asked for
  bool reading = false;       // a text is asked for
  std::optional<Shown> shown;
};

struct DevkitMap {
  bool known = false;    // `places`, or `why` there are none
  bool reading = false;  // they are asked for
  DevkitFault why = DevkitFault::None;
  std::array<std::uint32_t, kDevkitMaps> places{};  // of the finest level that have a tile; 0: no such map
  std::uint32_t failed = 0;                         // tiles that could not be read
  DevkitFault last = DevkitFault::None;             // why the last of them could not
};

struct DevkitPictureAsk {
  std::int32_t number = 0;   // never below 0
  std::uint32_t image = 0;   // its turn in the pack
  friend bool operator==(const DevkitPictureAsk&, const DevkitPictureAsk&) = default;
};

struct DevkitPictures {
  struct Image {
    std::string name;    // the pack's own for it
    std::string format;  // a word of the reader's, such as BC7
    std::uint32_t width = 0, height = 0;
    std::uint32_t levels = 0;  // sizes the reader answers for, each half the one before
    std::uint32_t stored = 0;  // of them, those in the file
    bool shows = true;         // whether the reader can unpack its form
  };
  struct Shown {  // the last answer
    DevkitPictureAsk ask;
    DevkitFault why = DevkitFault::None;
    bool has = false;  // the game has the number
    std::optional<std::int32_t> before, after;  // the nearest numbers it has
    bool low = false;                           // the high quality is missing, and this is the low one
    std::vector<Image> images;
    std::uint32_t more = 0;  // images of the pack left out of the list
  };
  bool known = false;    // `count` and `first`, or `why` there are none
  bool listing = false;  // they are asked for
  DevkitFault why = DevkitFault::None;
  std::uint32_t count = 0;  // of the numbers with a picture
  std::optional<std::int32_t> first;
  bool reading = false;  // a pack is asked for
  std::optional<Shown> shown;
  std::uint32_t turn = 0;  // goes up with every picture shown, over all openings of the game
  std::uint32_t failed = 0;  // tiles of the picture shown that could not be read
  DevkitFault last = DevkitFault::None;
};
// The picture shown, when there is one that can be drawn.
[[nodiscard]] const DevkitPictures::Image* devkit_picture(const DevkitPictures& p) noexcept;

struct DevkitModelAsk {
  std::int32_t number = 0;             // never below 0
  std::optional<std::uint32_t> piece;  // its turn in the list; none for the whole model
  std::uint32_t turn = 0;              // below kDevkitTurns; each step brings what is nearest further to the right
  std::int32_t tilt = 0;               // -kDevkitTilts to kDevkitTilts, from below to above
  friend bool operator==(const DevkitModelAsk&, const DevkitModelAsk&) = default;
};

struct DevkitModels {
  struct Piece {
    DevkitFault why = DevkitFault::None;
    std::uint32_t corners = 0, triangles = 0;
    bool coloured = false;  // drawn in the game's own colours, and not as clay
  };
  struct Shown {  // the last answer
    DevkitModelAsk ask;
    DevkitFault why = DevkitFault::None;
    bool has = false;                           // the game has a model under the number
    std::optional<std::int32_t> before, after;  // the nearest numbers it has
    std::array<std::uint32_t, 3> size{};        // across, up and from front to back, in millimetres
    std::uint32_t triangles = 0;                // of all its pieces
    std::vector<Piece> pieces;
    std::uint32_t more = 0;  // pieces left out of the list
  };
  bool known = false;    // `count` and `first`, or `why` there are none
  bool listing = false;  // they are asked for
  DevkitFault why = DevkitFault::None;
  std::uint32_t count = 0;  // of the numbers with a model
  std::optional<std::int32_t> first;
  std::optional<DevkitModelAsk> reading;  // what the reader is asked for
  std::optional<Shown> shown;
  std::uint32_t views = 0;   // goes up with every view shown, over all openings of the game
  std::uint32_t failed = 0;  // tiles of the view shown that could not be drawn
  DevkitFault last = DevkitFault::None;
};
// What the view shown is of, when there is something to draw.
[[nodiscard]] const DevkitModelAsk* devkit_model(const DevkitModels& m) noexcept;

struct DevkitTile {  // by its column and row from the top left
  DevkitSheet sheet = DevkitSheet::Base;
  std::uint8_t level = 0, column = 0, row = 0;
  friend bool operator==(const DevkitTile&, const DevkitTile&) = default;
};
struct DevkitTileAsked {
  std::uint64_t reply = 0;  // GraceUI's handle for the answer
  DevkitTile tile;
  friend bool operator==(const DevkitTileAsked&, const DevkitTileAsked&) = default;
};
struct DevkitTileDrawn {
  std::uint64_t reply = 0;
  std::vector<std::uint8_t> pixels;  // 256 by 256 of red, green, blue and alpha, the top row first; empty: nothing there
};

// EldenNet's own shipped texts against the English texts of the player's game: where six words on end or more of ours
// are the game's too (WHY§1912). Never a word, and never which text of the game.
struct DevkitOwnWords {
  enum class Kind : std::uint8_t { Part, Whole, Name };  // of a text of the game's; all of one; all of one that reads as a name
  struct Place {
    std::string file;  // of ours, below the content's folder
    std::uint32_t line = 0, word = 0, words = 0, texts = 0;  // where it begins, how many on end, in how many of the game's
    Kind kind = Kind::Part;
  };
  bool comparing = false, known = false;  // known: `why`, or what follows, is an answer's
  DevkitFault why = DevkitFault::None;
  std::uint32_t files = 0, words = 0, texts = 0;  // of ours; and how many texts of the game's
  std::uint32_t lines = 0, names = 0;             // places that are no name, and those that are
  std::vector<Place> places;                      // the names last; there may be more than are listed
};

struct DevkitFacts {
  enum class State : std::uint8_t { Closed, Opening, Open, Stopped };
  enum class Why : std::uint8_t {  // of Stopped
    None,
    NoProgram,  // eldennet-devkit.exe is not there
    NoStart,    // Windows did not start it
    NoGame,     // it could not open the game: `game` says why
    Release,    // it is another release's than this EldenNet
    Broken,     // its answer broke a rule
    NoAnswer,   // none in time
    Ended,      // it ended by itself
  };
  State state = State::Closed;
  Why why = Why::None;
  DevkitFault game = DevkitFault::None;
  // Once it is open.
  std::uint32_t opened = 0;  // which opening of the game this is, from 1 on
  std::optional<std::array<std::uint32_t, 4>> version;  // of the game's executable
  std::uint32_t archives = 0, usable = 0;
  DevkitFault oodle = DevkitFault::None;
  bool lowered = false;  // it could give up its right to write
  // The self-test.
  bool checking = false;
  bool checked = false;  // `parts` and `millis` are an answer's
  std::array<DevkitFault, kDevkitParts> parts{};
  std::uint32_t millis = 0;
  DevkitOwnWords own;  // compared after it
  DevkitTexts texts;
  DevkitMap map;
  DevkitPictures pictures;
  DevkitModels models;
};

// The topics' bodies; `agreed` is the space's.
[[nodiscard]] nlohmann::json devkit_body(const DevkitFacts& f, bool agreed);
[[nodiscard]] nlohmann::json devkit_texts_body(const DevkitFacts& f, bool agreed);
[[nodiscard]] nlohmann::json devkit_map_body(const DevkitFacts& f, bool agreed);
[[nodiscard]] nlohmann::json devkit_pictures_body(const DevkitFacts& f, bool agreed);
// `people` are EldenNet's own, for the list by name; null: none are loaded. A model that two of them share stands
// beside neither: one person may go by two names, and the number would tell.
[[nodiscard]] nlohmann::json devkit_models_body(const DevkitFacts& f, bool agreed,
                                                const CharacterFacts* people = nullptr);

// The model of a character's row of parameters, where the row's number tells it: below 100 million its first digits do,
// without the last four (y1.169; 224 rows of the player's game bore it out and none went against it but four of bodies
// that nobody sees). The rows above stand on the shared human body, which tells nobody apart: none.
[[nodiscard]] std::optional<std::int32_t> devkit_model_of(std::uint32_t row) noexcept;

// One body of a character's, by its row of parameters.
struct DevkitBody {
  std::uint32_t row = 0;
  bool first = false;  // sure to be theirs, and from their beginning on: no stage brings it
};
// The models that a character's name may stand beside, each once and in order (PAGES SP1, SP5). None for one who has
// the shared human body too, at any time: then the other body is what they turn out to be or become, and the list would
// tell it before the game does. The files don't always say which of the two comes first, so both ways are left out.
[[nodiscard]] std::vector<std::int32_t> devkit_models_of(std::span<const DevkitBody> bodies);

// Whose tiles a map has now: a number for the opening of the game, or for the picture or the view shown; 0: it has none.
[[nodiscard]] std::uint32_t devkit_shows(const DevkitFacts& f, DevkitSheet sheet) noexcept;
// The tile a view asks for, from the event's frame; none when it isn't one of these maps'.
[[nodiscard]] std::optional<DevkitTile> devkit_tile(const nlohmann::json& frame);

// What a command of Game texts asks for, or why not, in words for the player.
struct DevkitAsked {
  std::optional<DevkitAsk> ask;
  std::string_view error;  // "invalid_value" or "not_now"
  std::string_view words;
};
[[nodiscard]] DevkitAsked devkit_ask(std::string_view command, const nlohmann::json& args, const DevkitTexts& texts);
// The same of Game pictures.
struct DevkitPictureAsked {
  std::optional<DevkitPictureAsk> ask;
  std::string_view error;
  std::string_view words;
};
[[nodiscard]] DevkitPictureAsked devkit_picture_ask(std::string_view command, const nlohmann::json& args,
                                                    const DevkitPictures& pictures);
// And of Game models. `waiting` is what the last command asked for and the reader hasn't been told of yet: a turn goes on
// from there, so that no press is lost.
struct DevkitModelAsked {
  std::optional<DevkitModelAsk> ask;
  std::string_view error;
  std::string_view words;
};
[[nodiscard]] DevkitModelAsked devkit_model_ask(std::string_view command, const nlohmann::json& args,
                                                const DevkitModels& models,
                                                const std::optional<DevkitModelAsk>& waiting);

}  // namespace en::overlay
