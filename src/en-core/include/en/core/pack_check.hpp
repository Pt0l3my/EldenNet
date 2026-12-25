#pragma once
// The identity pack's check (NPC §2.6; DESIGN §7.2): whether the characters EldenNet's files name are the ones this
// game's data holds. An overhaul may give a row to someone else; a persona bound to that row would then speak through
// a stranger. Each row that names its `expect_name_id` is held to the live row's name id (names.hpp).
//
// - A row that is missing, or whose name id is another, binds no one: the character is resolved as if the row were not
//   in the file (its entity id, then the cards).
// - A row not answered yet is held: its character is silent, and no card speaks for it. It takes under a second.
// - Where more than kMaxMissed of a persona's rows miss, and at least kMinChecked were checked, the data are another
//   game's: every persona is silent, and one notice says so. Under kMinChecked a miss tells of its own row alone, so
//   that one wrong id in the file never silences everybody. A character's rows count for themselves only (NPC §4.5).
// - A row with no answer (the group off) is not checked, and binds as it did: nothing read says it is wrong. The same
//   holds for the whole pack where the layout does not know the names yet.
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "en/core/names.hpp"

namespace en::core {

// A row of the identity files that names its name id.
struct CheckedRow {
  std::uint32_t param = 0;
  std::uint32_t expect_name_id = 0;
  bool character = false;  // a character profile's
  bool own = false;        // of the player's own (S15.1.c): a miss is of that profile alone

  friend bool operator==(const CheckedRow&, const CheckedRow&) = default;
};

struct PackCheck {
  static constexpr std::size_t kMinChecked = 5;
  static constexpr double kMaxMissed = 0.20;

  enum class State : std::uint8_t {
    Unchecked,  // nothing to check, or nothing could be
    Checking,   // some rows wait for their answers
    Ok,
    Failed,  // the personas are silent
  } state = State::Unchecked;
  std::size_t checked = 0;              // the personas' rows answered
  std::size_t missed = 0;               // those that miss
  std::vector<std::uint32_t> refused;  // rows that bind no one, in the file's order, characters' included
  std::vector<std::uint32_t> held;     // rows waiting for their answer
  std::vector<CheckedRow> own_refused;  // the player's own records whose row bears another name: they bind no one

  friend bool operator==(const PackCheck&, const PackCheck&) = default;
};

[[nodiscard]] PackCheck check_pack(std::span<const CheckedRow> rows, const NpcNames& names);
[[nodiscard]] std::string_view to_string(PackCheck::State s) noexcept;

// The notice of a failed pack, once.
inline constexpr std::string_view kPackFailed =
    "Named characters are silent: this game's data does not match what EldenNet knows of them.";

}  // namespace en::core
