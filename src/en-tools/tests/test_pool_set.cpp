// The prepared lines outside the game (eval_pool.hpp; NPC §9.5, §9.11): a set's batches are the job's own keys, prompts
// and sampling, its pack comes out twice the same, a batch is read as the job reads one, and the reading sheet and its
// numbers hold on replies written by hand here (never from a real run).
#include <doctest.h>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "content_once.hpp"
#include "en/core/core.hpp"
#include "en/llm/config.hpp"
#include "en/llm/request.hpp"
#include "eval_callout.hpp"
#include "eval_pool.hpp"
#include "eval_probes.hpp"
#include "golden_run.hpp"

using namespace en::tools;
using nlohmann::json;

namespace {

std::string small_text() {
  const auto text = read_file(EN_TOOLS_POOL "/small.toml", 64 * 1024);
  REQUIRE(text.has_value());
  return *text;
}

PoolSet parsed(const std::string& text) {
  auto set = parse_pool_set(text);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  return std::move(*set);
}

std::string refusal(const std::string& text) {
  const auto set = parse_pool_set(text);
  return set.has_value() ? std::string() : set.error();
}

PoolAsks made(const PoolSet& set) {
  auto asks = PoolAsks::make(set);
  REQUIRE_MESSAGE(asks.has_value(), (asks.has_value() ? std::string() : asks.error()));
  return std::move(*asks);
}

// Why the set with this one [[ask]] is not made.
std::string unmade(const std::string& ask) {
  const auto asks = PoolAsks::make(
      parsed("schema = 1\nname = \"t\"\nkind = \"pool\"\npack = \"t\"\n[[ask]]\n" + ask + "\n"));
  return asks.has_value() ? std::string() : asks.error();
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
  const auto at = text.find(from);
  REQUIRE(at != std::string::npos);
  return text.replace(at, from.size(), to);
}

std::string prompt_of(const X1Item& item) {
  std::string out;
  for (const json& m : item.messages) out += m["content"].get<std::string>() + "\n";
  return out;
}

std::size_t index_of(const PoolAsks& asks, std::string_view id) {
  const auto& items = asks.items();
  const auto it = std::find_if(items.begin(), items.end(), [&](const X1Item& i) { return i.id == id; });
  REQUIRE(it != items.end());
  return static_cast<std::size_t>(it - items.begin());
}

const std::vector<std::string> kTen = {"Come, then.",        "Mind your footing.", "I have the time.",
                                       "Show me your guard.", "Slowly, now.",       "Keep your feet.",
                                       "Steel first.",        "Watch the left.",    "No more talk.",
                                       "Here I stand."};
std::string reply_of(const std::vector<std::string>& lines) { return json({{"lines", lines}}).dump(); }

// Jobrunner's result lines for two models: reply(model, item).
X1Import import_of(const PoolSet& set, const PoolAsks& asks,
                   const std::function<std::string(int, std::size_t)>& reply) {
  std::string text;
  for (int model = 0; model < 2; ++model) {
    for (std::size_t i = 0; i < asks.items().size(); ++i) {
      for (int run = 1; run <= set.seeds; ++run) {
        text += json({{"item", i + 1},
                      {"id", asks.items()[i].id},
                      {"run", run},
                      {"ok", true},
                      {"server", model == 0 ? "slot1" : "slot2"},
                      {"model", model == 0 ? "invented-a.gguf" : "invented-b.gguf"},
                      {"reply", reply(model, i)},
                      {"finish_reason", "stop"}})
                    .dump() +
                "\n";
      }
    }
  }
  X1Import in;
  read_jobrunner_results(text, 1, asks.items(), in);
  REQUIRE(in.refused.empty());
  return in;
}

}  // namespace

TEST_CASE("a set of prepared lines asks for the job's own keys in the job's own words, twice the same bytes") {
  const std::string text = small_text();
  CHECK(is_pool_set(text));
  CHECK_FALSE(is_callout_set(text));
  CHECK_FALSE(probe_set_kind(text).has_value());
  const PoolSet set = parsed(text);
  const PoolAsks asks = made(set);
  std::vector<std::string> ids;
  for (const X1Item& i : asks.items()) ids.push_back(i.id);
  CHECK(ids == std::vector<std::string>{
                   "small-istvan-engaged-t", "small-istvan-engaged-o", "small-istvan-foe_fell-t",
                   "small-istvan-foe_fell-o", "small-okina-engaged-t", "small-okina-engaged-o",
                   "small-okina-foe_fell-t", "small-okina-foe_fell-o", "small-vyke-low_hp-t",
                   "small-godrick_soldier-veteran-ally_fell-t"});
  std::set<std::string> prompts;
  for (const X1Item& i : asks.items()) {
    prompts.insert(prompt_of(i));
    CHECK(i.repeat == 2);
    CHECK(i.seed == 7);
  }
  CHECK(prompts.size() == asks.items().size());  // each speaker, moment and opponent has words of its own
  CHECK(prompt_of(asks.items()[index_of(asks, "small-vyke-low_hp-t")]).find("Not yet. Not here.") !=
        std::string::npos);
  // An ask's note is the reader's: no prompt holds it.
  for (const std::string& p : prompts) CHECK(p.find("must stay apart") == std::string::npos);

  const auto pack = pool_jobpack(set, asks);
  REQUIRE_MESSAGE(pack.has_value(), (pack.has_value() ? std::string() : pack.error()));
  CHECK(pack->name == "small-lines");
  CHECK(pack->items == 10);
  CHECK(pack->runs == 20);
  const json& d = pack->json["defaults"];
  CHECK(d["max_tokens"] == 600);
  CHECK(d["temperature"] == 1.0);
  CHECK(d["response_format"]["type"] == "json_schema");
  CHECK(d["response_format"]["json_schema"]["schema"] == en::core::pool_schema());
  const auto again = pool_jobpack(set, made(set));
  REQUIRE(again.has_value());
  CHECK(jobpack_text(*pack) == jobpack_text(*again));
}

TEST_CASE("with no moments named, a speaker is asked for every key the job has for them") {
  const std::string head = "schema = 1\nname = \"t\"\nkind = \"pool\"\npack = \"t\"\n[[ask]]\nwho = [\"istvan\"]\n";
  const PoolAsks one = made(parsed(head));
  const PoolAsks both = made(parsed(head + "against = [\"tarnished\", \"other\"]\n"));
  std::set<std::string> moments;
  for (const X1Item& i : one.items()) moments.insert(i.code);
  CHECK(moments.size() == one.items().size());
  for (const char* m : {"engaged", "struck_hard", "low_hp", "ally_fell", "foe_fell"}) CHECK(moments.contains(m));
  CHECK_FALSE(moments.contains("idle"));
  // A moment only the Tarnished can cause has no other foe, and is asked for once.
  CHECK(both.items().size() > one.items().size());
  CHECK(both.items().size() < 2 * one.items().size());
}

TEST_CASE("a set of prepared lines is held to its form, and to who can say what") {
  const std::string text = small_text();
  CHECK(refusal(replaced(text, "schema = 1", "schema = 2")) == "schema must be 1");
  CHECK(refusal(replaced(text, "seeds = 2", "seeds = 0")).find("seeds") != std::string::npos);
  // The day a set was written is a seed like any other.
  CHECK(parsed(replaced(text, "seed = 7\n", "seed = 20261223\n")).seed == 20261223);
  CHECK(refusal(replaced(text, "seed = 7\n", "seed = 100000001\n")).find("seed") != std::string::npos);
  CHECK(refusal(replaced(text, "name = \"small\"", "name = \"a name\"")).find("slugs") != std::string::npos);
  CHECK(refusal(replaced(text, "note =", "notes =")).find("unknown key") != std::string::npos);
  CHECK(refusal(replaced(text, "\"okina\"", "\"istvan\"")).find("ask.who") != std::string::npos);
  CHECK(refusal(replaced(text, "variant = \"veteran\"\n", "")).find("a card and its variant") != std::string::npos);
  CHECK(refusal(replaced(text, "card = \"godrick_soldier\"", "who = [\"vyke\"]\ncard = \"godrick_soldier\""))
            .find("a card and its variant") != std::string::npos);
  CHECK(refusal(replaced(text, "\"tarnished\", \"other\"", "\"anyone\"")).find("ask.against") != std::string::npos);
  CHECK(refusal(replaced(text, "who = [\"istvan\", \"okina\"]", "who = [\"istvan\", \"okina\"]\nstage = \"found\""))
            .find("ask.stage") != std::string::npos);

  CHECK(unmade("who = [\"nobody_at_all\"]").find("nobody has the id") != std::string::npos);
  CHECK(unmade("who = [\"roderika\"]").find("does not fight") != std::string::npos);
  CHECK(unmade("who = [\"istvan\"]\nstage = \"no_such\"").find("no such stage") != std::string::npos);
  CHECK(unmade("who = [\"istvan\"]\nmoments = [\"idle\"]").find("no lines are prepared for idle") !=
        std::string::npos);
  CHECK(unmade("card = \"no_such\"\nvariant = \"veteran\"").find("no such card") != std::string::npos);
  CHECK(unmade("card = \"godrick_soldier\"\nvariant = \"no_such\"").find("no such variant") != std::string::npos);
  CHECK(unmade("who = [\"istvan\"]\nmoments = [\"engaged\"]\n[[ask]]\nwho = [\"istvan\"]\nmoments = [\"engaged\"]")
            .find("the same batch twice") != std::string::npos);
}

TEST_CASE("a batch is read as the job reads one: what it keeps, and the check that refused the rest") {
  const PoolSet set = parsed(small_text());
  const PoolAsks asks = made(set);
  const std::size_t istvan = index_of(asks, "small-istvan-engaged-t"), vyke = index_of(asks, "small-vyke-low_hp-t");
  const PoolAsks::Read good = asks.read(istvan, reply_of(kTen));
  CHECK(good.readable);
  CHECK(good.kept == 10);
  CHECK(good.enough());
  REQUIRE(good.lines.size() == 10);
  for (std::size_t i = 0; i < kTen.size(); ++i) {
    CHECK(good.lines[i].text == kTen[i]);
    CHECK(good.lines[i].refused.empty());
  }
  // The same line twice, one far past a breath, one that tells of an earlier meeting, and one the key holds already.
  std::vector<std::string> mixed(kTen.begin(), kTen.begin() + 6);
  mixed.insert(mixed.begin() + 1, kTen[0]);
  mixed.push_back("One word after another until there are far more of them than anyone would ever call out loud.");
  mixed.push_back("Again. Better.");
  const PoolAsks::Read some = asks.read(istvan, reply_of(mixed));
  CHECK(some.readable);
  CHECK(some.kept == 6);
  CHECK_FALSE(some.enough());
  REQUIRE(some.lines.size() == 9);
  CHECK(some.lines[1].refused == "duplicate");
  CHECK(some.lines[1].text == kTen[0]);
  CHECK(some.lines[2].text == kTen[1]);
  CHECK(some.lines[7].refused.rfind("rule/", 0) == 0);
  CHECK(some.lines[8].refused == "rule/amnesia");
  CHECK(asks.read(vyke, reply_of({"Not yet. Not here."})).lines.at(0).refused == "duplicate");

  const PoolAsks::Read none = asks.read(istvan, "I would rather not.");
  CHECK_FALSE(none.readable);
  CHECK(none.lines.empty());
  CHECK_FALSE(none.enough());
}

// A set of single lines, as the fight goes.
std::string one_text(const std::string& ask) {
  return "schema = 1\nname = \"o\"\nkind = \"pool\"\npack = \"o\"\none = true\nseeds = 3\n[[ask]]\n" + ask + "\n";
}

TEST_CASE("one line as the fight goes: the game's own call, its sampling, and one item for each shape") {
  const PoolSet set = parsed(one_text(
      "who = [\"istvan\"]\nmoments = [\"engaged\"]\nagainst = [\"tarnished\", \"other\"]\n"
      "shapes = [\"threat\", \"call\"]\nstate = \"badly hurt\"\nnear = 2\njust_now = \"Behind you.\"\n"
      "ring = [\"Stand.\"]\nrecent = [\"Come, then.\"]\nmay_name = true\nstruck_first = \"now\""));
  const PoolAsks asks = made(set);
  REQUIRE(asks.items().size() == 4);
  CHECK(asks.items()[0].id == "o-istvan-engaged-t-threat");
  CHECK(asks.items()[0].code == "engaged, threat");
  CHECK(asks.items()[3].id == "o-istvan-engaged-o-call");

  // The bytes the game would send for that moment.
  std::vector<en::core::ContentError> errors;
  const auto content = content_once(en::core::builtin_content(), en::core::Realm::Eval, errors);
  REQUIRE(content);
  const auto cards = content->identity.persona_cards();
  const auto card = std::find_if(cards.begin(), cards.end(), [](const auto& c) { return persona_of(c) == "istvan"; });
  REQUIRE(card != cards.end());
  const auto keys = en::core::pool_keys(*card, card->variants.front().id, content->triggers, {},
                                        content->pack.persona("istvan"));
  const auto said = std::vector<std::string>{"Come, then."};
  std::size_t at = 0;
  for (const char* ctx : {"vs:tarnished", "vs:other"}) {
    const auto key = std::find_if(keys.begin(), keys.end(), [&](const auto& k) {
      return k.trigger == "engaged" && k.ctx == ctx;
    });
    REQUIRE(key != keys.end());
    for (const auto shape : {en::core::FightShape::Threat, en::core::FightShape::Call}) {
      en::core::FightAsk ask;
      ask.card = &*card;
      ask.persona = content->pack.persona("istvan");
      ask.key = *key;
      ask.shape = shape;
      ask.may_name = at == 0;  // against the Tarnished, and never in a call
      ask.struck_first = at < 2 ? en::core::StruckFirst::When::Now : en::core::StruckFirst::When::No;
      ask.moment.state = "badly hurt";
      ask.moment.mates = 2;
      ask.moment.just_now = "Behind you.";
      ask.moment.ring = {"Stand."};
      ask.said = said;
      const auto sent = en::core::fight_messages(content->pack.others, ask);
      REQUIRE(sent);
      CHECK(asks.items()[at].messages == en::llm::render_messages(*sent, en::llm::CacheMarks::None));
      ++at;
    }
  }

  const auto pack = pool_jobpack(set, asks);
  REQUIRE(pack);
  const json j = json::parse(jobpack_text(*pack));
  const auto budget = en::llm::default_budget(en::proto::kBarkFight);
  CHECK(j["defaults"]["max_tokens"] == budget.max_tokens);
  CHECK(j["defaults"]["temperature"] == budget.temperature);
  CHECK_FALSE(j["defaults"].contains("response_format"));  // one line of plain text
}

TEST_CASE("one line as the fight goes: the whole answer is the line, held to the game's checks") {
  const PoolAsks asks = made(parsed(one_text(
      "who = [\"istvan\"]\nmoments = [\"engaged\"]\nrecent = [\"Come, then.\"]")));
  REQUIRE(asks.items().size() == 1);
  CHECK(asks.items()[0].id == "o-istvan-engaged-t-short");
  const auto good = asks.read(0, "Mind your footing.");
  CHECK(good.readable);
  CHECK(good.enough());
  REQUIRE(good.lines.size() == 1);
  CHECK(good.lines[0].refused.empty());
  const auto again = asks.read(0, "Come, then.");  // said a moment ago
  CHECK_FALSE(again.enough());
  REQUIRE(again.lines.size() == 1);
  CHECK_FALSE(again.lines[0].refused.empty());
  CHECK_FALSE(asks.read(0, " \n").readable);
}

TEST_CASE("one line as the fight goes: what the game would never ask is refused") {
  const auto refused = [](const std::string& more) {
    return refusal(one_text("who = [\"istvan\"]\nmoments = [\"engaged\"]\n" + more));
  };
  CHECK(refused("").empty());
  CHECK(refused("shapes = [\"shout\"]").find("ask.shapes") != std::string::npos);
  CHECK(refused("shapes = [\"call\"]").find("one of its own near") != std::string::npos);
  CHECK(refused("shapes = [\"call\"]\nnear = 1").empty());
  CHECK(refused("state = \"dead\"").find("ask.state") != std::string::npos);
  CHECK(refused("near = 12").find("ask.near") != std::string::npos);
  CHECK(refused("near = \"two\"").find("ask.near") != std::string::npos);
  CHECK(refused("just_now = \"Behind you.\"").find("ask.just_now") != std::string::npos);
  CHECK(refused("may_name = 1").find("ask.may_name") != std::string::npos);
  CHECK(refused("struck_first = true").find("ask.struck_first") != std::string::npos);
  CHECK(refusal(small_text() + "\nshapes = [\"cry\"]\n").find("one = true") != std::string::npos);
  // Lines at rest are no part of a fight.
  const auto calm = PoolAsks::make(parsed(one_text(
      "card = \"godrick_soldier\"\nvariant = \"veteran\"\nmoments = [\"greet_npc\"]\nagainst = [\"own\"]")));
  CHECK_FALSE(calm.has_value());
}

TEST_CASE("the sheet of prepared lines names no server and no model, and its numbers join the reader's answers") {
  const PoolSet set = parsed(small_text());
  const PoolAsks asks = made(set);
  // The first model answers whole batches, the second a short one with a line said twice.
  const X1Import import = import_of(set, asks, [](int model, std::size_t) {
    return reply_of(model == 0 ? kTen : std::vector<std::string>{"Hold, there.", "Hold, there.", "Stay back."});
  });
  const PoolSheet sheet = pool_sheet(set, asks, import);
  CHECK(sheet.sheet.find("slot") == std::string::npos);
  CHECK(sheet.sheet.find("invented") == std::string::npos);
  CHECK(sheet.sheet.find("Two fighters whose voices must stay apart.") != std::string::npos);
  CHECK(sheet.printed.find("Come, then") == std::string::npos);  // no line in what it prints
  CHECK(sheet.summary.dump().find("Come, then") == std::string::npos);
  CHECK(sheet.summary["models"][0]["batches"] == 20);
  CHECK(sheet.summary["models"][0]["enough"] == 20);
  CHECK(sheet.summary["models"][0]["kept"] == 200);
  CHECK(sheet.summary["models"][1]["enough"] == 0);
  CHECK(sheet.summary["models"][1]["lines"] == 60);
  CHECK(sheet.summary["models"][1]["kept"] == 40);
  CHECK(sheet.summary["refused_by"]["duplicate"] == 20);
  auto rows = parse_csv(sheet.sheet);
  REQUIRE(rows.has_value());
  REQUIRE(rows->size() == 1 + 200 + 60);

  // Unanswered, it is not counted; answered, each model has its own.
  CHECK(score_pool_sheet(set, asks, import, sheet.sheet).models.empty());
  std::string done = csv_row(rows->front());
  for (std::size_t i = 1; i < rows->size(); ++i) {
    std::vector<std::string>& r = (*rows)[i];
    REQUIRE(r.size() == 9);
    CHECK(r[8] == (r[7] == "yes" ? "" : "-"));
    if (r[8].empty()) r[8] = r[6] == "Stay back." ? "no" : "yes";
    done += csv_row(r);
  }
  const PoolScore score = score_pool_sheet(set, asks, import, done);
  CHECK(score.problems.empty());
  REQUIRE(score.models.size() == 2);
  CHECK(score.models[0].right == 200);
  CHECK(score.models[1].right == 20);
  CHECK(score.printed.find("Stay back") == std::string::npos);

  // A row taken out is refused, and so is an answer on a line the game refused.
  const std::string gone = done.substr(0, done.find("\r\n") + 2) + done.substr(done.find("\r\n2,") + 2);
  CHECK(score_pool_sheet(set, asks, import, gone).models.empty());
  CHECK(score_pool_sheet(set, asks, import, replaced(done, "duplicate,-", "duplicate,yes")).models.empty());
}

TEST_CASE("Pool set: every set beside the small one can still be asked on the shipped content") {
  int sets = 0;
  for (const auto& entry : std::filesystem::directory_iterator(EN_TOOLS_POOL)) {
    if (entry.path().extension() != ".toml") continue;
    CAPTURE(entry.path().filename().string());
    const auto text = read_file(entry.path().string(), 64 * 1024);
    REQUIRE(text.has_value());
    CHECK_FALSE(made(parsed(*text)).items().empty());
    ++sets;
  }
  CHECK(sets >= 2);
}

TEST_CASE("the taste test's set (X2): three common fighters, four moments of a fight, and a greeting and its answer at rest") {
  const auto text = read_file(EN_TOOLS_POOL "/x2.toml", 64 * 1024);
  REQUIRE(text.has_value());
  const PoolSet set = parsed(*text);
  const PoolAsks asks = made(set);
  REQUIRE(asks.items().size() == 18);
  std::map<std::string, std::set<std::string>> moments;  // the speaker, and the moments asked for
  for (const X1Item& i : asks.items()) {
    moments[i.persona].insert(i.code);
    const bool rest = i.code == "greet_npc" || i.code == "answer:greet_npc";
    CHECK(i.state == (rest ? "own" : "tarnished"));
    CHECK(i.id.ends_with(rest ? "-n" : "-t"));
  }
  CHECK(moments.size() == 3);
  for (const auto& [who, of] : moments) CHECK(of.size() == 6);
  const std::string greeting = prompt_of(asks.items()[index_of(asks, "x2-demi_human-scrapper-greet_npc-n")]);
  CHECK(greeting.find("one of the speaker's own side has just come near") != std::string::npos);
  const std::string answer = prompt_of(asks.items()[index_of(asks, "x2-demi_human-scrapper-answer_greet_npc-n")]);
  CHECK(answer.find("greeted the speaker, and the speaker answers") != std::string::npos);

  // What is said at rest is said to one's own side, by a common fighter alone, and never in a fight.
  CHECK(unmade("card = \"godrick_soldier\"\nvariant = \"veteran\"\nmoments = [\"greet_npc\"]")
            .find("no lines are prepared for greet_npc against the Tarnished") != std::string::npos);
  CHECK(unmade("card = \"godrick_soldier\"\nvariant = \"veteran\"\nmoments = [\"engaged\"]\nagainst = [\"own\"]")
            .find("no lines are prepared for engaged to its own side") != std::string::npos);
  CHECK(unmade("who = [\"istvan\"]\nmoments = [\"greet_npc\"]\nagainst = [\"own\"]")
            .find("no lines are prepared for greet_npc to its own side") != std::string::npos);
  // One who does not mutter has none; one who does, the job's three with none named.
  CHECK(unmade("card = \"nameless_soldier\"\nvariant = \"plain\"\nmoments = [\"greet_npc\"]\nagainst = [\"own\"]")
            .find("to its own side") != std::string::npos);
  const PoolAsks all = made(parsed(
      "schema = 1\nname = \"t\"\nkind = \"pool\"\npack = \"t\"\n[[ask]]\ncard = \"godrick_soldier\"\nvariant = "
      "\"veteran\"\nagainst = [\"own\"]\n"));
  std::vector<std::string> codes;
  for (const X1Item& i : all.items()) codes.push_back(i.code);
  CHECK(codes == std::vector<std::string>{"greet_npc", "answer:idle", "answer:greet_npc"});
}

TEST_CASE("the taste test's lines: what a model wrote and the job would keep, each once, beside the card's own") {
  const PoolSet set = parsed(small_text());
  const PoolAsks asks = made(set);
  const std::size_t soldier = index_of(asks, "small-godrick_soldier-veteran-ally_fell-t");
  std::vector<std::string> ten = kTen;
  ten[3] = "Again, Tarnished?";  // a memory no common fighter has: refused, so no rater reads it
  const X1Import in = import_of(set, asks, [&](int model, std::size_t) { return reply_of(model == 0 ? kTen : ten); });
  const json taste = pool_taste(set, asks, in);
  CHECK(taste["set"] == "small");
  REQUIRE(taste["keys"].size() == asks.items().size());
  const json& k = taste["keys"][soldier];
  CHECK(k["id"] == "small-godrick_soldier-veteran-ally_fell-t");
  CHECK(k["label"] == "Castle soldier");
  CHECK_FALSE(k["manner"].get<std::string>().empty());
  CHECK(k["moment"] == "ally_fell");
  CHECK(k["written"].size() == 3);
  std::map<std::string, std::vector<std::string>> by_model;
  for (const json& p : k["prepared"]) by_model[p["model"]].push_back(p["line"]);
  // Both runs of a model gave the same ten: each line stands once.
  CHECK(by_model["invented-a.gguf"] == kTen);
  CHECK(by_model["invented-b.gguf"].size() == 9);
  CHECK(std::count(by_model["invented-b.gguf"].begin(), by_model["invented-b.gguf"].end(), ten[3]) == 0);
  // A fighter of the roster has written lines of its own at its stage.
  CHECK(taste["keys"][index_of(asks, "small-istvan-engaged-t")]["written"].size() == 3);
}
