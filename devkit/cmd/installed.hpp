#pragma once
// --installed: the game that EldenNet's launcher would start, found without a question. That is the one the launcher
// remembers (launcher.toml), else the one in Steam's libraries, by the launcher's own code. All of it is only read:
// launcher.toml, Steam's lists and Steam's folder in the registry. Nothing is written, and no window opens.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>

namespace en::dk::cmd {

inline constexpr int kNoGame = 8;  // the exit code when there is none

struct Installed {
  std::optional<std::filesystem::path> exe;
  bool remembered = false;    // it is the launcher's; else Steam's
  bool gone = false;          // the launcher remembers one that isn't there any more
  std::size_t libraries = 0;  // of Steam's, those searched
};

// `settings` is the folder of launcher.toml, `steam` Steam's own; either may be unknown.
[[nodiscard]] Installed find_installed(const std::optional<std::filesystem::path>& settings,
                                       const std::optional<std::filesystem::path>& steam);

// How a command was given its executable: by its path, by --ask or by --installed.
struct Given {
  std::optional<std::filesystem::path> exe;
  bool ask = false, installed = false;
  [[nodiscard]] int ways() const noexcept { return (exe ? 1 : 0) + (ask ? 1 : 0) + (installed ? 1 : 0); }
};

// Fills `exe` where it wasn't given: found for --installed, else asked for. 0, or the exit code, its reason said.
[[nodiscard]] int find_executable(Given& given);

}  // namespace en::dk::cmd
