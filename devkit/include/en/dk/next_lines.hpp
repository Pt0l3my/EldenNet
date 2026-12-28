#pragma once
// The lines that a talk would say next (proposal 0013 §20; O256): one way through a talk script, with the flags as they
// stand, somebody near who opens the talk and hears it out. The reader's own process answers the dashboard with it (O267),
// and the library runs it to count why it stops on the game's own scripts (en/dk/talk_count.hpp).
//
// It says what comes next only while it knows: where a branch asks something that it has no answer to, or a step waits
// for what only the game or an event does, it halts there and says why. It never takes a way because that is the
// likely one. What it says is places in the script, and nothing is written: flags that the script sets on the way hold
// for the run alone.
//
// How a script runs is a lead, borne out by no game: every machine that is out looks at its branches once a step, the one
// that called before the one it called; the first branch that holds is taken; a machine that is called begins after the
// calls beside it; one whose caller goes on is dropped. A part (TalkParts) looks after the state that began it, and is
// dropped with a machine further out. A machine has one part out at a time: another that it begins comes in place of the
// first, and the same one goes on where it is.
#include <algorithm>
#include <compare>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "en/dk/talk.hpp"

namespace en::dk {

// Something a script asks the game that is no flag, by the question's number, and what it is answered with.
struct TalkAnswer {
  std::int64_t question = 0;
  std::int64_t with = 0;
  bool once = false;  // for what the player does, such as the talk's key: when it is asked again, the talk is over
  friend bool operator==(const TalkAnswer&, const TalkAnswer&) = default;
};

// Something a script asks that goes on by itself: how long it has been in the state it is in. When nothing else goes on,
// time passes until one of these is what it is waited for.
struct TalkClock {
  std::int64_t question = 0;
  double each_second = 1;  // 1 for one that counts seconds
};

// How the scripts let the player choose: calls put the answers up one by one, and later the script asks which was chosen.
// A list begun after that question was asked is another choice.
struct TalkChoice {
  std::int64_t question = 0;                 // what asks which was chosen
  std::int32_t offers_bank = 0, offers = 0;  // the call that puts an answer up: its number, then its text's
  std::int32_t clears = 0;                   // of the same bank, the call that takes them all down; 0: none is known
  std::vector<std::int64_t> always;          // the answers, where the call is one that asks and names none itself
};

// Parts of a script: machines that no call leads to, each known by its number. A call begins one, which goes on beside the
// state that began it; and in the part another call says that it is over. All of it a lead, borne out by counts (0013 §20.9).
struct TalkParts {
  std::int32_t begins = 0, over = 0;  // calls of the common bank, with the part's number; 0: none is known
  std::int64_t there = 0;             // the question whether the script has a part of the number that it is asked with
  std::int64_t last = 0;              // and the one for the number of the part that was over last
};

struct TalkNow {
  std::function<std::optional<bool>(std::uint32_t)> flag;  // whether it is set; none: not known
  std::vector<TalkAnswer> answers;
  std::vector<TalkAnswer> then;  // instead of those, once the player has done what is answered once
  double patience = 0;           // seconds from the beginning until they do it: before that it is answered with 0
  bool goes_on = false;          // asked for it once more, the answer is 0 and the run doesn't end there
  bool looks_aside = false;      // tell what would have led elsewhere (TalkSince::aside), and TalkSince::places
  bool looks_back = false;       // tell what became of each branch that was looked at since (TalkSince::looks and left)
  std::vector<TalkClock> clocks;
  std::int32_t says_bank = 0, says_kind = 0;  // the call that speaks: its first number is the line's
  // The bank whose calls are done only when their first number holds, and are else those of the common bank with the
  // numbers behind it; 0: none is known.
  std::int32_t if_bank = 0;
  std::vector<TalkChoice> choices;
  TalkParts parts;
  // For en/dk/talk_choices.hpp alone. Questions that the player settles by what they do, or that time does: near or far, the
  // key pressed or not, a line still said or over. And the calls of the common bank that open something with a first and a
  // last number, a shop's goods.
  std::vector<std::int64_t> passing;
  std::vector<std::int32_t> opens;
  std::vector<std::int32_t> common;  // calls of it that nearly every script has: they tell nothing about a choice
  // What the player answers, one choice after another; the first without one halts it. The run begins with the talk all
  // the same, so `flag` has to say what stood then: the talk may have changed some of them since.
  std::vector<std::int64_t> chosen;
};

struct NextLine {
  std::uint32_t call = 0;              // in talk.calls()
  std::optional<std::int64_t> number;  // for the caller alone, in memory: none where the script reckons it from
                                       // something that isn't known
  friend bool operator==(const NextLine&, const NextLine&) = default;
};

// An answer that the player may choose, in the order the script puts them up.
struct TalkOffer {
  std::int64_t answer = 0;
  std::uint32_t call = 0;            // in talk.calls()
  std::optional<std::int64_t> text;  // the number of what it says, as a line's: in memory alone
  friend bool operator==(const TalkOffer&, const TalkOffer&) = default;
};

enum class TalkHalt : std::uint8_t {
  Over,     // the first machine came to its end
  Again,    // it asks for what the player does once more: the talk that would be held now is over
  Round,    // it came to where it was before, with nothing changed since
  Waits,    // no branch holds, and nothing that the script does by itself changes that
  Asks,     // a branch asks something that there is no answer to: `asks` is the question's number
  Flag,     // a branch asks a flag whose value isn't known: `asks` is the flag
  Unclear,  // the script does what isn't read here, and what it does next isn't known: `asks` is a TalkUnclear, or the
            // byte (128 and more) of its words that something not known came from
  Odd,      // words that don't come out: `asks` is the byte at which they stop
  TooLong,  // more than a NextLineLimits allows: `asks` is a TalkBound
  Choice,  // it asks which answer was chosen, and none was given: `offered` are those on the list
};

enum class TalkBound : std::uint8_t { Steps = 1, Lines, Depth, Work, Offered };

enum class TalkUnclear : std::uint8_t {
  Words = 1,  // words that come to something not known, and nothing tells why
  Held,       // a branch held and led nowhere, and one after it holds too
  Astray,     // a way to a state that isn't of the same machine
  Empty,      // a machine without a state
  Flag,       // which flag is set, or to what, isn't known
  NoMachine,  // a call of a machine that isn't there
  Called,     // a machine called where none is looked for, or a second one at once
  Offer,      // an answer whose number isn't known
  Out,        // words that ask whether what a machine came back with is so, while it is still out
  Part,       // which part is begun, or over, isn't known
};

// One way in which a branch would have gone otherwise, as far as flags and answers go: what one that wasn't taken wants, or
// what would have kept the one that was from holding.
struct TalkAside {
  std::vector<std::pair<std::uint32_t, bool>> flags;  // the lowest first
  std::vector<TalkAnswer> answers;                    // of those that aren't so
  friend auto operator<=>(const TalkAside& a, const TalkAside& b) {
    if (const auto by = a.flags <=> b.flags; by != 0) return by;
    return std::lexicographical_compare_three_way(
        a.answers.begin(), a.answers.end(), b.answers.begin(), b.answers.end(), [](const TalkAnswer& x, const TalkAnswer& y) {
          return std::pair(x.question, x.with) <=> std::pair(y.question, y.with);
        });
  }
  friend bool operator==(const TalkAside&, const TalkAside&) = default;
};

// A state, with the numbers that its machine was handed.
struct TalkPlace {
  std::uint32_t state = Talk::kNone;
  std::vector<std::optional<std::int64_t>> given;
  friend auto operator<=>(const TalkPlace&, const TalkPlace&) = default;
};
// How a branch that was looked at came out, and how the machine stood that its state had called.
struct TalkLook {
  enum class Stands : std::uint8_t { None, Out, Back, Ended };
  std::uint32_t branch = Talk::kNone;  // in talk.branches()
  bool held = false;
  Stands stands = Stands::None;
  std::optional<std::int64_t> with;    // what that came back with, where it is known
};

// What a run went through once the player had done what is answered once.
struct TalkSince {
  std::uint32_t at = Talk::kNone;      // the state that asked for it; none: nothing of the kind was done
  std::vector<std::uint32_t> states;   // come to since, each once
  std::uint32_t lines = 0;             // said since
  std::set<TalkAside> aside;           // with TalkNow::looks_aside alone
  std::set<TalkPlace> places;          // likewise: where its machines stood then, and all that they came to since
  // With TalkNow::looks_back alone. The last look at each branch; and by which a place was left first, one of its own or of
  // a machine that had called its own, with the place of that one. None: its machine came back, or had no way on.
  std::map<std::pair<TalkPlace, std::uint32_t>, TalkLook> looks;
  std::map<TalkPlace, std::optional<std::pair<TalkPlace, TalkLook>>> left;
  std::map<std::pair<std::int32_t, std::int32_t>, std::uint32_t> done;  // calls, by bank and kind
  std::map<std::optional<std::int64_t>, std::uint32_t> back;            // what machines came back with
  std::set<std::int64_t> answered;     // questions
  double seconds = 0;
};

struct NextLines {
  std::vector<NextLine> lines;  // in order, as far as they are known
  TalkHalt why = TalkHalt::Over;
  std::uint32_t state = Talk::kNone;  // in talk.states(): where it halts
  std::vector<std::uint32_t> out;     // with Waits and Round, the states of all machines that are out, the first one's first
  std::vector<std::uint32_t> round;   // with Round alone: the states that it goes round in, each once
  std::int64_t asks = 0;
  double seconds = 0;  // that passed while nothing else went on
  std::vector<TalkOffer> offered;           // with Choice alone
  std::uint32_t choices = 0;                // how many of the answers given it came to
  std::uint32_t since = 0;                  // of `lines`, the first said after the last of these
  std::uint32_t steps = 0;                  // ways taken from one state to another
  std::uint64_t work = 0;                   // bytes of words worked out
  std::map<std::uint32_t, bool> set;        // the flags that the script set or cleared on the way
  std::set<std::int64_t> answered;          // the questions that an answer was given to
  std::map<std::pair<std::int32_t, std::int32_t>, std::uint32_t> passed;  // calls that aren't read, by bank and kind
  TalkSince since_then;
};

// What words ask, and what the answer is held against: for telling what a script wants before it does something.
enum class TalkHow : std::uint8_t {
  Otherwise,  // reckoned with, or held against something that isn't a number
  Same,
  NotSame,
  Above,
  AtLeast,
  Below,
  AtMost,
  Bare,  // held against nothing: where it stands for a condition, anything but 0 is so
};

// What is asked where a run stays: `out` and `round` as in NextLines. Each once, by rising questions, the machine called
// last before those that wait for one they called.
struct TalkStay {
  bool calling = false;        // in a machine that waits for another
  std::int64_t question = 0;
  TalkHow how = TalkHow::Bare;
  std::optional<double> with;  // none: held against nothing, or a number that isn't known
  std::uint32_t times = 1;     // so often, over different flags or places
  friend bool operator==(const TalkStay&, const TalkStay&) = default;
};
inline constexpr std::int64_t kAsksFlag = 15;  // the question whether a flag is set
[[nodiscard]] std::vector<TalkStay> asked_where_it_stays(const Talk& talk, std::span<const std::uint32_t> out,
                                                         std::span<const std::uint32_t> round);

struct NextLineLimits {
  std::uint32_t max_steps = 4'096;
  std::uint32_t max_lines = 256;
  std::uint32_t max_depth = 24;          // machines called by one another
  std::uint64_t max_work = 20'000'000;   // bytes of words worked out: well below a second
};

// Begins with the first machine that no other calls.
[[nodiscard]] NextLines next_lines(const Talk& talk, const TalkNow& now, const NextLineLimits& limits = {});

// The same, and behind the choice that it halts at the lines of each answer, up to the next choice or the end.
struct NextPassages {
  struct Behind {
    TalkOffer answer;
    NextLines then;          // from the talk's beginning
    std::uint32_t from = 0;  // of `then.lines`, the first behind the answer
  };
  NextLines first;
  std::vector<Behind> behind;  // one for each answer on the list; empty where it halts at anything else
};
// The limit on work holds for all of them together.
[[nodiscard]] NextPassages next_passages(const Talk& talk, const TalkNow& now, const NextLineLimits& limits = {});

}  // namespace en::dk
