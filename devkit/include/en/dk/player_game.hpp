#pragma once
// The player's own game, opened by its executable's path for whatever goes on to read it: the install, the player's
// Oodle, and which build of the game it is. The library for DataPiler and the dashboard's reader open it here.
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

#include "en/dk/dcx.hpp"
#include "en/dk/fault.hpp"
#include "en/dk/install.hpp"
#include "en/dk/limits.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct PlayerGame {
  Install install;
  std::unique_ptr<Unpacker> oodle;     // none when the player's library can't be used
  std::optional<Fault> oodle_fault;    // and why
  std::optional<std::array<std::uint32_t, 4>> version;  // the executable's file version

  [[nodiscard]] std::size_t usable() const noexcept;  // archives without a fault
};

// Faults: open_file's for the executable, TooLarge, Malformed for what is no program; then open_game's and
// open_install's.
[[nodiscard]] proto::Expected<PlayerGame, Fault> open_player_game(const std::filesystem::path& executable,
                                                                  const Limits& limits = {});

}  // namespace en::dk
