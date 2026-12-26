// Archetype cards (cards.hpp; NPC §2.2, §4.1–§4.4; O161, O162, O166): the shipped six and the fallback load and pass
// every lint; card_hash over canonical TOML; the variant pick; each seed rule as a lint, with a failing fixture each;
// the load lints. Every line written here to fail a lint is invented.
#include <doctest.h>

#include <array>
#include <map>
#include <set>
#include <string>

#include "en/core/cards.hpp"
#include "who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::string_view kMilitia = "archetypes/vulgar_militia.toml";

// The shipped vulgar_militia card with one seed line replaced, as the overrides folder's file.
std::vector<ContentFile> militia_with(std::string_view from, std::string_view to) {
  return shipped_with({over(std::string(kMilitia), with_replaced(shipped_text(kMilitia), from, to))});
}

}  // namespace

TEST_CASE("cards: the six shipped cards and the fallback load, every one pending review, one matching so far") {
  const Identity id = loaded(builtin_content());
  const CardSet& set = id.cards();
  REQUIRE(set.cards.size() == 7);
  const std::array<std::string_view, 7> ids = {"godrick_soldier",      "vulgar_militia",   "kaiden_sellsword",
                                               "raya_lucaria_soldier", "leyndell_soldier", "demi_human",
                                               "nameless_soldier"};
  for (std::size_t i = 0; i < ids.size(); ++i) {
    CAPTURE(ids[i]);
    REQUIRE(set.cards[i].id == ids[i]);
    const Card& c = set.cards[i];
    CHECK(c.review == Review::Pending);          // O166: the words wait for the owner's sheet
    // O162: a card matches once S1 has met its soldiers, and its fights wait for S7's camps or S3. The castle's are
    // both since round 48; the other five and the fallback are not.
    const bool met = ids[i] == "godrick_soldier";
    CHECK(c.match.verification.verified == met);
    CHECK_FALSE(c.match.verification.ci);
    CHECK(c.scripted == Scripted::None);         // O250: no fighter of these has a talk in the game
    CHECK(c.lexicon.empty());                    // no proper noun of the game's in any line
    CHECK(c.hash.size() == 8);
    CHECK(c.seed.size() == (ids[i] == "nameless_soldier" ? kFallbackSeedKeys : kSeedKeys.size()));
  }
  REQUIRE(set.fallback.has_value());
  CHECK(set.cards[*set.fallback].id == "nameless_soldier");
  CHECK(set.cards[*set.fallback].match.empty());
  CHECK_FALSE(set.cards[*set.fallback].ambient);
  CHECK(set.cards[*set.fallback].subjects.empty());
  CHECK(set.humanoid_model(0));
  CHECK_FALSE(set.humanoid_model(8000));
  // NPC §9.5's count: 3 lines for each of 12 keys on six cards and 9 on the fallback.
  std::size_t lines = 0;
  for (const Card& c : set.cards) lines += 3 * c.seed.size();
  CHECK(lines == 243);
}

TEST_CASE("cards: canonical TOML sorts the keys, writes tables inside arrays inline and escapes strings") {
  const nlohmann::json j = nlohmann::json::parse(R"({"b": 1, "a": {"c": "x\"y", "d": [true, false]},
    "arr": [1, {"k": true, "j": "z"}], "e": {}})");
  CHECK(canonical_toml(j) ==
        "a.c = \"x\\\"y\"\na.d = [true, false]\narr = [1, {j = \"z\", k = true}]\nb = 1\ne = {}\n");
}

TEST_CASE("cards: card_hash leaves out the seeds, the subjects and the review, and holds every other field") {
  nlohmann::json r = nlohmann::json::parse(R"({"id": "invented", "what_they_are": "A keeper of reeds.",
    "seed": {"engaged": ["a", "b", "c"]}, "subjects": ["reeds"], "review": "pending"})");
  const std::string h = card_hash(r);
  CHECK(h.size() == 8);
  CHECK(h.find_first_not_of("0123456789abcdef") == std::string::npos);
  nlohmann::json r2 = r;
  r2["seed"]["engaged"][0] = "changed";
  r2["subjects"].push_back("more reeds");
  r2["review"] = "reviewed";
  CHECK(card_hash(r2) == h);
  r2["what_they_are"] = "A keeper of other reeds.";
  CHECK(card_hash(r2) != h);
  // The shipped card's hash is its record's: the same text gives the same hash.
  const Identity a = loaded(builtin_content());
  const Identity b = loaded(builtin_content());
  CHECK(a.cards().cards[1].hash == b.cards().cards[1].hash);
  CHECK(a.cards().cards[1].hash == card_hash(a.cards().cards[1].record));
}

TEST_CASE("cards: the variant is BLAKE3 over the entity or handle and card_hash, weighted, and stable") {
  const Identity id = loaded(builtin_content());
  const Card& militia = *id.cards().find("vulgar_militia");  // cutthroat 3, old_hand 2, desperate 1
  REQUIRE(militia.variants.size() == 3);
  std::array<int, 3> seen{};
  for (std::uint64_t who = 1; who <= 6000; ++who) {
    const std::uint8_t v = pick_variant(militia, who);
    REQUIRE(v < 3);
    CHECK(pick_variant(militia, who) == v);  // the same character keeps its temperament
    ++seen[v];
  }
  CHECK(seen[0] > seen[1]);
  CHECK(seen[1] > seen[2]);
  CHECK(seen[2] > 600);
  Card one = militia;
  one.variants.resize(1);
  CHECK(pick_variant(one, 12345) == 0);
  Card other = militia;
  other.hash = "00000000";  // a changed card may give another temperament
  int differ = 0;
  for (std::uint64_t who = 1; who <= 200; ++who) differ += pick_variant(other, who) != pick_variant(militia, who);
  CHECK(differ > 0);
}

TEST_CASE("seed rule 1: no gendered word, in a seed or any field") {
  CHECK(has_problem(problems_of(militia_with("Big ones fall just the same.", "Check her pockets.")),
                    "seed.player_fell[0]: uses a gendered word (seed rule 1)"));
  CHECK(has_problem(problems_of(militia_with("Vicious and quick;", "Vicious, quick, a man of the watch;")),
                    "variants[0].temperament: uses a gendered word (seed rule 1)"));
  // The short forms hold the word as well (V31).
  for (const char* line : {"He's down.", "Run, and she'll follow.", "That was some man\xE2\x80\x99s boot."}) {
    CAPTURE(line);
    CHECK(has_problem(problems_of(militia_with("Big ones fall just the same.", line)),
                      "seed.player_fell[0]: uses a gendered word (seed rule 1)"));
  }
  for (const char* line : {"There's one less.", "They're down.", "Here's a boot."}) {
    CAPTURE(line);
    CHECK_FALSE(has_problem(problems_of(militia_with("Big ones fall just the same.", line)),
                            "seed.player_fell[0]: uses a gendered word (seed rule 1)"));
  }
}

TEST_CASE("seed rule 2: nothing implies an earlier meeting") {
  CHECK(has_problem(problems_of(militia_with("Big ones fall just the same.", "Back for more, are we?")),
                    "seed.player_fell[0]: implies an earlier meeting (seed rule 2)"));
  CHECK(has_problem(problems_of(militia_with("Same ditch. Same stink.", "I remember this road.")),
                    "seed.idle[0]: implies an earlier meeting (seed rule 2)"));
  // "Before" as "earlier", and not where it opens a clause.
  CHECK(has_problem(problems_of(militia_with("Same ditch. Same stink.", "Seen your sort before.")),
                    "seed.idle[0]: implies an earlier meeting (seed rule 2)"));
  CHECK(has_problem(problems_of(militia_with("Same ditch. Same stink.", "Ran before, did you?")),
                    "seed.idle[0]: implies an earlier meeting (seed rule 2)"));
  CHECK(problems_of(militia_with("Same ditch. Same stink.", "Eat before I do.")).empty());
}

TEST_CASE("seed rule 3: the Tarnished in at most one line of a key, and never in a line that serves any opponent") {
  CHECK(has_problem(problems_of(militia_with("Got you, big one.", "Nice coat, Tarnished.")),
                    "seed.engaged[1]: names the Tarnished in a line that serves any opponent (seed rule 3)"));
  auto files = shipped_with(
      {over(std::string(kMilitia),
            with_replaced(with_replaced(shipped_text(kMilitia), "Big ones fall just the same.",
                                        "Check the Tarnished's pockets."),
                          "That's the watch kept.", "Told you, Tarnished."))});
  CHECK(has_problem(problems_of(files), "seed.player_fell: names the Tarnished in more than one of its lines"));
  // One in a key that only ever faces the Tarnished is fine.
  CHECK(problems_of(militia_with("Big ones fall just the same.", "Check the Tarnished's pockets.")).empty());
}

TEST_CASE("seed rule 4: a proper noun only from the card's lexicon") {
  CHECK(has_problem(problems_of(militia_with("Big ones fall just the same.", "Check the pockets, Vexmoor.")),
                    "seed.player_fell[0]: holds a proper noun its card's lexicon does not (seed rule 4)"));
  auto files = shipped_with(
      {over(std::string(kMilitia),
            with_replaced(with_replaced(shipped_text(kMilitia), "Big ones fall just the same.",
                                        "Check the pockets, Vexmoor."),
                          "lexicon = []", "lexicon = [\"Vexmoor\"]"))});
  CHECK(problems_of(files).empty());
  // A sentence's first word and "I" are not proper nouns.
  CHECK(problems_of(militia_with("Big ones fall just the same.", "Check. I want the pockets.")).empty());
}

TEST_CASE("seed rule 5: no coined word of the signature list, kept as fingerprints only (O161)") {
  const auto fp = signature_fingerprint("Glimmerwraith");  // an invented coinage
  REQUIRE(fp.has_value());
  CHECK(*fp == *signature_fingerprint("glimmerwraith"));
  CHECK_FALSE(signature_fingerprint("two words").has_value());
  CHECK(*fp != *safety_fingerprint("glimmerwraith"));  // its own domain
  const std::string list = "format = 1\nwords = [\"" + *fp + "\"]\n";
  auto files = militia_with("Big ones fall just the same.", "Check the pockets, glimmerwraith.");
  files.push_back(over("lexicon/signature.toml", list));
  CHECK(has_problem(problems_of(files), "seed.player_fell[0]: uses a coined word of the signature list (seed rule 5)"));
  CHECK(problems_of(shipped_with({over("lexicon/signature.toml", list)})).empty());  // no shipped line holds it
  CHECK(has_problem(problems_of(shipped_with({over("lexicon/signature.toml", "format = 1\nwords = [\"glimmer\"]\n")})),
                    "words[0] is not a fingerprint"));
}

TEST_CASE("seed rule 6: one breath, at most bark_words_max words, 120 bytes and two sentences") {
  CHECK(has_problem(
      problems_of(militia_with("Big ones fall just the same.", "Check the pockets and the boots and the belt and the hat.")),
      "seed.player_fell[0]: is longer than the card's bark_words_max (seed rule 6)"));
  CHECK(has_problem(problems_of(militia_with("Big ones fall just the same.", "Check. The. Pockets.")),
                    "seed.player_fell[0]: holds more than two sentences, or four scraps in the broken register "
                    "(seed rule 6)"));
  CHECK(problems_of(militia_with("Big ones fall just the same.", "Can't... check... the pockets...")).empty());
  // The broken register speaks in scraps: four of them are one breath, within the card's eight words.
  const auto raider_with = [](std::string_view to) {
    constexpr std::string_view kRaider = "archetypes/demi_human.toml";
    return shipped_with(
        {over(std::string(kRaider), with_replaced(shipped_text(kRaider), "Shiny things now ours!", to))});
  };
  CHECK(problems_of(raider_with("Dead? Dead. Only bones. Only hunger.")).empty());
  CHECK(has_problem(problems_of(raider_with("Dead? Dead. Good. Take. All of it.")),
                    "seed.player_fell[0]: holds more than two sentences, or four scraps in the broken register "
                    "(seed rule 6)"));
}

TEST_CASE("seed rule 7: no time, daylight, weather or place word, but a constant of the card's home") {
  CHECK(has_problem(problems_of(militia_with("Same ditch. Same stink.", "Same stink by the lake.")),
                    "seed.idle[0]: names a time, the daylight, the weather or a place (seed rule 7)"));
  CHECK(has_problem(problems_of(militia_with("Same ditch. Same stink.", "Same stink at dusk.")),
                    "seed.idle[0]: names a time"));
  CHECK(has_problem(problems_of(militia_with("Same ditch. Same stink.", "Same stink in the rain.")),
                    "seed.idle[0]: names a time"));
  // "cave" is a constant of the watchmen's home (context_words.toml's exemption).
  CHECK(problems_of(militia_with("Same ditch. Same stink.", "Same stink in this cave.")).empty());
}

TEST_CASE("seed rule 8: no friendly greeting outside greet_npc, no promise, no game word or modern idiom") {
  CHECK(has_problem(problems_of(militia_with("Big ones fall just the same.", "Hello there, pockets.")),
                    "seed.player_fell[0]: greets in a friendly way (seed rule 8)"));
  CHECK(has_problem(problems_of(militia_with("Big ones fall just the same.", "Follow me, quick.")),
                    "seed.player_fell[0]: holds a promise, a game word or a modern idiom (seed rule 8)"));
  CHECK(has_problem(problems_of(militia_with("Big ones fall just the same.", "Check the pockets, guys.")),
                    "seed.player_fell[0]: holds a promise, a game word or a modern idiom (seed rule 8)"));
  CHECK(problems_of(militia_with("Anything come your way?", "Welcome back to the band.")).empty());
}

TEST_CASE("seed rule 9: three different lines, none under two keys, and no seed shared between cards") {
  CHECK(has_problem(problems_of(militia_with("That's the watch kept.", "Big ones fall just the same.")),
                    "seed.player_fell[1]: repeats another line of the same key (seed rule 9)"));
  CHECK(has_problem(problems_of(militia_with("That's the watch kept.", "Same ditch. Same stink.")),
                    "repeats a line of another key (seed rule 9)"));
  CHECK(has_problem(problems_of(militia_with("That's the watch kept.", "Somebody else is paying me today.")),
                    "is a seed of another card (seed rule 9)"));
}

TEST_CASE("cards: the load lints") {
  // The fallback has no match; every other card has one, and 3 to 8 subjects; each seeds its keys.
  CHECK(has_problem(problems_of(shipped_with({over("archetypes/nameless_soldier.toml",
                                                   with_replaced(shipped_text("archetypes/nameless_soldier.toml"),
                                                                 "match = {}", "match = { params = [41] }"))})),
                    "match: the fallback card is never matched, so has none"));
  CHECK(has_problem(problems_of(militia_with(
                        "match = { ranges = [[43210000, 43219999]], verified = false, evidence = [] }", "match = {}")),
                    "match: needs a param, a range or a model"));
  CHECK(has_problem(problems_of(militia_with("greet_npc = [", "greet_npx = [")), "is no seeded trigger"));
  CHECK(has_problem(
      problems_of(militia_with("greet_npc = [\n  \"Anything come your way?\",\n"
                               "  \"Oi, you're late. Get down.\",\n  \"Keep low. Keep quiet.\",\n]",
                               "")),
      "seed.greet_npc: is missing"));
  CHECK(has_problem(problems_of(shipped_with(
                        {over("archetypes/nameless_soldier.toml", shipped_text("archetypes/nameless_soldier.toml") +
                                                                      "idle = [\"A.\", \"B.\", \"C.\"]\n")})),
                    "seed.idle: the fallback card has none"));
  // Card ranges never overlap, and no persona's row lies in one (Kalé's lead row is 32000000).
  CHECK(has_problem(problems_of(militia_with("[[43210000, 43219999]]", "[[43110500, 43219999]]")),
                    "match.ranges: overlaps another card's range"));
  CHECK(has_problem(problems_of(militia_with("[[43210000, 43219999]]", "[[31999000, 32000999]]")),
                    "match: holds a row of the persona \"kale\" (NPC §2.2)"));
  // A verified match needs its evidence (MEM §6.3).
  CHECK(has_problem(problems_of(militia_with("verified = false, evidence = []", "verified = true")),
                    "match.verified: needs its evidence"));
  // Unknown keys and a cap past its limit, in fixed words.
  CHECK(has_problem(problems_of(militia_with("ambient = true", "ambient = true\nvoice = \"x\"")),
                    "has an unknown key \"voice\""));
  CHECK(has_problem(problems_of(militia_with("bark_words_max = 10", "bark_words_max = 30")),
                    "bark_words_max: must be a whole number from 6 to 12"));
}

TEST_CASE("cards: disable.toml turns a card off; one that names no card is a warning") {
  std::vector<ContentError> warnings;
  auto id = identity_of(shipped_with({over("disable.toml", "cards = [\"vulgar_militia\", \"nameless_soldier\"]\n")}),
                        Realm::Game, &warnings);
  REQUIRE(id.has_value());
  CHECK(id->cards().find("vulgar_militia") == nullptr);
  CHECK_FALSE(id->cards().fallback.has_value());  // no fallback: a hostile humanoid then resolves to nothing
  CHECK(id->types().card_type("vulgar_militia") == nullptr);
  const ContentPack pack = pack_of(shipped_with({over("disable.toml", "cards = [\"invented_card\"]\n")}));
  REQUIRE(pack.warnings.size() == 1);
  CHECK(describe(pack.warnings[0]) == "disable.toml:1: cards[0]: names no shipped card, so nothing is turned off");
  CHECK(pack.disabled_cards.empty());
}
