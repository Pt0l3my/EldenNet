#pragma once
// What the game's own page of goods is in order by, and what its thin lines are drawn by (O285: the player wants that
// page as it is), for a build that looks for places. Ours goes by leads (wares_order.hpp), and page_check.hpp says whether
// the page agrees. Where it doesn't, this tells what would: each place of the things' own rows is held against the order
// in which the page has them.
//
// Where the player sells, each sort of things begins a new row, and the cells to the last row's end stay empty. So two
// neighbours in one row are of one sort for certain, two with empty cells between them are of two, and two with the row's
// end between them may be either, and count for neither. Within a sort the number that it goes by never falls from one
// thing to the next; what the lines are drawn by is the same there, and another behind a line.
// On a merchant's page there are no lines. It opens with all kinds at once, one after the other, and each may begin its
// order anew: there two neighbours count where they stand on one shelf of ours (proto::WareTab).
//
// Pure; T6's. Each page's kind once a session, after the page has gone, so that it costs the game nothing while it is up.
// Of the rows nothing is kept, and a note has places and counts alone: no thing, no number of a row, no name.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "en/proto/snapshot.hpp"
#include "en/proto/wares_read.hpp"

namespace en::shell {

inline constexpr std::uint32_t kSortedRefs = 0x0800'0000;  // its questions' numbers have this bit, a shop's never
inline constexpr std::uint32_t kSortedLeast = 12;  // pairs that count, or no place is told
inline constexpr std::uint32_t kLinedLeast = 3;    // lines, likewise
inline constexpr std::size_t kSortedTold = 4;      // places, the best first
inline constexpr std::size_t kLinedTold = 4;

class PageOrder {
 public:
  // One kind of things on one page.
  struct Of {
    bool sells = false;
    std::uint8_t tab = 0;  // the page's own number of it
    proto::ItemKind thing{};
    friend bool operator==(const Of&, const Of&) = default;
  };
  // How a number runs along the page: in how many pairs it rises, and in how many it falls.
  struct Run {
    std::uint32_t rises = 0, falls = 0;
    friend bool operator==(const Run&, const Run&) = default;
  };
  struct Note {
    Of of;
    std::uint32_t things = 0;  // there, with their rows read
    std::uint32_t pairs = 0;   // of neighbours that count
    std::uint32_t lines = 0;   // of neighbours with a line between them
    Run by_order;              // the number that we go by (proto::WaresTold::order)
    Run by_number;             // the thing's own
    std::uint32_t group_off = 0;  // pairs and lines that the sort we have for a thing doesn't fit
    friend bool operator==(const Note&, const Note&) = default;
  };
  // A place that the page can be in order by: `wide` bytes of the row. `down`: the highest first.
  struct Sorted {
    Of of;
    std::uint32_t place = 0, wide = 0;
    Run run;
    bool down = false;
    friend bool operator==(const Sorted&, const Sorted&) = default;
  };
  // A byte that the lines can be drawn by, and the pairs and lines that it doesn't fit.
  struct Lined {
    Of of;
    std::uint32_t place = 0, off = 0;
    friend bool operator==(const Lined&, const Lined&) = default;
  };

  // The page that is up now, whose whole list is told; or none.
  void look(const proto::Ui* ui, bool sells);
  // One question at a time, for the game's thread, given out once; none while a page is up.
  [[nodiscard]] std::optional<proto::WaresAsk> ask();
  void told(const proto::WaresTold& told);

  [[nodiscard]] std::vector<Note> notes() { return std::exchange(notes_, {}); }
  [[nodiscard]] std::vector<Sorted> sorted() { return std::exchange(sorted_, {}); }
  [[nodiscard]] std::vector<Lined> lined() { return std::exchange(lined_, {}); }

 private:
  struct Page {
    bool sells = false;
    std::uint8_t tab = 0, across = 0;
    std::vector<std::uint32_t> cells;  // proto::page_thing, 0: empty
  };
  struct Row {
    std::optional<std::uint32_t> order, group;
    std::optional<proto::WareTab> shelf;
    std::vector<std::byte> bytes;
  };
  struct Pair {
    std::size_t a = 0, b = 0;  // of things_
    bool line = false;
  };
  void judge();
  void judge(proto::ItemKind kind);

  bool up_ = false;
  std::vector<Page> pages_;   // looked at, and not asked about yet
  std::optional<Page> page_;  // the one that is asked about
  std::set<std::pair<bool, std::uint8_t>> done_;
  bool waits_ = false;
  std::uint32_t ref_ = kSortedRefs;
  std::vector<std::uint32_t> things_;  // the page's, rising, none twice
  std::vector<std::optional<Row>> rows_;  // theirs, as far as asked for
  std::vector<Note> notes_;
  std::vector<Sorted> sorted_;
  std::vector<Lined> lined_;
};

}  // namespace en::shell
