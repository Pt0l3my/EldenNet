#pragma once
// Joining a game that a start file or program of the player's own begins (O271; proposal 0020 §4): what the launcher
// makes of each process it sees and of the time that passes. Portable; src/win/join.cpp starts the file and looks.
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace en::launcher {

enum class JoinEnd : std::uint8_t {
  Game,        // the chosen copy came up
  OtherCopy,   // the game came up, and it is another copy than the chosen one: EldenNet stays out of it
  AntiCheat,   // the anti-cheat's own starter came up: EldenNet stays out
  NoGame,      // the start file ended, and no game came up
  NotStarted,  // Windows would not start the file
  NotReady,    // the game came up and ended, or never got as far as its libraries
  Closed,      // the game came up, and Windows doesn't let EldenNet near it
  Stopped,     // the player pressed Cancel: whatever the file began goes on without EldenNet
};
[[nodiscard]] std::string_view to_string(JoinEnd e) noexcept;  // the log's word

struct JoinLimits {
  std::uint64_t after_end_ms = 45000;  // once nothing the file began runs any more: Steam may still bring the game
  std::uint64_t at_most_ms = 1200000;  // a loader's own window may wait for the player; not for ever
};

class JoinLook {
 public:
  // `exe` the chosen copy's program; `before` the processes that ran already, which are nobody's start.
  JoinLook(std::filesystem::path exe, std::vector<std::uint32_t> before, JoinLimits limits = {});

  // A process that runs: its number, its file's name, and its file where Windows tells it.
  struct Seen {
    std::uint32_t pid = 0;
    std::string name;
    std::optional<std::filesystem::path> file;
  };
  // Whether it is worth asking Windows for the file: the game's name or the anti-cheat's, and not looked at before.
  [[nodiscard]] bool asks(std::uint32_t pid, std::string_view name) const;
  // What this process ends the look with, if anything. A game whose file can't be read is `Closed`.
  std::optional<JoinEnd> saw(const Seen& p);
  // The time since the start, and whether anything the file began still runs.
  std::optional<JoinEnd> at(std::uint64_t now_ms, bool runs);

  [[nodiscard]] std::uint32_t pid() const { return pid_; }  // the game's, once one came up

 private:
  std::filesystem::path exe_;
  std::string name_;
  std::vector<std::uint32_t> known_;
  JoinLimits limits_;
  std::optional<std::uint64_t> ended_ms_;
  std::uint32_t pid_ = 0;
};

// How a start file is handed to Windows: a .bat or .cmd through its own interpreter, by its name in its own folder, a
// program as it is. `line` is the whole command line.
struct StarterCall {
  bool interpreter = false;
  std::wstring line;
};
[[nodiscard]] StarterCall starter_call(const std::filesystem::path& file, const std::vector<std::string>& args);
// One argument quoted as the C runtime's command-line parser reads it back.
[[nodiscard]] std::wstring quoted_argument(std::wstring_view arg);

}  // namespace en::launcher
