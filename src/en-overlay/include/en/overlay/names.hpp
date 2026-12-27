#pragma once
// Whom the search at the top of the menu finds (GraceUI's `finds`, protocol 1.43, D508; the owner on prealpha.18: "that
// one doesn't find anything"). `names` has a row for each page that somebody is on, Characters › Named NPCs and Voice ›
// Voice samples: the name that their list shows there, what else they may be looked for by, which is searched and never
// drawn (O278), and the page and the row that a press opens. It holds nobody whom neither list has now (SP5), and is
// made only while the search is open.
#include <string_view>

#include <nlohmann/json.hpp>

namespace en::overlay {

struct CharacterFacts;
struct MemoryFacts;
struct SampleFacts;

inline constexpr std::string_view kNamesTopic = "search.people";

// Null facts: nobody of that page. The people of Named NPCs are the current journey's, as its list is at first.
[[nodiscard]] nlohmann::json names_body(const CharacterFacts* characters, const MemoryFacts* memory,
                                        const SampleFacts* samples);

}  // namespace en::overlay
