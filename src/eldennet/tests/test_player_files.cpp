// The player's own sound files as EldenNet hands them to the reader (O277; player_files.hpp), asked for through
// Recordings: in which pieces, in a process of which game, and what is told of a file that can't be used, or when the
// process stops. The reader is the test's own, and every byte is invented.
#include <doctest.h>

#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "en/shell/recordings.hpp"
#include "scripted_reader.hpp"

using namespace en::shell;
using en::shell::test::Scripted;
namespace msg = en::dk::messages;
using What = Recordings::Note::What;
using When = Recordings::When;
using Kind = PlayerFile::Kind;
using Why = PlayerFile::Why;

namespace {

constexpr std::uint32_t kPiece = static_cast<std::uint32_t>(msg::kMostAsked);

struct Rig {
  explicit Rig(std::string game = "C:\\Games\\Somewhere\\eldenring.exe")
      : recordings(process, files, "9.9.9", std::move(game)) {}
  Scripted process, files;
  Recordings recordings;
  std::uint64_t now = 1'000'000;

  void step(std::uint64_t ms = 50, bool may = true) {
    now += ms;
    recordings.step(may, now);
  }
  // From a file that waits to a reader that is up and has its first piece.
  void open() {
    const int before = files.starts;
    step();
    REQUIRE(files.starts == before + 1);
    REQUIRE(files.asked.back() == msg::Question{msg::NoGame{}});
    files.ready("9.9.9");
    step();
  }
  msg::File piece() {
    const auto* q = std::get_if<msg::File>(&files.asked.back());
    REQUIRE(q != nullptr);
    return *q;
  }
  msg::FileSound wanted() {
    const auto* q = std::get_if<msg::FileSound>(&files.asked.back());
    REQUIRE(q != nullptr);
    return *q;
  }
  void took() {
    msg::FileTaken a;
    a.id = piece().id;
    files.say(a);
    step();
  }
  // The last piece's answer.
  void whole(Kind kind, Why why, std::uint32_t samples, bool longer = false) {
    msg::FileTaken a;
    a.id = piece().id;
    a.whole = true;
    a.kind = kind;
    a.why = why;
    a.rate = 44'100, a.channels = 2;
    a.total = samples;
    a.longer = longer;
    files.say(a);
    step();
  }
  void sound(std::uint32_t samples, std::uint32_t total, std::uint32_t rate = msg::kFileRate) {
    msg::SoundFound a;
    a.id = wanted().id;
    a.rate = rate;
    a.total = total;
    a.sound.assign(std::size_t{2} * samples, '\x02');
    files.say(a);
    step();
  }
  Recordings::Heard only() {
    auto heard = recordings.take_heard();
    REQUIRE(heard.size() == 1);
    return std::move(heard[0]);
  }
  std::string why(std::uint32_t ref) {
    const auto h = only();
    CHECK(h.ref == ref);
    const auto* w = std::get_if<std::string_view>(&h.what);
    REQUIRE(w != nullptr);
    return std::string(*w);
  }
};

std::string bytes(std::size_t n) {
  std::string out(n, '\0');
  for (std::size_t i = 0; i < n; ++i) out[i] = static_cast<char>(i * 7 + i / 251);
  return out;
}

}  // namespace

TEST_CASE("player files: a file goes in pieces, and its sound comes back whole under one number") {
  Rig r;
  const std::string file = bytes(2 * kPiece + 10);
  const std::uint32_t ref = r.recordings.file(file);
  CHECK(ref != 0);
  CHECK_FALSE(r.recordings.idle());
  r.open();
  CHECK(r.process.starts == 0);  // the game is not opened for it
  std::string got;
  for (const std::uint32_t n : {kPiece, kPiece, 10u}) {
    const msg::File p = r.piece();
    CHECK(p.total == file.size());
    CHECK(p.from == got.size());
    CHECK(p.bytes.size() == n);
    got += p.bytes;
    CHECK(r.recordings.take_heard().empty());
    if (got.size() < file.size()) r.took();
  }
  CHECK(got == file);
  const std::uint32_t total = msg::kMostSamplesAtOnce + 24'000;
  r.whole(Kind::Mp3, Why::Ok, total);
  CHECK(r.wanted().from == 0);
  r.sound(msg::kMostSamplesAtOnce, total);
  CHECK(r.recordings.take_heard().empty());
  CHECK(r.wanted().from == msg::kMostSamplesAtOnce);
  r.sound(24'000, total);
  const auto h = r.only();
  CHECK(h.ref == ref);
  const auto* f = std::get_if<PlayerFile>(&h.what);
  REQUIRE(f != nullptr);
  CHECK(f->kind == Kind::Mp3);
  CHECK(f->why == Why::Ok);
  CHECK(std::pair{f->rate, f->channels} == std::pair{44'100u, 2u});
  CHECK(f->millis == 21'000);
  CHECK_FALSE(f->longer);
  CHECK(f->samples.size() == std::size_t{2} * total);
  CHECK(r.recordings.idle());
  const auto notes = r.recordings.take_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].what == What::File);
  CHECK(notes[0].how == "ok");
  CHECK(notes[0].kind == "mp3");
  CHECK(notes[0].count == 21'000);
  CHECK(notes[0].ms == 5 * 50);
  // It stays a while for the next one, and then it goes.
  r.step(PlayerFiles::kLingerMs - 1);
  CHECK(r.files.ends == 0);
  r.step(1);
  CHECK(r.files.ends == 1);
}

TEST_CASE("player files: of a long one the ten minutes that were read, and that there was more") {
  Rig r;
  (void)r.recordings.file("a long one");
  r.open();
  r.whole(Kind::Wav, Why::Ok, msg::kMostFileSamples, true);
  for (std::uint32_t from = 0; from < msg::kMostFileSamples; from += msg::kMostSamplesAtOnce) {
    REQUIRE(r.wanted().from == from);
    r.sound(msg::kMostSamplesAtOnce, msg::kMostFileSamples);
  }
  const auto h = r.only();
  const auto& f = std::get<PlayerFile>(h.what);
  CHECK(f.longer);
  CHECK(f.millis == 600'000);
  CHECK(f.samples.size() == std::size_t{2} * msg::kMostFileSamples);
}

TEST_CASE("player files: one that can't be used is an answer of its own, and the next one is read") {
  Rig r;
  const std::uint32_t a = r.recordings.file("an odd one"), b = r.recordings.file("a wrong one");
  r.open();
  r.whole(Kind::Xwm, Why::Unsupported, 0);
  auto h = r.only();
  CHECK(h.ref == a);
  const auto* f = std::get_if<PlayerFile>(&h.what);
  REQUIRE(f != nullptr);
  CHECK(f->kind == Kind::Xwm);
  CHECK(f->why == Why::Unsupported);
  CHECK(f->samples.empty());
  CHECK(r.piece().from == 0);
  CHECK(r.piece().bytes == "a wrong one");
  r.whole(Kind::Other, Why::Malformed, 0);
  h = r.only();
  CHECK(h.ref == b);
  CHECK(std::get<PlayerFile>(h.what).why == Why::Malformed);
  CHECK(r.files.starts == 1);
  // What never goes to the reader: nothing at all, and more than it takes.
  const std::uint32_t c = r.recordings.file("");
  h = r.only();
  CHECK(h.ref == c);
  CHECK(std::get<PlayerFile>(h.what).why == Why::Malformed);
  (void)r.recordings.file(std::string(kPlayerFileMost + 1, 'x'));
  CHECK(std::get<PlayerFile>(r.only().what).why == Why::TooLarge);
}

TEST_CASE("player files: neither the game nor a question about it is waited for") {
  SUBCASE("no game is known, and somebody is spoken to") {
    Rig r{""};
    const std::uint32_t who = r.recordings.who(When::Soon);
    r.step();
    CHECK(r.why(who) == "no_game");
    const std::uint32_t ref = r.recordings.file("a sound");
    r.step(50, false);
    r.files.ready("9.9.9");
    r.step(50, false);
    r.whole(Kind::Wav, Why::Ok, 24);
    r.sound(24, 24);
    CHECK(r.only().ref == ref);
  }
  SUBCASE("the game's question takes its time") {
    Rig r;
    const std::uint32_t who = r.recordings.who(When::Soon);
    r.step();
    r.process.ready("9.9.9");
    r.step();
    const std::uint32_t ref = r.recordings.file("a sound");
    r.open();
    r.whole(Kind::Wav, Why::Ok, 24);
    r.sound(24, 24);
    // Each answer is there for whoever has its number, and the other stays.
    CHECK_FALSE(r.recordings.take_heard(who).has_value());
    msg::SpeakersFound f;
    f.id = std::get<msg::Speakers>(r.process.asked.back()).id;
    r.process.say(f);
    r.step();
    const auto theirs = r.recordings.take_heard(who);
    REQUIRE(theirs.has_value());
    CHECK(std::holds_alternative<Speakers>(theirs->what));
    CHECK(r.only().ref == ref);
  }
}

TEST_CASE("player files: one that nobody waits for any more is not told, and the next begins anew") {
  Rig r;
  const std::uint32_t a = r.recordings.file(bytes(3 * kPiece)), b = r.recordings.file("the second");
  const std::uint32_t c = r.recordings.file("the third");
  r.open();
  r.recordings.drop(b);
  r.took();
  CHECK(r.piece().from == kPiece);
  r.recordings.drop(a);
  r.took();
  CHECK(r.piece().from == 0);
  CHECK(r.piece().bytes == "the third");
  r.whole(Kind::Wav, Why::Ok, 24);
  r.sound(24, 24);
  CHECK(r.only().ref == c);
  const auto notes = r.recordings.take_notes();
  REQUIRE(notes.size() == 2);
  CHECK(notes[0].how == "dropped");
  // The session's end tells nobody anything.
  (void)r.recordings.file("the fourth");
  r.step();
  r.recordings.close(r.now);
  CHECK(r.recordings.idle());
  CHECK(r.files.ends == 1);
  r.step(60'000);
  CHECK(r.files.starts == 1);
  CHECK(r.recordings.take_heard().empty());
}

TEST_CASE("player files: a process that stops takes its file with it, and no other") {
  Rig r;
  const std::uint32_t a = r.recordings.file(bytes(2 * kPiece)), b = r.recordings.file("the second");
  r.open();
  std::string why = "broken";
  SUBCASE("it crashed") {
    r.files.open = false;
    r.files.code = 4;
    why = "ended";
    r.step();
  }
  SUBCASE("it says nothing") {
    why = "no_answer";
    r.step(PlayerFiles::kAnswerMs);
  }
  SUBCASE("it has the whole file before it was given that") { r.whole(Kind::Wav, Why::Ok, 24); }
  SUBCASE("it wants more when there is no more") {
    r.took();
    r.took();
  }
  SUBCASE("its sound has another rate") {
    r.took();
    r.whole(Kind::Wav, Why::Ok, 24);
    r.sound(24, 24, 48'000);
  }
  SUBCASE("or none of what is left") {
    r.took();
    r.whole(Kind::Wav, Why::Ok, 24);
    r.sound(0, 24);
  }
  CHECK(r.why(a) == why);
  const auto notes = r.recordings.take_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].what == What::File);
  CHECK(notes[0].how == why);
  CHECK(notes[0].exit == r.files.code);
  r.files.code.reset();
  if (r.files.starts == 1) {
    r.open();
  } else {
    r.files.ready("9.9.9");
    r.step();
  }
  CHECK(r.files.starts == 2);
  r.whole(Kind::Fuz, Why::Ok, 24);
  r.sound(24, 24);
  CHECK(r.only().ref == b);
}

TEST_CASE("player files: a process that goes while it has none takes nothing with it") {
  Rig r;
  const std::uint32_t a = r.recordings.file("the first");
  r.open();
  r.whole(Kind::Wav, Why::Ok, 24);
  r.sound(24, 24);
  CHECK(r.only().ref == a);
  // It stays for the next one, ends by itself, and only then the next one comes.
  r.files.open = false;
  r.files.code = 4;
  const std::uint32_t b = r.recordings.file("the second");
  r.open();  // a new process, in the same step
  CHECK(r.recordings.take_heard().empty());
  SUBCASE("and the new one reads it") {
    r.whole(Kind::Mp3, Why::Ok, 24);
    r.sound(24, 24);
    CHECK(r.only().ref == b);
  }
  SUBCASE("a new one that goes too takes it") {
    r.files.open = false;
    r.step();
    CHECK(r.why(b) == "ended");
  }
  CHECK(r.recordings.idle());
}

TEST_CASE("player files: one that goes as soon as it is up isn't started for ever") {
  Rig r;
  const std::uint32_t a = r.recordings.file("the first");
  r.step();
  r.files.ready("9.9.9");
  r.files.open = false;
  r.step();
  r.step();
  CHECK(r.why(a) == "ended");
  CHECK(r.files.starts == 1);
}

TEST_CASE("player files: a step soon is asked for while pieces go to and fro, and no longer") {
  Rig r;
  CHECK_FALSE(r.recordings.quick());
  (void)r.recordings.file(bytes(2 * kPiece));
  CHECK_FALSE(r.recordings.quick());
  r.open();
  CHECK(r.recordings.quick());
  r.took();
  CHECK_FALSE(r.recordings.quick());  // it has all of it, and reads
  r.whole(Kind::Wav, Why::Ok, 24);
  CHECK(r.recordings.quick());
  r.sound(24, 24);
  CHECK_FALSE(r.recordings.quick());
  CHECK(r.recordings.idle());
}

TEST_CASE("player files: with no program each one is told so, and too many are too") {
  Rig r;
  SUBCASE("no program") {
    r.files.started = ReaderProcess::Started::NoProgram;
    const std::uint32_t a = r.recordings.file("one"), b = r.recordings.file("another");
    r.step();
    CHECK(r.why(a) == "no_program");
    r.step();
    CHECK(r.why(b) == "no_program");
    CHECK(r.recordings.idle());
  }
  SUBCASE("another build's") {
    const std::uint32_t a = r.recordings.file("one");
    r.step();
    r.files.ready("9.9.8");
    r.step();
    CHECK(r.why(a) == "release");
  }
  SUBCASE("too many") {
    for (std::size_t i = 0; i < PlayerFiles::kMostWaiting; ++i) (void)r.recordings.file("one");
    CHECK(r.recordings.take_heard().empty());
    CHECK(r.why(r.recordings.file("one more")) == "full");
  }
}
