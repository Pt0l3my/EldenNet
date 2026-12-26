#pragma once
// Ogg files made by the tests: the sound by libvorbis's own encoder, the pages by a writer of ours, apart from the libogg
// that reads them.
#include <cstdint>
#include <vector>

#include "invented.hpp"

namespace invented {

struct OggPacket {
  Bytes bytes;
  std::int64_t place = 0;  // how many samples there are with it
};
// `packets` in pages of the stream `serial`, the first on a page of its own. Each page holds up to `each` bytes.
Bytes ogg_pages(const std::vector<OggPacket>& packets, std::uint32_t serial, std::size_t each = 4'000);

struct OggSpec {
  std::uint32_t rate = 48'000;
  int channels = 1;
  double seconds = 0.5, tone = 440, level = 0.5;
  std::size_t words = 0;  // bytes of a comment, as a picture is kept in one
};
// A stream's three heads, then its sound.
std::vector<OggPacket> ogg_vorbis(const OggSpec& spec);

}  // namespace invented
