// SPDX-License-Identifier: MIT
#pragma once
// Characters › NPC types' facts (en-overlay's types_page.hpp; PAGES §4.6.4; NPC §1.4), from the core's catalogue and the
// player's `[allow]`: each kind's own row, its types or its named characters, and last the locked Unknown row, each with
// what is set on it and what it inherits, from the same precedence the core decides by.
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/knowledge.hpp"
#include "en/core/npc_types.hpp"
#include "en/overlay/types_page.hpp"
#include "en/shell/settings.hpp"

namespace en::shell {

// A named character with a profile, by its id and its first-meeting name (SP3): a persona's slot is "persona:<id>", a
// character profile's "character:<id>" (NPC §4.5), and one of the player's own "mine:<id>" (S15.1.c).
struct NamedSlot {
  std::string persona;
  std::string name;
  core::LayerOf of = core::LayerOf::Persona;
};

[[nodiscard]] overlay::TypeFacts type_facts(const core::TypeTable& types, const core::AllowTable& player,
                                            std::span<const NamedSlot> named);

// The turns of the land a character of the player's own may be given a later truth for (ProfileRow::turns): those that
// this journey has seen, and any its file names already, whatever the journey (NPC §4.7).
[[nodiscard]] std::vector<std::pair<std::string, std::string>> turns_for(
    std::span<const core::Knowledge::LandTurn> land, const nlohmann::json& fields);

// The page's change of a row (`allow.<slot>`, its value the row's whole new set) as an edit; nullopt when the value is
// not a set the page writes.
[[nodiscard]] std::optional<SettingsEdit> allow_edit(const std::string& key, const nlohmann::json& set);

}  // namespace en::shell
