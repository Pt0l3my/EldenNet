#pragma once
// The one reader of `[belongs]` (proposal 0009 §2.1), for both files that may hold it: a persona file (content.cpp)
// and the knowledge file of a character with no persona file (units.cpp). Internal to en-core.
#include <array>
#include <string>

#include <toml.hpp>

#include "en/core/belongs.hpp"
#include "schema.hpp"

namespace en::core {

// The table's schema, laid into each file's own (`table("belongs", &kBelongsSpec)`).
inline constexpr std::array<schema::Field, 5> kAlsoFields = {
    schema::text("race", 0, 32), schema::text("faction", 0, 32), schema::text("kind", 0, 32),
    schema::list("when", 1, kCriteriaMax, 0, 400), schema::integer("spoiler", 0, 3)};
inline constexpr schema::Spec kAlsoSpec{kAlsoFields};
inline constexpr std::array<schema::Field, 5> kTieFields = {
    schema::required(schema::text("to", 0, 96)), schema::text("as", 0, 32), schema::list("when", 1, kCriteriaMax, 0, 400),
    schema::boolean("inside"), schema::integer("spoiler", 0, 3)};
inline constexpr schema::Spec kTieSpec{kTieFields};
inline constexpr std::array<schema::Field, 8> kBelongsFields = {
    schema::list("ground", 0, 8, 0, 32), schema::list("been", 0, 8, 0, 32), schema::list("heard", 0, 8, 0, 32),
    schema::list("kinds", 0, 12, 0, 32), schema::boolean("apart"), schema::list("without", 1, 8, 0, 96),
    schema::tables("also", 1, kAlsoMax, &kAlsoSpec), schema::tables("tie", 1, kTieMax, &kTieSpec)};
inline constexpr schema::Spec kBelongsSpec{kBelongsFields};

// A level's `when`, as written: ["true"] at the table's own line where it gives none.
[[nodiscard]] Criteria read_when(const toml::table& t);

// The table, which has passed kBelongsSpec, read from `file`: what can be checked within it (one of race, faction or
// kind to a membership; criteria to an involvement from inside; a role that is a slug). The regions, kinds, races,
// factions and entries it names are checked once the knowledge is built (units.cpp, Knowledge::build).
[[nodiscard]] Belongs read_belongs(const toml::table& bt, const std::string& file, schema::Errors& errors);

}  // namespace en::core
