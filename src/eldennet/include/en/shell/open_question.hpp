#pragma once
// Which of a talk's lists or questions stands on the screen (O286; proposal 0024): the game tells how many lines the
// window of a talk has and what was chosen in it (Ui::talk_list, talk_question and talk_choice), the reader which lists
// the talk's script has and behind which answer each comes up (rows_read.hpp). This holds the two together, for the
// core to tell the player that there is a choice to be made, and in time to make it with their own words.
//
// - **By the way there.** Nothing was chosen yet: it is one the talk may begin with. An answer was: the one that comes
//   up behind it, or, once the words are said or the goods put away, that same list or one it lay behind.
// - **Or because no other can be it.** Where the way isn't known, since a choice went by unseen or the talk had begun
//   before it was read, it is told if of all the talk's lists one alone has so many lines.
// - **What isn't certain isn't told.** The lines that hold must be as many as those on the screen, by flags read since
// the
//   window came up; where two lists would do, or a line hangs on something nobody knows, the question has no answers. A
//   choice that none of its answers has shows that the wrong list was told: then nothing more is, until the talk is
//   over.
// - **As many as stand there now.** Should the window be seen before all its lines are there, or before its kind can be
//   read, what was told of it is taken back and looked for again.
// - **A yes or no may come in a list's window.** Nobody has seen one there (round 71's question there had words of its
// own
//   for answers). So it is told if the way leads to it and to no list that fits, and while one can stand there nothing
//   may be chosen from, a list of two lines neither.
// - **The way leads elsewhere:** the only list with so many lines is told, for the player to choose by hand, and no
// more:
//   something of the talk is otherwise than it was read.
// - **The talk is over** when the game offers one anew.
//
// Pure. The words are the game's: in memory alone.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/game_question.hpp"
#include "en/proto/snapshot.hpp"
#include "en/shell/rows_read.hpp"

namespace en::shell {

class OpenQuestion {
 public:
  static constexpr float kNearM = 8.0f;  // farther off, whom the offer named has been left
  static constexpr std::uint64_t kGoneMs = 300;  // a look or two that read no lines are no window gone

  // Its id is Ui::talk_window_number. Its answers are as many as the lines on the screen, in their order, or none: it
  // isn't known which it is. Whole is certain enough to choose from: the window's kind was read, no other list can stand
  // there, and the reader left nothing out. Then the number of lines tells of an entry that nobody can tell of otherwise,
  // and it is as sure as the rest: it stands there with as many lines as there are entries, and not with only as many as
  // hold. In one that isn't whole it isn't sure, and has no words.
  using Question = core::GameQuestion;
  using Answer = core::GameAnswer;
  // For the log, one for each window: numbers and fixed words.
  struct Note {
    std::string_view how;  // "first", "behind", "back" or "only", as above; or why none was told: "none" and "several"
                           // (of the lists can be it), "unsure", "late" (it went before that was known), "doubt"
    std::uint32_t list = 0, question = 0;  // the window's lines, read as the one kind and as the other
    std::uint32_t kind = 0;                // Ui::talk_class as it came up, 0: not read
    std::uint32_t lists = 0;               // the talk's
    std::uint32_t ms = 0;                  // until it was told
    bool box = false;                      // a yes or no was told: with `list` and no `question`, one in a list's window
    // What was chosen: "none" was seen, "left"; an answer of a list that it could be, "known", or of none of them,
    // "other"; "some", where it wasn't known which it is.
    std::string_view chose;
  };

  // Whose lists they are: another's, or nobody's, and all is forgotten.
  void want(std::optional<proto::ChrHandle> body);
  void look(const proto::WorldSnapshot& s, std::uint64_t now_ms);
  // The talk's lists at every look, by flags read at `as_of_ms` or later; `whole`: none was left out.
  void lists(const std::vector<TalkList>& lists, bool whole, std::uint64_t as_of_ms, std::uint64_t now_ms);
  // A window is up, and the lists were read before it came: the flags are to be looked at again.
  [[nodiscard]] bool waits() const noexcept { return open_ && !open_->fresh; }
  // The one that stands there now, without answers until it is known which it is.
  [[nodiscard]] const std::optional<Question>& now() const noexcept { return now_; }
  // The same for the core, whenever something of it is another than at the last call; nobody's once none stands there.
  [[nodiscard]] std::optional<Question> news();
  [[nodiscard]] std::vector<Note> notes() { return std::exchange(notes_, {}); }

 private:
  using Places = std::vector<std::size_t>;  // in lists_: it is one of these; none: nobody knows which it is

  struct Open {
    std::uint64_t since_ms = 0, seen_ms = 0;
    std::uint32_t number = 0;  // the snapshot's, of the window
    std::optional<proto::Ui::Lines> list, question;
    std::optional<proto::Ui::Window> kind;
    Places at;
    bool sure = false;   // that it is one of `at`
    bool fresh = false;  // the lists were read since it came up
    std::uint8_t fewer = 0;   // the lines of the last look, where they were fewer than before; 0: they weren't
    std::uint64_t at_ms = 0;  // the snapshot of the last look: the same one may be given several times
    Note note;
  };
  struct Before {  // the window before this one, in the same talk
    Places at;
    bool sure = false;
    std::optional<std::int64_t> answer;
  };

  void find(std::uint64_t now_ms);
  void seen_as(const proto::Ui& ui, std::uint64_t now_ms);
  void close(std::optional<std::uint32_t> choice);
  std::string_view chose(std::uint32_t choice);
  [[nodiscard]] bool fits(const TalkList& l) const;
  [[nodiscard]] bool in_list(const TalkList& l) const;
  [[nodiscard]] Places above(Places lists) const;
  [[nodiscard]] bool one(std::size_t a, std::size_t b) const;
  [[nodiscard]] Places again(const Places& was, const std::vector<TalkList>& in) const;

  std::optional<proto::ChrHandle> body_;
  std::optional<proto::ChrHandle> offered_, spoke_;  // whom the game offered a talk with last, and who spoke last
  std::vector<TalkList> lists_;
  bool whole_ = false;
  std::optional<std::uint64_t> as_of_ms_;  // none: nothing was read
  std::optional<Open> open_;
  std::optional<Before> before_;           // none: nothing was up yet in this talk
  std::optional<std::uint32_t> number_;    // of the last window seen, whosever
  bool pending_ = false;                   // the last window has gone, and its number is still to come
  bool doubt_ = false;
  std::optional<Question> now_;
  Question told_;  // by news()
  std::vector<Note> notes_;
};

}  // namespace en::shell
