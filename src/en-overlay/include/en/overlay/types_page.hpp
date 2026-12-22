// SPDX-License-Identifier: MIT
#pragma once
// Characters › NPC types (PAGES §4.6.4; DESIGN §7.6; O38): every kind and type of NPC and every named character's slot,
// and what each may do. The home of every allowance.
//
// - The list (`types.list`): each kind's own row, then its types or slots, from the start (G5), and last the locked
//   Unknown row. Labels and tags are our own words; a named character shows by its first-meeting name (SP3).
// - A row's member, `types/<key>`: its general profile (`items`) and a document for GraceUI's editor block (D217) with
//   what the row may do; `types.moments/<key>`, a second document, the moments it may react to. Each field is on, off
//   or not set here; left unset it shows what it inherits, and from where. `types.notes/<key>`, the third, is the
//   player's own notes on a kind with a card (characters.hpp's notes_body), and says why any other row takes none.
// - `allow.save` writes the fields of one document over the row's own set, `allow.reset` clears the row's. Both are
//   answered at once, and the change goes the way of any setting's (Space::take_changes), its key `allow.<slot>`.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace en::overlay {

inline constexpr std::string_view kTypesList = "types.list";
inline constexpr std::string_view kTypesFamily = "types";
inline constexpr std::string_view kMomentsFamily = "types.moments";
inline constexpr std::string_view kNotesFamily = "types.notes";

// One allowance of a row: what the player set on it, and what it would be without that.
struct TypeValue {
  std::string id;           // "dialogue", or a reaction's id
  std::optional<bool> own;  // set here; nullopt: inherited
  std::optional<bool> inherited;  // nullopt: it differs by type (a kind's row alone)
  std::string from;               // the row it is inherited from, by its name; empty: the shipped default
  bool shown = true;              // false: held for a save alone (it means nothing for this row, yet the file has it)

  bool operator==(const TypeValue&) const = default;
};

struct TypeRow {
  std::string key;   // "card.vulgar_militia": the topics' member, no colon
  std::string slot;  // "card:vulgar_militia": settings.toml's
  std::string name;  // our label, or a named character's first-meeting name
  std::string kind;  // the kind in our words
  std::string tags;  // our words, by commas; empty with none
  bool every = false;    // the kind's own row
  bool profile = false;  // a named character with a profile
  bool voiced = false;   // something gives it lines in this version
  bool locked = false;   // Unknown: nothing to set
  std::vector<TypeValue> may;
  std::vector<TypeValue> reactions;

  bool operator==(const TypeRow&) const = default;
};

struct TypeFacts {
  std::vector<TypeRow> rows;  // in the order the list shows them

  bool operator==(const TypeFacts&) const = default;
};

[[nodiscard]] nlohmann::json types_list_body(const TypeFacts* facts);
// `off_for_all`: the reactions whose own switch is off (Behaviour › Reactions), a gate apart from these: said on the
// row, never shown as a source.
[[nodiscard]] nlohmann::json types_member_body(const TypeFacts* facts, std::string_view key, bool moments,
                                               const std::vector<std::string>& off_for_all);

// A row that takes no notes of the player's: a document with no field, and why, in words.
[[nodiscard]] nlohmann::json types_no_notes_body(const TypeFacts* facts, std::string_view key);

[[nodiscard]] bool types_owns_topic(std::string_view topic) noexcept;
[[nodiscard]] bool types_owns_command(std::string_view name) noexcept;

// A command's outcome: an error code of GraceUI's with its words, or the row's whole new set for `allow.<slot>`: each
// allowance set, and `reactions`, a boolean when every moment reads alike or an object by id.
struct TypesResult {
  std::string error;
  std::string detail;
  std::string slot;
  nlohmann::json set = nlohmann::json::object();
};
[[nodiscard]] TypesResult types_command(std::string_view name, const nlohmann::json& args, const TypeFacts* facts);

}  // namespace en::overlay
