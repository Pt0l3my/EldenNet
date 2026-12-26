#include <doctest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <numbers>
#include <string_view>
#include <vector>

#include "en/dk/voice_file.hpp"
#include "invented.hpp"
#include "invented_ogg.hpp"

// Every sound here is a tone made in this file, the MP3 (invented_tone.hpp) by an encoder from such a tone.
#include "invented_tone.hpp"

using namespace en::dk;
using invented::Bytes;

namespace {

void put(Bytes& out, std::uint64_t value, int bytes) {
  for (int i = 0; i < bytes; ++i) out.push_back(static_cast<std::byte>((value >> (8 * i)) & 0xff));
}
void put(Bytes& out, std::string_view text) {
  for (const char c : text) out.push_back(static_cast<std::byte>(c));
}
void put(Bytes& out, const Bytes& more) { out.insert(out.end(), more.begin(), more.end()); }

struct WavSpec {
  std::uint32_t rate = 48'000;
  std::uint16_t channels = 1, bits = 16;
  bool floats = false, extended = false;
  double seconds = 0.5, tone = 440, level = 0.5;
};

Bytes sound_of(const WavSpec& spec) {
  Bytes out;
  const auto many = static_cast<std::uint32_t>(std::lround(spec.seconds * spec.rate));
  for (std::uint32_t i = 0; i < many; ++i) {
    const double s = spec.level * std::sin(2 * std::numbers::pi * spec.tone * i / spec.rate);
    for (int c = 0; c < spec.channels; ++c) {
      if (spec.floats && spec.bits == 64) put(out, std::bit_cast<std::uint64_t>(s), 8);
      else if (spec.floats) put(out, std::bit_cast<std::uint32_t>(static_cast<float>(s)), 4);
      else if (spec.bits == 8) put(out, static_cast<std::uint64_t>(std::lround(s * 127) + 128), 1);
      else put(out, static_cast<std::uint64_t>(std::llround(s * std::ldexp(1.0, spec.bits - 1))), spec.bits / 8);
    }
  }
  return out;
}

Bytes form_of(const WavSpec& spec, std::uint16_t tag) {
  Bytes out;
  const auto each = static_cast<std::uint16_t>(spec.channels * spec.bits / 8);
  put(out, spec.extended ? 0xfffe : tag, 2), put(out, spec.channels, 2), put(out, spec.rate, 4);
  put(out, std::uint64_t{spec.rate} * each, 4), put(out, each, 2), put(out, spec.bits, 2);
  if (spec.extended) {
    put(out, 22, 2), put(out, spec.bits, 2), put(out, 0, 4), put(out, tag, 2);
    for (const int b : {0, 0, 0, 0, 0x10, 0, 0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}) put(out, static_cast<std::uint64_t>(b), 1);
  }
  return out;
}

// `said`: the length that the sound's part gives, where it isn't its own.
Bytes riff(std::string_view kind, const Bytes& form, const Bytes& sound, std::optional<std::uint32_t> said = {},
           std::string_view between = {}) {
  Bytes parts;
  put(parts, kind), put(parts, "fmt "), put(parts, form.size(), 4), put(parts, form);
  if (!between.empty()) put(parts, "LIST"), put(parts, between.size(), 4), put(parts, between);
  if (between.size() % 2 != 0) put(parts, 0, 1);
  put(parts, "data"), put(parts, said.value_or(static_cast<std::uint32_t>(sound.size())), 4), put(parts, sound);
  Bytes out;
  put(out, "RIFF"), put(out, parts.size(), 4), put(out, parts);
  return out;
}
Bytes wav(const WavSpec& spec) { return riff("WAVE", form_of(spec, spec.floats ? 3 : 1), sound_of(spec)); }

std::optional<Fault> no_decoder(const WmaPackets&, const TakeSamples&) {
  return Fault{.kind = FaultKind::Unsupported};
}
VoiceFile read(const Bytes& file) { return read_voice_file(file, no_decoder); }

// How loud a tone is in a sound, from 0 to 1, and all that isn't it.
struct Heard {
  double tone = 0, rest = 0;
};
Heard heard(std::span<const std::int16_t> all, double tone) {
  const std::size_t edge = std::min<std::size_t>(all.size() / 8, 2'400);  // the ends aren't a whole tone
  const auto s = all.subspan(edge, all.size() - 2 * edge);
  double a = 0, b = 0, own = 0;
  const auto at = [&](std::size_t i) { return 2 * std::numbers::pi * tone * static_cast<double>(i) / kVoiceFileRate; };
  for (std::size_t i = 0; i < s.size(); ++i) a += s[i] / 32'768.0 * std::sin(at(i)), b += s[i] / 32'768.0 * std::cos(at(i));
  a *= 2.0 / static_cast<double>(s.size()), b *= 2.0 / static_cast<double>(s.size());
  for (std::size_t i = 0; i < s.size(); ++i) {
    const double off = s[i] / 32'768.0 - a * std::sin(at(i)) - b * std::cos(at(i));
    own += off * off;
  }
  return {std::hypot(a, b), std::sqrt(2 * own / static_cast<double>(s.size()))};
}

Bytes tone_mp3() {
  Bytes out;
  for (const unsigned char b : invented::kToneMp3) out.push_back(static_cast<std::byte>(b));
  return out;
}
// Frames of nothing: MPEG-2, 24,000 a second, one channel, 8,000 bits a second.
Bytes silent_mp3(std::size_t frames) {
  Bytes out;
  for (std::size_t i = 0; i < frames; ++i) put(out, 0xc4'14'f3'ff, 4), out.resize(out.size() + 20);
  return out;
}

}  // namespace

TEST_CASE("voice file: every form of a WAV becomes one channel at 24,000 samples a second") {
  const std::vector<WavSpec> specs = {
      {},
      {.rate = 44'100},
      {.rate = 24'000, .channels = 2},
      {.rate = 22'050, .channels = 2, .bits = 24},
      {.rate = 8'000, .bits = 8},
      {.rate = 192'000, .bits = 32},
      {.rate = 48'000, .bits = 32, .floats = true},
      {.rate = 96'000, .channels = 8, .bits = 64, .floats = true},
      {.rate = 44'100, .channels = 6, .bits = 24, .extended = true},
      {.rate = 44'100, .channels = 2, .bits = 32, .floats = true, .extended = true},
  };
  for (const WavSpec& spec : specs) {
    CAPTURE(spec.rate);
    CAPTURE(spec.channels);
    CAPTURE(spec.bits);
    const VoiceFile got = read(wav(spec));
    REQUIRE_FALSE(got.fault);
    CHECK(got.kind == VoiceFileKind::Wav);
    CHECK(got.rate == spec.rate);
    CHECK(got.channels == spec.channels);
    CHECK_FALSE(got.longer);
    CHECK(got.samples.size() == 12'000);
    const Heard h = heard(got.samples, 440);
    CHECK(h.tone == doctest::Approx(0.5).epsilon(0.01));
    CHECK(h.rest < (spec.bits == 8 ? 0.02 : 0.001));
  }
}

TEST_CASE("voice file: what 24,000 samples can't hold is left out, and nothing false comes in its place") {
  CHECK(heard(read(wav({.tone = 9'000})).samples, 9'000).tone == doctest::Approx(0.5).epsilon(0.02));
  for (const double tone : {13'500.0, 20'000.0}) {  // the first would be heard at 10,500 otherwise
    const VoiceFile got = read(wav({.tone = tone}));
    REQUIRE(got.samples.size() == 12'000);
    double most = 0;
    for (std::size_t i = 1'200; i < 10'800; ++i) most = std::max(most, std::abs(got.samples[i] / 32'768.0));
    CHECK(most < 0.001);
  }
}

TEST_CASE("voice file: a sound past the loudest is held there") {
  const VoiceFile got = read(wav({.bits = 32, .floats = true, .level = 4}));
  REQUIRE(got.samples.size() == 12'000);
  CHECK(*std::max_element(got.samples.begin(), got.samples.end()) == 32'767);
  CHECK(*std::min_element(got.samples.begin(), got.samples.end()) <= -32'767);
  // A float that is no number is silence.
  Bytes nan;
  for (int i = 0; i < 4'800; ++i) put(nan, 0x7fc0'0000, 4);
  const VoiceFile none = read(riff("WAVE", form_of({.bits = 32}, 3), nan));
  REQUIRE(none.samples.size() == 2'400);
  CHECK(std::all_of(none.samples.begin(), none.samples.end(), [](std::int16_t s) { return s == 0; }));
}

TEST_CASE("voice file: a sound's length that isn't true means the rest of the file") {
  const WavSpec spec;
  const Bytes form = form_of(spec, 1), sound = sound_of(spec);
  for (const std::uint32_t said : {0u, 0xffff'ffffu, 0x7fff'0000u}) {
    CAPTURE(said);
    const VoiceFile got = read(riff("WAVE", form, sound, said));
    REQUIRE_FALSE(got.fault);
    CHECK(got.samples.size() == 12'000);
  }
  // Parts of other kinds in between are passed over, with the byte that makes an odd one even.
  CHECK(read(riff("WAVE", form, sound, {}, "odd")).samples.size() == 12'000);
  // A last sample that is cut off is left.
  Bytes cut = riff("WAVE", form, sound);
  cut.pop_back();
  CHECK(read(cut).samples.size() == 12'000);
}

TEST_CASE("voice file: a WAV that can't be read says why") {
  const auto why = [](const Bytes& file) {
    const VoiceFile got = read(file);
    CHECK(got.samples.empty());
    REQUIRE(got.fault);
    return got.fault->kind;
  };
  const Bytes sound = sound_of({});
  CHECK(why({}) == FaultKind::Unsupported);
  CHECK(why(riff("WAVE", form_of({}, 2), sound)) == FaultKind::Unsupported);              // packed some other way
  CHECK(why(riff("WAVE", form_of({.bits = 12}, 1), sound)) == FaultKind::Unsupported);
  CHECK(why(riff("WAVE", form_of({.rate = 4'000}, 1), sound)) == FaultKind::Unsupported);
  CHECK(why(riff("WAVE", form_of({.rate = 384'000}, 1), sound)) == FaultKind::Unsupported);
  CHECK(why(riff("WAVE", form_of({.channels = 9}, 1), sound)) == FaultKind::Unsupported);
  CHECK(why(riff("WAVE", form_of({.channels = 0}, 1), sound)) != FaultKind::TooLarge);
  CHECK(why(riff("WAVE", form_of({}, 1), {})) == FaultKind::Malformed);                   // no sound in it
  CHECK(why(riff("AVI ", form_of({}, 1), sound)) == FaultKind::Unsupported);
}

TEST_CASE("voice file: an MP3 is told by what it holds") {
  const Bytes tone = tone_mp3();
  const auto good = [](const Bytes& file) {
    const VoiceFile got = read(file);
    REQUIRE_FALSE(got.fault);
    CHECK(got.kind == VoiceFileKind::Mp3);
    CHECK(got.rate == 22'050);
    CHECK(got.channels == 1);
    CHECK(got.samples.size() > 8'400);  // the tone's 0.35 s, and what the encoder puts round it
    CHECK(got.samples.size() < 11'000);
    const Heard h = heard(std::span(got.samples).subspan(2'000, 5'000), 440);
    CHECK(h.tone == doctest::Approx(invented::kToneLoud).epsilon(0.05));
    CHECK(h.rest < 0.02);
    return got.samples;
  };
  const auto plain = good(tone);
  // A tag before it, with a picture's worth of bytes, and one behind it.
  Bytes tagged;
  put(tagged, "ID3"), put(tagged, 4, 1), put(tagged, 0, 2);
  const std::size_t inside = 5'000;
  for (int shift = 21; shift >= 0; shift -= 7) put(tagged, (inside >> shift) & 0x7f, 1);
  tagged.resize(tagged.size() + inside, std::byte{0xff});
  put(tagged, tone), put(tagged, "TAG"), tagged.resize(tagged.size() + 125, std::byte{'x'});
  CHECK(good(tagged) == plain);
  // The same inside a WAV's parts.
  const VoiceFile held = read(riff("WAVE", form_of({.rate = 22'050, .bits = 0}, 0x55), tone));
  CHECK(held.samples == plain);
  CHECK(held.kind == VoiceFileKind::Wav);
}

TEST_CASE("voice file: of a sound longer than ten minutes the first ten are read") {
  const std::size_t whole = std::size_t{kVoiceFileRate} * kMostVoiceFileSeconds;
  VoiceFile got = read(silent_mp3(25'000));  // ten minutes to the sample
  REQUIRE_FALSE(got.fault);
  CHECK(got.samples.size() == whole);
  CHECK_FALSE(got.longer);
  got = read(silent_mp3(25'001));
  CHECK(got.samples.size() == whole);
  CHECK(got.longer);
  Bytes quiet(std::size_t{8'000} * 601, std::byte{0x80});
  got = read(riff("WAVE", form_of({.rate = 8'000, .bits = 8}, 1), quiet));
  CHECK(got.samples.size() == whole);
  CHECK(got.longer);
}

TEST_CASE("voice file: an XWM's packets go to the decoder that is handed in, and a FUZ holds one behind the lips") {
  Bytes form;
  put(form, 0x161, 2), put(form, 2, 2), put(form, 44'100, 4), put(form, 6'000, 4), put(form, 100, 2), put(form, 16, 2);
  const Bytes packets(1'050, std::byte{7});  // ten whole ones, and half of another
  const Bytes xwm = riff("XWMA", form, packets);
  Bytes fuz;
  put(fuz, "FUZE"), put(fuz, 1, 4), put(fuz, 33, 4), fuz.resize(fuz.size() + 33, std::byte{9}), put(fuz, xwm);

  const auto decoder = [](const WmaPackets& p, const TakeSamples& take) -> std::optional<Fault> {
    CHECK(p.format == 0x161);
    CHECK(p.channels == 2);
    CHECK(p.rate == 44'100);
    CHECK(p.a_second == 6'000);
    CHECK(p.each == 100);
    CHECK(p.packets.size() == 1'000);
    CHECK_FALSE(p.more.empty());  // the file leaves out what the decoder has to be told
    std::vector<std::int16_t> some;
    for (int i = 0; i < 22'050; ++i) {
      const auto s = static_cast<std::int16_t>(std::lround(16'384 * std::sin(2 * std::numbers::pi * 440 * i / 44'100)));
      some.push_back(s), some.push_back(s);
    }
    CHECK(take(std::span(some).first(1'001)) == true);  // cut anywhere, within a pair too
    CHECK(take(std::span(some).subspan(1'001)) == true);
    return std::nullopt;
  };
  for (const auto& [file, kind] : {std::pair{xwm, VoiceFileKind::Xwm}, std::pair{fuz, VoiceFileKind::Fuz}}) {
    const VoiceFile got = read_voice_file(file, decoder);
    REQUIRE_FALSE(got.fault);
    CHECK(got.kind == kind);
    CHECK(got.rate == 44'100);
    CHECK(got.channels == 2);
    CHECK(got.samples.size() == 12'000);
    CHECK(heard(got.samples, 440).tone == doctest::Approx(0.5).epsilon(0.01));
    const VoiceFile without = read(file);
    CHECK(without.kind == kind);
    REQUIRE(without.fault);
    CHECK(without.fault->kind == FaultKind::Unsupported);
    CHECK(without.samples.empty());
    // A decoder that gives nothing.
    const VoiceFile none = read_voice_file(file, [](const auto&, const auto&) { return std::optional<Fault>(); });
    REQUIRE(none.fault);
    CHECK(none.fault->kind == FaultKind::Malformed);
  }
  // Lips that would reach past the file, and a FUZ with something else behind them.
  Bytes broken = fuz;
  broken[8] = broken[9] = broken[10] = std::byte{0xff};
  CHECK(read(broken).fault);
  CHECK(read(broken).kind == VoiceFileKind::Fuz);
  broken = fuz;
  broken[45] = std::byte{'J'};
  CHECK(read(broken).fault);
}

TEST_CASE("voice file: an OGG that holds Vorbis is read, whatever else is in it") {
  const std::vector<invented::OggSpec> specs = {
      {}, {.rate = 44'100, .channels = 2}, {.rate = 22'050, .seconds = 1.5}, {.rate = 8'000},
      {.channels = 6, .tone = 60}};  // the sixth holds the lowest tones alone
  for (const invented::OggSpec& spec : specs) {
    CAPTURE(spec.rate);
    CAPTURE(spec.channels);
    const VoiceFile got = read(invented::ogg_pages(invented::ogg_vorbis(spec), 7));
    REQUIRE_FALSE(got.fault);
    CHECK(got.kind == VoiceFileKind::Ogg);
    CHECK(got.rate == spec.rate);
    CHECK(got.channels == static_cast<std::uint32_t>(spec.channels));
    CHECK_FALSE(got.longer);
    // The last packet's place tells where the sound ends, to the sample.
    CHECK(got.samples.size() == static_cast<std::size_t>(std::lround(spec.seconds * kVoiceFileRate)));
    const Heard h = heard(got.samples, spec.tone);
    CHECK(h.tone == doctest::Approx(spec.level).epsilon(0.03));
    CHECK(h.rest < 0.02);
  }
  const auto packets = invented::ogg_vorbis({});
  const auto plain = read(invented::ogg_pages(packets, 7)).samples;
  // Pages of any length, with packets that go over several; and a picture among the words.
  CHECK(read(invented::ogg_pages(packets, 7, 100)).samples == plain);
  CHECK(read(invented::ogg_pages(packets, 7, 60'000)).samples == plain);
  CHECK(read(invented::ogg_pages(invented::ogg_vorbis({.words = 300'000}), 7)).samples == plain);
  // Another stream beside it, as a film has one: its first page before the sound's, and the rest between.
  const std::size_t first = 28 + 30;  // a page's head with one length in it, and Vorbis's first
  const Bytes sound = invented::ogg_pages(packets, 7);
  const Bytes film = invented::ogg_pages({{Bytes(42, std::byte{0x80}), 0}, {Bytes(3'000, std::byte{1}), 9}}, 8);
  Bytes both(film.begin(), film.begin() + 28 + 42);
  both.insert(both.end(), sound.begin(), sound.begin() + first);
  both.insert(both.end(), film.begin() + 28 + 42, film.end());
  both.insert(both.end(), sound.begin() + first, sound.end());
  CHECK(read(both).samples == plain);
  // A second sound behind it isn't read.
  Bytes twice = sound;
  put(twice, invented::ogg_pages(invented::ogg_vorbis({.rate = 22'050}), 9));
  CHECK(read(twice).samples == plain);
}

TEST_CASE("voice file: an OGG that is torn is read as far as it goes, and one of another kind isn't") {
  const auto packets = invented::ogg_vorbis({.seconds = 2});
  const Bytes whole = invented::ogg_pages(packets, 7, 500);
  // Cut off, as a download may be; and a page in the middle that isn't as it was written.
  const VoiceFile half = read(Bytes(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(whole.size() * 3 / 4)));
  REQUIRE_FALSE(half.fault);
  CHECK(half.samples.size() > 12'000);
  CHECK(half.samples.size() < 40'000);
  Bytes hurt = whole;
  hurt[hurt.size() * 3 / 4] ^= std::byte{1};
  const VoiceFile less = read(hurt);
  REQUIRE_FALSE(less.fault);
  CHECK(less.samples.size() > 40'000);
  CHECK(heard(std::span(less.samples).first(24'000), 440).rest < 0.02);

  const auto why = [](const Bytes& file, VoiceFileKind kind) {
    const VoiceFile got = read(file);
    CHECK(got.kind == kind);
    CHECK(got.samples.empty());
    REQUIRE(got.fault);
    return got.fault->kind;
  };
  // Opus in the same pages.
  Bytes opus;
  put(opus, "OpusHead"), put(opus, 1, 1), put(opus, 1, 1), put(opus, 312, 2), put(opus, 48'000, 4), put(opus, 0, 3);
  CHECK(why(invented::ogg_pages({{opus, 0}, {Bytes(100), 0}, {Bytes(80), 960}}, 7), VoiceFileKind::Other) ==
        FaultKind::Unsupported);
  // Heads alone, or one of them missing, or a rate and a number of channels that nobody has.
  const auto heads = [&](std::size_t n) { return std::vector(packets.begin(), packets.begin() + static_cast<std::ptrdiff_t>(n)); };
  for (const std::size_t n : {1u, 2u, 3u}) {
    CHECK(why(invented::ogg_pages(heads(n), 7), VoiceFileKind::Ogg) == FaultKind::Malformed);
  }
  auto other = packets;
  other[2] = other[3];
  CHECK(why(invented::ogg_pages(other, 7), VoiceFileKind::Ogg) == FaultKind::Malformed);
  other = packets;
  other[0].bytes[11] = std::byte{9};
  CHECK(why(invented::ogg_pages(other, 7), VoiceFileKind::Ogg) == FaultKind::Unsupported);
  other = packets;
  for (const std::size_t at : {12u, 13u, 14u, 15u}) other[0].bytes[at] = at == 13 ? std::byte{0x10} : std::byte{0};  // 4,096
  CHECK(why(invented::ogg_pages(other, 7), VoiceFileKind::Ogg) == FaultKind::Unsupported);
}

// The third head of a stream with `count` books, all alike and in order: 2 to the `power` entries of `wide` numbers, each
// `power` bits long.
Bytes heavy_books(std::uint32_t count, std::uint32_t wide, unsigned power) {
  Bytes out;
  std::uint64_t held = 0;
  unsigned bits = 0;
  const auto more = [&](std::uint64_t value, unsigned n) {
    for (unsigned i = 0; i < n; ++i) {
      held |= (value >> i & 1) << bits;
      if (++bits == 8) put(out, held, 1), held = 0, bits = 0;
    }
  };
  put(out, 5, 1), put(out, "vorbis"), put(out, count - 1, 1);
  for (std::uint32_t b = 0; b < count; ++b) {
    more(0x564342, 24), more(wide, 16), more(1u << power, 24);
    more(1, 1), more(power - 1, 5), more(1u << power, power + 1);
    more(0, 4);
  }
  more(0, 64);
  return out;
}

TEST_CASE("voice file: an OGG whose code books would fill the memory is refused before they are made") {
  auto packets = invented::ogg_vorbis({});
  const auto why = [&](Bytes books) {
    packets[2].bytes = std::move(books);
    const VoiceFile got = read(invented::ogg_pages(packets, 7));
    REQUIRE(got.fault);
    return got.fault->kind;
  };
  CHECK(why(heavy_books(1, 1, 22)) == FaultKind::TooLarge);    // 4 million entries, out of 12 bytes
  CHECK(why(heavy_books(1, 1, 15)) == FaultKind::TooLarge);
  CHECK(why(heavy_books(256, 2, 14)) == FaultKind::TooLarge);  // each may be, and all together not
  CHECK(why(heavy_books(1, 1, 14)) == FaultKind::Malformed);   // that may be: the head has nothing behind it
  CHECK(why(Bytes(40)) == FaultKind::Malformed);
}

TEST_CASE("voice file: of an OGG longer than ten minutes the first ten are read") {
  auto packets = invented::ogg_vorbis({.rate = 8'000, .seconds = 3, .level = 0});
  const std::vector sound(packets.begin() + 3, packets.end());
  while (packets.size() < 40'000) packets.insert(packets.end(), sound.begin(), sound.end());
  for (std::size_t i = 3; i < packets.size(); ++i) packets[i].place = -1;
  const VoiceFile got = read(invented::ogg_pages(packets, 7));
  REQUIRE_FALSE(got.fault);
  CHECK(got.samples.size() == std::size_t{kVoiceFileRate} * kMostVoiceFileSeconds);
  CHECK(got.longer);
}

TEST_CASE("voice file: other kinds are refused by what they hold, and a broken file breaks nothing") {
  const auto other = [](std::string_view begin) {
    Bytes file;
    put(file, begin);
    file.resize(5'000);
    const VoiceFile got = read(file);
    return got.kind == VoiceFileKind::Other && got.fault && got.fault->kind == FaultKind::Unsupported;
  };
  CHECK(other("OggS"));
  CHECK(other("fLaC"));
  CHECK(other(std::string_view("\0\0\0\x20" "ftypM4A ", 12)));
  CHECK(other("<?xml version"));
  CHECK(other(""));
  Bytes large;
  put(large, "RIFF");
  large.resize(kMostVoiceFile + 1);
  CHECK(read(large).fault->kind == FaultKind::TooLarge);

  for (const Bytes& whole : {wav({.channels = 2, .seconds = 0.01, .tone = 1'000}), tone_mp3(),
                             invented::ogg_pages(invented::ogg_vorbis({.seconds = 0.1}), 7)}) {
    for (std::size_t cut = 0; cut < std::min<std::size_t>(whole.size(), 200); ++cut) {
      const VoiceFile got = read(Bytes(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(cut)));
      CHECK(got.samples.empty() == got.fault.has_value());
    }
    for (std::size_t at = 0; at < std::min<std::size_t>(whole.size(), 200); ++at) {
      for (const std::byte with : {std::byte{0}, std::byte{0x7f}, std::byte{0xff}}) {
        Bytes changed = whole;
        changed[at] = with;
        const VoiceFile got = read(changed);
        CHECK(got.samples.empty() == got.fault.has_value());
      }
    }
  }
}
