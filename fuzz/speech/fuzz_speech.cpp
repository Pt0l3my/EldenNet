// en_fuzz_speech: whatever answers at the address of the player's speech server (en-voice's client.hpp and sound.hpp).
// The first byte picks the way: 0x80 reads the rest as a WAV file; else its bits say where the client begins (it finds
// out, the call that most know, the page), whether the line has a sample, whether the server's model is named, whether
// its voices are asked for and whether its address has a port. The second byte is how the bodies are cut, and then come
// the server's answers (scripted_server.hpp). A finding, besides an exception and any sanitizer report: a request to
// another place than the server; a sound beyond the limits, or a silent one called speech; a fault with a sound; or a
// voice's name past its size.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>

#include "en/voice/client.hpp"
#include "en/voice/sound.hpp"
#include "scripted_server.hpp"

namespace {

using namespace en::voice;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

// Whatever the server says of itself, the next request goes to it, and to nobody whose name begins alike.
void goes_to(const std::string& base, const std::string& url) {
  if (!url.starts_with(base) || url.size() == base.size() || url[base.size()] != '/') {
    fail("a request to another place than the server");
  }
  if (std::ranges::any_of(url, [](char c) { return static_cast<unsigned char>(c) <= 0x20; })) {
    fail("an address with a space or a control character");
  }
}

void check(const Sound& s) {
  if (s.samples.empty()) fail("a sound without a sample");
  if (s.rate < kRateMin || s.rate > kRateMax) fail("a sound at a rate out of range");
  if (s.seconds() > kSoundMaxS + 0.001) fail("a sound longer than a sentence can be");
  const double loud = loudness(s), gain = gain_to(s);
  if (!(loud >= 0.0 && loud <= 1.0)) fail("a loudness that is none");
  if (!(gain > 0.0 && gain <= 4.0)) fail("a gain beyond its bounds");
}

void file(std::string_view bytes) {
  std::optional<Sound> s = read_wav(bytes);
  if (!s) return;
  check(*s);
  const std::optional<Sound> again = read_wav(write_wav(*s));
  if (!again || again->rate != s->rate || again->samples != s->samples) {
    fail("a sound written that reads back as another");
  }
  const std::size_t before = s->samples.size();
  trim_silence(*s);
  if (s->samples.size() > before) fail("a sound grown by taking its silence off");
}

std::shared_ptr<const Sample> a_sample() {
  Sound s;
  s.rate = kRateMin;
  for (int i = 0; i < 3 * kRateMin + 80; ++i) {
    s.samples.push_back(static_cast<std::int16_t>(9000.0 * std::sin(static_cast<double>(i) * 0.3)));
  }
  return make_sample(write_wav(s), "An invented line.");
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size < 2) return 0;
  const std::string_view rest(reinterpret_cast<const char*>(data) + 2, size - 2);
  if ((data[0] & 0x80u) != 0) {
    file(rest);
    return 0;
  }
  static const std::shared_ptr<const Sample> sample = a_sample();
  const std::string base = (data[0] & 0x20u) != 0 ? "http://localhost:8080" : "http://localhost";
  const auto answers = std::make_shared<en::fuzz::Answers>();
  answers->rest = rest;
  answers->cut = data[1];
  answers->look = [&base](const en::llm::HttpRequest& r) { goes_to(base, r.url); };
  constexpr std::array kDoors = {Door::Find, Door::Speech, Door::Page, Door::Find};
  Server server;
  server.base = base;
  server.door = kDoors[data[0] & 3u];
  if ((data[0] & 0x08u) != 0) server.model = "invented";
  Client client(server, std::make_shared<en::fuzz::Wires>(answers), answers->clock);
  Line line;
  line.text = "An invented sentence.";
  line.voice = "harbour";
  if ((data[0] & 0x04u) != 0) line.sample = sample;
  for (int i = 0; i < 2; ++i) {  // the second with what the first found out
    const Reply r = client.speak(line);
    if (r.fault == Fault::None) {
      check(r.sound);
      if (loudness(r.sound) <= 0.0) fail("silence called speech");
    } else if (!r.sound.samples.empty()) {
      fail("a fault with a sound");
    }
  }
  if ((data[0] & 0x10u) != 0) {
    for (const std::string& v : client.voices()) {
      if (v.empty() || v.size() > 128) fail("a voice's name of no size, or past its size");
    }
  }
  return 0;
}
