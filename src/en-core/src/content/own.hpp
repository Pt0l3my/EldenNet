#pragma once
// The player's own characters (profile.hpp; NPC §4.5, §4.7; S15.1.c): their files read, checked and written, and made
// into a bio as EldenNet's own are. Internal to en-core.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/content.hpp"
#include "schema.hpp"

namespace en::core {

// What a bio needs and a player may leave out, in EldenNet's words (kOwnDefaultsPath).
struct OwnDefaults {
  std::string brief;
  std::vector<std::string> deflections;
};
[[nodiscard]] std::optional<OwnDefaults> read_own_defaults(const ContentFile& file, schema::Errors& errors);

// One file, held to its schema and caps (read_layer's, for a path of the player's own).
[[nodiscard]] std::optional<PersonaLayer> read_own(const ContentFile& file, const std::string& id,
                                                   std::vector<LayerFinding>& findings);
[[nodiscard]] std::string own_text(const PersonaLayer& layer);  // layer_text's, for the same

// The Tarnished's own bio, the same two (O46; profile.hpp).
[[nodiscard]] std::optional<PersonaLayer> read_tarnished(const ContentFile& file, std::vector<LayerFinding>& findings);
[[nodiscard]] std::string tarnished_text(const PersonaLayer& layer);

// The turns of the land somebody the player wrote may come to hear of: the world stages of the pack's own file
// (kWorldStagesPath) but those told through a tie alone (`reach = "linked"`), each with its spoiler level. Empty for a
// file that does not read, which the knowledge's own load refuses. `later` keeps its items of these alone.
struct OwnTurn {
  std::string id;
  std::uint8_t spoiler = 0;
};
[[nodiscard]] std::vector<OwnTurn> own_turns(const ContentFile& stages);

// The row and the record of one that read, as a character's (character.hpp).
struct OwnCharacter {
  PersonaRow row;
  Persona persona;
};
[[nodiscard]] std::optional<OwnCharacter> own_character(const PersonaLayer& layer, const OwnDefaults& defaults,
                                                        const ContentFile& file, std::span<const OwnTurn> turns);

}  // namespace en::core
