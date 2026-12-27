// The set of lines to somebody who remembers hundreds of things (eval_recall.hpp): its file, the requests made of it
// through the store and the core, here by words alone, and the sheet. The search by meaning is measured on its own
// (tests/recall/test_recall_sets.cpp).
#include <doctest.h>

#include <algorithm>
#include <fstream>
#include <string>

#include "eval_recall.hpp"
#include "eval_run.hpp"
#include "golden_run.hpp"  // read_file

using namespace en::tools;
using nlohmann::json;

namespace {

std::string text_of(const std::string& path) {
  const auto text = read_file(path, 256 * 1024);
  REQUIRE(text.has_value());
  return *text;
}

std::string refusal(std::string text, const std::string& from, const std::string& to) {
  const std::size_t at = text.find(from);
  REQUIRE(at != std::string::npos);
  text.replace(at, from.size(), to);
  const auto set = parse_recall_set(text, EN_TOOLS_RECALL);
  return set ? std::string() : set.error();
}

std::size_t at(const RecallSet& set, std::string_view code) {
  const auto it = std::find_if(set.asks.begin(), set.asks.end(), [&](const RecallAsk& a) { return a.code == code; });
  REQUIRE(it != set.asks.end());
  return static_cast<std::size_t>(it - set.asks.begin());
}

}  // namespace

TEST_CASE("recall set: its file is read whole, and what doesn't fit is refused by name") {
  const std::string text = text_of(EN_TOOLS_RECALL "/say.toml");
  CHECK(is_recall_set(text));
  CHECK_FALSE(is_recall_set(text_of(EN_TOOLS_RECALL "/talks.toml")));
  const auto set = parse_recall_set(text, EN_TOOLS_RECALL);
  REQUIRE_MESSAGE(set.has_value(), (set ? std::string() : set.error()));
  CHECK(set->memories.size() == 500);
  CHECK(set->memories[0].id == "m1");
  CHECK(set->memories[0].weight == doctest::Approx(0.3));
  CHECK(set->memories[0].subjects.size() == 3);
  CHECK(set->asks.size() == 26);
  CHECK(refusal(text, "\"m14\", ", "\"m999\", ") == "leave: no memory of that id, m999");
  CHECK(refusal(text, "right = [\"m1\"]", "right = [\"m14\"]") == "trade: right: no memory of that id, m14");
  CHECK(refusal(text, "right = [\"m1\"]", "") == "trade: right, or [] where nothing is");
  CHECK(refusal(text, "code = \"trade\"", "code = \"brother\"") == "ask: a code of its own, a slug: brother");
  CHECK(refusal(text, "seeds = 3", "seeds = 0") == "seed from 1, and seeds 1 to 20");
  CHECK(refusal(text, "seeds = 3", "sedes = 3") == "the set: an unknown key, sedes");
}

TEST_CASE("recall set: each line goes out with what the store and the core bring back for it, here by words alone") {
  auto set = parse_recall_set(text_of(EN_TOOLS_RECALL "/say.toml"), EN_TOOLS_RECALL);
  REQUIRE(set.has_value());
  const RecallAsk soldier = set->asks[at(*set, "soldier")], morning = set->asks[at(*set, "idle-morning")];
  set->asks = {soldier, morning};
  const auto build = build_recall(*set, {});
  REQUIRE_MESSAGE(build.has_value(), (build ? std::string() : build.error()));
  REQUIRE(build->items.size() == 2);
  CHECK(build->items[0].id == "say-soldier");
  // "What became of the soldier I brought in?": the words alone bring back the soldier, the best one last.
  CHECK_FALSE(build->seen[0].right.empty());
  REQUIRE_FALSE(build->seen[0].brought.empty());
  CHECK(build->seen[0].brought.back().find("soldier") != std::string::npos);
  // A greeting brings back nothing, and holds the three heaviest all the same.
  CHECK(build->seen[1].brought.empty());
  const std::string user = build->items[1].messages.back()["content"].get<std::string>();
  CHECK(user.find("lord of the keep is dead by their hand") != std::string::npos);
  CHECK(user.find("Good morning.") != std::string::npos);

  const auto pack = recall_jobpack(*set, *build);
  REQUIRE_MESSAGE(pack.has_value(), (pack ? std::string() : pack.error()));

  X1Import import;
  X1Line l;
  l.id = "say-soldier";
  l.ok = true;
  l.reply = "He lived, and he sends his thanks.";
  l.server = "s";
  l.model = "m";
  import.lines.push_back(l);
  const RecallSheet sheet = recall_sheet(*set, *build, import);
  CHECK(sheet.sheet.find("soldier,,line,What became of the soldier I brought in?") != std::string::npos);
  CHECK(sheet.sheet.find(",reply,\"He lived, and he sends his thanks.\"") != std::string::npos);
  CHECK(sheet.sheet.find("right, in the prompt") != std::string::npos);
  CHECK(sheet.summary["memories"] == 500);
  CHECK(sheet.summary["right_in_prompt"] == 1);
  CHECK(sheet.summary["idle_brought"] == 0);
  CHECK(sheet.printed.find("He lived") == std::string::npos);  // numbers alone
}
