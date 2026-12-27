// The voices from order to sound (voices.hpp), with a stand-in server and no sound device: the output lets time go by.
#include <doctest.h>

#include <chrono>
#include <thread>

#include "en/voice/voices.hpp"
#include "stand_in.hpp"

using namespace en;
using namespace en::voice;
using namespace en::voice::test;
using At = proto::SpeechState::At;
using What = proto::SpeechOrder::What;

namespace {

struct Stage {
  SpeechStandIn server;
  Voices voices{llm::make_default_transport_factory()};
  std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
  std::uint64_t skipped = 0;

  Cast cast() {
    Cast c;
    c.server.base = server.base();
    c.server.door = Door::Speech;
    c.server.model = "m";
    c.server.sample_way = SampleWay::VoiceRef;
    c.people = {"wren", "miller"};
    c.samples["wren"] = make_sample(write_wav(tone(4)), "The words of it.");
    return c;
  }
  std::uint64_t ms() const {
    return skipped +
           static_cast<std::uint64_t>(
               std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
  }
  void order(What what, proto::SpeechId id, proto::SpeechId voice, std::string text = {}, std::string who = "wren") {
    const proto::SpeechOrder o{what, id, voice, std::move(who), proto::ChrHandle{9}, std::move(text)};
    voices.take({&o, 1});
  }
  std::optional<proto::SpeechState> line(proto::SpeechId id) {
    voices.poll(ms());
    for (const proto::SpeechState& s : voices.now().lines) {
      if (s.id == id) return s;
    }
    return std::nullopt;
  }
  bool comes(proto::SpeechId id, At at, int within_ms = 4000) {
    const std::uint64_t until = ms() + static_cast<std::uint64_t>(within_ms);
    while (ms() < until) {
      if (const auto s = line(id); s && s->at == at) return true;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
  }
  // The server has had so many sentences: until then one that was asked for may still wait on our side.
  bool asked(std::size_t n) {
    for (int i = 0; i < 800; ++i) {
      if (const std::lock_guard lock(server.mutex); server.asked.size() >= n) return true;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
  }
};

}  // namespace

TEST_CASE("voices: what is said is the sentence without its quotation marks, a dash as a pause") {
  CHECK(to_say("\xE2\x80\x9CThe ford\xE2\x80\x9D is shut.") == "The ford is shut.");
  CHECK(to_say("The ford \xE2\x80\x94 the old one \xE2\x80\x94 is shut\xE2\x80\xA6") ==
        "The ford, the old one, is shut...");
  CHECK(to_say("\xE2\x80\x94 no. It\xE2\x80\x99s *shut*, \xE2\x80\x94 now") == "no. It's shut, now");
  CHECK(to_say("well-worn road") == "well-worn road");
  CHECK(to_say("  Go  on --") == "Go on");
  CHECK(to_say("...").empty());
  CHECK(to_say("\xE2\x80\xA6").empty());
  CHECK(to_say("").empty());
}

TEST_CASE("voices: dots are a pause, and what a voice would spell is said or left out") {
  CHECK(to_say("No. ...The ford is shut.") == "No. The ford is shut.");  // two sentences in one request
  CHECK(to_say("wait..., come") == "wait, come");
  CHECK(to_say("Off my ground, grr!") == "Off my ground!");
  CHECK(to_say("Grrr. Tch. Come, then.") == "Come, then.");
  CHECK(to_say("He gave a grrr of his own.") == "He gave a grrr of his own.");  // a word of the sentence
  CHECK(to_say("DON'T. I'M COLD.") == "Don't. I'm cold.");
  CHECK(to_say("I, D, and a friend") == "I, D, and a friend");
  CHECK(to_say("Kal\xC3\xA9, MIND the step") == "Kal\xC3\xA9, mind the step");
  CHECK(to_say("Hnngh!").empty());
}

TEST_CASE("voices: a sentence is made, waits for its Play, sounds and is done; those after it follow") {
  Stage s;
  s.server.reads = "voice_ref";
  s.voices.use(s.cast());
  CHECK(s.voices.now().voiced == std::vector<std::string>{"wren"});  // the other has no sample
  s.order(What::Make, 1, 100, "The ford is shut.");
  s.order(What::Make, 2, 100, "Go by the \xE2\x80\x9Cmill\xE2\x80\x9D.");
  CHECK(s.line(1)->at == At::Making);
  REQUIRE(s.comes(1, At::Ready));
  REQUIRE(s.comes(2, At::Ready));
  CHECK(s.line(1)->length_ms > 100);
  {
    const std::lock_guard lock(s.server.mutex);
    REQUIRE(s.server.asked.size() == 2);
    CHECK(s.server.asked[0].at("input") == "The ford is shut.");
    CHECK(s.server.asked[1].at("input") == "Go by the mill.");
    CHECK(s.server.asked[1].contains("voice_ref"));
  }
  CHECK(s.voices.mixer().silent());  // not before its Play
  s.order(What::Play, 1, 100);
  s.order(What::Play, 2, 100);
  REQUIRE(s.comes(1, At::Playing));
  CHECK(s.line(2)->at == At::Ready);
  REQUIRE(s.comes(2, At::Playing));
  CHECK(s.line(1)->at == At::Done);
  REQUIRE(s.comes(2, At::Done));
  CHECK(s.line(2)->heard_ms == s.line(2)->length_ms);
  s.order(What::Forget, 0, 100);
  s.voices.poll(s.ms());
  CHECK(s.voices.now().lines.empty());
  const std::vector<SpeechNote> notes = s.voices.notes();
  REQUIRE(notes.size() == 2);
  CHECK(notes[0].fault == Fault::None);
  CHECK(notes[0].letters == 17);
  CHECK(notes[0].of == Of::File);
  CHECK(notes[0].sample_ms >= 3000);
  CHECK(s.voices.notes().empty());
}

TEST_CASE(
    "voices: stopped, a sentence can be said again; dropped, it is gone; words with nothing to say fail at once") {
  Stage s;
  s.voices.use(s.cast());
  s.order(What::Make, 1, 100, "The ford is shut.");
  REQUIRE(s.comes(1, At::Ready));
  s.order(What::Play, 1, 100);
  REQUIRE(s.comes(1, At::Playing));
  s.order(What::Stop, 0, 100);
  CHECK(s.line(1)->at == At::Ready);
  CHECK(s.line(1)->heard_ms == 0);
  s.order(What::Play, 1, 100);
  REQUIRE(s.comes(1, At::Done));
  s.order(What::Make, 2, 100, "...");
  CHECK(s.line(2)->at == At::Failed);
  s.server.wait_ms = 300;
  s.order(What::Make, 3, 100, "Wait here.");
  s.order(What::Drop, 3, 100);
  CHECK_FALSE(s.line(3).has_value());
  CHECK_FALSE(s.comes(3, At::Ready, 500));
}

TEST_CASE("voices: a sound that runs on far past its sentence is left out, and the server is asked again") {
  Stage s;
  s.voices.use(s.cast());
  s.server.sound_ms = 20'000;
  for (proto::SpeechId id = 1; id <= 4; ++id) {
    s.order(What::Make, id, 100, "The ford is shut.");
    REQUIRE(s.comes(id, At::Failed));
  }
  const std::vector<SpeechNote> notes = s.voices.notes();
  REQUIRE(notes.size() == 8);  // each asked for twice
  CHECK_FALSE(notes[6].again);
  CHECK(notes[7].again);
  CHECK(notes[7].fault == Fault::TooLarge);
  CHECK_FALSE(s.voices.resting());
  s.server.sound_ms = 2'000;
  s.order(What::Make, 5, 100, "The ford is shut.");
  CHECK(s.comes(5, At::Ready));
}

TEST_CASE("voices: a sound that ran on is asked for once more; a server that broke down was asked twice already") {
  Stage s;
  s.voices.use(s.cast());
  s.server.sound_ms = 20'000;
  s.server.wait_ms = 300;
  s.order(What::Make, 1, 100, "The ford is shut.");
  std::vector<SpeechNote> notes;
  const auto told = [&] {
    for (int i = 0; i < 800 && notes.empty(); ++i) {
      s.voices.poll(s.ms());
      notes = s.voices.notes();
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return !notes.empty();
  };
  REQUIRE(told());
  s.server.sound_ms = 2'000;
  CHECK(notes[0].fault == Fault::TooLarge);
  CHECK_FALSE(notes[0].again);
  CHECK(s.line(1)->at == At::Making);  // it isn't given up
  REQUIRE(s.comes(1, At::Ready));
  notes = s.voices.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].fault == Fault::None);
  CHECK(notes[0].again);
  s.server.status = 500;
  s.order(What::Make, 3, 100, "The ford is shut.");
  REQUIRE(s.comes(3, At::Failed));
  notes = s.voices.notes();
  REQUIRE(notes.size() == 1);  // by the client's own second try, and by no more than that
  CHECK(notes[0].fault == Fault::Server);
  // Wanted no longer: said so in the log, and not asked for again.
  s.order(What::Make, 2, 100, "The ford is shut.");
  s.order(What::Drop, 2, 100);
  notes = s.voices.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].fault == Fault::Stopped);
  CHECK_FALSE(s.comes(2, At::Making, 700));
  CHECK(s.voices.notes().empty());
  CHECK_FALSE(s.voices.resting());
}

TEST_CASE("voices: a talk that ends before its voice has come says so, and how long the server had it") {
  Stage s;
  s.voices.use(s.cast());
  s.server.wait_ms = 1'500;
  s.order(What::Make, 1, 100, "The ford is shut.");
  s.order(What::Make, 2, 100, "The bridge is down.");
  REQUIRE(s.asked(1));
  s.skipped += 9'000;
  s.voices.poll(s.ms());
  s.order(What::Forget, 0, 100);
  const std::vector<SpeechNote> notes = s.voices.notes();
  REQUIRE(notes.size() == 2);
  CHECK(notes[0].fault == Fault::Stopped);
  CHECK(notes[0].took_ms >= 9'000);
  CHECK(notes[0].alone_ms >= 9'000);
  CHECK(ran_past(notes[0]) == true);
  CHECK(notes[0].sample == s.cast().samples["wren"]->id);
  CHECK(notes[1].took_ms >= 9'000);
  CHECK(notes[1].alone_ms == 0);  // it waited behind the first
  CHECK_FALSE(ran_past(notes[1]).has_value());
}

TEST_CASE("voices: how long the server had a sentence leaves out the time of one given up before it") {
  Stage s;
  s.voices.use(s.cast());
  s.server.wait_ms = 400;
  s.order(What::Make, 1, 100, "The ford is shut.");
  s.order(What::Make, 2, 100, "The bridge is down.");
  REQUIRE(s.asked(1));
  s.skipped += 9'000;
  s.voices.poll(s.ms());
  s.order(What::Drop, 1, 100);  // its words went by
  REQUIRE(s.asked(2));          // the server has the second one now
  s.skipped += 300;
  s.voices.poll(s.ms());
  s.order(What::Forget, 0, 100);  // and the talk ends
  const std::vector<SpeechNote> notes = s.voices.notes();
  REQUIRE(notes.size() == 2);
  CHECK(notes[0].alone_ms >= 9'000);
  CHECK(ran_past(notes[0]) == true);
  CHECK(notes[1].took_ms >= 9'000);
  CHECK(notes[1].alone_ms < 5'000);
  CHECK_FALSE(ran_past(notes[1]).has_value());
}

TEST_CASE("voices: a late sentence behind one that was let go tells nothing about its sample") {
  // Many a server makes the one that was let go to its end, and the next waits there.
  Stage s;
  s.voices.use(s.cast());
  s.server.wait_ms = 1'500;
  s.order(What::Make, 1, 100, "The ford is shut.");
  REQUIRE(s.asked(1));
  s.order(What::Drop, 1, 100);
  (void)s.voices.notes();
  s.server.wait_ms = 0;
  s.server.sound_ms = 100;
  const auto made = [&](proto::SpeechId id) {
    s.order(What::Make, id, 100, "The mill is shut.");
    REQUIRE(s.comes(id, At::Ready));
    const std::vector<SpeechNote> notes = s.voices.notes();
    REQUIRE(notes.size() == 1);
    return notes[0];
  };
  SpeechNote note = made(2);
  CHECK(ran_past(note) == false);  // in time, it counts
  note.alone_ms = 9'000;
  CHECK_FALSE(ran_past(note).has_value());
  note = made(3);
  note.alone_ms = 9'000;
  CHECK(ran_past(note) == true);
}

TEST_CASE("voices: a sentence that fails at both tries counts once against its sample") {
  SpeechNote n;
  n.fault = Fault::NoSound;
  CHECK(ran_past(n) == true);
  n.again = true;
  CHECK_FALSE(ran_past(n).has_value());
}

TEST_CASE("voices: whether the model ran past a sentence's end shows in how long the server took over it") {
  const auto note = [](Fault f, std::uint32_t alone_ms, std::uint32_t length_ms, std::size_t letters = 76) {
    SpeechNote n;
    n.fault = f, n.alone_ms = alone_ms, n.length_ms = length_ms, n.letters = letters;
    return ran_past(n);
  };
  CHECK(note(Fault::None, 722, 1'290) == false);     // four of the owner's, prealpha.18
  CHECK(note(Fault::None, 1'201, 5'550) == false);
  CHECK(note(Fault::None, 6'159, 5'100) == true);
  CHECK(note(Fault::Stopped, 9'000, 0, 96) == true);
  CHECK_FALSE(note(Fault::Stopped, 900, 0).has_value());
  CHECK(note(Fault::Server, 13'000, 0) == true);
  CHECK(note(Fault::NoSound, 300, 0) == true);
  for (const Fault f : {Fault::Address, Fault::NoConnection, Fault::Busy, Fault::Refused, Fault::BadRequest}) {
    CHECK_FALSE(note(f, 9'000, 0).has_value());
  }
}

TEST_CASE("voices: the second try goes before the sentences after it, which wait for it to be said") {
  Stage s;
  s.voices.use(s.cast());
  s.server.sound_ms = 20'000;
  s.server.wait_ms = 200;
  s.order(What::Make, 1, 100, "The ford is shut.");
  s.order(What::Make, 2, 100, "The bridge is down.");
  s.order(What::Make, 3, 100, "The road is long.");
  std::vector<SpeechNote> notes;
  for (int i = 0; i < 800 && notes.empty(); ++i) {
    s.voices.poll(s.ms());
    notes = s.voices.notes();
    if (notes.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  REQUIRE_FALSE(notes.empty());
  s.server.sound_ms = 2'000;
  REQUIRE(s.comes(1, At::Ready));
  CHECK(s.line(3)->at == At::Making);
  CHECK(s.comes(3, At::Ready));
}

TEST_CASE("voices: a server that fails three times on end rests, and nobody has a voice until it has") {
  Stage s;
  s.voices.use(s.cast());
  s.server.status = 400;
  for (proto::SpeechId id = 1; id <= 3; ++id) {
    CHECK_FALSE(s.voices.resting());
    s.order(What::Make, id, 100, "The ford is shut.");
    REQUIRE(s.comes(id, At::Failed));
  }
  CHECK(s.voices.resting());
  CHECK(s.voices.now().voiced.empty());
  s.server.status = 200;
  s.skipped += Voices::kRestMs;
  CHECK(s.voices.poll(s.ms()));
  CHECK_FALSE(s.voices.resting());
  CHECK(s.voices.now().voiced.size() == 1);
}

TEST_CASE("voices: one for everybody without their own; other settings end what is under way; off, nobody speaks") {
  Stage s;
  Cast c = s.cast();
  c.everyone_voice = "harbour";
  c.names = {{"Ossa", "OH-sah"}};
  s.voices.use(c);
  CHECK(s.voices.now().voiced == std::vector<std::string>{"wren", "miller"});
  s.order(What::Make, 1, 100, "The ford is shut, Ossa.", "miller");
  REQUIRE(s.comes(1, At::Ready));
  {
    const std::lock_guard lock(s.server.mutex);
    CHECK(s.server.asked.back().at("voice") == "harbour");
    CHECK(s.server.asked.back().at("input") == "The ford is shut, OH-sah.");  // a name as the player has it said
  }
  s.order(What::Play, 1, 100);
  s.voices.use(Cast{});
  s.voices.poll(s.ms());
  CHECK(s.voices.now().voiced.empty());
  CHECK(s.line(1)->at == At::Failed);
  s.order(What::Make, 2, 100, "Go by the mill.");
  CHECK(s.line(2)->at == At::Failed);
  c.on = false;  // the switch alone: nobody has a voice, and a try is still made
  s.voices.use(c);
  s.voices.poll(s.ms());
  CHECK(s.voices.now().voiced.empty());
  s.voices.try_it("This is a try.");
  CHECK(s.voices.trial().at == Trial::At::Running);
  s.voices.forget_all();
  s.voices.poll(s.ms());
  CHECK(s.voices.now().lines.empty());
}

TEST_CASE("voices: a recording is heard as it is, without a server, and the next one stops it") {
  Stage s;
  Sound sound{24000, std::vector<std::int16_t>(24000, 9000)};
  s.voices.play(sound);
  CHECK_FALSE(s.voices.mixer().silent());
  s.voices.play(sound);
  CHECK_FALSE(s.voices.mixer().silent());
  s.voices.poll(s.ms());
  CHECK(s.voices.now().lines.empty());  // nobody's line
  CHECK(s.voices.trial().at == Trial::At::None);
}

TEST_CASE("voices: a try as a character is made from their sample, and as nobody from the first there is") {
  Stage s;
  Cast c = s.cast();
  c.on = false;  // the page tries with the switch off too
  c.samples["miller"] = make_sample(write_wav(tone(5)), "Another's words.", true);
  s.voices.use(c);
  const auto said_with = [&](std::string_view as) {
    s.voices.try_it("This is a try.", as);
    CHECK(s.voices.trial().persona == as);
    for (int i = 0; i < 800 && s.voices.trial().at == Trial::At::Running; ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
      s.voices.poll(s.ms());
    }
    CHECK(s.voices.trial().note.fault == Fault::None);
    CHECK(s.voices.trial().persona == as);
    const std::lock_guard lock(s.server.mutex);
    return s.server.asked.empty() ? json() : s.server.asked.back();
  };
  const json wren = said_with("wren"), miller = said_with("miller"), nobody = said_with("");
  CHECK(wren["input"] == "This is a try.");
  CHECK(wren.dump() != miller.dump());
  CHECK(miller.dump().find("Another's words.") != std::string::npos);
  CHECK(wren.dump().find("The words of it.") != std::string::npos);
  CHECK(nobody == miller);
}

TEST_CASE("voices: a line tells whose voice it was asked for in, so that a log shows which recordings a server refuses") {
  const auto tried = [](auto&& change, std::string_view as) {
    Stage s;
    Cast c = s.cast();
    change(c);
    s.voices.use(c);
    s.voices.try_it("This is a try.", as);
    return s.voices.trial().at == Trial::At::Done ? s.voices.trial().note : [&] {
      for (int i = 0; i < 800 && s.voices.trial().at == Trial::At::Running; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        s.voices.poll(s.ms());
      }
      return s.voices.trial().note;
    }();
  };
  const auto game = [](Cast& c) { c.samples["wren"] = make_sample(write_wav(tone(5)), "Its words.", true); };
  CHECK(tried([](Cast&) {}, "wren").of == Of::File);
  const SpeechNote taken = tried(game, "wren");
  CHECK(taken.of == Of::Game);
  CHECK(taken.sample_ms == 5000);
  const SpeechNote unsent = tried(
      [&](Cast& c) {
        game(c);
        c.server.base.clear();
      },
      "wren");
  CHECK(unsent.fault == Fault::Address);
  CHECK(unsent.of == Of::Game);
  CHECK(tried([](Cast& c) { c.everyone = make_sample(write_wav(tone(4)), "For all."); }, "miller").of == Of::Everyone);
  const auto named = [](Cast& c) { c.samples.clear(), c.everyone_voice = "narrator"; };
  CHECK(tried(named, "miller").of == Of::Named);
  CHECK(tried(named, "miller").sample_ms == 0);
  CHECK(tried([](Cast& c) { c.samples.clear(); }, "miller").of == Of::Any);
  CHECK(of_name(Of::Game) == "game");
}

TEST_CASE("voices: the player's own try says one sentence and tells how it went") {
  Stage s;
  s.voices.try_it("This is a try.");
  CHECK(s.voices.trial().at == Trial::At::Done);  // no server
  CHECK(s.voices.trial().note.fault == Fault::Address);
  s.voices.use(s.cast());
  s.voices.try_it("This is a try.");
  CHECK(s.voices.trial().at == Trial::At::Running);
  for (int i = 0; i < 800 && s.voices.trial().at == Trial::At::Running; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    s.voices.poll(s.ms());
  }
  CHECK(s.voices.trial().note.fault == Fault::None);
  CHECK(s.voices.trial().note.length_ms > 100);
  CHECK_FALSE(s.voices.mixer().silent());
  CHECK(s.voices.now().lines.empty());
}

TEST_CASE("voices: the player has the voice they chose for themself, never the one that is everybody's") {
  Stage s;
  Cast c = s.cast();
  c.people.emplace_back(proto::kPlayerVoice);
  c.everyone_voice = "harbour";
  s.voices.use(c);
  CHECK(s.voices.now().voiced == std::vector<std::string>{"wren", "miller"});
  c.samples.emplace(std::string(proto::kPlayerVoice), c.samples.at("wren"));  // another's
  s.voices.use(c);
  CHECK(s.voices.now().voiced == std::vector<std::string>{"wren", "miller", "you"});
}

TEST_CASE("voices: a server that keeps voices by name is told the speaker's, and the player's is the Tarnished's") {
  PageStandIn page;
  Voices voices{llm::make_default_transport_factory()};
  Cast c;
  c.server.base = page.base();
  c.server.door = Door::Page;
  c.people = {"wren"};
  c.samples["wren"] = make_sample(write_wav(tone(4)), "");
  c.samples[std::string(proto::kPlayerVoice)] = make_sample(write_wav(tone(5)), "");
  voices.use(std::move(c));
  voices.called("wren", "Wren of the Ford");
  std::uint64_t ms = 0;
  const auto sent = [&](proto::SpeechId id, std::string who) {
    const proto::SpeechOrder o{What::Make, id, 100, std::move(who), proto::ChrHandle{9}, "Well met."};
    voices.take({&o, 1});
    for (int i = 0; i < 800; ++i) {
      voices.poll(ms += 5);
      if (!voices.notes().empty()) break;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    const std::lock_guard lock(page.mutex);
    const std::size_t from = page.last_upload.find("filename=\"") + 10;
    return page.last_upload.substr(from, page.last_upload.find('"', from) - from);
  };
  CHECK(sent(1, "wren") == "Wren of the Ford.wav");
  CHECK(sent(2, std::string(proto::kPlayerVoice)) == "Tarnished.wav");
}
