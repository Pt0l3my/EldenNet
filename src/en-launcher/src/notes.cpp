// The tester's notes (notes.hpp).
#include "en/launcher/notes.hpp"

#include <algorithm>

#include "en/proto/watch.hpp"

namespace en::launcher {

namespace {

// The bytes of the UTF-8 letter that begins at `i`, or 0 where none does (a stray or cut sequence).
std::size_t letter_at(std::string_view s, std::size_t i) {
  const auto byte = [&](std::size_t k) { return static_cast<unsigned char>(s[k]); };
  const unsigned char first = byte(i);
  const std::size_t n = first < 0x80 ? 1 : first >= 0xC2 && first < 0xE0 ? 2 : (first & 0xF0) == 0xE0 ? 3
                        : first >= 0xF0 && first < 0xF5 ? 4 : 0;
  if (n == 0 || i + n > s.size()) return 0;
  for (std::size_t k = 1; k < n; ++k) {
    if ((byte(i + k) & 0xC0) != 0x80) return 0;
  }
  return n;
}

}  // namespace

std::string note_words(std::string_view typed) {
  std::string out;
  bool blank = false;
  for (std::size_t i = 0; i < typed.size();) {
    const std::size_t n = letter_at(typed, i);
    if (n == 0) {
      ++i;
      continue;
    }
    const auto c = static_cast<unsigned char>(typed[i]);
    if (n == 1 && (c <= 0x20 || c == 0x7F)) {
      blank = !out.empty();
      ++i;
      continue;
    }
    if (out.size() + (blank ? 1 : 0) + n > kNoteBytes) break;
    if (blank) out += ' ';
    blank = false;
    out.append(typed.substr(i, n));
    i += n;
  }
  return out;
}

bool NoteBook::judged(const std::vector<TaskRow>& rows) {
  bool added = false;
  for (std::size_t i = 0; i < rows.size(); ++i) {
    const TaskRow& r = rows[i];
    if (r.state != TaskState::Done || r.mark == 0) continue;
    if (r.gathered == proto::watch::kGathered) std::erase(open_, i + 1);
    if (r.gathered != proto::watch::kNotGathered || r.answer == Answer::Skipped) continue;
    if (std::find(asked_.begin(), asked_.end(), i + 1) != asked_.end()) continue;
    asked_.push_back(i + 1);
    open_.push_back(i + 1);
    added = true;
  }
  return added;
}

std::vector<NoteHook> parse_note_hook(std::string_view text) {
  std::vector<NoteHook> out;
  while (!text.empty()) {
    const std::string_view part = text.substr(0, text.find('|'));
    text.remove_prefix(std::min(text.size(), part.size() + 1));
    const std::size_t eq = part.find('=');
    if (eq == 0 || eq == std::string_view::npos || eq > 2) return {};
    NoteHook h;
    if (part.substr(0, eq) != "?") {
      for (const char c : part.substr(0, eq)) {
        if (c < '0' || c > '9') return {};
        h.step = h.step * 10 + static_cast<std::size_t>(c - '0');
      }
      if (h.step == 0) return {};
    }
    h.words = std::string(part.substr(eq + 1));
    out.push_back(std::move(h));
  }
  return out;
}

std::size_t NoteBook::asking() const noexcept { return open_.empty() ? 0 : open_.back(); }

bool NoteBook::keep(Note note) {
  note.words = note_words(note.words);
  if (note.words.empty() || notes_.size() >= kMostNotes) return false;
  if (note.about != 0) {
    std::erase(open_, note.about);
    // A step the tester has written about of their own accord is not asked about later.
    if (std::find(asked_.begin(), asked_.end(), note.about) == asked_.end()) asked_.push_back(note.about);
  }
  notes_.push_back(std::move(note));
  return true;
}

std::string NoteBook::text() const {
  std::string out =
      "Your notes of this run. Change or remove any line you do not want to send.\r\n"
      "The time is the launcher's log's, in milliseconds.\r\n";
  for (std::size_t i = 0; i < notes_.size(); ++i) {
    const Note& n = notes_[i];
    out += "\r\n" + std::to_string(i + 1) + ". ms=" + std::to_string(n.ms) + " step=" + std::to_string(n.during) +
           " about=" + std::to_string(n.about) + " picture=" + (n.pictured ? "1" : "0") + "\r\n" + n.words + "\r\n";
  }
  if (!open_.empty()) {
    out += "\r\nNot gathered, and no note about it: step";
    for (std::size_t i = 0; i < open_.size(); ++i) out += (i == 0 ? " " : ", ") + std::to_string(open_[i]);
    out += ".\r\n";
  }
  return out;
}

std::string note_line(const NoteBook& book, bool key_works, bool click) {
  if (!key_works && !click) return {};
  const std::string how = !click ? "press Scroll Lock" : key_works ? "press Scroll Lock, or click here" : "click here";
  if (const std::size_t step = book.asking()) {
    return "Step " + std::to_string(step) + " was not gathered. What was on the screen, and what did you do? When it is "
           "safe, " + how + " to answer.";
  }
  return "To write a note: " + how + ".";
}

std::string list_note_text() {
  return " Your notes and pictures stay on this PC. They go into the packed logs when you pack them.";
}

std::string note_heading(std::size_t about, bool wrong) {
  if (wrong) {
    return "Step " + std::to_string(about) + " went wrong. What happened, and what did you do? Enter keeps it, Escape "
           "goes on without words.";
  }
  if (about == 0) return "A note. Enter keeps it, Escape drops it.";
  return "Step " + std::to_string(about) + " was not gathered. What was on the screen, and what did you do? Enter keeps "
         "it, Escape drops it.";
}

std::string note_waits_text() { return "Your note waits. Press Scroll Lock to go on writing."; }

proto::steps::Typing typing_of(std::string heading, std::u16string_view text, const std::vector<std::size_t>& starts,
                               std::size_t from, std::size_t to, bool live) {
  namespace st = proto::steps;
  st::Typing out;
  out.heading = std::move(heading);
  out.live = live;
  const std::size_t n = std::max<std::size_t>(1, starts.size());
  const auto start = [&](std::size_t i) { return i < starts.size() ? std::min(starts[i], text.size()) : 0; };
  for (std::size_t i = 0; i < n; ++i) {
    std::size_t end = i + 1 < n ? std::max(start(i), start(i + 1)) : text.size();
    while (end > start(i) && (text[end - 1] == u'\r' || text[end - 1] == u'\n')) --end;
    std::string line;
    st::Place here{static_cast<std::uint32_t>(i), 0};
    const auto place = [&](std::size_t at) {  // the last line that starts at or before it, and its letters so far
      if (at == from) out.from = here;
      if (at == to) out.to = here;
    };
    for (std::size_t at = start(i); at < end;) {
      place(at);
      char32_t c = text[at++];
      if (c >= 0xD800 && c < 0xDC00 && at < end && text[at] >= 0xDC00 && text[at] < 0xE000) {
        c = 0x10000 + ((c - 0xD800) << 10) + (text[at++] - 0xDC00);
      } else if (c >= 0xD800 && c < 0xE000) {
        c = 0xFFFD;
      }
      if (c < 0x80) {
        line += static_cast<char>(c);
      } else if (c < 0x800) {
        line += static_cast<char>(0xC0 | (c >> 6));
        line += static_cast<char>(0x80 | (c & 0x3F));
      } else if (c < 0x10000) {
        line += static_cast<char>(0xE0 | (c >> 12));
        line += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        line += static_cast<char>(0x80 | (c & 0x3F));
      } else {
        line += static_cast<char>(0xF0 | (c >> 18));
        line += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
        line += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        line += static_cast<char>(0x80 | (c & 0x3F));
      }
      ++here.letter;
    }
    place(end);
    out.lines.push_back(std::move(line));
  }
  return out;
}

}  // namespace en::launcher
