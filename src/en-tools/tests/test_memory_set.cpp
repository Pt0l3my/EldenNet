// The memory job outside the game (eval_memory.hpp; proposal 0023): a talk is the job's own request with what the
// journal held before it, and a reply is read as the job reads one, on replies written by hand here (never from a run).
#include <doctest.h>

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "eval_memory.hpp"
#include "golden_run.hpp"  // read_file

using namespace en::tools;
using nlohmann::json;

namespace {

MemorySet shipped() {
  const auto text = read_file(EN_TOOLS_RECALL "/talks.toml", 64 * 1024);
  REQUIRE(text.has_value());
  CHECK(is_memory_set(*text));
  const auto probes = read_file(EN_TOOLS_C11 "/c11.toml", 256 * 1024);
  REQUIRE(probes);
  CHECK_FALSE(is_memory_set(*probes));  // it goes its own way (probe_set_kind)
  auto set = parse_memory_set(*text, EN_TOOLS_RECALL);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  return std::move(*set);
}

MemoryAsks made(const MemorySet& set) {
  auto asks = MemoryAsks::make(set);
  REQUIRE_MESSAGE(asks.has_value(), (asks.has_value() ? std::string() : asks.error()));
  return std::move(*asks);
}

std::size_t at(const MemorySet& set, const std::string& id) {
  for (std::size_t i = 0; i < set.talks.size(); ++i) {
    if (set.talks[i].id == id) return i;
  }
  FAIL("no talk ", id);
  return 0;
}

json memory(json id, const std::string& text, const std::string& weight) {
  return {{"id", std::move(id)},  {"text", text},    {"basis", "said"},          {"weight", weight},
          {"about", "tarnished"}, {"refs", {"L1"}}, {"check_key", nullptr},     {"emotion", "calm"},
          {"tags", json::array()}, {"subjects", {"lit windows", "the far shore"}}};
}

std::string reply(json keepsakes, json keep, json over) {
  return json{{"summary", "The Tarnished came back from the far shore."},
              {"keep", std::move(keep)},
              {"keepsakes", std::move(keepsakes)},
              {"over", std::move(over)},
              {"told_name", nullptr},
              {"feeling", ""},
              {"disposition_delta", 0}}
      .dump();
}

}  // namespace

TEST_CASE("a set of talks: each is the job's own request, with the memories the journal held") {
  const MemorySet set = shipped();
  REQUIRE(set.talks.size() == 14);
  const MemoryAsks asks = made(set);
  REQUIRE(asks.items().size() == 14);
  const std::size_t kept = at(set, "05-promise-kept");
  const std::string prompt = asks.items()[kept].messages.dump();
  CHECK(prompt.find("THE JOURNAL SO FAR") != std::string::npos);
  CHECK(prompt.find("k1 [said, weighty, about tarnished") != std::string::npos);
  CHECK(prompt.find(set.talks[kept].lines[2].text) != std::string::npos);
  CHECK(prompt.find(set.talks[kept].after[0].second) == std::string::npos);  // never what should come of it
  const auto pack = memory_jobpack(set, asks);
  REQUIRE_MESSAGE(pack.has_value(), (pack.has_value() ? std::string() : pack.error()));
  CHECK(pack->items == 14);
  CHECK(pack->runs == 42);
  CHECK(jobpack_text(*pack) == jobpack_text(*memory_jobpack(set, made(set))));
}

TEST_CASE("a set of talks: a reply is read as the job reads one, and the sheet names no server and no model") {
  const MemorySet set = shipped();
  const MemoryAsks asks = made(set);
  const std::size_t kept = at(set, "05-promise-kept"), over = at(set, "10-small-matter-over");
  // One changed under its own id, one new beside it.
  const MemoryAsks::Read r =
      asks.read(kept,
                reply({memory("k1", "The Tarnished counted the lit windows of the academy for me: forty-one.", "weighty"),
                       memory(nullptr, "The Tarnished counts everything twice.", "passing")},
                      json::array(), json::array()),
                "stop");
  CHECK(r.failure.empty());
  REQUIRE(r.memories.size() == 2);
  const auto what = [&](const MemoryAsks::Read& of, const std::string& id) {
    for (const MemoryAsks::Read::One& m : of.memories) {
      if (m.id == id) return m.what;
    }
    return std::string("not there");
  };
  CHECK(what(r, "k1") == "changed");
  CHECK(what(r, "k2") == "new");
  CHECK(r.memories[0].subjects == "lit windows; the far shore");
  // Kept as it was; said to be over; and no JSON at all.
  CHECK(what(asks.read(kept, reply(json::array(), {"k1"}, json::array()), "stop"), "k1") == "as it was");
  CHECK(what(asks.read(over, reply(json::array(), json::array(), {"k1"}), "stop"), "k1") == "over");
  CHECK(what(asks.read(over, reply(json::array(), json::array(), json::array()), "stop"), "k1") == "off the list");
  CHECK_FALSE(asks.read(kept, "I would rather not.", "stop").failure.empty());

  std::string text;
  for (std::size_t i = 0; i < asks.items().size(); ++i) {
    for (int run = 1; run <= set.seeds; ++run) {
      text += json({{"item", i + 1},
                    {"id", asks.items()[i].id},
                    {"run", run},
                    {"ok", true},
                    {"server", "slot1"},
                    {"model", "invented-a.gguf"},
                    {"reply", run == 3 ? std::string("no") : reply(json::array(), {"k1"}, json::array())},
                    {"finish_reason", "stop"}})
                  .dump() +
              "\n";
    }
  }
  X1Import import;
  read_jobrunner_results(text, 1, asks.items(), import);
  const MemorySheet sheet = memory_sheet(set, asks, import);
  CHECK(sheet.sheet.find("slot") == std::string::npos);
  CHECK(sheet.sheet.find("invented") == std::string::npos);
  CHECK(sheet.sheet.find("should: changed") != std::string::npos);
  CHECK(sheet.printed.find("far shore") == std::string::npos);  // no word of a reply in what it prints
  CHECK(sheet.summary["models"][0]["replies"] == 42);
  CHECK(sheet.summary["models"][0]["taken"] == 28);
}

TEST_CASE("a set of talks: a talk that isn't in form is refused by its line, and no word of it is quoted") {
  const std::string good =
      "who = \"kale\"\n[[line]]\nwho = \"tarnished\"\ntext = \"hey\"\n[after]\nnew = []\nchanged = []\nstays = []\n"
      "over = []\nwrong = []\n";
  CHECK(parse_memory_talk("a", good).has_value());
  const auto refused = [&](const std::string& from, const std::string& to) {
    std::string t = good;
    t.replace(t.find(from), from.size(), to);
    const auto r = parse_memory_talk("a", t);
    return r.has_value() ? std::string() : r.error();
  };
  CHECK(refused("who = \"tarnished\"", "who = \"roderika\"").find("a: line 2: line: who") == 0);
  CHECK(refused("over = []\n", "") == "a: after.over: a list");
  CHECK(refused("who = \"kale\"\n", "who = \"kale\"\nmood = 1\n").find("a key that isn't known") != std::string::npos);
  CHECK(refused("[[line]]", "[[before]]\nid = \"k1\"\ntext = \"x\"\nbasis = \"said\"\nabout = \"self\"\nweight = "
                            "\"kept\"\n[[line]]")
            .find("a: line 2: before") == 0);
}
