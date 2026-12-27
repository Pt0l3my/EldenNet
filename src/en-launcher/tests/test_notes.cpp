// The tester's notes (notes.hpp): what the panel asks, what is kept, and the one file they go to.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/launcher/notes.hpp"
#include "en/proto/watch.hpp"

using namespace en::launcher;
namespace w = en::proto::watch;

namespace {

TaskRow row(TaskState state, std::uint32_t mark, std::uint32_t gathered) {
  TaskRow r;
  r.title = "A step";
  r.state = state;
  r.mark = mark;
  r.gathered = gathered;
  return r;
}

Note note(std::uint64_t ms, std::size_t during, std::size_t about, std::string words) {
  Note n;
  n.ms = ms;
  n.during = during;
  n.about = about;
  n.words = std::move(words);
  return n;
}

}  // namespace

TEST_CASE("the panel asks about a step that was not gathered, once, and the latest first") {
  NoteBook book;
  std::vector<TaskRow> rows{row(TaskState::Done, 0, w::kGatherUntold), row(TaskState::Done, 1, w::kGathered),
                            row(TaskState::Done, 2, w::kGatherUntold), row(TaskState::Now, 3, w::kGatherUntold)};
  CHECK_FALSE(book.judged(rows));
  CHECK(book.asking() == 0);
  CHECK(note_line(book, true) == "To write a note: press Scroll Lock, or click here.");
  CHECK(note_line(book, false) == "To write a note: click here.");
  CHECK(note_line(book, true, false) == "To write a note: press Scroll Lock.");  // in the game's own picture
  CHECK(note_line(book, false, false).empty());
  CHECK((note_line(book, true) + list_note_text()).find("click here. Your notes and pictures stay on this PC.") != std::string::npos);

  rows[2].gathered = w::kNotGathered;
  CHECK(book.judged(rows));
  CHECK(book.asking() == 3);
  CHECK_FALSE(book.judged(rows));  // asked already
  CHECK(note_line(book, true).rfind("Step 3 was not gathered. What was on the screen, and what did you do?", 0) == 0);
  CHECK(note_heading(3).find("Step 3 was not gathered.") == 0);
  CHECK(note_heading(0) == "A note. Enter keeps it, Escape drops it.");

  // A verdict on a step still under way asks nothing: the round judges done steps alone.
  rows[3].gathered = w::kNotGathered;
  CHECK_FALSE(book.judged(rows));
  rows[3].state = TaskState::Done;
  CHECK(book.judged(rows));
  CHECK(book.waiting() == 2);
  CHECK(book.asking() == 4);

  // The answer to the later one brings the earlier back; no answer brings an answered one back.
  CHECK(book.keep(note(5'000, 4, 4, "A menu was open.")));
  CHECK(book.asking() == 3);
  CHECK_FALSE(book.judged(rows));
  CHECK(book.keep(note(6'000, 4, 3, "I ran past it.")));
  CHECK(book.asking() == 0);
}

TEST_CASE("a question is taken back when the round has gathered the step after all") {
  NoteBook book;
  std::vector<TaskRow> rows{row(TaskState::Done, 1, w::kNotGathered), row(TaskState::Done, 2, w::kNotGathered)};
  CHECK(book.judged(rows));
  CHECK(book.waiting() == 2);
  rows[1].gathered = w::kGathered;
  CHECK_FALSE(book.judged(rows));
  CHECK(book.asking() == 1);
  CHECK(book.text().find("step 1.") != std::string::npos);
}

TEST_CASE("the tests' hand: a step or the first question, and the words") {
  const auto hooks = parse_note_hook("4=By the gate.|?=I ran = past it|12=");
  REQUIRE(hooks.size() == 3);
  CHECK(hooks[0].step == 4);
  CHECK(hooks[0].words == "By the gate.");
  CHECK(hooks[1].step == 0);
  CHECK(hooks[1].words == "I ran = past it");
  CHECK(hooks[2].step == 12);
  CHECK(hooks[2].words.empty());
  for (const char* bad : {"", "words", "=words", "0=x", "x=y", "123=x", "4=a|b"}) CHECK(parse_note_hook(bad).empty());
}

TEST_CASE("an empty note is not kept and leaves the question") {
  NoteBook book;
  CHECK(book.judged({row(TaskState::Done, 1, w::kNotGathered)}));
  CHECK_FALSE(book.keep(note(1, 1, 1, " \t\r\n ")));
  CHECK(book.notes().empty());
  CHECK(book.asking() == 1);
  // A note of the tester's own, with no question on it, leaves the question too.
  CHECK(book.keep(note(2, 1, 0, "Something else.")));
  CHECK(book.asking() == 1);
}

TEST_CASE("the words are one line of whole letters") {
  CHECK(note_words("  one\r\ntwo\t three  ") == "one two three");
  CHECK(note_words("caf\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x90\x89") == "caf\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x90\x89");
  CHECK(note_words("a\x01\x7F" "b") == "a b");
  CHECK(note_words("a\xC3") == "a");              // cut in a letter
  CHECK(note_words("a\x80\xFF" "b") == "ab");     // bytes that begin none
  CHECK(note_words("\xC0\xAF") == "");            // an overlong form
  // Cut at a whole letter: the last one that would pass the limit is left out.
  std::string many;
  for (std::size_t i = 0; i < kNoteBytes; ++i) many += "\xC3\xA9";
  const std::string kept = note_words(many);
  CHECK(kept.size() == kNoteBytes);
  CHECK(note_words("x" + many).size() == kNoteBytes - 1);
}

TEST_CASE("the file: each note with its time, its step and what it is about, then what was left open") {
  NoteBook book;
  CHECK(book.text().find("Change or remove any line") != std::string::npos);
  CHECK(book.judged({row(TaskState::Done, 1, w::kNotGathered), row(TaskState::Done, 2, w::kNotGathered)}));
  Note first = note(98'372, 3, 2, "The place's name was already there.");
  first.pictured = true;
  CHECK(book.keep(first));
  CHECK(book.keep(note(120'000, 3, 0, "A second one.")));
  const std::string text = book.text();
  CHECK(text.find("\r\n1. ms=98372 step=3 about=2 picture=1\r\nThe place's name was already there.\r\n") !=
        std::string::npos);
  CHECK(text.find("\r\n2. ms=120000 step=3 about=0 picture=0\r\nA second one.\r\n") != std::string::npos);
  CHECK(text.find("Not gathered, and no note about it: step 1.\r\n") != std::string::npos);
}

TEST_CASE("the book has an end") {
  NoteBook book;
  for (std::size_t i = 0; i < kMostNotes; ++i) CHECK(book.keep(note(i, 1, 0, "x")));
  CHECK_FALSE(book.keep(note(9, 1, 0, "one more")));
  CHECK(book.notes().size() == kMostNotes);
}

TEST_CASE("the note as the list in the picture draws it: the field's lines, whole letters, the caret, what is marked") {
  namespace st = en::proto::steps;
  // No word yet: one empty line, the caret at its start.
  st::Typing t = typing_of("A note.", u"", {0}, 0, 0, true);
  CHECK(t.heading == "A note.");
  CHECK(t.lines == std::vector<std::string>{""});
  CHECK(t.from == st::Place{0, 0});
  CHECK(t.to == st::Place{0, 0});
  CHECK(t.live);
  CHECK(typing_of("A note.", u"", {}, 0, 0, false).lines.size() == 1);
  // The field broke it before "three"; a place at a line's start is that line's, not the end of the one before.
  t = typing_of("", u"one two three", {0, 8}, 4, 13, true);
  CHECK(t.lines == std::vector<std::string>{"one two ", "three"});
  CHECK(t.from == st::Place{0, 4});
  CHECK(t.to == st::Place{1, 5});
  CHECK(typing_of("", u"one two three", {0, 8}, 8, 8, true).to == st::Place{1, 0});
  // Lines of the tester's own (pasted) end before their marks, and an empty one stays.
  t = typing_of("", u"a\r\n\r\nb", {0, 3, 5}, 3, 6, true);
  CHECK(t.lines == std::vector<std::string>{"a", "", "b"});
  CHECK(t.from == st::Place{1, 0});
  CHECK(t.to == st::Place{2, 1});
  // Letters of more than one unit count once: an accent, a script of three bytes, a sign of two units.
  t = typing_of("", u"\u00E9\u3042\U0001F525x", {0}, 4, 5, true);
  CHECK(t.lines == std::vector<std::string>{"\xC3\xA9\xE3\x81\x82\xF0\x9F\x94\xA5" "x"});
  CHECK(t.from == st::Place{0, 3});
  CHECK(t.to == st::Place{0, 4});
  // Half a sign alone is a mark for a letter that isn't one, and starts past the end take nothing.
  CHECK(typing_of("", std::u16string(1, static_cast<char16_t>(0xD83D)), {0}, 0, 1, true).lines ==
        std::vector<std::string>{"\xEF\xBF\xBD"});
  CHECK(typing_of("", u"ab", {0, 9}, 9, 9, true).lines == std::vector<std::string>{"ab", ""});
}
