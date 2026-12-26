#include "vorbis_set_up.hpp"

#include <algorithm>
#include <bit>

#include "en/dk/recording.hpp"
#include "little.hpp"

namespace en::dk {
namespace {

// The bits of a Vorbis packet, the lowest of each byte first. Past the end every bit is 0 and `right` is false.
struct Walk {
  little::Bytes packet;
  SetUpTaker* taker;
  std::uint64_t at = 0;
  bool right = true;

  // One that the plain head has in another form.
  std::uint32_t own(unsigned count) {
    if (at + count > std::uint64_t{packet.size()} * 8) right = false;
    if (!right) return 0;
    std::uint32_t out = 0;
    for (unsigned i = 0; i < count; ++i, ++at) {
      const auto b = std::to_integer<std::uint32_t>(packet[static_cast<std::size_t>(at / 8)]);
      out |= (b >> (at % 8) & 1u) << i;
    }
    return out;
  }
  // One that the plain head has and this packet leaves out.
  void plain(std::uint32_t n, unsigned count) {
    if (right && taker != nullptr) taker->bits(n, count);
  }
  std::uint32_t take(unsigned count) {
    const std::uint32_t n = own(count);
    plain(n, count);
    return n;
  }
  // A number that has to be below `bound`.
  std::uint32_t below(unsigned count, std::uint32_t bound) {
    const std::uint32_t n = take(count);
    right = right && n < bound;
    return n;
  }

  void book() {
    const std::uint32_t n = own(10);
    right = right && n < kVorbisBooks;
    if (right && taker != nullptr) taker->book(n);
  }

  void floors(std::uint32_t books) {
    plain(1, 16);  // the second of Vorbis's two kinds
    const std::uint32_t parts = take(5);
    std::uint32_t classes[32] = {}, wide[16] = {}, count = 0;
    for (std::uint32_t p = 0; p < parts; ++p) classes[p] = take(4), count = std::max(count, classes[p] + 1);
    for (std::uint32_t c = 0; c < count; ++c) {
      wide[c] = take(3) + 1;
      const std::uint32_t sub = take(2);
      if (sub != 0) below(8, books);
      for (std::uint32_t k = 0; k < 1u << sub; ++k) below(8, books + 1);  // 0 for none, else a book's number and 1
    }
    take(2);
    const std::uint32_t range = take(4);
    for (std::uint32_t p = 0; p < parts; ++p) {
      for (std::uint32_t k = 0; right && k < wide[classes[p]]; ++k) take(range);
    }
  }

  void residues(std::uint32_t books) {
    const std::uint32_t kind = own(2);
    right = right && kind < 3;
    plain(kind, 16);
    take(24), take(24), take(24);
    const std::uint32_t classes = take(6) + 1;
    below(8, books);
    std::uint32_t used = 0;
    for (std::uint32_t c = 0; c < classes; ++c) {
      const std::uint32_t low = take(3), high = take(1) != 0 ? take(5) : 0;
      used += static_cast<std::uint32_t>(std::popcount(high * 8 + low));
    }
    for (std::uint32_t k = 0; right && k < used; ++k) below(8, books);
  }

  void mappings(std::uint32_t channels, std::uint32_t floor_count, std::uint32_t residue_count) {
    plain(0, 16);
    const std::uint32_t submaps = take(1) != 0 ? take(4) + 1 : 1;
    if (take(1) != 0) {
      const std::uint32_t steps = take(8) + 1;
      const auto each = static_cast<unsigned>(std::bit_width(channels - 1));
      for (std::uint32_t s = 0; right && s < steps; ++s) {
        const std::uint32_t a = below(each, channels), b = below(each, channels);
        right = right && a != b;
      }
    }
    below(2, 1);
    if (submaps > 1) {
      for (std::uint32_t c = 0; right && c < channels; ++c) below(4, submaps);
    }
    for (std::uint32_t s = 0; s < submaps; ++s) take(8), below(8, floor_count), below(8, residue_count);
  }
};

}  // namespace

bool read_set_up(std::span<const std::byte> packet, std::uint32_t channels, SetUp& out, SetUpTaker* taker) {
  Walk in{packet, taker};
  const std::uint32_t books = in.take(8) + 1;
  for (std::uint32_t b = 0; in.right && b < books; ++b) in.book();
  in.plain(0, 6), in.plain(0, 16);  // one time, of no use
  const std::uint32_t floor_count = in.take(6) + 1;
  for (std::uint32_t f = 0; in.right && f < floor_count; ++f) in.floors(books);
  const std::uint32_t residue_count = in.take(6) + 1;
  for (std::uint32_t r = 0; in.right && r < residue_count; ++r) in.residues(books);
  const std::uint32_t mapping_count = in.take(6) + 1;
  for (std::uint32_t m = 0; in.right && m < mapping_count; ++m) in.mappings(channels, floor_count, residue_count);
  const std::uint32_t modes = in.take(6) + 1;
  out.modes.clear();
  for (std::uint32_t m = 0; in.right && m < modes; ++m) {
    out.modes.push_back(in.take(1) != 0);
    in.plain(0, 16), in.plain(0, 16);  // the window's kind and the transform's
    in.below(8, mapping_count);
  }
  in.plain(1, 1);
  return in.right && (in.at + 7) / 8 == packet.size();
}

}  // namespace en::dk
