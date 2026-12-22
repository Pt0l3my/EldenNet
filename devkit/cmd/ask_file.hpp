#pragma once
// Windows' own windows for choosing the game's executable and a folder. On another system none opens.
#include <filesystem>
#include <optional>

#include "say.hpp"

namespace en::dk::cmd {

struct Asked {
  std::optional<std::filesystem::path> path;
  // Why the window itself failed, by Windows' number; 0 when it was closed without a choice. Always set elsewhere.
  unsigned long error = 0;
};

[[nodiscard]] Asked ask_executable();
[[nodiscard]] Asked ask_folder();

// The choice; or none, with the reason said: `what` is what was to be chosen.
[[nodiscard]] std::optional<std::filesystem::path> asked(Asked answer, Word what);

}  // namespace en::dk::cmd
