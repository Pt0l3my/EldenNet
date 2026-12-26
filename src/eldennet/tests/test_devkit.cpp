// Tools › Devkit's side of the devkit's reader (devkit.hpp; proposal 0013 §13): when the process is started and ended,
// what it is asked, and what is made of its answers, of its silence and of nonsense, with a process of the test's own.
#include <doctest.h>

#include <deque>
#include <limits>
#include <string>
#include <variant>
#include <vector>

#include "en/shell/devkit.hpp"

using en::shell::Devkit;
using en::shell::ReaderProcess;
namespace msg = en::dk::messages;
using en::overlay::DevkitFault;
using State = en::overlay::DevkitFacts::State;
using Why = en::overlay::DevkitFacts::Why;

namespace {

constexpr const char* kGame = "C:\\Games\\Somewhere\\eldenring.exe";

class Scripted final : public ReaderProcess {
 public:
  Started started = Started::Yes;
  bool takes = true;    // what it is given
  bool open = true;     // its end of the pipe
  std::optional<std::uint32_t> code;
  int starts = 0, ends = 0;
  std::vector<msg::Question> asked;
  std::string to_come;

  Started start() override {
    ++starts;
    open = true;
    to_come.clear();
    return started;
  }
  bool give(std::string_view bytes) override {
    if (!takes) return false;
    std::array<char, msg::kLengthsBytes> begin{};
    REQUIRE(bytes.size() >= begin.size());
    std::copy_n(bytes.begin(), begin.size(), begin.begin());
    const auto lengths = msg::question_lengths(begin);
    REQUIRE(lengths.has_value());
    REQUIRE(bytes.size() == begin.size() + lengths->head + lengths->body);
    auto question = msg::read_question(bytes.substr(begin.size(), lengths->head),
                                       bytes.substr(begin.size() + lengths->head));
    REQUIRE(question.has_value());
    asked.push_back(std::move(*question));
    return true;
  }
  bool take(std::string& into) override {
    into += std::exchange(to_come, {});
    return open;
  }
  std::optional<std::uint32_t> end() override {
    ++ends;
    return code;
  }
  void says(const msg::Answer& a) { to_come += msg::bytes_of(a); }
};

msg::Ready ready() {
  msg::Ready r;
  r.label = "0.1.0-test";
  r.game = {{3, 14, 15, 0}};
  r.archives = 9;
  r.usable = 9;
  r.oodle = msg::Outcome::Ok;
  r.lowered = true;
  return r;
}

// An invented pack: two images the reader shows, and one of a form it doesn't.
msg::PackFound pack(std::uint32_t id) {
  using Format = msg::PackFound::Format;
  msg::PackFound p;
  p.id = id;
  p.quality = msg::PackFound::Quality::High;
  p.before = 99;
  p.images = {{"lamp", Format::Bc7, 160, 160, 1, 8}, {"wick", Format::Bc1, 600, 300, 3, 1}, {"", Format::Other, 64, 64, 0, 1}};
  p.more = 3;
  return p;
}

// An invented model of three pieces, one of which can't be read.
msg::ModelFound model(std::uint32_t id) {
  msg::ModelFound m;
  m.id = id;
  m.has = true;
  m.before = 40;
  m.after = 60;
  m.size = {1'204, 2'050, 800};
  m.triangles = 1'500;
  m.pieces = {{msg::Outcome::Ok, 700, 1'200, true}, {msg::Outcome::Malformed, 0, 0}, {msg::Outcome::Ok, 160, 300}};
  m.more = 2;
  return m;
}

struct Bench {
  Scripted process;
  Devkit kit{process, "0.1.0-test", kGame};
  std::uint64_t now = 1'000;

  void step(std::uint64_t ms = 100, bool open = true, bool allowed = true) {
    now += ms;
    kit.step(allowed, {open, false, false}, now);
  }
  // Game texts open alone.
  void texts_step(std::uint64_t ms = 100) {
    now += ms;
    kit.step(true, {false, true, false}, now);
  }
  // Game map open alone.
  void map_step(std::uint64_t ms = 100) {
    now += ms;
    kit.step(true, {false, false, true}, now);
  }
  // Game pictures open alone.
  void pictures_step(std::uint64_t ms = 100) {
    now += ms;
    Devkit::Open open;
    open.pictures = true;
    kit.step(true, open, now);
  }
  // Game models open alone.
  void models_step(std::uint64_t ms = 100) {
    now += ms;
    Devkit::Open open;
    open.models = true;
    kit.step(true, open, now);
  }
  std::uint32_t last_id() const { return msg::id_of(process.asked.back()); }
  // Opened and asked for its check, which is yet to be answered.
  void checking() {
    step();
    process.says(ready());
    step();
    REQUIRE(kit.facts().checking);
  }
  // Opened, and its check answered.
  void up() {
    checking();
    msg::Checked c;
    c.id = last_id();
    c.millis = 420;
    process.says(c);
    step();
    REQUIRE(kit.facts().checked);
    REQUIRE(std::holds_alternative<msg::Words>(process.asked.back()));
    msg::WordsFound w;
    w.id = last_id();
    process.says(w);
    step();
    REQUIRE(kit.facts().own.known);
    (void)kit.take_notes();
  }
  // Opened for Game texts, with an invented list: two tables of the items' and one of the menus'.
  void listed() {
    texts_step();
    process.says(ready());
    texts_step();
    REQUIRE(std::get<msg::Tables>(process.asked.back()).binder == msg::Binder::Items);
    process.says(msg::TablesFound{last_id(), 0, {{10, 40, 30}, {11, 5, 0}}});
    texts_step();
    REQUIRE(std::get<msg::Tables>(process.asked.back()).binder == msg::Binder::Menus);
    process.says(msg::TablesFound{last_id(), 1, {{10, 3, 3}}});
    texts_step();
    (void)kit.take_notes();
  }
  // Opened for Game map, with invented maps.
  void mapped() {
    map_step();
    process.says(ready());
    map_step();
    REQUIRE(std::holds_alternative<msg::Maps>(process.asked.back()));
    CHECK(kit.facts().map.reading);
    process.says(msg::MapsFound{last_id(), 700, 300, 0});
    map_step();
    REQUIRE(kit.facts().map.known);
    (void)kit.take_notes();
  }
  void draw(std::uint64_t reply, std::uint8_t column = 0) {
    kit.draw({reply, {en::overlay::DevkitSheet::Under, 1, column, 5}}, now);
  }
  // Opened for Game pictures, with an invented count.
  void pictured() {
    pictures_step();
    process.says(ready());
    pictures_step();
    REQUIRE(std::holds_alternative<msg::Packs>(process.asked.back()));
    CHECK(kit.facts().pictures.listing);
    process.says(msg::PacksFound{last_id(), 1'200, 1u});
    pictures_step();
    REQUIRE(kit.facts().pictures.known);
    (void)kit.take_notes();
  }
  // And with number 100 shown.
  void shown() {
    kit.look({100, 0});
    pictures_step();
    REQUIRE(std::holds_alternative<msg::Pack>(process.asked.back()));
    process.says(pack(last_id()));
    pictures_step();
    REQUIRE(kit.facts().pictures.shown.has_value());
  }
  void draw_picture(std::uint64_t reply, std::uint8_t level, std::uint8_t column, std::uint8_t row) {
    kit.draw({reply, {en::overlay::DevkitSheet::Picture, level, column, row}}, now);
  }
  // Opened for Game models, with an invented count.
  void modelled() {
    models_step();
    process.says(ready());
    models_step();
    REQUIRE(std::holds_alternative<msg::Models>(process.asked.back()));
    CHECK(kit.facts().models.listing);
    process.says(msg::ModelsFound{last_id(), 12, 40u});
    models_step();
    REQUIRE(kit.facts().models.known);
    (void)kit.take_notes();
  }
  // And with number 50 shown.
  void model_shown() {
    kit.turn(en::overlay::DevkitModelAsk{50, std::nullopt, 0, 0});
    models_step();
    REQUIRE(std::holds_alternative<msg::Model>(process.asked.back()));
    process.says(model(last_id()));
    models_step();
    REQUIRE(kit.facts().models.shown.has_value());
  }
  void draw_model(std::uint64_t reply, std::uint8_t level, std::uint8_t column, std::uint8_t row) {
    kit.draw({reply, {en::overlay::DevkitSheet::Model, level, column, row}}, now);
  }
  const msg::Text& last_text() const { return std::get<msg::Text>(process.asked.back()); }
};
using Has = en::overlay::DevkitTexts::Shown::Has;
using Binder = en::overlay::DevkitBinder;

}  // namespace

TEST_CASE("devkit: nothing starts before the player has agreed and a tool is open") {
  Bench b;
  b.step(100, true, false);
  b.step(100, false, true);
  b.kit.check();
  b.step(100, true, false);
  CHECK(b.process.starts == 0);
  CHECK(b.kit.facts().state == State::Closed);
  CHECK(b.kit.take_notes().empty());
}

TEST_CASE("devkit: it is started, told the game, asked for the self-test, and its answers are the facts") {
  Bench b;
  b.step();
  CHECK(b.process.starts == 1);
  REQUIRE(b.process.asked.size() == 1);
  CHECK(std::get<msg::Open>(b.process.asked[0]).executable == kGame);
  CHECK(b.kit.facts().state == State::Opening);
  b.step();
  CHECK(b.process.asked.size() == 1);  // no question before it is ready
  b.process.says(ready());
  b.step(250);
  const auto& f = b.kit.facts();
  CHECK(f.state == State::Open);
  CHECK(f.version == std::array<std::uint32_t, 4>{3, 14, 15, 0});
  CHECK(f.archives == 9);
  CHECK(f.usable == 9);
  CHECK(f.oodle == DevkitFault::None);
  CHECK(f.lowered);
  CHECK(f.checking);
  CHECK_FALSE(f.checked);
  REQUIRE(b.process.asked.size() == 2);
  msg::Checked c;
  c.id = std::get<msg::Check>(b.process.asked[1]).id;
  CHECK(c.id == 1);
  c.parts = {msg::Outcome::Ok,   msg::Outcome::NotFound, msg::Outcome::Damaged, msg::Outcome::NoOodle,
             msg::Outcome::NoKey, msg::Outcome::Busy,     msg::Outcome::Unsupported};
  c.millis = 77;
  // An answer that comes in pieces is taken once it is whole.
  const std::string whole = msg::bytes_of(c);
  for (const char byte : whole.substr(0, whole.size() - 1)) {
    b.process.to_come = byte;
    b.step(1);
    CHECK_FALSE(f.checked);
  }
  b.process.to_come = whole.back();
  b.step(1);
  CHECK(f.checked);
  CHECK_FALSE(f.checking);
  CHECK(f.millis == 77);
  CHECK(f.parts == std::array<DevkitFault, 7>{DevkitFault::None, DevkitFault::NotFound, DevkitFault::Damaged,
                                              DevkitFault::NoOodle, DevkitFault::NoKey, DevkitFault::Busy,
                                              DevkitFault::Unsupported});
  // The log's words: the questions, the time each took and how they went, and nothing that was said.
  const auto notes = b.kit.take_notes();
  REQUIRE(notes.size() == 3);
  CHECK(notes[0].what == Devkit::Note::What::Started);
  CHECK(notes[1].what == Devkit::Note::What::Asked);
  CHECK(notes[1].asked == "open");
  CHECK(notes[1].how == "ok");
  CHECK(notes[1].ms == 350);
  CHECK(notes[2].asked == "check");
  CHECK(notes[2].how == "ok");
}

TEST_CASE("devkit: EldenNet's own texts are compared once the self-test is answered, and the log gets our places") {
  using Kind = msg::WordsFound::Kind;
  Bench b;
  b.checking();
  const auto& own = b.kit.facts().own;
  CHECK_FALSE(own.comparing);  // one after the other: the self-test is what the player waits for
  msg::Checked c;
  c.id = b.last_id();
  b.process.says(c);
  b.step();
  CHECK(own.comparing);
  CHECK_FALSE(own.known);
  REQUIRE(std::holds_alternative<msg::Words>(b.process.asked.back()));
  (void)b.kit.take_notes();
  b.step(Devkit::kAnswerMs + 1'000);  // it takes as long as it needs
  CHECK(b.kit.facts().state == State::Open);
  b.process.says(msg::WordsFound{b.last_id(), 300, 420'000, 9'000, 1, 1,
                                 {{"personas/some_one.toml", 40, 12, 7, 2, Kind::Whole},
                                  {"world/a.toml", 3, 1, 6, 1, Kind::Name}}, 812});
  b.step();
  CHECK(own.known);
  CHECK_FALSE(own.comparing);
  CHECK((own.files == 300 && own.words == 420'000 && own.texts == 9'000 && own.lines == 1 && own.names == 1));
  REQUIRE(own.places.size() == 2);
  CHECK(own.places[0].file == "personas/some_one.toml");
  CHECK((own.places[0].line == 40 && own.places[0].word == 12 && own.places[0].words == 7 && own.places[0].texts == 2));
  CHECK(own.places[0].kind == en::overlay::DevkitOwnWords::Kind::Whole);
  CHECK(own.places[1].kind == en::overlay::DevkitOwnWords::Kind::Name);
  const auto notes = b.kit.take_notes();
  REQUIRE(notes.size() == 2);
  CHECK((notes[0].what == Devkit::Note::What::Asked && notes[0].asked == "words" && notes[0].how == "ok"));
  CHECK_FALSE(notes[0].own.has_value());
  CHECK((notes[1].what == Devkit::Note::What::Own && notes[1].ms == 812));
  REQUIRE(notes[1].own.has_value());
  CHECK(notes[1].own->places.size() == 2);
  const std::size_t asked = b.process.asked.size();
  b.step();
  CHECK(b.process.asked.size() == asked);  // once for each opening

  // A fault is its own row's, and the rest stands.
  Bench f;
  f.checking();
  c.id = f.last_id();
  f.process.says(c);
  f.step();
  f.process.says(msg::Fault{f.last_id(), msg::Outcome::NoOodle});
  f.step();
  CHECK((f.kit.facts().own.known && f.kit.facts().own.why == DevkitFault::NoOodle));
  CHECK(f.kit.facts().state == State::Open);

  // Another answer than its own, and none at all.
  for (const bool answers : {true, false}) {
    Bench n;
    n.checking();
    c.id = n.last_id();
    n.process.says(c);
    n.step();
    if (answers) n.process.says(msg::MapsFound{n.last_id(), 1, 1, 1});
    n.step(answers ? 100 : Devkit::kWordsMs);
    CHECK(n.kit.facts().state == State::Stopped);
    CHECK(n.kit.facts().why == (answers ? Why::Broken : Why::NoAnswer));
  }
}

TEST_CASE("devkit: Check my game opens the game anew, and never in the middle of an opening or a check") {
  Bench b;
  b.up();
  b.kit.check();
  b.step();
  CHECK(b.process.ends == 1);
  CHECK(b.process.starts == 2);
  CHECK(b.kit.facts().state == State::Opening);
  CHECK_FALSE(b.kit.facts().checked);  // what was found before the game was opened anew says nothing of it now
  auto notes = b.kit.take_notes();
  REQUIRE(notes.size() == 2);
  CHECK(notes[0].what == Devkit::Note::What::Closed);
  CHECK(notes[1].what == Devkit::Note::What::Started);
  b.kit.check();
  b.step();
  b.process.says(ready());
  b.step();
  b.kit.check();
  b.step();
  CHECK(b.kit.facts().checking);
  CHECK(b.process.starts == 2);
  CHECK(b.last_id() == 3);
  b.process.says(msg::Fault{b.last_id(), msg::Outcome::Failed});
  b.step();
  CHECK(b.kit.facts().checked);
  CHECK(b.kit.facts().parts[0] == DevkitFault::Failed);
  b.step();
  CHECK(b.process.starts == 2);  // the presses in between are forgotten
  CHECK(b.process.asked.size() == 6);  // each opening's: to open, the self-test, and EldenNet's own texts
}

TEST_CASE("devkit: it ends a few seconds after the last tool closed, and at once when the agreement goes") {
  Bench b;
  b.up();
  b.step(4'000, false);
  CHECK(b.process.ends == 0);
  b.step(500, true);  // the page was loaded again
  b.step(4'900, false);
  CHECK(b.process.ends == 0);
  b.step(100, false);
  CHECK(b.process.ends == 1);
  CHECK(b.kit.facts().state == State::Closed);
  CHECK_FALSE(b.kit.facts().checked);
  auto notes = b.kit.take_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].what == Devkit::Note::What::Closed);
  b.step(60'000, false);
  CHECK(b.process.starts == 1);

  b.up();  // a tool is opened again: another process, and its self-test
  CHECK(b.process.starts == 2);
  b.step(100, true, false);
  CHECK(b.process.ends == 2);
  CHECK(b.kit.facts().state == State::Closed);
}

TEST_CASE("devkit: what stops it, and that nothing but the player starts it again") {
  Bench b;
  const auto stopped = [&](Why why) {
    CHECK(b.kit.facts().state == State::Stopped);
    CHECK(b.kit.facts().why == why);
    const int starts = b.process.starts;
    b.step(20'000, false);
    b.step(20'000);
    CHECK(b.process.starts == starts);
    CHECK(b.kit.facts().state == State::Stopped);
    const auto notes = b.kit.take_notes();
    REQUIRE_FALSE(notes.empty());
    CHECK(notes.back().what == Devkit::Note::What::Stopped);
    b.kit.check();
  };
  SUBCASE("no program, or Windows starts none") {
    b.process.started = ReaderProcess::Started::NoProgram;
    b.step();
    stopped(Why::NoProgram);
    b.process.started = ReaderProcess::Started::No;
    b.step();
    stopped(Why::NoStart);
    b.process.started = ReaderProcess::Started::Yes;
    b.step();
    CHECK(b.kit.facts().state == State::Opening);
  }
  SUBCASE("it closes its end, with its code in the log") {
    b.step();
    b.process.open = false;
    b.process.code = 4;
    b.step();
    CHECK(b.process.ends == 1);
    stopped(Why::Ended);
    b.step();
    CHECK(b.kit.facts().state == State::Opening);
  }
  SUBCASE("it takes no question") {
    b.process.takes = false;
    b.step();
    stopped(Why::Ended);
  }
  SUBCASE("it cannot open the game: it says why, and closes") {
    b.step();
    b.process.says(msg::Fault{0, msg::Outcome::Busy});
    b.process.open = false;
    b.step();
    CHECK(b.kit.facts().game == DevkitFault::Busy);
    stopped(Why::NoGame);
  }
  SUBCASE("it is of another release") {
    b.step();
    auto r = ready();
    r.label = "0.1.0-other";
    b.process.says(r);
    b.step();
    stopped(Why::Release);
    CHECK(b.process.asked.size() == 1);  // and it was asked nothing more
  }
  SUBCASE("no answer in time: thirty seconds for the first, ten for the others") {
    b.step();
    b.step(29'999);
    CHECK(b.kit.facts().state == State::Opening);
    b.step(1);
    stopped(Why::NoAnswer);
    b.checking();
    b.step(9'999);
    CHECK(b.kit.facts().checking);
    b.step(1);
    stopped(Why::NoAnswer);
  }
  SUBCASE("nonsense") {
    const auto nonsense = [&](const std::string& bytes) {
      b.up();
      b.process.to_come = bytes;
      b.step();
      stopped(Why::Broken);
    };
    nonsense(std::string(64, '\xff'));
    nonsense(msg::bytes_of(msg::Answer(ready())));  // a second one
    nonsense(msg::bytes_of(msg::Checked{}));        // an answer nobody waits for
    b.checking();
    msg::MapsFound other;  // to another question than was asked
    other.id = b.last_id();
    b.process.says(other);
    b.step();
    stopped(Why::Broken);
    b.step();
    msg::Checked early;  // before it is ready
    early.id = 1;
    b.process.says(early);
    b.step();
    stopped(Why::Broken);
  }
}

TEST_CASE("devkit: Game texts asks for the lists of both files, and no self-test") {
  Bench b;
  b.listed();
  CHECK(b.process.asked.size() == 3);
  const auto& t = b.kit.facts().texts;
  CHECK(t.binders[0].known);
  CHECK(t.binders[1].known);
  CHECK_FALSE(t.listing);
  REQUIRE(t.tables.size() == 3);
  CHECK(t.tables[0].binder == Binder::Items);
  CHECK(t.tables[1].table == 11);
  CHECK(t.tables[1].numbers == 5);
  CHECK(t.tables[1].texts == 0);
  CHECK(t.tables[2].binder == Binder::Menus);
  b.texts_step();
  CHECK(b.process.asked.size() == 3);  // once
  b.step();                            // Tools › Devkit is opened: its self-test then
  CHECK(std::holds_alternative<msg::Check>(b.process.asked.back()));

  Bench one;  // a file that cannot be read leaves the other's list
  one.texts_step();
  one.process.says(ready());
  one.texts_step();
  one.process.says(msg::Fault{one.last_id(), msg::Outcome::Damaged});
  one.texts_step();
  one.process.says(msg::TablesFound{one.last_id(), 0, {{3, 1, 1}}});
  one.texts_step();
  CHECK(one.kit.facts().texts.binders[0].why == DevkitFault::Damaged);
  CHECK(one.kit.facts().texts.tables.size() == 1);
  CHECK(one.process.asked.size() == 3);
}

TEST_CASE("devkit: a text is asked for one at a time, the one asked for last, and a table opens at its first") {
  Bench b;
  b.listed();
  const auto& t = b.kit.facts().texts;
  b.kit.show({Binder::Menus, 10, std::nullopt});
  b.texts_step();
  CHECK(t.reading);
  CHECK(b.last_text().binder == msg::Binder::Menus);
  CHECK(b.last_text().number == std::numeric_limits<std::int32_t>::min());
  b.process.says(msg::TextFound{b.last_id(), msg::TextFound::Has::NoNumber, std::nullopt, 7, {}});
  b.texts_step();
  CHECK_FALSE(t.shown.has_value());  // not yet: its number is known now, and the text asked for
  CHECK(b.last_text().number == 7);
  b.process.says(msg::TextFound{b.last_id(), msg::TextFound::Has::Text, std::nullopt, 9, "invented"});
  b.texts_step();
  REQUIRE(t.shown.has_value());
  CHECK(t.shown->ask == en::overlay::DevkitAsk{Binder::Menus, 10, 7});
  CHECK(t.shown->has == Has::Text);
  CHECK(t.shown->text == "invented");
  CHECK_FALSE(t.shown->before.has_value());
  CHECK(t.shown->after == 9);
  // The log has the question's word and how it went, and neither the table, the number nor the text.
  for (const Devkit::Note& n : b.kit.take_notes()) {
    CHECK(n.asked == "text");
    CHECK(n.how == "ok");
  }

  const std::size_t before = b.process.asked.size();
  b.kit.show({Binder::Items, 10, 100});
  b.texts_step();
  b.kit.show({Binder::Items, 10, 200});
  b.texts_step();
  b.kit.show({Binder::Items, 10, 300});
  b.texts_step();
  CHECK(b.process.asked.size() == before + 1);
  b.process.says(msg::TextFound{b.last_id(), msg::TextFound::Has::NoText, 90, 110, {}});
  b.texts_step();
  CHECK(t.shown->ask.number == 100);
  CHECK(t.shown->has == Has::NoText);
  CHECK(b.process.asked.size() == before + 2);
  CHECK(b.last_text().number == 300);
  b.process.says(msg::Fault{b.last_id(), msg::Outcome::Busy});
  b.texts_step();
  CHECK(t.shown->why == DevkitFault::Busy);
  CHECK(t.shown->ask.number == 300);

  b.kit.show({Binder::Items, 11, std::nullopt});  // a table without a text
  b.texts_step();
  b.process.says(msg::TextFound{b.last_id(), msg::TextFound::Has::NoNumber, std::nullopt, std::nullopt, {}});
  b.texts_step();
  CHECK_FALSE(t.shown->ask.number.has_value());
  CHECK(t.shown->why == DevkitFault::None);
  CHECK_FALSE(t.reading);
}

TEST_CASE("devkit: what was asked for and shown goes with the reader") {
  Bench b;
  b.listed();
  b.kit.show({Binder::Items, 10, 1});
  b.texts_step();
  b.kit.show({Binder::Items, 10, 2});
  b.kit.step(false, {false, true, false}, b.now += 100);  // the agreement is taken back
  CHECK(b.kit.facts().state == State::Closed);
  CHECK(b.kit.facts().texts.tables.empty());
  b.listed();
  b.texts_step();
  CHECK(std::holds_alternative<msg::Tables>(b.process.asked.back()));

  b.kit.show({Binder::Items, 10, 1});  // another question's answer
  b.texts_step();
  b.process.says(msg::TablesFound{b.last_id(), 0, {}});
  b.texts_step();
  CHECK(b.kit.facts().why == Why::Broken);
  b.kit.check();
  b.listed();
  CHECK_FALSE(b.kit.facts().texts.shown.has_value());
}

TEST_CASE("devkit: Game map asks which maps there are once, and each opening of the game has a number of its own") {
  Bench b;
  b.mapped();
  CHECK(b.process.asked.size() == 2);
  const auto& f = b.kit.facts();
  CHECK(f.opened == 1);
  CHECK(f.map.places == std::array<std::uint32_t, 3>{700, 300, 0});
  CHECK(f.map.why == DevkitFault::None);
  CHECK_FALSE(f.map.reading);
  b.map_step();
  CHECK(b.process.asked.size() == 2);
  b.kit.check();
  b.mapped();
  CHECK(f.opened == 2);

  b.kit.check();
  b.map_step();
  b.process.says(ready());
  b.map_step();
  b.process.says(msg::Fault{b.last_id(), msg::Outcome::NotFound});
  b.map_step();
  CHECK(f.map.known);
  CHECK(f.map.why == DevkitFault::NotFound);
  b.kit.check();
  b.map_step();
  b.process.says(ready());
  b.map_step();
  b.process.says(msg::TablesFound{b.last_id(), 0, {}});  // another question's answer
  b.map_step();
  CHECK(f.why == Why::Broken);
}

TEST_CASE("devkit: tiles are asked for at once, several at a time, and each is answered with its own reply handle") {
  Bench b;
  b.mapped();
  const std::size_t before = b.process.asked.size();
  b.draw(71, 1);
  b.draw(72, 2);
  b.draw(73, 3);
  REQUIRE(b.process.asked.size() == before + 3);
  const auto asked = [&](std::size_t i) { return std::get<msg::Tile>(b.process.asked[before + i]); };
  CHECK(asked(0).map == msg::Map::Under);
  CHECK(asked(0).level == 1);
  CHECK(asked(0).column == 1);
  CHECK(asked(0).row == 5);
  CHECK(b.kit.take_tiles().empty());
  const std::string pixels(msg::kTileBytes, 'p');
  b.process.says(msg::TileDrawn{asked(0).id, 9, pixels});
  b.process.says(msg::TileDrawn{asked(1).id, 0, {}});
  b.map_step(40);
  auto drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 2);
  CHECK(drawn[0].reply == 71);
  CHECK(drawn[0].pixels == std::vector<std::uint8_t>(pixels.begin(), pixels.end()));
  CHECK(drawn[1].reply == 72);
  CHECK(drawn[1].pixels.empty());
  CHECK(b.kit.take_tiles().empty());
  b.process.says(msg::Fault{asked(2).id, msg::Outcome::Damaged});
  b.map_step(60);
  drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 1);
  CHECK(drawn[0].reply == 73);
  CHECK(drawn[0].pixels.empty());
  CHECK(b.kit.facts().map.failed == 1);
  CHECK(b.kit.facts().map.last == DevkitFault::Damaged);
  CHECK(b.kit.facts().state == State::Open);

  // The log tells the tiles together: how many, the slowest, and those that failed; at most one line in half a minute.
  auto notes = b.kit.take_notes();
  b.map_step(Devkit::kTilesMs);
  for (Devkit::Note& n : b.kit.take_notes()) notes.push_back(n);
  std::uint32_t tiles = 0, failed = 0;
  for (const Devkit::Note& n : notes) {
    CHECK(n.what == Devkit::Note::What::Tiles);
    tiles += n.tiles;
    failed += n.failed;
  }
  CHECK(notes.size() <= 2);
  CHECK(notes.back().how == "damaged");
  CHECK(notes.back().ms == 100);
  CHECK(tiles == 3);
  CHECK(failed == 1);
  b.map_step(Devkit::kTilesMs);
  CHECK(b.kit.take_notes().empty());
}

TEST_CASE("devkit: a tile nobody can draw is answered with none, so that no view waits for it") {
  Bench b;
  b.draw(1);  // nothing runs
  REQUIRE(b.kit.take_tiles().size() == 1);
  b.mapped();
  for (std::uint64_t reply = 1; reply <= Devkit::kMostTiles + 2; ++reply) b.draw(reply);
  auto drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 2);  // past what the reader takes at once
  CHECK(drawn[0].reply == Devkit::kMostTiles + 1);
  b.kit.step(false, {false, false, true}, b.now += 10);  // the agreement is taken back
  drawn = b.kit.take_tiles();
  CHECK(drawn.size() == Devkit::kMostTiles);
  for (const auto& t : drawn) CHECK(t.pixels.empty());

  b.mapped();
  b.draw(5);
  b.process.takes = false;  // it takes no question any more
  b.draw(6);
  CHECK(b.kit.facts().why == Why::Ended);
  drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 2);
  CHECK(drawn[0].reply == 5);
  CHECK(drawn[1].reply == 6);
  b.process.takes = true;
  b.kit.check();
  b.mapped();
  b.draw(7);
  b.process.says(msg::MapsFound{b.last_id(), 1, 1, 1});  // another question's answer
  b.map_step();
  CHECK(b.kit.facts().why == Why::Broken);
  drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 1);
  CHECK(drawn[0].reply == 7);
}

TEST_CASE("devkit: Game pictures asks how many there are once, then for one number's pack at a time") {
  Bench b;
  const auto& p = b.kit.facts().pictures;
  b.pictured();
  CHECK(p.known);
  CHECK_FALSE(p.listing);
  CHECK(p.count == 1'200);
  CHECK(p.first == 1);
  CHECK(p.turn == 0);
  const std::size_t before = b.process.asked.size();
  CHECK(before == 2);  // `open` and the list; no self-test
  b.pictures_step();
  CHECK(b.process.asked.size() == before);

  b.kit.look({100, 0});
  b.pictures_step();
  CHECK(p.reading);
  b.kit.look({7, 0});
  b.kit.look({8, 0});  // meanwhile: the last one counts, once the reader has answered
  b.pictures_step();
  REQUIRE(b.process.asked.size() == before + 1);
  CHECK(std::get<msg::Pack>(b.process.asked.back()).number == 100);
  b.process.says(pack(b.last_id()));
  b.pictures_step();
  REQUIRE(p.shown.has_value());
  CHECK(p.shown->ask == en::overlay::DevkitPictureAsk{100, 0});
  CHECK(p.shown->has);
  CHECK_FALSE(p.shown->low);
  CHECK(p.shown->before == 99);
  CHECK_FALSE(p.shown->after.has_value());
  CHECK(p.shown->more == 3);
  REQUIRE(p.shown->images.size() == 3);
  CHECK(p.shown->images[0].name == "lamp");
  CHECK(p.shown->images[0].format == "BC7");
  CHECK(p.shown->images[0].shows);
  CHECK(p.shown->images[1].width == 600);
  CHECK_FALSE(p.shown->images[2].shows);  // of a form the reader doesn't unpack
  CHECK(p.shown->images[2].format == "Not known");
  CHECK(p.turn == 1);
  CHECK(en::overlay::devkit_picture(p) != nullptr);

  // The last one asked for meanwhile: not there, with its neighbours.
  CHECK(std::get<msg::Pack>(b.process.asked.back()).number == 8);
  msg::PackFound none;
  none.id = b.last_id();
  none.before = 7;
  none.after = 0xFFFF'FFFFu;  // no page could ask for that one
  b.process.says(none);
  b.pictures_step();
  CHECK_FALSE(p.shown->has);
  CHECK(p.shown->before == 7);
  CHECK_FALSE(p.shown->after.has_value());
  CHECK(p.turn == 2);

  // One that can't be read keeps its neighbours too; and the reader's own fault has none.
  b.kit.look({9, 0});
  b.pictures_step();
  none.id = b.last_id();
  none.quality = msg::PackFound::Quality::Low;
  none.why = msg::Outcome::Damaged;
  b.process.says(none);
  b.pictures_step();
  CHECK(p.shown->why == DevkitFault::Damaged);
  CHECK(p.shown->before == 7);
  CHECK(en::overlay::devkit_picture(p) == nullptr);
  b.kit.look({9, 0});  // again: it is asked for again
  b.pictures_step();
  b.process.says(msg::Fault{b.last_id(), msg::Outcome::Busy});
  b.pictures_step();
  CHECK(p.shown->why == DevkitFault::Busy);
  CHECK_FALSE(p.shown->before.has_value());

  // The log has the questions' words and how they went, and nothing of an answer.
  std::vector<std::string_view> packs;
  for (const Devkit::Note& n : b.kit.take_notes()) {
    if (n.asked == "pack") packs.push_back(n.how);
  }
  CHECK(packs == std::vector<std::string_view>{"ok", "ok", "damaged", "busy"});

  // Anew, the turn goes on from where it was, so that no view keeps an old picture's tiles.
  const std::uint32_t turn = p.turn;
  b.kit.check();
  b.pictured();
  CHECK_FALSE(p.shown.has_value());
  b.shown();
  CHECK(p.turn == turn + 1);

  b.kit.check();
  b.pictures_step();
  b.process.says(ready());
  b.pictures_step();
  b.process.says(msg::Fault{b.last_id(), msg::Outcome::NoKey});
  b.pictures_step();
  CHECK(p.known);
  CHECK(p.why == DevkitFault::NoKey);
  b.kit.look({1, 0});
  b.pictures_step();
  b.process.says(msg::PacksFound{b.last_id(), 1, 1u});  // another question's answer
  b.pictures_step();
  CHECK(b.kit.facts().why == Why::Broken);
}

TEST_CASE("devkit: a picture's tile is cut from the reader's, and one of another picture is not shown") {
  Bench b;
  const auto& p = b.kit.facts().pictures;
  b.pictured();
  b.draw_picture(1, 4, 0, 0);  // none is shown yet
  REQUIRE(b.kit.take_tiles().size() == 1);
  b.shown();
  const std::size_t before = b.process.asked.size();

  // The first image, 160 by 160: the square's coarsest level is the reader's only tile as it is.
  b.draw_picture(2, 4, 0, 0);
  // Its finest: each pixel of the reader's 16 times, 10 tiles across; past them there is nothing to ask for.
  b.draw_picture(3, 0, 9, 0);
  b.draw_picture(4, 0, 10, 0);
  REQUIRE(b.process.asked.size() == before + 2);
  auto drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 1);
  CHECK(drawn[0].reply == 4);
  const auto asked = std::get<msg::Image>(b.process.asked[before]);
  CHECK(asked.number == 100);
  CHECK(asked.image == 0);
  CHECK(asked.level == 0);
  std::string pixels(msg::kTileBytes, '\0');
  const std::size_t at = 144 * 4;  // the pixel that lies in the top left corner of the tile at 9, 0
  for (std::size_t i = 0; i < 4; ++i) pixels[at + i] = static_cast<char>(i + 1);
  for (std::size_t i = before; i < before + 2; ++i) {
    b.process.says(msg::ImageDrawn{msg::id_of(b.process.asked[i]), 1, pixels});
  }
  b.pictures_step(40);
  drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 2);
  CHECK(drawn[0].reply == 2);
  CHECK(drawn[0].pixels == std::vector<std::uint8_t>(pixels.begin(), pixels.end()));
  CHECK(drawn[1].reply == 3);
  REQUIRE(drawn[1].pixels.size() == msg::kTileBytes);
  CHECK(drawn[1].pixels[0] == 1);
  CHECK(drawn[1].pixels[4 * 15 + 3] == 4);
  CHECK(drawn[1].pixels[4 * 16] == 0);

  // Another image of the pack: nothing is asked for but its tiles, and what is on its way for the first goes unseen.
  b.draw_picture(5, 4, 0, 0);
  const std::uint32_t old = b.last_id(), turn = p.turn;
  b.kit.look({100, 1});
  b.pictures_step();
  CHECK(p.shown->ask.image == 1);
  CHECK(p.turn == turn + 1);
  CHECK_FALSE(p.reading);
  b.kit.look({100, 1});  // the one shown
  b.pictures_step();
  CHECK(p.turn == turn + 1);
  b.draw_picture(6, 2, 2, 1);  // 600 by 300: at the level of its own size, its last tile across
  const auto second = std::get<msg::Image>(b.process.asked.back());
  CHECK(second.image == 1);
  CHECK(second.level == 0);
  CHECK(second.column == 2);
  CHECK(second.row == 1);
  b.process.says(msg::Fault{old, msg::Outcome::Damaged});
  b.process.says(msg::ImageDrawn{second.id, 0, {}});  // wholly clear
  b.pictures_step();
  drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 2);
  for (const auto& t : drawn) CHECK(t.pixels.empty());
  CHECK(p.failed == 0);  // the first picture's
  b.draw_picture(7, 2, 0, 0);
  b.process.says(msg::Fault{b.last_id(), msg::Outcome::Damaged});
  b.pictures_step();
  CHECK(p.failed == 1);
  CHECK(p.last == DevkitFault::Damaged);
  CHECK(b.kit.facts().map.failed == 0);
  CHECK(b.kit.take_tiles().size() == 1);
  b.kit.look({100, 0});  // a count of its own for each picture
  b.pictures_step();
  CHECK(p.failed == 0);

  // The two kinds' tiles share what the reader takes at once.
  (void)b.kit.take_notes();
  for (std::uint64_t i = 0; i < Devkit::kMostTiles; ++i) b.draw_picture(20 + i, 4, 0, 0);
  CHECK(b.kit.take_tiles().empty());
  b.draw(99);
  drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 1);
  CHECK(drawn[0].reply == 99);
  b.process.says(msg::TileDrawn{b.last_id() - static_cast<std::uint32_t>(Devkit::kMostTiles) + 1, 0, {}});  // a map's
  b.pictures_step();
  CHECK(b.kit.facts().why == Why::Broken);
  CHECK(b.kit.take_tiles().size() == Devkit::kMostTiles);
}

TEST_CASE("devkit: Game models asks how many there are once, then for one number at a time") {
  using Ask = en::overlay::DevkitModelAsk;
  Bench b;
  const auto& m = b.kit.facts().models;
  b.modelled();
  CHECK_FALSE(m.listing);
  CHECK(m.count == 12);
  CHECK(m.first == 40);
  CHECK(m.views == 0);
  const std::size_t before = b.process.asked.size();
  CHECK(before == 2);  // `open` and the count
  b.models_step();
  CHECK(b.process.asked.size() == before);

  b.kit.turn(Ask{50, std::nullopt, 3, -1});
  b.models_step();
  CHECK(m.reading == Ask{50, std::nullopt, 3, -1});
  b.kit.turn(Ask{7, std::nullopt, 0, 0});
  b.kit.turn(Ask{8, std::nullopt, 0, 0});  // meanwhile: the last one counts, once the reader has answered
  b.models_step();
  REQUIRE(b.process.asked.size() == before + 1);
  CHECK(std::get<msg::Model>(b.process.asked.back()).number == 50);
  b.process.says(model(b.last_id()));
  b.models_step();
  REQUIRE(m.shown.has_value());
  CHECK(m.shown->ask == Ask{50, std::nullopt, 3, -1});
  CHECK(m.shown->has);
  CHECK(m.shown->before == 40);
  CHECK(m.shown->after == 60);
  CHECK(m.shown->size == std::array<std::uint32_t, 3>{1'204, 2'050, 800});
  CHECK(m.shown->triangles == 1'500);
  CHECK(m.shown->more == 2);
  REQUIRE(m.shown->pieces.size() == 3);
  CHECK(m.shown->pieces[0].corners == 700);
  CHECK(m.shown->pieces[1].why == DevkitFault::Malformed);
  CHECK(m.shown->pieces[2].triangles == 300);
  CHECK(m.shown->pieces[0].coloured);
  CHECK_FALSE(m.shown->pieces[2].coloured);
  CHECK(m.views == 1);
  CHECK(en::overlay::devkit_model(m) != nullptr);

  // The last one asked for meanwhile: not there, with its neighbours.
  CHECK(std::get<msg::Model>(b.process.asked.back()).number == 8);
  CHECK(m.reading == Ask{8, std::nullopt, 0, 0});
  msg::ModelFound none;
  none.id = b.last_id();
  none.before = 7;
  none.after = 0xFFFF'FFFFu;  // no page could ask for that one
  b.process.says(none);
  b.models_step();
  CHECK_FALSE(m.reading.has_value());
  CHECK_FALSE(m.shown->has);
  CHECK(m.shown->before == 7);
  CHECK_FALSE(m.shown->after.has_value());
  CHECK(en::overlay::devkit_model(m) == nullptr);
  CHECK(m.views == 2);

  // One that can't be read keeps its neighbours too; and the reader's own fault has none.
  b.kit.turn(Ask{9, std::nullopt, 0, 0});
  b.models_step();
  none.id = b.last_id();
  none.has = true;
  none.why = msg::Outcome::Damaged;
  b.process.says(none);
  b.models_step();
  CHECK(m.shown->why == DevkitFault::Damaged);
  CHECK(m.shown->before == 7);
  b.kit.turn(Ask{9, std::nullopt, 0, 0});  // again: it is asked for again
  b.models_step();
  b.process.says(msg::Fault{b.last_id(), msg::Outcome::Busy});
  b.models_step();
  CHECK(m.shown->why == DevkitFault::Busy);
  CHECK_FALSE(m.shown->before.has_value());

  // The log has the questions' words and how they went, and nothing of an answer.
  std::vector<std::string_view> went;
  for (const Devkit::Note& n : b.kit.take_notes()) {
    CHECK(n.asked == "model");
    went.push_back(n.how);
  }
  CHECK(went == std::vector<std::string_view>{"ok", "ok", "damaged", "busy"});

  // Anew, the views go on from where they were, so that no page keeps an old view's tiles.
  const std::uint32_t views = m.views;
  b.kit.turn(Ask{50, std::nullopt, 0, 0});
  b.models_step();
  b.kit.check();
  b.modelled();
  CHECK_FALSE(m.shown.has_value());
  CHECK_FALSE(m.reading.has_value());
  b.model_shown();
  CHECK(m.views == views + 1);

  b.kit.check();
  b.models_step();
  b.process.says(ready());
  b.models_step();
  b.process.says(msg::Fault{b.last_id(), msg::Outcome::NoKey});
  b.models_step();
  CHECK(m.known);
  CHECK(m.why == DevkitFault::NoKey);
  b.kit.turn(Ask{1, std::nullopt, 0, 0});
  b.models_step();
  b.process.says(msg::ModelsFound{b.last_id(), 1, 1u});  // another question's answer
  b.models_step();
  CHECK(b.kit.facts().why == Why::Broken);
}

TEST_CASE("devkit: a model is turned without being read again, and a tile of another view is not shown") {
  using Ask = en::overlay::DevkitModelAsk;
  Bench b;
  const auto& m = b.kit.facts().models;
  b.modelled();
  b.draw_model(1, 4, 0, 0);  // none is shown yet
  REQUIRE(b.kit.take_tiles().size() == 1);
  b.model_shown();
  const std::size_t before = b.process.asked.size();
  std::string pixels(msg::kTileBytes, '\0');
  for (std::size_t i = 0; i < 4; ++i) pixels[400 + i] = static_cast<char>(i + 1);

  // A tile is asked for as it lies, and shown as it comes.
  b.draw_model(2, 2, 3, 1);
  REQUIRE(b.process.asked.size() == before + 1);
  CHECK(std::get<msg::View>(b.process.asked.back()) == msg::View{b.last_id(), 50, std::nullopt, 0, 0, 2, 3, 1});
  b.process.says(msg::ViewDrawn{b.last_id(), 1, pixels});
  b.models_step(40);
  auto drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 1);
  CHECK(drawn[0].reply == 2);
  CHECK(drawn[0].pixels == std::vector<std::uint8_t>(pixels.begin(), pixels.end()));

  // While another is read, none of the last one's: the reader would have to read that again. The next view has its own.
  const std::uint32_t kept = m.views;
  b.kit.turn(Ask{60, std::nullopt, 0, 0});
  b.models_step();
  REQUIRE(m.reading.has_value());
  const std::size_t reading = b.process.asked.size();
  b.draw_model(20, 4, 0, 0);
  CHECK(b.process.asked.size() == reading);
  drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 1);
  CHECK(drawn[0].reply == 20);
  CHECK(drawn[0].pixels.empty());
  b.process.says(msg::Fault{b.last_id(), msg::Outcome::Busy});
  b.models_step();
  CHECK(m.views == kept + 1);
  b.model_shown();
  CHECK(m.views == kept + 2);

  // Turned, and one piece alone: nothing but tiles is asked for, and what is on its way for the last view goes unseen.
  b.draw_model(3, 4, 0, 0);
  const std::uint32_t old = b.last_id(), views = m.views;
  b.kit.turn(Ask{50, 2, 23, -6});
  b.models_step();
  CHECK(m.shown->ask == Ask{50, 2, 23, -6});
  CHECK(m.views == views + 1);
  CHECK_FALSE(m.reading.has_value());
  b.kit.turn(Ask{50, 2, 23, -6});  // the view shown
  b.models_step();
  CHECK(m.views == views + 1);
  b.draw_model(4, 4, 0, 0);
  CHECK(std::get<msg::View>(b.process.asked.back()) == msg::View{b.last_id(), 50, 2, 23, -6, 4, 0, 0});
  b.process.says(msg::ViewDrawn{old, 1, pixels});
  b.process.says(msg::ViewDrawn{b.last_id(), 0, {}});  // wholly clear
  b.models_step();
  drawn = b.kit.take_tiles();
  REQUIRE(drawn.size() == 2);
  for (const auto& t : drawn) CHECK(t.pixels.empty());

  // A fault counts for the view it is of, and for no picture and no map.
  b.draw_model(5, 4, 0, 0);
  b.process.says(msg::Fault{b.last_id(), msg::Outcome::TooLarge});
  b.models_step();
  CHECK(m.failed == 1);
  CHECK(m.last == DevkitFault::TooLarge);
  CHECK(b.kit.facts().map.failed == 0);
  CHECK(b.kit.facts().pictures.failed == 0);
  b.draw_model(6, 4, 0, 0);
  b.kit.turn(Ask{50, std::nullopt, 23, -6});
  b.process.says(msg::Fault{b.last_id(), msg::Outcome::TooLarge});
  b.models_step();  // read first, and turned after
  b.draw_model(7, 4, 0, 0);
  const std::uint32_t late = b.last_id();
  b.kit.turn(Ask{50, std::nullopt, 0, 0});
  b.models_step();
  CHECK(m.failed == 0);
  b.process.says(msg::Fault{late, msg::Outcome::TooLarge});
  b.models_step();
  CHECK(m.failed == 0);
  CHECK(b.kit.facts().map.failed == 0);
  CHECK(b.kit.take_tiles().size() == 3);

  // A piece that can't be read has no tile.
  b.kit.turn(Ask{50, 1, 0, 0});
  b.models_step();
  CHECK(en::overlay::devkit_model(m) == nullptr);
  const std::size_t asked = b.process.asked.size();
  b.draw_model(8, 4, 0, 0);
  CHECK(b.process.asked.size() == asked);
  CHECK(b.kit.take_tiles().size() == 1);

  // All that may wait at once: a self-test, the lists and one of each kind beside every tile.
  b.kit.turn(Ask{50, std::nullopt, 0, 0});
  b.models_step();
  for (std::uint64_t i = 0; i < Devkit::kMostTiles; ++i) b.draw_model(20 + i, 4, 0, 0);
  CHECK(b.kit.take_tiles().empty());
  b.draw_model(99, 4, 0, 0);
  CHECK(b.kit.take_tiles().size() == 1);
  const std::size_t tiles = b.process.asked.size();
  Devkit::Open all;
  all.test = all.texts = all.map = all.pictures = all.models = true;
  b.kit.show({});
  b.kit.look({100, 0});
  b.kit.turn(Ask{60, std::nullopt, 0, 0});
  b.now += 100;
  b.kit.step(true, all, b.now);
  CHECK(b.process.asked.size() == tiles + 7);  // the count of models was here before
  CHECK(Devkit::kMostTiles + 8 <= msg::kMostWaiting);
  b.process.says(msg::ImageDrawn{msg::id_of(b.process.asked[tiles - Devkit::kMostTiles]), 0, {}});  // a picture's answer
  b.models_step();
  CHECK(b.kit.facts().why == Why::Broken);
  CHECK(b.kit.take_tiles().size() == Devkit::kMostTiles);
}

TEST_CASE("devkit: no game known is said, and starts nothing") {
  Scripted process;
  Devkit kit(process, "x", "");
  kit.step(true, {true, false, false}, 5);
  CHECK(process.starts == 0);
  CHECK(kit.facts().state == State::Stopped);
  CHECK(kit.facts().why == Why::NoGame);
  CHECK(kit.facts().game == DevkitFault::NotFound);
}

TEST_CASE("devkit: the dashboard's end ends it") {
  Bench b;
  b.up();
  b.kit.close(b.now);
  CHECK(b.process.ends == 1);
  b.kit.close(b.now);
  CHECK(b.process.ends == 1);
}
