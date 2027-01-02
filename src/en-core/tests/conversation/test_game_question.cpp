// A question of the game's, or somebody's list, answered by what the Tarnished says (game_question.hpp; O286; proposal
// 0024 §9): the box with the answers, what is said matched to one of them, the choice handed on and how it ends, the
// person's own reminder after a silence, and what stops each. Every line and name here is invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../conversation/fake_voice.hpp"
#include "en/core/answer_meant.hpp"
#include "en/core/game_question.hpp"
#include "en/core/stubs.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr proto::ChrHandle kFerryman{0x700}, kStranger{0x800};
constexpr Mono kSilence = QuestionBox::kSilenceMs;
const std::string kAsk = "Will you carry the lamp over the ford?";
const std::string kReminder = "The lamp waits, and so do I. Take it across, or leave it with me.";

GameQuestion ford(std::uint32_t id = 7) {
  GameQuestion q;
  q.body = kFerryman;
  q.id = id;
  q.says = kAsk;
  q.answers = {{1, "Carry the lamp", TalkRow::Leads::Unknown, true},
               {2, "Do not carry it", TalkRow::Leads::Unknown, true}};
  q.whole = true;
  return q;
}

GameQuestion list(std::uint32_t id = 9) {
  GameQuestion q;
  q.body = kFerryman;
  q.id = id;
  q.list = true;
  q.answers = {{4, "See the lamps", TalkRow::Leads::Shop, true},
               {6, "Ask after the ford", TalkRow::Leads::Talk, true},
               {9, "Leave", TalkRow::Leads::Leave, true}};
  q.whole = true;
  return q;
}

struct Ford {
  Persona who;
  stubs::StubSpeech speech;
  SpeechParts parts = speech.parts();
  QuestionBox box;
  bool allowed = true, calls = true, page_free = true, decisions = true;
  bool there = true;  // the person, within reach
  Mono now = 10'000;
  std::optional<proto::UiEvent> ui, page_ui;
  std::optional<proto::LlmEvent> llm;
  std::string voice;
  std::optional<std::int64_t> wanted;  // an entry the player wished for before the list came
  Voice heard;
  proto::SpeechNow aloud;
  std::vector<ContentFile> prompts;

  QuestionOut last;
  proto::UiModel model;
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  std::vector<QuestionTask> tasks;
  std::vector<ChosenAnswer> chosen;
  std::vector<std::string> pages, said, notices;
  std::vector<QuestionNote> notes;
  std::vector<CallNote> noted;
  std::vector<proto::DecisionPick> decided;
  int opened = 0;

  Ford() {
    who.id = "ferryman_test";
    who.display_name_fallback = "Ferryman";
    who.reply_words_max = 30;
    who.stages.push_back(PersonaStage{});
    who.stages.back().id = "base";
    who.record = nlohmann::json{{"stages", {{{"id", "base"}}}}};
  }
  const QuestionOut& step(Mono ms = 33) {
    now += ms;
    aloud.lines = heard.states(now);
    QuestionIn in;
    in.now = now;
    in.allowed = allowed;
    in.calls = calls;
    in.page_free = page_free;
    in.llm = llm ? &*llm : nullptr;
    in.page_ui = page_ui ? &*page_ui : nullptr;
    in.ui = ui ? &*ui : nullptr;
    in.decisions = decisions;
    in.decisions_bound_ms = decisions ? 1'500 : 0;
    in.decision_prompts = prompts;
    in.parts = &parts;
    in.voice = &aloud;
    in.wanted = wanted;
    in.person = [&](proto::ChrHandle h) -> std::optional<TakenPerson> {
      if (!there) return std::nullopt;
      if (h != kFerryman) return std::nullopt;
      return TakenPerson{3, &who, 0, "Ferryman", 30, voice};
    };
    in.prompt = [&](std::size_t, proto::ChrHandle, const QuestionTask& t) -> std::optional<RenderedPrompt> {
      tasks.push_back(t);
      RenderedPrompt p;
      p.messages = {proto::Message::system("Invented.", true), proto::Message::user("They wait.")};
      return p;
    };
    last = box.step(in);
    ui.reset();
    page_ui.reset();
    llm.reset();
    if (last.opened) ++opened;
    for (const proto::LlmRequest& r : last.requests) requests.push_back(r);
    for (const proto::RequestId id : last.cancels) cancels.push_back(id);
    for (const TakenSaid& x : last.said) said.push_back(x.text);
    for (const QuestionNote& n : last.notes) notes.push_back(n);
    for (const CallNote& n : last.calls) noted.push_back(n);
    for (const proto::DecisionPick& p : last.decided) decided.push_back(p);
    if (last.choose) chosen.push_back(*last.choose);
    if (last.notice) notices.push_back(*last.notice);
    heard.take(last.voice, now);
    if (last.page && (pages.empty() || pages.back() != last.page->text)) {
      pages.push_back(last.page->text);
      page_ui = proto::UiEvent{proto::UiEvent::PageShown{last.page->id, static_cast<std::uint64_t>(now)}};
    }
    model = proto::UiModel{};
    box.show(model);
    return last;
  }
  void run(Mono ms) {
    for (const Mono until = now + ms; now < until;) step();
  }
  void does(proto::UiEvent e) {
    REQUIRE(box.takes(e, now));
    ui = std::move(e);
    step();
  }
  void types(const std::string& text) { does(proto::UiEvent{proto::UiEvent::Submit{text, {}, {}}}); }
  void closes(proto::CloseReason why) { does(proto::UiEvent{proto::UiEvent::Close{why, "", {}}}); }
  void answers(const std::string& text) {
    proto::LlmEvent d;
    d.id = requests.back().id;
    d.text = text;
    llm = d;
    step();
    ends();
  }
  void ends(proto::ErrorClass error = proto::ErrorClass::None) {
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = requests.back().id;
    e.chat = proto::ChatResult{};
    e.chat->error = error;
    llm = e;
    step();
  }
  void picks(const std::string& key, proto::DecidedBy by = proto::DecidedBy::Model) {
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = requests.back().id;
    e.pick = proto::DecisionPick{};
    e.pick->key = key;
    e.pick->by = by;
    e.pick->task = std::string(kAnswerTask);
    llm = e;
    step();
  }
  [[nodiscard]] int count(QuestionNote::What what) const {
    return static_cast<int>(std::ranges::count(notes, what, &QuestionNote::what));
  }
  [[nodiscard]] const proto::DecisionCall* asked() const {
    return requests.empty() ? nullptr : std::get_if<proto::DecisionCall>(&requests.back().body);
  }
};

}  // namespace

TEST_CASE("the game's question: the box opens with it and its answers, and a plain word chooses one, once") {
  Ford f;
  f.step();
  CHECK(f.model.chat.view == proto::BoxView::Closed);
  CHECK_FALSE(f.box.busy());
  f.box.known(ford());
  f.step();
  CHECK(f.opened == 1);
  CHECK(f.model.chat.view == proto::BoxView::Open);
  CHECK(f.model.chat.question);
  CHECK(f.model.chat.partner == "Ferryman");
  CHECK(f.model.chat.heard_keys == std::vector<std::string>{"ferryman_test"});
  CHECK(f.model.chat.offers == std::vector<std::string>{"Carry the lamp", "Do not carry it"});
  REQUIRE(f.model.chat.history.size() == 1);
  CHECK(f.model.chat.history[0].text == kAsk);
  f.types("Yes, gladly.");
  CHECK(f.chosen == std::vector<ChosenAnswer>{{7, 0, 1, 2}});
  CHECK(f.requests.empty());
  CHECK(f.model.chat.view == proto::BoxView::Open);  // the player's keys stay with the box while the light moves
  CHECK(f.model.chat.offers.empty());
  f.types("No, wait!");  // too late: the choice is on its way
  f.run(500);
  CHECK(f.chosen.size() == 1);
  f.box.chosen(7, ChoiceEnd::Done);
  f.step();
  CHECK(f.model.chat.view == proto::BoxView::Closed);
  CHECK(f.count(QuestionNote::What::Done) == 1);
  CHECK(f.notices.empty());
  f.run(20'000);  // the window goes a moment later: nothing opens again, and nobody reminds anyone
  CHECK(f.opened == 1);
  CHECK(f.requests.empty());
  f.box.known(std::nullopt);
  f.run(200);
  CHECK_FALSE(f.box.busy());
}

TEST_CASE("the game's question: a box of yes and no has our words for its two numbers") {
  Ford f;
  GameQuestion q = ford();
  q.says.clear();
  q.answers = {{1, "", TalkRow::Leads::Unknown, true}, {2, "", TalkRow::Leads::Unknown, true}};
  f.box.known(q);
  f.step();
  CHECK(f.model.chat.offers == std::vector<std::string>{"Yes", "No"});
  CHECK(f.model.chat.history.empty());
  f.types("I would rather not");
  CHECK(f.chosen == std::vector<ChosenAnswer>{{7, 1, 2, 2}});
}

TEST_CASE("the game's question: what the rules don't settle goes to a model, and none of its answers brings it back") {
  Ford f;
  f.box.known(ford());
  f.step();
  f.types("That lamp is coming with me.");
  REQUIRE(f.asked() != nullptr);
  CHECK(f.asked()->task == kAnswerTask);
  CHECK(f.asked()->slot == proto::kDecisions);
  CHECK(f.asked()->options.size() == 3);
  // The game's words go to no file.
  CHECK(f.noted.back().titles == std::vector<std::string>{"Carry the lamp", "Do not carry it", kAsk});
  CHECK(f.model.chat.state == proto::ConvState::Awaiting);
  SUBCASE("it names one") {
    f.picks("1");
    CHECK(f.chosen == std::vector<ChosenAnswer>{{7, 0, 1, 2}});
    CHECK(f.decided.size() == 1);
    CHECK(f.count(QuestionNote::What::Said) == 1);
  }
  SUBCASE("it names none: the person takes it up and puts the choice again") {
    f.picks(std::string(kNoAnswerKey));
    CHECK(f.chosen.empty());
    REQUIRE(f.tasks.size() == 1);
    CHECK(f.tasks[0].said == "That lamp is coming with me.");
    CHECK(f.tasks[0].asks == kAsk);
    CHECK(f.tasks[0].answers == std::vector<std::string>{"Carry the lamp", "Do not carry it"});
    CHECK(std::get<proto::ChatRequest>(f.requests.back().body).purpose == proto::Purpose::Reply);
    f.answers("Heavy, is it? Then say plainly: do you take it, or do I keep it?");
    f.run(15'000);
    CHECK(f.said == std::vector<std::string>{"Heavy, is it? Then say plainly: do you take it, or do I keep it?"});
    REQUIRE(f.model.chat.history.size() == 3);
    CHECK(f.model.chat.history[1].text == "That lamp is coming with me.");
    CHECK(f.model.chat.history[2].text == f.said[0]);
    f.run(3 * kSilence);  // the choice was put again by this: no reminder on top
    CHECK(f.tasks.size() == 1);
    f.types("How deep is the water?");
    f.picks(std::string(kNoAnswerKey));
    REQUIRE(f.tasks.size() == 2);
    REQUIRE(f.tasks[1].talk.size() == 2);
    CHECK(f.tasks[1].talk[0] == QuestionSaid{true, "That lamp is coming with me."});
    CHECK(f.tasks[1].talk[1] == QuestionSaid{false, f.said[0]});
  }
  SUBCASE("it doesn't come in time") {
    f.run(1'600);
    CHECK(f.cancels.size() == 1);
    CHECK(f.tasks.size() == 1);
    CHECK(f.chosen.empty());
  }
  SUBCASE("the rules stood in for it: their key is no answer of a model's") {
    f.picks("1", proto::DecidedBy::Rules);
    CHECK(f.chosen.empty());
    CHECK(f.tasks.size() == 1);
  }
}

TEST_CASE("the game's question: without a decisions model the dialogue's matches, and without any the box says how") {
  Ford f;
  f.decisions = false;
  f.box.known(ford());
  f.step();
  f.types("That lamp is coming with me.");
  REQUIRE(f.asked() != nullptr);
  CHECK(f.asked()->slot == proto::kDialogue);
  f.picks("2");
  CHECK(f.chosen == std::vector<ChosenAnswer>{{7, 1, 2, 2}});

  Ford g;
  g.calls = false;
  g.box.known(ford());
  g.step();
  g.types("That lamp is coming with me.");
  CHECK(g.requests.empty());
  CHECK(g.model.chat.returned == 1);
  CHECK_FALSE(g.model.chat.returned_note.empty());
  g.types("the second one");
  CHECK(g.chosen == std::vector<ChosenAnswer>{{7, 1, 2, 2}});
}

TEST_CASE("the game's question: after a silence the person says once that there is a choice; typing holds the time") {
  Ford f;
  f.box.known(ford());
  f.run(kSilence - 500);
  CHECK(f.tasks.empty());
  f.does(proto::UiEvent{proto::UiEvent::Typing{}});
  f.run(kSilence - 500);
  CHECK(f.tasks.empty());
  f.run(700);
  REQUIRE(f.tasks.size() == 1);
  CHECK(f.tasks[0].said.empty());
  CHECK(std::get<proto::ChatRequest>(f.requests.back().body).purpose == proto::Purpose::OwnInitiative);
  f.answers(kReminder);
  f.run(15'000);
  CHECK(f.said == std::vector<std::string>{kReminder});
  CHECK(f.count(QuestionNote::What::Told) == 1);
  CHECK(f.model.chat.view == proto::BoxView::Open);
  CHECK(f.model.chat.history.back().text == kReminder);
  f.run(3 * kSilence);
  CHECK(f.tasks.size() == 1);
  // Another question has a silence of its own, in the same box.
  f.box.known(list());
  f.step();
  CHECK(f.opened == 1);
  CHECK(f.model.chat.offers == std::vector<std::string>{"See the lamps", "Ask after the ford", "Leave"});
  CHECK(f.model.chat.history.empty());
  f.run(kSilence + 200);
  REQUIRE(f.tasks.size() == 2);
  CHECK(f.tasks[1].list);
  f.ends(proto::ErrorClass::FirstTokenTimeout);  // their line didn't come: silence, and no word of ours in its place
  f.run(3 * kSilence);
  CHECK(f.said.size() == 1);
  CHECK(f.count(QuestionNote::What::Failed) == 1);
  CHECK(f.model.chat.returned == 0);
}

// The owner, 2027-01-02: "going back to choices menu does not mean the user wants chatbox open as well."
TEST_CASE("the game's question: over somebody's list no box opens by itself, however often it comes up") {
  Ford f;
  for (std::uint32_t id = 9; id < 12; ++id) {
    f.box.known(list(id));
    f.run(3 * kSilence);
    CHECK(f.opened == 0);
    CHECK(f.model.chat.view == proto::BoxView::Closed);
    CHECK(f.tasks.empty());  // and nobody says that there is a choice to make
    REQUIRE(f.model.hint);
    CHECK(f.model.hint->verb == proto::HintVerb::Answer);
    CHECK(f.model.hint->target == kFerryman);
  }
  f.does(proto::UiEvent{proto::UiEvent::OpenChat{{}}});
  CHECK(f.opened == 1);
  CHECK(f.model.chat.view == proto::BoxView::Open);
  CHECK_FALSE(f.model.chat.unseen);
  CHECK(f.model.chat.offers.size() == 3);
  f.types("leave");
  REQUIRE(f.chosen.size() == 1);
  CHECK(f.chosen[0].number == 9);
  f.box.chosen(11, ChoiceEnd::Done);
  f.step();
  f.box.known(list(12));  // the same list, back from a page of the game's
  f.run(kSilence + 200);
  CHECK(f.opened == 1);
  CHECK(f.model.chat.view == proto::BoxView::Closed);
  f.box.known(ford(13));  // a question is another thing: there the player is to see that there is a choice
  f.step();
  CHECK(f.opened == 2);
  CHECK(f.model.chat.view == proto::BoxView::Open);
}

TEST_CASE("the game's question: an entry wished for before is chosen with the keys held and nothing to be seen") {
  Ford f;
  f.wanted = 6;
  SUBCASE("it is there") {
    f.box.known(list());
    f.step();
    CHECK(f.model.chat.view == proto::BoxView::Open);
    CHECK(f.model.chat.unseen);
    CHECK(f.model.chat.question);
    REQUIRE(f.chosen.size() == 1);
    CHECK(f.chosen[0].index == 1);
    f.wanted.reset();
    SUBCASE("and comes about") {
      f.box.chosen(9, ChoiceEnd::Done);
      f.step();
      CHECK_FALSE(f.model.hint);
    }
    SUBCASE("and doesn't") {
      f.box.chosen(9, ChoiceEnd::ByHand);
      f.step();
      CHECK(f.notices == std::vector<std::string>{"Choose \"Ask after the ford\" in the game's own window."});
      CHECK(f.model.hint);
    }
  }
  SUBCASE("it isn't") {
    f.wanted = 5;
    f.box.known(list());
    f.step();
    CHECK(f.last.wanted == false);
    f.wanted.reset();
    CHECK(f.chosen.empty());
  }
  SUBCASE("it isn't certain yet, and the player would rather not wait") {
    GameQuestion q = list();
    q.whole = false;
    f.box.known(q);
    f.step();
    CHECK(f.model.chat.unseen);
    SUBCASE("Escape") { f.closes(proto::CloseReason::Escape); }
    SUBCASE("the talk key") {
      f.does(proto::UiEvent{proto::UiEvent::OpenChat{{}}});
      CHECK(f.model.chat.view == proto::BoxView::Open);
      CHECK_FALSE(f.model.chat.unseen);
      f.run(QuestionBox::kWholeMs + 100);
    }
    CHECK(f.chosen.empty());
  }
  f.run(1'000);
  CHECK(f.opened == 1);
  CHECK(f.model.chat.view == proto::BoxView::Closed);
}

TEST_CASE("the game's question: with the answers not known no box opens, and the person still says that they wait") {
  Ford f;
  GameQuestion q = ford();
  q.answers.clear();
  q.whole = false;
  f.box.known(q);
  f.run(400);
  CHECK(f.model.chat.view == proto::BoxView::Closed);
  CHECK_FALSE(f.box.takes(proto::UiEvent{proto::UiEvent::OpenChat{{}}}, f.now));
  SUBCASE("they are known a moment later") {
    f.box.known(ford());
    f.step();
    CHECK(f.model.chat.view == proto::BoxView::Open);
    CHECK(f.model.chat.history.size() == 1);
  }
  SUBCASE("they never are") {
    f.run(kSilence);
    REQUIRE(f.tasks.size() == 1);
    CHECK(f.tasks[0].answers.empty());
    f.answers(kReminder);
    f.run(15'000);
    CHECK(f.said == std::vector<std::string>{kReminder});
  }
  SUBCASE("a word is missing: none is shown") {
    q.answers = {{1, "Carry the lamp", TalkRow::Leads::Unknown, true}, {3, "", TalkRow::Leads::Unknown, false}};
    f.box.known(q);
    f.run(400);
    CHECK(f.model.chat.view == proto::BoxView::Closed);
  }
}

TEST_CASE("the game's question: what can't be chosen for the player is named to them, in the game's own window") {
  Ford f;
  SUBCASE("not every line of the window is known") {
    GameQuestion q = ford();
    q.whole = false;
    f.box.known(q);
    f.step();
    f.types("yes");
    CHECK(f.chosen.empty());
  }
  SUBCASE("the choice didn't come about") {
    f.box.known(ford());
    f.step();
    f.types("yes");
    f.box.chosen(7, ChoiceEnd::ByHand);
    f.step();
    CHECK(f.chosen.size() == 1);
  }
  SUBCASE("nobody told how it ended") {
    f.box.known(ford());
    f.step();
    f.types("yes");
    f.run(QuestionBox::kChooseMs + 100);
    CHECK(f.chosen.size() == 1);
  }
  CHECK(f.notices == std::vector<std::string>{"Choose \"Carry the lamp\" in the game's own window."});
  CHECK(f.count(QuestionNote::What::ByHand) == 1);
  CHECK(f.model.chat.view == proto::BoxView::Closed);  // the keys go to the game again
  f.run(2 * kSilence);
  CHECK(f.tasks.empty());
  // The talk key brings the box back, and the hint says so.
  REQUIRE(f.model.hint);
  CHECK(f.model.hint->verb == proto::HintVerb::Answer);
  CHECK(f.model.hint->target == kFerryman);
  f.does(proto::UiEvent{proto::UiEvent::OpenChat{{}}});
  CHECK(f.model.chat.view == proto::BoxView::Open);
}

TEST_CASE("the game's question: Escape leaves the window to the player; a box the surface shut comes back by itself") {
  Ford f;
  f.box.known(ford());
  f.step();
  f.closes(proto::CloseReason::Escape);
  CHECK(f.model.chat.view == proto::BoxView::Closed);
  f.run(3 * kSilence);
  CHECK(f.opened == 1);
  CHECK(f.tasks.empty());
  GameQuestion next = ford();
  next.id = 8;
  f.box.known(next);  // the next one opens again
  f.step();
  CHECK(f.opened == 2);
  f.closes(proto::CloseReason::Refused);
  CHECK(f.model.chat.view == proto::BoxView::Closed);
  f.run(QuestionBox::kAgainMs + 100);
  CHECK(f.opened == 3);
  CHECK(f.model.chat.view == proto::BoxView::Open);
}

TEST_CASE("the game's question: danger, another talk or somebody unknown puts all of it away") {
  Ford f;
  f.voice = "lamp";
  f.box.known(ford());
  f.run(kSilence + 200);
  REQUIRE(f.tasks.size() == 1);
  SUBCASE("while the line is asked for") {
    f.allowed = false;
    f.step();
    CHECK(f.cancels.size() == 1);
  }
  SUBCASE("while the line is up") {
    f.answers(kReminder);
    f.run(1'500);
    REQUIRE_FALSE(f.pages.empty());
    f.allowed = false;
    f.step();
    CHECK_FALSE(f.last.page);
    CHECK(f.heard.forgotten == 1);
  }
  CHECK(f.model.chat.view == proto::BoxView::Closed);
  CHECK_FALSE(f.model.hint);
  CHECK_FALSE(f.box.busy());
  f.allowed = true;
  f.step();
  CHECK(f.model.chat.view == proto::BoxView::Open);
  CHECK(f.count(QuestionNote::What::Opened) == 1);

  Ford g;
  GameQuestion q = ford();
  q.body = kStranger;
  g.box.known(q);
  g.run(2 * kSilence);
  CHECK(g.opened == 0);
  CHECK(g.requests.empty());
}

TEST_CASE("the game's question: gone by itself, its box goes in the same step, and the mouse with it") {
  for (const bool window : {true, false}) {
    Ford f;
    f.box.known(ford());
    f.step();
    REQUIRE(f.model.chat.view == proto::BoxView::Open);
    REQUIRE(f.model.chat.question);
    if (window) {
      f.box.known(std::nullopt);  // the game's own list went away
    } else {
      f.there = false;  // or whoever asked did
    }
    f.step();
    CHECK(f.model.chat.view == proto::BoxView::Closed);
    CHECK_FALSE(f.model.chat.question);
  }
}

TEST_CASE("the game's question: answers that change under a line on its way ask for it again") {
  Ford f;
  f.box.known(ford());
  f.step();
  f.types("That lamp is coming with me.");
  GameQuestion other = ford();
  other.answers.pop_back();
  other.answers.push_back({5, "Sell the lamp", TalkRow::Leads::Unknown, true});
  f.box.known(other);
  f.step();
  CHECK(f.cancels.size() == 1);
  CHECK(f.model.chat.returned == 1);
  CHECK(f.model.chat.offers == std::vector<std::string>{"Carry the lamp", "Sell the lamp"});
  f.picks("2");  // the call let go: its row is kept, and nothing is chosen by it
  CHECK(f.chosen.empty());
  CHECK(f.decided.size() == 1);
  // The same words with more known of them change nothing.
  f.types("That lamp is coming with me.");
  other.whole = false;
  f.box.known(other);
  f.step();
  CHECK(f.cancels.size() == 1);
  CHECK(f.model.chat.returned == 1);
}

TEST_CASE("the game's question: the reminder is heard as well, and a word of the player's breaks it off") {
  Ford f;
  f.voice = "lamp";
  f.box.known(ford());
  f.run(kSilence + 200);
  f.answers(kReminder);
  f.run(1'500);
  REQUIRE_FALSE(f.pages.empty());
  CHECK_FALSE(f.heard.played.empty());
  CHECK(f.model.chat.history.back().text == f.pages.front());
  f.types("Yes.");
  CHECK(f.chosen.size() == 1);
  CHECK_FALSE(f.last.page);
  CHECK(f.said == std::vector<std::string>{f.pages.front()});  // what was seen of it was said
  REQUIRE(f.model.chat.history.size() == 3);
  CHECK(f.model.chat.history[1].text == f.pages.front());
  CHECK(f.model.chat.history[2].text == "Yes.");
}
