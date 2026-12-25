#pragma once
// The game's files by their paths, unpacked: an install and the player's own Oodle side by side. Used by one thread.
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "en/dk/dcx.hpp"
#include "en/dk/fault.hpp"
#include "en/dk/install.hpp"
#include "en/dk/limits.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

class GameFiles {
 public:
  // Both must outlive it. `oodle` may be none: a packed file is then refused with NoOodle. `limits` holds what is
  // unpacked; what is stored, the install's own do.
  GameFiles(const Install& game, Unpacker* oodle, const Limits& limits = {}) noexcept
      : game_(&game), oodle_(oodle), limits_(limits) {}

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
  Limits limits_;
};

}  // namespace en::dk
