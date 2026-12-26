#include "en/dk/recording.hpp"

#include "little.hpp"
#include "recording_packets.hpp"

namespace en::dk {
namespace {

constexpr std::uint64_t kLargest = 8ull << 20;
constexpr std::uint32_t kVorbisHead = 0x42;  // bytes of the "fmt " part that is known here

proto::Unexpected<Fault> malformed(std::uint64_t at, std::uint64_t value = 0, std::uint64_t bound = 0) {
  return proto::Unexpected{Fault{FaultKind::Malformed, at, value, bound}};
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

proto::Expected<RecordingPackets, Fault> split_recording(std::span<const std::byte> whole, const Recording& r) {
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
  RecordingPackets out;
  out.books = data.subspan(static_cast<std::size_t>(books), books_bytes);
  if (!read_set_up(out.books, r.channels, out.set_up)) {
    return malformed(r.data_at + books, books_bytes);
  }
  for (std::uint64_t at = v.first_at; at < data.size();) {
    if (!little::fits(data, at, 2)) return malformed(r.data_at + at, data.size() - at, 2);
    const std::uint32_t bytes = little::u16(data, at);
    if (bytes > v.largest || !little::fits(data, at + 2, bytes)) return malformed(r.data_at + at, bytes, v.largest);
    out.sound.push_back(data.subspan(static_cast<std::size_t>(at) + 2, bytes));
    at += 2 + std::uint64_t{bytes};
  }
  return out;
}

proto::Expected<std::uint32_t, Fault> check_recording(std::span<const std::byte> whole, const Recording& r) {
  const auto packets = split_recording(whole, r);
  if (!packets) return proto::Unexpected{packets.error()};
  return static_cast<std::uint32_t>(packets->sound.size());
}

}  // namespace en::dk
