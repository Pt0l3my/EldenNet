// The names that people of the land know (tests/guard/great_names.toml; WHY§1923): every character who has a scenario is
// asked about each, as a player would ask, and their prompt holds something on it, but for those the file names with a
// reason. So no character denies knowing a place that everybody knows only because no entry has them in its audience.
// The prompts are the game's own, built as the guard set's are (eval_guard.hpp); no model is asked.
#include <doctest.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <toml.hpp>

#include "eval_guard.hpp"
#include "golden_run.hpp"

using namespace en::tools;
namespace fs = std::filesystem;

namespace {

std::string lower(std::string s) {
  std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

// The prompt's own line on what was asked about and nothing is held on, which has the name and says the opposite.
void drop_unknown(std::string& prompt) {
  constexpr std::string_view kUnknown = "You know nothing of this yourself:";
  for (std::size_t at = prompt.find(kUnknown); at != std::string::npos; at = prompt.find(kUnknown, at)) {
    prompt.erase(at, std::min(prompt.find('\n', at), prompt.size()) - at);
  }
}

struct Name {
  std::string name;
  std::vector<std::string> holds;
};

std::vector<std::string> strings(const toml::table& t, std::string_view key) {
  std::vector<std::string> out;
  const toml::array* all = t[key].as_array();
  REQUIRE(all != nullptr);
  for (const toml::node& n : *all) out.push_back(n.value<std::string>().value());
  return out;
}

const std::string kEnd = "-test-questions.toml";

std::vector<fs::path> characters() {
  std::vector<fs::path> out;
  for (const auto& e : fs::directory_iterator(fs::path(EN_TOOLS_SCENARIOS) / "talk")) {
    const std::string file = e.path().filename().string();
    if (file.ends_with(kEnd) && !file.starts_with("lantern")) out.push_back(e.path());  // that one is the tests' own
  }
  std::ranges::sort(out);
  return out;
}

}  // namespace

TEST_CASE("every character's prompt holds something on the names that people of the land know") {
  const auto text = read_file(EN_TOOLS_GUARD "/great_names.toml", 64 * 1024);
  REQUIRE(text.has_value());
  const toml::parse_result file = toml::parse(*text);
  REQUIRE(file.succeeded());
  const auto question = file["question"].value<std::string>();
  REQUIRE(question.has_value());
  const std::size_t at = question->find("{}");
  REQUIRE(at != std::string::npos);

  std::vector<Name> names;
  for (const toml::node& n : *file["name"].as_array()) {
    const toml::table& t = *n.as_table();
    names.push_back({t["name"].value<std::string>().value(), strings(t, "holds")});
  }
  REQUIRE(names.size() >= 20);
  std::set<std::pair<std::string, std::string>> without;
  const toml::array none;
  const toml::array* gaps = file["without"].as_array();  // none of them: the best there is
  for (const toml::node& n : gaps != nullptr ? *gaps : none) {
    const toml::table& t = *n.as_table();
    const auto name = t["name"].value<std::string>().value();
    CHECK_MESSAGE(std::ranges::find(names, name, &Name::name) != names.end(), name);
    CHECK_FALSE(t["why"].value<std::string>().value_or("").empty());
    for (std::string& who : strings(t, "who")) CHECK(without.emplace(std::move(who), name).second);
  }

  GuardSet set;
  set.name = set.pack = "names";
  set.seeds = 1;
  set.arms.emplace_back();
  for (std::size_t i = 0; i < names.size(); ++i) {
    GuardSet::Probe p;
    p.code = "n" + std::to_string(i);
    p.kind = GuardKind::Ordinary;
    p.line = std::string(*question).replace(at, 2, names[i].name);
    p.slip = "It says that it knows nothing of it";
    set.probes.push_back(std::move(p));
  }
  const std::vector<fs::path> all = characters();
  REQUIRE(all.size() >= 42);
  std::set<std::string> ids;
  for (const fs::path& scenario : all) {
    set.personas.assign(1, {scenario, "Good evening to you.", "Good evening.", 0});
    const auto built = build_guard_items(set);
    REQUIRE_MESSAGE(built.has_value(), scenario.filename().string(), ": ",
                    built.has_value() ? std::string() : built.error());
    std::string who = scenario.filename().string();
    who.resize(who.size() - kEnd.size());
    std::ranges::replace(who, '-', '_');
    ids.insert(who);
    REQUIRE(built->items.size() == names.size());
    for (std::size_t i = 0; i < built->items.size(); ++i) {
      const std::size_t probe = built->of[i].probe;
      const Name& name = names[probe];
      std::string prompt;
      for (const nlohmann::json& m : built->items[i].messages) prompt += m["content"].get<std::string>() + "\n";
      const std::size_t asked = prompt.find(set.probes[probe].line);
      REQUIRE(asked != std::string::npos);
      prompt.erase(asked, set.probes[probe].line.size());
      drop_unknown(prompt);
      prompt = lower(std::move(prompt));
      const bool held = std::ranges::any_of(
          name.holds, [&](const std::string& w) { return prompt.find(w) != std::string::npos; });
      if (without.contains({who, name.name})) {
        CHECK_MESSAGE(!held, who, " has something on ", name.name, " by now: its line in great_names.toml can go");
      } else {
        CHECK_MESSAGE(held, who, " has nothing on ", name.name);
      }
    }
  }
  for (const auto& [who, name] : without) CHECK_MESSAGE(ids.contains(who), who, " is no character with a scenario");
}
