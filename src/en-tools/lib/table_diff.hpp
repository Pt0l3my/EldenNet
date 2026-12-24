#pragma once

// Two tables of a build's places, compared (proposal 0005 §8, §9.7; ARCH §12.5's patch drill), and an old build's
// layout carried over to a new one. A table is a file of gal/layouts, or the draft a read round writes
// (lodestar-table.toml), which has places alone and names no build. Pure: text in, rows and text out. What it prints is
// our own labels and numbers, as the files hold them.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/expected.hpp"

namespace en::tools {

struct TableDiff {
  enum class What : std::uint8_t {
    Moved,    // a place in the image ([item.*]) elsewhere, as a patch moves it; a list of them, each found again
    Changed,  // another value
    Lost,     // in the old table alone
    Fresh,    // in the new table alone
  };
  struct Row {
    What what = What::Changed;
    std::string at;        // "item.characters.rva", "class.vitals.fields.hp.off"
    std::string was, is;   // as the files hold them; empty for the table that has none
    bool lead = false;     // the old table's word for it is lead: said, not counted
    std::int64_t by = 0;   // Moved: how far; of a list, the least,
    std::int64_t most = 0; // and the greatest
  };
  struct Count {
    std::size_t same = 0, moved = 0, changed = 0, lost = 0, fresh = 0;
  };
  struct Fewer {  // a place found again with fewer witnesses, on which the start-up check leans: said, not counted
    std::string at;  // "item.characters"
    std::size_t was = 0, is = 0;
  };

  std::string old_build, new_build;  // empty for a draft
  bool draft = false;                // the new one is a draft: only the places are compared
  bool same_build = false;           // a place that moved counts as a difference
  std::vector<Row> rows;             // all but the same ones, places first
  Count places;                      // each value of [item.*]
  Count sure;                        // every other value the old table confirms, or gives with no status at all
  Count leads;                       // every other value that is a lead there
  std::size_t unread = 0;            // of sure.same, those the new table has as leads: no round has read them there yet
  std::vector<Fewer> fewer;
  std::vector<std::string> absent;   // whole tables of the old one that the new one has nothing of

  // Whether the new table says what the old one is sure of: every place found, and no confirmed value changed or lost.
  [[nodiscard]] bool same() const noexcept {
    return places.changed + places.lost + sure.changed + sure.lost == 0 && (!same_build || places.moved == 0);
  }
};

// What the comparison leaves out, in either table: how a value was found, and the file's own story.
[[nodiscard]] proto::Expected<TableDiff, std::string> diff_tables(std::string_view old_text, std::string_view new_text,
                                                                  bool same_build);
// The comparison in lines, each ended: the head, a row each, the counts and the result.
[[nodiscard]] std::string describe(const TableDiff& d);

// The layout of a new build to begin with: the old build's, with its places ([provenance], [item.*]) taken from the
// draft a read round of the new build wrote, and everything else kept as a lead, for no round of this build has read
// it: each list of [fmg]'s item names is named in its `leads`, and the head names the tables that have no status to say
// so. The old file's story (its head, its probe_record, and the comments above what is left out) stays behind.
[[nodiscard]] proto::Expected<std::string, std::string> carry_layout(std::string_view old_text, std::string_view draft,
                                                                     std::string_view build);

}  // namespace en::tools
