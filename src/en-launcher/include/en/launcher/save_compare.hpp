// Whether a save carries a change made to the game's own sheets in memory (O268 b; docs/ops/spikes/2026-12-25-
// first-writes.md §3.4). The game's save holds a packed and sealed copy of those sheets. A trial changes one number
// of one row, lets the game save, and this tells whether that copy is still the one it was: "the same", "not the
// same", or that it could not be told. Nothing else of a save is looked at, kept or told: no size, no place, no byte.
//
// Pure, and by the bytes alone: the sealed copy is found as the longest stretch of a save in which every value of a
// byte comes about as often as any other, as only sealed or packed bytes do. A character's own part never looks so
// for long. So nothing about the file's layout has to be known or right. Where no stretch is long enough, or two are
// alike, the sealed blocks are held against each other one by one, wherever they lie.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "en/gal/job_file.hpp"

namespace en::launcher {

inline constexpr std::size_t kSealedBlock = 4096;            // looked at as a whole
inline constexpr std::size_t kSealedLeast = 512 * 1024;      // a shorter stretch is not the sheets' copy
inline constexpr std::size_t kSaveMost = 64 * 1024 * 1024;   // a larger file is not read

// Where the sealed copy lies in a save; nothing where no stretch is long enough or a second one is as long.
struct SealedPart {
  std::size_t at = 0, size = 0;
  friend constexpr bool operator==(const SealedPart&, const SealedPart&) = default;
};
[[nodiscard]] std::optional<SealedPart> find_sealed(std::span<const std::byte> save) noexcept;
// The longest stretch of a save that looks sealed, however short, and whether a second one is as long: what the log
// tells where no part was found.
struct Longest {
  SealedPart part;
  bool twice = false;
};
[[nodiscard]] Longest longest_sealed(std::span<const std::byte> save) noexcept;

// The same by blocks: how many of a save's look sealed, how many of all differ between the two, and how many of those
// look sealed in both.
struct BlocksApart {
  std::size_t sealed = 0, apart = 0, apart_sealed = 0;
  friend constexpr bool operator==(const BlocksApart&, const BlocksApart&) = default;
};
[[nodiscard]] BlocksApart blocks_apart(std::span<const std::byte> before, std::span<const std::byte> after) noexcept;

enum class SavesTold : std::uint8_t { Same, NotTheSame, NotTold };
[[nodiscard]] SavesTold compare_sealed(std::span<const std::byte> before, std::span<const std::byte> after) noexcept;
// "the same", "not the same", "not told": all that a report, a log or the console ever says of it.
[[nodiscard]] std::string_view said(SavesTold told) noexcept;

// Why a step's word is what it is, for the launcher's log, in numbers alone (round 57: "not told" four times, and
// nothing said whether the game had saved at all).
struct SaveFacts {
  std::uint32_t files = 0;      // save files met under the root
  bool wrote = false;           // the game wrote one of them in the step
  bool read = false;            // its last one was read whole
  bool first = false;           // there is a first step's save to hold it against (or this is it)
  std::size_t sealed_kb = 0;    // the longest sealed stretch of the step's save
  bool twice = false;           // and another one as long
  bool moved = false;           // it lies elsewhere than the first save's
  bool unseen = false;          // its time did not move: found by its bytes as the step ended
  std::uint32_t failed = 0;     // times that a written one could not be read
  BlocksApart blocks;           // against the first (of the first: its sealed ones alone)
};

// The saves of a trial's steps, as the launcher watches them while the game runs. A step that asks for one begins with
// the save files as they stand; the last of them that the game writes before the step ends is the step's save. It is
// read as soon as its size and time have stood still for a moment, into memory alone, and only ever read. The first
// step's is kept to compare with; of the others only the word is.
class SaveWatch {
 public:
  static constexpr std::uint64_t kEveryMs = 200, kStillMs = 400;

  explicit SaveWatch(std::filesystem::path saves_root) : root_(std::move(saves_root)) {}

  void begin(std::uint64_t now_ms);
  void poll(std::uint64_t now_ms);
  // The step ends. `first`: its save is kept, and the word is "the same" once there is one. NotTold where the game
  // wrote none in the step, or it could not be read, or there is no first.
  [[nodiscard]] SavesTold end(bool first, std::uint64_t now_ms);
  [[nodiscard]] bool saved() const noexcept { return saved_; }  // the game wrote one in the last step
  [[nodiscard]] std::uint64_t saved_ms() const noexcept { return saved_ms_; }  // when the step's save was first seen
  [[nodiscard]] const SaveFacts& facts() const noexcept { return facts_; }     // of the last step that ended
  // While a step is open: whether a save of it has been seen and read.
  [[nodiscard]] bool open() const noexcept { return open_; }
  [[nodiscard]] bool have() const noexcept { return have_; }

 private:
  struct File {
    std::filesystem::path path;
    std::filesystem::file_time_type time{};
    std::uintmax_t size = 0;
    std::uint64_t since_ms = 0;
    bool fresh = false;  // written in this step and not read yet
    std::uint64_t mark = 0;  // of its bytes as the step began
  };
  void look(std::uint64_t now_ms, bool begins);
  bool read(File& file);
  std::uint64_t saved_ms_ = 0;

  std::filesystem::path root_;
  std::vector<File> files_;
  std::vector<std::byte> first_, last_;
  std::uint64_t next_ms_ = 0;
  std::uint64_t begun_ms_ = 0;
  std::uint32_t failed_ = 0;
  bool open_ = false, saved_ = false, have_ = false;
  SaveFacts facts_;
};

// The same by a job's steps, as the launcher's list has them: the wait at the title is its first task, so the job's
// step n is task n + 1.
//
// A save that the game wrote while nothing was changed says nothing of a change, however alike it is: the tester's End
// key puts the change back at once, its time may be over, or it never took. So the word of a step with a change counts
// only where EldenNet said that the change stood in the game, from well before the step's save was seen until well after
// it or to the step's end.
class StepSaves {
 public:
  static constexpr std::uint64_t kBeforeMs = 1000, kAfterMs = 2000;

  StepSaves(std::filesystem::path saves_root, const gal::job::JobFile& job);

  // Task `task` is the current one from now on (told again for the same one, it changes nothing).
  void now(std::size_t task, std::uint64_t now_ms);
  // Whether EldenNet says that a change stands in the game (watch.hpp's change_stands), at each of the launcher's turns.
  void change(bool stands, std::uint64_t now_ms) noexcept;
  void poll(std::uint64_t now_ms) { watch_.poll(now_ms); }
  // The panel's last line while a step waits for a save: whether the game has written it. Empty at any other step.
  [[nodiscard]] std::string_view line() const noexcept;
  // It ends: the word for the answers, or none where the step asks for no save.
  [[nodiscard]] std::string_view ends(std::size_t task, std::uint64_t now_ms);
  // Why, of the step that ended last with a word; and whether its change stood as the game saved (true where the step
  // has none).
  [[nodiscard]] const SaveFacts& facts() const noexcept { return watch_.facts(); }
  [[nodiscard]] bool stood_then() const noexcept { return stood_then_; }

 private:
  [[nodiscard]] gal::job::SaveLook asked(std::size_t task) const noexcept;
  [[nodiscard]] bool stood(std::uint64_t save_ms) const noexcept;

  SaveWatch watch_;
  bool stands_ = false, stood_ = false;       // the change now, and whether there has been one
  std::uint64_t rose_ms_ = 0, fell_ms_ = 0;   // of the last one
  std::vector<gal::job::SaveLook> steps_;
  bool stood_then_ = true;
  bool steady_ = true;  // the copy stayed the same between two saves with nothing changed, where the job asks that
  std::size_t task_ = SIZE_MAX;
};

}  // namespace en::launcher
