#pragma once
// The books' packet of a Vorbis recording as the game's sound engine has it (en/dk/recording.hpp), gone through bit by
// bit. A plain Vorbis stream has the same in its third head, with the books written out and some numbers more that are
// always the same: whoever wants that head gets both, in its order.
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace en::dk {

class SetUpTaker {
 public:
  virtual ~SetUpTaker() = default;
  virtual void bits(std::uint32_t n, unsigned count) = 0;  // the lowest first
  virtual void book(std::uint32_t number) = 0;             // below kVorbisBooks
};

struct SetUp {
  std::vector<bool> modes;  // of each, whether its block is the large one
};

// False when the packet doesn't end with its last bit, or a number in it can't be. What a taker had till then is void.
[[nodiscard]] bool read_set_up(std::span<const std::byte> packet, std::uint32_t channels, SetUp& out,
                               SetUpTaker* taker = nullptr);

}  // namespace en::dk
