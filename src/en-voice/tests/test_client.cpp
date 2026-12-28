#include <doctest.h>

#include <chrono>
#include <thread>

#include "en/voice/client.hpp"
#include "en/voice/speech.hpp"
#include "stand_in.hpp"

using namespace en::voice;
using namespace en::voice::test;
using namespace std::chrono_literals;

namespace {

std::shared_ptr<const Sample> sample(double seconds = 5) { return make_sample(write_wav(tone(seconds, 16000)), "A word or two."); }

Line line(std::string text, std::string voice = {}, std::shared_ptr<const Sample> from = nullptr) {
  Line out;
  out.text = std::move(text);
  out.voice = std::move(voice);
  out.sample = std::move(from);
  return out;
}

Client client(const std::string& base, Door door = Door::Find) {
  Server s;
  s.base = base;
  s.door = door;
  return Client(std::move(s), en::llm::make_default_transport_factory());
}

}  // namespace

TEST_CASE("speech address: this PC and the home network, in the forms people type; nothing beyond") {
  const auto home = [](const char* d) { return "http://10." + std::string(d) + ":7860"; };
  CHECK(check_server(" localhost:8000/ ").base == "http://localhost:8000");
  CHECK(check_server("http://localhost:8000/v1").base == "http://localhost:8000");
  CHECK(check_server("http://localhost:8000/v1/audio/speech").base == "http://localhost:8000");
  CHECK(check_server("http://0.0.0.0:7860").base == "http://localhost:7860");
  CHECK(check_server(home("1.2.3")).base == home("1.2.3"));
  CHECK(check_server(home("1.2.3").substr(7)).base == home("1.2.3"));
  for (const char* typed : {"https://speech.example.com", "http://speech.example.com", "https://8.8.8.8", "speech-pc:7860"}) {
    CAPTURE(typed);
    CHECK(check_server(typed).base.empty());
    CHECK(check_server(typed).elsewhere);
  }
  for (const char* typed : {"", "   ", "http://", "ftp://localhost", "http://a:b@localhost:1", "localhost:99999"}) {
    CAPTURE(typed);
    CHECK(check_server(typed).base.empty());
    CHECK_FALSE(check_server(typed).elsewhere);
  }
  Client c = client("https://speech.example.com");
  CHECK(c.speak(line("Well met.")).fault == Fault::Address);
}

TEST_CASE("speech sample: a recording of three to thirty seconds, known by its content") {
  CHECK_FALSE(make_sample("no sound", ""));
  CHECK_FALSE(sample(2));
  CHECK_FALSE(sample(31));
  const auto a = sample(5), b = sample(5), c = sample(6);
  REQUIRE(a);
  CHECK(a->id.size() == 16);
  CHECK(a->id == b->id);
  CHECK(a->id != c->id);
  const auto worded = make_sample(a->wav, "Well met.");
  REQUIRE(worded);
  CHECK(worded->id != a->id);
  CHECK(worded->sound == a->sound);
  CHECK(c->sound != a->sound);
}

TEST_CASE("speech server: a sentence is made, its silent ends gone, by the model the server names") {
  SpeechStandIn s;
  Client c = client(s.base());
  const Reply r = c.speak(line("Well met.", "harbour"));
  CHECK(r.fault == Fault::None);
  CHECK(r.status == 200);
  CHECK(r.sound.rate == 24000);
  CHECK(r.sound.seconds() == doctest::Approx(0.62).epsilon(0.03));
  CHECK(c.door() == Door::Speech);
  REQUIRE(s.asked.size() == 1);
  CHECK(s.asked[0] == json{{"input", "Well met."}, {"model", "invented-voice-model"}, {"response_format", "wav"}, {"voice", "harbour"}});
  CHECK(c.voices() == std::vector<std::string>{"harbour", "quarry", "mill"});
  CHECK(c.speak(line("  ")).fault == Fault::NoSound);
  s.raw = true;
  CHECK(c.speak(line("Raw samples.")).sound.seconds() == doctest::Approx(0.62).epsilon(0.03));
}

TEST_CASE("speech server: the way it takes a sample is found once, and kept") {
  const std::pair<const char*, SampleWay> ways[] = {
      {"voice_ref", SampleWay::VoiceRef}, {"ref_audio", SampleWay::RefAudio}, {"references", SampleWay::References}};
  for (const auto& [field, way] : ways) {
    CAPTURE(field);
    SpeechStandIn s;
    s.reads = field;
    Client c = client(s.base());
    CHECK(c.speak(line("Well met.", "harbour", sample())).fault == Fault::None);
    CHECK(c.sample_way() == way);
    REQUIRE(s.asked.size() == 4);  // three broken ones and the sentence
    CHECK(s.asked[3].contains(field));
    CHECK_FALSE(s.asked[3].contains("voice"));  // the sample goes before a name
    CHECK(c.speak(line("Again.", "", sample())).fault == Fault::None);
    CHECK(s.asked.size() == 5);
  }
  SpeechStandIn none;
  Client c = client(none.base());
  CHECK(c.speak(line("Well met.", "", sample())).fault == Fault::TakesNoSample);
  CHECK(c.speak(line("Well met.", "", sample())).fault == Fault::TakesNoSample);
  CHECK(none.asked.size() == 3);  // not asked again
}

TEST_CASE("speech server: its faults, each by its own name; a 5xx is tried once more") {
  SpeechStandIn s;
  Client c = client(s.base());
  s.fail_first = 1;
  CHECK(c.speak(line("Well met.")).fault == Fault::None);
  s.fail_first = 2;
  CHECK(c.speak(line("Well met.")).fault == Fault::Server);
  const std::pair<int, Fault> all[] = {{400, Fault::BadRequest}, {401, Fault::Refused},    {404, Fault::NotFound},
                                       {413, Fault::TooLarge},   {422, Fault::BadRequest}, {429, Fault::Busy},
                                       {503, Fault::Busy}};
  for (const auto& [status, fault] : all) {
    CAPTURE(status);
    s.status = status;
    const Reply r = c.speak(line("Well met."));
    CHECK(r.fault == fault);
    CHECK(r.status == status);
  }
  std::string gone;
  {
    SpeechStandIn short_lived;
    gone = short_lived.base();
  }
  Client nobody = client(gone);
  CHECK(nobody.speak(line("Well met.")).fault == Fault::NoConnection);
}

TEST_CASE("speech server: a sentence that takes too long, or is no longer wanted, ends at once") {
  SpeechStandIn s;
  s.wait_ms = 5000;
  Server at;
  at.base = s.base();
  at.timeout = 300ms;
  Client c(at, en::llm::make_default_transport_factory());
  const Reply late = c.speak(line("Well met."));
  CHECK(late.fault == Fault::TimedOut);
  CHECK(late.took < 2s);
  Client slow = client(s.base());
  std::atomic<bool> stop{false};
  std::thread later([&] {
    std::this_thread::sleep_for(150ms);
    stop = true;
  });
  const Reply r = slow.speak(line("Well met."), &stop);
  later.join();
  CHECK(r.fault == Fault::Stopped);
  CHECK(r.took < 2s);
}

TEST_CASE("speech page: the sample is handed in once, the sound fetched from the page's own address") {
  PageStandIn p;
  Client c = client(p.base());
  CHECK(c.speak(line("Well met.")).fault == Fault::NeedsSample);
  CHECK(c.door() == Door::Page);
  const auto s = sample();
  const Reply r = c.speak(line("Well \"met\".", "", s));
  CHECK(r.fault == Fault::None);
  CHECK(r.sound.seconds() == doctest::Approx(0.62).epsilon(0.03));
  const std::size_t at = p.last_upload.find("RIFF");
  REQUIRE(at != std::string::npos);
  const std::string sent = p.last_upload.substr(at, s->wav.size());
  REQUIRE(sent.size() == s->wav.size());
  std::size_t other = 0;
  for (std::size_t i = 0; i < sent.size(); ++i) {
    if (sent[i] == s->wav[i]) continue;
    ++other;
    CHECK((static_cast<unsigned char>(sent[i]) ^ static_cast<unsigned char>(s->wav[i])) == 1);  // no ear can tell
  }
  CHECK(other > 0);
  CHECK(other < sent.size() / 100);
  REQUIRE(p.last_data.size() == 29);
  CHECK(p.last_data[0] == 0);  // as the page gives it
  CHECK(p.last_data[1] == "Well \"met\".");
  CHECK(p.last_data[2] == "en-us");
  CHECK(p.last_data[3]["path"] == "kept/sample 1.wav");
  CHECK(p.last_data[4].is_null());
  CHECK(p.last_data[28] == 28);
  CHECK(c.speak(line("Again.", "", s)).fault == Fault::None);
  CHECK(p.uploads == 1);
  p.forgets = true;  // started anew: the sample is handed in once more
  CHECK(c.speak(line("Again.", "", s)).fault == Fault::None);
  CHECK(p.uploads == 2);
  p.fails = true;
  CHECK(c.speak(line("Again.", "", s)).fault == Fault::Server);
}

TEST_CASE("speech page: one without a prefix is known too") {
  PageStandIn p;
  p.prefix = "";
  Client c = client(p.base());
  CHECK(c.speak(line("Well met.", "", sample())).fault == Fault::None);
  CHECK(c.door() == Door::Page);
}

TEST_CASE("speech page: a prefix that doesn't begin with a slash leads to nobody else") {
  // Every answer is the page's word for its prefix; what counts is where the next request goes.
  struct Wire final : en::llm::Transport {
    explicit Wire(std::vector<std::string>& to) : urls(to) {}
    int start(const en::llm::HttpRequest& r) override {
      urls.push_back(r.url);
      return 1;
    }
    void cancel(int /*exchange*/) override {}
    void wait(std::chrono::milliseconds /*most*/, std::vector<en::llm::TransportEvent>& out) override {
      using Kind = en::llm::TransportEventKind;
      for (const Kind kind : {Kind::Head, Kind::Data, Kind::Done}) {
        en::llm::TransportEvent e;
        e.exchange = 1;
        e.kind = kind;
        e.status = 200;
        if (kind == Kind::Data) e.data = R"({"api_prefix":"7/gradio_api"})";
        out.push_back(std::move(e));
      }
    }
    std::vector<std::string>& urls;
  };
  struct Wires final : en::llm::TransportFactory {
    std::unique_ptr<en::llm::Transport> open() override { return std::make_unique<Wire>(urls); }
    std::vector<std::string> urls;
  };
  const auto wires = std::make_shared<Wires>();
  Server server;
  server.base = "http://localhost:80";
  Client c(std::move(server), wires);
  CHECK(c.speak(line("Well met.", "", sample())).fault != Fault::None);
  REQUIRE(wires->urls.size() > 1);
  for (const std::string& url : wires->urls) CHECK(url.starts_with("http://localhost:80/"));
}

TEST_CASE("speech page: one that worked at a sentence for seconds and then broke down isn't asked for it again") {
  PageStandIn p;
  Client c = client(p.base());
  p.fails = true;
  CHECK(c.speak(line("Well met.", "", sample())).fault == Fault::Server);
  CHECK(p.calls == 2);  // it said so at once: it may have been started anew
  p.works_ms = 2300;
  const Reply r = c.speak(line("Well met.", "", sample()));
  CHECK(r.fault == Fault::Server);
  CHECK(r.took < 4000ms);
  CHECK(p.calls == 3);
  Line own = line("Well met.", "", sample());
  own.unasked = true;  // nobody waits for this one: it is asked for once more all the same
  p.works_ms = 2100;
  CHECK(c.speak(own).fault == Fault::Server);
  CHECK(p.calls == 5);
}

TEST_CASE("speech page: a proxy that takes the page's calls and doesn't say so; a recording's name is the speaker's") {
  PageStandIn p;
  p.bare = true;
  Client c = client(p.base());
  CHECK(c.speak(line("Well met.")).fault == Fault::NeedsSample);
  CHECK(c.door() == Door::Page);
  const auto s = sample();
  CHECK(c.speak(line("Well met.", "", s)).fault == Fault::None);
  REQUIRE(p.last_data.size() == 27);
  CHECK(p.last_data[0].is_null());
  CHECK(p.last_data[1] == "Well met.");
  CHECK(p.last_data[3]["path"] == "kept/sample 1.wav");
  CHECK(p.last_upload.find("filename=\"EldenNet.wav\"") != std::string::npos);  // nobody's own
  // The same recording with its words written down since is the same voice there: not handed in again.
  CHECK(c.speak(line("Again.", "", make_sample(s->wav, "Well met."))).fault == Fault::None);
  CHECK(p.uploads == 1);
  const auto as = [&](const char* who, std::shared_ptr<const Sample> from) {
    Line l = line("Well met.", "", std::move(from));
    l.called = who;
    CHECK(c.speak(l).fault == Fault::None);
    return p.last_upload;
  };
  const auto sound_of = [](const std::string& upload) { return upload.substr(upload.find("RIFF")); };
  const std::string wren = as("Andr\xC3\xA9 Wren", s);
  CHECK(wren.find("filename=\"Andre Wren.wav\"") != std::string::npos);
  CHECK(p.uploads == 2);
  // Another who speaks from the same recording has a voice of their own there, and hands in one that differs.
  const std::string miller = as("Miller", s);
  CHECK(miller.find("filename=\"Miller.wav\"") != std::string::npos);
  CHECK(p.uploads == 3);
  CHECK(sound_of(miller) != sound_of(wren));
  (void)as("Andr\xC3\xA9 Wren", s);
  CHECK(p.uploads == 3);
  // Another recording of theirs goes under the same name.
  const std::string later = as("Andr\xC3\xA9 Wren", sample(7));
  CHECK(later.find("filename=\"Andre Wren.wav\"") != std::string::npos);
  CHECK(p.uploads == 4);
}

TEST_CASE("speech queue: sentences come back in their order; what isn't wanted doesn't") {
  SpeechStandIn s;
  Speech speech(en::llm::make_default_transport_factory());
  CHECK(speech.ask(line("Nobody listens yet.")) == 0);
  Server at;
  at.base = s.base();
  speech.use(at);
  const auto all = [&](std::size_t n) {
    std::vector<Made> got;
    for (int i = 0; i < 500 && got.size() < n; ++i) {
      for (Made& m : speech.take()) got.push_back(std::move(m));
      std::this_thread::sleep_for(10ms);
    }
    return got;
  };
  const std::uint64_t one = speech.ask(line("One.")), two = speech.ask(line("Two."));
  REQUIRE(one != 0);
  std::vector<Made> got = all(2);
  REQUIRE(got.size() == 2);
  CHECK(got[0].job == one);
  CHECK(got[1].job == two);
  CHECK(got[1].reply.fault == Fault::None);
  s.wait_ms = 3000;
  const std::uint64_t cut = speech.ask(line("Cut off.")), never = speech.ask(line("Never begun."));
  std::this_thread::sleep_for(100ms);
  speech.drop(never);
  speech.drop(cut);
  s.wait_ms = 0;
  const std::uint64_t after = speech.ask(line("After."));
  got = all(1);
  REQUIRE(got.size() == 1);
  CHECK(got[0].job == after);
  // The server holds one line, so that nothing leaves the queue while it is being filled.
  const auto asked = [&] {
    const std::lock_guard lock(s.mutex);
    return s.asked.size();
  };
  const std::size_t before = asked();
  s.wait_ms = 20000;
  CHECK(speech.ask(line("Held.")) != 0);
  for (int i = 0; i < 1000 && asked() == before; ++i) std::this_thread::sleep_for(10ms);
  REQUIRE(asked() == before + 1);
  for (std::size_t i = 0; i < Speech::kQueueMost; ++i) CHECK(speech.ask(line("Many.")) != 0);
  CHECK(speech.ask(line("One too many.")) == 0);
  speech.drop_all();
  s.wait_ms = 0;
  for (int i = 0; i < 200 && !speech.idle(); ++i) std::this_thread::sleep_for(10ms);
  CHECK(speech.idle());
}
