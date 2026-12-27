// Whom the search at the top of the menu finds (names.hpp): a row for each page that somebody is on.
#include <doctest.h>

#include <algorithm>
#include <set>
#include <string>

#include "characters_fixture.hpp"
#include "en/overlay/names.hpp"
#include "en/overlay/space.hpp"
#include "samples_fixture.hpp"

using namespace en::overlay;
using nlohmann::json;

namespace {

const json* row_of(const json& body, std::string_view id) {
  const json& rows = body["rows"];
  const auto it = std::find_if(rows.begin(), rows.end(), [&](const json& r) { return r["id"] == json(id); });
  return it == rows.end() ? nullptr : &*it;
}

}  // namespace

TEST_CASE("names: everybody on the two lists, by the name each shows, with the page and the row a press opens") {
  const SampleFacts voices = test::files_world();
  const CharacterFacts* const people = test::characters_fixture("world");
  const json body = names_body(people, nullptr, &voices);

  const json* const keeper = row_of(body, "voice.lantern_keeper");
  REQUIRE(keeper != nullptr);
  CHECK((*keeper)["label"] == "Lantern-Keeper");
  CHECK((*keeper)["also"] == json::array({"Oswin", "keeper of the lantern"}));
  CHECK((*keeper)["page"] == "voice.samples");
  CHECK((*keeper)["row"] == "lantern_keeper");
  CHECK(row_of(body, "voice.you") != nullptr);

  // As many as the two lists have, but for the one the game has no name for.
  const json named = Characters::list_body(people), heard = samples_people_body(voices);
  CHECK(body["rows"].size() == named["rows"].size() + heard["rows"].size() - 1);
  CHECK(row_of(body, "voice.speaker-70") != nullptr);
  CHECK(row_of(body, "voice.speaker-71") == nullptr);
  std::set<std::string> ids;
  for (const json& r : body["rows"]) ids.insert(r["id"].get<std::string>());
  CHECK(ids.size() == body["rows"].size());  // one person on two pages is two rows
  for (const json& r : named["rows"]) {
    const json* const found = row_of(body, "named." + r["id"].get<std::string>());
    REQUIRE(found != nullptr);
    CHECK((*found)["label"] == r["name"]);
    CHECK((*found)["page"] == "characters.named");
    CHECK((*found)["row"] == r["id"]);
    CHECK(found->contains("also") == r.contains("also"));
  }
}

TEST_CASE("names: nobody where neither list has anybody, and no more than GraceUI takes") {
  CHECK(names_body(nullptr, nullptr, nullptr) == json{{"rows", json::array()}});
  SampleFacts many;
  for (int i = 0; i < 1'200; ++i) {
    SampleFacts::Person p;
    p.id = "p" + std::to_string(i), p.name = "Somebody " + std::to_string(i), p.ours = true;
    if (i == 0) p.also = std::vector<std::string>(20, "a word");
    many.people.push_back(p);
  }
  const json body = names_body(nullptr, nullptr, &many);
  CHECK(body["rows"].size() == 1'000);
  CHECK((*row_of(body, "voice.p0"))["also"].size() == 16);
}

TEST_CASE("names: made only while the search is open, and the names are looked at anew then") {
  Space s;
  CHECK_FALSE(s.search_open());
  s.watched(R"({"op":"sub","topic":"search.people"})");
  CHECK(s.search_open());
  CHECK_FALSE(s.samples_shown());  // no recording is read for it
}
