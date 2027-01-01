// Which list or question of a talk is open (O286; open_question.hpp): by the way there, or because no other has so many
// lines; and what isn't told, since it isn't certain. The game and the reader are stand-ins; every word is invented.
#include <doctest.h>

#include <cstdint>
#include <optional>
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
  void step() {
    now += 100;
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
  // A question of a yes and a no was seen in a window of its own before, so none is looked for in a list's.
  void apart() {
    up(Lines{3, 0});
    choose(2);
    s.ui.talk_kind = proto::Ui::Window::Question;
    up({}, Lines{2, 0});
    choose(1);
    s.ui.talk_kind.reset();
    CHECK(notes() == std::vector<std::string>{"first known", "behind known"});
    offer(kKeeper);
  }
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
  g.apart();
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
  g.apart();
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
  // Only what is known of all its entries may be chosen from, though one that holds no more isn't on the screen.
  g.lists[0].rows.push_back({12, "", false});
  g.offer(kKeeper);
  g.up(Lines{3, 0}, Lines{2, 1});
  CHECK(g.words() == kMain);
  CHECK_FALSE(g.q.now()->whole);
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

TEST_CASE("open question: one of a yes and a no in the list's window is counted by that window's lines") {
  Game g;
  g.s.ui.talk_kind = proto::Ui::Window::List;
  g.s.ui.talk_class = 4096;
  g.up(Lines{3, 0});
  CHECK(g.words() == kMain);
  CHECK(g.q.now()->list);
  g.choose(2);
  g.up(Lines{2, 0});
  REQUIRE(g.known());
  CHECK(g.words() == Words{"", ""});
  CHECK(g.q.now()->says == "Shall I light the way over?");
  CHECK_FALSE(g.q.now()->list);  // what it asks is a yes or a no, whatever its window
  CHECK(g.q.now()->whole);
  g.choose(1);
  g.up(Lines{2, 0});
  CHECK(g.words() == kWays);
  CHECK(g.q.now()->list);
  CHECK_FALSE(g.q.now()->whole);  // the question before could stand there again
  g.choose(4);
  CHECK(g.notes() == std::vector<std::string>{"first known", "behind known", "behind known"});
  // Its window's kind not read: the same, but never to be chosen from. The list of two isn't taken for it.
  g.s.ui.talk_kind.reset();
  g.offer(kKeeper);
  g.up(Lines{3, 0});
  g.choose(2);
  g.up(Lines{2, 0});
  CHECK(g.words() == Words{"", ""});
  CHECK_FALSE(g.q.now()->whole);
  g.choose(1);
  CHECK(g.notes() == std::vector<std::string>{"first known", "behind known"});
  // Once one has been seen in a window of its own, it is no more looked for in a list's, in any talk.
  const auto as = [&](proto::Ui::Window kind, std::optional<Lines> list, std::optional<Lines> question = {}) {
    g.s.ui.talk_kind = kind;
    g.up(list, question);
  };
  using Kind = proto::Ui::Window;
  g.offer(kKeeper);
  as(Kind::List, Lines{3, 0});
  g.choose(2);
  as(Kind::Question, {}, Lines{2, 0});
  CHECK(g.q.now()->whole);
  g.choose(1);
  for (int i = 0; i < 2; ++i) {
    as(Kind::List, Lines{2, 0});
    CHECK(g.words() == kWays);
    CHECK(g.q.now()->whole);
    g.choose(4);
    g.q.want(std::nullopt);
    g.q.want(kKeeper);
    g.offer(kKeeper);
    as(Kind::List, Lines{3, 0});
    g.choose(2);
    as(Kind::Question, {}, Lines{2, 0});
    g.choose(1);
  }
}

TEST_CASE("open question: where a list of two or a question could stand in the list's window, neither is told") {
  Game g;
  g.s.ui.talk_kind = proto::Ui::Window::List;
  g.lists[2].under = {{0, 2}};  // both behind the same answer
  g.up(Lines{3, 0});
  g.choose(2);
  g.up(Lines{2, 0});
  CHECK_FALSE(g.known());
  g.choose(1);
  CHECK(g.notes() == std::vector<std::string>{"first known", "several known"});
  // Nor where the way isn't known, by its lines alone.
  g.lists[2].under = {{1, 1}};
  g.offer(kKeeper);
  g.up(Lines{3, 0});
  g.choose(1, false);
  for (const auto kind : {std::optional(proto::Ui::Window::List), std::optional<proto::Ui::Window>()}) {
    g.s.ui.talk_kind = kind;
    g.up(Lines{2, 0});
    CHECK_FALSE(g.known());
    g.choose(4, false);
  }
}

TEST_CASE("open question: one list that stands among them for each way there is one, and what comes next may lie behind "
          "either") {
  Game g;
  g.apart();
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
