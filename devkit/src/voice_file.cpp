#include "en/dk/voice_file.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <memory>

#include "frames.h"
#include "little.hpp"
#include "ogg_sound.hpp"
#include "one_rate.hpp"

namespace en::dk {
namespace {

using little::Bytes;

constexpr std::size_t kAtOnce = 4096;  // values, of all channels together
constexpr std::size_t kMostSamplesRead = std::size_t{kVoiceFileRate} * kMostVoiceFileSeconds;

// Windows' numbers for how a sound is packed.
constexpr std::uint16_t kPcm = 1, kFloats = 3, kMp3 = 0x55, kWma = 0x161, kWmaPro = 0x162, kExtensible = 0xfffe;

Fault fault_of(FaultKind kind, std::uint64_t at = 0, std::uint64_t value = 0, std::uint64_t bound = 0) {
  return Fault{kind, at, value, bound};
}

// ---- RIFF: a WAV, and an XWM.

struct Head {
  std::uint16_t packing = 0, channels = 0, each = 0, bits = 0;
  std::uint32_t rate = 0, a_second = 0;
  Bytes more;
  Bytes data;
};

std::optional<Fault> read_head(Bytes file, Head& head) {
  bool known = false;
  for (std::uint64_t at = 12; little::fits(file, at, 8);) {
    const Bytes name = file.subspan(static_cast<std::size_t>(at), 4);
    const std::uint64_t from = at + 8, bytes = little::u32(file, at + 4), left = file.size() - from;
    if (little::begins(name, "data")) {
      if (!known) return fault_of(FaultKind::Malformed, at);
      // Whoever writes a sound while it is still being made may leave its length at nothing or at the most there is.
      head.data = file.subspan(static_cast<std::size_t>(from));
      if (bytes != 0 && bytes < left) head.data = head.data.first(static_cast<std::size_t>(bytes));
      return std::nullopt;
    }
    if (bytes > left) return fault_of(FaultKind::Malformed, at + 4, bytes, left);
    if (little::begins(name, "fmt ")) {
      if (known || bytes < 16) return fault_of(FaultKind::Malformed, at + 4, bytes, 16);
      known = true;
      head.packing = little::u16(file, from), head.channels = little::u16(file, from + 2);
      head.rate = little::u32(file, from + 4), head.a_second = little::u32(file, from + 8);
      head.each = little::u16(file, from + 12), head.bits = little::u16(file, from + 14);
      if (bytes > 18) {
        head.more = file.subspan(static_cast<std::size_t>(from + 18), static_cast<std::size_t>(bytes - 18));
      }
      if (head.packing == kExtensible) {
        if (bytes < 40) return fault_of(FaultKind::Malformed, at + 4, bytes, 40);
        head.packing = little::u16(file, from + 24);
      }
    }
    at = from + bytes + bytes % 2;
  }
  return fault_of(FaultKind::Malformed, file.size());  // no "data" in it
}

// One value of so many bytes, from about -1 to 1.
float value_at(Bytes b, std::size_t at, std::size_t wide, bool floats) noexcept {
  if (floats) {
    if (wide == 4) return little::f32(b, at);
    return static_cast<float>(std::clamp(std::bit_cast<double>(little::u64(b, at)), -1e9, 1e9));
  }
  switch (wide) {
    case 1: return (static_cast<float>(little::u8(b, at)) - 128.0F) / 128.0F;  // the one that has no sign
    case 2: return static_cast<float>(static_cast<std::int16_t>(little::u16(b, at))) / 32768.0F;
    case 3: {
      const std::uint32_t high = std::uint32_t{little::u16(b, at)} << 8 | std::uint32_t{little::u8(b, at + 2)} << 24;
      return static_cast<float>(static_cast<std::int32_t>(high)) / 2147483648.0F;
    }
    default: return static_cast<float>(static_cast<std::int32_t>(little::u32(b, at))) / 2147483648.0F;
  }
}

std::optional<Fault> read_plain(const Head& head, OneRate& out) {
  const std::size_t wide = head.each / head.channels;
  const bool floats = head.packing == kFloats;
  const bool known = floats ? wide == 4 || wide == 8 : wide >= 1 && wide <= 4 && head.bits > (wide - 1) * 8;
  const bool right = known && head.each % head.channels == 0 && head.bits <= wide * 8;
  if (!right) return fault_of(FaultKind::Unsupported, 0, head.bits, head.each);
  std::array<float, kAtOnce> some{};
  const std::size_t step = kAtOnce / head.channels * head.channels, all = head.data.size() / head.each * head.channels;
  for (std::size_t at = 0; at < all; at += step) {
    const std::size_t n = std::min(step, all - at);
    for (std::size_t i = 0; i < n; ++i) some[i] = value_at(head.data, (at + i) * wide, wide, floats);
    if (!out.take(std::span(some).first(n), head.channels)) break;
  }
  return std::nullopt;
}

std::optional<Fault> read_wma(const Head& head, const WmaDecoder& wma, OneRate& out) {
  if (head.each == 0 || head.data.size() < head.each) return fault_of(FaultKind::Malformed, 0, head.each);
  if (!wma) return fault_of(FaultKind::Unsupported);
  WmaPackets p{head.packing, head.channels, head.rate, head.a_second, head.each, head.more,
               head.data.first(head.data.size() / head.each * head.each)};
  // What an encoder has to tell the decoder, an XWM leaves out, since it is LIKELY always the same there: the codes for
  // the levels, the store of bits that packets share, and blocks of several lengths are all in use.
  constexpr std::byte kNone{0};
  constexpr std::array<std::byte, 10> kUsual = {kNone, kNone, kNone, kNone, std::byte{0x1f}};
  constexpr std::size_t kMoreOfPro = 18;
  if (p.format == kWma && p.more.size() < kUsual.size()) p.more = kUsual;
  if (p.format == kWmaPro && p.more.size() < kMoreOfPro) {
    return fault_of(FaultKind::Unsupported, 0, p.more.size(), kMoreOfPro);
  }
  std::array<float, kAtOnce> some{};
  return wma(p, [&](std::span<const std::int16_t> samples) {
    const std::size_t step = kAtOnce / p.channels * p.channels;
    for (std::size_t at = 0; at < samples.size(); at += step) {
      const auto part = samples.subspan(at, std::min(step, samples.size() - at));
      const auto level = [](std::int16_t s) { return static_cast<float>(s) / 32768.0F; };
      std::transform(part.begin(), part.end(), some.begin(), level);
      if (!out.take(std::span(some).first(part.size()), p.channels)) return false;
    }
    return true;
  });
}

// ---- MP3.

// Where the sound begins: behind the tags with names and pictures that stand before it, and behind zeros.
std::size_t behind_tags(Bytes file) noexcept {
  std::size_t at = 0;
  while (little::fits(file, at, 10) && little::begins(file.subspan(at), "ID3")) {
    std::uint64_t bytes = 10;
    for (std::size_t i = 0; i < 4; ++i) bytes += std::uint64_t{little::u8(file, at + 6 + i) & 0x7fu} << (7 * (3 - i));
    if ((little::u8(file, at + 5) & 0x10u) != 0) bytes += 10;  // its end is marked too
    if (bytes > file.size() - at) return file.size();
    at += static_cast<std::size_t>(bytes);
  }
  while (at < file.size() && file[at] == std::byte{0}) ++at;
  return at;
}

// Without the old tag that may stand behind the sound: before it the last frame would be taken for a chance find.
Bytes before_tag(Bytes file) noexcept {
  constexpr std::size_t kTag = 128;
  const bool tag = file.size() >= kTag && little::begins(file.last(kTag), "TAG");
  return tag ? file.first(file.size() - kTag) : file;
}

// Whether a frame's head stands there: its first eleven bits, and the third layer's two.
bool frame_at(Bytes file, std::size_t at) noexcept {
  return little::fits(file, at, 4) && little::u8(file, at) == 0xff && (little::u8(file, at + 1) & 0xe6u) == 0xe2u;
}

struct Mp3Frames {
  std::uint32_t rate = 0, channels = 0;  // of the first
  std::size_t read = 0;
};

// Every frame at the first one's rate, until the file or the room for it ends.
Mp3Frames read_frames(Bytes file, std::optional<OneRate>& out) {
  // Some frames at once: what is no frame is looked through by the byte, and at the worst by the byte for each byte.
  constexpr std::size_t kWindow = std::size_t{64} << 10, kMostElse = std::size_t{1} << 20;
  Mp3Frames told;
  const std::unique_ptr<en_mp3, decltype(&en_mp3_free)> decoder(en_mp3_new(), &en_mp3_free);
  if (decoder == nullptr) throw std::bad_alloc();
  std::array<float, EN_MP3_MOST_SAMPLES> some{};
  std::size_t other = 0;
  for (std::size_t at = 0; at < file.size() && other <= kMostElse;) {
    const Bytes window = file.subspan(at, std::min(kWindow, file.size() - at));
    // SAFETY: bytes read as the unsigned bytes that the decoder takes.
    const auto* const from = reinterpret_cast<const std::uint8_t*>(window.data());
    const en_mp3_frame f = en_mp3_next(decoder.get(), from, static_cast<int>(window.size()), some.data());
    if (f.bytes <= 0) break;
    at += static_cast<std::size_t>(f.bytes);
    if (f.samples == 0) {
      other += static_cast<std::size_t>(f.bytes);
      continue;
    }
    const auto rate = static_cast<std::uint32_t>(f.rate), channels = static_cast<std::uint32_t>(f.channels);
    if (told.read == 0) {
      told.rate = rate, told.channels = channels;
      out.emplace(rate, kVoiceFileRate, kMostSamplesRead);
    } else if (rate != told.rate) {
      continue;  // another sound put behind the first, or no frame at all
    }
    ++told.read;
    const std::size_t values = static_cast<std::size_t>(f.samples) * channels;
    if (!out->take(std::span(some).first(values), channels)) break;
  }
  return told;
}

// ---- All of them.

void finish(VoiceFile& told, OneRate& out) {
  told.samples = out.end();
  told.longer = out.longer();
  if (told.samples.empty()) told.fault = fault_of(FaultKind::Malformed);
}

void read_mp3(Bytes file, VoiceFile& told) {
  constexpr std::size_t kFewest = 3;  // frames; fewer are a chance find in some other file
  std::optional<OneRate> out;
  const Mp3Frames frames = read_frames(file, out);
  if (frames.read < kFewest) {
    told.fault = fault_of(FaultKind::Malformed, 0, frames.read, kFewest);
    return;
  }
  told.rate = frames.rate, told.channels = frames.channels;
  finish(told, *out);
}

void read_riff(Bytes file, const WmaDecoder& wma, VoiceFile& told) {
  Head head;
  told.fault = read_head(file, head);
  if (told.fault) return;
  told.rate = head.rate, told.channels = head.channels;
  if (head.channels == 0 || head.channels > kMostChannelsRead) {
    told.fault = fault_of(FaultKind::Unsupported, 0, head.channels, kMostChannelsRead);
  } else if (head.packing == kMp3) {
    read_mp3(head.data, told);
  } else if (head.rate < kLeastRateRead || head.rate > kMostRateRead) {
    told.fault = fault_of(FaultKind::Unsupported, 0, head.rate, kMostRateRead);
  } else {
    OneRate out(head.rate, kVoiceFileRate, kMostSamplesRead);
    if (head.packing == kPcm || head.packing == kFloats) told.fault = read_plain(head, out);
    else if (head.packing == kWma || head.packing == kWmaPro) told.fault = read_wma(head, wma, out);
    else told.fault = fault_of(FaultKind::Unsupported, 0, head.packing);
    if (!told.fault) finish(told, out);
  }
}

// Other, where there is no Vorbis in it.
void read_pages(Bytes file, VoiceFile& told) {
  std::optional<OneRate> out;
  const auto begins = [&](std::uint32_t rate, std::uint32_t channels) {
    told.kind = VoiceFileKind::Ogg, told.rate = rate, told.channels = channels;
    if (channels > kMostChannelsRead || rate < kLeastRateRead || rate > kMostRateRead) return false;
    out.emplace(rate, kVoiceFileRate, kMostSamplesRead);
    return true;
  };
  told.fault = read_ogg(file, begins, [&](std::span<const float> some) { return out->take(some, told.channels); });
  if (!told.fault) finish(told, *out);
}

bool is_riff(Bytes file) noexcept {
  return little::fits(file, 0, 12) && little::begins(file, "RIFF") &&
         (little::begins(file.subspan(8), "WAVE") || little::begins(file.subspan(8), "XWMA"));
}

}  // namespace

VoiceFile read_voice_file(std::span<const std::byte> file, const WmaDecoder& wma) {
  VoiceFile told;
  if (file.size() > kMostVoiceFile) {
    told.fault = fault_of(FaultKind::TooLarge, 0, file.size(), kMostVoiceFile);
  } else if (little::begins(file, "FUZE")) {
    told.kind = VoiceFileKind::Fuz;
    const std::uint64_t lips = little::fits(file, 0, 12) ? little::u32(file, 8) : file.size();
    const Bytes sound = little::fits(file, 12, lips) ? file.subspan(static_cast<std::size_t>(12 + lips)) : Bytes{};
    if (is_riff(sound)) read_riff(sound, wma, told);
    else told.fault = fault_of(FaultKind::Malformed, 8, lips, file.size());
  } else if (is_riff(file)) {
    told.kind = little::begins(file.subspan(8), "XWMA") ? VoiceFileKind::Xwm : VoiceFileKind::Wav;
    read_riff(file, wma, told);
  } else if (little::begins(file, "OggS")) {
    read_pages(file, told);
  } else if (const std::size_t at = behind_tags(file); little::begins(file, "ID3") || frame_at(file, at)) {
    told.kind = VoiceFileKind::Mp3;
    read_mp3(before_tag(file.subspan(at)), told);
  } else {
    told.fault = fault_of(FaultKind::Unsupported);
  }
  return told;
}

}  // namespace en::dk
