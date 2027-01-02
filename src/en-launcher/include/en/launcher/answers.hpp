#pragma once
// What the tester says of each step on the panel (the owner's wish through Engine's K855, 2026-12-25): as expected,
// something went wrong, or skipped; the keys and small buttons for it; and the file that keeps the answers, a line as
// each step ends, so that a crash loses none. Pure: no window, no key, no clock.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "en/gal/job_file.hpp"
#include "en/launcher/tasks.hpp"
#include "en/proto/steps_view.hpp"

namespace en::launcher {

inline constexpr std::string_view kAnswersFile = "answers.jsonl";

// "expected", "wrong", "skipped"; "none" for a step nobody answers (a wait, the round's own, the end).
[[nodiscard]] const char* to_string(Answer a) noexcept;

// The file's lines, each one JSON object with its end. A run begins with its own line: the list's id, how many steps,
// the launcher's log's clock and, of a package's list, the list's sum and the answers of an earlier start that this one
// goes on from; then one line a step as it ends: `by` is what ended it (key, click, mark, time, round, end). The words
// of a note are never here (notes.hpp).
struct ListStart {
  std::string sum;              // of the list's own bytes; empty: a job's run, which never goes on
  std::vector<Answer> before;   // the steps already answered, from the first
};
[[nodiscard]] std::string answers_begin_line(std::string_view id, std::size_t steps, std::uint64_t ms,
                                             const ListStart& start = {});
[[nodiscard]] std::string answer_line(const TaskRow& row, std::size_t n, std::size_t of, std::string_view by,
                                      std::uint64_t ms, std::string_view save = {});
// The run's last line: how many steps were done when the game ended, and how it ended (the launcher's word for it).
[[nodiscard]] std::string answers_end_line(std::size_t done, std::size_t of, bool crashed, std::uint64_t ms);

// Where a package's list goes on (its tester quits, or the game crashes, with steps to do): the answers so far, read
// from the last start's file. Nothing when that start was of another list (its sum), or all its steps were done, or the
// file is not one of these: the list then begins at its first step. `steps`: the list's own, its end not counted.
[[nodiscard]] std::vector<Answer> answers_so_far(std::string_view text, std::string_view sum, std::size_t steps);

// Which of the small buttons under the panel's own the run offers, and whether each one's key is the launcher's.
struct MoreKeys {
  bool answers = false;                  // "wrong" and "skip": a job's run and a package's list of steps
  bool wrong_key = false, skip_key = false;
  // "Went wrong" is End, the number block's and the other one (the tester, 2027-01-01), in a job that only reads; F10 in
  // one that changes something, where End stops it, and beside a package's list of steps, whose texts name F10.
  bool wrong_end = false;
  bool picture = false, picture_key = false;
  bool move_key = false;  // the list to the screen's other side, in the game's own picture alone
  // The run's files into one for sending (the owner, 2026-12-27): F7 again, once nothing is left to do but to close the
  // game. `packs`: this run's files can be packed; `pack_asked`: they will be, when the game has closed.
  bool packs = false, pack_key = false, pack_asked = false;
};
enum class More : std::uint8_t { Wrong, Skip, Picture, Pack };
struct MoreButton {
  More what = More::Wrong;
  std::string text;
};
// Whether nothing is left to do but to close the game: from here on F7 packs, and moves the list no longer.
[[nodiscard]] bool at_end(const std::vector<TaskRow>& rows);
// What the list and the console say from the moment the tester's key was struck, in a job of the trials that write.
inline constexpr std::string_view kTrialStopped =
    "STOPPED by the End key: nothing is changed any more. Quit the game, then start this job again.";
// What the list says once the files are to be packed.
inline constexpr std::string_view kPackAsked = "Your files will be packed into one as soon as the game has closed.";
// The buttons as the panel shows them now: "wrong" and "skip" only while a step of the tester's is under way, and
// "pack" only once every one of them is done.
[[nodiscard]] std::vector<MoreButton> more_buttons(const MoreKeys& keys, const std::vector<TaskRow>& rows);

// The panel's first line: "EldenNet: step 3 of 9", or that all of them are done.
[[nodiscard]] std::string panel_title(const std::vector<TaskRow>& rows);
// What stands under a row: of the step under way its text; of a done one what was said of it, by the tester or the
// round; of a later one nothing, since the panel shows one step at a time.
[[nodiscard]] std::string row_text(const TaskRow& row);
// The panel's words for the game's own picture (steps_view.hpp; WHY§1984), where nothing can be clicked: each key by its
// name, and only a key that is the launcher's. Empty while the Pause key is not: the panel's button is then the one way
// to confirm a step, so the panel stays.
[[nodiscard]] proto::steps::View steps_view(const std::vector<TaskRow>& rows, std::string_view footer, bool pause,
                                            const MoreKeys& more, std::string note);

// The tests' hand (ELDENNET_TEST_ANSWERS), which no keyboard reaches under Wine: "2=wrong|3=skip|4=picture", each part
// once, as its step is under way. Text of another form gives no part.
struct AnswerHook {
  std::size_t step = 0;
  More what = More::Wrong;
};
[[nodiscard]] std::vector<AnswerHook> parse_answer_hook(std::string_view text);

// The list a play package carries beside the launcher: a start without an option takes it (a launcher with the probe
// option alone). One that cannot be read does not stop the game: `unread_list` stands in its place, with no step, and
// the panel says so. After a list's last step the panel stays for so many seconds.
inline constexpr std::string_view kListBeside = "steps.toml";
inline constexpr std::uint32_t kListStaysS = 60;
[[nodiscard]] en::gal::job::StepsFile unread_list();

// A package's list of steps (en-gal's read_steps) as the panel's tasks: each step's text says where, what to do, what
// should happen and about how long it takes.
[[nodiscard]] std::vector<Task> steps_tasks(const en::gal::job::StepsFile& file);

}  // namespace en::launcher
