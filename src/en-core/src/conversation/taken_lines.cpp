#include "en/core/taken_lines.hpp"

#include <algorithm>
#include <type_traits>
#include <utility>

namespace en::core {
namespace {

constexpr Mono kPageTurnMs = 100;  // from one page's end to the next one's first frame, at most

std::size_t place(const std::vector<GameLine>& lines, std::uint32_t id) {
  const auto at = std::find_if(lines.begin(), lines.end(), [&](const GameLine& l) { return l.id == id; });
  return static_cast<std::size_t>(at - lines.begin());
}

std::uint32_t words_in(std::string_view text) {
  std::uint32_t n = 0;
  bool in = false;
  for (const char c : text) {
    if (c != ' ' && !in) ++n;
    in = c != ' ';
  }
  return n;
}

std::vector<Sentence> sentences_of(std::string_view text, const TakenPerson& p, const SpeechParts& parts) {
  const OwnReading read = own_reading(*p.who, p.stage, p.name);
  auto stream = parts.sanitizer.open(SanitizeContext{read.self});
  std::vector<Sentence> out;
  stream->feed(text, out);
  stream->finish(out);
  return out;
}

// A version's pages, every sentence of it. Its prompt held it to its length, so only what a page can be binds it.
std::vector<Page> pages_of(std::string_view text, const TakenPerson& p, const SpeechParts& parts, Mono now) {
  auto pager = parts.pager.open(PageContext{0xFFFF, 0xFF});
  for (Sentence& x : sentences_of(text, p, parts)) {
    if (pager->push(std::move(x)) != Take::Kept) break;
  }
  pager->end();
  std::vector<Page> out;
  for (Sealing x = pager->next(now); x.kind == Sealing::Kind::Page; x = pager->next(now)) {
    if (!x.page.text.empty()) out.push_back(std::move(x.page));
  }
  return out;
}

std::string joined(const std::vector<Page>& pages) {
  std::string out;
  for (const Page& p : pages) {
    if (!out.empty()) out += ' ';
    out += p.text;
  }
  return out;
}

}  // namespace

std::string_view to_string(TakenNote::What what) noexcept {
  switch (what) {
    case TakenNote::What::Known: return "known";
    case TakenNote::What::Asked: return "asked";
    case TakenNote::What::Answered: return "answered";
    case TakenNote::What::Met: return "met";
    case TakenNote::What::Chosen: return "chosen";
    case TakenNote::What::Begun: return "begun";
    case TakenNote::What::Ended: return "ended";
    case TakenNote::What::Undrawn: return "undrawn";
  }
  return "";
}

Voiced::Share TakenLines::Saying::share(std::size_t page) const {
  Voiced::Share s;
  for (std::size_t i = 0; i < page; ++i) s.from += solid(pages[i].text);
  s.to = s.from + solid(pages[page].text);
  return s;
}

Mono TakenLines::Saying::left(Mono now) const {
  Mono all = 0;
  for (std::size_t i = at; i < (ends ? at + 1 : pages.size()); ++i) {
    const Mono reading = pages[i].hold_ms;
    Mono takes = voiced ? voiced->takes(share(i), reading) : reading;
    if (i == at && shown && now > *shown) takes -= std::min(takes, now - *shown);
    all += takes + kPageTurnMs;
  }
  return all;
}

void TakenLines::known(TalkKnown k) {
  fresh_ = fresh_ || !known_ || known_->body != k.body || known_->talk != k.talk || known_->ahead != k.ahead;
  known_ = std::move(k);
}

void TakenLines::clear() {
  for (const Asked& a : asked_) cancel_.push_back(a.request);
  asked_.clear();
  saying_.reset();
  next_up_.reset();
  watch_.clear();
  now_ = {};
  talk_ = {};
  pace_.clear();
  held_.clear();
  known_.reset();
  chosen_.clear();
  line_ = 0;
  at_end_ = lost_ = covers_ = fresh_ = false;
}

TakenOut TakenLines::step(const TakenIn& in) {
  TakenOut out;
  out.cancels = std::move(cancel_);
  cancel_.clear();
  hear(in, out);
  TalkSeen seen;
  look(in, seen, out);
  const TalkAhead* ahead = nullptr;
  if (known_ && now_.with.raw != 0 && known_->body == now_.with && known_->talk == now_.talks) ahead = &known_->ahead;
  if (lost_) ahead = nullptr;
  if (fresh_ && known_) {
    out.notes.push_back(TakenNote{TakenNote::What::Known, static_cast<std::uint32_t>(known_->ahead.lines.size()),
                                  static_cast<std::uint32_t>(known_->ahead.answers.size()), 0, ahead != nullptr});
  }
  fresh_ = false;
  for (const TakenAct& a : talk_.step(seen, ahead, in.told)) act(a, in, out);
  speak(in, out);
  make_ahead(in);
  if (seen.allowed && now_.with.raw != 0 && !lost_) out.want = TalkWant{now_.with, now_.talks, chosen_};
  hide(in, out);
  std::vector<Voiced*> voices;
  for (std::optional<Saying>* x : {&saying_, &next_up_}) {
    if (!*x || !(*x)->voiced) continue;
    if (in.voice != nullptr) (*x)->voiced->told(in.voice->lines);
    voices.push_back((*x)->voiced.get());
  }
  voices_.orders(voices, out.voice);
  return out;
}

// What the game shows of the talk, and which choice was made.
void TakenLines::look(const TakenIn& in, TalkSeen& seen, TakenOut& out) {
  seen.now_ms = in.now;
  const bool over = in.way == TakenWay::Over;
  seen.allowed = in.allowed && in.way != TakenWay::Off && in.snapshot != nullptr &&
                 (!over || (in.hush != nullptr && !in.hush->lengths_ms.empty()));
  seen.hides = in.way != TakenWay::After;
  const TalkWatch::Now was = now_;
  if (seen.allowed) {
    now_ = watch_.look(*in.snapshot, in.now, [&](proto::ChrHandle h) { return in.person && in.person(h).has_value(); });
  } else {
    if (now_.with.raw != 0) watch_.clear();
    now_ = TalkWatch::Now{{}, false, 0, now_.talks};
  }
  if (now_.with != was.with || now_.talks != was.talks) {
    chosen_.clear();
    pace_.clear();
    line_ = 0;
    at_end_ = lost_ = false;
  }
  if (now_.talking != was.talking) {
    out.notes.push_back(TakenNote{now_.talking ? TakenNote::What::Begun : TakenNote::What::Ended});
  }
  if (now_.talking && now_.line != 0 && now_.line != line_) choices(now_.line, out);
  if (now_.talking) line_ = now_.line;
  seen.person = now_.with.raw;
  seen.close_by = now_.with.raw != 0;
  seen.talking = now_.talking;
  seen.line = now_.line;
  seen.choices = static_cast<std::uint32_t>(chosen_.size()) + (lost_ ? 1 : 0);
  if (!chosen_.empty() && !lost_) seen.chosen = chosen_.back();
  if (over) {
    seen.held = held_;
    seen.key = pace_.look(now_.talking ? now_.line : 0, in.now);
  }
}

// The game's lines that go, each with its silence, so long that together they last as ours does. What is held in truth
// is taken over at the end of the look: a line that begins at the next one was read after this.
void TakenLines::hide(const TakenIn& in, TakenOut& out) {
  covers_ = false;
  if (in.way != TakenWay::Over || in.hush == nullptr) {
    held_.clear();
    return;
  }
  std::vector<TakenPace::Passage> passages;
  for (const TakenTalk::Covered& c : talk_.covered()) {
    Mono ours = 0;
    for (const std::optional<Saying>* s : {&saying_, &next_up_}) {
      if (*s && (*s)->ref == c.ref) ours = (*s)->left(in.now);
    }
    passages.push_back({c.lines, ours});
  }
  out.hide = pace_.plan(passages, in.hush->lengths_ms, in.now);
  covers_ = now_.talking && !out.hide.empty();
  held_ = in.hush->held;
}

// The game says another line. Behind the talk's last known one it is one behind an answer, and so tells which was
// chosen; two answers that begin alike and go on differently don't.
void TakenLines::choices(std::uint32_t line, TakenOut& out) {
  if (!known_ || known_->talk != now_.talks || known_->body != now_.with) return;
  if (known_->ahead.choices != chosen_.size()) return;
  const TalkAhead& a = known_->ahead;
  const bool on_road = place(a.lines, line) < a.lines.size();
  if (!a.answers.empty() && (at_end_ || a.lines.empty() || !on_road)) {
    const TalkAhead::Answer* found = nullptr;
    bool one = true;
    for (const TalkAhead::Answer& x : a.answers) {
      if (x.lines.empty() || x.lines.front().id != line) continue;
      one = one && (found == nullptr || found->lines == x.lines);
      if (found == nullptr) found = &x;
    }
    if (found != nullptr) {
      out.notes.push_back(TakenNote{TakenNote::What::Chosen, 0, 0, 0, one});
      lost_ = !one;
      if (one) chosen_.push_back(found->answer);
      at_end_ = false;
      return;
    }
  }
  at_end_ = !a.lines.empty() && a.lines.back().id == line;
}

// The model's answers, and the time they have.
void TakenLines::hear(const TakenIn& in, TakenOut& out) {
  const auto done = [&](const Asked& a, std::string text) {
    const auto ms = in.now - a.at;
    out.notes.push_back(TakenNote{TakenNote::What::Answered, static_cast<std::uint32_t>(a.matter.lines.size()),
                                  words_in(text), ms, !text.empty()});
    talk_.answer(a.ref, std::move(text), in.now);
  };
  if (in.llm != nullptr) {
    const auto at = std::find_if(asked_.begin(), asked_.end(), [&](const Asked& a) { return a.request == in.llm->id; });
    if (at != asked_.end()) {
      switch (in.llm->kind) {
        case proto::EventKind::Delta: at->raw += in.llm->text; break;
        case proto::EventKind::Reset: at->raw.clear(); break;
        case proto::EventKind::Ended: {
          const Asked a = std::move(*at);
          asked_.erase(at);
          done(a, in.llm->error() == proto::ErrorClass::None ? version(a, in, out) : std::string());
          break;
        }
        default: break;
      }
    }
  }
  for (auto it = asked_.begin(); it != asked_.end();) {
    if (in.now - it->at < kOwnCallMs) {
      ++it;
      continue;
    }
    const Asked a = std::move(*it);
    it = asked_.erase(it);
    out.cancels.push_back(a.request);
    done(a, {});
  }
}

// The answer as it may be said; empty where the lint refuses it or something of the passage isn't in it.
std::string TakenLines::version(const Asked& a, const TakenIn& in, TakenOut& out) const {
  if (in.parts == nullptr) return {};
  const OwnRead read =
      read_own(a.raw, *in.parts, *a.who.who, a.who.stage, a.who.name, in.safety, a.light, /*promises=*/true);
  if (read.light) {
    out.calls.push_back(CallNote{CallNote::What::Light, a.request, 0, 0,
                                 proto::to_string(read.kept.empty() ? proto::LightEnd::Dropped : proto::LightEnd::Cut),
                                 {}, *read.light});
  }
  std::string said;
  for (const Sentence& s : read.kept) {
    if (!said.empty()) said += ' ';
    said += s.text;
  }
  // As its pages hold it: what they have no room for isn't said either.
  std::string text = joined(pages_of(said, a.who, *in.parts, in.now));
  const bool whole = a.again ? tells(text, a.matter.text())
                             : lines_told(a.matter, text).size() == a.matter.lines.size();
  return whole ? text : std::string();
}

void TakenLines::act(const TakenAct& a, const TakenIn& in, TakenOut& out) {
  std::visit(
      [&](const auto& x) {
        using T = std::decay_t<decltype(x)>;
        if constexpr (std::is_same_v<T, TakenAsk>) {
          ask(x, in, out);
        } else if constexpr (std::is_same_v<T, TakenCancel>) {
          std::erase_if(asked_, [&](const Asked& q) {
            if (q.ref == x.ref) out.cancels.push_back(q.request);
            return q.ref == x.ref;
          });
        } else if constexpr (std::is_same_v<T, TakenSay>) {
          say(x, in, out);
        } else if constexpr (std::is_same_v<T, TakenPass>) {
          if (!saying_ || saying_->ref != x.ref || !saying_->shown) return;
          if (saying_->voiced) saying_->voiced->skip(saying_->share(), in.now);
          saying_->shown = in.now - saying_->pages[saying_->at].hold_ms;
        } else if constexpr (std::is_same_v<T, TakenEnd>) {
          if (!saying_ || saying_->ref != x.ref) return;
          if (!x.with_sentence || !saying_->shown) {
            over(in, out);
            return;
          }
          saying_->ends = true;
          if (saying_->voiced) saying_->voiced->cut();
        } else if constexpr (std::is_same_v<T, TakenTold>) {
          out.told.insert(out.told.end(), x.lines.begin(), x.lines.end());
        } else if constexpr (std::is_same_v<T, TakenMet>) {
          out.notes.push_back(TakenNote{TakenNote::What::Met, x.lines, 0, x.early_ms, x.ours});
        }
      },
      a);
}

void TakenLines::ask(const TakenAsk& a, const TakenIn& in, TakenOut& out) {
  const auto lines = static_cast<std::uint32_t>(a.matter.lines.size());
  out.notes.push_back(TakenNote{TakenNote::What::Asked, lines});
  const std::optional<TakenPerson> p = in.person ? in.person(now_.with) : std::nullopt;
  std::optional<RenderedPrompt> prompt;
  TakenTask task;
  if (p && in.parts != nullptr && in.prompt) {
    task = taken_task(a.matter, a.again, a.after, a.answered, p->words);
    prompt = in.prompt(p->persona, now_.with, task);
  }
  if (!prompt) {
    talk_.answer(a.ref, {}, 0);
    return;
  }
  Asked q;
  q.ref = a.ref;
  q.who = *p;
  q.request = kTakenRequests + next_++;
  q.matter = a.matter;
  q.again = a.again;
  q.at = in.now;
  if (in.light != nullptr) q.light = light_for(*in.light, p->who->id, prompt->messages);
  // The task holds the game's words three times over (the passage, what stood before it, an answer's), so no file of
  // ours takes any of it.
  const std::string words = prompt->messages.empty() ? std::string() : prompt->messages.back().joined();
  proto::ChatRequest chat = dialogue_request(std::move(*prompt));
  // It yields to a reply, and past the call bound the game's own line stands in for it.
  chat.purpose = proto::Purpose::OwnInitiative;
  out.calls.push_back(CallNote{CallNote::What::Sent, q.request, 0, 0, chat.slot, p->name, words});
  out.requests.push_back(proto::LlmRequest::chat(q.request, std::move(chat), in.epoch));
  asked_.push_back(std::move(q));
}

TakenLines::Saying TakenLines::make(std::uint32_t ref, std::string_view text, const TakenIn& in) {
  const std::optional<TakenPerson> p = in.person ? in.person(now_.with) : std::nullopt;
  Saying s;
  s.ref = ref;
  s.body = now_.with;
  if (!p || in.parts == nullptr) return s;
  s.who = *p;
  s.pages = pages_of(text, *p, *in.parts, in.now);
  if (in.way != TakenWay::Dry && !s.pages.empty() && !p->voice.empty()) {
    s.voiced = std::make_unique<Voiced>(voices_.last(), p->voice, s.body);
    // A sentence at a time: the first is heard while the others are still being made.
    std::string so_far;
    for (const Sentence& x : sentences_of(joined(s.pages), *p, *in.parts)) {
      so_far += (so_far.empty() ? "" : " ") + x.text;
      s.voiced->text(so_far, false);
    }
    s.voiced->text(so_far, true);
  }
  return s;
}

void TakenLines::make_ahead(const TakenIn& in) {
  const std::optional<TakenTalk::Next> n = talk_.next();
  if (!n || in.way == TakenWay::Dry || now_.with.raw == 0) {
    next_up_.reset();
    return;
  }
  if (next_up_ && next_up_->ref == n->ref) return;
  next_up_ = make(n->ref, n->text, in);
}

void TakenLines::say(const TakenSay& a, const TakenIn& in, TakenOut& out) {
  Saying s = next_up_ && next_up_->ref == a.ref ? std::move(*next_up_) : make(a.ref, a.text, in);
  next_up_.reset();
  if (s.pages.empty()) {
    for (const TakenAct& x : talk_.spoken(a.ref, {})) act(x, in, out);
    return;
  }
  s.until = in.now;
  for (const Page& page : s.pages) s.until += page.hold_ms;
  s.view = kTakenViewIds + ++next_view_;
  saying_ = std::move(s);
}

// The version that is being said, a page at a time.
void TakenLines::speak(const TakenIn& in, TakenOut& out) {
  if (!saying_) return;
  Saying& s = *saying_;
  if (in.way == TakenWay::Dry) {
    if (in.now >= s.until) over(in, out);
    return;
  }
  if (s.voiced && in.voice != nullptr) s.voiced->told(in.voice->lines);
  if (in.ui != nullptr && s.up && !s.shown) {
    if (const auto* p = std::get_if<proto::UiEvent::PageShown>(&in.ui->event);
        p != nullptr && p->page == proto::PageId{0, s.view, static_cast<std::uint8_t>(s.at)}) {
      s.shown = static_cast<Mono>(p->t_ms);
      if (!s.said.empty()) s.said += ' ';
      s.said += s.pages[s.at].text;
      if (s.voiced) s.voiced->up(s.share(), *s.shown);
    }
  }
  if (s.shown) {
    const std::uint32_t hold = s.pages[s.at].hold_ms;
    if (s.voiced ? s.voiced->over(s.share(), *s.shown, hold, in.now) : in.now >= *s.shown + hold) {
      if (s.ends || s.at + 1 == s.pages.size()) {
        over(in, out);
        return;
      }
      ++s.at;
      s.up.reset();
      s.shown.reset();
    }
  } else if (s.up && in.now - *s.up >= kOwnDrawMs) {
    out.notes.push_back(TakenNote{TakenNote::What::Undrawn});
    over(in, out);
    return;
  }
  if (!s.up && in.page_free && (!s.voiced || s.voiced->ready(s.share(), in.now))) s.up = in.now;
  if (!s.up || !in.page_free) return;
  proto::PageView v;
  v.id = proto::PageId{0, s.view, static_cast<std::uint8_t>(s.at)};
  v.kind = proto::PageKind::Speech;
  v.surface = proto::Surface::LowerThird;
  v.speaker = s.who.name;
  v.text = s.pages[s.at].text;
  v.count = static_cast<std::uint8_t>(s.pages.size());
  v.last = s.ends || s.at + 1 == s.pages.size();
  v.hold_ms = s.pages[s.at].hold_ms;
  v.body = s.body;
  out.page = std::move(v);
}

void TakenLines::over(const TakenIn& in, TakenOut& out) {
  Saying s = std::move(*saying_);
  saying_.reset();
  for (const TakenAct& x : talk_.spoken(s.ref, s.said)) act(x, in, out);
  if (!s.said.empty()) out.said.push_back(TakenSaid{s.who.persona, s.body, std::move(s.said), in.now});
}

}  // namespace en::core
