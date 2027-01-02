// Which list or question of a talk is open (O286; open_question.hpp): by the way there, or because no other has so many
// lines; and what isn't told, since it isn't certain. The game and the reader are stand-ins; every word is invented.
#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "en/shell/open_question.hpp"

using namespace en;
using namespace en::shell;
using Lines = proto::Ui::Lines;
using Leads = core::TalkRow::Leads;
using Words = std::vector<std::string>;

namespace {

const proto::ChrHandle kKeeper{0x500};
const proto::ChrHandle kOther{0x501};

TalkList list_of(std::vector<TalkList::Row> rows, std::vector<TalkList::Under> under = {}) {
  TalkList l;
  l.first = under.empty();
  l.rows = std::move(rows);
  l.under = std::move(under);
  return l;
}

// A keeper's talk: a list of three, a question behind its second entry, a list of two behind that one's first answer.
std::vector<TalkList> talk() {
  std::vector<TalkList> out;
  out.push_back(list_of({{1, "See the lamps", true}, {2, "Ask after the ford", true}, {9, "Leave", true}}));
  TalkList box = list_of({{1, "", true}, {2, "", true}}, {{0, 2}});
  box.box = true;
  box.words = "Shall I light the way over?";
  out.push_back(box);
  out.push_back(list_of({{4, "By the reeds", true}, {5, "By the stones", true}}, {{1, 1}}));
  return out;
}

struct Game {
  OpenQuestion q;
  std::vector<TalkList> lists = talk();
  bool whole = true;
  proto::WorldSnapshot s;
  std::uint64_t now = 1000;
  std::uint64_t as_of = 1000;  // of the lists; a look at the flags is made when it is asked for
  bool answers = true;         // the flags' look is

  Game() {
    for (const proto::ChrHandle h : {kKeeper, kOther}) {
      proto::Chr c;
      c.handle = h;
      c.dist_m = 2;
      REQUIRE(s.chars.try_push_back(c));
    }
    s.ui.talk_choice = 0;
    q.want(kKeeper);
    offer(kKeeper);
    speak(kKeeper);
  }
  void step(std::uint64_t ms = 100) {
    now += ms;
    s.mono_ms = now;
    wake();
  }
  // The engine's thread looks several times at one snapshot, until the next one comes.
  void wake() {
    q.look(s, now);
    q.lists(lists, whole, as_of, now);
    if (q.waits() && answers) as_of = now;
  }
  void steps(int n) {
    for (int i = 0; i < n; ++i) step();
  }
  void offer(proto::ChrHandle who) {
    s.ui.talk_speaker.reset();
    s.ui.offer_kind = 1;
    s.ui.offer_shown = true;
    s.ui.offer_at_hand = who;
    step();
    s.ui.offer_kind.reset();
    s.ui.offer_shown = false;
    s.ui.offer_at_hand.reset();
  }
  void speak(proto::ChrHandle who) {
    s.ui.talk_speaker = who;
    steps(3);
    s.ui.talk_speaker.reset();
  }
  void up(std::optional<Lines> list, std::optional<Lines> question = {}, int looks = 3) {
    s.ui.talk_list = list;
    s.ui.talk_question = question;
    s.ui.talk_choice = proto::Ui::kNoEntry;
    ++s.ui.talk_window_number;
    steps(looks);
  }
  void down() {
    s.ui.talk_list.reset();
    s.ui.talk_question.reset();
  }
  void choose(std::uint32_t number, bool seen = true) {
    s.ui.talk_choice = number;
    if (seen) step();
    down();
    if (seen) step();
  }
  bool known() const { return q.now() && !q.now()->answers.empty(); }
  Words words() const {
    Words out;
    if (q.now()) {
      for (const OpenQuestion::Answer& a : q.now()->answers) out.push_back(a.words);
    }
    return out;
  }
  // How each window since the last call was found, and what was chosen in it.
  std::vector<std::string> notes() {
    std::vector<std::string> out;
    for (const OpenQuestion::Note& n : q.notes()) out.push_back(std::string(n.how) + " " + std::string(n.chose));
    return out;
  }
};

const Words kMain{"See the lamps", "Ask after the ford", "Leave"};
const Words kWays{"By the reeds", "By the stones"};

}  // namespace

TEST_CASE("open question: the list the talk begins with, the question behind an entry, the list behind its answer, and "
          "the first one again") {
  Game g;
  CHECK_FALSE(g.known());
  g.up(Lines{3, 0});
  CHECK(g.words() == kMain);
  CHECK(g.q.now()->list);
  CHECK(g.q.now()->id == 1);
  CHECK_FALSE(g.q.now()->whole);
  CHECK(g.q.now()->answers[1].number == 2);
  g.choose(2);
  CHECK_FALSE(g.known());
  g.speak(kKeeper);
  g.up({}, Lines{2, 0});
  REQUIRE(g.q.now());
  CHECK_FALSE(g.q.now()->list);
  CHECK(g.q.now()->id == 2);
  CHECK(g.q.now()->says == "Shall I light the way over?");
  CHECK(g.q.now()->answers == std::vector<OpenQuestion::Answer>{{1, "", Leads::Unknown, true}, {2, "", Leads::Unknown, true}});
  g.choose(1);
  CHECK_FALSE(g.known());
  g.up(Lines{2, 0});
  CHECK(g.words() == kWays);
  g.choose(5);
  g.speak(kKeeper);
  g.up(Lines{3, 0});
  CHECK(g.words() == kMain);
  g.choose(0);
  CHECK(g.notes() == std::vector<std::string>{"first known", "behind known", "behind known", "back left"});
  // The next talk begins with the first one again.
  g.offer(kKeeper);
  g.speak(kKeeper);
  g.up(Lines{3, 0});
  CHECK(g.words() == kMain);
  g.choose(9);
  CHECK(g.notes() == std::vector<std::string>{"first known"});
}

TEST_CASE("open question: nothing is told before the flags were looked at since the window came up") {
  Game g;
  g.answers = false;
  g.up(Lines{3, 0});
  CHECK(g.q.waits());
  CHECK_FALSE(g.known());
  g.answers = true;
  g.steps(2);
  CHECK_FALSE(g.q.waits());
  CHECK(g.words() == kMain);
  // What changes afterwards changes nothing on the screen.
  g.lists[0].rows.erase(g.lists[0].rows.begin() + 1);
  g.steps(3);
  CHECK(g.words() == kMain);
  g.choose(2);
  g.answers = false;
  g.up({}, Lines{2, 0});
  g.choose(1);
  CHECK(g.notes() == std::vector<std::string>{"first known", "late some"});
}

TEST_CASE("open question: the lines that hold are as many as those on the screen, or it isn't told") {
  Game g;
  g.up(Lines{4, 0});
  CHECK_FALSE(g.known());
  g.choose(2);
  // One of its entries hangs on something nobody knows: it is on the screen, or it isn't, by their number alone.
  g.lists[0].rows[1] = {2, "", false};
  g.speak(kKeeper);
  g.offer(kKeeper);
  g.up(Lines{3, 0});
  CHECK(g.words() == Words{"See the lamps", "", "Leave"});
  CHECK_FALSE(g.q.now()->answers[1].sure);
  g.choose(2);
  g.offer(kKeeper);
  g.up(Lines{2, 0});
  CHECK(g.words() == Words{"See the lamps", "Leave"});
  g.choose(9);
  g.lists[0].rows.push_back({12, "", false});
  g.offer(kKeeper);
  g.up(Lines{3, 0});  // one of the two
  CHECK_FALSE(g.known());
  g.choose(9);
  CHECK(g.notes() == std::vector<std::string>{"none some", "first known", "first known", "unsure known"});
}

TEST_CASE("open question: after a choice that nobody saw it is told only where no other list has so many lines") {
  Game g;
  g.up(Lines{3, 0});
  g.choose(2, false);
  g.up({}, Lines{2, 0});  // at the very next look: what was chosen before is gone
  CHECK(g.known());
  g.choose(2);
  CHECK(g.notes() == std::vector<std::string>{"first none", "only known"});
  g.offer(kKeeper);
  g.lists.push_back(list_of({{6, "A", true}, {7, "B", true}, {8, "C", true}}, {{2, 4}}));
  g.up(Lines{3, 0});
  CHECK(g.words() == kMain);  // the talk's first, whatever else there is
  g.choose(1, false);
  g.up(Lines{3, 0});
  CHECK_FALSE(g.known());
  g.choose(8, false);
  g.up(Lines{2, 0});
  CHECK(g.words() == kWays);
  g.choose(4);
  // Two that lie behind the same answer.
  g.lists.push_back(list_of({{6, "D", true}, {7, "E", true}, {8, "F", true}}, {{2, 4}}));
  g.up(Lines{3, 0});
  CHECK_FALSE(g.known());
  g.choose(6);
  // And where some were left out, one that is missing might be it.
  g.offer(kKeeper);
  g.up(Lines{3, 0}, {}, 0);
  g.choose(1, false);
  g.whole = false;
  g.up(Lines{2, 0});
  CHECK_FALSE(g.known());
  g.choose(4);
  CHECK(g.notes() ==
        std::vector<std::string>{"first none", "several none", "only known", "several known", "none known"});
}

TEST_CASE("open question: windows that went by unseen, or before anybody asked, leave the way unknown") {
  Game g;
  g.up(Lines{3, 0});
  g.choose(1);
  g.lists.push_back(list_of({{6, "A", true}, {7, "B", true}, {8, "C", true}}, {{0, 2}}));
  ++g.s.ui.talk_window_number;
  g.up(Lines{3, 0});  // the one between nobody saw
  CHECK_FALSE(g.known());
  g.choose(1);
  CHECK(g.notes() == std::vector<std::string>{"first known", "several known"});
  // Somebody else is asked for, and then the keeper again, in the middle of the talk.
  g.q.want(kOther);
  g.up(Lines{3, 0});
  g.q.want(kKeeper);
  g.steps(2);
  CHECK_FALSE(g.known());
  g.choose(2);
  g.up(Lines{2, 0});
  CHECK(g.words() == kWays);
}

TEST_CASE("open question: a window first seen with its choice made leaves the way unknown too") {
  Game g;
  g.up(Lines{3, 0}, {}, 0);  // the first list came and was chosen from between two looks
  g.choose(2);
  g.up({}, Lines{3, 0});  // by the way alone it would be the first list again, or none
  CHECK_FALSE(g.known());
  g.choose(0);
  g.up({}, Lines{2, 0});
  CHECK(g.words() == Words{"", ""});  // the one with two answers in a box, wherever the talk is
  g.choose(1);
  CHECK(g.notes() == std::vector<std::string>{"none left", "only known"});
}

TEST_CASE("open question: told while a list was left out of the reading, it isn't certain what comes after it") {
  Game g;
  // Two lists that the talk may begin with, alike in their numbers, and one of three lines behind each.
  g.lists = {list_of({{1, "Of the bridge", true}, {2, "Leave", true}}),
             list_of({{1, "Of the ferry", true}, {2, "Leave", true}}),
             list_of({{1, "Its arches", true}, {2, "Its keeper", true}, {3, "Its toll", true}}, {{0, 1}}),
             list_of({{1, "Its ropes", true}, {2, "Its bell", true}, {3, "Its fare", true}}, {{1, 1}})};
  for (std::size_t i = 0; i < g.lists.size(); ++i) g.lists[i].mark = i + 1;
  const std::vector<TalkList> all = g.lists;
  g.s.ui.talk_kind = proto::Ui::Window::List;
  SUBCASE("the reader left the other one out") {
    g.lists = {all[1], all[3]};
    g.lists[1].under = {{0, 1}};
    g.whole = false;
    g.up(Lines{2, 0});
    CHECK(g.words() == Words{"Of the ferry", "Leave"});
    CHECK_FALSE(g.q.now()->whole);
    g.lists = all;
    g.whole = true;
    g.choose(1);
    g.up(Lines{3, 0});
    CHECK(g.words() == Words{"Its ropes", "Its bell", "Its fare"});  // likely, by what is known
    CHECK_FALSE(g.q.now()->whole);
  }
  SUBCASE("nothing was left out, and the two can't be told apart") {
    g.up(Lines{2, 0});
    CHECK_FALSE(g.known());
    g.choose(1);
    g.up(Lines{3, 0});
    CHECK_FALSE(g.known());
  }
}

TEST_CASE("open question: the core is told as a window comes, when more is known, and that it has gone") {
  Game g;
  CHECK_FALSE(g.q.news());
  g.up(Lines{3, 0}, {}, 1);
  auto told = g.q.news();
  REQUIRE(told);
  CHECK(told->body == kKeeper);
  CHECK(told->id == 1);
  CHECK(told->answers.empty());
  CHECK_FALSE(g.q.news());
  g.steps(2);
  told = g.q.news();
  REQUIRE(told);
  CHECK(told->id == 1);
  CHECK(told->answers.size() == 3);
  g.steps(5);
  CHECK_FALSE(g.q.news());
  g.choose(2);
  told = g.q.news();
  REQUIRE(told);
  CHECK(*told == core::GameQuestion{});
  CHECK_FALSE(g.q.news());
}

TEST_CASE("open question: looked at for the first time in the middle of a talk, the way there isn't known") {
  Game g;
  g.lists.push_back(list_of({{6, "A", true}, {7, "B", true}, {8, "C", true}}, {{0, 2}}));
  std::uint32_t before = 0;
  SUBCASE("two windows came before this one") { before = 2; }
  SUBCASE("none did") {}
  g.s.ui.talk_window_number = before;
  g.q = OpenQuestion{};
  g.q.want(kKeeper);
  g.s.ui.talk_speaker = kKeeper;
  g.s.ui.talk_list = Lines{3, 0};
  g.s.ui.talk_choice = proto::Ui::kNoEntry;
  ++g.s.ui.talk_window_number;
  g.steps(4);
  CHECK(g.known() == (before == 0));
}

TEST_CASE("open question: a choice that none of its answers has shows that the wrong one was told, and no more is") {
  Game g;
  g.up(Lines{3, 0});
  CHECK(g.known());
  g.choose(7);
  g.up(Lines{3, 0});
  CHECK_FALSE(g.known());
  g.choose(1);
  g.offer(kKeeper);
  g.up(Lines{3, 0});
  CHECK(g.known());
  g.choose(1);
  CHECK(g.notes() == std::vector<std::string>{"first other", "doubt some", "first known"});
}

TEST_CASE("open question: both kinds' places hold something, and the kind, once read, says which") {
  Game g;
  g.lists[1].under.clear();
  g.lists[1].first = true;
  g.up(Lines{3, 0}, Lines{2, 1});
  CHECK_FALSE(g.known());
  g.choose(1);
  g.offer(kKeeper);
  g.s.ui.talk_kind = proto::Ui::Window::List;
  g.up(Lines{3, 0}, Lines{2, 1});
  CHECK(g.words() == kMain);
  CHECK(g.q.now()->whole);
  g.choose(1);
  // An entry that nobody can tell of isn't on the screen where there are only as many lines as hold.
  g.lists[0].rows.push_back({12, "", false});
  g.offer(kKeeper);
  g.up(Lines{3, 0}, Lines{2, 1});
  CHECK(g.words() == kMain);
  CHECK(g.q.now()->whole);
  g.choose(1);
  g.lists[0].rows.pop_back();
  g.whole = false;
  g.offer(kKeeper);
  g.up(Lines{3, 0}, Lines{2, 1});
  CHECK(g.words() == kMain);
  CHECK_FALSE(g.q.now()->whole);
  g.choose(1);
  g.offer(kKeeper);
  g.s.ui.talk_kind = proto::Ui::Window::Question;
  g.up(Lines{3, 0}, Lines{2, 1});
  REQUIRE(g.known());
  CHECK_FALSE(g.q.now()->list);
}

TEST_CASE("open question: one list that stands among them for each way there is one, and what comes next may lie behind "
          "either") {
  Game g;
  TalkList twin = g.lists[2];
  twin.mark = g.lists[2].mark = 7;
  twin.under = {{0, 1}};
  g.lists.push_back(twin);
  g.lists.push_back(list_of({{6, "A", true}, {7, "B", true}, {8, "C", true}}, {{3, 4}}));
  g.up(Lines{3, 0});
  g.choose(1, false);
  g.up(Lines{2, 0});
  CHECK(g.words() == kWays);
  g.choose(4);
  g.up(Lines{3, 0});
  CHECK(g.words() == Words{"A", "B", "C"});
  g.choose(6);
  CHECK(g.notes() == std::vector<std::string>{"first none", "only known", "behind known"});
}

TEST_CASE("open question: only of the one who talks") {
  Game g;
  g.offer(kOther);
  g.speak(kOther);
  g.up(Lines{3, 0});
  CHECK_FALSE(g.known());
  g.choose(1);
  CHECK(g.notes().empty());
  // Far from whom the offer named last, it is the one who spoke.
  g.offer(kOther);
  g.s.chars[1].dist_m = 30;
  g.speak(kKeeper);
  g.up(Lines{3, 0});
  CHECK(g.words() == kMain);
}

TEST_CASE("open question: a look that reads nothing is no window gone, a longer time is, and its number may come later") {
  Game g;
  g.up(Lines{3, 0});
  g.down();
  g.steps(2);
  CHECK(g.words() == kMain);
  g.s.ui.talk_list = Lines{3, 1};
  g.steps(2);
  CHECK(g.words() == kMain);
  g.down();
  g.steps(4);
  CHECK_FALSE(g.known());
  CHECK(g.notes() == std::vector<std::string>{"first none"});
  g.s.ui.talk_choice = 2;
  g.step();
  g.up({}, Lines{2, 0});
  CHECK(g.known());
  g.choose(1);
  CHECK(g.notes() == std::vector<std::string>{"behind known"});
  // Where the number is never read, no way is known.
  g.up(Lines{2, 0});
  g.down();
  g.s.ui.talk_choice.reset();
  g.steps(4);
  g.up(Lines{3, 0});
  CHECK(g.words() == kMain);
  g.choose(1);
  CHECK(g.notes() == std::vector<std::string>{"behind none", "only known"});
}

TEST_CASE("open question: lists read anew with other flags are the same ones, by the reader's number or by what they say") {
  for (const bool numbered : {false, true}) {
    CAPTURE(numbered);
    Game g;
    if (numbered) {
      for (std::uint32_t i = 0; i < 3; ++i) g.lists[i].mark = 40 + i;
    }
    g.up(Lines{3, 0});
    g.choose(2);
    // The choice set a flag: a new entry stands in the first, another list comes before it, and the question lies behind
    // the first at its new place.
    g.lists[0].rows.insert(g.lists[0].rows.begin() + 1, {3, "Ask after the lamps", true});
    TalkList news = list_of({{1, "Take it", true}, {2, "Leave it", true}}, {{1, 3}});
    if (numbered) news.mark = 50;
    g.lists.insert(g.lists.begin(), news);
    g.lists[2].under = {{1, 2}};
    g.lists[3].under = {{2, 1}};
    g.up({}, Lines{2, 0});
    CHECK(g.known());
    g.choose(1);
    g.up(Lines{2, 0});
    CHECK(g.words() == kWays);
    g.choose(4);
    g.up(Lines{4, 0});
    CHECK(g.words() == Words{"See the lamps", "Ask after the lamps", "Ask after the ford", "Leave"});
    g.choose(3);
    g.up(Lines{2, 0});
    CHECK(g.words() == Words{"Take it", "Leave it"});
    CHECK(g.notes() == std::vector<std::string>{"first known", "behind known", "behind known", "back known"});
  }
}

TEST_CASE("open question: a list of two lines that the reader knows otherwise isn't taken for a yes or no") {
  Game g;
  g.lists.pop_back();  // the list of three, and the question behind its second entry
  g.s.ui.talk_kind = proto::Ui::Window::List;
  // The first window has two lines: one of the three isn't there, for a reason that the reader doesn't know.
  g.up(Lines{2, 0});
  CHECK_FALSE(g.known());
  CHECK_FALSE((g.q.now() && g.q.now()->whole));
  g.choose(2);
  CHECK(g.notes() == std::vector<std::string>{"none some"});
}

TEST_CASE("open question: each window's class is noted as it was read, known or not") {
  Game g;
  g.s.ui.talk_class = 4096;
  g.up(Lines{3, 0});
  g.choose(2);
  g.s.ui.talk_class.reset();
  g.up({}, Lines{2, 0});
  g.choose(1);
  const auto notes = g.q.notes();
  REQUIRE(notes.size() == 2);
  CHECK(notes[0].kind == 4096);
  CHECK(notes[1].kind == 0);
}

TEST_CASE("open question: a question of yes or no in a list's window is told by the way there, and never chosen from") {
  Game g;
  g.s.ui.talk_kind = proto::Ui::Window::List;
  g.up(Lines{3, 0});
  g.choose(2);
  g.up(Lines{2, 0});
  REQUIRE(g.known());
  CHECK_FALSE(g.q.now()->list);
  CHECK(g.q.now()->says == "Shall I light the way over?");
  CHECK_FALSE(g.q.now()->whole);
  g.choose(1);
  CHECK(g.notes() == std::vector<std::string>{"first known", "behind known"});
  // And what comes behind it is the list's own again. It isn't whole: the yes or no could stand there too.
  g.up(Lines{2, 0});
  CHECK(g.words() == kWays);
  CHECK_FALSE(g.q.now()->whole);
}

TEST_CASE("open question: a list of two and a yes or no behind the same answer: in a list's window it is the list, by hand") {
  Game g;
  g.s.ui.talk_kind = proto::Ui::Window::List;
  g.lists[2].under = {{0, 2}};
  g.up(Lines{3, 0});
  g.choose(2);
  g.up(Lines{2, 0});
  CHECK(g.words() == kWays);
  CHECK_FALSE(g.q.now()->whole);
  g.choose(4);
  CHECK(g.notes() == std::vector<std::string>{"first known", "behind known"});
  // In a question's own window it is the yes or no.
  g.offer(kKeeper);
  g.up(Lines{3, 0});
  g.choose(2);
  g.s.ui.talk_kind = proto::Ui::Window::Question;
  g.up({}, Lines{2, 0});
  REQUIRE(g.known());
  CHECK_FALSE(g.q.now()->list);
  CHECK(g.q.now()->whole);
}

TEST_CASE("open question: a list of two lines may be chosen from where no yes or no of the talk can stand") {
  for (const bool boxed : {false, true}) {
    CAPTURE(boxed);
    Game g;
    g.s.ui.talk_kind = proto::Ui::Window::List;
    if (!boxed) {
      g.lists.erase(g.lists.begin() + 1);
      g.lists[1].under = {{0, 2}};
    }
    g.up(Lines{3, 0});
    g.choose(0, false);  // what was chosen isn't known: any of the talk's may follow
    g.up(Lines{2, 0});
    CHECK(g.words() == kWays);
    CHECK(g.q.now()->whole == !boxed);
  }
}

TEST_CASE("open question: one that can't stand there by the way is told, and never chosen from") {
  Game g;
  g.lists.erase(g.lists.begin() + 1);
  g.lists[1].under = {{0, 2}};
  g.s.ui.talk_kind = proto::Ui::Window::List;
  // The talk begins with a list of three, and the window has two lines: as many as the one behind its second entry.
  g.up(Lines{2, 0});
  CHECK(g.words() == kWays);
  CHECK_FALSE(g.q.now()->whole);
  g.choose(4);
  CHECK(g.notes() == std::vector<std::string>{"only known"});
}

// The merchant of the owner's round of prealpha.24: six entries, of one of which nobody knows whether it holds, and
// five lines on the screen each time. With six it is there, and may be chosen as the others.
TEST_CASE("open question: a list with one entry that hangs on something unknown") {
  for (const bool there : {false, true}) {
    CAPTURE(there);
    Game g;
    g.s.ui.talk_kind = proto::Ui::Window::List;
    g.lists = {list_of({{1, "Buy lamps", true}, {2, "Sell", true}, {3, "Show the map", false}, {4, "Ask after the ford", true},
                        {5, "Ask after the bell", true}, {9, "Leave", true}})};
    g.offer(kKeeper);
    g.up(Lines{static_cast<std::uint8_t>(there ? 6 : 5), 0});
    REQUIRE(g.known());
    const auto lines = [&](const char* third) {
      return there ? Words{"Buy lamps", "Sell", third, "Ask after the ford", "Ask after the bell", "Leave"}
                   : Words{"Buy lamps", "Sell", "Ask after the ford", "Ask after the bell", "Leave"};
    };
    CHECK(g.words() == lines("Show the map"));
    CHECK(g.q.now()->whole);
    CHECK(std::ranges::all_of(g.q.now()->answers, &OpenQuestion::Answer::sure));
    // The reader left something out: then nothing is certain, and nobody is told of it.
    g.choose(4);
    g.whole = false;
    g.offer(kKeeper);
    g.up(Lines{static_cast<std::uint8_t>(there ? 6 : 5), 0});
    CHECK(g.words() == lines(""));
    CHECK_FALSE(g.q.now()->whole);
    CHECK(std::ranges::count(g.q.now()->answers, false, &OpenQuestion::Answer::sure) == (there ? 1 : 0));
  }
  // Of two such entries one may be there: nobody can tell which. None, or both, is certain.
  for (const std::uint8_t lines : {std::uint8_t{2}, std::uint8_t{3}, std::uint8_t{4}}) {
    CAPTURE(lines);
    Game g;
    g.s.ui.talk_kind = proto::Ui::Window::List;
    g.lists = {list_of({{1, "Buy lamps", true}, {2, "Ford", false}, {3, "Bell", false}, {9, "Leave", true}})};
    g.offer(kKeeper);
    g.up(Lines{lines, 0});
    CHECK(g.known() == (lines != 3));
    CHECK((g.q.now() && g.q.now()->whole) == (lines != 3));
  }
}

// Two lists behind the same answer that differ in their open entry alone. Where it isn't on the screen they are the same,
// and where it is nobody can tell which of the two it is. In the other order of lists too.
TEST_CASE("open question: two lists that differ only in an entry that hangs on something unknown") {
  for (const bool first : {false, true}) {
    for (const std::uint8_t lines : {std::uint8_t{3}, std::uint8_t{4}}) {
      for (const bool open : {false, true}) {  // whether the other list has an open entry at all
        CAPTURE(first);
        CAPTURE(lines);
        CAPTURE(open);
        Game g;
        g.s.ui.talk_kind = proto::Ui::Window::List;
        TalkList a = list_of({{1, "Ford", true}, {2, "Bell", true}, {3, "Show the map", false}, {9, "Leave", true}});
        TalkList b = list_of({{1, "Ford", true}, {2, "Bell", true}, {4, "Show the lamp", false}, {9, "Leave", true}});
        if (!open) b.rows.erase(b.rows.begin() + 2);
        a.first = b.first = true;
        g.lists = first ? std::vector{b, a} : std::vector{a, b};
        g.offer(kKeeper);
        g.up(Lines{lines, 0});
        // With four lines it can't be the one of three.
        const bool told = lines == 3 || !open;
        CHECK(g.known() == told);
        if (!told) continue;
        CHECK(g.q.now()->whole);
        CHECK(g.words() == (lines == 3 ? Words{"Ford", "Bell", "Leave"} : Words{"Ford", "Bell", "Show the map", "Leave"}));
      }
    }
  }
}

// What a yes or no is about, where nobody knows whether it holds: it stands there, so its words are right.
TEST_CASE("open question: a question that hangs on something unknown, once it stands there") {
  for (const bool kind : {false, true}) {
    CAPTURE(kind);
    Game g;
    for (TalkList::Row& x : g.lists[1].rows) x.sure = false;
    g.s.ui.talk_kind = kind ? std::optional(proto::Ui::Window::List) : std::nullopt;
    g.up(Lines{3, 0});
    g.choose(2);
    g.s.ui.talk_kind = kind ? std::optional(proto::Ui::Window::Question) : std::nullopt;
    g.up({}, Lines{2, 0});
    REQUIRE(g.known());
    CHECK_FALSE(g.q.now()->list);
    CHECK(g.q.now()->whole == kind);
    CHECK(g.q.now()->says == (kind ? "Shall I light the way over?" : ""));
  }
}

TEST_CASE("open question: lines that come after the window's first look are told as they are then, and none before") {
  Game g;
  // Four entries hold, and a fifth in the middle hangs on something unknown: with four lines it isn't there.
  g.lists = {list_of({{1, "See the lamps", true},
                      {2, "Ask after the ford", true},
                      {3, "The ferry", false},
                      {4, "The bridge", true},
                      {9, "Leave", true}})};
  g.s.ui.talk_kind = proto::Ui::Window::List;
  g.up(Lines{4, 0});
  REQUIRE(g.words() == Words{"See the lamps", "Ask after the ford", "The bridge", "Leave"});
  CHECK(g.q.now()->whole);
  (void)g.q.news();
  g.s.ui.talk_list = Lines{5, 0};
  g.step();
  CHECK(g.words() == Words{"See the lamps", "Ask after the ford", "The ferry", "The bridge", "Leave"});
  CHECK(g.q.now()->whole);
  CHECK(g.q.news().has_value());  // the core hears of it
  CHECK_FALSE(g.q.waits());
  g.choose(4);
  CHECK(g.notes() == std::vector<std::string>{"first known"});
}

TEST_CASE(
    "open question: fewer lines than before are believed on the second look, for a window that goes may lose them") {
  Game g;
  g.s.ui.talk_kind = proto::Ui::Window::List;
  g.up(Lines{3, 0});
  REQUIRE(g.words() == kMain);
  g.s.ui.talk_list = Lines{1, 0};
  g.step();
  CHECK(g.words() == kMain);
  g.choose(2);
  CHECK(g.notes() == std::vector<std::string>{"first known"});
  // The way goes on from there.
  g.s.ui.talk_kind = proto::Ui::Window::Question;
  g.up({}, Lines{2, 0});
  CHECK(g.q.now()->says == "Shall I light the way over?");

  Game h;
  h.lists = {list_of({{1, "See the lamps", true}, {2, "The ferry", false}, {9, "Leave", true}})};
  h.s.ui.talk_kind = proto::Ui::Window::List;
  h.up(Lines{3, 0});
  REQUIRE(h.words().size() == 3);
  h.s.ui.talk_list = Lines{2, 0};
  h.step();
  CHECK(h.words().size() == 3);
  for (int i = 0; i < 5; ++i) ++h.now, h.wake();
  CHECK(h.words().size() == 3);  // the same look again is no second one
  h.step();
  CHECK(h.words() == Words{"See the lamps", "Leave"});
  h.s.ui.talk_list.reset();  // a look that reads nothing
  h.s.ui.talk_question = Lines{2, 0};
  h.step();
  CHECK(h.words() == Words{"See the lamps", "Leave"});
}

TEST_CASE("open question: a kind that can be read only at a later look makes it one to choose from") {
  Game g;
  g.up(Lines{3, 0});
  REQUIRE(g.words() == kMain);
  CHECK_FALSE(g.q.now()->whole);
  g.s.ui.talk_kind = proto::Ui::Window::List;
  g.step();
  CHECK(g.words() == kMain);
  CHECK(g.q.now()->whole);
}

// Talks made up by chance and played as a script would: what stands there is known here, and what is told is held against
// it. Each yes or no comes in its own window, in a list's, or now this way and now that.
TEST_CASE("open question: random talks: what may be chosen from is what stands there") {
  long told = 0, whole = 0, boxes = 0, unsure = 0, by_count = 0, late = 0;
  for (unsigned seed = 0; seed < 6000; ++seed) {
    CAPTURE(seed);
    std::mt19937 r(seed), of_late(seed + 1);
    const auto n = [&](std::size_t k) { return static_cast<std::size_t>(r() % k); };
    Game g;
    g.lists.clear();
    const std::size_t many = 1 + n(6);
    for (std::size_t i = 0; i < many; ++i) {
      TalkList l;
      l.mark = static_cast<std::uint32_t>(i + 1);
      l.first = i == 0;
      l.box = i > 0 && n(3) == 0;
      if (l.box) l.words = "Question " + std::to_string(i);
      for (std::size_t k = 0, rows = l.box ? 2 : 2 + n(4); k < rows; ++k) {
        l.rows.push_back({static_cast<std::int64_t>(k + 1), l.box ? "" : std::to_string(i) + "." + std::to_string(k),
                          l.box || n(6) != 0});
      }
      if (i > 0) {
        const std::size_t u = n(i);
        TalkList::Under under;
        under.list = static_cast<decltype(under.list)>(u);
        under.answer = static_cast<std::int64_t>(1 + n(g.lists[u].rows.size()));
        l.under.push_back(under);
      }
      g.lists.push_back(std::move(l));
    }
    const std::vector<TalkList> all = g.lists;
    if (many > 1 && n(4) == 0) g.lists.pop_back(), g.whole = false;
    const std::size_t way = seed % 3;
    g.offer(kKeeper);
    std::size_t at = 0;
    for (int w = 0; w < 6; ++w) {
      const TalkList& t = all[at];
      std::vector<const TalkList::Row*> shown;
      for (const TalkList::Row& x : t.rows) {
        if (x.sure || n(2) == 0) shown.push_back(&x);
      }
      if (shown.empty()) shown.push_back(&t.rows[0]);
      const Lines lines{static_cast<std::uint8_t>(shown.size()), 0};
      const bool list = !t.box || way == 1 || (way == 2 && n(2) == 0);
      g.s.ui.talk_kind = list ? proto::Ui::Window::List : proto::Ui::Window::Question;
      // Now and then the window is seen before all of its lines are there, by one look or by a few.
      if (lines.count > 1 && of_late() % 4 == 0) {
        const Lines so_far{static_cast<std::uint8_t>(1 + of_late() % (lines.count - 1)), 0};
        const int looks = static_cast<int>(1 + of_late() % 4);
        if (list)
          g.up(so_far, {}, looks);
        else
          g.up({}, so_far, looks);
        (list ? g.s.ui.talk_list : g.s.ui.talk_question) = lines;
        g.steps(3);
        ++late;
      } else if (list) {
        g.up(lines);
      } else {
        g.up({}, lines);
      }
      const bool known = g.known();
      bool right = known && g.q.now()->list == !t.box && g.q.now()->says == t.words && g.words().size() == shown.size();
      for (std::size_t k = 0; right && k < shown.size(); ++k) {
        const OpenQuestion::Answer& a = g.q.now()->answers[k];
        right = a.number == shown[k]->answer && a.words == (a.sure ? shown[k]->words : "");
        unsure += !a.sure;
        by_count += a.sure && !shown[k]->sure;
      }
      const bool may = known && g.q.now()->whole;
      told += known, whole += may, boxes += right && t.box && list;
      if (may) CHECK(right);
      if (may) CHECK(std::ranges::all_of(g.q.now()->answers, &OpenQuestion::Answer::sure));
      if (t.box && list) CHECK_FALSE(may);
      if (known && way == 0 && g.whole) CHECK(right);
      const std::int64_t answer = shown[n(shown.size())]->answer;
      g.choose(static_cast<std::uint32_t>(answer), n(8) != 0);
      g.step();
      std::vector<std::size_t> next;
      for (std::size_t i = 0; i < all.size(); ++i) {
        for (const TalkList::Under& u : all[i].under) {
          if (u.list == at && u.answer == answer) next.push_back(i);
        }
      }
      if (!next.empty()) {
        at = next[n(next.size())];
      } else {  // the same again, or one that it lay behind; no yes or no comes back
        for (std::size_t up = n(3); at != 0 && (up > 0 || all[at].box); up -= up > 0) at = all[at].under[0].list;
      }
    }
  }
  CHECK(told > 24'000);
  CHECK(whole > 10'000);
  CHECK(boxes > 500);
  CHECK(unsure > 100);      // on the screen, and told without words
  CHECK(by_count > 1'000);  // told by the number of lines alone
  CHECK(late > 5'000);      // windows seen before all of their lines were there
  MESSAGE("told ", told, ", whole ", whole, ", unsure ", unsure, ", by the number of lines ", by_count);
}
