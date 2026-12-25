#pragma once
// Where EldenNet lies on the player's PC (O269; proposal 0019). Installed, there is one program beside the game,
// `Game\EldenNet.exe`, and everything else of EldenNet's is in `Game\EldenNet\`; the player's own files are in `user\`
// there, and every log in `logs\`, the records of crashes below it (the owner, 2026-12-25); no package holds either.
// EldenNet's DLL follows the same rule by itself: `user` and `logs` beside it (src/eldennet/win/platform.cpp). In a
// build's own folder and in a research package (--read, --spike), which may lie anywhere, the launcher and
// eldennet.dll lie side by side, and what a round writes is in that folder's own `user\` and `logs\`.
//
// Until 0.1.0-prealpha.11 the player's files were in %APPDATA%\EldenNet. They are moved once, after asking: all of them
// copied, each copy held against its original, the new folder put in place by one rename, and only then the old one
// removed. Whatever stops it part way leaves the old files whole, and the next start asks again.
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace en::launcher {

inline constexpr const char* kHomeName = "EldenNet";      // the folder beside EldenNet.exe
inline constexpr const char* kUserName = "user";          // the player's own files, in it
inline constexpr const char* kLogsName = "logs";          // the logs, in it; and in them:
inline constexpr const char* kCrashesName = "crashes";
inline constexpr const char* kProgramName = "EldenNet.exe";
inline constexpr const char* kIncomingName = "user.moving";  // the copy, until it is whole and checked

// The folder that holds eldennet.dll, gal\ and the rest: `EldenNet\` below the launcher's own where it holds
// eldennet.dll, else the launcher's own.
[[nodiscard]] std::filesystem::path home_of(const std::filesystem::path& exe_dir);

// True when a file can be made in `dir` (which is made when missing), and removed again.
[[nodiscard]] bool can_write_in(const std::filesystem::path& dir);

// Whether there is something to move: `old` holds a file, and `user` holds neither settings nor memories yet (logs
// alone don't count: a start that was refused leaves some).
[[nodiscard]] bool worth_moving(const std::filesystem::path& old, const std::filesystem::path& user);

enum class MoveStep : std::uint8_t {
  Moved,    // all of it is in the new place, and the old folder is gone
  OldLeft,  // all of it is in the new place; something of the old folder could not be removed
  NoRoom,   // too little room on the game's drive: nothing was changed
  Failed,   // a copy failed, or differs from its original: the old files are whole, and nothing is in the new place
};
[[nodiscard]] const char* to_string(MoveStep s) noexcept;  // "moved", "old_left", "no_room", "failed"

struct MoveReport {
  MoveStep step = MoveStep::Failed;
  std::uint64_t files = 0;
  std::uint64_t bytes = 0;
  const char* failed_at = "";  // with Failed: "list", "copy", "check", "place" (never a path)
};

// Moves what `old` holds to `user`. Both are EldenNet's own folders.
[[nodiscard]] MoveReport move_user_files(const std::filesystem::path& old, const std::filesystem::path& user);

// The logs of a version before are below the player's folder, with `crashes` beside them: each file to `logs`, or
// `logs\crashes`. Where a file of its name is there, it is `<name>.former` and its ending. How many stayed behind.
std::size_t settle_logs(const std::filesystem::path& user, const std::filesystem::path& logs);

// A folder or file of EldenNet's as a sentence names it: "Game\EldenNet\user\probe", or, once the program has said that
// it lies in a package of its own (set at the start, once), "user\probe in this package's folder".
void lies_in_a_package(bool yes) noexcept;
[[nodiscard]] std::string in_user(std::string_view name);
[[nodiscard]] std::string in_logs(std::string_view name);

// What the player is asked and told, by the new place in words ("Game\EldenNet\user"), never by a full path.
[[nodiscard]] std::string move_question();
[[nodiscard]] std::string move_action();  // the button that says yes
[[nodiscard]] std::string move_text(const MoveReport& r);

// Unpacked somewhere else: the sentence that names the folder to unpack into, when it was found.
[[nodiscard]] std::string wrong_place_text(const std::optional<std::string>& game_folder);
// The same for a download unpacked into a folder of its own inside the game's, as Windows does by default.
[[nodiscard]] std::string one_up_text();

}  // namespace en::launcher
