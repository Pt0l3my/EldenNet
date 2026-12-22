#pragma once
#include <filesystem>

namespace en::dk::cmd {

// Whether a program of this file's name is running, by Windows' own list of them: its name alone is read, and the
// program itself is never opened. False on another system.
[[nodiscard]] bool is_running(const std::filesystem::path& executable);

}  // namespace en::dk::cmd
