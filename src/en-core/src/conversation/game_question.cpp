#include "en/core/game_question.hpp"

#include <algorithm>
#include <utility>

#include "en/core/answer_meant.hpp"

namespace en::core {
namespace {

constexpr std::string_view kInItsWords = "Answer with one of the lines above, in its words or by its number.";
constexpr std::string_view kChanged = "What there is to choose from has changed: say it again.";
constexpr std::size_t kMatchesKept = 16;

// A box of yes and no names its two answers by number alone (WHY§2133): the words are ours.
void name_answers(GameQuestion& q) {
  if (q.list) return;
  for (GameAnswer& a : q.answers) {
    if (a.words.empty()) a.words = a.number == 1 ? "Yes" : a.number == 2 ? "No" : "";
  }
}

std::vector<std::string> words_of(const GameQuestion& q) {
  std::vector<std::string> out;
  for (const GameAnswer& a : q.answers) out.push_back(a.words);
  return out;
}

std::string by_hand_notice(const std::string& words) { return "Choose \"" + words + "\" in the game's own window."; }

}  // namespace

std::string_view to_string(QuestionNote::What what) noexcept {
  switch (what) {
    case QuestionNote::What::Opened: return "opened";
    case QuestionNote::What::Said: return "said";
    case QuestionNote::What::Neither: return "neither";
    case QuestionNote::What::Told: return "told";
    case QuestionNote::What::Failed: return "failed";
    case QuestionNote::What::Asked: return "asked";
    case QuestionNote::What::Done: return "done";
    case QuestionNote::What::ByHand: return "by_hand";
    case QuestionNote::What::PutAway: return "put_away";
  }
  return "";
}

std::vector<std::string> QuestionBox::words() const {
  return q_ ? words_of(*q_) : std::vector<std::string>();
}

void QuestionBox::note(QuestionNote::What what, QuestionOut& out, std::uint32_t n, Mono ms, bool ok) const {
  out.notes.push_back(QuestionNote{what, q_ ? q_->id : 0, n, static_cast<std::uint64_t>(std::max<Mono>(ms, 0)), ok});
}

void QuestionBox::drop(bool line) {
  if (match_) cancel_.push_back(match_->request);
  if (asked_) cancel_.push_back(asked_->request);
  match_.reset();
  asked_.reset();
  if (line) line_.reset();  // its voice ends with it (VoiceBook)
}

void QuestionBox::known(std::optional<GameQuestion> q) {
  if (q) {
    name_answers(*q);
    // An answer without words can neither be shown nor said.
    if (std::ranges::any_of(q->answers, [](const GameAnswer& a) { return a.words.empty(); })) q->answers.clear();
  }
  if (q && q_ && q->id == q_->id && q->body == q_->body) {
    const bool changed = !q_->answers.empty() && words_of(*q) != words_of(*q_);
    const bool waits = match_ || choosing_;
    q_ = std::move(q);
    if (changed) {
      drop(true);
      choosing_.reset();
      if (waits) give_back(std::string(kChanged));
    }
    return;
  }
  drop(true);
  q_ = std::move(q);
  put_away_ = done_ = told_ = opened_ = false;
  unasked_ = q_ && q_->list && (!box_ || box_->unseen);
  fresh_ = q_.has_value();
  again_at_ = 0;
  history_.clear();
  talk_.clear();
  choosing_.reset();
  ended_.reset();
  if (box_) {
    box_->note.clear();
    box_->unseen = unasked_;
  }
}

void QuestionBox::chosen(std::uint32_t id, ChoiceEnd end) {
  if (q_ && q_->id == id && choosing_) ended_ = end;
}

void QuestionBox::clear() {
  known(std::nullopt);
  box_.reset();
  shut_.reset();
  live_ = false;
  who_.reset();
}

void QuestionBox::shut(Mono now) {
  if (!box_) return;
  box_.reset();
  shut_ = now;
}

bool QuestionBox::takes(const proto::UiEvent& e, Mono now) const {
  using U = proto::UiEvent;
  if (box_) {
    return std::holds_alternative<U::Submit>(e.event) || std::holds_alternative<U::Close>(e.event) ||
           std::holds_alternative<U::OpenChat>(e.event) || std::holds_alternative<U::Typing>(e.event);
  }
  if (std::holds_alternative<U::OpenChat>(e.event)) return live_ && !done_ && !q_->answers.empty();
  const auto* c = std::get_if<U::Close>(&e.event);
  return c != nullptr && c->reason == proto::CloseReason::Shut && shut_ && now - *shut_ <= kShutMs;
}

void QuestionBox::give_back(std::string text) {
  if (!box_) return;
  ++box_->returned;
  box_->note = std::move(text);
}

void QuestionBox::on_ui(const proto::UiEvent& e, const QuestionIn& in, QuestionOut& out) {
  using U = proto::UiEvent;
  if (const auto* s = std::get_if<U::Submit>(&e.event)) {
    if (!box_ || choosing_) return;
    if (std::string line = clean_line(s->text); !line.empty()) say(std::move(line), in, out);
  } else if (std::holds_alternative<U::Typing>(e.event)) {
    quiet_since_ = in.now;
  } else if (std::holds_alternative<U::OpenChat>(e.event)) {
    put_away_ = unasked_ = false;
    if (box_) box_->unseen = false;
    again_at_ = 0;
  } else if (const auto* c = std::get_if<U::Close>(&e.event)) {
    if (!box_) {
      shut_.reset();
      return;
    }
    box_.reset();
    if (choosing_) return;  // the choice is on its way; its end says what comes of it
    if (c->reason == proto::CloseReason::Escape || c->reason == proto::CloseReason::Fault) {
      put_away_ = true;
      drop(true);
      note(QuestionNote::What::PutAway, out);
    } else {
      again_at_ = in.now + kAgainMs;
    }
  }
}

// What was seen of the person's line is said: in the box, in the record and for their next one.
void QuestionBox::line_over(const QuestionIn& in, QuestionOut& out) {
  const std::string& said = line_->said();
  if (said.empty()) {
    note(QuestionNote::What::Failed, out, 0, in.now - line_asked_);
  } else {
    proto::HistoryLine h{proto::HistoryLine::Who::Npc, who_->name, said};
    h.to = proto::HistoryLine::Who::Tarnished;
    h.time = in.clock;
    history_.push_back(std::move(h));
    talk_.push_back(QuestionSaid{false, said});
    out.said.push_back(TakenSaid{line_->who().persona, line_->body(), said, in.now});
  }
  line_.reset();
  quiet_since_ = in.now;
}

void QuestionBox::say(std::string line, const QuestionIn& in, QuestionOut& out) {
  if (line_) line_over(in, out);
  drop(true);  // what was asked for before
  quiet_since_ = in.now;
  proto::HistoryLine h{proto::HistoryLine::Who::Tarnished, "", line};
  h.to = proto::HistoryLine::Who::Npc;
  h.listener = who_->name;
  h.time = in.clock;
  history_.push_back(std::move(h));
  const std::vector<std::string> answers = words();
  if (const auto at = answer_meant(line, answers, who_->name, q_->says)) {
    choose(*at, true, 0, in, out);
    return;
  }
  if (!in.calls || answers.size() > kAnswerOptionsMost) {
    neither(std::move(line), false, 0, in, out);
    return;
  }
  Match m;
  m.request = kQuestionRequests + next_++;
  m.at = in.now;
  proto::DecisionCall call = answer_call(q_->says, answers, line, in.decision_prompts);
  if (!in.decisions) call.slot = std::string(proto::kDialogue);
  m.bound = in.decisions && in.decisions_bound_ms > 0 ? in.decisions_bound_ms : kMatchMs;
  CallNote sent{CallNote::What::Decision, m.request, 0, 0, call.slot, {}, {}, {}, answers};
  if (!q_->says.empty()) sent.titles.push_back(q_->says);
  out.calls.push_back(std::move(sent));
  out.requests.push_back(proto::LlmRequest::decision(m.request, std::move(call)));
  m.line = std::move(line);
  matches_.push_back(m.request);
  if (matches_.size() > kMatchesKept) matches_.erase(matches_.begin());
  match_ = std::move(m);
}

void QuestionBox::neither(std::string line, bool by_model, Mono ms, const QuestionIn& in, QuestionOut& out) {
  note(QuestionNote::What::Neither, out, 0, ms, by_model);
  told_ = true;  // the choice is put again by this
  ask(std::move(line), in, out);
}

void QuestionBox::by_hand(std::uint32_t index, QuestionOut& out) {
  choosing_.reset();
  put_away_ = true;
  note(QuestionNote::What::ByHand, out, index + 1);
  if (q_ && index < q_->answers.size()) out.notice = by_hand_notice(q_->answers[index].words);
}

void QuestionBox::choose(std::size_t index, bool by_rule, Mono ms, const QuestionIn& in, QuestionOut& out) {
  const std::uint32_t at = static_cast<std::uint32_t>(index);
  note(QuestionNote::What::Said, out, at + 1, ms, by_rule);
  if (!q_->whole || !q_->answers[index].sure) {
    by_hand(at, out);
    shut(in.now);
    return;
  }
  choosing_ = Choosing{at, in.now};
  const auto lines = static_cast<std::uint32_t>(q_->answers.size());  // one that is whole has each line's answer
  out.choose = ChosenAnswer{q_->id, at, q_->answers[index].number, lines};
  note(QuestionNote::What::Asked, out, at + 1);
}

// The player wished for it before the list opened ("Buy" on a good of theirs, "Sell"): it is taken without a word. One
// that isn't certain yet waits a moment for it, and is then the player's to choose, as any other.
void QuestionBox::take_wanted(std::int64_t entry, const QuestionIn& in, QuestionOut& out) {
  const auto at = std::ranges::find(q_->answers, entry, &GameAnswer::number);
  if (at == q_->answers.end()) {
    out.wanted = false;
    if (box_->unseen) shut(in.now);
    return;
  }
  if (!(q_->whole && at->sure) && in.now - known_at_ < kWholeMs) return;
  out.wanted = true;
  choose(static_cast<std::size_t>(at - q_->answers.begin()), true, 0, in, out);
}

// The person's line: what they take up, or the silence. It is a reply's call when the player waits for it.
void QuestionBox::ask(std::string said, const QuestionIn& in, QuestionOut& out) {
  std::optional<RenderedPrompt> prompt;
  const std::vector<std::string> answers = words();
  const QuestionTask task = question_task(q_->list, q_->says, answers, said, talk_, who_->words);
  if (in.calls && in.parts != nullptr && in.prompt) prompt = in.prompt(who_->persona, q_->body, task);
  Asked a;
  a.said = std::move(said);
  a.at = in.now;
  if (!prompt) {
    answered(a, in, out);
    return;
  }
  a.request = kQuestionRequests + next_++;
  if (in.light != nullptr) a.light = light_for(*in.light, who_->who->id, prompt->messages);
  // The question and its answers are the game's, so no file of ours takes them (O285).
  std::vector<std::string> titles = std::move(prompt->titles);
  titles.insert(titles.end(), answers.begin(), answers.end());
  if (!task.asks.empty()) titles.push_back(task.asks);
  proto::ChatRequest chat = dialogue_request(std::move(*prompt));
  chat.purpose = a.said.empty() ? proto::Purpose::OwnInitiative : proto::Purpose::Reply;
  out.calls.push_back(
      CallNote{CallNote::What::Sent, a.request, 0, 0, chat.slot, who_->name, {}, {}, std::move(titles)});
  out.requests.push_back(proto::LlmRequest::chat(a.request, std::move(chat)));
  asked_ = std::move(a);
}

// Their answer as it may be said, or none: then the box says how to answer, if the player said something.
void QuestionBox::answered(const Asked& a, const QuestionIn& in, QuestionOut& out) {
  std::vector<Page> pages;
  if (in.parts != nullptr && !a.raw.empty()) {
    const OwnRead read =
        read_own(a.raw, *in.parts, *who_->who, who_->stage, who_->name, in.safety, a.light, /*promises=*/true);
    if (read.light) {
      const proto::LightEnd end = read.kept.empty() ? proto::LightEnd::Dropped : proto::LightEnd::Cut;
      out.calls.push_back(CallNote{CallNote::What::Light, a.request, 0, 0, proto::to_string(end), {}, *read.light});
    }
    std::string text;
    for (const Sentence& s : read.kept) text += (text.empty() ? "" : " ") + s.text;
    pages = spoken_pages(text, *who_, *in.parts, in.now);
  }
  if (!a.said.empty()) talk_.push_back(QuestionSaid{true, a.said});
  quiet_since_ = in.now;
  if (pages.empty()) {
    note(QuestionNote::What::Failed, out, 0, in.now - a.at);
    if (!a.said.empty()) give_back(std::string(kInItsWords));
    return;
  }
  line_asked_ = a.at;
  line_.emplace(*who_, q_->body, kQuestionViewIds + ++views_, std::move(pages), *in.parts, &voices_);
}

void QuestionBox::hear(const QuestionIn& in, QuestionOut& out) {
  if (in.llm != nullptr && in.llm->kind == proto::EventKind::Ended && in.llm->pick) {
    if (const auto at = std::find(matches_.begin(), matches_.end(), in.llm->id); at != matches_.end()) {
      matches_.erase(at);
      out.decided.push_back(*in.llm->pick);  // its row, whenever it ends
    }
  }
  if (match_) {
    const bool ended = in.llm != nullptr && in.llm->id == match_->request && in.llm->kind == proto::EventKind::Ended;
    if (ended || in.now - match_->at >= match_->bound) {
      const Match m = *std::exchange(match_, std::nullopt);
      if (!ended) out.cancels.push_back(m.request);
      const bool by_model = ended && in.llm->pick && in.llm->pick->by == proto::DecidedBy::Model;
      const auto at = by_model ? answer_of(in.llm->pick->key, q_->answers.size()) : std::nullopt;
      if (at) {
        choose(*at, false, in.now - m.at, in, out);
      } else {
        neither(m.line, by_model, in.now - m.at, in, out);
      }
    }
  }
  if (!asked_) return;
  bool over = in.now - asked_->at >= kOwnCallMs;
  if (over) {
    out.cancels.push_back(asked_->request);
    asked_->raw.clear();
  } else if (in.llm != nullptr && in.llm->id == asked_->request) {
    switch (in.llm->kind) {
      case proto::EventKind::Delta: asked_->raw += in.llm->text; break;
      case proto::EventKind::Reset: asked_->raw.clear(); break;
      case proto::EventKind::Ended:
        over = true;
        if (in.llm->error() != proto::ErrorClass::None) asked_->raw.clear();
        break;
      default: break;
    }
  }
  if (over) answered(*std::exchange(asked_, std::nullopt), in, out);
}

QuestionOut QuestionBox::step(const QuestionIn& in) {
  QuestionOut out;
  out.cancels = std::exchange(cancel_, {});
  if (shut_ && in.now - *shut_ > kShutMs) shut_.reset();
  who_ = q_ && in.person ? in.person(q_->body) : std::nullopt;
  live_ = in.allowed && who_.has_value();
  if (!live_) {
    drop(true);
    choosing_.reset();
    ended_.reset();
    shut(in.now);
    out.cancels.insert(out.cancels.end(), cancel_.begin(), cancel_.end());
    cancel_.clear();
    std::vector<Voiced*> none;
    voices_.orders(none, out.voice);
    return out;
  }
  if (std::exchange(fresh_, false)) quiet_since_ = in.now;
  hear(in, out);
  if (in.ui != nullptr) on_ui(*in.ui, in, out);
  if (choosing_ && (ended_ || in.now - choosing_->at >= kChooseMs)) {
    const Choosing c = *choosing_;
    if (std::exchange(ended_, std::nullopt) == ChoiceEnd::Done) {
      choosing_.reset();
      done_ = put_away_ = true;
      note(QuestionNote::What::Done, out, c.index + 1, in.now - c.at, true);
    } else {
      by_hand(c.index, out);
    }
    shut(in.now);
  }
  if (!box_ && !put_away_ && (!unasked_ || in.wanted) && !choosing_ && !q_->answers.empty() && in.now >= again_at_) {
    box_ = Box{kQuestionBoxes + boxes_++, 0, {}, unasked_};
    shut_.reset();
    out.opened = true;
  }
  if (box_ && !q_->answers.empty() && !std::exchange(opened_, true)) {
    note(QuestionNote::What::Opened, out, static_cast<std::uint32_t>(q_->answers.size()), 0, q_->whole);
    known_at_ = in.now;
    if (!q_->says.empty()) {
      proto::HistoryLine asks{proto::HistoryLine::Who::Npc, who_->name, q_->says};
      asks.to = proto::HistoryLine::Who::Tarnished;
      asks.time = in.clock;
      history_.push_back(std::move(asks));
    }
  }
  if (in.wanted && box_ && q_->list && opened_ && !choosing_) take_wanted(*in.wanted, in, out);
  if (line_) {
    const bool was = !line_->said().empty();
    out.page = line_->step(in.now, in.page_free, in.page_ui, in.voice);
    if (!was && !line_->said().empty()) note(QuestionNote::What::Told, out, 0, in.now - line_asked_, true);
    if (line_->state() != SpokenLine::State::Up) line_over(in, out);
  }
  if (put_away_ || unasked_ || match_ || asked_ || line_ || choosing_ || !in.page_free) {
    quiet_since_ = in.now;
  } else if (!told_ && in.calls && in.now - quiet_since_ >= kSilenceMs) {
    told_ = true;
    ask({}, in, out);
  }
  std::vector<Voiced*> speaking;
  if (line_ && line_->voiced() != nullptr) speaking.push_back(line_->voiced());
  voices_.orders(speaking, out.voice);
  out.cancels.insert(out.cancels.end(), cancel_.begin(), cancel_.end());
  cancel_.clear();
  return out;
}

void QuestionBox::show(proto::UiModel& ui) const {
  if (!live_ || !who_) return;
  if (!box_) {
    if ((put_away_ || (unasked_ && !q_->answers.empty())) && !done_ && ui.chat.view == proto::BoxView::Closed) {
      ui.hint = proto::TalkHint{proto::HintVerb::Answer, who_->name, q_->body};
    }
    return;
  }
  proto::ChatBox b;
  b.view = proto::BoxView::Open;
  b.conv = box_->id;
  b.question = true;
  b.unseen = box_->unseen;
  b.state = match_ || asked_ || choosing_ ? proto::ConvState::Awaiting : proto::ConvState::Open;
  b.partner = who_->name;
  b.heard_by = {who_->name};
  b.heard_keys = {who_->who->id};
  if (!choosing_) b.offers = words();
  b.history = history_;
  if (line_ && !line_->said().empty()) {  // what is on the screen now stands in the box too
    proto::HistoryLine h{proto::HistoryLine::Who::Npc, who_->name, line_->said()};
    h.to = proto::HistoryLine::Who::Tarnished;
    b.history.push_back(std::move(h));
  }
  b.returned = box_->returned;
  b.returned_note = box_->note;
  ui.chat = std::move(b);
  ui.hint.reset();
}

}  // namespace en::core
