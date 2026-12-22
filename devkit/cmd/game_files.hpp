#pragma once
// The game's files by their paths, unpacked: an install and the player's own Oodle side by side. Used by one thread.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "en/dk/dcx.hpp"
#include "en/dk/install.hpp"

namespace en::dk::cmd {

class GameFiles {
 public:
  // Both must outlive it. `oodle` may be none: a packed file is then refused with NoOodle.
  GameFiles(const Install& game, Unpacker* oodle) noexcept : game_(&game), oodle_(oodle) {}

  [[nodiscard]] proto::Expected<Entry, Fault> find(std::string_view path) const { return game_->find(path); }
  // The whole file, unpacked where it is packed.
  [[nodiscard]] proto::Expected<std::vector<std::byte>, Fault> read(std::string_view path) const;
  // A file within a larger one, by its place there, unpacked where it is packed. Fewer bytes than that is Malformed.
  [[nodiscard]] proto::Expected<std::vector<std::byte>, Fault> read_inner(const Entry& entry, std::uint64_t at,
                                                                          std::uint64_t bytes) const;
  // A file that is already in memory, unpacked where it is packed.
  [[nodiscard]] proto::Expected<std::vector<std::byte>, Fault> opened(std::vector<std::byte> bytes) const;

 private:
  const Install* game_;
  Unpacker* oodle_;
};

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
