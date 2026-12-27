#include "en/overlay/names.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "en/overlay/characters.hpp"
#include "en/overlay/samples.hpp"

namespace en::overlay {

using nlohmann::json;

namespace {

constexpr std::size_t kRowsMost = 1000, kAlsoMost = 16;  // GraceUI's own bounds of both (D508)

// A page's list, as its page shows it.
void put(json& rows, const json& list, std::string_view kind, std::string_view page) {
  if (!list.contains("rows")) return;
  for (const json& r : list["rows"]) {
    if (rows.size() >= kRowsMost) return;
    const std::string id = r.value("id", ""), name = r.value("name", "");
    if (id.empty() || name.empty()) continue;
    json row{{"id", std::string(kind) + id}, {"label", name}, {"page", page}, {"row", id}};
    if (r.contains("also")) {
      json also = r["also"];
      if (also.size() > kAlsoMost) also.erase(also.begin() + static_cast<std::ptrdiff_t>(kAlsoMost), also.end());
      row["also"] = std::move(also);
    }
    rows.push_back(std::move(row));
  }
}

}  // namespace

json names_body(const CharacterFacts* characters, const MemoryFacts* memory, const SampleFacts* samples) {
  json rows = json::array();
  put(rows, Characters::list_body(characters, memory), "named.", "characters.named");
  if (samples != nullptr) {
    // Without those whom the game has no name for: their list calls them all by the same words.
    SampleFacts named;
    for (const SampleFacts::Person& p : samples->people) {
      if (!p.name.empty()) named.people.push_back(p);
    }
    put(rows, samples_people_body(named), "voice.", "voice.samples");
  }
  return json{{"rows", std::move(rows)}};
}

}  // namespace en::overlay
