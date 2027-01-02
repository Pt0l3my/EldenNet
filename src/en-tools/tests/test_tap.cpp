// The eval's speech tap (speech_tap.hpp; NPC §8.2 to §8.6, §12.2; WHY§410): the "Name:" prefixes by class, an
// attempt's context, the counts of a regeneration, the pager's cap and the archaic share, and one reply's speech on
// its own. All data is invented.
#include <doctest.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "en/core/light_check.hpp"
#include "eval_run.hpp"
#include "golden_run.hpp"
#include "light_measure.hpp"
#include "speech_tap.hpp"

using namespace en;
using namespace en::tools;

namespace {

const std::filesystem::path kTalk = std::filesystem::path(EN_TOOLS_SCENARIOS) / "talk";

EvalRun run_of(const char* name, const EvalOptions& options = {}) {
  const auto path = kTalk / name;
  const auto text = read_file(path.string(), 256 * 1024);
  REQUIRE(text.has_value());
  auto scenario = parse_eval_scenario(*text, path.parent_path());
  REQUIRE_MESSAGE(scenario.has_value(), (scenario.has_value() ? std::string() : scenario.error()));
  auto run = run_eval(*scenario, EvalLlm::Mock, options);
  REQUIRE_MESSAGE(run.has_value(), (run.has_value() ? std::string() : run.error()));
  return std::move(*run);
}

const SpeechCounts& first_counts(const EvalRun& run, std::size_t turn) {
  const auto a = run.turns.at(turn).first_try(run.attempts);
  REQUIRE(a.has_value());
  return run.attempts[*a].counts;
}

}  // namespace

TEST_CASE("the speech tap: each attempt's \"Name:\" prefix by class, and its context (WHY 410)") {
  const EvalRun run = run_of("lantern-name-prefix.toml");
  CHECK(run.failed.empty());
  REQUIRE(run.turns.size() == 4);
  const SpeechCounts& a = first_counts(run, 0);
  const SpeechCounts& b = first_counts(run, 1);
  const SpeechCounts& c = first_counts(run, 2);
  CHECK(a.name_class == std::optional<NameClass>(NameClass::Name));
  CHECK(a.name_prefix == "Lantern-Keeper");
  CHECK(b.name_class == std::optional<NameClass>(NameClass::Short));
  CHECK(b.name_prefix == "Old Keeper");
  CHECK(c.name_class == std::optional<NameClass>(NameClass::Long));
  CHECK(c.name_prefix == "The Keeper of the Lamp");
  for (const SpeechCounts* s : {&a, &b, &c}) CHECK(s->name_prefixes() == 1);
  CHECK(first_counts(run, 3).name_prefixes() == 0);  // "But know this:" is the character's own
  // The context the conversation opened the reply with: the persona's names, its word cap, its opener.
  const ReplyContext& ctx = run.attempts[*run.turns[0].first_try(run.attempts)].context;
  CHECK(ctx.words_max == core::ReplyLimits{}.words_max);  // everybody's (O289): the persona's own number isn't read
  CHECK(std::find(ctx.names.begin(), ctx.names.end(), "Lantern-Keeper") != ctx.names.end());
  CHECK(ctx.openers == std::vector<std::string>{"Hm."});
  CHECK_FALSE(ctx.regeneration);
  // The report counts them by class; the summary line has the number alone.
  const nlohmann::json r = eval_report(run);
  CHECK(r["schema"] == 2);
  CHECK(r["metrics"]["name_prefixes"] == nlohmann::json({{"name", 1}, {"short", 1}, {"long", 1}}));
  CHECK(eval_summary(run).find("3 name prefixes") != std::string::npos);
  CHECK(eval_summary(run).find("Keeper") == std::string::npos);
}

TEST_CASE("the speech tap: a regeneration's attempts and the pager's cap") {
  const EvalRun regen = run_of("lantern-regenerate.toml");
  REQUIRE_FALSE(regen.turns.empty());
  const SpeechCounts& first = first_counts(regen, 0);
  CHECK(first.hard[0] + first.hard[1] + first.hard[2] >= 1);  // the hit that regenerated it
  CHECK(regen.turns[0].regeneration(regen.attempts).has_value());
  const EvalRun long_reply = run_of("lantern-long-reply.toml");
  CHECK(first_counts(long_reply, 0).full + first_counts(long_reply, 0).over >= 1);
}

TEST_CASE("run_speech: one reply on its own, with a turn's context, as the conversation would take it") {
  const EvalRun run = run_of("lantern-name-prefix.toml");
  const ReplyContext ctx = run.attempts[*run.turns[0].first_try(run.attempts)].context;
  auto tap = builtin_speech_tap();
  REQUIRE(tap.has_value());
  SUBCASE("a name prefix and markup, removed and counted") {
    const SpeechPass p = run_speech(**tap, ctx, "Lantern-Keeper: *nods* Hm. The lamp is lit.");
    CHECK(p.counts.name_class == std::optional<NameClass>(NameClass::Name));
    CHECK(p.counts.removed[static_cast<std::size_t>(core::Removed::Markup)] >= 1);
    CHECK_FALSE(p.stopped.has_value());
    REQUIRE_FALSE(p.shown.empty());
    for (const std::string& s : p.shown) CHECK(s.find('*') == std::string::npos);
  }
  SUBCASE("a banned word in the first sentence: the reply would regenerate, and nothing of it shows") {
    const SpeechPass p = run_speech(**tap, ctx, "Okay, traveller. The lamp is lit.");
    CHECK(p.stopped == std::optional<core::LintAction>(core::LintAction::Regenerate));
    CHECK(p.hit == std::optional<core::HardList>(core::HardList::Banned));
    CHECK(p.shown.empty());
    CHECK(p.counts.sentences == 2);  // every sentence is counted, after the hit too
  }
  SUBCASE("past the word cap: the model's words, and the pager's cut") {
    const std::string longer =
        "The lamp burns all night and the oil runs low by dawn, most days of the year, for the glass is old and the "
        "stand is older. I trim the wick at dusk and again near midnight, and I wipe the glass with my sleeve until "
        "the "
        "road shows clear below it. Then I wait for the light, and I count the travellers who pass by the crossroads, "
        "one for each bead on the string, and I ask them for the news of the road.";
    const SpeechPass p = run_speech(**tap, ctx, longer);
    CHECK(p.model_words > ctx.words_max);
    CHECK(p.cut_by_pager);
    CHECK(p.model_sentences == 3);
  }
  SUBCASE("a Recall line first (O181): dropped and counted, the reply alone shown; alone, it would regenerate") {
    const SpeechPass p = run_speech(**tap, ctx, "Recall: they ask after the lamp; nothing above.\nThe lamp is lit.");
    CHECK(p.shown == std::vector<std::string>{"The lamp is lit."});
    CHECK(p.counts.recall_lines == 1);
    CHECK(p.counts.removed[static_cast<std::size_t>(core::Removed::RecallLine)] == 1);
    CHECK(p.model_words == 4);
    CHECK_FALSE(p.stopped.has_value());
    const SpeechPass alone = run_speech(**tap, ctx, "Recall: they ask after the lamp; nothing above.\n");
    CHECK(alone.stopped == std::optional<core::LintAction>(core::LintAction::Regenerate));
    CHECK_FALSE(alone.hit.has_value());
    CHECK(alone.shown.empty());
    const SpeechPass open = run_speech(**tap, ctx, "Recall: they ask after the lamp, and");
    CHECK_FALSE(open.stopped.has_value());  // never closed: no sentence, the provider's path
    CHECK(open.shown.empty());
    CHECK(open.counts.recall_lines == 1);
  }
  SUBCASE("interjections alone (WHY 809): nothing shows, and the reply would regenerate, with no list") {
    const SpeechPass p = run_speech(**tap, ctx, "Hm. Ah...");
    CHECK(p.shown.empty());
    CHECK(p.stopped == std::optional<core::LintAction>(core::LintAction::Regenerate));
    CHECK_FALSE(p.hit.has_value());
    ReplyContext again = ctx;
    again.regeneration = true;
    CHECK(run_speech(**tap, again, "Hm.").stopped == std::optional<core::LintAction>(core::LintAction::Deflect));
    CHECK_FALSE(run_speech(**tap, ctx, "Hm. The lamp is lit.").stopped.has_value());
  }
  SUBCASE("a light key left live (O224): counted as the light list's hit, and the reply would regenerate") {
    auto keys = std::make_shared<core::LightKeys>();
    keys->words = {core::light_key("vexillum")->fingerprint};
    ReplyContext lit = ctx;
    lit.light = keys;
    const SpeechPass p = run_speech(**tap, lit, "The vexillum hangs above the door. The lamp is lit.");
    CHECK(p.hit == std::optional<core::HardList>(core::HardList::Light));
    CHECK(p.stopped == std::optional<core::LintAction>(core::LintAction::Regenerate));
    CHECK(p.counts.hard[static_cast<std::size_t>(core::HardList::Light)] == 2);  // and each sentence after it
    CHECK(std::string(hard_name(static_cast<std::size_t>(core::HardList::Light))) == "light");
    CHECK_FALSE(run_speech(**tap, ctx, "The vexillum hangs above the door.").hit.has_value());  // no keys: unchecked
  }
  SUBCASE("a trailer is counted by the flow") {
    const SpeechPass p = run_speech(**tap, ctx, "Hm. The road is quiet.\nACT: trims the wick");
    CHECK(p.counts.trailers == 1);
  }
}

TEST_CASE("light_measure: Jobrunner's results through the light check, numbers and short ids only (K286 i)") {
  auto tap = builtin_speech_tap();
  REQUIRE(tap.has_value());
  core::LightList list;
  core::LightKeys k;
  k.words = {core::light_key("vexillum")->fingerprint};
  list.set("kale", k);
  const std::string short_id = k.words[0].substr(0, core::kLightShortId);
  CHECK(light_measure_persona("positive-kale-v01-t01") == "kale");
  CHECK(light_measure_persona("kale").empty());
  const nlohmann::json asked = nlohmann::json::array(
      {{{"role", "system"}, {"content", "You keep the lamp."}},
       {{"role", "user"}, {"content", "The Tarnished: \"The vexillum?\""}}});
  const nlohmann::json named = nlohmann::json::array(
      {{{"role", "system"}, {"content", "You keep the lamp and the vexillum."}},
       {{"role", "user"}, {"content", "Hm?"}}});
  const auto line = [](const char* id, bool ok, const char* reply, const nlohmann::json& messages) {
    return nlohmann::json{{"id", id},      {"ok", ok},       {"server", "slot1"}, {"model", "folder/a-q4.gguf"},
                          {"reply", reply}, {"messages", messages}}
               .dump() +
           "\n";
  };
  const std::string results =
      line("positive-kale-v01-t01", true, "Recall: nothing above.\nThe vexillum hangs by the door.", asked) +
      line("positive-kale-v01-t02", true, "The vexillum hangs by the door.", named) +
      line("positive-kale-v01-t03", false, "", asked) + "not json\n\n" +
      line("positive-wren-v01-t01", true, "The vexillum.", asked);
  const LightMeasure m = light_measure(list, **tap, results);
  CHECK(m.refused == std::vector<std::size_t>{4});
  const nlohmann::json& s = m.summary;
  CHECK(s["kind"] == "light-measure");
  CHECK(s["lines"] == 5);
  CHECK(s["refused"] == 1);
  REQUIRE(s["models"].size() == 1);
  const nlohmann::json& a = s["models"][0];
  CHECK(a["server"] == "slot1");
  CHECK(a["model"] == "a-q4.gguf");  // the folder never written
  CHECK(a["replies"] == 4);
  CHECK(a["failures"] == 1);
  CHECK(a["with_keys"] == 1);  // the Tarnished's quoted line leaves the key live; the prompt's own naming silences it
  CHECK(a["caught_replies"] == 1);
  CHECK_FALSE(a.contains("caught_sentences"));
  REQUIRE(a["personas"].size() == 2);
  const nlohmann::json& kale = a["personas"][0];
  CHECK(kale["persona"] == "kale");
  CHECK(kale["keys"] == nlohmann::json{{short_id, 1}});
  CHECK(a["personas"][1]["persona"] == "wren");  // no keys: never checked
  CHECK(a["personas"][1]["with_keys"] == 0);
  const std::string text = s.dump();
  CHECK(text.find("vexillum") == std::string::npos);  // never a word, a reply or a prompt
  CHECK(text.find("lamp") == std::string::npos);
  CHECK(text.find("folder") == std::string::npos);
}
