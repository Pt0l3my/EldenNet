// The words of the game's own talk and its script's flags (O267; ErBackend::ask_talk, talk_words.cpp), on invented
// tables: a line by its row, in the expansion's table and in the game's own; an answer; what has no words and what can't
// be read; a table that fails its proof, and what goes on without it; the flags of several groups; and the channel.
#include <doctest.h>

#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "en/gal/lodestar_trial.hpp"
#include "fake_world.hpp"
#include "rig_gal.hpp"

using namespace en;
using namespace en::gal;
using namespace en::gal::test;
using proto::Group;
using proto::GroupState;
using Got = proto::TalkTold::Got;
using Kind = proto::TalkAsk::Kind;
using Seen = ErBackend::TalkWordsSeen;

namespace {

using Rows = std::vector<std::pair<std::uint32_t, std::int32_t>>;

// Six rows: the first two with words of the game's own table, the third with the expansion's, the fourth with none, the
// fifth with a number that no table has, the sixth with an entry that is empty.
void put_talk(FakeWorld& w, const Rows& rows = {{200, 900}, {201, 901}, {202, 950}, {203, -1}, {204, 777}, {205, 902}}) {
  w.put_table(7, w.make_talk(rows, "WORDS_ST"));
  const std::vector<std::u16string> own = {u"The ford is drowned,\nand the bell with it.", u"<?keyicon@3?>Take  the reeds. ", u""};
  const std::vector<std::u16string> more = {u"A lantern\u3000for the \u00E9tang.", std::u16string(700, u'a')};
  const std::vector<std::u16string> answers = {u"I will go."};
  w.put_texts(8, 900, own);
  w.put_texts(9, 950, more);
  w.put_texts(10, 40, answers);
}

proto::TalkAsk ask(Kind kind, const std::vector<std::uint32_t>& ids, std::uint32_t ref = 1) {
  proto::TalkAsk a;
  a.ref = ref;
  a.kind = kind;
  for (const std::uint32_t id : ids) REQUIRE(a.ids.try_push_back(id));
  return a;
}

struct Talking {
  explicit Talking(const Rows& rows) : r(options()) {
    put_talk(r.w, rows);
    begin();
  }
  Talking() : r(options()) {
    put_talk(r.w);
    begin();
  }
  static WorldOptions options() {
    WorldOptions o;
    o.talk_words = true;
    return o;
  }
  void begin() {
    r.start();
    r.w.world();
    r.run(1.0, 60);
  }
  std::vector<proto::TalkTold> told(const proto::TalkAsk& a, double seconds = 2.0) {
    r.io.talk_count = 0;
    r.io.talk_ask = a;
    AllocWatch::news = 0;
    AllocWatch::deletes = 0;
    r.run(seconds, 60, true);
    CHECK(AllocWatch::news.load() == 0);  // the game's thread neither takes memory nor gives it back (R6)
    CHECK(AllocWatch::deletes.load() == 0);
    return {r.io.talk.begin(), r.io.talk.begin() + static_cast<std::ptrdiff_t>(r.io.talk_count)};
  }
  bool all_ok() {
    for (const Group g : {Group::Text, Group::Params, Group::Flags, Group::Player, Group::World}) {
      if (r.task.status().groups[static_cast<std::size_t>(g)].load() != GroupState::Ok) return false;
      if (r.task.backend().book().breaker_total(g) != 0) return false;
    }
    return true;
  }
  Running r;
};

}  // namespace

TEST_CASE("talk's words: lines by their rows and answers by their numbers, in the order asked") {
  Talking t;
  CHECK(t.r.task.backend().talk_words().state == Seen::State::Unasked);
  const auto lines = t.told(ask(Kind::Lines, {201, 200, 202, 203, 204, 205, 999}, 7));
  REQUIRE(lines.size() == 7);
  const std::vector<std::pair<std::uint32_t, std::string>> want = {
      {201, "Take the reeds."}, {200, "The ford is drowned, and the bell with it."}, {202, "A lantern for the \xC3\xA9tang."},
      {203, ""}, {204, ""}, {205, ""}, {999, ""}};
  for (std::size_t i = 0; i < want.size(); ++i) {
    CAPTURE(i);
    CHECK(lines[i].ref == 7);
    CHECK(lines[i].kind == Kind::Lines);
    CHECK(lines[i].id == want[i].first);
    CHECK(lines[i].text.view() == want[i].second);
    CHECK(lines[i].got == (want[i].second.empty() ? Got::None : Got::Read));
  }
  // Where the words stood, and how long they are there: a line of the game's own table, one of the expansion's, and two
  // rows with no words.
  CHECK(lines[1].table == 8);
  CHECK(lines[1].units == 42);
  CHECK(lines[1].number == 900);  // the words' own number, not the row's
  CHECK(lines[2].table == 9);
  CHECK(lines[3].table == 0);
  CHECK(lines[3].units == 0);
  CHECK(lines[3].number == 0);
  CHECK(lines[4].number == 777);  // a number that no table has
  CHECK(lines[5].table == 0);
  CHECK(t.r.task.backend().talk_words().state == Seen::State::Ready);
  const auto answers = t.told(ask(Kind::Answers, {40, 41}, 8));
  REQUIRE(answers.size() == 2);
  CHECK(answers[0].kind == Kind::Answers);
  CHECK(answers[0].text.view() == "I will go.");
  CHECK(answers[1].got == Got::None);
  CHECK(t.all_ok());
  CHECK(t.r.task.status().talk_asks.load() == 2);
}

TEST_CASE("talk's words: a line longer than any is not cut but not read, and the rest goes on") {
  Talking t({{200, 951}, {201, 900}, {202, 1}, {203, 2}, {204, 3}, {205, 4}});
  const auto lines = t.told(ask(Kind::Lines, {200, 201}));
  REQUIRE(lines.size() == 2);
  CHECK(lines[0].got == Got::Unread);
  CHECK(lines[0].text.empty());
  CHECK(lines[0].table == 9);
  CHECK(lines[1].got == Got::Read);
  CHECK(t.all_ok());
}

TEST_CASE("talk's words: an ask with no ids makes the proofs, and the next is answered in one reading") {
  Talking t;
  const auto ready = t.told(ask(Kind::Lines, {}));
  REQUIRE(ready.size() == 1);
  CHECK(ready[0].got == Got::Read);
  const auto lines = t.told(ask(Kind::Lines, {200, 201}), 0.6);
  CHECK(lines.size() == 2);
}

TEST_CASE("talk's words: a sheet or a table that isn't in its form costs the talk's words alone") {
  WorldOptions o;
  o.talk_words = true;
  Running r(o);
  put_talk(r.w);
  bool answers_too = true;
  Seen want;
  want.state = Seen::State::Off;
  SUBCASE("the sheet has another count of rows") {
    const Rows five = {{200, 900}, {201, 901}, {202, 950}, {203, -1}, {204, 777}};
    r.w.put_table(7, r.w.make_talk(five, "WORDS_ST"));
    want.sheet = ParamMiss::Count;
  }
  SUBCASE("the game's own table is out of order") {
    r.w.mem.put<std::int32_t>(r.w.mem.get<std::uint64_t>(r.w.mem.get<std::uint64_t>(r.w.text_list + 8) + 8 * 8) + 0x28, 3);
    want.text = TextMiss::Order;
    want.table = 8;
  }
  SUBCASE("the expansion's is: it is left out, and the rest goes on") {
    r.w.mem.put<std::int32_t>(r.w.mem.get<std::uint64_t>(r.w.mem.get<std::uint64_t>(r.w.text_list + 8) + 8 * 9) + 0x28, 3);
    want.state = Seen::State::Ready;
  }
  SUBCASE("the answers' is: the lines go on without them") {
    r.w.mem.put<std::int32_t>(r.w.mem.get<std::uint64_t>(r.w.mem.get<std::uint64_t>(r.w.text_list + 8) + 8 * 10) + 0x28, 3);
    want.state = Seen::State::Ready;
    answers_too = false;
  }
  r.start();
  r.w.world();
  r.run(1.0, 60);
  r.io.talk_ask = ask(Kind::Lines, {200, 202});
  r.run(4.0, 60, true);
  REQUIRE(r.io.talk_count == 2);
  const bool ready = want.state == Seen::State::Ready;
  CHECK(r.io.talk[0].got == (ready ? Got::Read : Got::Unread));
  const Seen seen = r.task.backend().talk_words();
  CHECK(seen.state == want.state);
  CHECK(seen.sheet == want.sheet);
  CHECK(seen.text == want.text);
  CHECK(seen.table == want.table);
  r.io.talk_ask = ask(Kind::Answers, {40});
  r.run(1.0, 60, true);
  REQUIRE(r.io.talk_count == 3);
  CHECK((r.io.talk[2].got == Got::Read) == (ready && answers_too));
  // The names and the rows go on as ever.
  for (const Group g : {Group::Text, Group::Params, Group::Flags}) {
    CHECK(r.task.status().groups[static_cast<std::size_t>(g)].load() == GroupState::Ok);
    CHECK(r.task.backend().book().breaker_total(g) == 0);
  }
}

TEST_CASE("talk's words: a layout that names none of it answers that nothing can be read") {
  Running r;
  r.start();
  r.w.world();
  r.run(1.0, 60);
  r.io.talk_ask = ask(Kind::Lines, {200, 201});
  r.run(1.0, 60, true);
  REQUIRE(r.io.talk_count == 2);
  CHECK(r.io.talk[0].got == Got::Unread);
}

TEST_CASE("talk's flags: those of several groups at once, and one of a group that the game doesn't hold is not set") {
  Talking t;
  t.r.w.set_flag(1234'001, true);
  t.r.w.set_flag(5000'007, true);
  const auto flags = t.told(ask(Kind::Flags, {100, 101, 1234'001, 1234'002, 5000'007, 777'000, 100}, 3));
  REQUIRE(flags.size() == 1);
  CHECK(flags[0].ref == 3);
  CHECK(flags[0].kind == Kind::Flags);
  CHECK(flags[0].got == Got::Read);
  CHECK(flags[0].set == 0b1010101);
  CHECK(t.all_ok());
}

TEST_CASE("talk's channel: what it can't take is told once it can, whole and in order; nothing at the title") {
  Talking t;
  t.r.io.talk_full = true;
  CHECK(t.told(ask(Kind::Lines, {200, 201, 202, 203, 204, 205, 200, 201})).empty());
  t.r.io.talk_ask = ask(Kind::Lines, {202}, 2);
  t.r.run(1.0, 60);
  CHECK(t.r.io.talk_ask.has_value());  // the one before comes first
  t.r.io.talk_full = false;
  t.r.run(1.5, 60, true);
  REQUIRE(t.r.io.talk_count == 9);
  const std::vector<std::uint32_t> want = {200, 201, 202, 203, 204, 205, 200, 201, 202};
  for (std::size_t i = 0; i < want.size(); ++i) CHECK(t.r.io.talk[i].id == want[i]);
  CHECK(t.r.io.talk[8].ref == 2);
  t.r.w.title();
  t.r.run(0.5, 60);
  CHECK(t.told(ask(Kind::Lines, {200})).empty());
  t.r.w.world();
  t.r.run(2.0, 60);
  CHECK(t.r.io.talk_count == 1);
}

// Where a line's numbers stand (line_places.cpp; O268): what the trials' DLL is given, by the sheet's own proof.
struct Placing {
  explicit Placing(bool voices) : r(options(voices)) {
    put_talk(r.w);
    r.start();
    r.w.world();
    r.run(1.0, 60);
  }
  static WorldOptions options(bool voices) {
    WorldOptions o;
    o.talk_words = true;
    o.talk_voices = voices;
    return o;
  }
  Running r;
  proto::GameThread gt = proto::GameThread::issue();
};

TEST_CASE("the places of a line's numbers: the row's own, found through the list, and none before the sheet is proved") {
  Placing t(true);
  ErBackend& b = t.r.task.backend();
  const proto::GameThread& gt = t.gt;
  using Ready = ErBackend::LinesReady;
  int looks = 0;
  while (b.lines_ready(gt) == Ready::Proving && looks < 100) ++looks;
  REQUIRE(b.lines_ready(gt) == Ready::Ready);
  CHECK(b.last_line() == 205);
  const auto line = b.line_place(gt, 201);
  REQUIRE(line.has_value());
  CHECK(line->id == 201);
  CHECK(t.r.w.mem.get<std::uint32_t>(line->id_at) == 201);
  CHECK(t.r.w.mem.get<std::uint64_t>(line->offset_at) == line->offset);
  CHECK(line->text.is == 901);
  CHECK(t.r.w.mem.get<std::int32_t>(line->text.at) == 901);
  CHECK(line->voice.at == line->text.at + 4);
  CHECK(line->text_f.at == line->text.at + 0x24);
  CHECK(line->voice_f.at == line->text.at + 0x28);
  // What stands there now is told, every time anew; a line with no text has all ones.
  t.r.w.mem.put<std::int32_t>(line->voice.at, 4444);
  CHECK(b.line_place(gt, 201)->voice.is == 4444);
  CHECK(b.line_place(gt, 203)->text.is == 0xFFFF'FFFFu);
  CHECK_FALSE(b.line_place(gt, 199).has_value());
  // The row's reference says another place: nothing is told, and the sheet is proved anew before the next.
  t.r.w.mem.put<std::uint64_t>(line->offset_at, line->offset + 0x30);
  CHECK_FALSE(b.line_place(gt, 201).has_value());
  t.r.w.mem.put<std::uint64_t>(line->offset_at, line->offset);
  for (looks = 0; b.lines_ready(gt) == Ready::Proving && looks < 100; ++looks) {}
  CHECK(b.line_place(gt, 201).has_value());
}

TEST_CASE("the places of a line's numbers: none where the layout names only the text's, or no sheet") {
  Placing t(false);
  ErBackend& b = t.r.task.backend();
  for (int looks = 0; b.lines_ready(t.gt) == ErBackend::LinesReady::Proving && looks < 100; ++looks) {}
  CHECK(b.lines_ready(t.gt) == ErBackend::LinesReady::Ready);
  CHECK_FALSE(b.line_place(t.gt, 201).has_value());
  Running none;
  none.start();
  CHECK(none.task.backend().lines_ready(t.gt) == ErBackend::LinesReady::Off);
}

// A job's proof of the same (lodestar_words.cpp): in a round that never takes a snapshot, so that no group has passed
// a test of its own.
struct Proving {
  explicit Proving(const WorldOptions& o = Talking::options(), bool talk = true) : r(o) {
    if (talk) put_talk(r.w);
    r.start();
    r.w.world();
  }
  lodestar::WordsFound after(std::initializer_list<std::uint32_t> lines, int looks = 40) {
    AllocWatch::news = 0;
    for (const std::uint32_t line : lines) {
      for (int i = 0; i < looks; ++i) words.look(gt, r.task.backend(), line);
    }
    CHECK(AllocWatch::news.load() == 0);
    return words.found();
  }
  Running r;
  proto::GameThread gt = proto::GameThread::issue();
  lodestar::WordsProof words;
};

TEST_CASE("talk's words in a job: proved with no snapshot, and each line heard is looked up once, in counts alone") {
  Proving p;
  const auto before = p.after({0, 0xFFFF'FFFFu});
  CHECK_FALSE(p.r.task.backend().book().phase_b(Group::Text));
  CHECK(before.state == static_cast<std::uint32_t>(Seen::State::Ready));
  CHECK(before.ready_looks != 0);
  CHECK(before.lines == 0);
  CHECK((before.sheet_miss | before.text_miss | before.table) == 0);
  // The six rows, one of them twice, and a number that the sheet hasn't.
  const auto f = p.after({200, 0, 201, 202, 200, 203, 204, 205, 199});
  CHECK(f.lines == 7);
  CHECK(f.lines_more == 0);
  CHECK(f.read == 3);
  CHECK(f.no_text == 2);   // the row without a text's number, and no row
  CHECK(f.wordless == 2);  // a number that no table has, and an entry that is empty
  CHECK(f.unread == 0);
  CHECK(f.units_most == 42);
  CHECK(f.tables == std::vector<std::uint32_t>{8, 2, 9, 1});
  CHECK(f.looks == 2 * 40 + 9 * 40);
  for (const Group g : {Group::Text, Group::Params}) CHECK(p.r.task.backend().book().breaker_total(g) == 0);
}

TEST_CASE("talk's words in a job: a layout without them says so, and the lines are counted all the same") {
  Proving p(WorldOptions{}, false);
  const auto f = p.after({0, 200});
  CHECK(f.state == static_cast<std::uint32_t>(Seen::State::Off));
  CHECK(f.lines == 1);
  CHECK((f.read | f.no_text | f.wordless | f.unread) == 0);
}
