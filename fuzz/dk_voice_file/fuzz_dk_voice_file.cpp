// The player's own sound files (en/dk/voice_file.hpp) with dr_mp3, libogg and libvorbis behind them, over arbitrary bytes.
// Windows' decoder is a stand-in that gives its packets on as if they were the sound, in pieces of odd lengths. An Ogg's
// pages get the sums they should have, or a changed one would never be read further than its head.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <span>
#include <vector>

#include "en/dk/voice_file.hpp"

namespace {

using namespace en::dk;

void check(bool right) {
  if (!right) std::abort();
}

std::optional<Fault> decoder(const WmaPackets& p, const TakeSamples& take) {
  check(p.each != 0 && p.packets.size() % p.each == 0 && p.channels != 0 && p.channels <= kMostChannelsRead);
  if (p.format == 0x162) return Fault{.kind = FaultKind::Unsupported};
  std::vector<std::int16_t> all(p.packets.size() / 2);
  if (!all.empty()) std::memcpy(all.data(), p.packets.data(), all.size() * 2);
  for (std::span<const std::int16_t> rest(all); !rest.empty();) {
    const std::size_t some = std::min<std::size_t>(rest.size(), 1'021);
    if (!take(rest.first(some))) break;
    rest = rest.subspan(some);
  }
  return std::nullopt;
}

std::vector<std::uint8_t> with_sums(std::span<const std::uint8_t> file) {
  std::vector<std::uint8_t> out(file.begin(), file.end());
  for (std::size_t at = 0; out.size() - at >= 27 && std::memcmp(out.data() + at, "OggS", 4) == 0;) {
    const std::size_t laces = out[at + 26];
    std::size_t size = 27 + laces;
    if (out.size() - at < size) break;
    for (std::size_t i = 0; i < laces; ++i) size += out[at + 27 + i];
    if (out.size() - at < size) break;
    std::memset(out.data() + at + 22, 0, 4);
    std::uint32_t sum = 0;
    for (std::size_t i = 0; i < size; ++i) {
      sum ^= std::uint32_t{out[at + i]} << 24;
      for (int b = 0; b < 8; ++b) sum = (sum << 1) ^ ((sum >> 31) != 0 ? 0x04c1'1db7u : 0u);
    }
    for (std::size_t b = 0; b < 4; ++b) out[at + 22 + b] = static_cast<std::uint8_t>(sum >> (8 * b));
    at += size;
  }
  return out;
}

void read(std::span<const std::uint8_t> file) {
  const VoiceFile got = read_voice_file(std::as_bytes(file), decoder);
  check(got.samples.empty() == got.fault.has_value());
  check(got.samples.size() <= std::size_t{kVoiceFileRate} * kMostVoiceFileSeconds);
  check(!got.longer || got.samples.size() == std::size_t{kVoiceFileRate} * kMostVoiceFileSeconds);
  if (got.fault) return;
  check(got.kind != VoiceFileKind::Other && got.channels != 0 && got.channels <= kMostChannelsRead);
  check(got.rate >= kLeastRateRead && got.rate <= kMostRateRead);
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const std::span<const std::uint8_t> file(data, size);
  if (size >= 4 && std::memcmp(data, "OggS", 4) == 0) read(with_sums(file));
  else read(file);
  return 0;
}
