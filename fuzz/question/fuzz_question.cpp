// en_fuzz_question: which of a talk's lists or questions stands on the screen (the shell's open_question.hpp), told from
// the lines of its window and what was chosen in it. The input makes an invented talk, whose lists and flags the test
// knows, and plays it: windows, choices, looks that miss some of it, a reading that comes late or leaves something out.
// A finding, besides any sanitizer report: a question that is called certain and isn't the one on the screen; one that is
// told and isn't, where the talk went as its script says; answers told of a window that isn't up, or by flags read before
// it was; more or fewer than its lines; a question of yes or no in a list's window that may be chosen from.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "en/shell/logline.hpp"
#include "en/shell/open_question.hpp"

namespace {

using namespace en;
using namespace en::shell;
using proto::Ui;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

struct In {
  const std::uint8_t* at;
  std::size_t left;
  std::uint32_t byte() {
    if (left == 0) return 0;
    --left;
    return *at++;
  }
  std::uint32_t below(std::uint32_t n) { return n == 0 ? 0 : byte() % n; }
  bool one_in(std::uint32_t n) { return byte() % n == n - 1; }
};

// As the script has it: an entry holds or doesn't, and the reader knows which, or not.
struct Entry {
  std::int64_t answer = 0;
  bool holds = true;
  bool known = true;
};
struct List {
  bool box = false, first = false;
  std::vector<Entry> entries;
  std::vector<TalkList::Under> under;
  std::uint32_t mark = 0;
};

constexpr proto::ChrHandle kWho{0x500};

class Talk {
 public:
  explicit Talk(In in) : in_(in) {
    marked_ = !in_.one_in(4);
    const std::uint32_t kinds = in_.byte();
    kind_ = kinds % 2 == 1;
    boxed_ = kind_ && kinds / 2 % 3 == 2;  // this game puts a question of yes or no into a list's window
    again_ = kinds / 6 % 2 == 1;
    const std::uint32_t n = 1 + in_.below(6);
    for (std::uint32_t i = 0; i < n; ++i) {
      List l;
      l.mark = i + 1;
      l.box = i != 0 && in_.one_in(3);
      l.first = i == 0 || in_.one_in(6);
      const std::uint32_t entries = l.box ? 2 : 1 + in_.below(5);
      for (std::uint32_t e = 0; e < entries; ++e) {
        l.entries.push_back({std::int64_t{e} + 1 + (l.box ? 0 : in_.below(2) * 5), true, l.box || !in_.one_in(8)});
      }
      if (i != 0) {
        for (std::uint32_t u = 1 + in_.below(2); u != 0; --u) {
          const std::uint32_t of = in_.below(i);
          l.under.push_back({of, lists_[of].entries[in_.below(static_cast<std::uint32_t>(lists_[of].entries.size()))].answer});
        }
      }
      lists_.push_back(std::move(l));
      if (i != 0 && in_.one_in(6)) {  // the same one, reached another way
        List twin = lists_.back();
        twin.first = false;
        twin.under = {{0, lists_[0].entries.front().answer}};
        lists_.push_back(std::move(twin));
      }
    }
    proto::Chr c;
    c.handle = kWho;
    c.dist_m = 2;
    (void)s_.chars.try_push_back(c);
    s_.ui.talk_choice = 0;
    q_.want(kWho);
    read();
  }

  void run() {
    offer();
    while (in_.left != 0) {
      if (at_) {
        choose();
      } else {
        come();
      }
    }
  }

 private:
  std::vector<std::int64_t> shown(std::size_t i) const {
    std::vector<std::int64_t> out;
    for (const Entry& e : lists_[i].entries) {
      if (e.holds) out.push_back(e.answer);
    }
    return out;
  }

  // The reader's answer by the flags as they are: an entry known not to hold isn't in it, nor, now and then, a list.
  void read() {
    told_lists_.clear();
    whole_ = !in_.one_in(8);
    const std::size_t out = whole_ ? lists_.size() : in_.below(static_cast<std::uint32_t>(lists_.size()));
    std::vector<std::uint32_t> place(lists_.size());
    for (std::size_t i = 0, to = 0; i < lists_.size(); ++i) place[i] = static_cast<std::uint32_t>(i == out ? ~0u : to++);
    for (std::size_t i = 0; i < lists_.size(); ++i) {
      if (i == out) continue;
      TalkList l;
      l.mark = marked_ ? lists_[i].mark : 0;
      l.box = lists_[i].box;
      l.first = lists_[i].first;
      l.words = l.box ? "Says" : "";
      for (const TalkList::Under& u : lists_[i].under) {
        if (u.list != out) l.under.push_back({place[u.list], u.answer});
      }
      for (const Entry& e : lists_[i].entries) {
        if (e.known && !e.holds) continue;
        l.rows.push_back({e.answer, e.known ? "Entry of " + std::to_string(lists_[i].mark) : "", e.known});
      }
      told_lists_.push_back(std::move(l));
    }
    as_of_ = now_;
    if (!whole_) left_out_ = true;
  }

  void look() {
    now_ += 100;
    s_.mono_ms = now_;
    q_.look(s_, now_);
    if (again_) q_.look(s_, now_ + 1);  // the engine's thread has one snapshot for several of its wakes
    q_.lists(told_lists_, whole_, as_of_, now_);
    if (q_.waits() && !in_.one_in(4)) read();
    check();
  }

  void offer() {
    s_.ui.offer_kind = 1;
    s_.ui.offer_shown = true;
    s_.ui.offer_at_hand = kWho;
    look();
    s_.ui.offer_kind.reset();
    s_.ui.offer_shown = false;
    s_.ui.offer_at_hand.reset();
    s_.ui.talk_speaker = kWho;
    look();
    s_.ui.talk_speaker.reset();
    before_.reset();
    by_script_ = true;
    left_out_ = !whole_;
  }

  // The next window, as the script puts one up, or, now and then, some other way that the reader knows nothing of.
  void come() {
    std::vector<std::size_t> behind, back;
    bool empty = false;  // one that would come has no entry that holds, and the script passes it by
    for (std::size_t i = 0; i < lists_.size(); ++i) {
      const bool can = !shown(i).empty();
      if (can && lists_[i].first) back.push_back(i);
      const auto behind_it = [&](const TalkList::Under& u) {  // a list reached two ways is one
        return lists_[u.list].mark == lists_[before_->first].mark && u.answer == before_->second;
      };
      if (before_ && std::ranges::any_of(lists_[i].under, behind_it)) {
        can ? behind.push_back(i) : void(empty = true);
      }
    }
    if (before_) {  // the one before again, or one that it lies behind
      std::vector<std::size_t> above{before_->first};
      for (std::size_t i = 0; i < above.size(); ++i) {
        if (!shown(above[i]).empty()) back.push_back(above[i]);
        for (const TalkList::Under& u : lists_[above[i]].under) {
          if (std::ranges::find(above, u.list) == above.end()) above.push_back(u.list);
        }
      }
    }
    if (back.empty()) return flags();
    const bool straight = !behind.empty() && !in_.one_in(8);
    if (!straight && (empty || !behind.empty())) by_script_ = false;
    const std::vector<std::size_t>& of = straight ? behind : back;
    at_ = of[in_.below(static_cast<std::uint32_t>(of.size()))];
    screen_ = shown(*at_);
    const Ui::Lines lines{static_cast<std::uint8_t>(screen_.size()), 0};
    const bool box = lists_[*at_].box && !boxed_;
    (box ? s_.ui.talk_question : s_.ui.talk_list) = lines;
    (box ? s_.ui.talk_list : s_.ui.talk_question).reset();
    if (in_.one_in(4)) {  // the other kind's place holds what might be lines
      (box ? s_.ui.talk_list : s_.ui.talk_question) = Ui::Lines{static_cast<std::uint8_t>(1 + in_.below(6)), 0};
    }
    s_.ui.talk_kind = kind_ ? std::optional(box ? Ui::Window::Question : Ui::Window::List) : std::nullopt;
    s_.ui.talk_choice = Ui::kNoEntry;
    ++s_.ui.talk_window_number;
    since_ = now_ + 100;
    if (lines.count > 1 && in_.one_in(6)) {  // seen before all its lines are there, and perhaps before its kind is read
      (box ? s_.ui.talk_question : s_.ui.talk_list)->count = static_cast<std::uint8_t>(1 + in_.below(lines.count - 1u));
      const auto kind = s_.ui.talk_kind;
      if (in_.one_in(4)) s_.ui.talk_kind.reset();
      filling_ = true;
      for (std::uint32_t looks = 1 + in_.below(3); looks != 0; --looks) look();
      filling_ = false;
      (box ? s_.ui.talk_question : s_.ui.talk_list) = lines;
      s_.ui.talk_kind = kind;
      look();
    }
    for (std::uint32_t looks = in_.below(5); looks != 0; --looks) look();
  }

  void choose() {
    const std::uint32_t which = in_.below(static_cast<std::uint32_t>(screen_.size()) + 1);
    const std::int64_t number = which == screen_.size() ? 0 : screen_[which];
    s_.ui.talk_choice = static_cast<std::uint32_t>(number);
    if (in_.one_in(2)) look();
    before_ = {*at_, number};
    at_.reset();
    s_.ui.talk_list.reset();
    s_.ui.talk_question.reset();
    const std::uint32_t then = in_.byte();
    if (then % 4 != 0) look();
    if (then % 8 == 1) flags();
    if (then % 8 == 2) offer();
  }

  // Between two windows a flag changes, and the reader is asked again once somebody looks. A list reached two ways is one,
  // so what changes for it changes for both.
  void flags() {
    const List& l = lists_[in_.below(static_cast<std::uint32_t>(lists_.size()))];
    if (l.box) return;
    const std::uint32_t which = in_.below(static_cast<std::uint32_t>(l.entries.size())), mark = l.mark;
    const bool known = in_.one_in(4);
    for (List& one : lists_) {
      if (one.mark != mark) continue;
      Entry& e = one.entries[which];
      e.holds = !e.holds;
      if (known) e.known = !e.known;
    }
    lists_[0].entries.front().holds = lists_[0].entries.front().known = true;  // something can always be put up
  }

  void check() {
    for (const OpenQuestion::Note& n : q_.notes()) {
      if (!is_word(n.how) || !is_word(n.chose)) fail("a word that our log would black out");
    }
    const auto& now = q_.now();
    if (!now) return;
    if (now->whole && now->answers.empty()) fail("certain, and without an answer");
    if (now->whole && !std::ranges::all_of(now->answers, &OpenQuestion::Answer::sure)) fail("certain, with one that isn't");
    if (!at_ || now->answers.empty()) return;  // a window just gone may be told for a look or two
    if (now->id != s_.ui.talk_window_number) fail("another window's question");
    if (as_of_ < since_) fail("told by flags read before the window came up");
    // A question's may stand in the list's window: by the window's kind, or, without one, where no question's are read.
    const bool in_list = now->list || (s_.ui.talk_kind ? s_.ui.talk_kind == Ui::Window::List : !s_.ui.talk_question);
    const auto& lines = in_list ? s_.ui.talk_list : s_.ui.talk_question;
    if (now->answers.size() != lines->count) fail("not as many as its lines");
    if (now->whole && boxed_ && lists_[*at_].box && !filling_) fail("certain, in a window where none was ever seen");
    std::vector<std::int64_t> numbers;
    for (const OpenQuestion::Answer& a : now->answers) numbers.push_back(a.number);
    const bool right = numbers == screen_ && now->list != lists_[*at_].box;
    if (right || !marked_ || filling_) return;  // with too few lines nobody can tell
    if (now->whole) fail("certain, and not the one on the screen");
    if (by_script_ && !left_out_ && !boxed_) fail("not the one on the screen, though the talk went as its script says");
  }

  In in_;
  OpenQuestion q_;
  proto::WorldSnapshot s_;
  std::vector<List> lists_;
  std::vector<TalkList> told_lists_;
  std::optional<std::size_t> at_;                              // the list on the screen, and its entries
  std::vector<std::int64_t> screen_;
  std::optional<std::pair<std::size_t, std::int64_t>> before_;  // the one before it, and what was chosen
  bool marked_ = false, kind_ = false, boxed_ = false, whole_ = true, by_script_ = true, left_out_ = false;
  bool filling_ = false, again_ = false;
  std::uint64_t now_ = 1'000, as_of_ = 0, since_ = 0;
};

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  Talk(In{data, size}).run();
  return 0;
}
