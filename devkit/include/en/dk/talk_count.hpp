#pragma once
// What the game's talk scripts are made of, counted over all of them (0013 §20.9; DataPiler DP58): which calls and
// questions there are and what their numbers are, whose rows of the talk sheet are whose, and why the run of
// en/dk/next_lines.hpp stops. Counts and yes or no alone: no number of a line, no text and no script's number leaves
// here, and of a question's answer only whole numbers up to 100.
//
// The run needs answers to questions that aren't about a flag, and which these are isn't known. So they are looked for:
//
//   idle   each question gets the answer after which the scripts go on asking and say nothing new, and where none asks
//          on the one after which they say the least; then, for scripts that don't come to where the talk's key is asked
//          for, the answers that they were given are tried with one another
//   stirs  from there one answer at a time is changed: what makes a script speak, or ask something else, is what the
//          player does, or what is done to somebody
//   talks  with one such change the questions behind it get the answers after which most is said
//   seeks  where the talk's key was pressed and a script comes back to asking for it without a line, the flags are looked
//          for with which it says one; and where flags alone don't do, a question's answer with them
//   near   where none are found, the place nearest to a line that its runs come to, and what keeps them from going on
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "en/dk/next_lines.hpp"
#include "en/dk/talk.hpp"
#include "en/dk/talk_leads.hpp"

namespace en::dk {

struct TalkToCount {
  std::uint32_t number = 0;     // each once: a script that lies on several maps is counted once
  const Talk* talk = nullptr;
};

struct PersonsTalk {
  std::uint32_t person = 0, talk = 0;  // by the caller's own number, and by the talk's
};

struct TalkCountAsk {
  std::span<const std::int32_t> rows;   // the talk sheet's, the lowest first and each once
  std::span<const std::int32_t> texts;  // the texts that a talk's answers may have, likewise
  TalkNow leads;                        // what speaks and what offers a choice: the flags aren't looked at, and the
                                        // answers are those that somebody idle gets: the search begins with them
  std::vector<std::pair<std::uint32_t, bool>> fixed;  // flags that LIKELY never change
  std::span<const PersonsTalk> people;
};

// The rows of the talk sheet that each talk speaks: a call names a row, and those that follow it without a gap are LIKELY
// spoken with it.
struct SpokenRows {
  std::map<std::uint32_t, std::vector<std::int32_t>> of;  // by the talk's number; the lowest first, each once
  std::uint32_t starts = 0;                               // different rows that a call names, and that there are
  std::uint32_t no_row = 0;                               // different numbers that a call names and that are no row
  std::uint32_t unknown = 0;                              // talks with a call whose row isn't known
  std::uint32_t within = 0;                               // of `starts`, those that lie in the run of another
  std::array<std::uint32_t, 11> runs{};                   // how many are 1, 2 ... 10 rows long, and longer
};
[[nodiscard]] SpokenRows spoken_rows(std::span<const TalkToCount> talks, std::span<const std::int32_t> rows,
                                     const TalkNow& leads);

struct TalkCount {
  struct Kind {  // of calls
    std::int32_t bank = 0, kind = 0;
    std::uint32_t scripts = 0, times = 0, least = 0, most = 0;  // numbers that it takes
  };
  struct Number {  // one of a kind's numbers
    std::int32_t bank = 0, kind = 0;
    std::uint32_t place = 0;                         // from 1
    std::uint32_t known = 0, unknown = 0;            // different ones, over each script; scripts with one that isn't known
    std::uint32_t rows = 0, texts = 0, small = 0;    // of the known, those that are such; up to 100
    std::uint32_t parts = 0;                         // and numbers of a machine that no call leads to, but the first
  };
  struct Question {
    std::int64_t question = 0;
    std::uint32_t scripts = 0, least = 0, most = 0;  // numbers that it is asked with
    std::uint32_t before = 0;                        // scripts with a run that says a line and was asked it
  };
  struct Compared {
    std::int64_t question = 0;
    std::int32_t with = 0;  // up to 100; kPart stands for all with a part behind the point, kLarger for all others
    std::uint32_t scripts = 0;
  };
  static constexpr std::int32_t kLarger = -1, kPart = -2;
  struct Fit {  // whether a question asks what was chosen: is it compared with the numbers of the answers offered?
    std::uint32_t choice = 0;  // in the leads
    std::int64_t question = 0;
    std::uint32_t scripts = 0, compared = 0, offered = 0;  // numbers, over each script; of them, those of an answer
  };
  struct Answer {  // one that was tried
    std::uint32_t stir = 0;  // 0 while idle, else which of `stirs` it follows, from 1
    std::uint32_t turn = 0;  // of the question, from 1
    std::int64_t question = 0;
    std::int32_t with = 0;
    std::uint32_t runs = 0, lines = 0, on = 0;  // stopped at the question; those that say more then, and that ask on
    bool taken = false;
  };
  struct Stir {
    std::int64_t question = 0;
    std::int32_t with = 0;
    std::uint32_t asked = 0, scripts = 0, lines = 0;  // scripts that ask it while idle, and that say more; how many
    std::uint32_t followed = 0;                       // its turn among those followed on, from 1; 0: it isn't
    std::uint32_t on = 0;                             // scripts that ask then what they didn't ask while idle
  };
  // The stir's number for what lies behind the first choice, once the talk's key is pressed (or else after the stir that
  // most scripts answer to): one run for each answer, and only the lines behind it count.
  static constexpr std::uint32_t kBehind = 100;
  struct Settled {  // the answer that a question has while idle
    std::int64_t question = 0;
    std::int32_t with = 0;
    std::uint32_t scripts = 0;  // that ask it then
    bool changed = false;       // it is another one than it had alone
  };
  // What the scripts ask where they stay: the states of those that wait or go round and never came to the talk's key
  // while idle, or say no line after a stir. Every way of the flags together.
  struct Stays {
    std::uint32_t stir = 0;
    std::uint32_t calling = 0;    // 0 in the machine that was called last, 1 in one that waits for another, kSince
    std::int64_t question = 0;
    std::int32_t with = 0;        // as in Compared; kOther: a number that isn't known, or none
    std::array<std::uint32_t, 5> scripts{};  // held to be the same, another, above or at least, below or at most, else
  };
  static constexpr std::int32_t kOther = -3;
  // Of Stays: what is asked on the way from the talk's key back to where it is asked for again, without a line.
  static constexpr std::uint32_t kSince = 2;
  struct Done {  // a kind of call that is done on that way; the bank of machines has the kind 0 alone
    std::int32_t bank = 0, kind = 0;
    std::uint32_t scripts = 0;
  };
  // What came of looking for a line behind the talk's key, in the scripts that said none.
  struct Sought {
    enum class What : std::uint8_t {
      Silent,   // n: scripts, runs, those given up before all was tried
      Variant,  // of: 1 the key pressed later, 2 asked for again without an end; n: scripts that say a line then
      Answers,  // of: how many answers were changed, 3 for more, and 4 where one of them is how somebody fares (gone off,
                // dead, struck, their health, why a talk is broken off), so that the line LIKELY isn't the talk's; n:
                // scripts, those that say one line, 2 to 5, more
      Flags,    // of: how many flags were, 8 for more; n: scripts
      Answer,   // of: the question, what it was changed to; n: scripts, those where it was the only one
      Then,     // of: why the run halts behind the line, the question as in Halt; n: scripts
    };
    What what = What::Silent;
    std::int64_t of = 0;
    std::int64_t with = 0;
    std::array<std::uint32_t, 4> n{};
  };
  // Of the same scripts, the place nearest to a line that a run came to: in steps on a map of all ways through the script,
  // where only what can't be for somebody near and well is shut.
  struct Near {
    enum class What : std::uint8_t {
      Steps,    // of: how many are left, 9 for more, kNoWay where none leads to a line; with: what is shut on the map: 0 also
                // what flags rule out that never change, 1 how somebody fares alone, 2 words that never come out, 3 nothing: the
                // first that has a way
      On,       // a question that a branch asks by which it would be nearer; n: scripts, and those where the branch held,
                // where it didn't, and where it wasn't looked at
      Own,      // one that the branch asks that was taken there instead; n: scripts
      Callers,  // or that a machine took that had called this one
      Else,     // of: 1 its machine came back there, 2 it was still there at the end; n: scripts
      Stood,    // of: what the machine called there had come back with when a branch of On was looked at, up to 100; kLarger;
                // kOther: it isn't known, or it had none; kStillOut; n: scripts
      Calls,    // of: the bank of a call that is done there, with: its kind, 0 for machines; n: scripts
    };
    What what = What::Steps;
    bool sought = false;    // of all runs with other flags and answers, and not of the one with those that stand
    std::int64_t of = 0;    // for On, Own and Callers the question; kCalled: how the machine called stands; kNothing
    std::uint32_t how = 0;  // likewise, as the places of Stays::scripts
    std::int32_t with = 0;  // likewise, as in Stays
    std::array<std::uint32_t, 4> n{};
  };
  static constexpr std::int64_t kNoWay = 10, kCalled = -1, kNothing = -2, kStillOut = -4;
  struct Halt {
    std::uint32_t stir = 0, flags = 0;
    TalkHalt why = TalkHalt::Over;
    std::int64_t question = 0;  // with Asks, Again and Choice; with Unclear, Odd and TooLong what TalkHalt tells of
    std::uint32_t scripts = 0, spoke = 0;
  };
  struct Said {
    std::uint32_t stir = 0, flags = 0;
    std::uint32_t none = 0, one = 0, few = 0, many = 0;  // scripts that say no line, 1, 2 to 5, and more
  };
  enum class Own : std::uint8_t { NoTalk, NoRow, No, Persons, Yes };  // Persons: shared with talks of the same person alone

  std::uint32_t scripts = 0, calls = 0;
  std::uint32_t lost = 0;  // calls of a machine that isn't there
  std::vector<Kind> kinds;
  std::vector<Number> numbers;
  std::vector<Question> questions;
  std::vector<Compared> compared;
  std::vector<Fit> fits;
  SpokenRows spoken;           // `of` is empty
  std::uint32_t rows = 0;      // in the sheet
  std::uint32_t silent = 0;    // of them, those that no call leads to
  std::uint32_t shared = 0;    // and those that more than one talk speaks
  std::vector<Own> people;     // as they were asked after
  std::vector<Answer> answers;
  std::vector<Stir> stirs;
  std::vector<Settled> settled;
  std::vector<Stays> stays;
  std::vector<Halt> halts;
  std::vector<Said> said;
  std::vector<Done> done;
  std::vector<Sought> sought;
  std::vector<Near> near;
  std::uint64_t work = 0;
  bool cut_short = false;  // of the answers looked for
};

// How the flags stand in a run: all clear, all set, every second set, one in eight, another one in eight, seven in eight;
// and all clear with those that never change among them.
inline constexpr std::uint32_t kTalkFlagWays = 7;

struct TalkCountLimits {
  std::uint32_t max_questions = 100;       // that an answer is looked for, each time
  std::uint32_t max_followed = 5;          // stirs
  std::uint32_t max_together = 4'000;      // answers tried with one another, each time
  std::uint32_t max_sought = 2'000;        // runs for a line behind the talk's key, of each script
  std::uint64_t max_run = 2'000'000;       // bytes of words that one run works out
  std::uint64_t max_work = 6'000'000'000;  // and all runs together: at most a minute
  std::uint64_t max_seek = 6'000'000'000;  // and once more, for the lines behind the talk's key: the same for each script
};

[[nodiscard]] TalkCount count_talks(std::span<const TalkToCount> talks, const TalkCountAsk& ask,
                                    const TalkCountLimits& limits = {});

}  // namespace en::dk
