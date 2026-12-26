// The names the game shows (NPC §2.7 item 1; DESIGN §4.4, §4.5; PAGES SP3): a character's NpcParam row gives a name id,
// as a boss's bar gives its own, and the game's text tables the name, in the language the player plays in. The core
// asks for both through the game's queue (ResolveParams, then ResolveText) and reads the answers from the snapshots, so
// nothing here reads the game, and a name reaches the screen only for a row the snapshot has shown.
//
// - On screen alone: the hint, the chat box, the feed and the pages. A prompt keeps the record's own name
//   (`display_name_fallback`), so a character's runtime name never enters its own prompt (NPC §2.7 item 3), and no name
//   is stored or recorded.
// - Asked once for each row and kept for the session: the language is the game's launch's. An ask with no answer (the
//   group off, a load) is made again after kAgainMs, kTries times in all; then the row has no name, and the record's
//   stands. A row the game's table lacks is answered with no fields, and is known to be missing.
// - A row's name id is asked for by itself where no name is needed: the identity pack's check (pack_check.hpp).
// - A text is a name when it is printable, not blank and at most kMaxChars characters; any other is no name.
// - EldenNet's faces hold the Latin letters alone (GraceUI's ranges), and a right-to-left script would need shaping
//   too: a name in any other script (a Russian, Japanese or Arabic install's) is not `drawable`, and the record's own
//   English name stands on screen in its place (O26, O16; roadmap S16.1.d).
// - With no tables (a layout that has not found them yet) nothing is asked.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/gate.hpp"
#include "en/proto/command.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

// Where the game keeps the names, as the build's layout knows them; the shell gives it before the first step.
struct NameTables {
  std::vector<std::uint16_t> npc;            // the text tables of NPC names, in the order they are searched (ARCH §6.9)
  std::optional<std::uint8_t> npc_name_id;  // the name id's index among the fields the layout reads of an NpcParam row
  std::optional<std::uint8_t> npc_height{};  // likewise its height's: a float's 32 bits, in metres
  // Rows whose height we know from the game's own file, in whole centimetres. The place above is a lead until every one
  // of them reads so in the running game; with none, or with one that differs, no height is ever told.
  std::vector<std::pair<std::uint32_t, std::uint32_t>> known_heights{};
  std::array<std::vector<std::uint16_t>, proto::kItemKinds> items{};  // the items' tables, by proto::ItemKind, likewise

  [[nodiscard]] bool any() const noexcept { return !npc.empty() && npc_name_id.has_value(); }
  friend bool operator==(const NameTables&, const NameTables&) = default;
};

class NpcNames {
 public:
  static constexpr Mono kAgainMs = 5000;
  static constexpr int kTries = 3;
  static constexpr float kHeightLeastM = 0.3f, kHeightMostM = 30.0f;
  static constexpr std::size_t kMaxChars = 48;
  static constexpr std::size_t kMaxRows = 2048;  // rows known at once; past them no new one is asked. The identity
                                                 // check alone asks for every bound row of the roster, some hundreds

  void set_tables(NameTables t);
  // A row whose name is wanted: asked on the next step.
  void want(std::uint32_t param);
  // The same for its name id alone, with no text.
  void want_row(std::uint32_t param);
  // The same for a name id the game gave itself: a boss's bar's.
  void want_id(std::uint32_t name_id);
  // The answers of a fresh snapshot, then the asks that are due.
  void step(const proto::WorldSnapshot& s, Mono now, std::vector<proto::GameCommand>& out);
  // The row's name; empty while it is unknown and where the game has none.
  [[nodiscard]] std::string_view of_row(std::uint32_t param) const noexcept;
  // Whether that is so for good, for a row whose name was wanted: read, or given up. A row past kMaxRows never is.
  [[nodiscard]] bool settled(std::uint32_t param) const noexcept;
  [[nodiscard]] std::string_view of_id(std::uint32_t name_id) const noexcept;
  // The row's name id; empty while unknown.
  [[nodiscard]] std::optional<std::uint32_t> name_id_of(std::uint32_t param) const noexcept;
  // How tall the row's characters are, in metres; empty while unknown, where the number is no height, and until the
  // known rows have read as they should.
  [[nodiscard]] std::optional<float> height_of(std::uint32_t param) const noexcept;
  // What is known of a row: never asked or not answered yet, given up, missing from the game's table, or read.
  enum class Known : std::uint8_t { Waiting, NoAnswer, Missing, Read };
  [[nodiscard]] Known known(std::uint32_t param) const noexcept;
  // Whether the layout says where a row's height is: those near are asked for it then, ahead of their first words.
  [[nodiscard]] bool heights() const noexcept {
    return tables_.any() && tables_.npc_height.has_value() && !tables_.known_heights.empty();
  }
  // What the known rows came to: how many read as they should, of how many, once all have answered or were given up.
  struct Proof {
    std::size_t agree = 0, of = 0;
    [[nodiscard]] bool holds() const noexcept { return of != 0 && agree == of; }
  };
  [[nodiscard]] const std::optional<Proof>& proof() const noexcept { return proof_; }
  static constexpr float kHeightNearM = 40;
  // Whether the layout knows where the names are: else nothing is ever asked.
  [[nodiscard]] bool readable() const noexcept { return tables_.any(); }

  // Whether a text the game gave is a name to show.
  [[nodiscard]] static bool shows(std::string_view text) noexcept;
  // Whether every character of a name is one EldenNet's faces have: ASCII, Latin-1, Latin Extended-A and the general
  // punctuation that takes room (dashes, quotes, the ellipsis), never a mark that turns the text's direction.
  [[nodiscard]] static bool drawable(std::string_view name);

 private:
  friend class ItemNames;  // the same asks, at the same pace
  struct Ask {
    std::optional<Mono> at;  // the last one's time; empty before the first
    int tries = 0;
  };
  struct Row {
    Ask ask;
    bool named = false;         // its name is wanted, and not its id alone
    bool done = false;          // answered, or given up
    bool answered = false;
    bool missing = false;       // the game's table has no such row
    std::uint32_t name_id = 0;  // 0: the game gives it none
    float height = 0;           // metres; 0: not known
  };
  struct Text {
    Ask ask;
    std::size_t table = 0;  // the table asked now, an index of NameTables::npc
    bool done = false;
    std::string name;
  };
  // Whether an ask is due now, counting it; `gave_up` when its tries are spent.
  [[nodiscard]] static bool due(Ask& a, Mono now, bool& gave_up) noexcept;

  NameTables tables_;
  std::optional<Proof> proof_;           // of the heights
  std::map<std::uint32_t, Row> rows_;    // ordered: a replay asks in the same order (ARCH §2.4)
  std::map<std::uint32_t, Text> texts_;  // by name id
};

// The names of the game's items, by kind and by the item's own number (K465): asked only where one is wanted, and held
// where the characters' names are, in the engine's memory alone.
class ItemNames {
 public:
  static constexpr std::size_t kMaxItems = 512;  // known at once; past them no new one is asked

  void set_tables(const NameTables& t);
  // An item whose name is wanted: asked on the next step. A weapon's level is no part of its name's number.
  void want(proto::ItemKind kind, std::uint32_t number);
  // The answers of a fresh snapshot, then the asks that are due.
  void step(const proto::WorldSnapshot& s, Mono now, std::vector<proto::GameCommand>& out);
  // The item's name, as NpcNames::shows allows one; empty while it is unknown and where the game has none.
  [[nodiscard]] std::string_view of(proto::ItemKind kind, std::uint32_t number) const noexcept;
  // Whether the layout knows where this kind's names are: else nothing is ever asked.
  [[nodiscard]] bool readable(proto::ItemKind kind) const noexcept { return !tables_[static_cast<std::size_t>(kind)].empty(); }

 private:
  struct Text {
    NpcNames::Ask ask;
    std::size_t table = 0;  // the table asked now, an index of its kind's
    bool done = false;
    std::string name;
  };
  std::array<std::vector<std::uint16_t>, proto::kItemKinds> tables_;
  std::map<std::pair<proto::ItemKind, std::uint32_t>, Text> texts_;  // ordered, as NpcNames's are
};

}  // namespace en::core
