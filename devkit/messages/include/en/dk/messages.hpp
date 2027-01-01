#pragma once
// What EldenNet's dashboard and the devkit's reader say to each other (proposal 0013 §13): the reader runs in a process
// of its own, eldennet-devkit.exe, and the two talk over a pipe each way. Both sides link this library, so that they
// read and write by one text of the rules. It holds nothing of the reader.
//
// A message is two lengths of four bytes, low byte first, then the head and the body. The head is one JSON object of
// words of ours, whole numbers and booleans, written in one way only. All that is the player's or the game's is in the
// body: the executable's path, a text, a picture, a sound. Neither side trusts the other: whatever breaks a rule is Broken, and
// whoever reads it ends the talk.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "en/proto/expected.hpp"

namespace en::dk::messages {

inline constexpr std::uint32_t kVersion = 18;                // raised with every change to what stands below
inline constexpr std::size_t kMostHead = std::size_t{16} << 10;
inline constexpr std::size_t kMostAsked = std::size_t{128} << 10;  // the body of a question
inline constexpr std::size_t kMostAnswered = std::size_t{1} << 20;  // the body of an answer
inline constexpr std::size_t kMostWaiting = 18;              // questions without their answer, at any time
inline constexpr std::size_t kMostTables = 400;              // in one answer
inline constexpr std::size_t kMostLabel = 64;
inline constexpr std::array<std::uint32_t, 3> kPlaces = {41, 31, 9};  // columns, and rows, of each level of a map
inline constexpr std::size_t kTileSide = 256;                // pixels
inline constexpr std::size_t kTileBytes = kTileSide * kTileSide * 4;
inline constexpr std::size_t kMostImages = 128;              // told of one pack
inline constexpr std::array<std::uint32_t, 3> kSmallSides = {64, 128, 256};  // that a small picture may be asked in
inline constexpr std::size_t kMostPictured = 512;            // numbers in one question
inline constexpr std::uint32_t kMostSide = 16'384;           // pixels of an image
inline constexpr std::uint32_t kMostStored = 15;             // levels of an image as its file has them
inline constexpr std::uint32_t kViewLevels = 5;              // of a model's picture: 16 tiles each way, 8, 4, 2 and 1
inline constexpr std::uint32_t kViewTurns = 24;              // steps of 15 degrees
inline constexpr std::int32_t kViewTilts = 6;                // of them, from level to straight above or below
inline constexpr std::size_t kMostPieces = 128;              // told of one model
inline constexpr std::uint32_t kMostLength = 1'000'000'000;  // millimetres of a model
inline constexpr std::size_t kMostFlags = 512;               // told in a question of a talk, or asked for in its answer
inline constexpr std::size_t kMostKnown = 16;                // answers to what a talk asks that is no flag
inline constexpr std::size_t kMostChosen = 16;               // choices of one talk
inline constexpr std::size_t kMostOffers = 16;               // answers to one choice
inline constexpr std::size_t kMostLines = 32;                // before a choice, and behind each of its answers
inline constexpr std::size_t kMostStays = 32;                // told of where one talk stays
inline constexpr std::uint32_t kMostWith = 100;              // that an answer is held against, there
inline constexpr std::size_t kMostLists = 16;                // of one talk
inline constexpr std::size_t kMostRows = 80;                 // on all of them together
inline constexpr std::size_t kMostUnder = 48;                // likewise, of ways from one list to another
inline constexpr std::size_t kMostRowAsks = 8;               // of one row, and of all together:
inline constexpr std::size_t kMostRowsAsk = 120;
inline constexpr std::size_t kMostOpens = 48;                // of all rows together
inline constexpr std::size_t kMostRowWords = 4'096;          // bytes of one row's
inline constexpr std::uint32_t kMostRate = 192'000;          // samples a second
inline constexpr std::size_t kMostSpeakers = 1'000;          // in one answer
inline constexpr std::size_t kMostBodies = 64;               // of one speaker: rows, and as many talks
inline constexpr std::size_t kMostSayings = 100;             // in one answer
inline constexpr std::uint32_t kMostSayingsOfOne = 100'000;
inline constexpr std::uint32_t kMostMillis = 60'000;         // of one recording
inline constexpr std::uint32_t kMostWhich = 1'000;           // recordings of one voice
inline constexpr std::uint32_t kMostSamples = kMostRate * (kMostMillis / 1'000);
inline constexpr std::uint32_t kMostSamplesAtOnce = 480'000;  // in one answer: 10 s at the usual 48,000 a second
inline constexpr std::size_t kMostSilent = 8;                // voices, in one answer
inline constexpr std::uint32_t kMostFile = std::uint32_t{32} << 20;  // bytes of a sound file of the player's own
inline constexpr std::uint32_t kFileRate = 24'000;           // samples a second, of what is made of it
inline constexpr std::uint32_t kMostFileSamples = kFileRate * 600;
inline constexpr std::uint32_t kLeastFileRate = 8'000, kMostFileChannels = 8;  // of a file that is read
inline constexpr std::size_t kMostAlike = 100;               // places of our own text, told in one answer
inline constexpr std::uint32_t kLeastAlike = 6;              // words on end that make one
inline constexpr std::size_t kMostOwnName = 64;              // of a file of ours
static_assert(std::size_t{kMostSamplesAtOnce} * 2 <= kMostAnswered);
static_assert(kMostSpeakers * (16 + 2 * kMostBodies * 4) <= kMostAnswered);
static_assert(kMostSayings * kMostBodies * 4 <= kMostAnswered / 2);

// An image's levels, as both sides reckon them: the first is the image itself, each has sides half as long as the one
// before, rounded down but never 0, and the last is the first that lies in one tile. Its tiles count from the top left,
// and those at the right and at the bottom may reach over its edge.
[[nodiscard]] constexpr std::uint32_t side_at(std::uint32_t side, std::uint32_t level) noexcept {
  return side >> level == 0 ? 1 : side >> level;
}
[[nodiscard]] constexpr std::uint32_t tiles_along(std::uint32_t side, std::uint32_t level) noexcept {
  return (side_at(side, level) + std::uint32_t{kTileSide} - 1) / std::uint32_t{kTileSide};
}
[[nodiscard]] constexpr std::uint32_t levels_of(std::uint32_t width, std::uint32_t height) noexcept {
  std::uint32_t last = 0;
  while (tiles_along(width, last) > 1 || tiles_along(height, last) > 1) ++last;
  return last + 1;
}
inline constexpr std::uint32_t kMostLevels = levels_of(kMostSide, 1);
// A model's picture is a square: tiles each way at `level`, which is below kViewLevels.
[[nodiscard]] constexpr std::uint32_t view_tiles(std::uint32_t level) noexcept {
  return std::uint32_t{1} << (kViewLevels - 1 - level);
}
static_assert(kMostLevels == 7);

// How something went: well, or the kind of fault (proposal 0013 §7), or a fault of the reader's own.
enum class Outcome : std::uint8_t {
  Ok, NotFound, Busy, Io, Malformed, Damaged, TooLarge, Unsupported, NoKey, NoOodle, Stopped, Failed
};
[[nodiscard]] std::string_view to_string(Outcome outcome) noexcept;  // "ok", "not_found" and so on

enum class Map : std::uint8_t { Base, Under, Expansion };
enum class Binder : std::uint8_t { Items, Menus };
enum class Pictures : std::uint8_t { Icons };  // a kind of the game's pictures, each under a number of the game's

// ---- Questions. `id` is the asker's own number for one, from 1 on; its answer has the same.

struct Open {  // the first message, and only that; answered by Ready, or by a Fault with the id 0
  std::string executable;  // the full path, as UTF-8
  friend bool operator==(const Open&, const Open&) = default;
};
// Or this in its place: no game is opened, and File and FileSound alone are answered, whatever state the player's game
// is in. Its Ready has no archives; any other question gets a Fault, NotFound.
struct NoGame {
  friend bool operator==(const NoGame&, const NoGame&) = default;
};
struct Check {  // the install's self-test
  std::uint32_t id = 0;
  friend bool operator==(const Check&, const Check&) = default;
};
struct Maps {  // which maps there are
  std::uint32_t id = 0;
  friend bool operator==(const Maps&, const Maps&) = default;
};
struct Tile {  // one tile's picture
  std::uint32_t id = 0;
  Map map = Map::Base;
  std::uint32_t level = 0, column = 0, row = 0;  // the column and the row from the top left, below kPlaces[level]
  friend bool operator==(const Tile&, const Tile&) = default;
};
struct Tables {  // the text tables of a binder
  std::uint32_t id = 0;
  Binder binder = Binder::Items;
  friend bool operator==(const Tables&, const Tables&) = default;
};
struct Text {  // one text
  std::uint32_t id = 0;
  Binder binder = Binder::Items;
  std::int32_t table = 0, number = 0;  // a table's is never below 0
  friend bool operator==(const Text&, const Text&) = default;
};
struct Packs {  // how many pictures of a kind there are
  std::uint32_t id = 0;
  Pictures kind = Pictures::Icons;
  friend bool operator==(const Packs&, const Packs&) = default;
};
struct Pack {  // what lies under one number
  std::uint32_t id = 0;
  Pictures kind = Pictures::Icons;
  std::uint32_t number = 0;
  friend bool operator==(const Pack&, const Pack&) = default;
};
struct Image {  // one tile of one image of a pack
  std::uint32_t id = 0;
  Pictures kind = Pictures::Icons;
  std::uint32_t number = 0;
  std::uint32_t image = 0;  // its turn in PackFound::images
  std::uint32_t level = 0, column = 0, row = 0;  // below kMostLevels, and tiles_along(kMostSide, level)
  friend bool operator==(const Image&, const Image&) = default;
};
// The first image of a pack made small, whole and in one answer, for a list of things that shows many at once. It is
// read from the low quality where there is one: that is large enough, and unpacked in a third of the time.
struct Small {
  std::uint32_t id = 0;
  Pictures kind = Pictures::Icons;
  std::uint32_t number = 0;
  std::uint32_t side = 128;  // one of kSmallSides: neither side of the picture is longer
  friend bool operator==(const Small&, const Small&) = default;
};
// Which of these numbers have a pack at all. Nothing is read of the packs, and nothing told of a number that isn't asked.
struct Pictured {
  std::uint32_t id = 0;
  Pictures kind = Pictures::Icons;
  std::vector<std::uint32_t> numbers;  // rising, kMostPictured at most
  friend bool operator==(const Pictured&, const Pictured&) = default;
};
struct Models {  // how many characters have a model
  std::uint32_t id = 0;
  friend bool operator==(const Models&, const Models&) = default;
};
struct Model {  // what lies under one number
  std::uint32_t id = 0;
  std::uint32_t number = 0;
  friend bool operator==(const Model&, const Model&) = default;
};
struct View {  // one tile of a picture of a model's shape
  std::uint32_t id = 0;
  std::uint32_t number = 0;
  std::optional<std::uint32_t> piece;            // its turn in ModelFound::pieces; none for the whole
  std::uint32_t turn = 0;                        // round the upright axis, below kViewTurns
  std::int32_t tilt = 0;                         // from -kViewTilts, straight below, to kViewTilts
  std::uint32_t level = 0, column = 0, row = 0;  // below kViewLevels, and view_tiles(level)
  friend bool operator==(const View&, const View&) = default;
};
// What somebody's talk would say next, with the game's flags as they stand and the talk's key pressed now (0013 §20). Of
// whom: a talk by its number, or else a body, by the map, the entity's number and the character's row. A body without an
// entity's number is found by its row, where the map has only one such.
// The script is run from the talk's beginning, also when `chosen` has answers. The flags are then those that stood as
// the talk began: what it has set since would lead it another way.
struct Lines {
  struct Known {  // what the talk may ask that is no flag, by the question's number
    std::uint32_t question = 0;
    std::int32_t with = 0;
    friend bool operator==(const Known&, const Known&) = default;
  };
  std::uint32_t id = 0;
  std::uint32_t talk = 0;                   // 0: of the body that the next three name; else all three are 0
  std::uint32_t map = 0, entity = 0, row = 0;  // the map as the game writes it, 0x3c2a2400 for m60_42_36_00
  std::vector<std::uint32_t> on, off;       // flags and what they are, kMostFlags together: each list rising, none in both
  std::vector<Known> known;                 // kMostKnown at most, by rising questions
  std::vector<std::int32_t> chosen;         // what the player answers, one choice after another: kMostChosen at most
  friend bool operator==(const Lines&, const Lines&) = default;
};
// What a person's lists hold as the flags stand (0013 §25; proposal 0024): the rows of the list that comes up when one talks
// to them, and the answers of the questions inside their talk. Asked as Lines is: once to learn which flags the talk asks,
// and again with those as they stand.
struct Choices {
  using Known = Lines::Known;
  std::uint32_t id = 0;
  std::uint32_t talk = 0, map = 0, entity = 0, row = 0;  // whose, and all else, as Lines has it
  std::vector<std::uint32_t> on, off;
  std::vector<Known> known;  // only what stays so for good is of use, such as something that is carried: what the player
                             // settles by standing there, a key or a moment's wait may be either, whatever is told of it
  friend bool operator==(const Choices&, const Choices&) = default;
};
// Everybody whose voice the game has, for a list to choose a sample from, for the player's own voice server (0013 §21.7,
// O270). It takes three questions, all
// answered from the files alone, so the game may be closed. The first is who there is, once for each version of the game.
struct Speakers {
  std::uint32_t id = 0;
  friend bool operator==(const Speakers&, const Speakers&) = default;
};
// What one of them says, some recordings at a time.
struct Says {
  std::uint32_t id = 0;
  std::uint32_t key = 0;    // SpeakersFound::Speaker's
  std::uint32_t from = 0;   // how many to pass over, below kMostSayingsOfOne
  std::uint32_t count = 0;  // how many at most, from 1 to kMostSayings
  friend bool operator==(const Says&, const Says&) = default;
};
// The sound of one recording, or what follows of a long one.
struct Sound {
  std::uint32_t id = 0;
  std::int32_t voice = 0;   // SaysFound::Saying's, above 0
  std::uint32_t which = 0;  // likewise
  std::uint32_t from = 0;   // the first sample wished
  friend bool operator==(const Sound&, const Sound&) = default;
};
// Silent voices of the game's own, to stand for the voice of one person's line, so that it stays up unheard: a line lives
// as long as its sound (0013 §21.12, proposal 0018). From the files alone.
struct Silence {
  std::uint32_t id = 0;
  std::int32_t voice = 0;  // any of that person's, as their row of the talk sheet has it, above 0
  friend bool operator==(const Silence&, const Silence&) = default;
};
// EldenNet's own shipped text against the English texts of the player's game: where are six words on end the same?
struct Words {
  std::uint32_t id = 0;
  friend bool operator==(const Words&, const Words&) = default;
};
// A sound file of the player's own (proposal 0022), piece after piece: the first begins at 0 and puts the file before
// away, and each goes on where the last ended. The reader keeps the sound of one file, until another begins.
struct File {
  std::uint32_t id = 0;
  std::uint32_t total = 0;  // bytes of the whole file: from 1 to kMostFile, the same with each piece
  std::uint32_t from = 0;   // where the piece begins in it
  std::string bytes;        // from 1 to kMostAsked, and no more than are left
  friend bool operator==(const File&, const File&) = default;
};
// What was made of the last one, or what follows of it. Its answer is Sound's.
struct FileSound {
  std::uint32_t id = 0;
  std::uint32_t from = 0;  // the first sample wished, below kMostFileSamples
  friend bool operator==(const FileSound&, const FileSound&) = default;
};
using Question = std::variant<Open, NoGame, Check, Maps, Tile, Tables, Text, Packs, Pack, Image, Lines, Speakers, Says,
                              Sound, Models, Model, View, Words, File, FileSound, Silence, Small,
                              Choices, Pictured>;

// ---- Answers.

struct Ready {
  std::string label;  // the build's; another than the asker's own means two packages mixed
  std::optional<std::array<std::uint32_t, 4>> game;  // the executable's file version
  std::uint32_t archives = 0, usable = 0;
  Outcome oodle = Outcome::Failed;
  bool lowered = false;  // whether the reader could give up its right to write (§13.2)
  friend bool operator==(const Ready&, const Ready&) = default;
};
// What the tools need, a file of each kind tried.
enum class Part : std::uint8_t { Masks, Tiles, Tile, Items, Menus, Placement, Model };
inline constexpr std::size_t kParts = 7;
struct Checked {
  std::uint32_t id = 0;
  std::array<Outcome, kParts> parts{};  // by Part
  std::uint32_t millis = 0;
  friend bool operator==(const Checked&, const Checked&) = default;
};
struct MapsFound {  // how many places of the finest level have a tile; 0 for a map that isn't there
  std::uint32_t id = 0, base = 0, under = 0, expansion = 0;
  friend bool operator==(const MapsFound&, const MapsFound&) = default;
};
struct TileDrawn {
  std::uint32_t id = 0;
  std::uint32_t seen = 0;  // pixels that are map
  std::string pixels;      // kTileBytes of red, green, blue and alpha, row by row from the top; none when seen is 0
  friend bool operator==(const TileDrawn&, const TileDrawn&) = default;
};
struct TablesFound {
  struct Table {
    std::int32_t table = 0;
    std::uint32_t numbers = 0, texts = 0;
    friend bool operator==(const Table&, const Table&) = default;
  };
  std::uint32_t id = 0;
  std::uint32_t refused = 0;  // files in the binder that are no table the reader knows
  std::vector<Table> tables;
  friend bool operator==(const TablesFound&, const TablesFound&) = default;
};
struct TextFound {
  enum class Has : std::uint8_t { NoNumber, NoText, Text };
  std::uint32_t id = 0;
  Has has = Has::NoNumber;
  std::optional<std::int32_t> before, after;  // the nearest numbers with a text; none at the table's end
  std::string text;                           // UTF-8; it may be empty with Has::Text
  friend bool operator==(const TextFound&, const TextFound&) = default;
};
struct PacksFound {
  std::uint32_t id = 0;
  std::uint32_t packs = 0;             // different numbers with a pack
  std::optional<std::uint32_t> first;  // the lowest of them; none when there are none
  friend bool operator==(const PacksFound&, const PacksFound&) = default;
};
struct PackFound {
  enum class Quality : std::uint8_t { High, Low };  // the game has most packs in both; low only when high is missing
  enum class Format : std::uint8_t { Other, Bc1, Bc2, Bc3, Bc4, Bc5, Bc6, Bc7, Rgba8, Bgra8, Bgr8 };
  struct Image {
    std::string name;  // the game's own, as UTF-8 without a control character
    Format format = Format::Other;
    std::uint32_t width = 0, height = 0;  // 0 when even that isn't known
    std::uint32_t levels = 0;  // that can be asked for: levels_of its size, or 0 for one that the reader can't show
    std::uint32_t stored = 0;  // that the file has
    friend bool operator==(const Image&, const Image&) = default;
  };
  std::uint32_t id = 0;
  std::optional<Quality> quality;              // none when there is no pack under the number
  Outcome why = Outcome::Ok;                   // how the pack read: any other word, and `images` says nothing of it
  std::optional<std::uint32_t> before, after;  // the nearest numbers with a pack; none at either end
  std::vector<Image> images;                   // kMostImages at most; none without a pack that could be read
  std::uint32_t more = 0;                      // how many were left out
  friend bool operator==(const PackFound&, const PackFound&) = default;
};
struct ImageDrawn {
  std::uint32_t id = 0;
  std::uint32_t seen = 0;  // pixels that aren't wholly clear, as those past the image's edge are
  std::string pixels;      // as TileDrawn's, and as they are stored: a colour isn't worked into its alpha
  friend bool operator==(const ImageDrawn&, const ImageDrawn&) = default;
};
// Small's. The image's own shape is kept: each side is halved as often as both need to fit, rounded down but never 0,
// and one that fits already stays as it is.
struct SmallDrawn {
  std::uint32_t id = 0;
  std::uint32_t width = 0, height = 0;  // 1 to the longest of kSmallSides
  std::uint32_t seen = 0;  // as ImageDrawn's
  std::string pixels;      // width times height of them, row by row from the top; none when seen is 0
  friend bool operator==(const SmallDrawn&, const SmallDrawn&) = default;
};
struct PicturedFound {
  std::uint32_t id = 0;
  std::vector<std::uint32_t> numbers;  // those that have one, rising
  friend bool operator==(const PicturedFound&, const PicturedFound&) = default;
};
// Numbers alone: a line is told by its row of the game's talk sheet, and what it says is for the asker to read. They
// stand in no file and no log.
struct LinesFound {
  enum class Of : std::uint8_t { Unknown, Silent, Talk };  // no such body or talk, or more than one; a body without one
  // Why the run stopped: en/dk/next_lines.hpp's TalkHalt, in its order. Elsewhere: it came to an end, or to where it
  // stays, without coming to every choice that the question has an answer to. So it isn't the talk that the player is in.
  enum class Why : std::uint8_t { Over, Again, Round, Waits, Asks, Flag, Unclear, Odd, TooLong, Choice, Elsewhere };
  struct Offer {  // one answer that the player may give, and what is said behind it, up to the next choice or halt
    std::int32_t answer = 0;
    std::optional<std::int32_t> text;  // its text's number in the menus' tables
    Why why = Why::Over;
    std::optional<std::uint32_t> asks;  // as below
    std::vector<std::uint32_t> lines;   // kMostLines at most
    friend bool operator==(const Offer&, const Offer&) = default;
  };
  // What the script asks where it stays, for the log of a trial (0013 §20.13). Of a flag, by its question, it says how many
  // there are and never which.
  struct Stay {
    enum class How : std::uint8_t { Otherwise, Same, NotSame, Above, AtLeast, Below, AtMost, Bare };  // TalkHow, in its order
    bool calling = false;  // asked by a part of the script that waits for the one it called
    std::uint32_t question = 0;
    How how = How::Bare;
    std::optional<std::uint32_t> with;  // up to kMostWith; none: another number, none at all, or one that isn't known
    std::uint32_t times = 1;            // so often, from 1
    friend bool operator==(const Stay&, const Stay&) = default;
  };
  std::uint32_t id = 0;
  Of of = Of::Unknown;
  std::uint32_t talk = 0;            // its number; 0 unless there is one
  // In order, kMostLines at most: from the talk's beginning, or else behind the last of the answers in `chosen`.
  std::vector<std::uint32_t> lines;
  Why why = Why::Over;
  std::optional<std::uint32_t> asks;  // with Asks the question's number, with Flag the flag's; none with another
  std::vector<Offer> behind;          // with Choice alone, kMostOffers at most
  std::vector<Stay> stays;            // with Waits and Round alone, kMostStays at most
  std::vector<std::uint32_t> needs;   // flags that the talk asks and the question didn't tell, rising: kMostFlags at most
  bool more = false;                  // something was left out for a limit above
  friend bool operator==(const LinesFound&, const LinesFound&) = default;
};
// The words are the game's own: for the player's screen and the model they use for dialogue, and for no file and no log.
// A row that doesn't hold as the flags stand isn't told at all: it would tell what is still to come.
struct ChoicesFound {
  struct Opens {  // a call behind a row that is given a first and a last number, LIKELY of a shop's goods
    std::uint32_t kind = 0;  // the call's own number: 22 is LIKELY for buying and 46 for selling
    std::int32_t first = 0, last = 0;
    bool sure = false;       // as a row's
    friend bool operator==(const Opens&, const Opens&) = default;
  };
  // What choosing it comes to first. Leaves: to the same as closing the list without a choice; else somebody speaks, a further
  // list or question comes up, the script asks the game for something else (such as a shop), or the talk ends or goes
  // round without any of it.
  enum class Leads : std::uint8_t { Unknown, Lines, List, Leaves, Nothing, Calls };
  struct Row {
    std::int32_t answer = 0;           // what choosing it gives: Lines::chosen
    std::optional<std::int32_t> text;  // its text's number in the menus' tables
    // All that is asked on the way to it is known, and holds. One that isn't sure may be shown to nobody, before something
    // else tells that it stands there just now: the number of lines on the screen.
    bool sure = false;
    std::vector<std::uint32_t> asks;  // what else is asked there that nobody has answered, by rising questions; a sure one
                                      // has none, and one that isn't sure and has none hangs on a flag of `needs`, or on
                                      // something in the script that can't be read
    std::vector<Opens> opens;  // up to the next list
    std::string words;         // UTF-8, empty where there is no text, or none that fits; whether it is sure or not
    Leads leads = Leads::Unknown;
    friend bool operator==(const Row&, const Row&) = default;
  };
  struct Under {  // it comes up behind that answer of that list
    std::uint32_t list = 0;  // in `lists`, never itself
    std::int32_t answer = 0;
    friend bool operator==(const Under&, const Under&) = default;
  };
  struct List {
    // Where the script puts it up: the same number at every reading of the same talk, whatever the flags are, so that a list is
    // found again when others have come or gone. Two with the same are one list, which comes up behind different answers.
    std::uint32_t mark = 0;
    bool box = false;    // a question with a box of its own, and no list: its answers are 1 and 2, and have no text
    bool first = false;  // it may come up before anything was chosen
    std::optional<std::int32_t> says;  // a box's own text, by its number, and the words of it as a row's
    std::string words;
    std::vector<Under> under;  // rising; empty only for a first one
    std::vector<Row> rows;     // in the script's order, one at least
    friend bool operator==(const List&, const List&) = default;
  };
  std::uint32_t id = 0;
  LinesFound::Of of = LinesFound::Of::Unknown;
  std::uint32_t talk = 0;            // its number; 0 unless there is one, and then there is nothing else either
  std::vector<List> lists;
  std::vector<std::uint32_t> needs;  // flags asked on the ways there that the question didn't tell, rising: kMostFlags at most
  bool more = false;  // something was left out for a limit, or because the number of an answer can't be read
  friend bool operator==(const ChoicesFound&, const ChoicesFound&) = default;
};
struct SpeakersFound {
  struct Speaker {
    std::uint32_t key = 0;               // the same from start to start, and LIKELY from one version of the game to the next
    std::uint32_t recordings = 0;        // from 1 to kMostSayingsOfOne
    std::uint32_t fitting = 0;           // of them, longer than 3 s and shorter than 10
    std::vector<std::int32_t> rows;      // of the table of characters, of their bodies on the maps: rising, kMostBodies at most
    std::vector<std::uint32_t> talks;    // of those bodies, likewise, and those that no body has and whose script says lines
                                         // of theirs; two people who share a speaker's key share all of it
    friend bool operator==(const Speaker&, const Speaker&) = default;
  };
  std::uint32_t id = 0;
  std::vector<Speaker> speakers;  // by rising key, kMostSpeakers at most
  std::uint32_t unread = 0;       // banks, maps and talks that could not be read: somebody or something may be missing
  bool more = false;              // something was left out for a limit above
  friend bool operator==(const SpeakersFound&, const SpeakersFound&) = default;
};
// The words are the game's own: for the player's screen and their own voice server, and for no file and no log.
struct SaysFound {
  struct Saying {
    std::int32_t voice = 0;    // its number, above 0: with `which` it names the recording
    std::uint32_t which = 0;   // below kMostWhich
    std::uint32_t millis = 0;  // from 1 to kMostMillis
    bool sure = true;          // that the words are this recording's: there are some, and its line has no other
    std::string words;         // UTF-8, empty where there is no text
    // Of the table of characters, the rows of the bodies whose talk's script says this line: rising, kMostBodies at most.
    // Empty when no script is known to, when the talk that does has no body on a map, or when there are more.
    std::vector<std::int32_t> rows = {};
    friend bool operator==(const Saying&, const Saying&) = default;
  };
  std::uint32_t id = 0;
  std::uint32_t total = 0;      // of this speaker's recordings; 0 for a key of nobody
  std::string language;         // the words': the game's own five letters, "engus" for English, the voices' language
  std::vector<Saying> sayings;  // by rising voice, then `which`. There may be fewer than were asked for, one at least
                                // while there is one: the next question goes on after the last
  friend bool operator==(const SaysFound&, const SaysFound&) = default;
};
struct SoundFound {
  std::uint32_t id = 0;
  std::uint32_t rate = 0;   // samples a second, kMostRate at most; 0 when there is no such recording, or no file's sound
  std::uint32_t total = 0;  // samples of the whole of it
  std::string sound;        // one channel, each sample a signed number of 16 bits, low byte first: kMostSamplesAtOnce at most,
                            // none from `total` on. It stands in no log
  friend bool operator==(const SoundFound&, const SoundFound&) = default;
};
// The numbers are for the player's running game alone: in no log and no report.
struct SilenceFound {
  // The bank that this voice plays from, or the one that goes by no number and is LIKELY loaded everywhere.
  enum class Where : std::uint8_t { Own, Common };
  struct Silent {
    std::int32_t voice = 0;    // to stand in a row's columns of voices as it is, above 0
    std::uint32_t millis = 0;  // how long it lasts, from 1 to kMostMillis
    Where where = Where::Own;
    friend bool operator==(const Silent&, const Silent&) = default;
  };
  std::uint32_t id = 0;
  std::vector<Silent> voices;  // the longest first, Own before Common; kMostSilent at most, and none when there is none
  friend bool operator==(const SilenceFound&, const SilenceFound&) = default;
};
struct ModelsFound {
  std::uint32_t id = 0;
  std::uint32_t models = 0;            // numbers with a model
  std::optional<std::uint32_t> first;  // the lowest of them; none when there are none
  friend bool operator==(const ModelsFound&, const ModelsFound&) = default;
};
struct ModelFound {
  struct Piece {
    Outcome why = Outcome::Ok;  // how it read: any other word, and it has nothing to show
    std::uint32_t corners = 0, triangles = 0;
    bool coloured = false;  // drawn in the game's own colours, and not as clay
    friend bool operator==(const Piece&, const Piece&) = default;
  };
  std::uint32_t id = 0;
  bool has = false;                            // whether there is one under the number
  Outcome why = Outcome::Ok;                   // how it read: any other word, and nothing below says anything of it
  std::optional<std::uint32_t> before, after;  // the nearest numbers with a model; none at either end
  std::array<std::uint32_t, 3> size{};         // across, up and from front to back in millimetres, kMostLength at most
  std::uint32_t triangles = 0;                 // of all its pieces
  std::vector<Piece> pieces;                   // kMostPieces at most
  std::uint32_t more = 0;                      // how many were left out
  friend bool operator==(const ModelFound&, const ModelFound&) = default;
};
struct ViewDrawn {
  std::uint32_t id = 0;
  std::uint32_t seen = 0;  // pixels that aren't wholly clear, as those beside the model are
  std::string pixels;      // as ImageDrawn's
  friend bool operator==(const ViewDrawn&, const ViewDrawn&) = default;
};
// Of the game's texts nothing but counts. The file is ours, and what stands in it is in EldenNet's repository.
struct WordsFound {
  enum class Kind : std::uint8_t {
    Part,   // of a text of the game's
    Whole,  // such a text from end to end
    Name,   // likewise, and every such text reads as a name or a title
  };
  struct Place {
    std::string file;               // below the content's folder: letters, digits and _ . - /, kMostOwnName at most
    std::uint32_t line = 0, word = 0;  // where the first of the words stands, each from 1
    std::uint32_t words = 0;        // how many on end, kLeastAlike or more
    std::uint32_t texts = 0;        // of the game, that have as many as kLeastAlike of them: 1 or more
    Kind kind = Kind::Part;
    friend bool operator==(const Place&, const Place&) = default;
  };
  std::uint32_t id = 0;
  std::uint32_t files = 0, words = 0;  // of ours
  std::uint32_t texts = 0;             // of the game's
  std::uint32_t lines = 0, names = 0;  // places that are no name, and those that are
  std::vector<Place> places;           // the names last, and by file, line and word: the first kMostAlike of them all
  std::uint32_t millis = 0;
  friend bool operator==(const WordsFound&, const WordsFound&) = default;
};
// How the player's file came through.
struct FileTaken {
  enum class Kind : std::uint8_t { Other, Wav, Mp3, Xwm, Fuz, Ogg };  // by what the file holds, never by its name
  std::uint32_t id = 0;
  bool whole = false;  // false: more pieces are to come, and nothing below is known yet
  Kind kind = Kind::Other;
  // Unsupported: a kind of file, or of sound in it, that isn't read; for Xwm and Fuz, LIKELY that this Windows came
  // without its decoder. Malformed: there is no sound in it that can be read.
  Outcome why = Outcome::Ok;
  // The file's own, 0 where they weren't found: kMostRate and 255 at most. With Ok, no rate under kLeastFileRate and no
  // more channels than kMostFileChannels, for no other sound is read.
  std::uint32_t rate = 0, channels = 0;
  std::uint32_t total = 0;               // samples made of it, kFileRate a second: kMostFileSamples at most, 0 unless Ok
  bool longer = false;                   // than kMostFileSamples, all of which were read
  friend bool operator==(const FileTaken&, const FileTaken&) = default;
};
struct Fault {
  std::uint32_t id = 0;
  Outcome why = Outcome::Failed;  // never Ok
  friend bool operator==(const Fault&, const Fault&) = default;
};
using Answer = std::variant<Ready, Checked, MapsFound, TileDrawn, TablesFound, TextFound, Fault, PacksFound, PackFound,
                            ImageDrawn, LinesFound, SpeakersFound, SaysFound, SoundFound, ModelsFound, ModelFound,
                            ViewDrawn, WordsFound, FileTaken, SilenceFound, SmallDrawn,
                            ChoicesFound, PicturedFound>;

// ---- A message's bytes.

struct Lengths {
  std::size_t head = 0, body = 0;
};
inline constexpr std::size_t kLengthsBytes = 8;

// The rule that was broken: a word for a log.
enum class Broken : std::uint8_t {
  HeadLength,  // none, or past the limit
  BodyLength,  // past the limit, or not what the head asks for
  NotOurs,     // no JSON object as this library writes one
  Word,        // a word that isn't known
  Fields,      // one missing, one too many, or one of another kind
  Range,       // a number outside its range
  Body,        // no UTF-8, an empty path, names that aren't one a line for each image, a sheet or a list that isn't one
};
[[nodiscard]] std::string_view to_string(Broken broken) noexcept;

[[nodiscard]] proto::Expected<Lengths, Broken> question_lengths(const std::array<char, kLengthsBytes>& bytes) noexcept;
[[nodiscard]] proto::Expected<Lengths, Broken> answer_lengths(const std::array<char, kLengthsBytes>& bytes) noexcept;

[[nodiscard]] proto::Expected<Question, Broken> read_question(std::string_view head, std::string_view body);
[[nodiscard]] proto::Expected<Answer, Broken> read_answer(std::string_view head, std::string_view body);

// The whole message, its lengths first, for one write. What is given has to be within the rules above: a message that
// its reader would refuse is written all the same, and refused there.
[[nodiscard]] std::string bytes_of(const Question& question);
[[nodiscard]] std::string bytes_of(const Answer& answer);

[[nodiscard]] std::uint32_t id_of(const Question& question) noexcept;  // 0 for Open and NoGame
[[nodiscard]] std::uint32_t id_of(const Answer& answer) noexcept;      // 0 for Ready

}  // namespace en::dk::messages
