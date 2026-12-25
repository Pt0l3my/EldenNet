#include "en/dk/voice_sound.hpp"

#include <vorbis/codec.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <string_view>

#include "books.h"
#include "recording_packets.hpp"

namespace en::dk {
namespace {

constexpr std::uint32_t kLongest = 60;  // seconds
constexpr std::uint64_t kLargest = 8ull << 20;

proto::Unexpected<Fault> malformed(std::uint64_t at = 0, std::uint64_t value = 0) {
  return proto::Unexpected{Fault{FaultKind::Malformed, at, value, 0}};
}

// A packet being written, the lowest bit of each byte first.
class Packet final : public SetUpTaker {
 public:
  Packet() { oggpack_writeinit(&out_); }
  Packet(const Packet&) = delete;
  Packet& operator=(const Packet&) = delete;
  ~Packet() override { oggpack_writeclear(&out_); }

  void clear() { oggpack_reset(&out_), right_ = true; }
  void bits(std::uint32_t n, unsigned count) override { oggpack_write(&out_, n, static_cast<int>(count)); }
  void book(std::uint32_t number) override { right_ = right_ && en_vorbis_put_book(number, &out_) == 0; }
  void bytes(std::span<const std::byte> b) {
    for (const std::byte one : b) bits(std::to_integer<std::uint32_t>(one), 8);
  }
  // A head's first seven bytes.
  void head(std::uint32_t kind) {
    bits(kind, 8);
    for (const char c : std::string_view("vorbis")) bits(static_cast<unsigned char>(c), 8);
  }

  // As libvorbis takes it, until the next change. False: out of memory, or a book that isn't there.
  bool give(ogg_packet& p, std::int64_t number) {
    p = {};
    p.packet = oggpack_get_buffer(&out_);
    p.bytes = oggpack_bytes(&out_);
    p.b_o_s = number == 0;
    p.packetno = number;
    p.granulepos = -1;
    return right_ && p.packet != nullptr && oggpack_writecheck(&out_) == 0;
  }

 private:
  oggpack_buffer out_;
  bool right_ = true;
};

// libvorbis's own state, given back whichever way the decoding ends.
class Decoder {
 public:
  Decoder() { vorbis_info_init(&info_), vorbis_comment_init(&comment_); }
  Decoder(const Decoder&) = delete;
  Decoder& operator=(const Decoder&) = delete;
  ~Decoder() {
    if (block_) vorbis_block_clear(&work_);
    if (begun_) vorbis_dsp_clear(&state_);
    vorbis_comment_clear(&comment_), vorbis_info_clear(&info_);
  }

  bool head(ogg_packet& p) { return vorbis_synthesis_headerin(&info_, &comment_, &p) == 0; }
  bool begin() {
    begun_ = true;  // libvorbis clears up after itself when this fails, and clearing it again does no harm
    if (vorbis_synthesis_init(&state_, &info_) != 0) return false;
    block_ = vorbis_block_init(&state_, &work_) == 0;
    return block_;
  }
  // One packet's sound, after what is there, up to `most` samples.
  bool sound(ogg_packet& p, std::vector<std::int16_t>& out, std::size_t most) {
    if (vorbis_synthesis(&work_, &p) != 0 || vorbis_synthesis_blockin(&state_, &work_) != 0) return false;
    float** channels = nullptr;
    for (int n = 0; (n = vorbis_synthesis_pcmout(&state_, &channels)) > 0; vorbis_synthesis_read(&state_, n)) {
      const auto take = std::min(static_cast<std::size_t>(n), most - out.size());
      for (const float s : std::span(channels[0], take)) {
        const float wide = std::clamp(std::isnan(s) ? 0.0f : s, -1.0f, 1.0f) * 32'767.0f;
        out.push_back(static_cast<std::int16_t>(std::lrint(wide)));
      }
    }
    return true;
  }

 private:
  vorbis_info info_;
  vorbis_comment comment_;
  vorbis_dsp_state state_{};
  vorbis_block work_{};
  bool begun_ = false, block_ = false;
};

// The bits that a packet's kind of block is told by, and whether that block is the large one.
struct Mode {
  std::uint32_t number = 0;
  bool large = false;
};
Mode mode_of(std::span<const std::byte> packet, const SetUp& set_up, unsigned wide) {
  if (packet.empty()) return {};
  const std::uint32_t n = std::to_integer<std::uint32_t>(packet[0]) & ((1u << wide) - 1);
  return {n, n < set_up.modes.size() && set_up.modes[n]};
}

}  // namespace

namespace {
proto::Expected<VoiceSound, Fault> sound_at(const Install& game, const VoiceBanks::Place& place, const Recording& head) {
  if (place.bytes > kLargest) return proto::Unexpected{Fault{FaultKind::TooLarge, 0, place.bytes, kLargest}};
  const auto bytes = game.read_piece(place.entry, place.at, place.bytes);
  if (!bytes) return proto::Unexpected{bytes.error()};
  return decode_recording(*bytes, head);
}
}  // namespace

proto::Expected<VoiceSound, Fault> decode_recording(std::span<const std::byte> whole, const Recording& r) {
  const auto packets = split_recording(whole, r);
  if (!packets) return proto::Unexpected{packets.error()};
  if (r.channels != 1) return proto::Unexpected{Fault{FaultKind::Unsupported, 0, r.channels, 1}};
  const std::uint64_t most = std::uint64_t{r.rate} * kLongest;
  if (r.samples > most) return proto::Unexpected{Fault{FaultKind::TooLarge, 0, r.samples, most}};

  Decoder decoder;
  Packet plain;
  ogg_packet p;
  std::int64_t number = 0;
  const auto next_head = [&] {
    const bool right = plain.give(p, number++) && decoder.head(p);
    plain.clear();
    return right;
  };
  plain.head(1);
  plain.bits(0, 32), plain.bits(1, 8), plain.bits(r.rate, 32);
  for (int i = 0; i < 3; ++i) plain.bits(0, 32);  // how many bits a second: not told
  plain.bits(r.vorbis->small_block, 4), plain.bits(r.vorbis->large_block, 4), plain.bits(1, 1);
  if (!next_head()) return malformed(r.data_at);
  plain.head(3);
  plain.bits(0, 32), plain.bits(0, 32), plain.bits(1, 1);  // by nobody, with no word
  if (!next_head()) return malformed(r.data_at);
  plain.head(5);
  SetUp again;
  if (!read_set_up(packets->books, r.channels, again, &plain) || !next_head() || !decoder.begin()) {
    return malformed(r.data_at + r.vorbis->books_at);
  }

  // The engine leaves out a packet's first bit, 0 for sound, and for a large block the two that tell whether the blocks
  // before and after it are large as well. Those come from the packets themselves.
  VoiceSound out{r.rate, {}};
  out.samples.reserve(static_cast<std::size_t>(r.samples));
  const auto wide = static_cast<unsigned>(std::bit_width(packets->set_up.modes.size() - 1));
  bool before = false;
  for (std::size_t i = 0; i < packets->sound.size() && out.samples.size() < r.samples; ++i) {
    const auto packet = packets->sound[i];
    if (packet.empty()) continue;
    const Mode mode = mode_of(packet, packets->set_up, wide);
    plain.clear();
    plain.bits(0, 1), plain.bits(mode.number, wide);
    if (mode.large) {
      const bool after = i + 1 < packets->sound.size() && mode_of(packets->sound[i + 1], packets->set_up, wide).large;
      plain.bits(before, 1), plain.bits(after, 1);
    }
    before = mode.large;
    plain.bits(std::to_integer<std::uint32_t>(packet[0]) >> wide, 8 - wide);
    plain.bytes(packet.subspan(1));
    if (!plain.give(p, number++) || !decoder.sound(p, out.samples, static_cast<std::size_t>(r.samples))) {
      return malformed(r.data_at, i);
    }
  }
  if (out.samples.empty()) return malformed(r.data_at);
  return out;
}

proto::Expected<VoiceSound, Fault> one_sound(const Install& game, const VoiceBanks& banks, std::uint32_t recording) {
  const auto place = banks.place(game, banks.recordings()[recording]);
  if (!place) return proto::Unexpected{place.error()};
  const auto head = VoiceBanks::head(game, *place);
  if (!head) return malformed();
  return sound_at(game, *place, *head);
}

proto::Expected<VoiceSound, Fault> voice_sound(const Install& game, const VoicePick& pick) {
  if (pick.parts.empty()) return malformed();
  VoiceSound out{pick.parts.front().head.rate, {}};
  const auto pause = static_cast<std::size_t>(kVoicePause * out.rate);
  for (const VoicePick::Part& part : pick.parts) {
    if (part.head.rate != out.rate) return malformed(0, part.head.rate);
    const auto one = sound_at(game, part.place, part.head);
    if (!one) return proto::Unexpected{one.error()};
    if (!out.samples.empty()) out.samples.resize(out.samples.size() + pause);
    out.samples.insert(out.samples.end(), one->samples.begin(), one->samples.end());
  }
  return out;
}

}  // namespace en::dk
