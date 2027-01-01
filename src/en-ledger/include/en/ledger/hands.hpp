// The ledger's hands over the memory of the program they run in: the one place of EldenNet's that writes into the game's
// memory (tests/source_rules, OWN_WRITER). Windows alone; only a file of its own that eldennet.dll does not link may
// have them.
#pragma once

#include <cstdint>

#include "en/ledger/ledger.hpp"

namespace en::ledger {

class Process final : public Memory {
 public:
  [[nodiscard]] bool plain(std::uint64_t address, std::uint32_t size) noexcept override;
  [[nodiscard]] bool plain_around(std::uint64_t address, std::uint32_t size, std::uint64_t& from,
                                  std::uint64_t& to) noexcept override;
  [[nodiscard]] bool read(std::uint64_t address, std::uint32_t size, std::uint64_t& value) noexcept override;
  bool write(std::uint64_t address, std::uint32_t size, std::uint64_t value) noexcept override;
  [[nodiscard]] bool read_heading(std::uint64_t address, Heading& value) noexcept override;
  bool write_heading(std::uint64_t address, const Heading& value) noexcept override;
};

}  // namespace en::ledger
