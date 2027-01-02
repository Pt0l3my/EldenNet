#pragma once
// A focused job as a data file (handover-2026-11-21, JOB-FILES.md; Engine's K315 and K326): what a short run of the
// read-only round asks of the tester, and which parts of the objects EldenNet already knows the tape reads beside its
// usual ones. One reader for the launcher, which shows the steps, and for the DLL, which reads: neither can understand
// a file differently from the other.
//
// A file names things by labels of the closed lists below and by numbers inside a labelled object, and has no key for
// anything else: no address, no pattern, no path, no write, no call, no rule of safety. A file with any problem is
// refused whole, before the game is started; each problem says its line and its rule, and quotes no value. It asks for
// less than the program's limits, never for more. Pure and portable; it allocates, so never on the frame's path.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/gal/layout_look.hpp"
#include "en/gal/schema.hpp"
#include "en/proto/expected.hpp"

namespace en::gal::job {

inline constexpr std::size_t kMaxFileBytes = 32u << 10;
inline constexpr std::size_t kMaxId = 24, kMaxWhat = 60, kMaxTitle = 56, kMaxDetail = 400, kMaxButton = 32;
inline constexpr std::size_t kMaxSteps = 40, kMaxWatches = 16;
inline constexpr std::uint32_t kMaxMarks = 15;         // the word of the round's verdicts has room for so many
inline constexpr std::uint32_t kMaxWaitS = 600;
inline constexpr std::uint32_t kLeastSpan = 0x40;      // the tape's least and its step
inline constexpr std::uint32_t kSpanStep = 8;
inline constexpr std::uint32_t kMaxLookBytes = 0xC0000;  // of a job's own watches, a look; the parts count each

// What a file may name. Each is an object the round names or the layout places today; one that this build does not
// place is a line in the log and "not gathered", never a refusal.
enum class Object : std::uint8_t {
  Menus,
  Hud,
  Loading,
  GameState,
  WorldClock,
  TalkRecord,  // what the talk's object leads to
  SaveData,    // the save data's object, and what it leads to, two steps deep
  Sheet,       // the main player's sheet
  Player,      // the main player's object
  Parts,       // each part of the main player's object
  NearParts,   // the parts, or one by its place, of each of the characters nearest to the main player
  Near,        // the object of each of them
};
inline constexpr std::size_t kObjects = 12;

// What code says of a label, whatever a file asks: its own greatest extent (K315, a), how many objects one watch of it
// copies at a look, whether the small numbers' watch may take it and how much of it, whether the owner's word is
// needed for the package (`sheet`, `save_data`), and whether a name lies in it or behind it. A name's place comes from
// the build's layout, so it is the reader in game that cuts it out of every copy, whichever way led there, and counts
// the cuts (K315, b): `holds_name` says which labels' watches must meet that cut in the dry run.
struct ObjectRule {
  Object object;
  std::string_view label;
  std::uint32_t extent;
  std::uint32_t copies;
  std::uint32_t small_span;  // 0: not for `small`
  bool needs_word;
  bool holds_name;
  bool from_start;  // a watch of it begins at its beginning: the tape reaches it by a pointer and has no way further in
  std::uint32_t behind;  // of each object such a watch copies, how many of the objects one pointer behind it the tape
                         // may follow where the file asks (`behind = true`), in turn; 0: not for `behind`
};
[[nodiscard]] std::span<const ObjectRule> object_rules() noexcept;
[[nodiscard]] const ObjectRule& rule_of(Object object) noexcept;
inline constexpr std::uint32_t kNearFollowed = 4;  // the characters nearest that the tape follows (Tape::kNearSlots)

struct Watch {
  Object object = Object::Menus;
  std::uint32_t from = 0, span = 0;
  bool behind = false;  // and what its pointers lead to, one step: in turn, or at every look where one part is named
  std::optional<std::uint32_t> part = std::nullopt;  // of `parts` and `near_parts`: this one alone, by its place
  friend bool operator==(const Watch&, const Watch&) = default;
};
// How many copies one look makes for it: a part named alone is one, or one of each character followed.
[[nodiscard]] std::uint32_t copies_of(const Watch& watch) noexcept;

// What the round can answer of a step while the tester still plays. A "no" never stops the job and never takes the
// step's mark away: the panel offers the step again.
enum class Expect : std::uint8_t {
  Looks,    // the tape read this step's span
  Changed,  // a watch of the job read differently at its end than at its beginning
  Line,     // a line's number was met
  Bar,      // a foe's bar came up
  Field,    // a field of [seek] fields changed during the step, or a little after its press
  Struck,   // someone near lost health and lived on
  Fewer,    // the job's list of goods holds fewer of an item than a look before
  Player,   // [seek] points: the player's body has been walked, and its points were followed ("points:player")
  Talker,   // likewise somebody near who can speak ("points:talker")
  Turned,   // [seek] turns: the search has come to this stage of its five, 1 to 5 ("turned:1")
  Marker,   // [seek.marker]: likewise; the fifth: the marker has moved since the fourth ("marker:1"); a second search's
            // stages are 6 to 10, and so on
};
inline constexpr std::uint32_t kTurnStages = 5;
inline constexpr std::size_t kMaxMarkers = 4;  // searches for a marker, one after another
struct Ask {
  Expect what = Expect::Looks;
  std::uint32_t watch = 0;  // Changed: which [[watch]], 0 the first (the file counts from 1: "changed:1"); Field: which
                            // of the fields, likewise ("field:1"); Turned, Marker: the stage, from 1
  friend bool operator==(const Ask&, const Ask&) = default;
};

// What a step of a trial changes in the running game while it lasts (O268; src/en-trial): a person's look at the
// Tarnished; the last row of the game's list of lines with no number for its text; or a talk already heard, first
// learned as it is, then with its lines' texts, voices or both at none, or with their voices led to a number that no
// sound has: one near the row's own (Hush), one far from any (HushFar), or the near one and the text at none (HushBoth).
// Or their voices are led to a silent sound of the game's own: the longest (Mute), a shorter one (MuteShort), or the
// longest and the text at none (MuteBoth). Or a person's body is turned to the Tarnished and back, by the first place of
// its heading alone (Turn) or by every place of it (TurnAll). Or the compass is put away by its switch: in one write
// (SwitchOff), or again whenever the game puts it on (SwitchHold).
enum class Trial : std::uint8_t {
  None, Look, Row, Learn, Text, Voice, Both, Hush, HushFar, HushBoth, Mute, MuteShort, MuteBoth, Turn, TurnAll,
  SwitchOff, SwitchHold
};
[[nodiscard]] constexpr bool turns(Trial t) noexcept { return t == Trial::Turn || t == Trial::TurnAll; }
[[nodiscard]] constexpr bool switches(Trial t) noexcept { return t == Trial::SwitchOff || t == Trial::SwitchHold; }
[[nodiscard]] constexpr bool is_mute(Trial t) noexcept {
  return t == Trial::Mute || t == Trial::MuteShort || t == Trial::MuteBoth;
}
// What the launcher does with the save that the game writes during a step (save_compare.hpp): keeps it as the first,
// or compares it with the first, while nothing is changed ("again"), while a row is ("changed") and after it ("back").
enum class SaveLook : std::uint8_t { None, First, Again, Changed, Back };
inline constexpr std::uint32_t kMaxLookS = 10;  // a look's step, in seconds: the owner's yes is for ten
inline constexpr std::uint32_t kMaxSwitchS = 10;  // the switch's: the same, by a yes of its own
inline constexpr std::uint32_t kMaxTurnS = 30;  // a turn's: the file with the hands turns them back after 60

struct Step {
  bool wait = false;          // a timed step; otherwise the tester's, confirmed by a press
  std::uint32_t seconds = 0;  // of a wait
  bool mark = false;          // its end is a mark: always the tester's steps', a wait's where the file says so
  std::string title, detail, button;
  std::vector<Ask> expect;    // of a step with a mark only
  Trial trial = Trial::None;
  SaveLook save = SaveLook::None;
  friend bool operator==(const Step&, const Step&) = default;
};

inline constexpr std::uint32_t kPartBehind = 64;  // objects behind the one part a watch names, read at every look
inline constexpr std::size_t kMaxNames = 8;       // entries of the text's store in [seek] names, and in [seek] ranges; param tables in [seek] sheets
inline constexpr std::int64_t kMaxNameEntry = 4095;
inline constexpr std::size_t kMaxUses = 8;         // places in [seek] uses
inline constexpr std::size_t kMaxBodiesOf = 8;    // npc rows in [seek] bodies_of (Called::rows in backend.hpp)
inline constexpr std::size_t kMaxPointsOf = 32;    // npc rows in [seek] points_of: one person has up to fifteen, by place and time
inline constexpr std::size_t kMaxFlags = 512;     // event flags of a job's own, all its [seek] flags ranges together
inline constexpr std::size_t kMaxFields = lodestar::LayoutWatch::kMaxFields;  // [seek] fields

struct JobFile {
  std::string id, what;
  bool tables = false;           // [seek] tables
  std::vector<std::uint32_t> names;  // [seek] names: entries of the text's store searched for names, in their order
  std::vector<std::uint32_t> ranges;  // [seek] ranges: entries of it whose groups' first and last ids are told
  std::vector<std::uint32_t> sheets;  // [seek] sheets: param tables, by number in the game's list, searched for texts' numbers
  // [seek.items]: the text's entries that hold the items' names, by proto::ItemKind, for the walker; what is worn and,
  // where the file gives its place, the sheet's list of goods are looked up in them and by EldenNet's reader. It needs
  // the owner's word: both come from the character's sheet.
  struct Items {
    std::array<std::vector<std::uint32_t>, proto::kItemKinds> tables;
    GoodsList list;  // len 0: none
  };
  std::optional<Items> items;
  // [seek] flags: event flags watched beside the round's own, once a second, from ranges [first, last] in their order.
  std::vector<std::uint32_t> flags;
  std::vector<Object> small_numbers;  // [seek] small, in the file's order (`small` is a word of the Windows headers)
  // [seek] fields: fields of the contract that EldenNet's own reader reads through the build's table, by their labels
  // ("save_data.boss_fight", "boss_bar.name_id[0]"; layout_look.hpp). One the table does not place is "not gathered".
  std::vector<LayoutAsk> fields;
  // [seek] bodies: the characters that a great foe's bar, the talk or the set of the summoned names, and whoever is called
  // to a fight, asked for by their handles through the build's [chr_sets], near or not. It needs fields.
  bool bodies = false;
  // [seek] bodies_of: the npc rows whose bodies are looked for as well, in every set the game keeps, whether the near list
  // has them or not; and whoever is of an invader's type. It needs `bodies`. The tape follows a named one within 100 m.
  std::vector<std::uint32_t> bodies_of;
  // [seek] points: the points that move with the player's body and with those nearest, and the ways to them
  // (lodestar_trial.hpp's PointsSeek). It needs a [[watch]]: the tape is what says that a step was looked at.
  bool points = false;
  // [seek] points_from: of a body's own pointers the search enters this one alone, a place in the character's object
  // (a multiple of 8, below 0x1000). It needs `points`. 0: every pointer. With it places further from the feet count too:
  // 4 m aside and 8 m above, for a body greater than a person's.
  std::uint32_t points_from = 0;
  // [seek] points_of: the npc rows whose bodies' points are looked for, and nobody else's; the player's body is told by
  // where it stands alone. It needs `points`. Empty: the player's and those of whoever comes near, up to 24 bodies.
  std::vector<std::uint32_t> points_of;
  // [seek] turns: the numbers behind the HUD's and the menus' pointers that turn with the view (lodestar_trial.hpp's
  // TurnSeek). It goes by the heading, never by the presses.
  bool turns = false;
  // [seek] place, beside `turns`: the two numbers of a place on the screen, in whole pixels, looked for by value in every
  // object that walk meets; the view need not turn.
  std::array<std::int32_t, 2> place{};
  // [seek] uses: places of one object, in bytes; which of the game's functions reach two of them, and what they do there
  // (lodestar.hpp's uses()), found once when the round begins. Places and lengths go into the log, and no code.
  std::vector<std::uint32_t> uses;
  // [seek] part, beside `uses`: where a part of the same object stands, and a byte within it; who sets that byte, where they
  // are handed the part alone (lodestar.hpp's SettersFound). Told as `uses` is.
  std::optional<std::array<std::uint32_t, 2>> part;
  // [seek.marker]: the numbers behind the menus' pointer that go with the marker of a list or a question that stands open
  // (the same search, led by the presses): the first of four presses in a row, from 1, and the line the marker stands on
  // after each of them. Beside `turns` (and no place) it is a switch's: what goes with the game's HUD being shown (1) and
  // away (2), over the same objects, once the view's search is over; `at` is then 1, 2, 1, 2.
  // [[seek.marker]], up to kMaxMarkers: one search after another (a shop's lit cell, then the number of pieces), each
  // with its own four presses, after those of the one before; the one before ends as the next begins.
  struct Marker {
    std::uint32_t from = 0;  // 0: none
    std::array<std::uint8_t, 4> at{};
    bool keys = false;       // the entries' own numbers too: a shop's row, a thing's (TurnSeek's Options::keys)
    bool window = false;     // the walk begins at the window a talk opened, by the layout's way to it (Options::way)
    bool shops = false;      // and the numbers that stand still and are a shop's row or its thing (Options::shops); with keys
    bool own = false;        // or in place of those what the player carries (Options::own): it needs the owner's word
    bool top = false;        // in place of `window`: it begins at the control on top, by two pointers (Options::tops)
    friend bool operator==(const Marker&, const Marker&) = default;
  };
  std::vector<Marker> markers;
  // [seek] talk_words: the sheet of the talk's lines and their texts, proved by EldenNet's own reader, and each line
  // spoken looked up once (lodestar_trial.hpp's WordsProof). Counts alone go into the report.
  bool talk_words = false;
  std::vector<Watch> watches;
  std::vector<Step> steps;
  std::string end_title, end_detail;  // [end]: the closing step's words where the program's own do not fit; or empty
  [[nodiscard]] std::uint32_t marks() const noexcept;
  [[nodiscard]] bool needs_word() const noexcept;  // a label the owner's word is needed for
  [[nodiscard]] bool writes() const noexcept;      // a step with a trial, or with a save to compare
};

struct ReadOptions {
  bool allow_sheet = false;  // the start file carries --allow-sheet: the owner's word for this package
  bool allow_write = false;  // --allow-write: their word for the trials' three changes, and for the compare (O268)
};

[[nodiscard]] proto::Expected<JobFile, SchemaErrors> read_job(std::string_view text, const ReadOptions& options = {});

// A package's steps without a reading (Engine's K855, the owner's wish): what its tester does, one after another, for
// the same panel. The launcher alone reads it; it names nothing of the game and asks for no reading.
inline constexpr std::size_t kMaxPlace = 240;
inline constexpr std::uint32_t kMaxMinutes = 60;
struct PlayStep {
  std::string title;
  std::string where, task, should;  // the way there; what to do; what should happen (`where`, `do`, `should`)
  std::string button;               // the button's own words; empty: the panel's
  std::uint32_t minutes = 0;        // about how long it takes; 0: not said
  std::uint32_t wait_s = 0;         // > 0: a timed step, which ends by itself
  friend bool operator==(const PlayStep&, const PlayStep&) = default;
};
struct StepsFile {
  std::string id, what;
  std::vector<PlayStep> steps;
  std::string end_title, end_detail;  // [end], as in a job's file
};
[[nodiscard]] proto::Expected<StepsFile, SchemaErrors> read_steps(std::string_view text);

// "job-<id>": the job's folder inside the probe's, the only path a file has a say in.
[[nodiscard]] std::string folder_of(std::string_view id);
[[nodiscard]] bool is_job_id(std::string_view id) noexcept;

}  // namespace en::gal::job
