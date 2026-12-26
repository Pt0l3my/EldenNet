// Whether a save carries a change made to the game's own sheets in memory (O268 b; docs/ops/spikes/2026-12-25-
// first-writes.md §3.4). The game's save holds a packed and sealed copy of those sheets. A trial changes one number
// of one row, lets the game save, and this tells whether that copy is still the one it was: "the same", "not the
// same", or that it could not be told. Nothing else of a save is looked at, kept or told: no size, no place, no byte.
//
// Pure, and by the bytes alone: the sealed copy is found as the longest stretch of a save in which every value of a
// byte comes about as often as any other, as only sealed or packed bytes do. A character's own part never looks so
// for long. So nothing about the file's layout has to be known or right.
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

enum class SavesTold : std::uint8_t { Same, NotTheSame, NotTold };
[[nodiscard]] SavesTold compare_sealed(std::span<const std::byte> before, std::span<const std::byte> after) noexcept;
// "the same", "not the same", "not told": all that a report, a log or the console ever says of it.
[[nodiscard]] std::string_view said(SavesTold told) noexcept;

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
  [[nodiscard]] SavesTold end(bool first);
  [[nodiscard]] bool saved() const noexcept { return saved_; }  // the game wrote one in the last step

 private:
  struct File {
    std::filesystem::path path;
    std::filesystem::file_time_type time{};
    std::uintmax_t size = 0;
    std::uint64_t since_ms = 0;
    bool fresh = false;  // written in this step and not read yet
  };
  void look(std::uint64_t now_ms, bool begins);
  bool read(File& file);

  std::filesystem::path root_;
  std::vector<File> files_;
  std::vector<std::byte> first_, last_;
  std::uint64_t next_ms_ = 0;
  bool open_ = false, saved_ = false, have_ = false;
};

// The same by a job's steps, as the launcher's list has them: the wait at the title is its first task, so the job's
// step n is task n + 1.
class StepSaves {
 public:
  StepSaves(std::filesystem::path saves_root, const gal::job::JobFile& job);

  // Task `task` is the current one from now on (told again for the same one, it changes nothing).
  void now(std::size_t task, std::uint64_t now_ms);
  void poll(std::uint64_t now_ms) { watch_.poll(now_ms); }
  // It ends: the word for the answers, or none where the step asks for no save.
  [[nodiscard]] std::string_view ends(std::size_t task);

 private:
  [[nodiscard]] gal::job::SaveLook asked(std::size_t task) const noexcept;

  SaveWatch watch_;
  std::vector<gal::job::SaveLook> steps_;
  bool steady_ = true;  // the copy stayed the same between two saves with nothing changed, where the job asks that
  std::size_t task_ = SIZE_MAX;
};

}  // namespace en::launcher
