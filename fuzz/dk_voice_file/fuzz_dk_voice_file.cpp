// The player's own sound files (en/dk/voice_file.hpp) and dr_mp3 behind it, over arbitrary bytes. Windows' decoder is a
// stand-in that gives its packets on as if they were the sound, in pieces of odd lengths.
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

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const VoiceFile got = read_voice_file(std::as_bytes(std::span(data, size)), decoder);
  check(got.samples.empty() == got.fault.has_value());
  check(got.samples.size() <= std::size_t{kVoiceFileRate} * kMostVoiceFileSeconds);
  check(!got.longer || got.samples.size() == std::size_t{kVoiceFileRate} * kMostVoiceFileSeconds);
  if (got.fault) return 0;
  check(got.kind != VoiceFileKind::Other && got.channels != 0 && got.channels <= kMostChannelsRead);
  check(got.rate >= kLeastRateRead && got.rate <= kMostRateRead);
  return 0;
}
