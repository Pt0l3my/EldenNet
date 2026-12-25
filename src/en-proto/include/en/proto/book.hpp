#pragma once
// The encyclopedia (proposal 0015; O234): the records of the knowledge library as the player may read them on one
// journey, in plain data the core makes (Knowledge::book) and en-overlay's memory pages word (memory.hpp).
//
// - **Open, or not here.** A record none of whose lines is open is not in a Book, and neither is a link that leads to
//   one: absence is silent (SP5). Only with the whole book asked for (`encyclopedia.whole`, the player's own switch) do
//   the lines still to come stand here, each in `later` and never among those true now.
// - **The library's own text,** corrected in one place for the characters and the page alike. A line written to one
//   who is in the thing (`inside`) is never here, nor a condition, an audience, a reference or a review.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace en::proto {

struct BookLine {
  std::string text;
  bool told = false;  // the library holds it as rumour or belief alone: "what people say"

  friend bool operator==(const BookLine&, const BookLine&) = default;
};

struct BookLink {
  std::string id, title;  // another record's

  friend bool operator==(const BookLink&, const BookLink&) = default;
};

struct BookRecord {
  std::string id;     // "<kind>.<slug>"
  std::string kind;   // place | person | people | beast | power | custom | thing | material | event
  std::string title;
  std::vector<std::string> themes;   // the file's words
  std::vector<std::string> regions;  // by their names in regions.toml
  std::vector<BookLine> lines;       // open and true now, in the library's order
  std::vector<BookLine> later;       // the whole book's alone: those not open yet
  std::vector<BookLink> see;
  std::string person;                // the profile it tells of, when it is one person's
  // What that profile says of them stands among the lines (or the whole book was asked for). Until then the page may not
  // lead to them where the Characters list knows them by their look alone: the link would say whose look it is (SP5).
  bool person_open = false;

  friend bool operator==(const BookRecord&, const BookRecord&) = default;
};

// A record's number, for a page's addresses and its rows (SP9): an id is the file's own word and may say a name that the
// title keeps back. The same id gives the same number in every version, and the content's reader refuses two ids that
// would share one.
[[nodiscard]] constexpr std::uint32_t book_number(std::string_view id) noexcept {
  std::uint32_t h = 2166136261u;  // FNV-1a
  for (const char c : id) h = (h ^ static_cast<unsigned char>(c)) * 16777619u;
  return h;
}

// A text the record itself holds (a note of the book's own, or a person's profile), told by its id: the library's lines
// are "lore." and the file's words, a record's are its own id and a mark. A note tells what has happened, so once open
// it stays open on that journey, whatever the game does with the sign; a line of the library is about the land as it is
// now, and goes when that is over.
[[nodiscard]] constexpr bool book_note(std::string_view id) noexcept { return id.substr(0, 5) != "lore."; }

struct Book {
  std::vector<BookRecord> records;  // by kind, in the order above, then by title

  friend bool operator==(const Book&, const Book&) = default;
};

}  // namespace en::proto
