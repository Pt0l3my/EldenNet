#include "en/dk/recording.hpp"

#include <algorithm>
#include <bit>

#include "little.hpp"

namespace en::dk {
namespace {

constexpr std::uint64_t kLargest = 8ull << 20;
constexpr std::uint32_t kVorbisHead = 0x42;  // bytes of the "fmt " part that is known here

proto::Unexpected<Fault> malformed(std::uint64_t at, std::uint64_t value = 0, std::uint64_t bound = 0) {
  return proto::Unexpected{Fault{FaultKind::Malformed, at, value, bound}};
}

// The bits of a Vorbis packet, the lowest of each byte first. Past the end every bit is 0 and `right` is false.
struct Bits {
  little::Bytes bytes;
  std::uint64_t at = 0;
  bool right = true;

  std::uint32_t take(unsigned count) {
    if (at + count > std::uint64_t{bytes.size()} * 8) right = false;
    if (!right) return 0;
    std::uint32_t out = 0;
    for (unsigned i = 0; i < count; ++i, ++at) {
      const auto b = std::to_integer<std::uint32_t>(bytes[static_cast<std::size_t>(at / 8)]);
      out |= (b >> (at % 8) & 1u) << i;
    }
    return out;
  }
  void pass(std::uint64_t count) {
    right = right && at + count <= std::uint64_t{bytes.size()} * 8;
    if (right) at += count;
  }
  // A number that has to be below `bound`.
  std::uint32_t below(unsigned count, std::uint32_t bound) {
    const std::uint32_t n = take(count);
    right = right && n < bound;
    return n;
  }
};

void floors(Bits& in, std::uint32_t books) {
  const std::uint32_t parts = in.take(5);
  std::uint32_t classes[32] = {}, wide[16] = {}, count = 0;
  for (std::uint32_t p = 0; p < parts; ++p) classes[p] = in.take(4), count = std::max(count, classes[p] + 1);
  for (std::uint32_t c = 0; c < count; ++c) {
    wide[c] = in.take(3) + 1;
    const std::uint32_t sub = in.take(2);
    if (sub != 0) in.below(8, books);
    for (std::uint32_t k = 0; k < 1u << sub; ++k) in.below(8, books + 1);  // 0 for none, else a book's number and 1
  }
  in.take(2);
  const std::uint32_t range = in.take(4);
  for (std::uint32_t p = 0; p < parts; ++p) in.pass(std::uint64_t{wide[classes[p]]} * range);
}

void residues(Bits& in, std::uint32_t books) {
  in.below(2, 3);
  in.pass(24 + 24 + 24);
  const std::uint32_t classes = in.take(6) + 1;
  in.below(8, books);
  std::uint32_t used = 0;
  for (std::uint32_t c = 0; c < classes; ++c) {
    const std::uint32_t low = in.take(3), high = in.take(1) != 0 ? in.take(5) : 0;
    used += static_cast<std::uint32_t>(std::popcount(high * 8 + low));
  }
  for (std::uint32_t k = 0; in.right && k < used; ++k) in.below(8, books);
}

void mappings(Bits& in, std::uint32_t channels, std::uint32_t floor_count, std::uint32_t residue_count) {
  const std::uint32_t submaps = in.take(1) != 0 ? in.take(4) + 1 : 1;
  if (in.take(1) != 0) {
    const std::uint32_t steps = in.take(8) + 1;
    const auto each = static_cast<unsigned>(std::bit_width(channels - 1));
    for (std::uint32_t s = 0; in.right && s < steps; ++s) {
      const std::uint32_t a = in.below(each, channels), b = in.below(each, channels);
      in.right = in.right && a != b;
    }
  }
  in.below(2, 1);
  if (submaps > 1) {
    for (std::uint32_t c = 0; in.right && c < channels; ++c) in.below(4, submaps);
  }
  for (std::uint32_t s = 0; s < submaps; ++s) in.take(8), in.below(8, floor_count), in.below(8, residue_count);
}

// The books' packet, to its last bit.
bool books_read(little::Bytes packet, std::uint32_t channels) {
  Bits in{packet};
  const std::uint32_t books = in.take(8) + 1;
  for (std::uint32_t b = 0; b < books; ++b) in.below(10, kVorbisBooks);
  const std::uint32_t floor_count = in.take(6) + 1;
  for (std::uint32_t f = 0; in.right && f < floor_count; ++f) floors(in, books);
  const std::uint32_t residue_count = in.take(6) + 1;
  for (std::uint32_t r = 0; in.right && r < residue_count; ++r) residues(in, books);
  const std::uint32_t mapping_count = in.take(6) + 1;
  for (std::uint32_t m = 0; in.right && m < mapping_count; ++m) mappings(in, channels, floor_count, residue_count);
  const std::uint32_t modes = in.take(6) + 1;
  for (std::uint32_t m = 0; in.right && m < modes; ++m) in.take(1), in.below(8, mapping_count);
  return in.right && (in.at + 7) / 8 == packet.size();
}

}  // namespace

proto::Expected<Recording, Fault> read_recording(std::span<const std::byte> start, std::uint64_t whole) {
  if (little::begins(start, "RIFX")) return proto::Unexpected{Fault{FaultKind::Unsupported, 0, 0, 0}};
  if (!little::begins(start, "RIFF") || !little::fits(start, 0, 12) || !little::begins(start.subspan(8), "WAVE")) {
    return malformed(0);
  }
  Recording out;
  bool head = false;
  std::uint32_t a_second = 0, each = 0;  // bytes; and of a block, which Vorbis and Opus have none of
  for (std::uint64_t at = 12;;) {
    if (!little::fits(start, at, 8)) return malformed(at, start.size(), whole);
    const auto name = start.subspan(static_cast<std::size_t>(at), 4);
    const std::uint64_t from = at + 8, bytes = little::u32(start, at + 4);
    if (from > whole || bytes > whole - from) return malformed(at + 4, bytes, whole);
    if (little::begins(name, "data")) {
      if (!head) return malformed(at);
      out.data_at = from, out.data_bytes = bytes;
      break;
    }
    if (little::begins(name, "fmt ")) {
      if (head || bytes < 16 || !little::fits(start, from, bytes)) return malformed(at + 4, bytes, start.size());
      head = true;
      out.packing = little::u16(start, from), out.channels = little::u16(start, from + 2);
      out.rate = little::u32(start, from + 4);
      a_second = little::u32(start, from + 8), each = little::u16(start, from + 12);
      if (out.channels == 0 || out.channels > 255 || out.rate == 0) return malformed(from + 2, out.channels, 255);
      if (bytes >= 0x1c && each == 0) out.samples = little::u32(start, from + 0x18);
      if (out.packing == kVorbisPacking && bytes == kVorbisHead) {
        out.vorbis = Recording::Vorbis{little::u32(start, from + 0x28), little::u32(start, from + 0x2c),
                                       little::u16(start, from + 0x30), little::u8(start, from + 0x40),
                                       little::u8(start, from + 0x41)};
      }
    }
    at = from + bytes + bytes % 2;
  }
  // A packing with blocks of one length has as many bytes for each second.
  if (out.samples == 0 && each != 0 && a_second != 0) out.samples = out.data_bytes * out.rate / a_second;
  return out;
}

proto::Expected<std::uint32_t, Fault> check_recording(std::span<const std::byte> whole, const Recording& r) {
  if (!r.vorbis) return proto::Unexpected{Fault{FaultKind::Unsupported, 0, r.packing, kVorbisPacking}};
  if (whole.size() > kLargest) return proto::Unexpected{Fault{FaultKind::TooLarge, 0, whole.size(), kLargest}};
  if (!little::fits(whole, r.data_at, r.data_bytes)) return malformed(r.data_at, r.data_bytes, whole.size());
  const Recording::Vorbis& v = *r.vorbis;
  const auto data = whole.subspan(static_cast<std::size_t>(r.data_at), static_cast<std::size_t>(r.data_bytes));
  if (v.small_block < 6 || v.small_block > v.large_block || v.large_block > 13) {
    return malformed(r.data_at, v.large_block, 13);
  }
  if (!little::fits(data, v.books_at, 2)) return malformed(r.data_at, v.books_at, data.size());
  const std::uint64_t books = std::uint64_t{v.books_at} + 2;
  const std::uint32_t books_bytes = little::u16(data, v.books_at);
  if (books + books_bytes != v.first_at || !little::fits(data, books, books_bytes)) {
    return malformed(r.data_at + v.books_at, books_bytes, v.first_at);
  }
  if (!books_read(data.subspan(static_cast<std::size_t>(books), books_bytes), r.channels)) {
    return malformed(r.data_at + books, books_bytes);
  }
  std::uint32_t packets = 0;
  for (std::uint64_t at = v.first_at; at < data.size(); ++packets) {
    if (!little::fits(data, at, 2)) return malformed(r.data_at + at, data.size() - at, 2);
    const std::uint32_t bytes = little::u16(data, at);
    if (bytes > v.largest || !little::fits(data, at + 2, bytes)) return malformed(r.data_at + at, bytes, v.largest);
    at += 2 + std::uint64_t{bytes};
  }
  return packets;
}

}  // namespace en::dk
