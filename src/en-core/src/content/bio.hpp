#pragma once
// The bio's fields that a persona's file and a character's share under the same names (O46; NPC §3.1, §4.5): their
// closed values, their caps, and what of them the record holds typed. Internal to en-core's content reader (content.cpp
// reads the personas, character.cpp the characters).
#include <array>
#include <string_view>

#include <toml.hpp>

#include "en/core/content.hpp"
#include "schema.hpp"

namespace en::core::bio {

using namespace schema;

inline constexpr std::array<std::string_view, 5> kRegisters = {"archaic-regal", "formal", "colloquial", "broken", "chant"};
inline constexpr std::array<std::string_view, 4> kPronouns = {"he", "she", "they", "it"};
inline constexpr std::array<std::string_view, 3> kNews = {"close", "plain", "eager"};
// The news that reaches it (proposal 0006 §4.1): a persona's by stage, a character's in its [awareness].
inline constexpr std::array<std::string_view, 3> kHears = {"all", "sky", "none"};
inline constexpr std::array<std::string_view, 2> kDrafted = {"hand", "assisted"};

// NPC §3.1's table, field by field.
// `what_they_are` and `allegiance` are the cards' two fields (O193): what it is, as a stranger sees it, in the first
// meeting's public part; whom it serves, as it would say it to a stranger, in its own prompts. A later truth is a
// `self` segment of its knowledge file behind a verified stage (proposal 0004 §3.2), never these fields.
inline constexpr std::array<Field, 4> kPublic = {text("summary", 60), text("appearance", 40), text("role", 20),
                                          text("what_they_are", 30)};
inline constexpr std::array<Field, 6> kPrivate = {
    text("personality", 80),
    text("honesty", 26),  // truthful | guarded | liar, then at most 25 words (checked below)
    text("claims", 80),
    list("seeks", 0, 3, 15),
    list("ties", 0, 4, 20),
    text("allegiance", 20),
};
// O193: the code-only tags, in the catalogue's words (identity/types.toml's [tags], checked by who.cpp); no prompt
// reads them. As a stranger would see it, as `what_they_are` is: a tag is shown on the pages that group characters.
inline constexpr std::array<Field, 2> kTags = {text("race", 0, 32), text("faction", 0, 32)};
inline constexpr std::array<Field, 2> kTic = {required(text("text", 12)), integer("max_per_conversation", 1, 2)};
inline constexpr Spec kTicSpec{kTic};
inline constexpr std::array<Field, 7> kVoice = {
    text("style", 26),            // how they speak, in place of their register's sentence
    list("examples", 0, 4, 14),   // lines of ours that show how they sound, each in another mood
    text("cadence", 60),
    text("diction", 40),
    text("deflection", 30),
    words1(list("openers", 0, 4)),
    tables("tics", 0, 3, &kTicSpec),
};
inline constexpr std::array<Field, 2> kCompanion = {text("skills", 60), text("beside", 40)};
inline constexpr Spec kPublicSpec{kPublic}, kPrivateSpec{kPrivate}, kTagsSpec{kTags}, kVoiceSpec{kVoice},
    kCompanionSpec{kCompanion};

// `tics` of a voice that passed its schema.
std::vector<Tic> read_tics(const toml::array& tics);

// The shared fields of a file that passed its schema, into the record: the names, the tags and the belongings, the
// register, the reply length, the address forms, the deflections and the voice; with the checks a schema cannot say
// (honesty's first word, a tag's form, PL12's provenance on shipped content that is not a test's).
void read_shared(const toml::table& t, const ContentFile& file, const PersonaRow& row, std::string_view index,
                 Persona& p, Errors& errors);

}  // namespace en::core::bio
