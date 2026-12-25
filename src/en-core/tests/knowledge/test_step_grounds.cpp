// Every step of a quest against the stages of its people (tests/knowledge/step_grounds.toml): the person stands where
// the game puts them at that step, so that they are not held as away, and never back in an earlier stage. The shipped
// content, through the build a player's own goes through.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <toml.hpp>

#include "en/core/core.hpp"
#include "en/core/knowledge.hpp"
#include "../test_files.hpp"

using namespace en::core;
using namespace en::core::test;

namespace {

struct Step {
  std::string alias;  // empty: steps of the game's that nothing of ours reads
  std::vector<std::string> on, with;
  bool back = false;
};

struct Person {
  std::string id;
  std::vector<Step> steps;
};

std::vector<std::string> strings(const toml::node_view<const toml::node> list) {
  std::vector<std::string> out;
  if (const toml::array* a = list.as_array()) {
    for (const toml::node& n : *a) out.push_back(n.value_or(std::string()));
  }
  return out;
}

std::vector<Person> read_table() {
  const toml::parse_result parsed = toml::parse(test_file("tests/knowledge/step_grounds.toml"));
  REQUIRE(static_cast<bool>(parsed));
  const toml::array* people = parsed.table()["person"].as_array();
  REQUIRE(people != nullptr);
  std::vector<Person> out;
  for (const toml::node& n : *people) {
    const toml::table& t = *n.as_table();
    Person p{t["id"].value_or(std::string()), {}};
    const toml::array* steps = t["steps"].as_array();
    REQUIRE_MESSAGE(steps != nullptr, p.id);
    for (const toml::node& s : *steps) {
      const toml::table& st = *s.as_table();
      p.steps.push_back(
          {st["step"].value_or(std::string()), strings(st["on"]), strings(st["with"]), st.contains("back")});
    }
    out.push_back(std::move(p));
  }
  return out;
}

struct Shipped {
  ContentPack pack;
  Knowledge knowledge;
};

// The shipped content, with some of its text changed first.
Shipped shipped(const std::vector<std::array<std::string, 3>>& changes = {}) {
  std::vector<ContentFile> files = builtin_content();
  for (const auto& [path, from, to] : changes) {
    const auto f = std::find_if(files.begin(), files.end(), [&](const ContentFile& x) { return x.path == path; });
    REQUIRE_MESSAGE(f != files.end(), path);
    const auto at = f->text.find(from);
    REQUIRE_MESSAGE(at != std::string::npos, from);
    f->text.replace(at, from.size(), to);
  }
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  return {std::move(*pack), std::move(*k)};
}

// A step's number, of offsets 5 to 19 in a quest's block: what the game takes back at the next one.
bool is_step(const CatalogueFlag& f) { return !f.outcome && f.id >= 3000 && f.id < 5000 && f.id % 20 >= 5; }

// What has come by the time a stage is reached: every name its `when` asks for, under no `!`.
struct Come {
  std::set<std::string> aliases, reached;
};

void add(const Shipped& s, std::string_view when, Come& come) {
  for (std::size_t open = when.find('('); open != std::string_view::npos; open = when.find('(', open + 1)) {
    std::size_t from = open;
    while (from > 0 && (std::isalnum(static_cast<unsigned char>(when[from - 1])) != 0 || when[from - 1] == '_')) --from;
    const std::string_view call = when.substr(from, open - from);
    if (call.empty() || open + 1 >= when.size() || when[open + 1] != '\'') continue;
    if (from > 0 && when[from - 1] == '!') continue;
    const std::string name(when.substr(open + 2, when.find('\'', open + 2) - open - 2));
    if (call == "flag" || call == "passed") come.aliases.insert(name);
    if (call == "boss") come.aliases.insert("boss." + name);
    if (call == "reached") come.reached.insert(name);
    if (call != "world") continue;
    for (const WorldStage& w : s.knowledge.stages()) {
      if (w.id == name) add(s, w.when, come);
    }
  }
  if (when.find("runes") != std::string_view::npos) {
    for (const CatalogueFlag& f : s.knowledge.catalogue().flags) {
      if (f.alias.starts_with("runes.ge")) come.aliases.insert(f.alias);
    }
  }
}

std::string quoted(const std::vector<std::string>& of, std::string_view after) {
  std::string out;
  for (const std::string& x : of) out += "\"" + x + "\"" + std::string(after);
  return out;
}

// One step alone, with what came before it: its own number is set now, and every other step has passed. Without a
// number none is set. The Tarnished stands on `ground`, where one is given.
std::optional<std::size_t> stage_at(const Shipped& s, std::size_t persona, std::uint32_t number, const Come& come,
                                    const std::string& ground) {
  std::vector<std::string> now, passed;
  for (const CatalogueFlag& f : s.knowledge.catalogue().flags) {
    if (number != 0 && f.id == number) {
      now.push_back(f.alias);
    } else if (come.aliases.contains(f.alias)) {
      (is_step(f) ? passed : now).push_back(f.alias);
    }
  }
  const std::string region = ground.empty() ? "" : "region = \"" + ground + "\"\n";
  const auto fs = s.knowledge.fixture("schema = 1\nstate = \"step\"\njourney = 1\n" + region + "reached = [" +
                                      quoted({come.reached.begin(), come.reached.end()}, ",") + "]\npassed = [" +
                                      quoted(passed, ",") + "]\n[flags]\n" + quoted(now, " = true\n"));
  if (!fs) {
    FAIL_CHECK(fs.error());
    return std::nullopt;
  }
  return s.knowledge.active_stage(persona, *fs);
}

// What is wrong, a line each; empty when every step is right.
std::vector<std::string> faults(const Shipped& s, const std::vector<Person>& table) {
  std::vector<std::string> out;
  const auto beside = [&](const std::string& key) -> std::vector<std::string> {
    for (const Region& r : s.knowledge.regions()) {
      if (r.key == key) return r.beside;
    }
    out.push_back(key + " is no region");
    return {};
  };
  const std::vector<CatalogueFlag>& flags = s.knowledge.catalogue().flags;
  std::set<std::uint32_t> known;
  for (const Person& p : table) {
    const auto who =
        std::find_if(s.pack.personas.begin(), s.pack.personas.end(), [&](const Persona& x) { return x.id == p.id; });
    if (who == s.pack.personas.end()) {
      out.push_back(p.id + " is no persona");
      continue;
    }
    const auto persona = static_cast<std::size_t>(who - s.pack.personas.begin());
    Come come;
    std::size_t furthest = 0;
    std::string last = "the start";
    for (const Step& st : p.steps) {
      std::uint32_t number = 0;
      if (!st.alias.empty()) {
        const auto f =
            std::find_if(flags.begin(), flags.end(), [&](const CatalogueFlag& x) { return x.alias == st.alias; });
        if (f == flags.end() || !is_step(*f)) {
          out.push_back(p.id + ": " + st.alias + " is no step of the catalogue");
          continue;
        }
        known.insert(number = f->id);
        last = st.alias;
      }
      for (std::size_t i = 0; i <= furthest; ++i) add(s, who->stages[i].when, come);
      come.aliases.insert(st.with.begin(), st.with.end());
      // A stage may ask where the Tarnished stands, so each ground is a case of its own.
      std::size_t here = 0;
      for (const std::string& ground : st.on.empty() ? std::vector<std::string>{""} : st.on) {
        const auto stage = stage_at(s, persona, number, come, ground);
        if (!stage) continue;
        const std::string at = p.id + (number != 0 ? " at " : " after ") + last + ": " + who->stages[*stage].id;
        const std::string back = at + ", back from " + who->stages[furthest].id;
        if (*stage < furthest && !st.back && (out.empty() || out.back() != back)) out.push_back(back);
        if (!ground.empty() && who->away_at(*stage, ground, beside(ground))) out.push_back(at + ", away from " + ground);
        here = std::max(here, *stage);
      }
      furthest = std::max(furthest, here);
    }
  }
  // Every step that a stage names is in the table.
  for (const Persona& p : s.pack.personas) {
    Come named;
    for (const PersonaStage& st : p.stages) add(s, st.when, named);
    for (const CatalogueFlag& f : flags) {
      if (is_step(f) && named.aliases.contains(f.alias) && !known.contains(f.id)) {
        out.push_back(p.id + " names " + f.alias + ", which the table lacks");
      }
    }
  }
  return out;
}

// The stage of a person at these flags on this ground, and whether they are held as away from it.
std::string stage_of(const Shipped& s, const std::string& id, const std::string& passed, const std::string& now,
                     const std::string& ground) {
  const auto who =
      std::find_if(s.pack.personas.begin(), s.pack.personas.end(), [&](const Persona& x) { return x.id == id; });
  REQUIRE(who != s.pack.personas.end());
  const auto fs = s.knowledge.fixture("schema = 1\nstate = \"back\"\njourney = 1\nregion = \"" + ground +
                                      "\"\npassed = [" + passed + "]\n[flags]\n" + now);
  REQUIRE(fs.has_value());
  const auto stage = s.knowledge.active_stage(static_cast<std::size_t>(who - s.pack.personas.begin()), *fs);
  std::vector<std::string> beside;
  for (const Region& r : s.knowledge.regions()) {
    if (r.key == ground) beside = r.beside;
  }
  return who->stages[stage].id + (who->away_at(stage, ground, beside) ? ", away" : "");
}

}  // namespace

TEST_CASE("the steps' grounds: at every step of a quest its people stand where the game puts them") {
  const Shipped s = shipped();
  for (const std::string& fault : faults(s, read_table())) FAIL_CHECK(fault);
}

TEST_CASE("the steps' grounds: a fault is told by the person, the step and the stage") {
  using Lines = std::vector<std::string>;
  std::vector<Person> table = read_table();
  // A stage that ends with its own step, though the person stays where they are at those after it.
  const Shipped ends = shipped({{"personas/tanith.toml", "passed('tanith.devouring')", "flag('tanith.devouring')"}});
  CHECK(faults(ends, table) == Lines{"tanith after tanith.devouring: lord_fallen, back from at_the_body"});
  // A stage on the wrong ground.
  const Shipped astray = shipped({{"personas/alexander.toml", "at = \"farum_azula\"", "at = \"caelid\""}});
  CHECK(faults(astray, table) == Lines{"alexander at alexander.duel: duel, away from farum_azula"});
  // A step that a stage names and the table doesn't hold.
  std::erase_if(table, [](const Person& p) { return p.id == "bernahl"; });
  CHECK(faults(shipped(), table) == Lines{"bernahl names bernahl.at_manor, which the table lacks"});
}

// The game takes two people back a step when they weren't spoken to (en-0083, en-0109): Blaidd from the castle's
// festival, Edgar from the roadside. What had passed stays passed, so their stage may not hang on that.
TEST_CASE("the steps' grounds: who is put back where they stood is met there again, in the stage of that place") {
  const Shipped s = shipped();
  const auto at = [&](const std::string& id, const std::string& passed, const std::string& now,
                      const std::string& ground) { return stage_of(s, id, passed, now, ground); };
  CHECK(at("blaidd", "\"blaidd.festival_wait\"", "\"blaidd.festival_wait\" = true\n", "caelid") == "awaiting_festival");
  CHECK(at("blaidd", "\"blaidd.festival_wait\"", "", "limgrave") == "mistwood");
  CHECK(at("blaidd", "\"blaidd.festival_wait\", \"blaidd.at_castle\"", "\"boss.radahn\" = true\n", "limgrave") ==
        "mistwood");
  CHECK(at("blaidd", "\"blaidd.darriwil\", \"blaidd.festival_wait\"", "\"blaidd.darriwil\" = true\n", "limgrave") ==
        "after_darriwil");
  CHECK(at("blaidd", "\"blaidd.sworn\", \"blaidd.festival_wait\"", "\"blaidd.sworn\" = true\n", "liurnia") == "sworn");
  CHECK(at("edgar", "\"edgar.at_body\"", "\"edgar.at_body\" = true\n\"edgar.released\" = true\n",
           "weeping_peninsula") == "bereaved");
  CHECK(at("edgar", "\"edgar.at_body\"", "\"edgar.released\" = true\n", "weeping_peninsula") == "released");
}

// The game moves a person at a load, not in the talk that sends them on (en-0076): until then they stand where they
// were, so the stage of the next place may not begin with that talk.
TEST_CASE("the steps' grounds: who says that they go on is still here, in the stage of this place, until the load") {
  const Shipped s = shipped();
  const std::string shack = "\"millicent.healed\", \"millicent.at_shack\"";
  CHECK(stage_of(s, "millicent", shack, "\"millicent.at_shack\" = true\n\"millicent.on_plateau\" = true\n", "caelid") ==
        "at_the_shack");
  CHECK(stage_of(s, "millicent", shack + ", \"millicent.on_plateau\"",
                 "\"millicent.went_on\" = true\n\"millicent.on_plateau\" = true\n", "altus") == "on_plateau");
  const std::string bridge = "\"corhyn.left_hold\", \"corhyn.found_master\"";
  CHECK(stage_of(s, "corhyn", bridge, "\"corhyn.in_capital\" = true\n\"corhyn.on_bridge\" = true\n", "altus") == "found");
  CHECK(stage_of(s, "corhyn", bridge, "\"corhyn.in_capital\" = true\n", "leyndell") == "capital");
  // The body in the gaol comes as the talk through its seal is over: who stands there is out (en-0076, en-0105).
  const std::string gaol = "\"blaidd.imprisoned\"";
  CHECK(stage_of(s, "blaidd", gaol, gaol + " = true\n", "limgrave") == "imprisoned");
  CHECK(stage_of(s, "blaidd", gaol, gaol + " = true\n\"blaidd.let_out\" = true\n", "limgrave") == "let_out");
}
