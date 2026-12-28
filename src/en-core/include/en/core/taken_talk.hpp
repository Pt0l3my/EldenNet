// The game's own talk, taken over (O267; proposal 0018 §3): the player talks to somebody with the game's own key, the
// game's talk runs on hidden, and the person says the same lines in their own words. This is the part that decides:
// what to ask the model for and when, which of the game's lines may be hidden, when the person's own version begins, is
// passed on or ends, and when everything is put back. It reads nothing of the game, writes nothing and asks nobody:
// what it sees comes in with every step, and what is to be done goes out as acts.
//
// - **Nothing is held back before the person's own version is there** (rules 1 and 2). A line is on the list to be
//   hidden only while a version of it is ready; its text and its voice go together, for there is one list. A passage
//   that the game reaches first is the game's: its line is seen and heard as made, and the rest is asked for anew,
//   further ahead after every such miss.
// - **Beforehand** (rules 3 and 4): the first passage when the Tarnished comes near, the next one once the one before
//   it is ready and the game has come to it, and at a choice one behind each answer.
// - **Nobody waits** (rule 5): a passage of ours is spoken to its end when the game's lines are over sooner, and begins
//   before the game comes to it when ours was over sooner. A choice made ends ours with its sentence.
//   But a person has one mouth: ours ends at once where the game says a line of its own, seen and heard, and never
//   begins over one.
// - **The list to be hidden is the whole of it, at every step** (rule 7). Whoever writes holds it for kTakenLeaseMs at
//   a time: when no step comes, for whatever reason, everything is put back.
// - **Hidden is what the one who writes says is hidden.** A line it holds back stays the game's, and with it all that
//   ours says for that passage. Where a row is lost in the middle of a passage, what stands behind it is asked for anew.
// - **A talk with a list or a question is taken over as any other:** both open by themselves after hidden lines, and the
//   answer counts (rounds 63 and 64; WHY§2095).
//
// The game's words are in memory alone, and gone with the talk.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "en/core/game_lines.hpp"

namespace en::core {

inline constexpr std::uint32_t kTakenLeaseMs = 1'000;
inline constexpr std::size_t kTakenAnswers = 4;  // passages asked for behind one choice, at most
inline constexpr std::size_t kTakenAhead = 2;    // of the person's versions made and not begun, at most
// A first passage made for somebody the Tarnished walked past stays good this long, so that walking to and fro before
// a merchant asks for it once.
inline constexpr std::uint64_t kTakenKeepMs = 120'000;

// What the reader knows of a talk: its lines from the talk's beginning, or from the last choice made, up to where the
// script halts, in order and each number once.
struct TalkAhead {
  struct Answer {
    std::int64_t answer = 0;
    std::string text;             // what the player says with it
    std::vector<GameLine> lines;  // behind it, up to the next halt

    friend bool operator==(const Answer&, const Answer&) = default;
  };
  std::uint32_t choices = 0;  // how many choices had been made in this talk when this was read
  std::vector<GameLine> lines;
  std::vector<Answer> answers;  // where it halts at a choice
  bool ends = false;            // the talk is over there: no choice, no list, and it waits for nothing

  friend bool operator==(const TalkAhead&, const TalkAhead&) = default;
};

// One look at the game.
struct TalkSeen {
  std::uint64_t now_ms = 0;
  bool allowed = false;  // the switch is on, the gate is open and there is no danger
  bool hides = true;     // the second switch: the game's lines are hidden
  // Whoever the offer to talk names, the talk is with, or was with while the Tarnished still stands by them, where
  // EldenNet speaks for them; 0: nobody.
  std::uint64_t person = 0;
  bool close_by = false;     // the Tarnished is near enough to talk to them
  bool talking = false;      // the game's talk with them runs
  std::uint32_t line = 0;    // the line the game says now; 0: none
  std::uint32_t choices = 0;           // choices made in this talk so far
  std::optional<std::int64_t> chosen;  // the last one's answer, where it is known
  bool key = false;                    // the game's key for the next line went down since the last look
  // The lines that were hidden in truth at the last look, so before the one that is said now was read; none: nobody
  // writes, and what would have been hidden counts as hidden.
  std::optional<std::span<const std::uint32_t>> held = {};
};

struct TakenAsk {  // ask the model for a passage in the person's own words
  std::uint32_t ref = 0;
  Passage matter;
  bool again = false;    // all of it was told before: the game says it again, and so do they, in few words
  std::string after;     // what they said just before, to go straight on from; empty: this opens the talk
  std::string answered;  // what the Tarnished has just answered; empty: nothing
};
struct TakenCancel {
  std::uint32_t ref = 0;
};
struct TakenSay {  // begin: the version of `ref`
  std::uint32_t ref = 0;
  std::string text;
};
struct TakenPass {  // the player hurries: on to the next page
  std::uint32_t ref = 0;
};
struct TakenEnd {  // stop saying it, with the sentence or at once
  std::uint32_t ref = 0;
  bool with_sentence = false;
};
struct TakenTold {  // the lines that the Tarnished has been told
  std::vector<std::uint32_t> lines;
};
// The game came to a passage, or to a line that is no passage's: for the log, in numbers alone.
struct TakenMet {
  std::uint32_t lines = 0;
  bool ours = false;           // a version was ready
  std::uint64_t early_ms = 0;  // by how much
};
using TakenAct = std::variant<TakenAsk, TakenCancel, TakenSay, TakenPass, TakenEnd, TakenTold, TakenMet>;

class TakenTalk {
 public:
  // One look; `ahead` where the reader knows the talk with this person, or null. `told`: the lines told in this journey.
  [[nodiscard]] std::vector<TakenAct> step(const TalkSeen& seen, const TalkAhead* ahead,
                                           std::span<const std::uint32_t> told = {});
  // The model's answer to an ask; empty: it failed, or the reply was refused.
  void answer(std::uint32_t ref, std::string text, std::uint64_t now_ms);
  // Ours has been spoken: to its end, or `spoken` of it.
  [[nodiscard]] std::vector<TakenAct> spoken(std::uint32_t ref, std::string_view said);

  // The game's lines that are to be hidden and silent now, both or neither.
  [[nodiscard]] const std::vector<std::uint32_t>& hidden() const noexcept { return hidden_; }
  // The same by the version that stands in for them, in the talk's order; without a line once the game is beyond them,
  // while ours is still said. Good until the next step.
  struct Covered {
    std::uint32_t ref = 0;
    std::span<const std::uint32_t> lines;
  };
  [[nodiscard]] const std::vector<Covered>& covered() const noexcept { return covered_; }
  [[nodiscard]] bool speaking() const noexcept { return saying_ != 0; }
  // The version that would be said next, once the game comes to it, while it is ready and stands behind no answer: what
  // takes time before it can be heard is made for this one alone.
  struct Next {
    std::uint32_t ref = 0;
    std::string_view text;
  };
  [[nodiscard]] std::optional<Next> next() const;

 private:
  enum class State : std::uint8_t { Asked, Ready, Failed, AsMade, Saying, Said };
  struct Part {
    std::uint32_t ref = 0;
    State state = State::Asked;
    std::optional<std::int64_t> answer;  // it stands behind this answer, not chosen yet
    std::vector<std::uint32_t> lines;    // of the game's, in order
    Passage matter;                      // what is to be told of them
    std::string words;                   // the person's version; as made, the game's own
    std::uint64_t ready_ms = 0;
    bool met = false;      // the game came to its first line
    bool passed = false;   // and went on beyond its last
    bool old = false;      // from before a choice, or of the talk before: being ended
    bool checked = true;   // the reader still says these lines
  };
  using Acts = std::vector<TakenAct>;

  void release(bool keep, std::uint64_t now_ms, Acts& out);
  void talk_begins(Acts& out);
  void talk_ends(Acts& out);
  void choose(const TalkSeen& seen, Acts& out);
  void hold_to(const TalkAhead& ahead, Acts& out);
  void meet(const TalkSeen& seen, const TalkAhead* ahead, Acts& out);
  void prepare(const TalkAhead& ahead, std::span<const std::uint32_t> told, Acts& out);
  void add(std::span<const GameLine> rest, const TalkAhead::Answer* behind, std::span<const std::uint32_t> told,
           Acts& out);
  // `beyond`: the game was past the lines of what is being said at the last look already.
  void speak(const TalkSeen& seen, bool beyond, Acts& out);
  void hide(const TalkSeen& seen);
  // Those of the talk's own road that `gone` names go, and what was asked for them is cancelled.
  template <class Gone>
  void drop(const Gone& gone, Acts& out);
  [[nodiscard]] Part* part(std::uint32_t ref);
  [[nodiscard]] Part* last();  // of the road since the last choice, those behind answers apart

  struct Kept {
    std::uint64_t person = 0;
    std::uint64_t since_ms = 0;
    Part part;
  };

  std::uint64_t person_ = 0;
  bool talking_ = false;
  std::uint32_t choices_ = 0;
  std::uint32_t line_ = 0;    // the one said at the last look
  std::uint32_t misses_ = 0;  // passages the game came to first, in this talk
  std::uint32_t refs_ = 0;
  std::uint32_t saying_ = 0;
  std::string before_;    // what was said last before the choice
  std::string answered_;  // and what the Tarnished chose
  std::vector<std::pair<std::int64_t, std::string>> offered_;
  std::vector<Part> parts_;  // in order; those behind answers last
  std::vector<std::uint32_t> hidden_;
  std::vector<Covered> covered_;
  std::optional<Kept> kept_;
  std::optional<Part> ending_;  // cut off by a release: what was said of it is still told
};

}  // namespace en::core
