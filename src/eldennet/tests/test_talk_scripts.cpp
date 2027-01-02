// The game's own side of the reader of talk scripts (O267; talk_scripts.hpp): when the process is started, ended and
// given up, what it is asked, and what is made of its answers, of its silence and of nonsense, with a process of the
// test's own. Every number is invented.
#include <doctest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "en/shell/talk_scripts.hpp"
#include "scripted_reader.hpp"

using namespace en::shell;
using en::shell::test::Scripted;
namespace msg = en::dk::messages;
using What = TalkScripts::Note::What;
using Of = msg::LinesFound::Of;
using Why = msg::LinesFound::Why;

namespace {

constexpr const char* kGame = "C:\\Games\\Somewhere\\eldenring.exe";

struct Rig {
  Scripted process;
  TalkScripts scripts{process, "9.9.9", kGame};
  std::uint64_t now = 1'000'000;

  void step(std::uint64_t ms = 100, bool wanted = true) {
    now += ms;
    scripts.step(wanted, now);
  }
  void ready(const char* label = "9.9.9") {
    process.ready(label);
  }
  void opened() {
    step();
    ready();
    step();
    REQUIRE(scripts.open());
    (void)scripts.take_notes();
  }
  std::vector<std::pair<What, std::string>> notes() {
    std::vector<std::pair<What, std::string>> out;
    for (const auto& n : scripts.take_notes()) out.emplace_back(n.what, n.how);
    return out;
  }
};

using Notes = std::vector<std::pair<What, std::string>>;

TalkQuestion question(std::uint32_t ref = 7) {
  return {ref, {11'000'700, 0x0B0A0000, 81100}, {{7040, true}, {7001, false}, {7002, true}, {7040, true}}, {1, 2}};
}

msg::LinesFound found(std::uint32_t id, Why why = Why::Choice) {
  msg::LinesFound f;
  f.id = id;
  f.of = Of::Talk;
  f.talk = 123;
  f.lines = {100, 101};
  f.why = why;
  if (why == Why::Asks || why == Why::Flag) f.asks = 15;
  if (why == Why::Choice) f.behind = {{1, 50, Why::Over, std::nullopt, {110}}, {-2, std::nullopt, Why::Waits, std::nullopt, {}}};
  return f;
}

}  // namespace

TEST_CASE("talk scripts: what the script asks where it stays is told in kinds and small numbers") {
  using How = msg::LinesFound::Stay::How;
  Rig r;
  r.opened();
  r.scripts.ask(question());
  r.step();
  msg::LinesFound f = found(1, Why::Waits);
  f.stays = {{false, 15, How::Bare, std::nullopt, 3}, {true, 27, How::Same, 0, 1}, {false, 60, How::AtLeast, 100, 2}};
  r.process.say(f);
  r.step();
  const auto notes = r.scripts.take_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].how == "waits");
  CHECK(notes[0].stays == f.stays);
  // As the log has it: a line for each, and none with a word that the log would black out.
  const auto log_of = [](const TalkScripts::Note& n) {
    std::vector<std::string> out;
    for (const Line& l : lines_of(n)) out.emplace_back(l.text());
    return out;
  };
  const std::string road = "game_lines what=reader does=road how=waits ms=" + std::to_string(notes[0].ms) +
                           " lines=2 answers=0 needs=0 stays=3";
  CHECK(log_of(notes[0]) == std::vector<std::string>{road, "game_lines what=stay question=15 asked=bare times=3",
                                                     "game_lines what=stay question=27 asked=same with=0 times=1 calling=1",
                                                     "game_lines what=stay question=60 asked=at_least with=100 times=2"});
  // The same again is counted, and not told a second time.
  r.scripts.ask(question());
  r.step();
  f.id = 2;
  r.process.say(f);
  r.step();
  const auto again = r.scripts.take_notes();
  REQUIRE(again.size() == 1);
  CHECK(log_of(again[0]) == std::vector<std::string>{road + " again=1"});
}

TEST_CASE("talk scripts: the reader runs while it is wanted, and is asked one question at a time") {
  Rig r;
  r.step(100, false);
  CHECK(r.process.starts == 0);
  r.step();
  CHECK(r.process.starts == 1);
  REQUIRE(r.process.asked.size() == 1);
  CHECK(r.process.asked[0] == msg::Question{msg::Open{kGame}});
  r.scripts.ask(question());
  r.step();
  CHECK(r.process.asked.size() == 1);  // not before it is open
  r.ready();
  r.step();
  CHECK(r.scripts.open());
  REQUIRE(r.process.asked.size() == 2);
  msg::Lines q;
  q.id = 1;
  q.map = 0x0B0A0000;
  q.entity = 11'000'700;
  q.row = 81100;
  q.on = {7002, 7040};
  q.off = {7001};
  q.chosen = {1, 2};
  CHECK(r.process.asked[1] == msg::Question{q});
  // Two more wants while it works: the newest alone waits.
  r.scripts.ask(question(8));
  r.scripts.ask(question(9));
  r.step();
  CHECK(r.process.asked.size() == 2);
  r.process.say(found(1));
  r.step(30);
  auto heard = r.scripts.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == 7);
  REQUIRE(heard[0].road);
  CHECK(heard[0].road->known);
  CHECK(heard[0].road->lines == std::vector<std::uint32_t>{100, 101});
  REQUIRE(heard[0].road->answers.size() == 2);
  CHECK(heard[0].road->answers[0].answer == 1);
  CHECK(heard[0].road->answers[0].text == 50);
  CHECK(heard[0].road->answers[0].lines == std::vector<std::uint32_t>{110});
  CHECK(heard[0].road->answers[1].answer == -2);
  CHECK_FALSE(heard[0].road->answers[1].text);
  r.step(TalkScripts::kBetweenMs - 1);
  CHECK(r.process.asked.size() == 2);  // never two at once
  r.step(1);
  REQUIRE(r.process.asked.size() == 3);
  CHECK(msg::id_of(r.process.asked[2]) == 2);
  r.process.say(found(2));
  r.step();
  heard = r.scripts.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == 9);
  CHECK(r.notes() == Notes{{What::Started, "ok"}, {What::Opened, "ok"}, {What::Road, "choice"}, {What::Road, "choice"}});
  // Not wanted: it ends, and begins anew when it is, as often as that goes.
  for (int i = 0; i < 5; ++i) {
    r.step(100, false);
    CHECK_FALSE(r.scripts.runs());
    r.opened();
  }
  CHECK(r.process.starts == 6);
}

TEST_CASE("talk scripts: what the halt says of the road") {
  Rig r;
  r.opened();
  std::uint32_t id = 0;
  const auto tell = [&](msg::LinesFound f) {
    r.scripts.ask(question());
    r.step();
    f.id = ++id;
    r.process.say(f);
    r.step();
    const auto heard = r.scripts.take_heard();
    REQUIRE(heard.size() == 1);
    REQUIRE(heard[0].road);
    return *heard[0].road;
  };
  for (const Why why : {Why::Over, Why::Again, Why::Round, Why::Waits, Why::Choice}) CHECK(tell(found(0, why)).known);
  for (const Why why : {Why::Asks, Why::Flag, Why::Unclear, Why::Odd, Why::TooLong}) {
    const TalkRoad road = tell(found(0, why));
    CHECK_FALSE(road.known);
    CHECK(road.lines.size() == 2);  // what was said up to there holds
  }
  auto notes = r.scripts.take_notes();
  REQUIRE(notes.size() == 10);
  CHECK(notes[5].how == "asks");
  CHECK(notes[5].asks == 15);
  CHECK(notes[6].how == "flag");
  CHECK_FALSE(notes[6].asks);  // a flag's number is the game's
  for (const auto& n : notes) CHECK(n.stays.empty());
  for (const Of of : {Of::Unknown, Of::Silent}) {
    msg::LinesFound f;
    f.of = of;
    const TalkRoad road = tell(f);
    CHECK_FALSE(road.known);
    CHECK(road.lines.empty());
  }
  CHECK(r.notes() == Notes{{What::Road, "nobody"}, {What::Road, "silent"}});
  msg::LinesFound f = found(0, Why::Flag);
  f.needs = {7001, 7003};
  f.more = true;
  CHECK(tell(f).needs == std::vector<std::uint32_t>{7001, 7003});
  notes = r.scripts.take_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].needs == 2);
  CHECK(notes[0].more);
}

TEST_CASE("talk scripts: a question that the reader would refuse is never sent, and one it can't answer is answered") {
  Rig r;
  r.opened();
  std::vector<TalkQuestion> bad(5, question());
  bad[0].whose.map = 0;
  bad[1].whose = {0, 0x0B0A0000, 0};
  bad[2].chosen = {std::int64_t{1} << 40};
  bad[3].chosen.assign(17, 1);
  bad[4].flags.clear();
  for (std::uint32_t i = 1; i <= 513; ++i) bad[4].flags.emplace_back(i, true);
  for (std::size_t i = 0; i < bad.size(); ++i) {
    CAPTURE(i);
    r.scripts.ask(bad[i]);
    r.step();
    const auto heard = r.scripts.take_heard();
    REQUIRE(heard.size() == 1);
    CHECK_FALSE(heard[0].road);
  }
  CHECK(r.process.asked.size() == 1);
  CHECK(r.scripts.open());
  // This version of the reader knows no answer yet.
  r.scripts.ask(question());
  r.step();
  msg::Fault f;
  f.id = msg::id_of(r.process.asked.back());
  f.why = msg::Outcome::Unsupported;
  r.process.say(f);
  r.step();
  const auto heard = r.scripts.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK_FALSE(heard[0].road);
  CHECK(r.notes() == Notes{{What::Road, "unsupported"}});
  CHECK(r.scripts.open());
}

TEST_CASE("talk scripts: a reader that stops is started again a few times, and one that can't work never") {
  Rig r;
  SUBCASE("it ends by itself, says nothing, says nonsense or answers another question") {
    for (std::uint32_t i = 0; i < TalkScripts::kMostStarts; ++i) {
      CAPTURE(i);
      r.opened();
      r.scripts.ask(question());
      r.step();
      std::string why;
      if (i == 0) {
        r.process.open = false;
        r.process.code = 5;
        why = "ended";
      } else if (i == 1) {
        r.now += TalkScripts::kAnswerMs;
        why = "no_answer";
      } else {
        r.process.say(found(99));
        why = "broken";
      }
      r.step();
      const auto heard = r.scripts.take_heard();
      REQUIRE(heard.size() == 1);
      CHECK_FALSE(heard[0].road);
      CHECK(r.notes() == Notes{{What::Stopped, why}});
      // Until it runs again, whoever asks is told so at once.
      r.scripts.ask(question());
      r.step();
      CHECK(r.scripts.take_heard().size() == 1);
      CHECK(r.process.starts == static_cast<int>(i + 1));
      r.now += TalkScripts::kAgainMs;
    }
    r.step();
    r.step(10 * TalkScripts::kAgainMs);
    CHECK(r.process.starts == static_cast<int>(TalkScripts::kMostStarts));
  }
  SUBCASE("there is no such program") {
    r.process.started = ReaderProcess::Started::NoProgram;
    r.step();
    CHECK(r.notes() == Notes{{What::Stopped, "no_program"}});
    r.step(10 * TalkScripts::kAgainMs);
    CHECK(r.process.starts == 1);
  }
  SUBCASE("it is another build's") {
    r.step();
    r.ready("9.9.8");
    r.step();
    CHECK(r.notes() == Notes{{What::Started, "ok"}, {What::Stopped, "release"}});
    r.step(10 * TalkScripts::kAgainMs);
    CHECK(r.process.starts == 1);
  }
  SUBCASE("it can't read the game") {
    r.step();
    r.process.say(msg::Fault{0, msg::Outcome::NoKey});
    r.step();
    CHECK(r.notes().back() == std::pair<What, std::string>{What::Stopped, "no_key"});
    r.step(10 * TalkScripts::kAgainMs);
    CHECK(r.process.starts == 1);
  }
  SUBCASE("the game is still being written") {
    r.step();
    r.process.say(msg::Fault{0, msg::Outcome::Busy});
    r.step();
    r.step(TalkScripts::kAgainMs);
    CHECK(r.process.starts == 2);
  }
}

namespace {

RowsQuestion rows_question(std::uint32_t n = 1) {
  return {kRowsRefs | n, {11'000'700, 0x0B0A0000, 81100}, {{7040, true}, {7001, false}, {7002, true}}};
}

msg::ChoicesFound choices(std::uint32_t id) {
  using Leads = msg::ChoicesFound::Leads;
  msg::ChoicesFound f;
  f.id = id;
  f.of = Of::Talk;
  f.talk = 123;
  const auto row = [](std::int32_t answer, bool sure, const char* words, Leads leads) {
    msg::ChoicesFound::Row r;
    r.answer = answer;
    r.sure = sure;
    if (words[0] != '\0') r.text = 500 + answer;
    r.words = words;
    r.leads = leads;
    return r;
  };
  msg::ChoicesFound::List box, list, behind;
  box.box = box.first = true;
  box.mark = 77;
  box.says = 900;
  box.words = "Is it you?";
  box.rows = {row(1, true, "", Leads::Lines), row(2, true, "", Leads::Nothing)};
  list.first = true;
  list.rows = {row(1, true, "See the lamps", Leads::Calls), row(2, true, "Ask after the ford", Leads::Lines),
               row(3, false, "", Leads::Lines), row(4, true, "Go", Leads::Leaves), row(5, true, "Hm", Leads::Unknown),
               row(6, true, "", Leads::Lines)};
  list.rows[0].opens = {{22, 100, 120, true}};
  list.rows[2].asks = {15};
  behind.under = {{1, 1}};
  behind.rows = {row(1, true, "Behind it", Leads::Lines)};
  f.lists = {box, list, behind};
  f.needs = {7003};
  return f;
}

}  // namespace

TEST_CASE("talk scripts: a person's own list: the entries that hold of the one the talk begins with, and what they lead to") {
  using Leads = en::core::TalkRow::Leads;
  Rig r;
  r.opened();
  r.scripts.ask(rows_question());
  r.step();
  msg::Choices q;
  q.id = 1;
  q.map = 0x0B0A0000;
  q.entity = 11'000'700;
  q.row = 81100;
  q.on = {7002, 7040};
  q.off = {7001};
  CHECK(r.process.asked.back() == msg::Question{q});
  r.process.say(choices(1));
  r.step();
  CHECK(r.scripts.take_heard().empty());
  const auto heard = r.scripts.take_rows();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == (kRowsRefs | 1));
  REQUIRE(heard[0].rows);
  CHECK(heard[0].rows->rows ==
        std::vector<en::core::TalkRow>{{1, "See the lamps", Leads::Shop}, {2, "Ask after the ford", Leads::Talk},
                                       {4, "Go", Leads::Leave}, {5, "Hm", Leads::Unknown}});
  CHECK(heard[0].rows->shops == std::vector<ShopRows>{{1, 100, 120}});
  CHECK(heard[0].rows->lists == 3);
  CHECK(heard[0].rows->all == 6);
  CHECK(heard[0].rows->mute == 1);  // it holds, and nobody knows its words
  CHECK(heard[0].rows->asks == std::vector<std::uint32_t>{15});
  CHECK(heard[0].rows->needs == std::vector<std::uint32_t>{7003});
  // And every list and question of the talk, those that aren't sure without words.
  const std::vector<TalkList>& every = heard[0].rows->every;
  REQUIRE(every.size() == 3);
  TalkList box;
  box.mark = 77;
  box.box = box.first = true;
  box.words = "Is it you?";
  box.rows = {{1, "", true, Leads::Talk}, {2, "", true, Leads::Leave}};
  CHECK(every[0] == box);
  CHECK(every[1].rows[0] == TalkList::Row{1, "See the lamps", true, Leads::Shop});
  CHECK(every[1].rows[2] == TalkList::Row{3, "", false, Leads::Talk});
  CHECK(every[2].under == std::vector<TalkList::Under>{{1, 1}});
  CHECK_FALSE(every[2].first);
  const auto notes = r.scripts.take_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].what == What::Rows);
  CHECK(notes[0].how == "talk");
  CHECK(notes[0].needs == 1);
}

TEST_CASE("talk scripts: goods to buy are those of a shop that opens for sure, and of no other window") {
  using Leads = en::core::TalkRow::Leads;
  const auto told = [](std::vector<msg::ChoicesFound::Opens> opens) {
    Rig r;
    r.opened();
    r.scripts.ask(rows_question());
    r.step();
    msg::ChoicesFound f = choices(1);
    f.lists[1].rows[0].opens = std::move(opens);
    r.process.say(f);
    r.step();
    auto heard = r.scripts.take_rows();
    REQUIRE(heard.size() == 1);
    REQUIRE(heard[0].rows);
    return std::pair(heard[0].rows->rows.at(0).leads, heard[0].rows->shops);
  };
  CHECK(told({{46, 100, 120, true}}) == std::pair(Leads::Sell, std::vector<ShopRows>{}));    // what they buy
  CHECK(told({{22, 100, 120, false}}) == std::pair(Leads::Other, std::vector<ShopRows>{}));  // not known to open
  CHECK(told({{22, 120, 100, true}}) == std::pair(Leads::Other, std::vector<ShopRows>{}));
  CHECK(told({{22, -1, 100, true}}) == std::pair(Leads::Other, std::vector<ShopRows>{}));
  CHECK(told({}) == std::pair(Leads::Other, std::vector<ShopRows>{}));
  CHECK(told({{46, 1, 2, true}, {22, 7, 7, true}, {22, 8, 9, true}}) ==
        std::pair(Leads::Shop, std::vector<ShopRows>{{1, 7, 7}}));
}

TEST_CASE("talk scripts: an entry leads to what the player has to sell where it opens that page for sure, and sells nothing") {
  using Leads = en::core::TalkRow::Leads;
  const auto told = [](std::vector<msg::ChoicesFound::Opens> opens, bool sure = true) -> std::optional<Leads> {
    Rig r;
    r.opened();
    r.scripts.ask(rows_question());
    r.step();
    msg::ChoicesFound f = choices(1);
    f.lists[1].rows[0].opens = {{22, 100, 120, true}};
    f.lists[1].rows[1].opens = std::move(opens);
    f.lists[1].rows[1].leads = msg::ChoicesFound::Leads::Calls;
    f.lists[1].rows[1].sure = sure;
    r.process.say(f);
    r.step();
    auto heard = r.scripts.take_rows();
    REQUIRE(heard.size() == 1);
    REQUIRE(heard[0].rows);
    const auto& rows = heard[0].rows->rows;
    const auto at = std::ranges::find(rows, 2, &en::core::TalkRow::entry);
    return at == rows.end() ? std::nullopt : std::optional(at->leads);
  };
  CHECK(told({{46, -1, -1, true}}) == Leads::Sell);
  CHECK_FALSE(told({{46, -1, -1, true}}, false));  // an entry that isn't told
  CHECK(told({{46, -1, -1, false}}) == Leads::Other);
  CHECK(told({{111, -1, -1, true}}) == Leads::Other);
  CHECK(told({{46, -1, -1, true}, {22, 7, 8, true}}) == Leads::Shop);  // it leads to goods to buy
  CHECK(told({}) == Leads::Other);
}

TEST_CASE("talk scripts: the lines go before a list, and each answer to its own asker") {
  Rig r;
  r.opened();
  r.scripts.ask(rows_question(1));
  r.scripts.ask(rows_question(2));
  r.scripts.ask(question(7));
  r.step();
  CHECK(std::holds_alternative<msg::Lines>(r.process.asked.back()));
  r.process.say(found(1));
  r.step();
  r.step();
  CHECK(std::holds_alternative<msg::Choices>(r.process.asked.back()));
  CHECK(r.scripts.take_heard().size() == 1);
  // A map the reader takes for nobody's: no question goes out, and the asker hears so.
  RowsQuestion none = rows_question(3);
  none.whose.map = 0;
  msg::Fault f;
  f.id = 2;
  r.process.say(f);
  r.scripts.ask(none);
  r.step();
  r.step();
  const auto heard = r.scripts.take_rows();
  REQUIRE(heard.size() == 2);
  CHECK(heard[0].ref == (kRowsRefs | 2));
  CHECK_FALSE(heard[0].rows);
  CHECK(heard[1].ref == (kRowsRefs | 3));
  CHECK_FALSE(heard[1].rows);
  CHECK(r.scripts.runs());
  // An answer of the other kind is nonsense.
  r.scripts.ask(rows_question(4));
  r.step();
  r.process.say(found(3));
  r.step();
  CHECK_FALSE(r.scripts.runs());
  REQUIRE(r.scripts.take_rows().size() == 1);
}

TEST_CASE("talk scripts: a list that waits is let go when nobody is there to ask") {
  Rig r;
  r.opened();
  r.scripts.ask(rows_question(1));
  r.step();
  r.scripts.ask(rows_question(2));
  r.step(100, false);
  const auto heard = r.scripts.take_rows();
  REQUIRE(heard.size() == 2);
  CHECK_FALSE(heard[0].rows);
  CHECK_FALSE(heard[1].rows);
  CHECK(r.scripts.take_heard().empty());
}

TEST_CASE("talk scripts: which numbers have a picture, as a count alone") {
  Rig r;
  r.opened();
  r.scripts.ask(WaresCensus::PicturedAsk{5, {3, 30, 900}});
  r.step();
  msg::Pictured q;
  q.id = 1;
  q.numbers = {3, 30, 900};
  CHECK(r.process.asked.back() == msg::Question{q});
  msg::PicturedFound a;
  a.id = 1;
  a.numbers = {3, 30};
  r.process.say(a);
  r.step();
  auto heard = r.scripts.take_pictured();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == 5);
  CHECK(heard[0].how_many == 2u);
  r.scripts.ask(WaresCensus::PicturedAsk{6, {3}});
  r.step(100, false);
  heard = r.scripts.take_pictured();
  REQUIRE(heard.size() == 1);
  CHECK_FALSE(heard[0].how_many);
}

TEST_CASE("talk scripts: the pictures of a merchant's goods go last, one soon after the other, and are counted alone") {
  Rig r;
  r.opened();
  r.scripts.ask(Wares::PictureAsk{31, 9001});
  r.scripts.ask(rows_question(1));
  r.step();
  CHECK(std::holds_alternative<msg::Choices>(r.process.asked.back()));
  r.process.say(choices(1));
  r.step();
  r.step();
  msg::Small q;
  q.id = 2;
  q.number = 9001;
  q.side = 128;
  CHECK(r.process.asked.back() == msg::Question{q});
  msg::SmallDrawn d;
  d.id = 2;
  d.width = 2;
  d.height = 1;
  d.seen = 1;
  d.pixels = std::string("\1\2\3\xFF\0\0\0\0", 8);
  r.process.say(d);
  r.step(10);
  auto heard = r.scripts.take_pictures();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == 31);
  REQUIRE(heard[0].picture);
  CHECK(heard[0].picture->width == 2);
  CHECK(heard[0].picture->rgba == d.pixels);
  // The next needs no pause; an empty one and one the game doesn't have are no picture.
  r.scripts.ask(Wares::PictureAsk{32, 9002});
  r.step(0);
  REQUIRE(r.process.asked.size() == 4);
  d = {};
  d.id = 3;
  d.width = d.height = 4;
  r.process.say(d);
  r.step(10);
  r.scripts.ask(Wares::PictureAsk{33, 9003});
  r.step(0);
  msg::Fault f;
  f.id = 4;
  f.why = msg::Outcome::NotFound;
  r.process.say(f);
  r.step(10);
  heard = r.scripts.take_pictures();
  REQUIRE(heard.size() == 2);
  CHECK_FALSE(heard[0].picture);
  CHECK_FALSE(heard[1].picture);
  CHECK(r.scripts.runs());
  const auto count = r.scripts.take_picture_count();
  REQUIRE(count);
  CHECK(count->drawn == 1);
  CHECK(count->blank == 1);
  CHECK(count->missing == 1);
  CHECK(count->most_ms <= count->ms);
  CHECK_FALSE(r.scripts.take_picture_count().has_value());
  CHECK(r.scripts.take_notes().size() == 1);  // the list's
  // And one that waits when the reader is let go is told so.
  r.scripts.ask(Wares::PictureAsk{34, 9004});
  r.step(10, false);
  heard = r.scripts.take_pictures();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == 34);
}

TEST_CASE("talk scripts: several pictures are asked for ahead, and what else is wanted goes right behind those") {
  Rig r;
  r.opened();
  const auto drawn = [](std::uint32_t id) {
    msg::SmallDrawn d;
    d.id = id;
    d.width = d.height = 1;
    d.seen = 1;
    d.pixels = std::string(3, static_cast<char>(id)) + '\xFF';
    return d;
  };
  const auto refs = [&] {
    std::vector<std::uint32_t> out;
    for (const auto& h : r.scripts.take_pictures()) {
      // Its own: the sixteenth question is the one for the lines.
      if (h.picture) CHECK(h.picture->rgba[0] == static_cast<char>(h.ref <= 115 ? h.ref - 100 : h.ref - 99));
      out.push_back(h.ref);
    }
    return out;
  };
  for (std::uint32_t i = 1; i <= 20; ++i) r.scripts.ask(Wares::PictureAsk{100 + i, 9000 + i});
  const std::size_t before = r.process.asked.size();
  r.step();
  REQUIRE(r.process.asked.size() == before + TalkScripts::kPicturesAhead);
  CHECK(std::get<msg::Small>(r.process.asked[before + 3]).number == 9004);
  r.step();
  CHECK(r.process.asked.size() == before + TalkScripts::kPicturesAhead);
  // Three come at once, and as many more go out in the same step.
  for (const std::uint32_t id : {1u, 2u, 3u}) r.process.say(drawn(id));
  r.step(10);
  CHECK(refs() == std::vector<std::uint32_t>{101, 102, 103});
  CHECK(r.process.asked.size() == before + TalkScripts::kPicturesAhead + 3);
  // The lines go behind what the reader has, and no picture behind them.
  r.scripts.ask(question(7));
  r.step(10);
  CHECK(std::holds_alternative<msg::Lines>(r.process.asked.back()));
  CHECK(r.process.asked.size() == before + 16);
  for (std::uint32_t id = 4; id <= 15; ++id) r.process.say(drawn(id));
  r.step(10);
  CHECK(refs().size() == 12);
  CHECK(r.process.asked.size() == before + 16);
  CHECK(r.scripts.take_heard().empty());
  r.process.say(found(16));
  r.step(10);
  CHECK(r.scripts.take_heard().size() == 1);
  CHECK(r.process.asked.size() == before + 16);
  r.step();
  CHECK(r.process.asked.size() == before + 21);
  // The time of each is counted from the answer before it.
  (void)r.scripts.take_picture_count();
  r.process.say(drawn(17));
  r.step(30);
  r.process.say(drawn(18));
  r.step(40);
  const auto count = r.scripts.take_picture_count();
  REQUIRE(count);
  CHECK(count->drawn == 2);
  CHECK(count->ms == 70);
  CHECK(count->most_ms == 40);
  CHECK(refs() == std::vector<std::uint32_t>{116, 117});
  // Those that wait when it ends are told so, in their order; asked of it or not.
  for (std::uint32_t i = 21; i <= 40; ++i) r.scripts.ask(Wares::PictureAsk{100 + i, 9000 + i});
  r.process.say(drawn(20));  // out of its turn
  r.step(10);
  CHECK_FALSE(r.scripts.runs());
  const auto left = refs();
  REQUIRE(left.size() == 23);
  CHECK(left.front() == 118);
  CHECK(left.back() == 140);
}

TEST_CASE("talk scripts: of several pictures the one that doesn't come ends the talk in its own time") {
  Rig r;
  r.opened();
  for (std::uint32_t i = 1; i <= 2; ++i) r.scripts.ask(Wares::PictureAsk{i, i});
  r.step();
  r.step(TalkScripts::kAnswerMs - 10);
  CHECK(r.scripts.runs());
  msg::Fault f;
  f.id = 1;
  f.why = msg::Outcome::NotFound;
  r.process.say(f);
  r.step(5);
  r.step(TalkScripts::kAnswerMs - 10);
  CHECK(r.scripts.runs());
  CHECK(r.scripts.take_pictures().size() == 1);
  r.step(10);
  CHECK_FALSE(r.scripts.runs());
  CHECK(r.scripts.take_pictures().size() == 1);
}
