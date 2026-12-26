// Whom a line is for, outside the game (eval_addressee.hpp; NPC §9.2; Lore's sheet V53): the shipped scenes' prompts,
// the jobpack byte for byte twice, and the count on answers written by hand here (never from a real run).
#include <doctest.h>

#include <algorithm>
#include <functional>
#include <string>

#include <nlohmann/json.hpp>

#include "eval_addressee.hpp"
#include "golden_run.hpp"

using namespace en::tools;
using nlohmann::json;

namespace {

std::string shipped_text() {
  const auto text = read_file(EN_TOOLS_ADDRESSEE "/rooms.toml", 256 * 1024);
  REQUIRE(text.has_value());
  return *text;
}

AddresseeSet parsed(const std::string& text) {
  auto set = parse_addressee_set(text);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  return std::move(*set);
}

AddresseeAsks built(const AddresseeSet& set) {
  auto asks = build_addressee_asks(set);
  REQUIRE_MESSAGE(asks.has_value(), (asks.has_value() ? std::string() : asks.error()));
  return std::move(*asks);
}

const char* const kHead = "schema = 1\nname = \"two\"\nkind = \"addressee\"\npack = \"two-pack\"\n";
// The smith stands farther off than the one looked at; the second line is for the one spoken with.
const char* const kScenes =
    "[[scene]]\ncode = \"a1\"\nkind = \"trade\"\nnear = [\"hewg:unbound 9\", \"fia 3\", \"melina:accord -\"]\n"
    "line = \"Can you mend this, Hewg?\"\nlooked = \"fia\"\nto = [\"hewg\"]\n"
    "[[scene]]\ncode = \"a2\"\nkind = \"stays\"\nnear = [\"hewg 2\", \"fia 3\"]\nline = \"Why?\"\n"
    "speaking = \"fia\"\nlast = \"Hewg is a good man.\"\nto = [\"fia\"]\n";

std::string refusal(const std::string& from, const std::string& to) {
  std::string text = std::string(kHead) + kScenes;
  const auto at = text.find(from);
  REQUIRE(at != std::string::npos);
  const auto set = parse_addressee_set(text.replace(at, from.size(), to));
  return set.has_value() ? std::string() : set.error();
}

std::string results(const AddresseeAsks& asks, const std::function<std::string(std::size_t)>& reply) {
  std::string out;
  for (std::size_t i = 0; i < asks.items.size(); ++i) {
    out += json({{"item", i + 1},
                 {"id", asks.items[i].id},
                 {"run", 1},
                 {"ok", true},
                 {"server", "slot1"},
                 {"model", "invented-a.gguf"},
                 {"reply", reply(i)},
                 {"finish_reason", "stop"}})
               .dump() +
           "\n";
  }
  return out;
}

}  // namespace

TEST_CASE("whom a line is for: a scene is asked as the game asks it") {
  const AddresseeSet set = parsed(std::string(kHead) + kScenes);
  const AddresseeAsks asks = built(set);
  REQUIRE(asks.asks.size() == 2);
  // The nearest first, and the one who travels unseen last, whatever their order in the set.
  CHECK(asks.asks[0].people == std::vector<std::string>{"fia", "hewg", "melina"});
  CHECK(asks.asks[0].call.rule == "A");  // the one looked at
  CHECK(asks.asks[0].who("B") == "hewg");
  CHECK(asks.asks[0].who("D").empty());
  const std::string open = asks.items[0].messages.back()["content"].get<std::string>();
  CHECK(open.find("Can you mend this, B?") != std::string::npos);  // no name is sent
  CHECK(open.find("Hewg") == std::string::npos);
  CHECK(open.find("his chains broken") != std::string::npos);  // the summary of the stage the scene names
  CHECK(open.find("the one the Tarnished looks at; 3 m away") != std::string::npos);
  CHECK(open.find("travels with the Tarnished, unseen") != std::string::npos);
  const std::string stays = asks.items[1].messages.back()["content"].get<std::string>();
  CHECK(asks.asks[1].call.rule == "B");
  CHECK(stays.find("The last thing B said to the Tarnished: \"A is a good man.\"") != std::string::npos);
}

TEST_CASE("whom a line is for: the count by kind, beside the rule alone") {
  const AddresseeSet set = parsed(std::string(kHead) + kScenes);
  const AddresseeAsks asks = built(set);
  X1Import import;
  // The first as the schema has it, the second in words; then a letter nobody has.
  read_jobrunner_results(results(asks, [](std::size_t i) { return i == 0 ? "{\"answer\": \"B\"}" : "**B**"; }), 1, asks.items, import);
  REQUIRE(import.refused.empty());
  const AddresseeResult good = addressee_result(set, asks, import);
  CHECK(good.summary["rule"]["right"] == 1);
  CHECK(good.summary["rule"]["wrong"][0] == json{{"code", "a1"}, {"picked", "fia"}});
  REQUIRE(good.summary["models"].size() == 1);
  CHECK(good.summary["models"][0]["right"] == 2);
  CHECK(good.summary["models"][0]["kinds"]["trade"] == json{{"right", 1}, {"of", 1}});
  X1Import other;
  read_jobrunner_results(results(asks, [](std::size_t i) { return i == 0 ? "A" : "somebody else"; }), 1, asks.items, other);
  const AddresseeResult bad = addressee_result(set, asks, other);
  CHECK(bad.summary["models"][0]["right"] == 0);
  CHECK(bad.summary["models"][0]["unread"] == 1);
  CHECK(bad.printed.find("a1 (trade): fia, for hewg") != std::string::npos);
  CHECK(bad.printed.find("a2 (stays): no label, for fia") != std::string::npos);
}

TEST_CASE("whom a line is for: what a set is held to") {
  CHECK(is_addressee_set(std::string(kHead) + kScenes));
  CHECK_FALSE(is_addressee_set("schema = 1\nkind = \"callout\"\n"));
  CHECK(refusal("\"fia 3\", \"melina:accord -\"", "\"fia 3\", \"fia 4\"").find("scene.near") != std::string::npos);
  CHECK(refusal("hewg:unbound 9", "hewg:unbound far").find("scene.near") != std::string::npos);
  CHECK(refusal("to = [\"hewg\"]", "to = [\"boc\"]").find("scene.to") != std::string::npos);
  CHECK(refusal("looked = \"fia\"", "looked = \"boc\"").find("of those near") != std::string::npos);
  CHECK(refusal("speaking = \"fia\"\n", "").find("scene.speaking") != std::string::npos);
  CHECK(refusal("kind = \"trade\"", "kind = \"guess\"").find("scene.kind") != std::string::npos);
  CHECK(refusal("code = \"a2\"", "code = \"a1\"").find("scene.code") != std::string::npos);
  const auto stage = build_addressee_asks(parsed(std::string(kHead) + "[[scene]]\ncode = \"a1\"\nkind = \"trade\"\nnear = [\"hewg:dancing 2\", \"fia 3\"]\nline = \"Hm?\"\nto = [\"hewg\"]\n"));
  REQUIRE_FALSE(stage.has_value());
  CHECK(stage.error().find("no such stage: dancing") != std::string::npos);
}

TEST_CASE("whom a line is for: the shipped scenes") {
  const AddresseeSet set = parsed(shipped_text());
  const AddresseeAsks asks = built(set);
  CHECK(asks.items.size() == set.scenes.size());
  for (const std::string_view kind : kAddresseeKinds) {
    CHECK_MESSAGE(std::count_if(set.scenes.begin(), set.scenes.end(), [&](const AddresseeScene& s) { return s.kind == kind; }) >= 7, kind);
  }
  const auto pack = addressee_jobpack(set, asks), again = addressee_jobpack(set, asks);
  REQUIRE(pack.has_value());
  REQUIRE(again.has_value());
  CHECK(jobpack_text(*pack) == jobpack_text(*again));
  CHECK(pack->json["defaults"]["temperature"] == 0.0);
}
