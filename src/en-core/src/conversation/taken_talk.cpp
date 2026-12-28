#include "en/core/taken_talk.hpp"

#include <algorithm>

namespace en::core {
namespace {

constexpr std::uint32_t kLeadMost = 3;

bool holds(std::span<const std::uint32_t> ids, std::uint32_t id) {
  return std::find(ids.begin(), ids.end(), id) != ids.end();
}

std::size_t place(std::span<const GameLine> lines, std::uint32_t id) {
  const auto at = std::find_if(lines.begin(), lines.end(), [&](const GameLine& l) { return l.id == id; });
  return static_cast<std::size_t>(at - lines.begin());
}

// Whether `ids` stand in `lines` from `from` on, one after another.
bool stand_at(std::span<const GameLine> lines, std::size_t from, std::span<const std::uint32_t> ids) {
  if (from > lines.size() || ids.size() > lines.size() - from) return false;
  for (std::size_t i = 0; i < ids.size(); ++i) {
    if (lines[from + i].id != ids[i]) return false;
  }
  return true;
}

// Whether the game says a line itself now, seen and heard, where lines are hidden: ours is never said over it.
bool heard_as_made(const TalkSeen& seen) {
  return seen.hides && seen.held && seen.line != 0 && !holds(*seen.held, seen.line);
}

// Whether nothing of these lines will be heard as the game made it.
bool all_held(const TalkSeen& seen, std::span<const std::uint32_t> lines) {
  return !seen.held || std::all_of(lines.begin(), lines.end(), [&](std::uint32_t id) { return holds(*seen.held, id); });
}

// The game's own words, a space for every break.
void put_words(std::string& to, std::string_view words) {
  if (!to.empty()) to += ' ';
  for (const char c : words) to += c == '\n' || c == '\r' ? ' ' : c;
}

}  // namespace

std::vector<TakenAct> TakenTalk::step(const TalkSeen& seen, const TalkAhead* ahead,
                                      std::span<const std::uint32_t> told) {
  Acts out;
  const bool here = seen.allowed && seen.person != 0 && (seen.close_by || seen.talking);
  if (person_ != 0 && (!here || seen.person != person_)) release(seen.allowed, seen.now_ms, out);
  if (!here) {
    if (!seen.allowed && kept_) {
      if (kept_->part.state == State::Asked) out.emplace_back(TakenCancel{kept_->part.ref});
      kept_.reset();
    }
    return out;
  }
  if (person_ == 0) {
    person_ = seen.person;
    if (kept_ && kept_->person == person_ && seen.now_ms - kept_->since_ms <= kTakenKeepMs) {
      parts_.push_back(std::move(kept_->part));
      parts_.back().checked = false;
      kept_.reset();
    }
  }
  if (seen.talking && !talking_) talk_begins(out);
  if (!seen.talking && talking_) talk_ends(out);
  if (talking_ && seen.choices != choices_) choose(seen, out);
  if (ahead && ahead->choices != choices_) ahead = nullptr;  // read before the choice, or for the talk before
  if (ahead) hold_to(*ahead, out);
  const Part* const said_now = part(saying_);
  const bool beyond = said_now != nullptr && said_now->passed;
  if (talking_) meet(seen, ahead, out);
  if (!talking_ && std::all_of(parts_.begin(), parts_.end(), [](const Part& p) {
        return p.state == State::Said || (p.state == State::Failed && p.met);
      })) {
    parts_.clear();
  }
  if (ahead) prepare(*ahead, told, out);
  speak(seen, beyond, out);
  hide(seen);
  return out;
}

void TakenTalk::answer(std::uint32_t ref, std::string text, std::uint64_t now_ms) {
  Part* p = part(ref);
  if (!p && kept_ && kept_->part.ref == ref) p = &kept_->part;
  if (!p || p->state != State::Asked) return;
  p->state = text.empty() ? State::Failed : State::Ready;
  p->words = std::move(text);
  p->ready_ms = now_ms;
}

std::vector<TakenAct> TakenTalk::spoken(std::uint32_t ref, std::string_view said) {
  Acts out;
  const auto tell = [&](const Part& p) {
    if (auto lines = lines_told(p.matter, said); !said.empty() && !lines.empty()) {
      out.emplace_back(TakenTold{std::move(lines)});
    }
  };
  if (ending_ && ending_->ref == ref) {
    tell(*ending_);
    ending_.reset();
    return out;
  }
  Part* p = part(ref);
  if (!p || p->state != State::Saying) return out;
  tell(*p);
  saying_ = 0;
  p->state = State::Said;
  if (p->old) std::erase_if(parts_, [&](const Part& q) { return q.ref == ref; });
  return out;
}

TakenTalk::Part* TakenTalk::part(std::uint32_t ref) {
  const auto at = std::find_if(parts_.begin(), parts_.end(), [&](const Part& p) { return p.ref == ref; });
  return at == parts_.end() ? nullptr : &*at;
}

TakenTalk::Part* TakenTalk::last() {
  Part* found = nullptr;
  for (Part& p : parts_) {
    if (!p.old && !p.answer) found = &p;
  }
  return found;
}

template <class Gone>
void TakenTalk::drop(const Gone& gone, Acts& out) {
  std::vector<Part> kept;
  for (Part& p : parts_) {
    // Every one is looked at: hold_to counts the lines of what is being said too.
    const bool goes = !p.old && gone(p);
    if (!goes || p.state == State::Saying) {
      kept.push_back(std::move(p));
    } else if (p.state == State::Asked) {
      out.emplace_back(TakenCancel{p.ref});
    }
  }
  parts_ = std::move(kept);
}

void TakenTalk::release(bool keep, std::uint64_t now_ms, Acts& out) {
  if (Part* p = part(saying_); p && saying_ != 0) {
    out.emplace_back(TakenEnd{saying_, false});
    ending_ = std::move(*p);
    std::erase_if(parts_, [&](const Part& q) { return q.ref == saying_; });
  }
  if (keep && !talking_ && parts_.size() == 1 && !parts_.front().met &&
      (parts_.front().state == State::Asked || parts_.front().state == State::Ready)) {
    if (kept_ && kept_->part.state == State::Asked) out.emplace_back(TakenCancel{kept_->part.ref});
    kept_ = Kept{person_, now_ms, std::move(parts_.front())};
    parts_.clear();
  }
  drop([](const Part&) { return true; }, out);
  parts_.clear();
  hidden_.clear();
  covered_.clear();
  offered_.clear();
  before_.clear();
  answered_.clear();
  person_ = 0;
  saying_ = line_ = choices_ = misses_ = 0;
  talking_ = false;
}

void TakenTalk::talk_begins(Acts& out) {
  talking_ = true;
  choices_ = line_ = misses_ = 0;
  before_.clear();
  answered_.clear();
  offered_.clear();
  // What is left of the talk before gives way.
  drop([](const Part& p) { return p.met || p.state == State::Said; }, out);
  if (Part* p = part(saying_); p && saying_ != 0 && !p->old) {
    p->old = true;
    out.emplace_back(TakenEnd{saying_, true});
  }
}

void TakenTalk::talk_ends(Acts& out) {
  talking_ = false;
  // Cut off before the game came to the last line of what ours is saying: ours ends too, with its sentence.
  if (Part* p = part(saying_); p && !p->old && !p->passed && p->lines.back() != line_) {
    p->old = true;
    out.emplace_back(TakenEnd{saying_, true});
  }
  // Else ours is spoken to its end, and what the game has said and we have not; what it never came to stays unsaid.
  drop([](const Part& p) { return !p.met || (p.state != State::Ready && p.state != State::Asked); }, out);
  for (Part& p : parts_) p.passed = true;
  choices_ = line_ = misses_ = 0;
  offered_.clear();
}

void TakenTalk::choose(const TalkSeen& seen, Acts& out) {
  choices_ = seen.choices;
  before_.clear();
  for (const Part& p : parts_) {
    const bool said = p.state == State::Saying || p.state == State::Said || (p.state == State::AsMade && p.met);
    if (said && !p.old && !p.answer) before_ = p.words;
  }
  answered_.clear();
  for (auto& [answer, text] : offered_) {
    if (seen.chosen == answer) answered_ = std::move(text);
  }
  offered_.clear();
  line_ = 0;
  drop([&](const Part& p) { return !p.answer || p.answer != seen.chosen; }, out);
  for (Part& p : parts_) {
    if (p.state == State::Saying && !p.old) {
      p.old = true;
      out.emplace_back(TakenEnd{p.ref, true});
    }
    p.answer.reset();
  }
}

void TakenTalk::hold_to(const TalkAhead& ahead, Acts& out) {
  std::size_t next = 0;
  bool lost = false;
  drop(
      [&](Part& p) {
        if (p.answer) {
          const auto a = std::find_if(ahead.answers.begin(), ahead.answers.end(),
                                      [&](const TalkAhead::Answer& x) { return x.answer == *p.answer; });
          return a == ahead.answers.end() || !stand_at(a->lines, 0, p.lines);
        }
        if (lost) return !p.met;
        if (stand_at(ahead.lines, next, p.lines)) {
          next += p.lines.size();
          p.checked = true;
          return false;
        }
        // The game said something that stands on no road the reader knew. What it has come to is over with either way.
        if (p.met) {
          if (const std::size_t at = place(ahead.lines, p.lines.back()); at < ahead.lines.size()) next = at + 1;
          return false;
        }
        lost = true;
        return true;
      },
      out);
}

void TakenTalk::meet(const TalkSeen& seen, const TalkAhead* ahead, Acts& out) {
  if (seen.line == line_) return;
  for (Part& p : parts_) {
    if (!p.old && p.met && (seen.line == 0 ? p.lines.back() == line_ : !holds(p.lines, seen.line))) p.passed = true;
  }
  if (seen.line == 0) return;  // between two lines: line_ stays, for the pause ends it only where it was the last
  line_ = seen.line;
  const auto on_road = [](const Part& p) { return !p.old && !p.answer; };
  auto at = std::find_if(parts_.begin(), parts_.end(),
                         [&](const Part& p) { return on_road(p) && !p.passed && holds(p.lines, line_); });
  if (at == parts_.end()) {
    // A line that nothing was made for: the reader didn't know it in time, or not at all.
    const std::size_t i = ahead ? place(ahead->lines, line_) : 0;
    const bool known = ahead && i < ahead->lines.size();
    if (!known) drop([](const Part& p) { return !p.met; }, out);
    Part p;
    p.ref = ++refs_;
    p.state = State::AsMade;
    p.met = true;
    p.lines = {line_};
    if (known) put_words(p.words, ahead->lines[i].text);
    at = std::find_if(parts_.begin(), parts_.end(), [&](const Part& q) { return q.answer || (on_road(q) && !q.met); });
    parts_.insert(at, std::move(p));
    out.emplace_back(TakenMet{1, false, 0});
    return;
  }
  if (at->met) return;
  at->met = true;
  const std::uint32_t ref = at->ref;
  // What stood before it on the road and was never come to is not said either.
  bool before = true;
  drop(
      [&](const Part& p) {
        before = before && p.ref != ref;
        return before && on_road(p) && !p.met && p.state != State::Said;
      },
      out);
  Part& p = *part(ref);
  const auto count = static_cast<std::uint32_t>(p.lines.size());
  if ((p.state == State::Ready && all_held(seen, p.lines)) || p.state == State::Saying || p.state == State::Said) {
    out.emplace_back(TakenMet{count, true, seen.now_ms - p.ready_ms});
    return;
  }
  if (p.state != State::AsMade && seen.hides) {
    // Too late: this line is the game's, and what is behind it is asked for anew.
    if (p.state == State::Asked) out.emplace_back(TakenCancel{p.ref});
    ++misses_;
    p.state = State::AsMade;
    p.lines.resize(static_cast<std::size_t>(std::find(p.lines.begin(), p.lines.end(), line_) - p.lines.begin()) + 1);
    std::string words;
    for (const std::uint32_t id : p.lines) {
      const std::size_t i = ahead ? place(ahead->lines, id) : 0;
      if (ahead && i < ahead->lines.size()) put_words(words, ahead->lines[i].text);
    }
    p.words = std::move(words);
  }
  out.emplace_back(TakenMet{static_cast<std::uint32_t>(p.lines.size()), false, 0});
}

void TakenTalk::prepare(const TalkAhead& ahead, std::span<const std::uint32_t> told, Acts& out) {
  if (!talking_ && !parts_.empty()) return;  // one is made beforehand, and none while the last talk is being ended
  const auto waiting = std::count_if(parts_.begin(), parts_.end(), [](const Part& p) {
    return !p.answer && (p.state == State::Asked || p.state == State::Ready);
  });
  if (static_cast<std::size_t>(waiting) >= kTakenAhead) return;
  std::size_t from = 0;
  if (const Part* p = last()) {
    if (p->state == State::Asked || p->state == State::Failed) return;
    if (p->state == State::Ready && !p->met) return;
    from = place(ahead.lines, p->lines.back()) + 1;
    if (from > ahead.lines.size()) return;
  }
  if (from < ahead.lines.size()) {
    add(std::span(ahead.lines).subspan(from), nullptr, told, out);
    return;
  }
  if (!talking_) return;
  offered_.clear();
  for (const TalkAhead::Answer& a : ahead.answers) offered_.emplace_back(a.answer, a.text);
  std::size_t made = 0;
  for (const TalkAhead::Answer& a : ahead.answers) {
    if (a.lines.empty()) continue;
    if (made++ == kTakenAnswers) break;
    if (std::any_of(parts_.begin(), parts_.end(), [&](const Part& p) { return p.answer == a.answer; })) continue;
    add(a.lines, &a, told, out);
  }
}

void TakenTalk::add(std::span<const GameLine> rest, const TalkAhead::Answer* behind,
                    std::span<const std::uint32_t> told, Acts& out) {
  const Part* before = last();
  const bool first = before == nullptr;
  const bool late = !behind && misses_ > 1 && before && before->state == State::AsMade && before->met;
  std::string after = before ? before->words : before_;
  const auto put = [&](Part p) {
    if (behind) p.answer = behind->answer;
    // Those behind answers stand last.
    const auto at = behind ? parts_.end() : std::find_if(parts_.begin(), parts_.end(), [](const Part& q) {
      return q.answer.has_value();
    });
    parts_.insert(at, std::move(p));
  };
  const auto as_made = [&](std::span<const GameLine> lines) {
    Part p;
    p.ref = ++refs_;
    p.state = State::AsMade;
    for (const GameLine& l : lines) {
      p.lines.push_back(l.id);
      put_words(p.words, l.text);
    }
    after = p.words;
    put(std::move(p));
  };
  // The game was faster more than once: a line or more is left to it, so that the next version is there in time.
  if (late) {
    const std::size_t lead = std::min<std::size_t>({misses_ - 1, kLeadMost, rest.size()});
    as_made(rest.first(lead));
    rest = rest.subspan(lead);
    if (rest.empty()) return;
  }
  const std::optional<Passage> whole = next_passage(rest, {});
  if (!whole) {  // no words, or more than a line can have: it stays the game's
    as_made(rest.first(1));
    return;
  }
  Part p;
  p.ref = ++refs_;
  for (const GameLine& l : whole->lines) {
    p.lines.push_back(l.id);
    if (!holds(told, l.id)) p.matter.lines.push_back(l);
  }
  const bool again = p.matter.lines.empty();
  if (again) p.matter = *whole;
  out.emplace_back(TakenAsk{p.ref, p.matter, again, std::move(after), behind ? behind->text : first ? answered_ : ""});
  put(std::move(p));
}

void TakenTalk::speak(const TalkSeen& seen, bool beyond, Acts& out) {
  if (saying_ != 0) {
    Part* const p = part(saying_);
    if (p && heard_as_made(seen)) {
      // Ours gives way. What its passage has behind that line is asked for anew: nobody would say it.
      out.emplace_back(TakenEnd{saying_, false});
      const auto at = std::find(p->lines.begin(), p->lines.end(), seen.line);
      if (at != p->lines.end()) p->lines.erase(at + 1, p->lines.end());
    } else if (seen.key && p && !p->old) {
      // The player hurries: where the game's own lines were over before, so is ours.
      if (beyond) {
        out.emplace_back(TakenEnd{saying_, false});
      } else {
        out.emplace_back(TakenPass{saying_});
      }
    }
    return;
  }
  const Part* before = nullptr;
  for (Part& p : parts_) {
    if (p.old || p.answer) continue;
    if (p.state == State::Said || (p.passed && (p.state == State::AsMade || p.state == State::Failed))) {
      before = &p;
      continue;
    }
    if (p.state != State::Ready || !p.checked) return;
    // Hidden, ours begins as the game comes to the passage, or goes straight on from what we said before it. Else it
    // comes after the game's own, once that is silent.
    const bool on = talking_ && before && before->state == State::Said && all_held(seen, p.lines);
    const bool now = seen.hides ? p.met || on : p.passed && (!talking_ || seen.line == 0);
    if (!now || heard_as_made(seen)) return;
    p.state = State::Saying;
    saying_ = p.ref;
    out.emplace_back(TakenSay{p.ref, p.words});
    return;
  }
}

std::optional<TakenTalk::Next> TakenTalk::next() const {
  for (const Part& p : parts_) {
    if (p.old || p.answer || p.state == State::Saying || p.state == State::Said) continue;
    if (p.passed && (p.state == State::AsMade || p.state == State::Failed)) continue;
    if (p.state != State::Ready || !p.checked) return std::nullopt;
    return Next{p.ref, p.words};
  }
  return std::nullopt;
}

void TakenTalk::hide(const TalkSeen& seen) {
  hidden_.clear();
  covered_.clear();
  if (!seen.hides) return;
  for (const Part& p : parts_) {
    const bool ours = p.state == State::Ready || p.state == State::Saying || p.state == State::Said;
    if (!ours || p.old || !p.checked) continue;
    if (p.passed) {
      covered_.push_back(Covered{p.ref, {}});
      continue;
    }
    covered_.push_back(Covered{p.ref, p.lines});
    hidden_.insert(hidden_.end(), p.lines.begin(), p.lines.end());
  }
}

}  // namespace en::core
