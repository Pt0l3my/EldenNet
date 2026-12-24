// The AI pages' parts of en-llm: the handle's model lists, the self-test's run and its report, and the edits of
// providers.toml and secrets.toml. Invented providers (".invalid" hosts), models and keys only.
#include <doctest.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "en/llm/edit.hpp"
#include "en/llm/selftest.hpp"
#include "en/llm/service.hpp"
#include "rig.hpp"

using namespace en::llm;
using namespace en::llm::test;
using nlohmann::json;
using std::chrono::milliseconds;

namespace {

constexpr Millis kPatience{60000};

bool eventually(const std::function<bool()>& condition) {
  const auto give_up = std::chrono::steady_clock::now() + kPatience;
  while (!condition()) {
    if (std::chrono::steady_clock::now() > give_up) return false;
    std::this_thread::sleep_for(milliseconds(1));
  }
  return true;
}

FakeScript models_of(const std::vector<std::string>& ids, int status = 200) {
  json data = json::array();
  for (const std::string& id : ids) data.push_back({{"id", id}, {"object", "model"}});
  return http_error(status, json{{"object", "list"}, {"data", data}}.dump(), {}, Millis(40));
}

struct Run {
  std::shared_ptr<ManualClock> clock = std::make_shared<ManualClock>();
  std::shared_ptr<FakeServer> server = std::make_shared<FakeServer>(clock);
  std::vector<std::string> lines;
  std::mutex lines_mutex;
  std::unique_ptr<Service> service;

  explicit Run(const std::string& providers = kCloud, const std::string& secrets = kSecrets) {
    ServiceOptions options;
    options.client.clock = clock;
    options.client.log = [this](LogLevel, const std::string& line) {
      std::lock_guard lock(lines_mutex);
      lines.push_back(line);
    };
    service = std::make_unique<Service>(make_config(providers, secrets), server, std::move(options));
  }

  // Drives a run as the DLL's core thread does: a step, then each event handed over, until the run is done.
  void drive(SelfTest& run) {
    run.step(*service);
    while (!run.done()) {
      std::optional<LlmEvent> e = service->wait(kPatience);
      REQUIRE(e.has_value());
      CHECK(run.take(*e));
      run.step(*service);
    }
  }
};

}  // namespace

TEST_CASE("service: a provider's model list runs on a worker and ends with one ModelsEnded event") {
  Run rig;
  rig.server->script("", models_of({"model-a", "model-b", "model-c"}));
  const std::optional<RequestId> id = rig.service->list_models("cloud");
  REQUIRE(id.has_value());
  const std::optional<LlmEvent> e = rig.service->wait(kPatience);
  REQUIRE(e.has_value());
  CHECK(e->kind == EventKind::ModelsEnded);
  CHECK(e->terminal());
  CHECK(e->id == *id);
  CHECK(e->provider == "cloud");
  CHECK(e->models.error == ErrorClass::None);
  CHECK(e->models.status == 200);
  CHECK(e->models.models == std::vector<std::string>{"model-a", "model-b", "model-c"});
  const std::vector<Recorded> sent = rig.server->requests();
  REQUIRE(sent.size() == 1);
  CHECK(sent[0].method == "GET");
  CHECK(sent[0].url == "https://llm.example.invalid/api/v1/models");
  CHECK(sent[0].authorization == "Bearer invented-test-key");
  CHECK(rig.service->client().requests_last_hour() == 0);  // a list is no request of the hour's budget
  for (const std::string& line : rig.lines) {
    CHECK(line.find("invented-test-key") == std::string::npos);
    CHECK(line.find("example.invalid") == std::string::npos);
    CHECK(line.find("model-a") == std::string::npos);  // what a server lists is never logged
  }
}

TEST_CASE("service: a model list for no such provider is not taken; a closed gate ends one at once") {
  Run rig;
  CHECK_FALSE(rig.service->list_models("nobody").has_value());
  rig.service->set_gate_open(false);
  const std::optional<RequestId> id = rig.service->list_models("cloud");
  REQUIRE(id.has_value());
  const std::optional<LlmEvent> e = rig.service->wait(kPatience);
  REQUIRE(e.has_value());
  CHECK(e->kind == EventKind::ModelsEnded);
  CHECK(e->models.error == ErrorClass::GateClosed);
  CHECK(rig.server->requests().empty());

  // One that runs stops when the gate closes.
  rig.service->set_gate_open(true);
  rig.server->set_auto_advance(false);
  rig.server->script("", hang());
  const std::optional<RequestId> running = rig.service->list_models("cloud");
  REQUIRE(running.has_value());
  REQUIRE(eventually([&] { return rig.server->active() == 1; }));
  rig.service->set_gate_open(false);
  const std::optional<LlmEvent> stopped = rig.service->wait(kPatience);
  REQUIRE(stopped.has_value());
  CHECK(stopped->id == *running);
  CHECK(stopped->models.error == ErrorClass::GateClosed);
}

TEST_CASE("service: a rejected key ends the list as Auth") {
  Run rig;
  rig.server->script("", http_error(401, R"({"error": {"message": "an invented refusal"}})"));
  REQUIRE(rig.service->list_models("cloud").has_value());
  const std::optional<LlmEvent> e = rig.service->wait(kPatience);
  REQUIRE(e.has_value());
  CHECK(e->models.error == ErrorClass::Auth);
  CHECK(e->models.status == 401);
  CHECK(e->models.models.empty());
}

namespace {
constexpr const char* kPick = R"({"answer": "B"})";
constexpr const char* kObject = R"({"place": "harbour", "count": 4})";
}  // namespace

TEST_CASE("try every job: the lists, then a request on each job's own slot, one at a time") {
  Run rig;
  rig.server->script("", models_of({"model-a", "model-b"}));
  // Every job borrows dialogue's model-a: the talk, one JSON answer for the two that work in the background, the pick.
  rig.server->script("model-a", sse_reply({"A lantern ", "glows by ", "the road."}, "stop", Millis(300), Millis(100),
                                          json{{"prompt_tokens", 30}, {"completion_tokens", 9}}));
  rig.server->script("model-a", sse_reply({R"({"place": "harbour", )", R"("count": 4})"}));
  rig.server->script("model-a", sse_reply({kPick}, "stop", Millis(200)));
  SelfTest run(*rig.service->client().config(), false, 1000);
  CHECK(run.job_of(1000) == kDialogue);
  CHECK(run.job_of(1003) == kMemory);
  CHECK(run.job_of(1004).empty());
  CHECK(run.job_of(999).empty());
  rig.drive(run);
  const SelfTestReport& r = run.report();
  REQUIRE(r.lists.size() == 1);
  CHECK(r.lists[0].provider == "cloud");
  CHECK(r.lists[0].state == CheckState::Passed);
  CHECK(r.lists[0].listed == 2);
  CHECK(r.lists[0].missing.empty());
  CHECK(r.lists[0].time > Millis(0));
  REQUIRE(r.jobs.size() == kTriedJobs.size());
  for (std::size_t i = 0; i < r.jobs.size(); ++i) {
    CAPTURE(i);
    CHECK(r.jobs[i].slot == kTriedJobs[i]);
    CHECK(r.jobs[i].state == CheckState::Passed);
    CHECK(r.jobs[i].error == ErrorClass::None);
    CHECK(r.jobs[i].provider == "cloud");
    CHECK(r.jobs[i].model == "model-a");
    CHECK_FALSE(r.jobs[i].stood_in);
  }
  const JobCheck* talk = r.job(kDialogue);
  REQUIRE(talk != nullptr);
  CHECK(talk->first_token == Millis(300));
  CHECK(talk->tokens == 9);
  // Nine tokens over the 300 ms from the first delta to the end: 30 a second; the first page is 300 ms + 15 / 30 s.
  CHECK(talk->tokens_per_second == doctest::Approx(30.0));
  CHECK(talk->first_page == Millis(800));
  CHECK(talk->verdict == Verdict::Quick);
  CHECK(r.job(kDecisions)->first_token == Millis(220));  // a pick's time is its whole answer's
  CHECK(r.job(kDecisions)->verdict == Verdict::None);
  CHECK(r.job(kBarkPool)->total == r.job(kMemory)->total);  // the one answer stands for both
  CHECK(r.job(kBarkLive) == nullptr);  // Dialogue's: no job of its own on the pages
  CHECK(r.job(kVision) == nullptr);
  CHECK(r.done());
  CHECK(r.passed());

  const std::vector<Recorded> sent = rig.server->requests();
  REQUIRE(sent.size() == 4);
  CHECK(sent[1].body["max_tokens"] == 180);  // each slot's own budget
  CHECK(sent[2].body["max_tokens"] == 600);  // the pool's
  CHECK(sent[2].body.contains("response_format"));  // the schema, on a provider that takes one
  CHECK(sent[3].body["max_tokens"] == 100);
}

TEST_CASE("try every job: a background job on a model of its own is asked on its own; a fallback that stood in is named") {
  Run rig(std::string(kCloud) + "\n[slots.memory]\nmodel = \"model-m\"\n");
  rig.server->script("", models_of({"model-a", "model-b", "model-m"}));
  rig.server->script("model-a", http_error(500, "{}"));
  rig.server->script("model-b", sse_reply({"A lantern glows."}));
  rig.server->script("model-a", sse_reply({kObject}));
  rig.server->script("model-a", sse_reply({kPick}));
  rig.server->script("model-m", sse_reply({"I would rather talk."}));
  SelfTest run(*rig.service->client().config(), false, 10);
  rig.drive(run);
  const SelfTestReport& r = run.report();
  CHECK(r.job(kDialogue)->state == CheckState::Passed);
  CHECK(r.job(kDialogue)->stood_in);
  CHECK(r.job(kDialogue)->model == "model-b");
  CHECK(r.job(kBarkPool)->state == CheckState::Passed);
  CHECK(r.job(kDecisions)->state == CheckState::Passed);
  // It answered, but not with the object asked for: failed, with no error class.
  CHECK(r.job(kMemory)->state == CheckState::Failed);
  CHECK(r.job(kMemory)->error == ErrorClass::None);
  CHECK(r.job(kMemory)->model == "model-m");
  CHECK_FALSE(r.passed());
}

TEST_CASE("try every job: a provider that does not answer its list skips its jobs; a missing model fails the list") {
  SUBCASE("the key refused") {
    Run rig;
    rig.server->script("", http_error(403, "{}"));
    SelfTest run(*rig.service->client().config(), false, 10);
    rig.drive(run);
    const SelfTestReport& r = run.report();
    CHECK(r.lists[0].state == CheckState::Failed);
    CHECK(r.lists[0].error == ErrorClass::Auth);
    for (const JobCheck& c : r.jobs) CHECK(c.state == CheckState::Skipped);
    CHECK_FALSE(r.passed());
    CHECK(rig.server->requests().size() == 1);
  }
  SUBCASE("one provider of two: a job whose fallback is on the other is tried all the same") {
    Run rig(kTwoClouds);
    rig.server->script("", http_error(403, "{}"));
    rig.server->script("", models_of({"model-b"}));
    rig.server->script("model-b", sse_reply({kObject}));
    rig.server->script("model-b", sse_reply({"B"}));
    rig.server->script("model-a", http_error(403, "{}"));
    SelfTest run(*rig.service->client().config(), false, 10);
    rig.drive(run);
    // Conversation's call finds the key refused, which says so and sets the provider aside; its fallback serves the rest.
    CHECK(run.report().job(kDialogue)->state == CheckState::Failed);
    CHECK(run.report().job(kDialogue)->error == ErrorClass::Auth);
    CHECK(run.report().job(kDialogue)->status == 403);
    for (const std::string_view slot : {kBarkPool, kDecisions, kMemory}) {
      CAPTURE(slot);
      CHECK(run.report().job(slot)->state == CheckState::Passed);
      CHECK(run.report().job(slot)->provider == "other");
    }
    CHECK(run.report().job(kDecisions)->stood_in);
  }
  SUBCASE("the slot's model not listed") {
    Run rig;
    rig.server->script("", models_of({"model-b"}));
    rig.server->script("model-a", sse_reply({"Fine."}));
    rig.server->script("model-a", sse_reply({kObject}));
    rig.server->script("model-a", sse_reply({kPick}));
    SelfTest run(*rig.service->client().config(), false, 10);
    rig.drive(run);
    const SelfTestReport& r = run.report();
    CHECK(r.lists[0].state == CheckState::Failed);
    CHECK(r.lists[0].error == ErrorClass::None);
    CHECK(r.lists[0].missing == std::vector<std::string>{"dialogue"});  // the slots that borrow it add nothing
    CHECK(r.job(kDialogue)->state == CheckState::Passed);  // it answered: the jobs are still tried
    CHECK(r.job(kMemory)->state == CheckState::Passed);
  }
  SUBCASE("no job has a model") {
    Run rig("schema = 1\n[[provider]]\nid = \"box\"\nbase_url = \"http://127.0.0.1:1234/v1\"\n");
    SelfTest run(*rig.service->client().config(), false, 10);
    rig.drive(run);
    CHECK(run.report().lists.empty());
    for (const JobCheck& c : run.report().jobs) CHECK(c.state == CheckState::Skipped);
    CHECK(rig.server->requests().empty());
  }
  SUBCASE("a refused form: the pick the rules made") {
    Run rig;
    rig.server->script("", models_of({"model-a"}));
    rig.server->script("model-a", sse_reply({"A lantern glows."}));
    rig.server->script("model-a", sse_reply({kObject}));
    rig.server->script("model-a", sse_reply({"Neither of them."}));
    SelfTest run(*rig.service->client().config(), false, 10);
    rig.drive(run);
    CHECK(run.report().job(kDecisions)->state == CheckState::Failed);
    CHECK(run.report().job(kDecisions)->error == ErrorClass::None);
    CHECK(run.report().job(kMemory)->state == CheckState::Passed);
  }
  SUBCASE("jobs given a provider alone: each asks under its own title, and no list calls one missing") {
    Run rig("schema = 1\n[[provider]]\nid = \"box\"\nkind = \"local\"\nbase_url = \"http://127.0.0.1:1234/v1\"\n"
            "[slots.dialogue]\nprovider = \"box\"\n");
    rig.server->script("", models_of({"talker-small"}));
    rig.server->script("dialogue", sse_reply({"A lantern glows."}));
    rig.server->script("combat", sse_reply({kObject}));
    rig.server->script("target-selector", sse_reply({kPick}));
    rig.server->script("memory", sse_reply({kObject}));
    SelfTest run(*rig.service->client().config(), false, 10);
    rig.drive(run);
    CHECK(run.report().lists[0].state == CheckState::Passed);
    CHECK(run.report().lists[0].missing.empty());
    CHECK(run.report().passed());
    CHECK(run.report().job(kMemory)->model == "memory");
  }
  SUBCASE("the lists alone") {
    Run rig(kTwoClouds);
    rig.server->script("", models_of({"model-a"}));
    rig.server->script("", models_of({"model-b"}));
    SelfTest run(*rig.service->client().config(), true, 10);
    rig.drive(run);
    const SelfTestReport& r = run.report();
    REQUIRE(r.lists.size() == 2);
    CHECK(r.lists[0].provider == "cloud");
    CHECK(r.lists[1].provider == "other");
    CHECK(r.done());
    CHECK(r.jobs.empty());  // not part of a model list
    CHECK(rig.server->requests().size() == 2);
  }
  SUBCASE("one provider's list alone") {
    Run rig(kTwoClouds);
    rig.server->script("", models_of({"model-b"}));
    SelfTest run(*rig.service->client().config(), true, 10, "other");
    rig.drive(run);
    REQUIRE(run.report().lists.size() == 1);
    CHECK(run.report().lists[0].provider == "other");
    CHECK(run.report().lists[0].state == CheckState::Passed);
    CHECK(rig.server->requests().size() == 1);
    CHECK(SelfTest(*rig.service->client().config(), true, 10, "nobody").done());
  }
}

TEST_CASE("self-test: the JSON check takes the object asked for, and nothing else") {
  CHECK(SelfTest::json_answer_ok(R"({"place": "harbour", "count": 4})"));
  CHECK(SelfTest::json_answer_ok("```json\n{\"place\": \"harbour\", \"count\": 4}\n```"));
  CHECK_FALSE(SelfTest::json_answer_ok(R"({"place": "harbour"})"));
  CHECK_FALSE(SelfTest::json_answer_ok(R"({"place": "harbour", "count": "4"})"));
  CHECK_FALSE(SelfTest::json_answer_ok(R"({"place": "", "count": 4})"));
  CHECK_FALSE(SelfTest::json_answer_ok(R"({"place": "harbour", "count": 4, "more": 1})"));
  CHECK_FALSE(SelfTest::json_answer_ok("Here it is: {\"place\": \"harbour\", \"count\": 4}"));
  CHECK_FALSE(SelfTest::json_answer_ok(""));
}

TEST_CASE("self-test: the verdict's bounds are C5's") {
  CHECK(verdict_of(Millis(1600)) == Verdict::Quick);
  CHECK(verdict_of(Millis(1601)) == Verdict::Acceptable);
  CHECK(verdict_of(Millis(3000)) == Verdict::Acceptable);
  CHECK(verdict_of(Millis(3001)) == Verdict::Slow);
}

TEST_CASE("self-test: a run cancelled midway reads Skipped where it did not finish") {
  Run rig;
  rig.server->set_auto_advance(false);
  rig.server->script("", hang());
  SelfTest run(*rig.service->client().config(), false, 10);
  run.step(*rig.service);
  REQUIRE(eventually([&] { return rig.server->active() == 1; }));
  run.cancel(*rig.service);
  CHECK(run.done());
  CHECK(run.report().lists[0].state == CheckState::Skipped);
  for (const JobCheck& c : run.report().jobs) CHECK(c.state == CheckState::Skipped);
}

// ---- The edits.

TEST_CASE("edit_providers: a new file, a preset's provider added, the preset set; checked by parse_config") {
  ProvidersEdit edit;
  edit.preset = "custom";
  edit.add.push_back(ProviderEntry{"router", Flavor::OpenAI, ProviderKind::Cloud,
                                   "https://router.example.invalid/api/v1/", "secrets:router", JsonMode::JsonSchema});
  const EditedText made = edit_providers("", edit);
  REQUIRE(made.ok);
  CHECK(made.text.find("schema = 1") != std::string::npos);
  CHECK(made.text.find("[[provider]]") != std::string::npos);
  ConfigTexts texts;
  texts.providers = made.text;
  texts.secrets = "[keys]\nrouter = \"invented-router-key\"\n";
  const Config cfg = parse_config(texts, no_env);
  REQUIRE(cfg.providers.size() == 1);
  CHECK(cfg.providers[0].id == "router");
  CHECK(cfg.providers[0].base_url == "https://router.example.invalid/api/v1");
  CHECK(cfg.providers[0].json_mode == JsonMode::JsonSchema);
  CHECK(cfg.providers[0].key.has_value());
  CHECK(cfg.preset == "custom");

  // Adding the same id again is refused; another is appended, every other key kept.
  CHECK(edit_providers(made.text, edit).why == "duplicate_id");
  ProvidersEdit more;
  more.add.push_back(ProviderEntry{"second", Flavor::OpenAI, ProviderKind::Cloud, "https://second.example.invalid/v1",
                                   "secrets:second", JsonMode::None});
  const EditedText both = edit_providers(made.text, more);
  REQUIRE(both.ok);
  texts.providers = both.text;
  CHECK(parse_config(texts, no_env).providers.size() == 2);
}

TEST_CASE("edit_providers: a removed provider takes the [slots.*] that name it; a refused file is never written") {
  const EditedText removed = edit_providers(kTwoClouds, ProvidersEdit{std::nullopt, {}, {"other"}, {}, {}, {}});
  REQUIRE(removed.ok);
  CHECK(removed.text.find("other.example.invalid") == std::string::npos);
  CHECK(removed.text.find("model = \"model-a\"") != std::string::npos);  // dialogue's model is on the one that stays
  CHECK(removed.text.find("fallback") == std::string::npos);             // its fallback was on "other"
  const EditedText first = edit_providers(kTwoClouds, ProvidersEdit{std::nullopt, {}, {"cloud"}, {}, {}, {}});
  REQUIRE(first.ok);
  CHECK(first.text.find("[slots") == std::string::npos);  // and here its model
  ConfigTexts texts;
  texts.providers = removed.text;
  texts.secrets = kSecrets;
  CHECK(parse_config(texts, no_env).providers.size() == 1);
  CHECK(edit_providers(kTwoClouds, ProvidersEdit{std::nullopt, {}, {"nobody"}, {}, {}, {}}).why == "unknown_id");
  CHECK(edit_providers("schema = 1\n[provider\n", ProvidersEdit{}).why == "refused");
  CHECK(edit_providers("schema = 1\nprovider = 3\n", ProvidersEdit{std::nullopt, {}, {"x"}, {}, {}, {}}).why ==
        "not_a_table");
}

TEST_CASE("edit_providers: the player's own notes and layout stay in the file") {
  const std::string text =
      "# my servers\nschema = 1\n\n[[provider]]  # in the hall\nid = \"hall\"\nkind = \"local\"\nflavor = \"openai\"\n"
      "base_url = \"http://127.0.0.1:1234/v1\"  # its usual port\n\n[slots.dialogue]\nprovider = \"hall\"\n"
      "model = \"small\"  # quick\nfallback = \"tiny\"\n# the end\n";
  ProvidersEdit pick;
  pick.slots.push_back(SlotEdit{std::string(kDialogue), "hall", "large", ""});
  const EditedText picked = edit_providers(text, pick);
  REQUIRE(picked.ok);
  std::string want = text;
  want.replace(want.find("\"small\""), 7, "\"large\"");
  CHECK(picked.text == want);
  // A provider added and taken away again leaves the file as it was.
  ProvidersEdit more;
  more.add.push_back(ProviderEntry{"second", Flavor::OpenAI, ProviderKind::Cloud, "https://second.example.invalid/v1",
                                   "secrets:second", JsonMode::None});
  const EditedText both = edit_providers(text, more);
  REQUIRE(both.ok);
  CHECK(both.text.rfind(text, 0) == 0);
  CHECK(edit_providers(both.text, ProvidersEdit{std::nullopt, {}, {"second"}, {}, {}, {}}).text == text);
}

TEST_CASE("edit_providers: a job's model chosen and reset, its fallback kept; a key's place set on an entry") {
  // kCloud's dialogue has its own [slots.dialogue] with a fallback: a new model keeps the fallback.
  ProvidersEdit pick;
  pick.slots.push_back(SlotEdit{std::string(kDialogue), "cloud", "model-c", ""});
  pick.slots.push_back(SlotEdit{std::string(kMemory), "cloud", "model-b", ""});
  const EditedText picked = edit_providers(kCloud, pick);
  REQUIRE(picked.ok);
  Config cfg = make_config(picked.text);
  REQUIRE(cfg.slot(kDialogue).models.size() == 2);
  CHECK(cfg.slot(kDialogue).models[0].model == "model-c");
  CHECK(cfg.slot(kDialogue).models[1].model == "model-b");  // the fallback the file gave it
  CHECK(cfg.slot(kMemory).models.front().model == "model-b");
  CHECK(cfg.borrowed.count(std::string(kMemory)) == 0);
  CHECK(picked.text.find("extra_body") != std::string::npos);  // every other key kept
  // Reset: the slot's table goes, and the slot borrows again.
  ProvidersEdit reset;
  reset.slots.push_back(SlotEdit{std::string(kMemory), "", "", ""});
  const EditedText back = edit_providers(picked.text, reset);
  REQUIRE(back.ok);
  cfg = make_config(back.text);
  CHECK(cfg.borrowed.at(std::string(kMemory)) == std::string(kDialogue));
  reset.slots = {SlotEdit{std::string(kDialogue), "", "", ""}};
  const EditedText none = edit_providers(back.text, reset);
  REQUIRE(none.ok);
  CHECK(none.text.find("slots") == std::string::npos);
  CHECK(edit_providers(kCloud, ProvidersEdit{std::nullopt, {}, {}, {SlotEdit{"chatter", "cloud", "x", ""}}, {}, {}})
            .why == "unknown_slot");
  CHECK(edit_providers(kCloud,
                       ProvidersEdit{std::nullopt, {}, {}, {SlotEdit{std::string(kMemory), "a b", "x", ""}}, {}, {}})
            .why == "bad_entry");
  const ProvidersEdit memory_pick{std::nullopt, {}, {}, {SlotEdit{std::string(kMemory), "c", "x", ""}}, {}, {}};
  CHECK(edit_providers("schema = 1\nslots = 2\n", memory_pick).why == "not_a_table");

  // A key's place on a provider of the player's own (a server on this PC, which had none).
  ProvidersEdit own;
  own.add.push_back(own_provider("box", "http://127.0.0.1:1234/v1", true));
  CHECK(own.add[0].kind == ProviderKind::Local);
  CHECK(own.add[0].key_ref.empty());
  const EditedText added = edit_providers(kTwoClouds, own);
  REQUIRE(added.ok);
  ConfigTexts texts;
  texts.providers = added.text;
  texts.secrets = std::string(kSecrets) + "box = \"invented-box-key\"\n";
  REQUIRE(parse_config(texts, no_env).provider("box") != nullptr);
  CHECK_FALSE(parse_config(texts, no_env).provider("box")->key.has_value());
  ProvidersEdit ref;
  ref.key_refs.push_back(KeyRefEdit{"box", "secrets:box"});
  const EditedText keyed = edit_providers(added.text, ref);
  REQUIRE(keyed.ok);
  texts.providers = keyed.text;
  CHECK(parse_config(texts, no_env).provider("box")->key.has_value());
  CHECK(edit_providers(added.text, ProvidersEdit{std::nullopt, {}, {}, {}, {KeyRefEdit{"nobody", "secrets:x"}}, {}})
            .why == "unknown_id");
  CHECK(edit_providers(added.text, ProvidersEdit{std::nullopt, {}, {}, {}, {KeyRefEdit{"box", "env:X"}}, {}}).why ==
        "bad_entry");
  // A cloud one keeps its key under its own name from the start.
  const ProviderEntry cloud = own_provider("far", "https://far.example.invalid/v1", false);
  CHECK(cloud.kind == ProviderKind::Cloud);
  CHECK(cloud.key_ref == "secrets:far");
  // Removing every provider leaves no list behind, and a key's place for a gone one is refused.
  const ProvidersEdit both_gone{std::nullopt, {}, {"other", "box"}, {}, {KeyRefEdit{"box", "secrets:box"}}, {}};
  CHECK(edit_providers(added.text, both_gone).why == "unknown_id");
}

TEST_CASE("edit_providers: a job moved to another provider; the slots with a table of their own are the picked ones") {
  // Two providers: dialogue's table names its fallback with no provider of its own, so it is cloud's.
  const std::string two = R"(
schema = 1

[[provider]]
id = "cloud"
base_url = "https://llm.example.invalid/api/v1"
key_ref = "secrets:cloud"

[[provider]]
id = "own"
kind = "local"
base_url = "http://127.0.0.1:1234/v1"

[slots.dialogue]
provider = "cloud"
model = "model-a"
fallback = "model-b"
)";
  Config cfg = make_config(two);
  CHECK(cfg.picked == std::set<std::string, std::less<>>{std::string(kDialogue)});
  // Dialogue moved to "own", its fallback kept on cloud's; memory given a table of its own.
  ProvidersEdit move;
  move.slots.push_back(SlotEdit{std::string(kDialogue), "own", "model-own", "cloud"});
  move.slots.push_back(SlotEdit{std::string(kMemory), "own", "model-own", ""});
  const EditedText moved = edit_providers(two, move);
  REQUIRE(moved.ok);
  cfg = make_config(moved.text);
  REQUIRE(cfg.slot(kDialogue).models.size() == 2);
  CHECK(cfg.slot(kDialogue).models[0].provider == "own");
  CHECK(cfg.slot(kDialogue).models[0].model == "model-own");
  CHECK(cfg.slot(kDialogue).models[1].provider == "cloud");  // where it was
  CHECK(cfg.slot(kDialogue).models[1].model == "model-b");
  CHECK(cfg.slot(kMemory).models.front().provider == "own");
  CHECK(cfg.picked == std::set<std::string, std::less<>>{std::string(kDialogue), std::string(kMemory)});
  // A fallback that names its provider already keeps it; the job's own provider is never written as its fallback's.
  ProvidersEdit again;
  again.slots.push_back(SlotEdit{std::string(kDialogue), "cloud", "model-c", "own"});
  const EditedText back = edit_providers(moved.text, again);
  REQUIRE(back.ok);
  cfg = make_config(back.text);
  CHECK(cfg.slot(kDialogue).models[1].provider == "cloud");
  const EditedText same = edit_providers(two, ProvidersEdit{std::nullopt, {}, {}, {SlotEdit{std::string(kDialogue),
                                                                                           "cloud", "model-c", "cloud"}},
                                                            {}, {}});
  REQUIRE(same.ok);
  CHECK(same.text.find("fallback_provider") == std::string::npos);
  CHECK(edit_providers(two,
                       ProvidersEdit{std::nullopt, {}, {}, {SlotEdit{std::string(kDialogue), "own", "m", "a b"}}, {}, {}})
            .why == "bad_entry");
  // A reset takes the table away, and the slot is no longer picked.
  const EditedText reset = edit_providers(moved.text, ProvidersEdit{std::nullopt, {}, {}, {SlotEdit{std::string(kMemory),
                                                                                                   "", "", ""}},
                                                                    {}, {}});
  REQUIRE(reset.ok);
  CHECK(make_config(reset.text).picked == std::set<std::string, std::less<>>{std::string(kDialogue)});
  CHECK(make_config(kTwoClouds).picked.size() == 1);
  CHECK(make_config(kLocal).picked.count(std::string(kMemory)) == 0);
}

TEST_CASE("edit_providers: a job's fallback chosen and removed, the rest of its table kept; what each table gives") {
  const std::string two = R"(
schema = 1

[[provider]]
id = "cloud"
base_url = "https://llm.example.invalid/api/v1"
key_ref = "secrets:cloud"

[[provider]]
id = "own"
kind = "local"
base_url = "http://127.0.0.1:1234/v1"

[slots.dialogue]
provider = "cloud"
model = "model-a"

[slots.memory]
provider = "cloud"
model = "model-m"
fallback = "model-b"
)";
  Config cfg = make_config(two);
  CHECK(cfg.picked == std::set<std::string, std::less<>>{std::string(kDialogue), std::string(kMemory)});
  CHECK(cfg.picked_fallback == std::set<std::string, std::less<>>{std::string(kMemory)});
  // Dialogue's fallback on "own": written with its provider named, the job's own pick kept.
  ProvidersEdit pick;
  pick.fallbacks.push_back(FallbackEdit{std::string(kDialogue), "own", "model-own"});
  const EditedText picked = edit_providers(two, pick);
  REQUIRE(picked.ok);
  cfg = make_config(picked.text);
  REQUIRE(cfg.slot(kDialogue).models.size() == 2);
  CHECK(cfg.slot(kDialogue).models[0].model == "model-a");
  CHECK(cfg.slot(kDialogue).models[1].provider == "own");
  CHECK(cfg.slot(kDialogue).models[1].model == "model-own");
  CHECK(cfg.picked_fallback.count(std::string(kDialogue)) == 1);
  // A job moved afterwards leaves its fallback where it was.
  ProvidersEdit move;
  move.slots.push_back(SlotEdit{std::string(kDialogue), "own", "model-own-2", "own"});
  cfg = make_config(edit_providers(picked.text, move).text);
  CHECK(cfg.slot(kDialogue).models[1].provider == "own");
  CHECK(cfg.slot(kDialogue).models[1].model == "model-own");
  // Memory's fallback removed: the job's pick stays, with no fallback; dialogue's removed too.
  ProvidersEdit gone;
  gone.fallbacks.push_back(FallbackEdit{std::string(kMemory), "", ""});
  gone.fallbacks.push_back(FallbackEdit{std::string(kDialogue), "", ""});
  const EditedText removed = edit_providers(picked.text, gone);
  REQUIRE(removed.ok);
  CHECK(removed.text.find("fallback") == std::string::npos);
  cfg = make_config(removed.text);
  CHECK(cfg.slot(kMemory).models.size() == 1);
  CHECK(cfg.slot(kMemory).models[0].model == "model-m");
  CHECK(cfg.picked == std::set<std::string, std::less<>>{std::string(kDialogue), std::string(kMemory)});
  CHECK(cfg.picked_fallback.empty());
  // A table that gives a fallback alone goes with it; a slot with no table has nothing to remove.
  const std::string only = std::string(two) + "\n[slots.bark_pool]\nfallback = \"model-p\"\nfallback_provider = \"own\"\n";
  ProvidersEdit pool;
  pool.fallbacks.push_back(FallbackEdit{std::string(kBarkPool), "", ""});
  pool.fallbacks.push_back(FallbackEdit{std::string(kSelftest), "", ""});
  const EditedText back = edit_providers(only, pool);
  REQUIRE(back.ok);
  CHECK(back.text.find("bark_pool") == std::string::npos);
  CHECK(back.text.find("model-b") != std::string::npos);  // memory's, untouched
  // Refused: a slot that is not one, a provider that is no name, slots that are not a table.
  CHECK(edit_providers(two, ProvidersEdit{std::nullopt, {}, {}, {}, {}, {FallbackEdit{"chatter", "own", "x"}}}).why ==
        "unknown_slot");
  CHECK(edit_providers(two, ProvidersEdit{std::nullopt, {}, {}, {}, {}, {FallbackEdit{"memory", "a b", "x"}}}).why ==
        "bad_entry");
  CHECK(edit_providers("schema = 1\nslots = 2\n", ProvidersEdit{std::nullopt, {}, {}, {}, {},
                                                                {FallbackEdit{"memory", "own", "x"}}})
            .why == "not_a_table");
}

TEST_CASE("the model list asks every provider, a provider no job uses too, and keeps what each listed") {
  const std::string idle = std::string(kTwoClouds) + R"(
[[provider]]
id = "idle"
base_url = "https://idle.example.invalid/v1"
key_ref = "secrets:cloud"
)";
  Run rig(idle);
  rig.server->script("", models_of({"model-a"}));
  rig.server->script("", models_of({"model-b"}));
  rig.server->script("", models_of({"spare-1", "spare-2", "spare-3"}));
  SelfTest list(*rig.service->client().config(), true, 2000);
  REQUIRE(list.report().lists.size() == 3);
  CHECK(list.report().lists[2].provider == "idle");
  rig.drive(list);
  // The fake server answers in the order the lists reach it, which the workers decide: each list keeps what came back
  // to it, so the three answers are there, one a list.
  std::vector<std::vector<std::string>> kept;
  for (const ListCheck& c : list.report().lists) kept.push_back(c.models);
  std::sort(kept.begin(), kept.end());
  CHECK(kept == std::vector<std::vector<std::string>>{{"model-a"}, {"model-b"}, {"spare-1", "spare-2", "spare-3"}});
  CHECK(list.report().lists[2].state != CheckState::Waiting);
  // The self-test asks only the providers its slots name.
  CHECK(SelfTest(*rig.service->client().config(), false, 3000).report().lists.size() == 2);
}

TEST_CASE("a provider at a name that only starts with 127. is not this PC's: http:// to it is refused for a cloud one") {
  ConfigTexts texts;
  texts.providers = "schema = 1\n[[provider]]\nid = \"near\"\nbase_url = \"http://127.0.0.1:1234/v1\"\n";
  CHECK(parse_config(texts, no_env).providers.front().kind == ProviderKind::Local);
  texts.providers = "schema = 1\n[[provider]]\nid = \"far\"\nbase_url = \"http://127.example.invalid/v1\"\n";
  CHECK_THROWS_AS((void)parse_config(texts, no_env), ConfigError);  // a cloud provider over http://
}

TEST_CASE("preset_providers: the providers a preset names that providers.toml lacks, each with its own key") {
  const std::string models = R"(
schema = 1

[preset.two.providers.main]
flavor = "openai"
kind = "cloud"
base_url = "https://main.example.invalid/api/v1"

[preset.two.providers.fast]
base_url = "https://fast.example.invalid/v1"

[preset.two]
dialogue = { provider = "main", model = "talker" }
bark_live = { provider = "fast", model = "quick" }

[preset.one]
provider = { flavor = "openai", kind = "cloud", base_url = "https://one.example.invalid/v1/" }
dialogue = { model = "talker" }

[preset.near]
provider = { kind = "local" }
all = { model_hint = ["small"] }
)";
  CHECK(preset_ids(models) == std::vector<std::string>{"near", "one", "two"});  // toml++ keeps them by name
  const std::vector<ProviderEntry> two = preset_providers(models, "two", {});
  REQUIRE(two.size() == 2);
  // toml++ keeps a table's keys in order: fast before main.
  const auto main = std::find_if(two.begin(), two.end(), [](const ProviderEntry& e) { return e.id == "main"; });
  REQUIRE(main != two.end());
  CHECK(main->key_ref == "secrets:main");
  CHECK(main->kind == ProviderKind::Cloud);
  const std::vector<ProviderEntry> one = preset_providers(models, "one", {});
  REQUIRE(one.size() == 1);
  CHECK(one[0].id == "one");
  CHECK(one[0].base_url == "https://one.example.invalid/v1");

  // Matched by base_url: nothing to add once providers.toml has it, and the preset's configuration then loads.
  ProvidersEdit add{std::string("two"), two, {}, {}, {}, {}};
  const EditedText written = edit_providers("", add);
  REQUIRE(written.ok);
  ConfigTexts texts;
  texts.providers = written.text;
  texts.models = models;
  const Config cfg = parse_config(texts, no_env);
  CHECK(preset_providers(models, "two", cfg.providers).empty());
  CHECK(cfg.slot(kDialogue).models.front().provider == "main");
  CHECK(cfg.slot(kBarkLive).models.front().provider == "fast");
  CHECK(unused_providers(cfg).empty());
  // A job's fallback alone in a table of its own, over the preset's model: the model stays the preset's, and the table
  // counts as a pick of the fallback only.
  ConfigTexts fallback = texts;
  fallback.providers = edit_providers(written.text, ProvidersEdit{std::nullopt, {}, {}, {}, {},
                                                                  {FallbackEdit{std::string(kBarkLive), "main", "spare"}}})
                           .text;
  const Config with = parse_config(fallback, no_env);
  REQUIRE(with.slot(kBarkLive).models.size() == 2);
  CHECK(with.slot(kBarkLive).models[0].provider == "fast");
  CHECK(with.slot(kBarkLive).models[0].model == "quick");
  CHECK(with.slot(kBarkLive).models[1].provider == "main");
  CHECK(with.slot(kBarkLive).models[1].model == "spare");
  CHECK(with.picked.empty());
  CHECK(with.picked_fallback == std::set<std::string, std::less<>>{std::string(kBarkLive)});

  CHECK_THROWS_AS((void)preset_providers(models, "missing", {}), ConfigError);
  CHECK_THROWS_AS((void)preset_providers(models, "near", {}), ConfigError);  // the probe finds a local server
}

TEST_CASE("unused_providers and secret_names") {
  const std::string three = std::string(kTwoClouds) + R"(
[[provider]]
id = "idle"
base_url = "https://idle.example.invalid/v1"
key_ref = "secrets:idle"
)";
  ConfigTexts texts;
  texts.providers = three;
  texts.secrets = kSecrets;
  const Config cfg = parse_config(texts, no_env);
  CHECK(unused_providers(cfg) == std::vector<std::string>{"idle"});
  CHECK(secret_names(cfg.providers) == std::vector<std::string>{"cloud", "idle", "other"});
}

TEST_CASE("edit_secrets: a key set and cleared, every other kept, never in a reason") {
  const Secret key("invented-new-key");
  const EditedSecrets set = edit_secrets(kSecrets, "router", &key);
  REQUIRE(set.ok);
  CHECK(set.text.reveal().find("router = 'invented-new-key'") != std::string::npos);
  CHECK(set.text.reveal().find("invented-test-key") != std::string::npos);
  const EditedSecrets cleared = edit_secrets(set.text.reveal(), "cloud", nullptr);
  REQUIRE(cleared.ok);
  CHECK(cleared.text.reveal().find("invented-test-key") == std::string::npos);
  CHECK(cleared.text.reveal().find("invented-new-key") != std::string::npos);
  const EditedSecrets fresh = edit_secrets("", "router", &key);
  REQUIRE(fresh.ok);
  ConfigTexts texts;
  texts.providers = R"(
schema = 1
[[provider]]
id = "router"
base_url = "https://router.example.invalid/v1"
key_ref = "secrets:router"
)";
  texts.secrets = fresh.text.reveal();
  CHECK(parse_config(texts, no_env).providers[0].key->reveal() == "invented-new-key");
  const EditedSecrets bad = edit_secrets("[keys\nx = \"invented-test-key\"\n", "router", &key);
  CHECK_FALSE(bad.ok);
  CHECK(bad.why == "refused");
  CHECK(edit_secrets(kSecrets, "a name", &key).why == "bad_name");
  CHECK(edit_secrets("keys = 1\n", "router", &key).why == "not_a_table");
  CHECK(keys_set(set.text.reveal()) == std::vector<std::string>{"cloud", "other", "router"});
  CHECK(keys_set("[keys]\nempty = \"\"\n").empty());
  CHECK(keys_set("[keys\n").empty());
}

TEST_CASE("clean_key: a pasted key's spaces and line end go; a key with spaces or controls inside is none") {
  CHECK(clean_key("  invented-key\r\n")->reveal() == "invented-key");
  CHECK_FALSE(clean_key("").has_value());
  CHECK_FALSE(clean_key(" \n").has_value());
  CHECK_FALSE(clean_key("two words").has_value());
  CHECK_FALSE(clean_key(std::string("with\x01" "control")).has_value());
  CHECK_FALSE(clean_key(std::string(1025, 'k')).has_value());
  CHECK(clean_key(std::string(1024, 'k')).has_value());
}

TEST_CASE("edits: every job on one model, whatever the file gave them before") {
  const std::string models = std::string(shipped_models());
  ConfigTexts texts;
  texts.models = models;
  texts.secrets = "[keys]\nopenrouter = \"invented-key\"\n";
  ProvidersEdit first;
  first.preset = "cloud-budget";
  first.add = preset_providers(models, "cloud-budget", {});
  first.add.push_back(own_provider("storeroom-pc", "http://127.0.0.1:1234/v1", true, "Storeroom PC"));
  const EditedText made = edit_providers("", first);
  REQUIRE(made.ok);
  texts.providers = made.text + "\n[slots.memory]\nprovider = \"openrouter\"\nmodel = \"model-m\"\n";
  Config cfg = parse_config(texts, no_env);
  CHECK(cfg.provider("storeroom-pc")->name == "Storeroom PC");
  CHECK(cfg.slot(kDialogue).models.front().provider == "openrouter");

  const EditedText moved = edit_providers(texts.providers, all_jobs_on("storeroom-pc", "talker-small"));
  REQUIRE(moved.ok);
  texts.providers = moved.text;
  cfg = parse_config(texts, no_env);
  CHECK(cfg.preset == "custom");
  for (const std::string_view slot : known_slots()) {
    CAPTURE(slot);
    REQUIRE(cfg.slot(slot).models.size() == 1);
    CHECK(cfg.slot(slot).models.front().provider == "storeroom-pc");
    CHECK(cfg.slot(slot).models.front().model == "talker-small");
  }
  CHECK(cfg.picked == std::set<std::string, std::less<>>{std::string(kDialogue)});
}

TEST_CASE("edits: a job is chosen by its provider alone; the name is its title until the player types one") {
  const std::string box = "[[provider]]\nid = \"box\"\nbase_url = \"http://127.0.0.1:1234/v1\"\nkind = \"local\"\n";
  const std::string nook = "[[provider]]\nid = \"nook\"\nbase_url = \"http://127.0.0.1:1235/v1\"\nkind = \"local\"\n";
  const std::string file = "schema = 1\n" + box + "\n" + nook;
  const auto after = [](const std::string& text, const ProvidersEdit& edit) {
    const EditedText done = edit_providers(text, edit);
    CAPTURE(done.why);
    REQUIRE(done.ok);
    return done.text;
  };
  const std::string all = after(file, all_jobs_on("box", ""));
  CHECK(all.find("model") == std::string::npos);
  Config cfg = make_config(all);
  const std::pair<std::string_view, std::string_view> titles[] = {{kDialogue, "dialogue"},
                                                                  {kBarkLive, "dialogue"},
                                                                  {kBarkPool, "combat"},
                                                                  {kDecisions, "target-selector"},
                                                                  {kMemory, "memory"},
                                                                  {kDraft, "dialogue"}};
  for (const auto& [slot, title] : titles) {
    CAPTURE(slot);
    REQUIRE(cfg.slot(slot).models.size() == 1);
    CHECK(cfg.slot(slot).models[0].provider == "box");
    CHECK(cfg.slot(slot).models[0].model == title);
    CHECK(cfg.slot(slot).models[0].titled);
  }
  // One job to the other server, with a title of the player's own; Actions too, which nothing uses yet.
  ProvidersEdit pick;
  pick.slots = {SlotEdit{std::string(kMemory), "nook", "My memory keeper", {}}, SlotEdit{std::string(kActions), "nook", {}, {}}};
  const std::string picked = after(all, pick);
  cfg = make_config(picked);
  CHECK(cfg.slot(kMemory).models[0].provider == "nook");
  CHECK(cfg.slot(kMemory).models[0].model == "My memory keeper");
  CHECK_FALSE(cfg.slot(kMemory).models[0].titled);
  REQUIRE(cfg.reserved.at(std::string(kActions)).size() == 1);
  CHECK(cfg.reserved.at(std::string(kActions))[0].provider == "nook");
  CHECK(cfg.reserved.at(std::string(kActions))[0].model == "actions");
  // The name taken away again leaves the provider; the jobs come back as they were after a change of everything.
  ProvidersEdit untitled;
  untitled.slots = {SlotEdit{std::string(kMemory), "nook", {}, {}}};
  CHECK(make_config(after(picked, untitled)).slot(kMemory).models[0].model == "memory");
  const Config back = make_config(after(after(picked, all_jobs_on("nook", "")), jobs_as_they_are(cfg)));
  CHECK(back.slot(kDialogue).models[0].provider == "box");
  CHECK(back.slot(kDialogue).models[0].titled);
  CHECK(back.slot(kMemory).models[0].model == "My memory keeper");
  CHECK(back.picked == cfg.picked);
  // Every job as a preset has it leaves none of them on Actions either.
  CHECK(after(picked, all_jobs_as("custom")).find("slots") == std::string::npos);
}

TEST_CASE("edits: the player's own pick of Dialogue takes the talk off the preset, its fallback and short lines too") {
  const std::string models = std::string(shipped_models());
  ConfigTexts texts;
  texts.models = models;
  ProvidersEdit edit = all_jobs_as("cloud-budget");
  edit.add = preset_providers(models, "cloud-budget", {});
  edit.add.push_back(own_provider("box", "http://127.0.0.1:1234/v1", true));
  edit.slots = {SlotEdit{std::string(kDialogue), "box", {}, {}}};
  const EditedText made = edit_providers("", edit);
  REQUIRE(made.ok);
  texts.providers = made.text;
  const Config cfg = parse_config(texts, no_env);
  for (const std::string_view slot : {kDialogue, kBarkLive, kDraft, kSelftest}) {
    CAPTURE(slot);
    REQUIRE(cfg.slot(slot).models.size() == 1);
    CHECK(cfg.slot(slot).models[0].provider == "box");
    CHECK(cfg.slot(slot).models[0].model == "dialogue");
  }
  CHECK(cfg.slot(kMemory).models[0].provider == "openrouter");  // the preset's still
  // OpenRouter picked again by its name alone: the preset's own model for the job, a real one.
  edit.slots = {SlotEdit{std::string(kDialogue), "openrouter", {}, {}}};
  texts.providers = edit_providers("", edit).text;
  const Config again = parse_config(texts, no_env);
  edit.slots.clear();
  texts.providers = edit_providers("", edit).text;
  CHECK_FALSE(again.slot(kDialogue).models[0].titled);
  CHECK(again.slot(kDialogue).models[0].model == parse_config(texts, no_env).slot(kDialogue).models[0].model);
}

TEST_CASE("edits: a server that refuses a title has its jobs named, and no other") {
  const std::string box = "[[provider]]\nid = \"box\"\nbase_url = \"http://127.0.0.1:1234/v1\"\nkind = \"local\"\n";
  const std::string nook = "[[provider]]\nid = \"nook\"\nbase_url = \"http://127.0.0.1:1235/v1\"\nkind = \"local\"\n";
  ProvidersEdit jobs = all_jobs_on("box", "");
  jobs.slots.push_back(SlotEdit{std::string(kBarkPool), "nook", {}, {}});
  jobs.slots.push_back(SlotEdit{std::string(kMemory), "box", "keeper", {}});
  jobs.slots.push_back(SlotEdit{std::string(kActions), "box", {}, {}});
  const EditedText made = edit_providers("schema = 1\n" + box + "\n" + nook, jobs);
  REQUIRE(made.ok);
  const Config before = make_config(made.text);
  const std::optional<ProvidersEdit> edit = titles_named(before, "box", "lantern-small");
  REQUIRE(edit);
  const EditedText done = edit_providers(made.text, *edit);
  REQUIRE(done.ok);
  const Config after = make_config(done.text);
  CHECK(after.slot(kDialogue).models[0].model == "lantern-small");
  CHECK_FALSE(after.slot(kDialogue).models[0].titled);
  CHECK(after.slot(kDecisions).models[0].model == "lantern-small");  // it follows Dialogue still
  CHECK(after.picked == before.picked);
  CHECK(after.reserved.at(std::string(kActions))[0].model == "lantern-small");
  CHECK(after.slot(kMemory).models[0].model == "keeper");  // the player's own name stays
  CHECK(after.slot(kBarkPool).models[0].titled);           // the other server never refused one
  CHECK_FALSE(titles_named(after, "box", "lantern-small"));
  CHECK_FALSE(titles_named(before, "box", ""));
}

TEST_CASE("edits: a job alone on a service EldenNet ships models for takes the one it ships, on any preset") {
  // Everything on a server of the player's own, then one job at a time given to OpenRouter by its name alone: such a
  // service answers to its models' names and to nothing else, so a title would leave the job without an answer.
  const std::string models = std::string(shipped_models());
  ConfigTexts texts;
  texts.models = models;
  ProvidersEdit preset = all_jobs_as("cloud-budget");
  preset.add = preset_providers(models, "cloud-budget", {});
  texts.providers = edit_providers("", preset).text;
  const Config shipped = parse_config(texts, no_env);
  ProvidersEdit edit = all_jobs_on("box", "");
  edit.add = preset.add;
  edit.add.push_back(own_provider("box", "http://127.0.0.1:1234/v1", true));
  const EditedText made = edit_providers("", edit);
  REQUIRE(made.ok);
  for (const std::string_view slot : {kDialogue, kBarkPool, kDecisions, kMemory, kActions}) {
    CAPTURE(slot);
    ProvidersEdit pick;
    pick.slots = {SlotEdit{std::string(slot), "openrouter", {}, {}}};
    texts.providers = edit_providers(made.text, pick).text;
    const Config cfg = parse_config(texts, no_env);
    CHECK(cfg.preset == "custom");
    const std::vector<ModelRef>& on = slot == kActions ? cfg.reserved.at(std::string(slot)) : cfg.slot(slot).models;
    REQUIRE(on.size() == 1);
    CHECK(on[0].provider == "openrouter");
    CHECK_FALSE(on[0].titled);
    CHECK(on[0].model == shipped.slot(slot == kActions ? kDialogue : slot).models[0].model);
    if (slot != kMemory) continue;
    CHECK(cfg.slot(kDialogue).models[0].provider == "box");  // the others stay, under their titles
    CHECK(cfg.slot(kBarkPool).models[0].model == "combat");
  }
  // A name of the player's own goes out as typed, and a service nothing is shipped for has the job's title.
  ProvidersEdit named;
  named.slots = {SlotEdit{std::string(kMemory), "openrouter", "keeper-large", {}}};
  named.add = {own_provider("hall", "https://models.example.invalid/v1", false)};
  named.slots.push_back(SlotEdit{std::string(kBarkPool), "hall", {}, {}});
  texts.providers = edit_providers(made.text, named).text;
  const Config other = parse_config(texts, no_env);
  CHECK(other.slot(kMemory).models[0].model == "keeper-large");
  CHECK(other.slot(kBarkPool).models[0].model == "combat");
  CHECK(other.slot(kBarkPool).models[0].titled);
}

TEST_CASE("edits: a provider taken out with what depends on it, and the file still reads") {
  const std::string models = std::string(shipped_models());
  ConfigTexts texts;
  texts.models = models;
  ProvidersEdit first;
  first.preset = "cloud-budget";
  first.add = preset_providers(models, "cloud-budget", {});
  first.add.push_back(own_provider("box", "http://127.0.0.1:1234/v1", true));
  CHECK(first.add.back().name.empty());
  const EditedText made = edit_providers("", first);
  REQUIRE(made.ok);
  texts.providers = made.text + "\n[slots.memory]\nprovider = \"box\"\nmodel = \"talker-small\"\n";
  Config cfg = parse_config(texts, no_env);

  // The preset's own provider: the preset goes, memory stays where it was, and the rest have no model.
  EditedText gone = edit_providers(texts.providers, without_provider(cfg, models, "openrouter"));
  REQUIRE(gone.ok);
  ConfigTexts after = texts;
  after.providers = gone.text;
  const Config left = parse_config(after, no_env);
  CHECK(left.preset == "custom");
  REQUIRE(left.providers.size() == 1);
  CHECK(left.slot(kMemory).models.front().provider == "box");
  CHECK(left.slot(kDialogue).models.empty());

  // One of the player's own: the preset holds, and memory goes back to it.
  gone = edit_providers(texts.providers, without_provider(cfg, models, "box"));
  REQUIRE(gone.ok);
  after.providers = gone.text;
  const Config back = parse_config(after, no_env);
  CHECK(back.preset == "cloud-budget");
  CHECK(back.slot(kMemory).models.front().provider == "openrouter");

  // The last one, of a file whose entry names no provider: nothing is left, and the file reads.
  texts.providers = kLocal;
  cfg = parse_config(texts, no_env);
  gone = edit_providers(texts.providers, without_provider(cfg, models, "local"));
  REQUIRE(gone.ok);
  after.providers = gone.text;
  CHECK(parse_config(after, no_env).providers.empty());
  // And one of two in a file with a fallback on it: the fallback alone goes.
  cfg = make_config(kTwoClouds);
  gone = edit_providers(kTwoClouds, without_provider(cfg, models, "other"));
  REQUIRE(gone.ok);
  const Config one = make_config(gone.text);
  REQUIRE(one.slot(kDialogue).models.size() == 1);
  CHECK(one.slot(kDialogue).models.front().model == "model-a");
}

TEST_CASE("edits: a provider's id is made from what the player calls it") {
  CHECK(provider_id("Storeroom PC", {}) == "storeroom-pc");
  CHECK(provider_id("Storeroom PC", {"storeroom-PC"}) == "storeroom-pc-2");
  CHECK(provider_id("Storeroom PC", {"storeroom-pc", "storeroom-pc-2"}) == "storeroom-pc-3");
  CHECK(provider_id("  -- My server!! (hall) ", {}) == "my-server-hall");
  CHECK(provider_id("\xC3\x89", {}) == "server");
  CHECK(provider_id("", {"server"}) == "server-2");
  CHECK(provider_id(std::string(60, 'a'), {}).size() == 28);
  // Its name, written beside its id where the two differ, and read back.
  ProvidersEdit edit;
  edit.add.push_back(own_provider("hall", "http://127.0.0.1:1234", true, "hall"));
  CHECK(edit.add[0].name.empty());
  edit.add.push_back(own_provider("mill", "http://127.0.0.1:1235/v1/chat/completions", true, "The m\xC3\xBCll"));
  const EditedText made = edit_providers("", edit);
  REQUIRE(made.ok);
  const Config cfg = make_config(made.text);
  CHECK(cfg.providers[0].name.empty());
  CHECK(cfg.providers[1].name == "The m\xC3\xBCll");
  CHECK(cfg.providers[1].base_url == "http://127.0.0.1:1235/v1");
  edit.add = {own_provider("x", "http://127.0.0.1:1/v1", true, "two\nlines")};
  CHECK(edit_providers("", edit).why == "bad_entry");
  CHECK_FALSE(valid_provider_name(std::string(41, 'a')));
  CHECK(valid_provider_name(std::string(40, 'a')));
  CHECK_FALSE(valid_provider_name(" a"));
}

TEST_CASE("service: the servers that answer on this PC, found on a worker; a closed gate ends the search at once") {
  Run rig;
  for (int i = 0; i < 2; ++i) rig.server->script("", models_of({"model-a", "model-b"}));  // the first two ports
  const std::optional<RequestId> id = rig.service->find_local();
  REQUIRE(id.has_value());
  std::optional<LlmEvent> e = rig.service->wait(kPatience);
  REQUIRE(e.has_value());
  CHECK(e->kind == EventKind::ProbeEnded);
  CHECK(e->terminal());
  CHECK(e->id == *id);
  CHECK(e->probe.error == ErrorClass::None);
  REQUIRE(e->probe.servers.size() == 2);
  CHECK(e->probe.servers[0].port == 1234);
  CHECK(e->probe.servers[0].kind == "lmstudio");
  CHECK_FALSE(e->probe.servers[0].confirmed);
  CHECK(e->probe.servers[0].models == 2);
  CHECK(e->probe.servers[1].kind == "ollama");
  for (const Recorded& r : rig.server->requests()) CHECK(r.url.rfind("http://127.0.0.1:", 0) == 0);
  const std::size_t asked = rig.server->requests().size();
  rig.service->set_gate_open(false);
  REQUIRE(rig.service->find_local().has_value());
  e = rig.service->wait(kPatience);
  REQUIRE(e.has_value());
  CHECK(e->probe.error == ErrorClass::GateClosed);
  CHECK(rig.server->requests().size() == asked);
}

TEST_CASE("edits: where models run, and the jobs brought back as they were") {
  const std::string models = std::string(shipped_models());
  ConfigTexts texts;
  texts.models = models;
  ProvidersEdit first = all_jobs_as("cloud-budget");
  first.where = Where::Both;
  first.add = preset_providers(models, "cloud-budget", {});
  REQUIRE(first.add.size() == 1);
  CHECK(first.add[0].name == "OpenRouter");
  CHECK(service_name(models, first.add[0].base_url) == "OpenRouter");
  CHECK(service_name(models, "https://api.example.invalid/v1").empty());
  first.add.push_back(own_provider("box", "http://127.0.0.1:1234/v1", true));
  first.slots.push_back(SlotEdit{std::string(kMemory), "box", "talker-small", {}});
  first.fallbacks.push_back(FallbackEdit{std::string(kBarkPool), "box", "talker-small"});
  const EditedText made = edit_providers("", first);
  REQUIRE(made.ok);
  texts.providers = made.text;
  const Config was = parse_config(texts, no_env);
  CHECK(was.where == Where::Both);

  const EditedText moved = edit_providers(made.text, all_jobs_on("box", "talker-large"));
  REQUIRE(moved.ok);
  texts.providers = moved.text;
  CHECK(parse_config(texts, no_env).slot(kDialogue).models.front().model == "talker-large");
  const EditedText back = edit_providers(moved.text, jobs_as_they_are(was));
  REQUIRE(back.ok);
  texts.providers = back.text;
  const Config now = parse_config(texts, no_env);
  CHECK(now.preset == "cloud-budget");
  CHECK(now.where == Where::Both);
  CHECK(now.picked == was.picked);
  CHECK(now.picked_fallback == was.picked_fallback);
  for (const std::string_view slot : known_slots()) {
    CAPTURE(slot);
    REQUIRE(now.slot(slot).models.size() == was.slot(slot).models.size());
    for (std::size_t i = 0; i < now.slot(slot).models.size(); ++i) {
      CHECK(now.slot(slot).models[i].provider == was.slot(slot).models[i].provider);
      CHECK(now.slot(slot).models[i].model == was.slot(slot).models[i].model);
    }
  }

  // Never chosen: as the providers are.
  CHECK(make_config("schema = 1\n").where == Where::Cloud);
  CHECK(make_config(kTwoClouds).where == Where::Cloud);
  CHECK(make_config(kLocal).where == Where::Own);
  const char* box = "[[provider]]\nid = \"box\"\nbase_url = \"http://127.0.0.1:1234/v1\"\nkind = \"local\"\n";
  CHECK(make_config(std::string(kTwoClouds) + "\n" + box).where == Where::Both);
  CHECK(make_config("schema = 1\nwhere = \"own\"\n").where == Where::Own);
  CHECK_THROWS_AS(make_config("schema = 1\nwhere = \"elsewhere\"\n"), ConfigError);
}

TEST_CASE("edits: every job kept to the cloud, or to servers of the player's own") {
  const std::string models = std::string(shipped_models());
  ConfigTexts texts;
  texts.models = models;
  ProvidersEdit first = all_jobs_as("cloud-budget");
  first.add = preset_providers(models, "cloud-budget", {});
  first.add.push_back(own_provider("box", "http://127.0.0.1:1234/v1", true));
  first.slots.push_back(SlotEdit{std::string(kMemory), "box", "talker-small", {}});
  first.fallbacks.push_back(FallbackEdit{std::string(kBarkPool), "box", "talker-small"});
  const EditedText made = edit_providers("", first);
  REQUIRE(made.ok);
  texts.providers = made.text;
  const Config cfg = parse_config(texts, no_env);
  const auto after = [&](const ProvidersEdit& edit, const std::string& text) {
    const EditedText done = edit_providers(text, edit);
    REQUIRE(done.ok);
    ConfigTexts t = texts;
    t.providers = done.text;
    return parse_config(t, no_env);
  };
  // To the cloud: memory and the pool's fallback go back to the preset's; Conversation is not on the player's own.
  const std::optional<ProvidersEdit> cloud = jobs_kept_to(cfg, ProviderKind::Cloud);
  REQUIRE(cloud.has_value());
  const Config all_cloud = after(*cloud, made.text);
  CHECK(all_cloud.preset == "cloud-budget");
  CHECK(all_cloud.picked.empty());
  for (const auto& [name, slot] : all_cloud.slots) {
    CAPTURE(name);
    for (const ModelRef& m : slot.models) CHECK(m.provider == "openrouter");
  }
  CHECK_FALSE(jobs_kept_to(all_cloud, ProviderKind::Cloud).has_value());
  CHECK_FALSE(jobs_kept_to(cfg, ProviderKind::Local).has_value());

  // To one's own, with Conversation there: the preset's other jobs go with it, and memory keeps its own model.
  ProvidersEdit talk;
  talk.slots.push_back(SlotEdit{std::string(kDialogue), "box", "talker-large", {}});
  const Config mixed = after(talk, made.text);
  const std::optional<ProvidersEdit> own = jobs_kept_to(mixed, ProviderKind::Local);
  REQUIRE(own.has_value());
  const Config all_own = after(*own, edit_providers(made.text, talk).text);
  CHECK(all_own.preset == "custom");
  for (const auto& [name, slot] : all_own.slots) {
    CAPTURE(name);
    REQUIRE_FALSE(slot.models.empty());
    CHECK(slot.models.front().provider == "box");
    CHECK(slot.models.front().model == (name == kMemory ? "talker-small" : "talker-large"));
  }
}
