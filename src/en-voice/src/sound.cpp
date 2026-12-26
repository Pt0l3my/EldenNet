#include "en/voice/sound.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace en::voice {
namespace {

std::uint32_t u32(std::string_view b, std::size_t at) noexcept {
  std::uint32_t v = 0;
  for (std::size_t i = 0; i < 4; ++i) v |= static_cast<std::uint32_t>(static_cast<unsigned char>(b[at + i])) << (8 * i);
  return v;
}

std::uint32_t u16(std::string_view b, std::size_t at) noexcept {
  return static_cast<std::uint32_t>(static_cast<unsigned char>(b[at])) |
         static_cast<std::uint32_t>(static_cast<unsigned char>(b[at + 1])) << 8;
}

void put(std::string& out, std::uint32_t v, int bytes) {
  for (int i = 0; i < bytes; ++i) out += static_cast<char>(static_cast<unsigned char>((v >> (8 * i)) & 0xFFu));
}

std::int16_t clamped(double v) noexcept {
  return static_cast<std::int16_t>(std::lround(std::clamp(v, -32768.0, 32767.0)));
}

bool in_range(int rate) noexcept { return rate >= kRateMin && rate <= kRateMax; }

bool too_long(std::size_t frames, int rate) noexcept {
  return static_cast<double>(frames) > kSoundMaxS * static_cast<double>(rate);
}

// One sample of a WAV's data, in 16-bit steps.
double sample_at(std::string_view d, std::size_t at, std::uint32_t kind, std::uint32_t bits) noexcept {
  if (kind == 3) {
    const std::uint32_t raw = u32(d, at);
    float f = 0;
    std::memcpy(&f, &raw, sizeof f);
    return std::isfinite(f) ? static_cast<double>(f) * 32767.0 : 0.0;
  }
  if (bits == 16) return static_cast<double>(static_cast<std::int16_t>(static_cast<std::uint16_t>(u16(d, at))));
  if (bits == 24) {
    const std::uint32_t raw = (u16(d, at) | static_cast<std::uint32_t>(static_cast<unsigned char>(d[at + 2])) << 16) << 8;
    return static_cast<double>(static_cast<std::int32_t>(raw)) / 65536.0;
  }
  return static_cast<double>(static_cast<std::int32_t>(u32(d, at))) / 65536.0;
}

constexpr double kNearSilence = 0.01;  // of the full range: a voice's own breath lies above it

double rms(const Sound& s, std::size_t from, std::size_t n) noexcept {
  double sum = 0;
  for (std::size_t i = from; i < from + n; ++i) {
    const double v = static_cast<double>(s.samples[i]) / 32768.0;
    sum += v * v;
  }
  return n > 0 ? std::sqrt(sum / static_cast<double>(n)) : 0.0;
}

}  // namespace

std::optional<Sound> read_wav(std::string_view f) {
  if (f.size() < 12 || f.substr(0, 4) != "RIFF" || f.substr(8, 4) != "WAVE") return std::nullopt;
  std::uint32_t kind = 0, channels = 0, rate = 0, bits = 0;
  std::size_t at = 12;
  while (at + 8 <= f.size()) {
    const std::string_view id = f.substr(at, 4);
    const std::uint32_t said = u32(f, at + 4);
    at += 8;
    const std::size_t left = f.size() - at;
    if (id == "data") {
      const std::size_t size = said == 0 || said > left ? left : said;
      const bool plain = kind == 1 && (bits == 16 || bits == 24 || bits == 32);
      if ((!plain && !(kind == 3 && bits == 32)) || (channels != 1 && channels != 2)) return std::nullopt;
      if (rate < static_cast<std::uint32_t>(kRateMin) || rate > static_cast<std::uint32_t>(kRateMax)) return std::nullopt;
      const std::size_t one = bits / 8, frame = one * channels, frames = size / frame;
      Sound out;
      out.rate = static_cast<int>(rate);
      if (frames == 0 || too_long(frames, out.rate)) return std::nullopt;
      out.samples.reserve(frames);
      const std::string_view d = f.substr(at, frames * frame);
      for (std::size_t i = 0; i < frames; ++i) {
        double v = sample_at(d, i * frame, kind, bits);
        if (channels == 2) v = (v + sample_at(d, i * frame + one, kind, bits)) / 2.0;
        out.samples.push_back(clamped(v));
      }
      return out;
    }
    if (said > left) return std::nullopt;
    if (id == "fmt ") {
      if (said < 16) return std::nullopt;
      kind = u16(f, at), channels = u16(f, at + 2), rate = u32(f, at + 4), bits = u16(f, at + 14);
      if (kind == 0xFFFE && said >= 26) kind = u16(f, at + 24);  // the extended form names the kind further on
    }
    at += static_cast<std::size_t>(said) + (said & 1u);
  }
  return std::nullopt;
}

std::optional<Sound> read_pcm(std::string_view b, int rate) {
  const std::size_t n = b.size() / 2;
  if (n == 0 || !in_range(rate) || too_long(n, rate)) return std::nullopt;
  Sound out;
  out.rate = rate;
  out.samples.reserve(n);
  for (std::size_t i = 0; i < n; ++i) {
    out.samples.push_back(static_cast<std::int16_t>(static_cast<std::uint16_t>(u16(b, i * 2))));
  }
  return out;
}

std::string write_wav(const Sound& s) {
  const auto bytes = static_cast<std::uint32_t>(s.samples.size() * 2);
  const auto rate = static_cast<std::uint32_t>(s.rate);
  std::string out;
  out.reserve(44 + std::size_t{bytes});
  out += "RIFF";
  put(out, 36 + bytes, 4);
  out += "WAVEfmt ";
  put(out, 16, 4), put(out, 1, 2), put(out, 1, 2), put(out, rate, 4), put(out, rate * 2, 4), put(out, 2, 2);
  put(out, 16, 2);
  out += "data";
  put(out, bytes, 4);
  for (const std::int16_t v : s.samples) put(out, static_cast<std::uint16_t>(v), 2);
  return out;
}

double loudness(const Sound& s) noexcept {
  const std::size_t frame = static_cast<std::size_t>(std::max(1, s.rate / 50));
  double sum = 0;
  std::size_t loud = 0;
  for (std::size_t i = 0; i < s.samples.size(); i += frame) {
    const std::size_t n = std::min(frame, s.samples.size() - i);
    const double v = rms(s, i, n);
    if (v < kNearSilence) continue;
    sum += v * v * static_cast<double>(n);
    loud += n;
  }
  return loud > 0 ? std::sqrt(sum / static_cast<double>(loud)) : 0.0;
}

std::vector<float> loudness_by(const Sound& s, int frame_ms) {
  const auto frame = static_cast<std::size_t>(std::max(1, s.rate * std::max(1, frame_ms) / 1000));
  std::vector<float> out;
  out.reserve(s.samples.size() / frame + 1);
  for (std::size_t i = 0; i < s.samples.size(); i += frame) {
    out.push_back(static_cast<float>(rms(s, i, std::min(frame, s.samples.size() - i))));
  }
  return out;
}

double gain_to(const Sound& s, double target, double most) noexcept {
  const double now = loudness(s);
  if (now <= 0.0) return 1.0;
  int top = 1;
  for (const std::int16_t v : s.samples) top = std::max(top, std::abs(static_cast<int>(v)));
  return std::min({target / now, most, 32000.0 / static_cast<double>(top)});
}

void trim_silence(Sound& s, int keep_ms) {
  const std::size_t frame = static_cast<std::size_t>(std::max(1, s.rate / 100));
  const std::size_t n = s.samples.size();
  std::size_t first = n, last = 0;
  for (std::size_t i = 0; i < n; i += frame) {
    const std::size_t size = std::min(frame, n - i);
    if (rms(s, i, size) < kNearSilence) continue;
    first = std::min(first, i);
    last = i + size;
  }
  if (first >= last) {
    s.samples.clear();
    return;
  }
  const auto keep = static_cast<std::size_t>(static_cast<double>(s.rate) * std::max(0, keep_ms) / 1000.0);
  const std::size_t from = first > keep ? first - keep : 0, to = std::min(n, last + keep);
  s.samples.resize(to);
  s.samples.erase(s.samples.begin(), s.samples.begin() + static_cast<std::ptrdiff_t>(from));
}

}  // namespace en::voice
