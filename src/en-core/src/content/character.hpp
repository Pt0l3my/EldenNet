#pragma once
// Character profiles (NPC §4.5; O43, O45, O46): the index `identity/characters.toml` and the bios
// `characters/<id>.toml`, read into the same rows and records as the personas (content.hpp). Internal to en-core.
#include <optional>
#include <string_view>
#include <vector>

#include <toml.hpp>

#include "en/core/content.hpp"
#include "schema.hpp"

namespace en::core {

// The index's rows, appended after the personas' in `rows`, held to §4.5's binding lint (PL2) against them: an id, an
// NpcParam row and an entity id name one profile, a character's never a persona's.
void read_character_index(const ContentFile& file, std::vector<PersonaRow>& rows, schema::Errors& errors);

// One bio as a persona's record: one stage ("base", awake, wherever the Tarnished is), its fields under the persona's
// names, and what a persona does not have in `Persona::character`.
[[nodiscard]] std::optional<Persona> read_character(const ContentFile& file, const PersonaRow& row,
                                                    schema::Errors& errors);
// The same of a table already read: a character's of the player's own (own.hpp), made from its file.
[[nodiscard]] std::optional<Persona> read_character(const toml::table& t, const ContentFile& file,
                                                    const PersonaRow& row, schema::Errors& errors);

// The `base` card's fields under a character's own (NPC §4.5, field precedence): what it knows, whom it serves, its
// ground, its register, its most words, its subjects, its instructions and its lines key by key, each where the bio
// sets none, and the card's lexicon beside its own. A card that does not read joins nothing: the cards' own reading says what is wrong with it.
void join_base(Persona& p, const ContentFile& card);

}  // namespace en::core
