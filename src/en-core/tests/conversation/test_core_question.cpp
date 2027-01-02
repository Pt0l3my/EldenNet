// A question of the game's answered by what the Tarnished says, through the whole core (O286; proposal 0024 §9;
// game_question.hpp): whose list and window the reader is asked for while a talk of the game's runs, the box over it,
// the prompt that the person answers from, the choice that goes out, and that none of it happens with the switch off.
// The shipped test persona; every line is invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../snapshots.hpp"
#include "../test_files.hpp"
#include "en/core/calls.hpp"
#include "en/core/core.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr proto::ChrHandle kKeeper{0x500};
const std::string kAsk = "Will you carry the lamp over the ford?";
const std::string kReminder = "It is yours to choose. Carry the lamp across, or let it stand here with me.";

struct Road {
  Core core;
  Mono t = 0;
  CallRecord calls;
  Outputs last;
  std::vector<proto::LlmRequest> requests;  // the question's alone
  std::vector<ChosenAnswer> chosen;
  std::vector<QuestionNote> notes;
  std::vector<std::string> pages, said;
  bool offer = false, window = false, fight = false;
  std::uint32_t line = 0;

  explicit Road(bool on = true, bool offers = true) {
    REQUIRE(core.load_content(content_with_overrides(), Realm::Eval).empty());
    Behaviour b;
    b.features.game_answers = on;
    b.features.offers = offers;
    core.set_behaviour(b);
    (void)feed(in(data_ready()));
    (void)feed(CoreInput{proto::NetHealth{true}});
    (void)feed(in(playthrough_ready()));
    look(6'000);  // past the gate's hold
  }
  const Outputs& feed(CoreInput input) {
    last = core.step(std::move(input), t);
    for (const auto& r : last.requests) {
      if (r.id >= kQuestionRequests && r.id < kQuestionRequests + (proto::RequestId{1} << 45)) requests.push_back(r);
    }
    for (const CallNote& n : last.calls) calls.note(n, static_cast<std::uint64_t>(t));
    if (last.choose) chosen.push_back(*last.choose);
    notes.insert(notes.end(), last.question.begin(), last.question.end());
    for (const augur::Event& e : last.events) {
      const auto* s = std::get_if<augur::NpcSaid>(&e.kind);
      if (s != nullptr && s->text && s->motive == augur::Motive::StageTalk) said.push_back(*s->text);
    }
    return last;
  }
  void look(Mono ms) {
    for (const Mono until = t + ms; t < until;) {
      t += 100;
      proto::WorldSnapshot s = test::world(t);
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      s.ui.hud = proto::HudState::Default;
      s.ui.subtitles_on = true;
      proto::Chr c;
      c.handle = kKeeper;
      c.param = 81100;
      c.dist_m = 2.0f;
      c.bearing_deg = 3.0f;
      c.hp = proto::Meter{100, 100};
      (void)s.chars.try_push_back(c);
      if (offer) {
        s.ui.offer_at_hand = kKeeper;
        s.ui.offer_shown = true;
        s.ui.offer_kind = 1;
      }
      if (line != 0) {
        s.ui.talk_speaker = kKeeper;
        s.ui.talk_line = line;
      }
      s.ui.talk_window = window;
      (void)feed(in(s));
      if (last.ui.page && (pages.empty() || pages.back() != last.ui.page->text)) {
        pages.push_back(last.ui.page->text);
        const Outputs o = last;
        (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{o.ui.page->id, static_cast<std::uint64_t>(t)}}});
      }
    }
  }
  // The game's own talk with the keeper, up to where its window waits.
  void asked(GameQuestion q) {
    offer = true;
    look(1'000);
    offer = false;
    line = 41;
    look(2'000);
    line = 0;
    window = true;
    look(200);
    (void)feed(CoreInput{CoreInput::Question{std::move(q)}});
    look(200);
  }
  void types(const std::string& text) {
    (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{text, {}, {}}}});
  }
  void answer(const std::string& text) {
    proto::LlmEvent d;
    d.id = requests.back().id;
    d.text = text;
    (void)feed(CoreInput{d});
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = requests.back().id;
    e.chat = proto::ChatResult{};
    (void)feed(CoreInput{e});
  }
};

GameQuestion ford() {
  GameQuestion q;
  q.body = kKeeper;
  q.id = 3;
  q.says = kAsk;
  q.answers = {{1, "Carry the lamp", TalkRow::Leads::Unknown, true},
               {2, "Leave it where it stands", TalkRow::Leads::Unknown, true}};
  q.whole = true;
  return q;
}

}  // namespace

TEST_CASE("the game's question through the core: the box, a plain word, the choice, and the talk that goes on") {
  Road r;
  r.asked(ford());
  // The reader is told whose window it is, though no hint and no talk of ours is there.
  REQUIRE(r.last.rows_want);
  CHECK(*r.last.rows_want == kKeeper);
  CHECK(r.last.ui.chat.view == proto::BoxView::Open);
  CHECK(r.last.ui.chat.offers == std::vector<std::string>{"Carry the lamp", "Leave it where it stands"});
  REQUIRE(r.last.ui.chat.history.size() == 1);
  CHECK(r.last.ui.chat.history[0].text == kAsk);
  CHECK_FALSE(r.last.ui.hint);
  r.types("Carry the lamp");
  CHECK(r.chosen == std::vector<ChosenAnswer>{{3, 0, 1, 2}});
  CHECK(r.requests.empty());
  (void)r.feed(CoreInput{CoreInput::Chosen{3, ChoiceEnd::Done}});
  r.window = false;
  (void)r.feed(CoreInput{CoreInput::Question{}});
  r.line = 42;
  r.look(1'000);
  CHECK(r.last.ui.chat.view == proto::BoxView::Closed);
  CHECK(r.last.rows_want == kKeeper);
  CHECK(r.notes.back().what == QuestionNote::What::Done);
  r.line = 0;
  r.look(3'000);
  CHECK_FALSE(r.last.rows_want);
  CHECK(r.chosen.size() == 1);
}

TEST_CASE("the game's question through the core: the reminder's prompt, its words, and what no file may keep") {
  Road r;
  r.asked(ford());
  r.look(QuestionBox::kSilenceMs);
  REQUIRE(r.requests.size() == 1);
  const auto& chat = std::get<proto::ChatRequest>(r.requests[0].body);
  const std::string task = chat.messages.back().joined();
  CHECK(task.find("You have put this to the Tarnished: \"" + kAsk + "\"") != std::string::npos);
  CHECK(task.find("\"Carry the lamp\", \"Leave it where it stands\"") != std::string::npos);
  CHECK(task.find("They have not answered yet") != std::string::npos);
  const auto titles = r.calls.game_titles(r.requests[0].id);
  CHECK(std::vector<std::string>(titles.begin(), titles.end()) ==
        std::vector<std::string>{"Carry the lamp", "Leave it where it stands", kAsk});
  r.answer(kReminder);
  r.look(12'000);
  REQUIRE_FALSE(r.pages.empty());
  CHECK(r.said == std::vector<std::string>{kReminder});  // as anything they say: heard, and remembered
  CHECK(r.last.ui.chat.view == proto::BoxView::Open);
  // Asked something else: the question comes back, with what was said between the two before it.
  r.types("How deep is the ford?");
  REQUIRE(r.requests.size() == 2);
  const auto& call = std::get<proto::DecisionCall>(r.requests[1].body);
  CHECK(call.slot == proto::kDialogue);  // no model for decisions here
  CHECK(r.calls.game_titles(r.requests[1].id).size() == 3);
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = r.requests[1].id;
  e.pick = proto::DecisionPick{};
  e.pick->key = "none";
  e.pick->by = proto::DecidedBy::Model;
  (void)r.feed(CoreInput{e});
  REQUIRE(r.requests.size() == 3);
  const auto& again = std::get<proto::ChatRequest>(r.requests[2].body);
  CHECK(again.messages.back().joined().find("They have just said: \"How deep is the ford?\"") != std::string::npos);
  CHECK(std::ranges::any_of(again.messages, [](const proto::Message& m) {
    return m.role == proto::Role::Assistant && m.joined().find("let it stand here with me") != std::string::npos;
  }));
}

TEST_CASE("the game's question through the core: with the switch off nothing is asked, opened or said") {
  Road r(false, false);
  r.asked(ford());
  r.look(3 * QuestionBox::kSilenceMs);
  CHECK(r.last.ui.chat.view == proto::BoxView::Closed);
  CHECK_FALSE(r.last.rows_want);
  CHECK(r.requests.empty());
  CHECK(r.notes.empty());
  // With the list's own switch alone the reader still learns whose talk it is.
  Road l(false, true);
  l.asked(ford());
  CHECK(l.last.rows_want == kKeeper);
  CHECK(l.last.ui.chat.view == proto::BoxView::Closed);
}

TEST_CASE("the game's question through the core: Escape gives the window back, and the talk key takes it up again") {
  Road r;
  r.asked(ford());
  (void)r.feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", {}}}});
  r.look(300);
  CHECK(r.last.ui.chat.view == proto::BoxView::Closed);
  REQUIRE(r.last.ui.hint);
  CHECK(r.last.ui.hint->verb == proto::HintVerb::Answer);
  r.look(2 * QuestionBox::kSilenceMs);
  CHECK(r.requests.empty());
  (void)r.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{{}}}});
  CHECK(r.last.ui.chat.view == proto::BoxView::Open);
}
