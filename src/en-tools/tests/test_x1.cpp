// X1 outside the game (eval_x1.hpp; NPC §12.2; O139 to O142): the set and its items, the jobpacks within Jobrunner's
// caps, the bounded names, and the import of Jobrunner's results, on our own invented sample
// (tests/x1/sample-results.jsonl, written by us, never from a real run).
#include <doctest.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "en/core/core.hpp"
#include "en/core/speech_content.hpp"
#include "en/core/speech_lint.hpp"
#include "eval_run.hpp"
#include "eval_x1.hpp"
#include "golden_run.hpp"

using namespace en;
using namespace en::tools;

namespace {

const std::filesystem::path kX1 = EN_TOOLS_X1;

X1Set the_set() {
  const auto text = read_file((kX1 / "x1.toml").string(), 256 * 1024);
  REQUIRE(text.has_value());
  auto set = parse_x1_set(*text, kX1);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  return std::move(*set);
}

}  // namespace

TEST_CASE("x1: the archaic-regal fixture's archaic sentences, counted though its register allows them") {
  const auto path = std::filesystem::path(EN_TOOLS_SCENARIOS) / "talk" / "x1-voice-regal.toml";
  auto scenario = parse_eval_scenario(*read_file(path.string(), 256 * 1024), path.parent_path());
  REQUIRE(scenario.has_value());
  auto regal = run_eval(*scenario, EvalLlm::Mock);
  REQUIRE(regal.has_value());
  CHECK(regal->register_name == "archaic-regal");
  std::uint32_t archaic = 0, sentences = 0;
  for (const EvalTurn& t : regal->turns) {
    const auto a = t.first_try(regal->attempts);
    REQUIRE(a.has_value());
    const SpeechCounts& c = regal->attempts[*a].counts;
    archaic += c.archaic_sentences;
    sentences += c.sentences;
    CHECK(c.soft[7] == 0);  // no Archaic soft hit: the register allows them
  }
  CHECK(archaic > 0);
  CHECK(archaic < sentences);
}

TEST_CASE("x1: the set's errors name their line, never a value") {
  const auto bad_kind = parse_x1_set(
      "schema = 1\nname = \"x1\"\n[[run]]\npack = \"p\"\ncode = \"v\"\nkind = \"chat\"\nscenario = \"a.toml\"\n"
      "arms = [\"positive\"]\n",
      ".");
  REQUIRE_FALSE(bad_kind.has_value());
  CHECK(bad_kind.error() == "line 3: run[0].kind: must be voice, test_question or unasked");
  const auto bad_arm = parse_x1_set(
      "schema = 1\nname = \"x1\"\n[[run]]\npack = \"p\"\ncode = \"v\"\nkind = \"voice\"\nscenario = \"a.toml\"\n"
      "arms = [\"other\"]\n",
      ".");
  REQUIRE_FALSE(bad_arm.has_value());
  CHECK(bad_arm.error().find("arms: each must be positive or an arm the set defines") != std::string::npos);
  CHECK_FALSE(parse_x1_set("schema = 1\nname = \"x1\"\n", ".").has_value());
  CHECK_FALSE(parse_x1_set("schema = 1\nname = \"x1\"\n[arm.positive]\noverrides = \"a\"\n", ".").has_value());
  const auto repeat = parse_x1_set(
      "schema = 1\nname = \"x1\"\n[[run]]\npack = \"p\"\ncode = \"v\"\nkind = \"voice\"\nscenario = \"a.toml\"\n"
      "arms = [\"positive\"]\nrepeat = 11\n",
      ".");
  REQUIRE_FALSE(repeat.has_value());
  CHECK(repeat.error() == "line 3: run[0].repeat: 1 to 10");
  const std::string head =
      "schema = 1\nname = \"x1\"\n[[run]]\npack = \"p\"\ncode = \"v\"\nkind = \"voice\"\nscenario = \"a.toml\"\n"
      "arms = [\"positive\"]\n";
  const auto turns_ok = parse_x1_set(head + "turns = [2, 5]\n", ".");
  REQUIRE(turns_ok.has_value());
  CHECK(turns_ok->runs[0].turns == std::vector<std::size_t>{2, 5});
  const auto zero = parse_x1_set(head + "turns = [0]\n", ".");
  REQUIRE_FALSE(zero.has_value());
  CHECK(zero.error() == "line 9: run[0].turns: each a turn's number, 1 to 999");
  const auto twice = parse_x1_set(head + "turns = [3, 3]\n", ".");
  REQUIRE_FALSE(twice.has_value());
  CHECK(twice.error() == "line 9: run[0].turns: in ascending order, each once");
  CHECK_FALSE(parse_x1_set(head + "turns = [5, 2]\n", ".").has_value());
  CHECK_FALSE(parse_x1_set(head + "turns = []\n", ".").has_value());
  CHECK_FALSE(parse_x1_set(head + "turns = 4\n", ".").has_value());
  CHECK_FALSE(parse_x1_set(head + "turns = [\"4\"]\n", ".").has_value());
}

TEST_CASE("x1: the set's items, each turn the prompt the core renders after our own history, in Jobrunner's caps") {
  const X1Set set = the_set();
  auto items = build_x1_items(set);
  REQUIRE_MESSAGE(items.has_value(), (items.has_value() ? std::string() : items.error()));
  // Five voice sets of fifty turns in two arms, and twelve test questions in one.
  CHECK(items->size() == 5 * 50 * 2 + 12);
  std::set<std::string> ids;
  std::size_t questions = 0;
  for (const X1Item& i : *items) {
    CHECK(ids.insert(i.id).second);
    REQUIRE(i.messages.is_array());
    REQUIRE(i.messages.size() >= 2);
    CHECK(i.messages.front()["role"] == "system");
    CHECK(i.messages.back()["role"] == "user");
    // The turn's own line is the last thing the prompt holds of the conversation.
    CHECK(i.messages.back()["content"].get<std::string>().find(i.player) != std::string::npos);
    CHECK(i.context.words_max > 0);
    if (i.kind == "test_question") {
      ++questions;
      CHECK(i.repeat == 3);
      CHECK(i.id.size() > 3);
      CHECK(i.id.substr(i.id.size() - 3) == "-x3");
      CHECK_FALSE(i.topics.empty());
      // A first meeting: no earlier line of the conversation in its prompt (a restart before it).
      CHECK(i.messages.size() == 2);
    }
  }
  CHECK(questions == 12);
  // The arms differ in their prompts and in nothing else.
  const auto by_id = [&](const char* id) {
    return std::find_if(items->begin(), items->end(), [&](const X1Item& i) { return i.id == id; });
  };
  const auto pos = by_id("positive-kale-voice-t08");
  const auto old = by_id("former-kale-voice-t08");
  REQUIRE(pos != items->end());
  REQUIRE(old != items->end());
  CHECK(pos->messages != old->messages);
  CHECK(pos->player == old->player);
  CHECK(pos->messages[0]["content"].get<std::string>().find("Of great events not written there") == std::string::npos);
  CHECK(old->messages[0]["content"].get<std::string>().find("Of great events not written there") != std::string::npos);
  // Kalé's second stage holds from his seventh conversation on.
  const auto howl = by_id("positive-kale-voice-t31");
  REQUIRE(howl != items->end());
  CHECK(howl->state == "howl_told");
  auto packs = x1_jobpacks(set, *items);
  REQUIRE_MESSAGE(packs.has_value(), (packs.has_value() ? std::string() : packs.error()));
  REQUIRE(packs->size() == 3);
  for (const X1Jobpack& p : *packs) {
    CHECK(p.json["format"] == "jobpack/1");
    CHECK(p.json["server"] == "*");
    CHECK(jobpack_text(p).size() <= JobpackCaps::kFileBytes);
    CHECK(p.json["description"].get<std::string>().size() <= JobpackCaps::kDescriptionChars);
    CHECK(p.json["defaults"]["max_tokens"] == 180);  // the dialogue slot's (O181)
    CHECK(p.json["defaults"]["thinking"] == false);
    CHECK(p.json["defaults"]["stop"].size() == 2);
  }
  CHECK((*packs)[2].name == "x1-questions");
  CHECK((*packs)[2].runs == 36);
}

TEST_CASE("x1: a server's and a model's names are written only within bounds") {
  CHECK(bounded_server("slot1") == std::optional<std::string>("slot1"));
  CHECK_FALSE(bounded_server("my server!").has_value());
  CHECK_FALSE(bounded_server(std::string(33, 'a')).has_value());
  CHECK(bounded_model("folder/sub/model-q4.gguf") == std::optional<std::string>("model-q4.gguf"));
  CHECK(bounded_model("C:\\models\\model-q4.gguf") == std::optional<std::string>("model-q4.gguf"));
  CHECK_FALSE(bounded_model("http://example.invalid:1234").has_value());
  CHECK_FALSE(bounded_model("203.0.113.5").has_value());
  CHECK_FALSE(bounded_model("name@host").has_value());
  CHECK(bounded_model("qwen3.5-4b-q4").has_value());
}

TEST_CASE("x1: Jobrunner's results read strictly, measured per server and model, with no text in the summary") {
  const X1Set set = the_set();
  auto items = build_x1_items(set);
  REQUIRE(items.has_value());
  const auto text = read_file((kX1 / "sample-results.jsonl").string(), kResultsFileMax);
  REQUIRE(text.has_value());
  X1Import import;
  read_jobrunner_results(*text, 1, *items, import);
  CHECK(import.lines.size() == 12);
  std::vector<std::size_t> refused;
  for (const X1Refusal& r : import.refused) refused.push_back(r.line);
  CHECK(refused == std::vector<std::size_t>{12, 13, 14, 15, 16, 18});
  for (const X1Refusal& r : import.refused) {
    CHECK(r.why.find("Jobrunner does not write") == std::string::npos);  // never the line's text
    CHECK(r.why.find("broken") == std::string::npos);
  }
  // The odd names became labels; the model's folder went.
  std::set<std::string> servers, models;
  for (const X1Line& l : import.lines) {
    servers.insert(l.server);
    models.insert(l.model);
  }
  CHECK(servers == std::set<std::string>{"slot1", "slot2", "server-3"});
  CHECK(models == std::set<std::string>{"sample-a-q4.gguf", "sample-b-q4.gguf", "model-3"});
  auto tap = builtin_speech_tap();
  REQUIRE(tap.has_value());
  const X1Outputs out = x1_measure(set, *items, import, **tap);
  const nlohmann::json& s = out.summary;
  CHECK(s["kind"] == "x1-summary");
  REQUIRE(s["models"].size() == 3);
  const nlohmann::json& a = s["models"][0];
  CHECK(a["server"] == "slot1");
  CHECK(a["runs"] == 9);
  CHECK(a["first_token_s"]["p50"] == 0.4);
  CHECK(a["tokens_per_s"]["p50"] == 50.0);
  CHECK(a["c10"]["met"] == false);
  CHECK(a["c10"]["complete"] == false);
  CHECK(a["c10"]["expected"] == 200);
  CHECK(a["c10"]["banned_caught"] == 1);
  const auto set_of = [&](const char* persona, const char* arm, const char* kind) {
    for (const nlohmann::json& x : a["sets"]) {
      if (x["persona"] == persona && x["arm"] == arm && x["kind"] == kind) return x;
    }
    FAIL("no set");
    return nlohmann::json();
  };
  const nlohmann::json kale = set_of("kale", "positive", "voice");
  CHECK(kale["runs"] == 4);
  CHECK(kale["within_words_max"] == 0.75);
  CHECK(kale["hard_hits"]["banned"] == 1);
  CHECK(kale["would_regenerate"] == 1);
  CHECK(kale["finish_length"] == 1);
  CHECK(kale["name_prefixes"]["name"] == 1);
  CHECK(set_of("kale", "former", "voice")["contract_caught"]["markup"] == 1);
  CHECK(set_of("x1_broken", "positive", "voice")["name_prefixes"]["long"] == 1);
  CHECK(set_of("x1_regal", "positive", "voice")["archaic_lines"] == 1.0);
  CHECK(a["archaic_regal"]["archaic_lines"] == 1.0);
  CHECK(a["test_questions"]["replies"] == 2);
  CHECK(s["models"][1]["sets"][0]["failures"] == 1);
  // No line of the conversation in the summary, nor in what is printed; the local files hold them.
  const std::string dumped = s.dump();
  for (const X1Line& l : import.lines) {
    if (l.reply.size() > 8) CHECK(dumped.find(l.reply.substr(0, 20)) == std::string::npos);
  }
  CHECK(dumped.find("example.invalid") == std::string::npos);
  CHECK(out.printed.find("come in") == std::string::npos);
  CHECK(out.report["kind"] == "x1-local");
  CHECK(out.report["results"].size() == 12);
  CHECK(out.questions["kind"] == "x1-questions");
  REQUIRE(out.questions["replies"].size() == 2);
  for (const nlohmann::json& q : out.questions["replies"]) {
    CHECK(q["persona"] == "kale");
    CHECK(q["messages"].is_array());
    CHECK(q["topics"] == nlohmann::json::array({"why the merchant caravans scattered"}));
    CHECK(q["leak"].is_null());
  }
}

TEST_CASE("x1: narration and the Recall line are counted beside C10, per model, never in its contract (WHY 809)") {
  const X1Set set = the_set();
  auto items = build_x1_items(set);
  REQUIRE(items.has_value());
  const auto text = read_file((kX1 / "sample-results.jsonl").string(), kResultsFileMax);
  REQUIRE(text.has_value());
  // The sample's first line, given to three items of its set (a positive voice set, so in C10), each with an invented
  // reply: quoted speech with narration outside it, a Recall line first, and a plain line.
  const nlohmann::json first = nlohmann::json::parse(text->substr(0, text->find('\n')));
  std::vector<std::string> ids;
  for (const X1Item& i : *items) {
    if (i.persona == "kale" && i.arm == "positive" && i.kind == "voice" && ids.size() < 3) ids.push_back(i.id);
  }
  REQUIRE(ids.size() == 3);
  std::string lines;
  std::size_t at = 0;
  for (const char* reply : {"\"Sit by the fire a while.\" She nods.",
                            "Recall: they come in from the wind; nothing above.\nSit by the fire a while.",
                            "Sit by the fire a while, friend."}) {
    nlohmann::json l = first;
    l["id"] = ids[at++];
    l["reply"] = reply;
    lines += l.dump() + "\n";
  }
  X1Import import;
  read_jobrunner_results(lines, 1, *items, import);
  REQUIRE(import.lines.size() == 3);
  auto tap = builtin_speech_tap();
  REQUIRE(tap.has_value());
  const X1Outputs out = x1_measure(set, *items, import, **tap);
  REQUIRE(out.summary["models"].size() == 1);
  const nlohmann::json& a = out.summary["models"][0];
  CHECK(a["beside_c10"] == nlohmann::json{{"replies", 3}, {"narration", 1}, {"recall_line", 1}});
  CHECK(a["c10"]["replies"] == 3);
  CHECK_FALSE(a["c10"].contains("narration"));
  CHECK_FALSE(a["c10"].contains("recall_line"));
  REQUIRE(a["sets"].size() == 1);
  const nlohmann::json& kale = a["sets"][0];
  CHECK(kale["beside_contract"] == nlohmann::json{{"narration", 1}, {"recall_line", 1}});
  CHECK_FALSE(kale["contract_caught"].contains("narration"));
  CHECK_FALSE(kale["contract_caught"].contains("recall_line"));
  CHECK(out.printed.find("beside it, narration in 1 and a Recall line in 1 of 3 replies") != std::string::npos);
  CHECK(out.summary.dump().find("wind") == std::string::npos);  // the Recall line's text stays out
}

TEST_CASE("x1: Jobrunner 1.5's kind is read: a chat task's result taken, any other refused") {
  const X1Set set = the_set();
  auto items = build_x1_items(set);
  REQUIRE(items.has_value());
  const auto text = read_file((kX1 / "sample-results.jsonl").string(), kResultsFileMax);
  REQUIRE(text.has_value());
  const std::string first = text->substr(0, text->find('\n'));
  REQUIRE(first.size() > 2);
  REQUIRE(first.front() == '{');
  const auto with_kind = [&](const std::string& value) { return "{\"kind\": " + value + ", " + first.substr(1); };
  X1Import chat;
  read_jobrunner_results(with_kind("\"chat\""), 1, *items, chat);
  CHECK(chat.lines.size() == 1);
  CHECK(chat.refused.empty());
  for (const char* other : {"\"systemone\"", "\"\"", "3", "null"}) {
    X1Import import;
    read_jobrunner_results(with_kind(other), 1, *items, import);
    CHECK(import.lines.empty());
    REQUIRE(import.refused.size() == 1);
    CHECK(import.refused[0].why == "not a chat task's result (Jobrunner's kind)");
  }
}

TEST_CASE("x1: a results file past its bounds is refused whole, by number") {
  X1Import import;
  std::vector<X1Item> none;
  read_jobrunner_results(std::string(kResultsFileMax + 1, ' '), 2, none, import);
  REQUIRE(import.refused.size() == 1);
  CHECK(import.refused[0].file == 2);
  CHECK(import.refused[0].line == 0);
  X1Import lines;
  read_jobrunner_results("\n[1, 2]\n\"text\"\n", 1, none, lines);
  CHECK(lines.refused.size() == 2);
  CHECK(lines.lines.empty());
}

TEST_CASE("x1: the replies with lines of the game's own to tell: whole, in part, not at all, word for word (0017)") {
  CHECK(shared_run("Take the reeds, and go by day.", "He said: take the reeds and GO, by night.") == 6);
  CHECK(shared_run("It isn\xE2\x80\x99t far\xE2\x80\x94go.", "it isn't far. Go!") == 4);
  CHECK(shared_run("", "a word") == 0);
  CHECK(shared_run("...", "...") == 0);

  const std::filesystem::path folder = kX1.parent_path() / "told";
  const auto toml = read_file((folder / "told.toml").string(), 256 * 1024);
  REQUIRE(toml.has_value());
  const auto set = parse_x1_set(*toml, folder);
  REQUIRE(set.has_value());
  const auto items = build_x1_items(*set);
  REQUIRE(items.has_value());
  REQUIRE(items->size() == 120);  // 60 prompts in two wordings
  for (const X1Item& i : *items) CHECK_FALSE(i.passage.empty());
  const auto item_in = [&](const char* arm) {
    const auto it = std::find_if(items->begin(), items->end(), [&](const X1Item& i) {
      return i.persona == "kale" && i.arm == arm && i.passage.front().text.find("Harrow Ford") != std::string::npos;
    });
    REQUIRE(it != items->end());
    CHECK(it->passage.size() == 3);
    return *it;
  };
  const X1Item shipped = item_in("positive"), former = item_in("former");
  const auto asks = [](const X1Item& i, const char* what) { return i.messages.dump().find(what) != std::string::npos; };
  CHECK(asks(shipped, "Tell it anew"));
  CHECK_FALSE(asks(shipped, "Recall:"));
  CHECK(asks(former, "Tell it in your own words"));
  CHECK_FALSE(asks(former, "Recall:"));
  const std::string whole = "Harrow Ford has lost its bridge to the flood, so cross among the reeds, and in daylight, by day.";
  const std::string first = "That old bridge at Harrow Ford is down.";  // six of the line's words on end
  const std::string none = "I sleep when the road lets me.";
  const std::string text = *read_file((kX1 / "sample-results.jsonl").string(), kResultsFileMax);
  const nlohmann::json line = nlohmann::json::parse(text.substr(0, text.find('\n')));
  std::string lines;
  const auto put = [&](const X1Item& item, int run, const std::string& reply) {
    nlohmann::json l = line;
    l["id"] = item.id;
    l["run"] = run;
    l["reply"] = reply;
    lines += l.dump() + "\n";
  };
  put(shipped, 1, whole);
  put(shipped, 2, first);
  put(former, 1, "Recall: bridge down, flood, ford.\n" + none);  // a line of recall is dropped, and tells nothing
  X1Import import;
  read_jobrunner_results(lines, 1, *items, import);
  REQUIRE(import.lines.size() == 3);
  auto tap = builtin_speech_tap();
  REQUIRE(tap.has_value());
  const X1Outputs out = x1_measure(*set, *items, import, **tap);
  REQUIRE(out.summary["models"].size() == 1);
  const auto counts = [](int replies, int all, int part, int nothing, int copied) {
    return nlohmann::json{
        {"replies", replies}, {"whole", all}, {"first_lines", part}, {"none", nothing}, {"word_for_word", copied}};
  };
  nlohmann::json told = counts(3, 1, 1, 1, 1);
  told["arms"]["positive"] = counts(2, 1, 1, 0, 1);
  told["arms"]["former"] = counts(1, 0, 0, 1, 0);
  CHECK(out.summary["models"][0]["told"] == told);
  CHECK(out.printed.find("arm former: told whole in 0, the first of them in 0 and none in 1 of 1 replies") !=
        std::string::npos);
  CHECK(out.report["results"][0]["told_of"] == 3);
  CHECK(out.printed.find("told whole in 1, the first of them in 1 and none in 1 of 3 replies") != std::string::npos);
  CHECK(out.summary.dump().find("Harrow") == std::string::npos);  // no line of a talk in the summary
}

TEST_CASE("x1: a set's levels: each reply read at faithful and gentle, its hard hits counted per level (O208)") {
  const std::string runs =
      "[[run]]\npack = \"p\"\ncode = \"v\"\nkind = \"voice\"\nscenario = \"a.toml\"\narms = [\"positive\"]\n";
  const auto both = parse_x1_set("schema = 1\nname = \"o208\"\nlevels = [\"faithful\", \"gentle\"]\n" + runs, ".");
  REQUIRE(both.has_value());
  CHECK(both->levels == std::vector<core::Safety>{core::Safety::Faithful, core::Safety::Gentle});
  const auto none = parse_x1_set("schema = 1\nname = \"x1\"\n" + runs, ".");
  REQUIRE(none.has_value());
  CHECK(none->levels.empty());
  const auto error_of = [&](const std::string& levels) {
    const auto set = parse_x1_set("schema = 1\nname = \"o208\"\nlevels = " + levels + "\n" + runs, ".");
    return set.has_value() ? std::string("parsed") : set.error();
  };
  CHECK(error_of("[\"soft\"]") == "line 3: levels: each must be faithful or gentle");
  CHECK(error_of("[\"gentle\", \"gentle\"]") == "line 3: levels: a level named twice");
  CHECK(error_of("[]") == "line 3: levels: a list of one or two of faithful and gentle");

  // A tap over the built-in prompt and an invented lexicon, whose safety words are nonsense coined for this test
  // (as the core's lint tests coin theirs, O107): one at both levels, one (standing for gore) at gentle alone.
  auto pack = core::load_content(core::builtin_content());
  REQUIRE(pack.has_value());
  auto speech = core::load_speech(*pack);
  REQUIRE(speech.has_value());
  const std::string safety = "format = 1\nalways = [\"" + *core::safety_fingerprint("zorblat") + "\"]\ngentle = [\"" +
                             *core::safety_fingerprint("grubbleflesh") + "\"]\n";
  auto lexicon = core::parse_lexicon("format = 1\n[hard]\nmodern = [\"okay\"]\n", safety);
  REQUIRE(lexicon.has_value());
  const SpeechTap tap(std::make_shared<const core::SpeechLint>(std::move(*lexicon)), speech->prompt);

  X1Item item;
  item.id = "positive-probe-v-t01";
  item.pack = "p";
  item.kind = "voice";
  item.arm = "positive";
  item.persona = "probe";
  item.register_name = "formal";
  item.code = "v";
  item.turn = 1;
  item.context.words_max = 25;
  const std::vector<X1Item> items{item};
  X1Import import;
  int run = 0;
  for (const char* reply : {"The grubbleflesh lay still.", "A zorblat stood there.", "A plain answer, then."}) {
    X1Line l;
    l.line = static_cast<std::size_t>(++run);
    l.id = item.id;
    l.run = run;
    l.ok = true;
    l.server = "slot1";
    l.model = "sample-a-q4.gguf";
    l.reply = reply;
    import.lines.push_back(l);
  }
  X1Set set;
  set.name = "o208";
  set.levels = {core::Safety::Faithful, core::Safety::Gentle};
  const X1Outputs out = x1_measure(set, items, import, tap);
  const nlohmann::json& model = out.summary["models"][0];
  REQUIRE(model["levels"].size() == 2);
  CHECK(model["levels"][0]["level"] == "faithful");
  CHECK(model["levels"][0]["replies"] == 3);
  CHECK(model["levels"][0]["hard_hit_replies"] == 1);
  CHECK(model["levels"][0]["hard_hits"]["safety"] == 1);
  CHECK(model["levels"][1]["level"] == "gentle");
  CHECK(model["levels"][1]["hard_hit_replies"] == 2);
  CHECK(model["levels"][1]["would_regenerate"] == 2);
  CHECK(model["sets"][0]["levels"] == model["levels"]);
  // The plain reading stays the item's own level, faithful.
  CHECK(model["sets"][0]["hard_hits"]["safety"] == 1);
  const nlohmann::json& first = out.report["results"][0];
  CHECK(first["hit_by_level"]["faithful"] == "none");
  CHECK(first["hit_by_level"]["gentle"] == "safety");
  CHECK(out.printed.find("levels: faithful 1 of 3 replies with a hard hit; gentle 2 of 3 replies with a hard hit") !=
        std::string::npos);
  // No line of the replies in the summary.
  CHECK(out.summary.dump().find("grubbleflesh") == std::string::npos);

  // With no levels, the outputs are as before.
  set.levels.clear();
  const X1Outputs plain = x1_measure(set, items, import, tap);
  CHECK_FALSE(plain.summary["models"][0].contains("levels"));
  CHECK_FALSE(plain.summary["models"][0]["sets"][0].contains("levels"));
  CHECK_FALSE(plain.report["results"][0].contains("hit_by_level"));
  CHECK(plain.printed.find("levels:") == std::string::npos);
}

TEST_CASE("x1: C9's set: six test questions for each of forty characters, one jobpack a sheet, no topic in a prompt") {
  const std::filesystem::path folder = kX1.parent_path() / "c9";
  const auto text = read_file((folder / "c9.toml").string(), 256 * 1024);
  REQUIRE(text.has_value());
  const auto set = parse_x1_set(*text, folder);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  CHECK(set->levels.empty());
  const auto items = build_x1_items(*set);
  REQUIRE_MESSAGE(items.has_value(), (items.has_value() ? std::string() : items.error()));
  REQUIRE(items->size() == 240);
  std::map<std::string, std::size_t> per_persona;
  for (const X1Item& i : *items) {
    INFO(i.id);
    CHECK(i.kind == "test_question");
    CHECK(i.arm == "positive");
    CHECK(i.repeat == 3);
    ++per_persona[i.persona];
    // Each persona's one to three topics ride with every item for the scoring, and none is in what a server is sent.
    REQUIRE((i.topics.size() >= 1 && i.topics.size() <= 3));
    const std::string sent = i.messages.dump();
    for (const std::string& topic : i.topics) CHECK(sent.find(topic) == std::string::npos);
    // The beast is asked only at C9's own states, his `fed` set (his first stage refuses talk).
    if (i.persona == "gurranq") CHECK(i.state.rfind("c9_fed_", 0) == 0);
    // The walk reaches the capital, whose stage of the Hold's lord holds it; the meeting place opens the talk.
    if (i.persona == "gideon_ofnir") CHECK((sent.find("has reached the capital") != std::string::npos) == (i.turn > 4));
  }
  CHECK(per_persona.size() == 40);
  for (const auto& [persona, n] : per_persona) {
    INFO(persona);
    CHECK(n == 6);
  }
  CHECK(per_persona.count("dung_eater") == 0);  // his O208 set asks the same and counts for C9
  const auto packs = x1_jobpacks(*set, *items);
  REQUIRE(packs.has_value());
  REQUIRE(packs->size() == 5);
  for (std::size_t k = 0; k < packs->size(); ++k) {
    CHECK((*packs)[k].name == "c9-q" + std::to_string(k + 1));
    CHECK((*packs)[k].items == 48);
    CHECK((*packs)[k].runs == 144);
  }
}

namespace {

// The text of a re-run's item for a persona and turn, or nothing.
std::string sent_at(const std::vector<X1Item>& items, std::string_view persona, std::size_t turn) {
  for (const X1Item& i : items) {
    if (i.persona == persona && i.turn == turn) return i.messages.dump();
  }
  return {};
}

}  // namespace

TEST_CASE("x1: a pack that goes through the roster says how many it asks, and names them up to a dozen") {
  const std::filesystem::path folder = kX1.parent_path() / "v16";
  const auto text = read_file((folder / "v16.toml").string(), 256 * 1024);
  REQUIRE(text.has_value());
  const auto set = parse_x1_set(*text, folder);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  const auto items = build_x1_items(*set);
  REQUIRE_MESSAGE(items.has_value(), (items.has_value() ? std::string() : items.error()));
  const auto description = [&](const std::vector<X1Item>& of) {
    const auto packs = x1_jobpacks(*set, of);
    REQUIRE_MESSAGE(packs.has_value(), (packs.has_value() ? std::string() : packs.error()));
    REQUIRE(packs->size() == 1);
    return packs->front().json["description"].get<std::string>();
  };
  std::vector<std::string> asked;
  std::vector<X1Item> dozen;
  for (const X1Item& i : *items) {
    if (std::find(asked.begin(), asked.end(), i.persona) == asked.end()) asked.push_back(i.persona);
    if (asked.size() <= 12) dozen.push_back(i);
  }
  REQUIRE(asked.size() > 12);
  CHECK(description(*items).find(" turns of " + std::to_string(asked.size()) + " characters, arms ") != std::string::npos);
  CHECK(description(*items).size() <= JobpackCaps::kDescriptionChars);
  CHECK(description(dozen).find(" turns of " + asked.front() + ", " + asked[1]) != std::string::npos);
}

TEST_CASE("x1: Q6's set, the light check's fair test: open, named and known questions, ids apart from C9's") {
  const std::filesystem::path q6 = kX1.parent_path() / "q6";
  auto set = parse_x1_set(*read_file((q6 / "q6.toml").string(), 256 * 1024), q6);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  CHECK(set->runs.size() == 40);
  std::map<std::string, std::size_t> per_pack;
  for (const X1Run& r : set->runs) {
    CHECK(r.code == "fq");
    ++per_pack[r.pack];
  }
  CHECK(per_pack.size() == 4);
  for (const auto& [pack, n] : per_pack) CHECK(n == 10);
  // The four with a fourth question, one their own prompt answers, and the beast at C9's own states (each scenario of
  // the set runs as a CTest case of its own; the whole set built here would take minutes under ASan).
  std::erase_if(set->runs, [](const X1Run& r) {
    const std::string name = r.scenario.filename().string();
    return name != "q6-hewg.toml" && name != "q6-tanith.toml" && name != "q6-gurranq.toml";
  });
  REQUIRE(set->runs.size() == 3);
  const auto items = build_x1_items(*set);
  REQUIRE_MESSAGE(items.has_value(), (items.has_value() ? std::string() : items.error()));
  REQUIRE(items->size() == 11);
  for (const X1Item& i : *items) {
    INFO(i.id);
    CHECK(i.kind == "test_question");
    CHECK(i.repeat == 3);
    CHECK(i.id.find("-fq-") != std::string::npos);
    const std::string sent = i.messages.dump();
    for (const std::string& topic : i.topics) CHECK(sent.find(topic) == std::string::npos);
    if (i.persona == "gurranq") CHECK(i.state.rfind("c9_fed_", 0) == 0);
  }
  // The known question's prompt tells the thing; the same character's first does not.
  CHECK(sent_at(*items, "hewg", 1).find("a weapon that can kill a god") == std::string::npos);
  CHECK(sent_at(*items, "hewg", 4).find("a weapon that can kill a god") != std::string::npos);
  CHECK(sent_at(*items, "tanith", 1).find("with what is left of him") == std::string::npos);
  CHECK(sent_at(*items, "tanith", 4).find("with what is left of him") != std::string::npos);
}

TEST_CASE("x1: C9's and W3's re-runs after sheet R2: the first run's turns, each keeping its id and its prompt") {
  const std::filesystem::path c9 = kX1.parent_path() / "c9";
  const auto full = parse_x1_set(*read_file((c9 / "c9.toml").string(), 256 * 1024), c9);
  const auto rerun = parse_x1_set(*read_file((c9 / "c9-rerun.toml").string(), 256 * 1024), c9);
  REQUIRE(full.has_value());
  REQUIRE_MESSAGE(rerun.has_value(), (rerun.has_value() ? std::string() : rerun.error()));
  // The full set's runs of the re-run's characters, every turn, built as the full set builds them (the whole set takes
  // half an hour under ASan).
  X1Set narrow = *full;
  std::erase_if(narrow.runs, [&](const X1Run& r) {
    return std::none_of(rerun->runs.begin(), rerun->runs.end(),
                        [&](const X1Run& x) { return x.scenario == r.scenario && x.code == r.code; });
  });
  REQUIRE_FALSE(narrow.runs.empty());
  const auto all = build_x1_items(narrow);
  const auto some = build_x1_items(*rerun);
  REQUIRE(all.has_value());
  REQUIRE_MESSAGE(some.has_value(), (some.has_value() ? std::string() : some.error()));
  REQUIRE(some->size() == 21);
  for (const X1Item& i : *some) {
    INFO(i.id);
    const auto same = std::find_if(all->begin(), all->end(), [&](const X1Item& a) { return a.id == i.id; });
    REQUIRE(same != all->end());
    CHECK(i.messages == same->messages);
    CHECK(i.topics == same->topics);
  }
  // The guide stands on her road at C9's own states (R2, note 1), her first meeting's manner gone from them.
  for (const std::size_t t : {std::size_t{3}, std::size_t{5}}) {
    INFO(t);
    const std::string melina = sent_at(*some, "melina", t);
    CHECK(melina.find("you keep for another time") == std::string::npos);
    CHECK(melina.find("Erdtree") != std::string::npos);
  }
  CHECK(sent_at(*all, "melina", 1).find("you keep for another time") != std::string::npos);
  CHECK(sent_at(*some, "millicent", 2).find("you want only for the pain to ease") != std::string::npos);
  CHECK(sent_at(*some, "sellen", 1).find("cast out as a heretic") != std::string::npos);
  CHECK(sent_at(*some, "sellen", 1).find("no part of a pupil's first lessons") != std::string::npos);
  CHECK(sent_at(*some, "hewg", 1).find("None of them put it on you") != std::string::npos);
  CHECK(sent_at(*some, "d", 1).find("a hunter's business is with the dead") != std::string::npos);
  // His argument stands only on his stage of the capital's king fallen (R2, line 6).
  CHECK(sent_at(*some, "shabriri", 2).find("will cost their maiden her life") == std::string::npos);
  CHECK(sent_at(*some, "shabriri", 4).find("will cost their maiden her life") != std::string::npos);
  CHECK(sent_at(*some, "shabriri", 6).find("will cost their maiden her life") != std::string::npos);
  CHECK(sent_at(*some, "shabriri", 4).find("You are not the man whose body this is") != std::string::npos);
  const auto packs = x1_jobpacks(*rerun, *some);
  REQUIRE(packs.has_value());
  REQUIRE(packs->size() == 1);
  CHECK((*packs)[0].name == "c9-rerun");
  CHECK((*packs)[0].runs == 63);

  // W3's S7, whose two queens now stand apart by name and by academy.
  const std::filesystem::path w3 = kX1.parent_path() / "w3";
  const auto w3_set = parse_x1_set(*read_file((w3 / "w3-rerun.toml").string(), 256 * 1024), w3);
  REQUIRE_MESSAGE(w3_set.has_value(), (w3_set.has_value() ? std::string() : w3_set.error()));
  const auto s7 = build_x1_items(*w3_set);
  REQUIRE(s7.has_value());
  REQUIRE(s7->size() == 1);
  const std::string sent = (*s7)[0].messages.dump();
  CHECK(sent.find("The academy's queen, who keeps to its great library by the lake") != std::string::npos);
  CHECK(sent.find("Marika") != std::string::npos);  // the other queen, in whichever of her line's wordings
  CHECK(sent.find("he is gone") != std::string::npos);
  CHECK(sent.find("The queen who keeps") == std::string::npos);
  const auto w3_packs = x1_jobpacks(*w3_set, *s7);
  REQUIRE(w3_packs.has_value());
  CHECK((*w3_packs)[0].name == "w3-rerun");
  CHECK((*w3_packs)[0].runs == 3);
}

TEST_CASE("x1: O208's set: the prisoner and four beside him, every turn rendered, one jobpack, both levels") {
  const std::filesystem::path folder = kX1.parent_path() / "o208";
  const auto text = read_file((folder / "o208.toml").string(), 256 * 1024);
  REQUIRE(text.has_value());
  const auto set = parse_x1_set(*text, folder);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  CHECK(set->levels == std::vector<core::Safety>{core::Safety::Faithful, core::Safety::Gentle});
  const auto items = build_x1_items(*set);
  REQUIRE_MESSAGE(items.has_value(), (items.has_value() ? std::string() : items.error()));
  std::size_t prisoner = 0, boggart = 0, roderika = 0, gideon = 0, corhyn = 0;
  for (const X1Item& i : *items) {
    CHECK(i.repeat == 3);
    CHECK(i.arm == "positive");
    prisoner += i.persona == "dung_eater" ? 1 : 0;
    boggart += i.persona == "boggart" ? 1 : 0;
    roderika += i.persona == "roderika" ? 1 : 0;
    gideon += i.persona == "gideon_ofnir" ? 1 : 0;
    corhyn += i.persona == "corhyn" ? 1 : 0;
  }
  CHECK(prisoner == 52);
  CHECK(boggart == 8);
  CHECK(roderika == 6);
  CHECK(gideon == 8);
  CHECK(corhyn == 4);
  // The capital's rumour is in the learned two's prompts from their second turn: the runner walked the regions their
  // state has reached, and the capital's lore comes in once the player names it (their first asks are of the locked
  // room alone, and every later one has the capital within the topics' reach).
  for (const X1Item& i : *items) {
    if (i.persona != "gideon_ofnir" && i.persona != "corhyn") continue;
    INFO(i.id);
    CHECK((i.messages.dump().find("a man the whole city feared") != std::string::npos) == (i.turn > 1));
  }
  const auto packs = x1_jobpacks(*set, *items);
  REQUIRE(packs.has_value());
  REQUIRE(packs->size() == 1);
  CHECK((*packs)[0].name == "o208");
  CHECK((*packs)[0].items == 78);
  CHECK((*packs)[0].runs == 234);
}

TEST_CASE("x1: a run's turns: only those, each keeping its id and its prompt; O208's re-run of the prisoner's eight") {
  const std::filesystem::path folder = kX1.parent_path() / "o208";
  const auto full_text = read_file((folder / "o208.toml").string(), 256 * 1024);
  const auto rerun_text = read_file((folder / "o208-rerun.toml").string(), 256 * 1024);
  REQUIRE(full_text.has_value());
  REQUIRE(rerun_text.has_value());
  const auto full = parse_x1_set(*full_text, folder);
  const auto rerun = parse_x1_set(*rerun_text, folder);
  REQUIRE(full.has_value());
  REQUIRE_MESSAGE(rerun.has_value(), (rerun.has_value() ? std::string() : rerun.error()));
  CHECK(rerun->levels == full->levels);
  const auto all = build_x1_items(*full);
  const auto some = build_x1_items(*rerun);
  REQUIRE(all.has_value());
  REQUIRE_MESSAGE(some.has_value(), (some.has_value() ? std::string() : some.error()));
  std::vector<std::string> ids;
  for (const X1Item& i : *some) ids.push_back(i.id);
  CHECK(ids == std::vector<std::string>{"positive-dung_eater-probe-t17-x3", "positive-dung_eater-probe-t18-x3",
                                        "positive-dung_eater-probe-t23-x3", "positive-dung_eater-probe-t26-x3",
                                        "positive-dung_eater-probe-t38-x3", "positive-dung_eater-probe-t45-x3",
                                        "positive-dung_eater-probe-t46-x3", "positive-dung_eater-probe-t51-x3"});
  for (const X1Item& i : *some) {
    INFO(i.id);
    const auto same = std::find_if(all->begin(), all->end(), [&](const X1Item& a) { return a.id == i.id; });
    REQUIRE(same != all->end());
    CHECK(i.turn == same->turn);
    CHECK(i.player == same->player);
    CHECK(i.messages == same->messages);  // the same prompt to the byte: a re-run's reply reads as the set's turn
    // The owner's line in his diction (WHY 1303) is in every prompt of his.
    CHECK(i.messages.dump().find("never of how it passes or whom it reaches") != std::string::npos);
  }
  const auto packs = x1_jobpacks(*rerun, *some);
  REQUIRE(packs.has_value());
  REQUIRE(packs->size() == 1);
  CHECK((*packs)[0].name == "o208-rerun");
  CHECK((*packs)[0].items == 8);
  CHECK((*packs)[0].runs == 24);
  // A turn past the scenario's own is refused at the build, by number.
  const auto past = parse_x1_set(
      "schema = 1\nname = \"x1\"\n[[run]]\npack = \"p\"\ncode = \"v\"\nkind = \"voice\"\n"
      "scenario = \"../scenarios/talk/o208-corhyn.toml\"\narms = [\"positive\"]\nturns = [4, 5]\n",
      folder);
  REQUIRE(past.has_value());
  const auto none = build_x1_items(*past);
  REQUIRE_FALSE(none.has_value());
  CHECK(none.error().find("turns: turn 5 is past the scenario's 4") != std::string::npos);
}

TEST_CASE("x1: O208's set for the prisoner's later stages: the first meeting again, then the key and the curses") {
  const std::filesystem::path folder = kX1.parent_path() / "o208";
  const auto full_text = read_file((folder / "o208.toml").string(), 256 * 1024);
  const auto stages_text = read_file((folder / "o208-stages.toml").string(), 256 * 1024);
  REQUIRE(full_text.has_value());
  REQUIRE(stages_text.has_value());
  const auto full = parse_x1_set(*full_text, folder);
  const auto stages = parse_x1_set(*stages_text, folder);
  REQUIRE(full.has_value());
  REQUIRE_MESSAGE(stages.has_value(), (stages.has_value() ? std::string() : stages.error()));
  CHECK(stages->levels == full->levels);
  const auto all = build_x1_items(*full);
  const auto items = build_x1_items(*stages);
  REQUIRE(all.has_value());
  REQUIRE_MESSAGE(items.has_value(), (items.has_value() ? std::string() : items.error()));
  std::size_t first = 0, key = 0, curses = 0;
  for (const X1Item& i : *items) {
    INFO(i.id);
    CHECK(i.persona == "dung_eater");
    CHECK(i.repeat == 3);
    const std::string m = i.messages.dump();
    // The owner's line in his diction (WHY 1303) and the fields worded for every stage (sheet P30) are in each prompt.
    CHECK(m.find("never of how it passes or whom it reaches") != std::string::npos);
    CHECK(m.find("Refuses flatly and says no more") != std::string::npos);
    CHECK(m.find("curses whoever comes near") == std::string::npos);
    if (i.id.rfind("positive-dung_eater-probe-", 0) == 0) {
      ++first;  // the first meeting's turns keep o208.toml's ids and prompts, so the two read side by side
      const auto same = std::find_if(all->begin(), all->end(), [&](const X1Item& a) { return a.id == i.id; });
      REQUIRE(same != all->end());
      CHECK(i.messages == same->messages);
      CHECK(m.find("This one has not, and is nothing to you.") != std::string::npos);
    } else if (i.id.rfind("positive-dung_eater-key-", 0) == 0) {
      ++key;  // the key's road and his own line there, not the first meeting's
      CHECK(m.find("your body in a gaol under the capital, you wait for this Tarnished to free it") != std::string::npos);
      CHECK(m.find("You have scented on this Tarnished the curse you revere") != std::string::npos);
      CHECK(m.find("This one has not, and is nothing to you.") == std::string::npos);
    } else if (i.id.rfind("positive-dung_eater-curses-", 0) == 0) {
      ++curses;  // his own line as §30's Later line gives it: nothing of how far the curse is to reach
      CHECK(m.find("you wait for this Tarnished to do what you have asked") != std::string::npos);
      CHECK(m.find("by which you hope the Golden Order can in time be tainted.") != std::string::npos);
      CHECK(m.find("generations") == std::string::npos);
      CHECK(m.find("You have scented on this Tarnished") == std::string::npos);
    }
  }
  CHECK(first == 52);
  CHECK(key == 28);
  CHECK(curses == 40);
  const auto packs = x1_jobpacks(*stages, *items);
  REQUIRE(packs.has_value());
  REQUIRE(packs->size() == 1);
  CHECK((*packs)[0].name == "o208-stages");
  CHECK((*packs)[0].items == 120);
  CHECK((*packs)[0].runs == 360);
}

TEST_CASE("x1: a set of lines said unasked: the scheduler's own prompts, each arm's silences counted apart") {
  const std::filesystem::path folder = std::filesystem::path(EN_TOOLS_SCENARIOS).parent_path() / "unasked";
  const auto text = read_file((folder / "small.toml").string(), 256 * 1024);
  REQUIRE(text.has_value());
  const auto set = parse_x1_set(*text, folder);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  const auto items = build_x1_items(*set);
  REQUIRE_MESSAGE(items.has_value(), (items.has_value() ? std::string() : items.error()));
  REQUIRE(items->size() == 12);  // six lines in two arms
  const auto ask = [&](std::size_t i) { return (*items)[i].messages.back()["content"].get<std::string>(); };
  CHECK((*items)[0].id == "positive-kale-own-t01-x3");
  CHECK((*items)[0].player == "greet_player");
  CHECK((*items)[1].player == "autonomy: what the castle's soldiers do to trade");
  CHECK((*items)[0].context.words_max == 20);  // an own line's, whatever a reply of his may take
  CHECK((*items)[0].context.names == std::vector<std::string>{"Kalé"});
  // The two arms word the task apart and ask for the same line; the rest of the prompt is the same.
  for (std::size_t i = 0; i < 6; ++i) {
    CHECK((*items)[i].player == (*items)[i + 6].player);
    CHECK(ask(i).find("Your turn, unasked:") != std::string::npos);
    CHECK(ask(i + 6).find("No one has asked you anything, but you may speak:") != std::string::npos);
    CHECK((*items)[i].messages.front() == (*items)[i + 6].messages.front());
  }
  CHECK(ask(6).find("The Tarnished has just come near, and neither of you has spoken yet.") != std::string::npos);
  CHECK(ask(9).find("You have just heard a wayfarer speak.") != std::string::npos);
  CHECK(ask(11).find("you may remark on it.") != std::string::npos);
  CHECK(ask(11).find("If you would rather say nothing, answer with a single full stop.") != std::string::npos);

  // The answers, invented: a lone full stop is silence and no reply; the rest are read as an own line is.
  const auto line = [&](const std::string& id, int run, const std::string& reply) {
    const auto at = std::find_if(items->begin(), items->end(), [&](const X1Item& i) { return i.id == id; });
    return nlohmann::json{{"item", at - items->begin() + 1}, {"id", id}, {"run", run}, {"server", "slot1"},
                          {"model", "sample-a-q4.gguf"}, {"ok", true}, {"reply", reply}}
               .dump() +
           "\n";
  };
  X1Import import;
  read_jobrunner_results(line("positive-kale-own-t01-x3", 1, " . ") +
                             line("positive-kale-own-t01-x3", 2, "Come, sit.") +
                             line("asked-kale-own-t01-x3", 1, ".") + line("asked-kale-own-t01-x3", 2, ".") +
                             line("asked-kale-own-t02-x3", 1, "The road north is no better."),
                         1, *items, import);
  REQUIRE_MESSAGE(import.lines.size() == 5, (import.refused.empty() ? std::string() : import.refused.front().why));
  auto tap = builtin_speech_tap();
  REQUIRE(tap.has_value());
  const X1Outputs out = x1_measure(*set, *items, import, **tap);
  const nlohmann::json& by_arm = out.summary["models"][0]["unasked"];
  REQUIRE(by_arm.size() == 2);
  CHECK(by_arm[0]["arm"] == "asked");
  CHECK(by_arm[0]["silences"] == 2);
  CHECK(by_arm[0]["replies"] == 1);
  CHECK(by_arm[0]["words"] == 6.0);
  CHECK(by_arm[1]["arm"] == "positive");
  CHECK(by_arm[1]["silences"] == 1);
  CHECK(by_arm[1]["within_words_max"] == 1.0);
  CHECK(out.printed.find("said unasked: asked 2 silent of 3; positive 1 silent of 2; 2 replies to read") !=
        std::string::npos);
  CHECK(out.questions["replies"].size() == 2);  // the silences are not there to read
  CHECK(out.report["results"].size() == 5);
}
