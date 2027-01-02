#include "en/shell/open_question.hpp"

#include <algorithm>
#include <functional>
#include <utility>

namespace en::shell {

using proto::Ui;

namespace {

std::size_t held(const TalkList& l) {
  return static_cast<std::size_t>(std::ranges::count_if(l.rows, &TalkList::Row::sure));
}

// The same in all but what they lie behind: one list may stand among all of them once for each way there.
bool alike(const TalkList& a, const TalkList& b) { return a.box == b.box && a.words == b.words && a.rows == b.rows; }

// The entries that stand on the screen with so many lines: with as many as there are, all of them, and with as many as
// hold, those. None with any other number: nobody can tell which of the open ones are there.
std::vector<const TalkList::Row*> standing(const TalkList& l, std::size_t lines) {
  const bool every = lines == l.rows.size();
  std::vector<const TalkList::Row*> out;
  if (!every && lines != held(l)) return out;
  for (const TalkList::Row& r : l.rows) {
    if (every || r.sure) out.push_back(&r);
  }
  return out;
}

bool same_line(const TalkList::Row* a, const TalkList::Row* b) {
  return a->answer == b->answer && a->words == b->words && a->leads == b->leads;
}

}  // namespace

void OpenQuestion::want(std::optional<proto::ChrHandle> body) {
  if (body == body_) return;
  if (open_) close(std::nullopt);
  if (before_) before_ = Before{};  // of another's lists, which say nothing of these
  body_ = body;
  lists_.clear();
  as_of_ms_.reset();
  pending_ = doubt_ = false;
}

void OpenQuestion::look(const proto::WorldSnapshot& s, std::uint64_t now_ms) {
  const Ui& ui = s.ui;
  const bool up = ui.talk_list || ui.talk_question;
  const auto near = [&](proto::ChrHandle h) {
    return std::ranges::any_of(s.chars,
                               [&](const proto::Chr& c) { return c.handle == h && !c.dead && c.dist_m <= kNearM; });
  };
  if (ui.offer_kind && ui.offer_shown.value_or(true) && ui.offer_at_hand) {
    offered_ = *ui.offer_at_hand;
    if (!up && !ui.talk_speaker) {  // the talk before is over
      if (open_) close(std::nullopt);
      before_.reset();
      spoke_.reset();
      pending_ = doubt_ = false;
    }
  } else if (offered_ && !near(*offered_)) {
    offered_.reset();
  }
  if (ui.talk_speaker) spoke_ = *ui.talk_speaker;

  const std::uint32_t number = ui.talk_window_number;
  const auto chosen = ui.talk_choice && *ui.talk_choice != Ui::kNoEntry ? ui.talk_choice : std::nullopt;
  if (!number_ && number > (up ? 1u : 0u) && (up || !offered_)) before_ = Before{};  // others went before the first look
  if (chosen && number != number_.value_or(number)) {  // it was chosen in one that nobody saw open
    if (open_) close(std::nullopt);
    before_ = Before{};
    pending_ = false;
    number_ = number;
  }
  if (open_) {
    if (up && number != open_->number) {
      close(std::nullopt);  // the number read is the next one's already
    } else if (chosen) {
      close(chosen);
    } else if (up) {
      open_->seen_ms = now_ms;
      if (std::exchange(open_->at_ms, s.mono_ms) != s.mono_ms) seen_as(ui, now_ms);
    } else if (now_ms - open_->seen_ms >= kGoneMs) {
      close(std::nullopt);
      pending_ = true;
    }
  } else if (pending_ && chosen && !up) {
    pending_ = false;
    (void)chose(*chosen);
  }
  const bool missed = up && number_ && number != *number_ && number != *number_ + 1;
  if (up || !number_) number_ = number;
  if (open_ || !up || chosen) return;
  pending_ = false;
  if (missed) before_ = Before{};
  const bool theirs = body_ && (offered_ ? *offered_ == *body_ : spoke_ == body_);
  if (!theirs) {
    before_ = Before{};
    return;
  }
  open_ =
      Open{now_ms, now_ms, number, ui.talk_list, ui.talk_question, ui.talk_kind, {}, false, false, 0, s.mono_ms, {}};
  open_->note.list = ui.talk_list ? ui.talk_list->count : 0;
  open_->note.question = ui.talk_question ? ui.talk_question->count : 0;
  open_->note.kind = ui.talk_class.value_or(0);
  open_->note.how = "late";
  now_ = Question{};
  now_->body = *body_;
  now_->id = number;
  now_->list = ui.talk_kind ? *ui.talk_kind == Ui::Window::List : ui.talk_list.has_value();
}

// The window that is up, at a later look. One with more lines than before is another thing to find, and so is one whose
// kind can be read only now. Fewer are believed on the second look that has them: a window that is just going may lose
// its lines before its choice is read, and what was told of it says which that was. A look that reads none says
// nothing.
void OpenQuestion::seen_as(const Ui& ui, std::uint64_t now_ms) {
  const auto other = [&](Ui::Window kind, const std::optional<Ui::Lines>& now, const std::optional<Ui::Lines>& was) {
    if (!now || (open_->kind && *open_->kind != kind)) return false;
    return !was || now->count > was->count || (now->count < was->count && now->count == open_->fewer);
  };
  const auto fewer = [&](const std::optional<Ui::Lines>& now, const std::optional<Ui::Lines>& was) {
    return now && was && now->count < was->count ? now->count : std::uint8_t{0};
  };
  const bool kind = ui.talk_kind && !open_->kind;
  const bool anew = other(Ui::Window::List, ui.talk_list, open_->list) ||
                    other(Ui::Window::Question, ui.talk_question, open_->question);
  open_->fewer = std::max(fewer(ui.talk_list, open_->list), fewer(ui.talk_question, open_->question));
  if (!kind && !anew) return;
  if (ui.talk_list) open_->list = ui.talk_list;
  if (ui.talk_question) open_->question = ui.talk_question;
  if (kind) open_->kind = ui.talk_kind;
  open_->fewer = 0;
  open_->note.list = open_->list ? open_->list->count : 0;
  open_->note.question = open_->question ? open_->question->count : 0;
  open_->note.kind = ui.talk_class.value_or(open_->note.kind);
  open_->note.box = false;
  now_->says.clear();
  now_->answers.clear();
  now_->whole = false;
  now_->list = open_->kind ? *open_->kind == Ui::Window::List : open_->list.has_value();
  if (open_->fresh) find(now_ms);
}

std::optional<OpenQuestion::Question> OpenQuestion::news() {
  Question now = now_.value_or(Question{});
  if (now == told_) return std::nullopt;
  told_ = now;
  return now;
}

void OpenQuestion::close(std::optional<std::uint32_t> choice) {
  before_ = Before{std::move(open_->at), open_->sure, std::nullopt};
  open_->note.chose = choice ? chose(*choice) : "none";
  notes_.push_back(open_->note);
  open_.reset();
  now_.reset();
}

// What was chosen in the window before says which of the lists it can have been. If none of them, it was taken for a
// wrong one.
std::string_view OpenQuestion::chose(std::uint32_t choice) {
  const std::int64_t answer = std::int64_t{choice};
  before_->answer = answer;
  if (choice == 0) return "left";
  if (before_->at.empty()) return "some";
  // As it was told: the lists may have been read anew since, by what the choice has changed.
  if (now_ && std::ranges::find(now_->answers, answer, &Answer::number) != now_->answers.end()) return "known";
  std::erase_if(before_->at, [&](std::size_t i) {
    return std::ranges::find(lists_[i].rows, answer, &TalkList::Row::answer) == lists_[i].rows.end();
  });
  if (!before_->at.empty()) return "known";
  doubt_ = true;
  return "other";
}

// The same ones in a reading made with other flags: by the reader's mark, or, where it gave none, all that say the same
// and have no answer which the one before lacks, or the other way round.
OpenQuestion::Places OpenQuestion::again(const Places& was, const std::vector<TalkList>& in) const {
  const auto within = [](const TalkList& a, const TalkList& b) {
    return std::ranges::all_of(a.rows, [&](const TalkList::Row& r) {
      return std::ranges::find(b.rows, r.answer, &TalkList::Row::answer) != b.rows.end();
    });
  };
  const auto same = [&](const TalkList& a, const TalkList& b) {
    if (a.mark != 0 || b.mark != 0) return a.mark == b.mark;
    return a.box == b.box && a.words == b.words && (within(a, b) || within(b, a));
  };
  Places out;
  for (std::size_t i = 0; i < in.size(); ++i) {
    if (std::ranges::any_of(was, [&](std::size_t w) { return same(lists_[w], in[i]); })) out.push_back(i);
  }
  return out;
}

void OpenQuestion::lists(const std::vector<TalkList>& lists, bool whole, std::uint64_t as_of_ms, std::uint64_t now_ms) {
  if (!body_) return;
  const bool other = lists != lists_ || whole != whole_ || !as_of_ms_;
  if (other) {
    if (open_) open_->at = again(open_->at, lists);
    if (before_) before_->at = again(before_->at, lists);
    lists_ = lists;
    whole_ = whole;
  }
  as_of_ms_ = as_of_ms;
  // Once told it stands: a flag that changes later changes nothing on the screen.
  if (!open_ || !now_->answers.empty() || as_of_ms < open_->since_ms || (open_->fresh && !other)) return;
  open_->fresh = true;
  find(now_ms);
}

// Whether the lines on the screen can be those of the list: those that hold are never more, and all it has never fewer.
bool OpenQuestion::fits(const TalkList& l) const {
  const auto& lines = l.box ? open_->question : open_->list;
  if (!lines || l.rows.empty()) return false;
  if (open_->kind && (*open_->kind == Ui::Window::Question) != l.box) return false;
  if (l.box) return lines->count == l.rows.size();
  return lines->count >= held(l) && lines->count <= l.rows.size();
}

// A yes or no in the window of a list: nobody has seen one there yet (round 71), and every list of two lines that the
// reader knows otherwise would look like it. So it is told by the way there alone, and where one can stand nothing is whole.
bool OpenQuestion::in_list(const TalkList& l) const {
  return l.box && open_->kind == Ui::Window::List && open_->list && !l.rows.empty() && open_->list->count == l.rows.size();
}

// Whether two of the reader's are one list of the talk's, which stands there once for each way to it.
bool OpenQuestion::one(std::size_t a, std::size_t b) const {
  if (a == b || a >= lists_.size() || b >= lists_.size()) return a == b;
  return lists_[a].mark != 0 && lists_[b].mark != 0 ? lists_[a].mark == lists_[b].mark : alike(lists_[a], lists_[b]);
}

// These, and all that they can lie behind.
OpenQuestion::Places OpenQuestion::above(Places lists) const {
  for (std::size_t i = 0; i < lists.size(); ++i) {
    for (const TalkList::Under& u : lists_[lists[i]].under) {
      if (u.list < lists_.size() && std::ranges::find(lists, u.list) == lists.end()) lists.push_back(u.list);
    }
  }
  return lists;
}

// It is one of `pool`, and by the way there one of `way`: behind an answer that something comes up behind, the list before
// comes again only where the script goes by what the reader couldn't read. Where the one before wasn't sure, it is one of
// them all.
void OpenQuestion::find(std::uint64_t now_ms) {
  open_->at.clear();
  Note& n = open_->note;
  n.lists = static_cast<std::uint32_t>(lists_.size());
  n.ms = static_cast<std::uint32_t>(now_ms - open_->since_ms);
  if (doubt_) {
    n.how = "doubt";
    return;
  }
  const auto add = [](Places& to, const Places& of) {
    for (const std::size_t i : of) {
      if (std::ranges::find(to, i) == to.end()) to.push_back(i);
    }
  };
  const bool led = !before_ || (before_->answer && before_->sure);  // the way there is known
  Places all, first, pool, way;
  for (std::size_t i = 0; i < lists_.size(); ++i) {
    all.push_back(i);
    if (lists_[i].first) first.push_back(i);
  }
  n.how = "back";
  if (!before_) {
    n.how = "first";
    pool = way = first;
  } else if (!before_->answer) {
    pool = all;
  } else {
    for (const std::size_t from : before_->at) {
      const auto behind_it = [&](const TalkList::Under& u) {
        return u.answer == *before_->answer && one(from, u.list);
      };
      Places behind, back = above({from});
      for (const std::size_t i : all) {
        if (std::ranges::any_of(lists_[i].under, behind_it)) behind.push_back(i);
      }
      add(back, first);
      add(way, behind.empty() ? back : behind);
      if (std::ranges::any_of(behind, [&](std::size_t i) { return fits(lists_[i]) || (led && in_list(lists_[i])); })) {
        n.how = "behind";
      }
      add(pool, behind);
      add(pool, back);
    }
    if (!before_->sure) pool = all;
  }
  const auto boxed = [&](std::size_t i) { return in_list(lists_[i]); };
  const auto fitting = [&](Places of) {
    std::erase_if(of, [&](std::size_t i) { return !fits(lists_[i]); });
    return of;
  };
  const bool maybe_box = std::ranges::any_of(pool, boxed);  // then a list of two lines isn't certain either
  open_->at = fitting(std::move(pool));
  Places boxes = way;
  way = fitting(std::move(way));
  if (way.empty() && led) {
    std::erase_if(boxes, std::not_fn(boxed));
    way = std::move(boxes);
    add(open_->at, way);
  }
  if (open_->at.empty()) open_->at = fitting(all);
  // The way there is known and what stands there isn't on it: something of the talk is otherwise than it was read.
  const bool astray = led && way.empty();
  open_->sure = whole_ && !maybe_box && !astray;
  if (way.empty() && whole_) {
    n.how = "only";
    way = open_->at;
  }
  if (way.empty()) {
    n.how = "none";
    return;
  }
  // Lists that differ in an entry alone which isn't on the screen, or only in what was known of one that is, are the same.
  const TalkList& l = lists_[way.front()];
  const auto shown = [&](std::size_t i) {
    return standing(lists_[i], lists_[i].box && !boxed(i) ? open_->question->count : open_->list->count);
  };
  const std::vector<const TalkList::Row*> lines = shown(way.front());
  const auto same = [&](std::size_t i) {
    return lists_[i].box == l.box && lists_[i].words == l.words && std::ranges::equal(shown(i), lines, same_line);
  };
  if (!std::ranges::all_of(way, same)) {
    n.how = "several";
    return;
  }
  if (lines.empty()) {
    n.how = "unsure";
    return;
  }
  now_->list = !l.box;
  now_->whole = open_->kind && whole_ && !maybe_box && !astray && std::ranges::all_of(open_->at, same);
  // The number of lines tells of an entry that nobody can tell of otherwise: with as many as there are entries it stands
  // there, with only as many as hold it doesn't. Its words are told only where that is certain, and a question's own too.
  if (now_->whole || held(l) != 0) now_->says = l.words;
  for (const TalkList::Row* r : lines) {
    const bool sure = r->sure || now_->whole;
    now_->answers.push_back({r->answer, sure ? r->words : std::string(), r->leads, sure});
  }
  n.box = l.box;
}

}  // namespace en::shell
