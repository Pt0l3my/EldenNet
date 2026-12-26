#pragma once
// What the launcher says to the player (ARCH §4.7, §4.8): the errors E01 to E12 in their original wording, E13 to E17;
// the first-screen notices, and the explanation of a crash recorded in the last session (O71). Each error has an exit
// code of its own, 10 + its number, for scripts and the tests.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/launcher/join.hpp"
#include "en/proto/watch.hpp"

namespace en::launcher {

// E12 (part 12): GraceUI's pre-flight (ARCH §4.3), told in E08's manner, and the game starts all the same.
// E13 (2026-11-23, the owner's request): a test package's run (--expect-graceui) finds the game's GraceUI is not
// the one the package carries; the tester starts anyway, or closes and copies the package's GraceUI folder first.
// E14 (2026-12-24): the list of game builds beside the launcher is missing or damaged. E05 used to say so, and blamed
// the game's build for it.
// E15 (2026-12-25, O269; place.hpp): EldenNet.exe is not in the game's folder.
// E16 (2026-12-26, the owner's modded copy): Windows starts this copy of the game only as administrator. E09 said it with
// a bare number.
// E17 (2026-12-26, O271): a start of the player's own did not bring the chosen copy, so EldenNet joined no game.
enum class ErrorCode : std::uint8_t { E01 = 1, E02, E03, E04, E05, E06, E07, E08, E09, E10, E11, E12, E13, E14, E15, E16,
                                      E17 };

[[nodiscard]] constexpr int exit_code(ErrorCode e) noexcept { return 10 + static_cast<int>(e); }
[[nodiscard]] std::string error_id(ErrorCode e);  // "E01"
// What Windows' own number means when the game's process could not be made: E16 for 740 ("requires elevation"), else E09.
[[nodiscard]] ErrorCode start_failure(std::uint32_t windows_error) noexcept;
// E17's sentence: what came of the start file or program named `file` (join.hpp); nothing for JoinEnd::Game.
[[nodiscard]] std::string join_problem(JoinEnd end, std::string_view file, std::uint32_t code = 0);
// The error's text, its %s and %u filled from `s` and `code` where it has them.
// What mends a copy whose files of EldenNet's or GraceUI's are missing or spoiled (O271): the window's Launch installs
// what the unpacked folder carries, and repairs what is not whole.
inline constexpr std::string_view kPutBack =
    "Start EldenNet.exe in the folder you unpacked and press Launch: it puts back what is missing.";

[[nodiscard]] std::string error_text(ErrorCode e, std::string_view s = {}, std::uint32_t code = 0);
// E12's `code` where a file too many is all that is wrong: another download would not mend that.
inline constexpr std::uint32_t kDeleteThatFile = 1;
// E16's `code` where the player's own tick is what asks for an administrator: EldenNet can take it off.
inline constexpr std::uint32_t kTickToRemove = 1;
// The buttons an error offers besides closing: E01's "Open eldenring.exe…", E05's "Launch anyway (EldenNet stays
// inactive)" and E14's, the same, E07's "Continue without a backup", E10's "Start without EldenNet", E13's "Start
// anyway", E16's "Start as administrator", or with kTickToRemove "Turn it off and start". Empty for the others.
[[nodiscard]] std::string error_action(ErrorCode e, std::uint32_t code = 0);

// The first-screen notices (ARCH §4.8), shown on the first run and whenever their version changes. The dashboard's
// address, read from GraceUI's settings, joins them with GraceUI's pre-flight.
inline constexpr std::uint32_t kNoticesVersion = 1;
struct Notice {
  std::string title;
  std::string body;
};
[[nodiscard]] std::vector<Notice> notices();

// The read-only round (--read; Lodestar's step L5), told to the owner on the dev console in plain words, one line per
// step as it changes, beside the log's `read step=<word>`. Nothing is called. What the tester is to do, and the key
// that confirms it, is the task list's (tasks.hpp).
enum class ReadStep : std::uint8_t {
  Asked,           // the launcher asked EldenNet for the round before it loaded it
  Refused,         // the DLL is no probe build (or does not know --read), or EldenNet is off
  Reading,         // EldenNet reads the game's image as loaded, and names what it can at the title
  LoadSave,        // a first naming pass is done and some manager is still unnamed: load the save
  Done,            // every manager asked for is named
  Stopped,         // the round stopped early (a banner, or no first reading)
  ReportsClean,    // after the game: both files passed their check
  ReportsRefused,  // after the game: a file was refused by its check (a defect of ours)
  ReportsMissing,  // after the game: a file is missing
};
[[nodiscard]] const char* read_word(ReadStep s) noexcept;  // "asked", "refused", ..., "reports_missing"
// `named` of `of`: the managers named so far (LoadSave and Done).
// `tasks`: the round has tasks of the tester's (false: the foes watch, which has none, and says so).
[[nodiscard]] std::string read_text(ReadStep s, std::uint32_t named = 0, std::uint32_t of = 0, bool tasks = true);
// The step the console shows for EldenNet's answer, T1's state and the status's items (named, asked, passes).
[[nodiscard]] std::optional<ReadStep> read_step(proto::watch::ProbeRequest answer, proto::watch::InitState init,
                                                std::uint32_t named, std::uint32_t of, std::uint32_t passes) noexcept;
// Whether the round's draft table (lodestar-table.toml) holds only what such a table may: `[provenance]`,
// `[item.<label>]` and `key = value` lines of numbers, our own labels and fixed words. No path, no text, no byte run.
[[nodiscard]] bool table_text_clean(std::string_view text) noexcept;

// The step names E10 reports (ARCH §4.6).
inline constexpr std::string_view kStepAlloc = "VirtualAllocEx";
inline constexpr std::string_view kStepWrite = "WriteProcessMemory";
inline constexpr std::string_view kStepThread = "CreateRemoteThread";
inline constexpr std::string_view kStepWait = "LoadLibraryW wait";
inline constexpr std::string_view kStepLoad = "LoadLibraryW";
inline constexpr std::string_view kStepModule = "module check";
inline constexpr std::string_view kStepResume = "ResumeThread";

}  // namespace en::launcher
