#pragma once
// Whether a merchant's goods can be put in the game's own order (O285): the layout has a place in each kind's table where
// LIKELY the number stands that the game's windows sort by, and this finds out in play whether it can be that. Of each
// kind some kOrderRows rows are looked at, spread over its table, and sorted by that number. A number to sort by is there
// for most things and differs from thing to thing; and sorted by it, things of one sort stand together, far more than
// they would by chance. What sort a thing is of says another number, which has nothing to do with this one. Where that
// doesn't hold for a kind, its goods stay in the table's order, by themselves.
//
// Between two sorts of things the game's windows draw a thin line and begin a new row of them (seen in play on the
// player's own page for selling, 2027-01-01). LIKELY another number of each thing says where: no larger than a byte, and the
// same for those that stand together. No place is known for it, so a build that looks for places looks for that one too.
//
// Pure; T6's, once a session, in every build. Of the rows it keeps nothing, and a note has places and counts, and no
// number of a row.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "en/proto/wares_read.hpp"

namespace en::shell {

inline constexpr std::uint32_t kOrderRows = 64;   // of a kind's table
inline constexpr std::uint32_t kOrderLeast = 24;  // read, or nothing is said of it
inline constexpr std::uint32_t kOrderRefs = 0x4000'0000;  // its questions' numbers have this bit, a shop's never
inline constexpr std::size_t kOrderTold = 3;  // other places that could be it, the best first, where they are looked for
inline constexpr std::size_t kApartTold = 5;  // bytes that could be what the lines are drawn by, likewise

class WaresOrder {
 public:
  // The layout's place of a kind's number, or none for a kind that has none: not looked at, and never in order.
  using Places = std::array<std::optional<std::uint32_t>, proto::kItemKinds>;
  // `search`: every other place of the rows is looked at as well, for a build that finds out what stands where.
  WaresOrder(const Places& places, bool search) : places_(places), search_(search) {}

  struct Note {
    proto::ItemKind thing{};
    std::uint32_t place = 0;
    bool own = false;           // the layout's
    std::uint32_t rows = 0;     // read
    std::uint32_t held = 0;     // of them, with a number above 0 there
    std::uint32_t numbers = 0;  // different ones
    std::uint32_t sorts = 0;    // sorts of things among those
    std::uint32_t runs = 0;     // stretches of one sort, once they are in order: as many as sorts, if each stands together
    std::uint32_t chance = 0;   // and as many as there would be if the number had nothing to do with it
    std::uint32_t back = 0;     // neighbours then that the table has the other way round: 0, and it changes nothing
    bool holds = false;
    friend bool operator==(const Note&, const Note&) = default;
  };
  // A byte that is the same for things which stand together, once a kind is in order by its tabs and the number at `by`:
  // how many different ones there are, and in how many stretches. One of them in play LIKELY is the sort by which the kind's
  // tab was told, which shows that the count works.
  struct Apart {
    proto::ItemKind thing{};
    std::uint32_t by = 0, place = 0;
    std::uint32_t rows = 0, sorts = 0, runs = 0, chance = 0;
    friend bool operator==(const Apart&, const Apart&) = default;
  };
  // Of all kinds that hold, once: whether one number sorts across the tabs as well. The tabs in the order of their
  // middle numbers, and runs and chance as above, with the tabs for sorts.
  struct Across {
    std::vector<proto::WareTab> tabs;
    std::uint32_t kinds = 0, rows = 0, runs = 0, chance = 0;
  };

  [[nodiscard]] std::optional<proto::WaresAsk> ask() { return std::exchange(ask_, std::nullopt); }
  void told(const proto::WaresTold& told);
  // Goes on where nothing waits; true once it is through.
  bool step();
  // A kind whose goods can be put in order; each given out once.
  [[nodiscard]] std::vector<proto::ItemKind> held() { return std::exchange(held_, {}); }
  [[nodiscard]] std::vector<Note> notes() { return std::exchange(notes_, {}); }
  [[nodiscard]] std::vector<Apart> aparts() { return std::exchange(aparts_, {}); }
  [[nodiscard]] std::optional<Across> across() { return std::exchange(across_, std::nullopt); }

 private:
  struct Row {
    std::uint32_t row = 0;
    std::optional<std::uint32_t> order, group;
    std::optional<proto::WareTab> tab;
    std::vector<std::byte> bytes;  // where other places are looked for
  };
  struct Numbered {
    std::uint32_t number = 0, sort = 0, row = 0;
  };
  // Runs, sorts and what chance would give, of numbered things.
  static void count(std::vector<Numbered>& of, Note& out);
  [[nodiscard]] Note look(std::uint32_t place, bool own) const;
  void gather();
  void apart(std::uint32_t by, std::size_t bytes);
  void finish();

  Places places_;
  bool search_;
  std::size_t kind_ = 0;
  enum class Now : std::uint8_t { Begin, Rows, Over } now_ = Now::Begin;
  std::uint32_t ref_ = kOrderRefs;
  std::optional<proto::WaresAsk> ask_;
  std::vector<Row> rows_;
  std::vector<Numbered> all_;  // of the kinds that hold, with their tabs for sorts
  std::uint32_t kinds_ = 0;
  std::vector<proto::ItemKind> held_;
  std::vector<Note> notes_;
  std::vector<Apart> aparts_;
  std::optional<Across> across_;
};

}  // namespace en::shell
