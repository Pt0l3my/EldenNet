#pragma once
// Opening the player's game for a command, and saying how that went.
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

#include "en/dk/dcx.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/install.hpp"

namespace en::dk::cmd {

// What a command needs of the player's game, and what its report says of it.
struct OpenGame {
  std::uint64_t file_bytes = 0;  // the executable's
  bool has_version = false;
  std::array<std::uint16_t, 4> file_version{};
  std::optional<Install> install;
  std::unique_ptr<Unpacker> oodle;
  std::optional<Fault> oodle_fault;  // why the player's library can't be used, if so
  std::uint32_t usable = 0;          // archives, of install->archives()
};
// Says on stderr why the game can't be read, and answers the exit code; 0 when it can.
[[nodiscard]] int open_the_game(const std::filesystem::path& executable, OpenGame& out);

}  // namespace en::dk::cmd
