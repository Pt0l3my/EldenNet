#pragma once
// A package's test steps on their way from the launcher into the game's own picture (O265; WHY§1958, §1984): the
// launcher keeps the list, its keys and its answers, and writes here what its panel says now; EldenNet draws the same
// words through GraceUI, over GraceUI's menu, and says when a frame last had them in it. While it does, the launcher's
// own window rests; where it does not (no GraceUI, another mod's picture, the game not in front), the window stands as
// before. One shared section for a game's process, made by the launcher only where it runs a list. The words of a list
// pass here and those of a note while the tester writes it, from one program of theirs to the other: neither side
// logs them, and no path, no name of the player's and no key's state goes this way.
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace en::proto::steps {

inline constexpr std::uint32_t kMagic = 0x53534E45u;  // "ENSS"
inline constexpr std::uint32_t kVersion = 2;  // 2: the note's box, what was gathered, the side
inline constexpr std::wstring_view kSharePrefix = L"Local\\EldenNet.Steps.";  // then the game's process id
inline constexpr std::size_t kShareSize = 16384;  // four pages
inline constexpr std::size_t kHeadSize = 64;
inline constexpr std::size_t kTextMax = kShareSize - kHeadSize;
inline constexpr std::uint64_t kQuietMs = 5000;  // the launcher silent for so long is gone, and its list with it
inline constexpr float kNoteEms = 24.0f;  // a line of the note's box, in sizes of its letters: both sides break by it
inline constexpr std::uint64_t kFreshMs = 1000;  // a frame with the list in it, no older: the list is in the picture

// How a row stands: to come, under way, done as it should be, gone wrong, or skipped.
enum class Sign : std::uint8_t { Later, Now, Done, Wrong, Skipped };
struct Row {
  std::string title;
  std::string timer;  // "0:42", "2:41 left"; may be empty
  Sign sign = Sign::Later;
  std::string said = {};  // of a done step: what the round gathered of it; may be empty

  friend bool operator==(const Row&, const Row&) = default;
};
// A place in a note: the line, and how many letters of it stand before.
struct Place {
  std::uint32_t line = 0;
  std::uint32_t letter = 0;

  friend auto operator<=>(const Place&, const Place&) = default;
};
// The note the tester writes now (the owner, 2026-12-27: the box is to be the list's own). The launcher's own field has
// the keyboard, unseen, and does the editing; this is how it stands, and the list draws it.
struct Typing {
  std::string heading;             // what is asked, and which keys end it
  std::vector<std::string> lines;  // the words so far, broken where the field breaks them; no word yet: one empty line
  Place from;                      // what is marked: from here ...
  Place to;                        // ... to here, where the caret stands. The same place twice: nothing is
  bool live = false;               // the keys go into it now; else another window has them

  friend bool operator==(const Typing&, const Typing&) = default;
};
struct View {
  std::string heading;    // "EldenNet: step 4 of 13"
  std::vector<Row> rows;  // the whole list; none: nothing to show
  std::vector<std::string> words;  // what the step under way asks for, a paragraph each
  std::string brief;      // the same without what the tester has found by now, for the strip over the menu
  std::vector<std::string> keys;  // which key says what, the confirming one first: "As it should be: Pause"
  std::string foot;       // a line for the run as a whole; may be empty
  std::string note;       // the line about notes; may be empty
  std::string question;   // what the round asks about a step, which a note answers; may be empty
  std::string said;       // what the tester's key has just done ("Picture kept."), for a few seconds; may be empty
  bool left = false;      // the list stands at the screen's left
  std::optional<Typing> typing;

  // Nothing to draw. Past a list's end a note and what a key has just done still come, without the steps.
  [[nodiscard]] bool empty() const noexcept { return rows.empty() && !typing && said.empty(); }
  friend bool operator==(const View&, const View&) = default;
};

// The view as the section carries it: a line for each part, its first letter saying which. A line break inside a part
// becomes a space, and what goes past kTextMax is cut at a line's end. from_text takes any text: a line of an unknown
// letter is passed over, and text without a row is an empty view.
[[nodiscard]] std::string to_text(const View& v);
[[nodiscard]] View from_text(std::string_view text);

struct Share {
  std::atomic<std::uint32_t> magic;  // kMagic, written last by the launcher
  std::uint32_t version;
  std::uint32_t size;
  std::uint32_t game_pid;
  std::atomic<std::uint32_t> turn;    // the launcher's: odd while it writes the words, two more with each text
  std::atomic<std::uint32_t> length;  // the text's bytes
  std::atomic<std::uint32_t> away;    // the launcher's: a picture is being taken, and the list is not to be in it
  std::atomic<std::uint32_t> gone;    // EldenNet's: the frames without the list since `away` was asked
  std::atomic<std::uint64_t> beat_ms;   // the launcher's last turn, in mono milliseconds (QPC)
  std::atomic<std::uint64_t> drawn_ms;  // EldenNet's: the last frame with the list in it, on the same clock
  std::atomic<std::uint32_t> pause_held;  // the launcher's: it holds the Pause key, and keeps it while the list runs
  std::atomic<std::uint32_t> box;  // EldenNet's: 1 while the list it handed over last had the note's box in it
  std::atomic<std::uint32_t> elsewhere;  // the launcher's: 1 while another window than the game's is the one in front
  std::array<std::atomic<std::uint32_t>, 1> spare;
  std::array<std::atomic<std::uint32_t>, kTextMax / 4> words;
};
static_assert(offsetof(Share, words) == kHeadSize && sizeof(Share) == kShareSize);
static_assert(std::atomic<std::uint32_t>::is_always_lock_free && std::atomic<std::uint64_t>::is_always_lock_free);

void prepare(Share& s, std::uint32_t game_pid) noexcept;  // the launcher's, on a section of zeros
[[nodiscard]] bool valid(const Share& s) noexcept;
// The launcher's: `text` in the section (at most kTextMax of it); one writer.
void put(Share& s, std::string_view text) noexcept;
// EldenNet's: the text, if it is another than the one `seen` was given for and nobody is writing it now.
[[nodiscard]] std::optional<std::string> take(const Share& s, std::uint32_t& seen);
// Whether a frame no older than kFreshMs had the list in it.
[[nodiscard]] bool in_picture(const Share& s, std::uint64_t now_ms) noexcept;

}  // namespace en::proto::steps
