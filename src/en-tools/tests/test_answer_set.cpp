// Which answer of the game's a line gives, outside the game (eval_answers.hpp; O286): the shipped lines' prompts, which
// of them the rule keeps from the models, and the count on answers written by hand here (never from a real run).
#include <doctest.h>

#include <functional>
#include <string>

#include <nlohmann/json.hpp>

#include "eval_answers.hpp"
#include "golden_run.hpp"

using namespace en::tools;
using nlohmann::json;

namespace {

AnswerSet parsed(const std::string& text) {
  auto set = parse_answer_set(text);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  return std::move(*set);
}

AnswerAsks built(const AnswerSet& set) {
  auto asks = build_answer_asks(set);
  REQUIRE_MESSAGE(asks.has_value(), (asks.has_value() ? std::string() : asks.error()));
  return std::move(*asks);
}

const char* const kHead = "schema = 1\nname = \"few\"\nkind = \"answers\"\npack = \"few-pack\"\n";
const char* const kLines =
    "[[question]]\ncode = \"door\"\nasks = \"Shall I bar the door?\"\n"
    "answers = [\"Bar it\", \"Leave it open\"]\nsaid = [\n"
    "  { text = \"Bar it\", means = 1, kind = \"plain\" },\n"
    "  { text = \"I'd sleep better behind a good beam.\", means = 1, kind = \"own\" },\n"
    "  { text = \"Is somebody out there?\", means = 0, kind = \"ask\" },\n"
    "  { text = \"Do as you always do.\", means = 0, kind = \"doubt\", unsure = true },\n]\n"
    "[[list]]\ncode = \"rows\"\nrows = [\"Lamps\", \"Ropes\", \"Talk\"]\nsaid = [\n"
    "  { text = \"Something to climb down with, please.\", means = 2, kind = \"own\" },\n]\n";

std::string refusal(const std::string& from, const std::string& to) {
  std::string text = std::string(kHead) + kLines;
  const auto at = text.find(from);
  REQUIRE(at != std::string::npos);
  const auto set = parse_answer_set(text.replace(at, from.size(), to));
  return set.has_value() ? std::string() : set.error();
}

std::string results(const AnswerAsks& asks, const std::function<std::string(std::size_t)>& reply) {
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

TEST_CASE("which answer is given: what the rule settles is never asked, and the rest is asked as the game asks it") {
  const AnswerSet set = parsed(std::string(kHead) + kLines);
  const AnswerAsks asks = built(set);
  CHECK(asks.by_rule == 1);
  CHECK(asks.rule_wrong == 0);
  REQUIRE(asks.items.size() == 4);
  CHECK(asks.items[0].id == "few-door-02");
  CHECK(asks.items[3].id == "few-rows-01");
  const std::string door = asks.items[0].messages.back()["content"].get<std::string>();
  CHECK(door.find("The Tarnished is asked: \"Shall I bar the door?\"") != std::string::npos);
  CHECK(door.find("2: \"Leave it open\"") != std::string::npos);
  CHECK(door.find("Answer with one key: 1, 2, none.") != std::string::npos);
  const std::string rows = asks.items[3].messages.back()["content"].get<std::string>();
  CHECK(rows.find("The Tarnished may ask for one of the things below.") != std::string::npos);
  CHECK(rows.find("3: \"Talk\"") != std::string::npos);
}

TEST_CASE("which answer is given: a wrong choice is counted apart from a line put back, and the unsure lines apart") {
  const AnswerSet set = parsed(std::string(kHead) + kLines);
  const AnswerAsks asks = built(set);
  X1Import import;
  const char* const said[] = {"{\"answer\": \"1\"}", "**2**", "1", "none"};
  read_jobrunner_results(results(asks, [&](std::size_t i) { return std::string(said[i]); }), 1, asks.items, import);
  REQUIRE(import.refused.empty());
  const AnswerResult r = answer_result(set, asks, import);
  REQUIRE(r.summary["models"].size() == 1);
  const json& m = r.summary["models"][0];
  CHECK(m["sure"] == json{{"of", 3},
                          {"with_answer", 2},
                          {"right", 1},
                          {"left", 0},
                          {"missed", 1},
                          {"wrong", 1},
                          {"unread", 0}});
  CHECK(m["unsure"]["wrong"] == 1);
  REQUIRE(m["faults"].size() == 3);
  CHECK(m["faults"][0] == json{{"code", "door-03"}, {"how", "wrong"}, {"unsure", false}, {"picked", 2}});
  CHECK(r.printed.find("rows-01 (own): missed, none for 2") != std::string::npos);
  // What can't be read falls back on none, as in the game.
  X1Import other;
  const auto dodge = [](std::size_t) { return std::string("I cannot tell you that."); };
  read_jobrunner_results(results(asks, dodge), 1, asks.items, other);
  const AnswerResult dumb = answer_result(set, asks, other);
  CHECK(dumb.summary["models"][0]["sure"]["wrong"] == 0);
  CHECK(dumb.summary["models"][0]["sure"]["unread"] == 3);
}

TEST_CASE("which answer is given: what a set is held to") {
  CHECK(is_answer_set(std::string(kHead) + kLines));
  CHECK_FALSE(is_answer_set("schema = 1\nkind = \"addressee\"\n"));
  CHECK(refusal("means = 2", "means = 4").find("said.means") != std::string::npos);
  CHECK(refusal("kind = \"ask\"", "kind = \"query\"").find("said.kind") != std::string::npos);
  CHECK(refusal("code = \"rows\"", "code = \"door\"").find("once in the set") != std::string::npos);
  CHECK(refusal("asks = \"Shall", "askes = \"Shall").find("an unknown key") != std::string::npos);
}

TEST_CASE("which answer is given: the shipped lines make one pack, the same twice") {
  const auto text = read_file(EN_TOOLS_ANSWERS "/said.toml", 256 * 1024);
  REQUIRE(text.has_value());
  const AnswerSet set = parsed(*text);
  const AnswerAsks asks = built(set);
  CHECK(set.lines.size() == asks.items.size() + asks.by_rule);
  CHECK(asks.rule_wrong == 0);
  const auto once = answer_jobpack(set, asks), again = answer_jobpack(set, built(set));
  REQUIRE(once.has_value());
  REQUIRE(again.has_value());
  CHECK(once->json.dump() == again->json.dump());
  CHECK(once->json.dump().size() < 2 * 1024 * 1024);
}
