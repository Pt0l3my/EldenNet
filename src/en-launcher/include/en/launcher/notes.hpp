#pragma once
// The tester's notes (the owner's request, 2026-12-23): what the person at the game types while a job runs, and what
// the panel asks them when the round says that a step was not gathered. This is the book itself and its one file: no
// window, no key, no clock. The box is the Windows launcher's (win/probe/note.cpp), in a tree with the probe option.
//
// The words are the tester's own. They go into notes.txt in the run's folder and nowhere else: no line of a log, of the
// console, of the report or of job-runs.json carries them, only how many there are. The tester may change or remove any
// line before the folder is sent.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "en/launcher/tasks.hpp"
#include "en/proto/steps_view.hpp"

namespace en::launcher {

inline constexpr std::string_view kNotesFile = "notes.txt";
inline constexpr std::size_t kNoteLetters = 600;  // what the box takes, in the system's UTF-16 units
inline constexpr std::size_t kNoteBytes = 2400;   // and what is kept of it, in UTF-8
inline constexpr std::size_t kMostNotes = 200;    // in a run

struct Note {
  std::uint64_t ms = 0;      // when the key was pressed, by the launcher's log's own clock (its `t=`)
  std::size_t during = 0;    // the step under way then, 1 the first; 0 before the first and after the last
  std::size_t about = 0;     // the step the panel was asking about, 0 where it asked nothing
  bool pictured = false;     // a picture was taken as the key was pressed, under the same time
  std::string words;
};

class NoteBook {
 public:
  // The rows as they stand: a done step that the round says it did not gather is asked about, once each; a question
  // whose step the round has gathered after all is taken back. True: a question was added.
  bool judged(const std::vector<TaskRow>& rows);
  // The step the panel asks about: the latest one not answered, since it is the freshest in the tester's mind; 0 none.
  [[nodiscard]] std::size_t asking() const noexcept;
  // How many steps are still asked about.
  [[nodiscard]] std::size_t waiting() const noexcept { return open_.size(); }
  // Keeps a note, its words made one line. A note about a step settles that question. False: no word in it, or the book
  // is full; nothing is kept and the question stays.
  bool keep(Note note);
  [[nodiscard]] const std::vector<Note>& notes() const noexcept { return notes_; }
  // The file: a line to the tester, then each note, then the questions left open.
  [[nodiscard]] std::string text() const;

 private:
  std::vector<Note> notes_;
  std::vector<std::size_t> asked_;  // every step ever asked about
  std::vector<std::size_t> open_;   // and those not answered
};

// The tests' hand (ELDENNET_TEST_NOTE), which no keyboard reaches under Wine: "4=words|?=words|6=", each part once. A
// number: when that step is under way, the box is opened and the words are put into it. "?": the same at the first
// question. No words: the box is opened and dropped. Text of another form gives no part.
struct NoteHook {
  std::size_t step = 0;  // 0: at the first question
  std::string words;
};
[[nodiscard]] std::vector<NoteHook> parse_note_hook(std::string_view text);

// The words as they are kept: one line, no control character, no blank at either end, no blank run longer than one,
// whole UTF-8 letters up to `kNoteBytes`.
[[nodiscard]] std::string note_words(std::string_view typed);

// What the panel says under its tasks: the question while there is one, else how to write a note. `key_works`: the
// key is ours; else only a click on the line opens the box. `click`: there is something to click (none in the game's own
// picture; nothing is said there without the key).
[[nodiscard]] std::string note_line(const NoteBook& book, bool key_works, bool click = true);
// What stands after it once, beside the first step of a package's list: where notes and pictures go.
[[nodiscard]] std::string list_note_text();
// The box's own heading. `wrong`: the tester has just said that step `about` went wrong.
[[nodiscard]] std::string note_heading(std::size_t about, bool wrong = false);
// The same while another window has the keys: how to come back to it.
[[nodiscard]] std::string note_waits_text();

// The box as the list in the game's picture draws it (steps_view.hpp), from the launcher's own field: its text in the
// system's UTF-16, where each of the field's lines starts in it, and what is marked, the caret at `to`.
[[nodiscard]] proto::steps::Typing typing_of(std::string heading, std::u16string_view text,
                                             const std::vector<std::size_t>& starts, std::size_t from, std::size_t to,
                                             bool live);

}  // namespace en::launcher
