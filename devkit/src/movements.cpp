#include "en/dk/movements.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <utility>

#include "en/dk/bnd4.hpp"
#include "en/dk/paths.hpp"
#include "movement_binders.hpp"

namespace en::dk {
namespace {

constexpr std::int32_t kFirstMovement = 1'000'000'000;  // what a file's number in the binder is past its own

class Search {
 public:
  Search(const GameFiles& files, std::uint16_t character, std::span<const std::uint32_t> wanted, Movements& out)
      : binders_(files, character), wanted_(wanted), out_(out) {
    for (const std::uint32_t n : wanted) {
      Movement& m = out_.found.emplace_back();
      m.number = n;
    }
  }

  std::optional<Fault> places() {
    const auto none = binders_.look();
    if (none && none->kind != FaultKind::NotFound) return none;
    out_.binders = static_cast<std::uint32_t>(binders_.there().size());
    for (const std::uint8_t p : binders_.there()) {
      out_.by_set += p >= kSplitMovements ? 1 : 0;
      out_.split += p > 0 && p < kSplitMovements ? 1 : 0;
    }
    return none;
  }

  void first() {
    each([this](const Binder::File& f, const std::string& name) {
      if (const auto number = movement_number(name)) {
        ++out_.files;
        out_.agree += f.id >= kFirstMovement && static_cast<std::uint32_t>(f.id - kFirstMovement) == *number;
        moves(f, *number);
      } else if (looks_like_movement_table(f.bytes)) {
        table(f, name);
      }
    }, true);
  }

  // Those that have another's movement, whose file may stand in a binder that was gone through before.
  void others() {
    std::map<std::uint32_t, std::optional<std::uint32_t>> lengths;
    for (const auto& [number, other] : takes_) lengths.emplace(other, std::nullopt);
    if (lengths.empty()) return;
    each([&](const Binder::File& f, const std::string& name) {
      const auto number = movement_number(name);
      const auto it = number ? lengths.find(*number) : lengths.end();
      if (it != lengths.end() && !it->second) it->second = length(f);
    }, false);
    for (Movement& m : out_.found) {
      const auto other = takes_.find(m.number);
      if (other == takes_.end()) continue;
      if (const auto lasts = lengths.at(other->second)) m.lasts = lasts, m.by_other = true;
    }
  }

 private:
  template <class Take>
  void each(const Take& take, bool count) {
    binders_.each(take, [&](const Fault& why) {
      if (count) ++out_.unread;
      if (count && !out_.why) out_.why = why;
    });
  }

  std::optional<std::uint32_t> length(const Binder::File& f) {
    ++out_.looked;
    const auto lasts = f.packed ? std::nullopt : movement_length(f.bytes);
    out_.silent += lasts ? 0 : 1;
    return lasts;
  }

  void moves(const Binder::File& f, std::uint32_t number) {
    for (Movement& m : out_.found) {
      if (m.number != number || (m.file && m.lasts)) continue;  // the same one may stand in several, finer and coarser
      m.file = true, m.lasts = length(f);
    }
  }

  void table(const Binder::File& f, const std::string& name) {
    ++out_.tables;
    const auto set = movement_table_set(name);
    const auto read = set ? read_movement_table(f.bytes, *set, wanted_)
                          : proto::Expected<MovementTable, Fault>(proto::Unexpected(Fault{FaultKind::Malformed}));
    if (!read) {
      ++out_.tables_amiss;
      return;
    }
    out_.entries += read->entries;
    for (const MovementTable::Of& e : read->found) {
      for (Movement& m : out_.found) {
        if (m.number != e.number || m.entry != Movement::Entry::None) continue;
        m.entry = e.entry;
        if (e.entry == Movement::Entry::Takes || e.entry == Movement::Entry::Another) takes_.emplace(e.number, e.other);
      }
    }
  }

  MovementBinders binders_;
  std::span<const std::uint32_t> wanted_;
  Movements& out_;
  std::map<std::uint32_t, std::uint32_t> takes_;
};

}  // namespace

proto::Expected<Movements, Fault> find_movements(const GameFiles& files, std::uint16_t character,
                                                 std::span<const std::uint32_t> wanted) {
  Movements out;
  Search search(files, character, wanted, out);
  if (auto none = search.places()) return proto::Unexpected(*none);
  search.first();
  search.others();
  return out;
}

}  // namespace en::dk
