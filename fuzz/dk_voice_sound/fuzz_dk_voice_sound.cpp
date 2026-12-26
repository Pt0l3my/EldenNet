// The decoder of the voices' recordings (en/dk/voice_sound.hpp) and libvorbis behind it, over arbitrary bytes: never more
// sound than the head tells of, and none at all from a recording that doesn't read to its end.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/voice_sound.hpp"

namespace {

void check(bool right) {
  if (!right) std::abort();
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  using namespace en::dk;
  const auto bytes = std::as_bytes(std::span(data, size));
  const auto r = read_recording(bytes, size);
  if (!r) return 0;
  const auto sound = decode_recording(bytes, *r);
  if (!sound) return 0;
  check(check_recording(bytes, *r).has_value());
  check(r->channels == 1 && sound->rate == r->rate);
  check(!sound->samples.empty() && sound->samples.size() <= r->samples);
  return 0;
}
