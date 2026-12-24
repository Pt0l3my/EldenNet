// barks/triggers.toml (triggers.hpp; NPC §9.1): the shipped file loads, each of its rows on a kind Augur's catalogue
// holds, and each refusal of the registry check and the schema, with its file, line and key.
#include <doctest.h>

#include <string>
#include <vector>

#include "../identity/who_rig.hpp"
#include "en/augur/events.hpp"
#include "en/core/triggers.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

std::string row(const std::string& body) { return "schema = 1\n[[trigger]]\n" + body; }

constexpr const char* kGood =
    "id = \"engaged\"\non = \"Engaged\"\nspeaker = \"subject\"\nscope = \"squad\"\npriority = 4\nexpiry_s = 2.5\n"
    "class = \"combat\"\nlines = \"pool_then_seed\"\n";

std::vector<ContentError> problems(const std::string& text) {
  auto t = Triggers::parse(ContentFile{std::string(kTriggersPath), text, ContentOrigin::Shipped});
  return t ? std::vector<ContentError>{} : t.error();
}

}  // namespace

TEST_CASE("triggers: the shipped file loads, every row on a catalogue kind with a rule it answers") {
  const auto t =
      Triggers::parse(ContentFile{std::string(kTriggersPath), shipped_text(kTriggersPath), ContentOrigin::Shipped});
  if (!t) {
    for (const ContentError& e : t.error()) MESSAGE(describe(e));
  }
  REQUIRE(t.has_value());
  CHECK(t->limits().persona_suppress_m == doctest::Approx(15.0f));
  CHECK(t->limits().heard_ttl_s == doctest::Approx(6.0f));
  const Trigger* gloat = t->find("player_fell");
  REQUIRE(gloat != nullptr);
  CHECK(gloat->bypass_gap);
  CHECK(gloat->until_banner == std::optional<std::uint16_t>{5});
  CHECK(gloat->expiry_s == doctest::Approx(1.2f));
  CHECK(gloat->scope == Scope::Global);
  const Trigger* hard = t->find("struck_hard");
  REQUIRE(hard != nullptr);
  REQUIRE(hard->match.size() == 1);
  CHECK(hard->match[0] == std::pair<std::string, bool>{"hard", true});
  CHECK(t->on(*augur::kind_index("FoeKilled")).size() == 2);  // ally_fell and foe_fell, waiting for S7
  const Trigger* idle = t->find("idle");
  REQUIRE(idle != nullptr);
  CHECK(idle->cls == LineClass::Ambient);
  CHECK(idle->priority == 7);
  CHECK(t->find("foe_fled")->lines == LineSource::Pool);
  // The shipped content holds it.
  const auto from_pack = Triggers::from(pack_of(shipped_with()).others);
  REQUIRE(from_pack.has_value());
  CHECK(from_pack->rows().size() == t->rows().size());
}

TEST_CASE("triggers: Augur's registry refuses what it does not hold") {
  CHECK(problems(row(kGood)).empty());
  CHECK(has_problem(problems(row(std::string(kGood) + "match = { hard = true }\n")), "no boolean field of Engaged"));
  std::string s = kGood;
  CHECK(has_problem(problems(row(with_replaced(s, "on = \"Engaged\"", "on = \"Engagement\""))),
                    "must name an event kind"));
  CHECK(has_problem(problems(row(with_replaced(s, "on = \"Engaged\"", "on = \"NpcThought\""))), "reserved seam"));
  CHECK(has_problem(problems(row(with_replaced(s, "speaker = \"subject\"", "speaker = \"killer\""))),
                    "a rule Engaged cannot answer"));
  CHECK(has_problem(problems(row(with_replaced(with_replaced(s, "on = \"Engaged\"", "on = \"Struck\""),
                                               "speaker = \"subject\"", "speaker = \"victim\"") +
                                 "match = { count = true }\n")),
                    "no boolean field of Struck"));
  CHECK(has_problem(problems(row(with_replaced(s, "id = \"engaged\"", "id = \"shout\""))),
                    "a reaction of the catalogue"));
}

TEST_CASE("triggers: the schema's refusals, each with its line and key") {
  std::string s = kGood;
  const auto missing = problems(row(with_replaced(s, "priority = 4\n", "")));
  REQUIRE_FALSE(missing.empty());
  CHECK(has_problem(missing, "priority is missing"));
  CHECK(missing[0].line == 2);
  CHECK(has_problem(problems(row(s + "loud = true\n")), "unknown key \"loud\""));
  CHECK(has_problem(problems(row(with_replaced(s, "priority = 4", "priority = 12"))),
                    "priority: must be a whole number"));
  CHECK(has_problem(problems(row(with_replaced(s, "expiry_s = 2.5", "expiry_s = 0.1"))), "expiry_s: must be a number"));
  CHECK(
      has_problem(problems(row(with_replaced(s, "class = \"combat\"", "class = \"calm\""))), "must be one of combat"));
  CHECK(
      has_problem(problems(row(with_replaced(s, "class = \"combat\"", "class = \"ambient\"") + "bypass_gap = true\n")),
                  "for a Combat-class line alone"));
  CHECK(has_problem(problems(row(s) + "[[trigger]]\n" + s), "is on Engaged twice"));
  std::string other =
      with_replaced(with_replaced(s, "on = \"Engaged\"", "on = \"LowHp\""), "scope = \"squad\"", "scope = \"speaker\"");
  CHECK(has_problem(problems(row(s) + "[[trigger]]\n" + other), "differ in class or scope"));
  CHECK(has_problem(problems("[[trigger]]\n" + s), "schema: is missing"));
  CHECK(has_problem(problems(row(s) + "[limits]\nheard_ttl_s = 99\n"), "limits.heard_ttl_s"));
  CHECK(has_problem(problems(row(s) + "[limits]\nmax_labels = 2\n"), "has an unknown key"));  // a fixed number now
  // The overrides' file replaces the shipped one, and a bad one is refused, named.
  const auto bad =
      Triggers::from(pack_of(shipped_with({over(std::string(kTriggersPath), row(s + "loud = true\n"))})).others);
  REQUIRE_FALSE(bad.has_value());
  CHECK(has_problem(bad.error(), "barks/triggers.toml"));
}

TEST_CASE("triggers: each reaction's allowance (NPC 9.1's catalogue)") {
  CHECK(allowance_of(Reaction::Engaged) == Allow::Combat);
  CHECK(allowance_of(Reaction::PlayerFell) == Allow::Combat);
  CHECK(allowance_of(Reaction::StatusWarn) == Allow::StatusReactions);
  CHECK(allowance_of(Reaction::Idle) == Allow::Reactions);
  CHECK(allowance_of(Reaction::GreetNpc) == Allow::NpcToNpc);
  CHECK(allowance_of(Reaction::GreetPlayer) == Allow::GreetPlayer);
  CHECK(allowance_of(Reaction::StageTalk) == Allow::StageTalk);
}
