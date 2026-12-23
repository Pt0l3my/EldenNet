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
// The pages say kinds of files and what to do, never a file's name or a path. Every word a player reads here is a draft
// for the owner's review.
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace en::overlay {

inline constexpr std::string_view kDevkitTopic = "devkit";  // members agreed, sentence, checks, items
inline constexpr std::string_view kDevkitAgree = "devkit.agree";  // {"on": bool}: sensitive (D221)
inline constexpr std::string_view kDevkitCheck = "devkit.check";  // sensitive

inline constexpr std::string_view kDevkitTexts = "devkit.texts";  // members agreed, sentence, items, columns, rows, parts
inline constexpr std::string_view kDevkitTable = "devkit.table";    // {"id": a row's}: its first text; sensitive
inline constexpr std::string_view kDevkitText = "devkit.text";      // {"number": "1000"}, in the table shown; sensitive
inline constexpr std::string_view kDevkitBefore = "devkit.before";  // sensitive
inline constexpr std::string_view kDevkitAfter = "devkit.after";    // sensitive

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
  std::optional<std::array<std::uint32_t, 4>> version;  // of the game's executable
  std::uint32_t archives = 0, usable = 0;
  DevkitFault oodle = DevkitFault::None;
  bool lowered = false;  // it could give up its right to write
  // The self-test.
  bool checking = false;
  bool checked = false;  // `parts` and `millis` are an answer's
  std::array<DevkitFault, kDevkitParts> parts{};
  std::uint32_t millis = 0;
  DevkitTexts texts;
};

// The topics' bodies; `agreed` is the space's.
[[nodiscard]] nlohmann::json devkit_body(const DevkitFacts& f, bool agreed);
[[nodiscard]] nlohmann::json devkit_texts_body(const DevkitFacts& f, bool agreed);

// What a command of Game texts asks for, or why not, in words for the player.
struct DevkitAsked {
  std::optional<DevkitAsk> ask;
  std::string_view error;  // "invalid_value" or "not_now"
  std::string_view words;
};
[[nodiscard]] DevkitAsked devkit_ask(std::string_view command, const nlohmann::json& args, const DevkitTexts& texts);

}  // namespace en::overlay
