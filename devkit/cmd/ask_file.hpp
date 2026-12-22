#pragma once
#include <filesystem>
#include <optional>

namespace en::dk::cmd {

// Windows' own file window, for one executable; nothing when it is closed without one, or on another system.
[[nodiscard]] std::optional<std::filesystem::path> ask_executable();

}  // namespace en::dk::cmd
