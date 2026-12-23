#pragma once
// What the dashboard's reader asks of the system (proposal 0013 §13.2): its two pipes, fewer rights than it was started
// with, no crash dumps, and an end without delay.
#include <cstddef>
#include <span>
#include <string_view>

namespace en::dk::child {

// So that Windows writes no report and no dump of this process when it crashes: they would hold the archives' keys and
// the game's data. A crash still ends it, with a code of its own.
void no_crash_reports() noexcept;

// Gives up the right to write to the player's files, for the rest of the process's life (Windows' low integrity
// level). Whether the system says that it holds; never on another system.
[[nodiscard]] bool lower_rights() noexcept;

// Whether the standard input and output are pipes.
[[nodiscard]] bool has_pipes() noexcept;

// All of `into` from the standard input, or false once the other side has closed it, or written nothing in one call.
// Used by one thread.
[[nodiscard]] bool take(std::span<char> into) noexcept;
// All of `bytes` to the standard output, or false when nobody reads it any more. Used by one thread.
[[nodiscard]] bool give(std::string_view bytes) noexcept;

inline constexpr int kCrashed = 4;  // the code of a crash

// At once: no destructor, no other thread waited for. There is nothing to save.
[[noreturn]] void end(int code) noexcept;

}  // namespace en::dk::child
