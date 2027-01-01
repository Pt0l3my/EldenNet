#pragma once
// What a talk offers the player to choose from as the flags stand: the rows of the lists that it puts up, the answers of
// its questions, and what each leads to (proposal 0013 §25; O285, proposal 0024). The reader's own process answers with it.
//
// Where next_lines.hpp runs one way and halts at the first thing it doesn't know, this goes every way that may be taken.
// What the player settles by what they do, and what time does, may be either; what else isn't known marks all that hangs
// on it. A row that needs a flag the other way round than it stands isn't there at all. Flags that the script sets on its
// way don't count as set: what hangs on them is told once they are. Nor is a list gone through anew that comes up again
// after a choice: a row that hangs on that choice alone, and on no flag, isn't found.
//
// How a script runs, and which calls and questions do what, are the leads of next_lines.hpp and talk_leads.hpp.
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "en/dk/next_lines.hpp"

namespace en::dk {

struct TalkChoiceLimits {
  std::uint64_t max_work = 20'000'000;  // bytes of words worked out, and needs of ways held against one another
  std::uint32_t max_depth = 32;         // machines called by one another, and branches within branches
  std::size_t max_lists = 256;
  std::size_t max_rows = 1'024;  // on all of them, and as many calls that open something
  bool unseen = false;           // tells also of lists that are taken down again before any state asks about them
};

struct TalkChoices {
  // What choosing a row comes to first.
  enum class Leads : std::uint8_t {
    Unknown,
    Lines,    // somebody speaks
    List,     // a further list, or a question
    Leaves,   // the same as when the list is closed and nothing chosen
    Nothing,  // the talk ends or goes round without any of these
    Calls,    // the script asks the game for something else, such as a shop
  };
  struct Opens {  // a call of TalkNow::opens
    std::int32_t kind = 0;
    std::int64_t first = 0, last = 0;
    bool sure = false;
    friend bool operator==(const Opens&, const Opens&) = default;
  };
  struct Row {
    std::int64_t answer = 0;
    std::optional<std::int64_t> text;  // in memory alone, as a line's number
    bool sure = false;                 // all that is asked on one way to it is known and holds
    std::vector<std::int64_t> asks;    // else, by rising numbers, the questions on its ways that are no flag
    std::vector<Opens> opens;          // behind it, up to the next list
    Leads leads = Leads::Unknown;
    friend bool operator==(const Row&, const Row&) = default;
  };
  struct List {
    std::int64_t question = 0;  // what asks which was chosen
    // Where in the script it is put up: the same number for the same script, whatever the flags are. Two lists that have the
    // same are the same one, which comes up behind different answers.
    std::uint32_t mark = 0;
    bool box = false;           // TalkChoice::always: its rows have no text, and `says` is its own
    bool first = false;         // it may come up before anything was chosen
    std::optional<std::int64_t> says;
    std::vector<std::pair<std::uint32_t, std::int64_t>> under;  // behind which answer of which list: in `lists`, rising
    std::vector<Row> rows;                                      // one at least, in the order the script puts them up
    friend bool operator==(const List&, const List&) = default;
  };
  std::vector<List> lists;
  std::set<std::uint32_t> needs;  // the flags asked on the ways gone whose value isn't known
  bool unsaid = false;     // an answer, or what a call opens, whose number isn't known: it isn't told
  bool cut_short = false;  // a limit was met: something may be missing, or not sure though it is
  std::uint64_t work = 0;
};

// Of `now`, `says_*`, `if_bank`, `choices`, `passing`, `opens` and `common` are used, `flag`, and those `answers` that are
// known for good: a question that stands in both `answers` and `passing` is known.
[[nodiscard]] TalkChoices talk_choices(const Talk& talk, const TalkNow& now, const TalkChoiceLimits& limits = {});

}  // namespace en::dk
