#pragma once
// Where EldenNet lies on the player's PC (O269; proposal 0019). Installed, there is one program beside the game,
// `Game\EldenNet.exe`, and everything else of EldenNet's is in `Game\EldenNet\`. The player's own files (settings,
// memories, voices, logs) are in `%APPDATA%\EldenNet`, as they always were: whoever removes the game keeps them. In a
// build's own folder and in a research package (--read, --spike), which may lie anywhere, the launcher and eldennet.dll
// lie side by side.
#include <filesystem>
#include <optional>
#include <string>

namespace en::launcher {

inline constexpr const char* kHomeName = "EldenNet";  // the folder beside EldenNet.exe

// The folder that holds eldennet.dll, gal\ and the rest: `EldenNet\` below the launcher's own where it holds
// eldennet.dll, else the launcher's own.
[[nodiscard]] std::filesystem::path home_of(const std::filesystem::path& exe_dir);

// Unpacked somewhere else: the sentence that names the folder to unpack into, when it was found.
[[nodiscard]] std::string wrong_place_text(const std::optional<std::string>& game_folder);
// The same for a download unpacked into a folder of its own inside the game's, as Windows does by default.
[[nodiscard]] std::string one_up_text();

}  // namespace en::launcher
