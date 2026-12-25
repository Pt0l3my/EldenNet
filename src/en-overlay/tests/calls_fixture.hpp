#pragma once
// The session's model calls' invented facts, for AI › Payloads and Home, for the fixture states (PAGES §4.6.1, §4.6.2;
// tests/pages/<state>/topics.json): the model calls' record as the DLL keeps it (en-proto's calls.hpp). No game text:
// every speaker is characters_fixture.hpp's, every line shown is ours, written for the tests, and every provider and
// model is the AI fixture's. A row's text is a shown reply's alone, as the record keeps it (PV4).
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/proto/calls.hpp"
#include "en/proto/payloads.hpp"

namespace en::overlay::test {

namespace pr = en::proto;

inline pr::CallRow call(std::uint64_t id, std::uint64_t at_ms, std::string_view slot, pr::CallPurpose purpose,
                        std::string speaker, std::string provider, std::string model) {
  pr::CallRow r;
  r.id = id;
  r.at_ms = at_ms;
  r.slot = std::string(slot);
  r.purpose = purpose;
  r.speaker = std::move(speaker);
  r.provider = std::move(provider);
  r.model = std::move(model);
  r.attempts = 1;
  return r;
}

inline pr::CallRow ended(pr::CallRow r, pr::CallOutcome outcome, std::int64_t first_ms, std::int64_t total_ms,
                         std::int32_t in, std::int32_t out, std::string text = {}) {
  r.outcome = outcome;
  r.first_token_ms = first_ms;
  r.total_ms = total_ms;
  r.tokens_in = in;
  r.tokens_out = out;
  r.text = std::move(text);
  return r;
}

// While starting and at L1 the record with no row yet (the DLL hands it over from the start); at the title the
// self-test's run (its model list and its two
// requests) and AI › Models and servers' Look again; in the world the replies of a conversation before AI was paused,
// shown, by the fallback, not shown, timed out, failed on the provider's side and one still waiting, and a profile
// draft, some of them with a cost reported. Newest first, as the record keeps them.
inline const pr::CallsView* calls_fixture(std::string_view state) {
  static const pr::CallsView title = [] {
    pr::CallsView v;
    v.revision = 5;
    const auto list = [](std::uint64_t id, std::uint64_t at, pr::CallPurpose why, std::string provider,
                         std::int64_t total) {
      return ended(call(id, at, "", why, "", std::move(provider), ""), pr::CallOutcome::Answered, -1, total, -1, -1);
    };
    v.rows = {list(5, 705'000, pr::CallPurpose::ModelList, "lantern-box", 140),
              list(4, 705'000, pr::CallPurpose::ModelList, "openrouter", 610),
              ended(call(3, 690'900, pr::kSelftest, pr::CallPurpose::SelfTest, "", "openrouter", "talker-small"),
                    pr::CallOutcome::Answered, 380, 1'020, 96, 24),
              ended(call(2, 690'300, pr::kSelftest, pr::CallPurpose::SelfTest, "", "openrouter", "talker-small"),
                    pr::CallOutcome::Answered, 420, 590, 88, 18),
              list(1, 690'000, pr::CallPurpose::SelfTest, "openrouter", 300)};
    v.usage.calls = 5;
    v.usage.tokens_in = 184;
    v.usage.tokens_out = 42;
    v.usage.requests_hour = 6;
    v.usage.bound = 600;
    return v;
  }();
  static const pr::CallsView world = [] {
    pr::CallsView v;
    v.revision = 41;
    using O = pr::CallOutcome;
    const auto reply = [](std::uint64_t id, std::uint64_t at, std::string who, std::string model) {
      return call(id, at, pr::kDialogue, pr::CallPurpose::Reply, std::move(who), "openrouter", std::move(model));
    };
    pr::CallRow waiting = reply(19, 3'905'000, "Ysolde", "talker-small");
    pr::CallRow shown = ended(reply(18, 3'655'000, "Old Bram", "talker-small"), O::Shown, 640, 1'720, 812, 46,
                              "Two coins for the crossing, friend, and the river decides how dry you land.");
    shown.cost = 0.00031;
    shown.first_page_ms = 1'180;  // each first page as System › Traces' fixture has it (system_fixture.hpp)
    pr::CallRow fallback = ended(reply(17, 3'642'000, "Old Bram", "talker-large"), O::FallbackModel, 2'950, 4'100, 790,
                                 52, "Ask me again when the lamps are lit. I count better by their light.");
    fallback.first_page_ms = 3'420;
    fallback.attempts = 2;
    fallback.fallback = true;
    fallback.error = pr::ErrorClass::FirstTokenTimeout;
    fallback.cost = 0.00118;
    pr::CallRow withheld = ended(reply(16, 3'610'000, "Ysolde", "talker-small"), O::NotShown, 700, 1'300, 760, 40);
    withheld.first_page_ms = 1'450;
    pr::CallRow slow = ended(reply(15, 3'590'000, "Ysolde", "talker-small"), O::TimedOut, -1, 6'000, -1, -1);
    slow.attempts = 2;
    slow.error = pr::ErrorClass::FirstTokenTimeout;
    pr::CallRow draft = ended(call(14, 3'560'000, pr::kDraft, pr::CallPurpose::ProfileDraft, "", "openrouter",
                                   "talker-small"),
                              O::Answered, 900, 3'400, 420, 180);
    draft.cost = 0.00052;
    pr::CallRow failed = ended(reply(13, 3'500'000, "Old Bram", "talker-small"), O::Failed, -1, 2'200, -1, -1);
    failed.attempts = 3;
    failed.error = pr::ErrorClass::Server;
    failed.http_status = 503;
    pr::CallRow first = ended(reply(12, 3'480'000, "Old Bram", "talker-small"), O::Shown, 610, 1'540, 702, 38,
                              "The river is low today. Mind the third plank; it remembers every boot.");
    first.cost = 0.00028;
    first.first_page_ms = 1'090;
    v.rows = {waiting, shown, fallback, withheld, slow, draft, failed, first};
    v.usage.calls = 31;
    v.usage.tokens_in = 21'480;
    v.usage.tokens_out = 1'322;
    v.usage.failures = 3;
    v.usage.requests_hour = 24;
    v.usage.bound = 600;
    v.usage.cost = 0.0187;
    v.usage.cost_calls = 19;
    return v;
  }();
  static const pr::CallsView none;
  if (state == "title") return &title;
  if (state == "world" || state == "multiplayer") return &world;
  return &none;
}

// AI › Payloads' invented facts (en-proto's payloads.hpp), for the rows above that have one: at the title the
// self-test's two requests; in the world the reply still streaming, the reply shown after a regeneration (its first
// answer the lint caught), the fallback model's (two attempts), and the profile draft. Every prompt and answer is ours,
// written for the tests, in the dialogue prompt's form.
// A request's attempt as the body carried it; a dialogue's stops at the next speaker, a self-test's does not.
inline pr::PayloadAttempt payload_attempt(std::string provider, std::string model, double temperature,
                                          int max_tokens, bool dialogue = true) {
  pr::PayloadAttempt a;
  a.provider = provider;
  a.model = model;
  char t[16];
  std::snprintf(t, sizeof t, "%g", temperature);
  a.params = {{"max_tokens", std::to_string(max_tokens)},
              {"model", std::move(model)},
              {"reasoning", R"({"enabled":false})"},
              {"stop", R"(["\n\n","Tarnished:"])"},
              {"stream", "true"},
              {"stream_options", R"({"include_usage":true})"},
              {"temperature", t}};
  if (!dialogue) a.params.erase(a.params.begin() + 3);
  return a;
}

inline pr::PayloadRequest payload_request(pr::RequestId id, std::vector<pr::PayloadMessage> messages,
                                          std::vector<pr::PayloadAttempt> attempts, std::string content,
                                          std::int32_t in, std::int32_t out, std::int64_t first_ms,
                                          std::int64_t total_ms) {
  pr::PayloadRequest r;
  r.id = id;
  r.sent = true;
  r.messages = std::move(messages);
  r.attempts = std::move(attempts);
  r.content = std::move(content);
  r.ended = total_ms >= 0;
  r.finish = r.ended ? "stop" : "";
  r.tokens_in = in;
  r.tokens_out = out;
  r.first_token_ms = first_ms;
  r.total_ms = total_ms;
  if (r.ended) r.http_status = 200;
  for (pr::PayloadAttempt& a : r.attempts) {
    if (r.ended && a.http_status == 0 && a.error == pr::ErrorClass::None) a.http_status = 200;
  }
  return r;
}

inline pr::PayloadCall payload_call(const pr::CallRow& row, std::uint64_t revision,
                                    std::vector<pr::PayloadRequest> requests) {
  pr::PayloadCall c;
  c.row = row.id;
  c.revision = revision;
  c.at_ms = row.at_ms;
  c.slot = row.slot;
  c.purpose = row.purpose;
  c.speaker = row.speaker;
  c.provider = row.provider;
  c.model = row.model;
  c.outcome = row.outcome;
  c.requests = std::move(requests);
  return c;
}

inline const pr::PayloadsView* payloads_fixture(std::string_view state) {
  // A row of a state's record, by its id (each view below is made once, from its own state's rows).
  const auto row = [](std::string_view of, std::uint64_t id) {
    for (const pr::CallRow& r : calls_fixture(of)->rows) {
      if (r.id == id) return r;
    }
    return pr::CallRow{};
  };
  static const pr::PayloadsView title = [&] {
    pr::PayloadsView v;
    v.revision = 7;
    const std::vector<pr::PayloadMessage> latency = {
        {"system", "You are a voice check. Answer in one short sentence."},
        {"user", "Say that the lamps are lit."}};
    const std::vector<pr::PayloadMessage> json_check = {
        {"system", "Answer with JSON alone, as the schema asks."},
        {"user", "Give the colour of a lamp's flame and how bright it burns, from 1 to 5."}};
    pr::PayloadAttempt schema = payload_attempt("openrouter", "talker-small", 0.2, 120, false);
    schema.params.insert(schema.params.begin() + 3,
                         pr::PayloadParam{"response_format", R"({"json_schema":{"name":"lamp","schema":{)"
                                                             R"("properties":{"bright":{"type":"integer"},)"
                                                             R"("colour":{"type":"string"}},"type":"object"}},)"
                                                             R"("type":"json_schema"})"});
    v.calls = {payload_call(row("title", 3), 5,
                            {payload_request(9002, json_check, {schema}, R"({"colour": "amber", "bright": 3})", 96,
                                             24, 380, 1'020)}),
               payload_call(row("title", 2), 3,
                            {payload_request(9001, latency,
                                             {payload_attempt("openrouter", "talker-small", 0.2, 60, false)},
                                             "The lamps are lit.", 88, 18, 420, 590)})};
    return v;
  }();
  static const pr::PayloadsView world = [&] {
    pr::PayloadsView v;
    v.revision = 52;
    const std::string bram =
        "You are Old Bram, who has kept the same river crossing for thirty years and trusts coins more than "
        "promises.\nSpeak in one or two short sentences, in your own voice. Never describe what you do.";
    const std::string ysolde =
        "You are Ysolde, a lamp-mender who travels from camp to camp and listens more than she talks.\nSpeak in "
        "one or two short sentences, in your own voice. Never describe what you do.";
    const std::vector<pr::PayloadMessage> fare = {{"system", bram},
                                                  {"user", "The Tarnished: \"How much for the crossing?\""}};
    const std::vector<pr::PayloadMessage> count = {{"system", bram},
                                                   {"user", "The Tarnished: \"Can you count the boats for me?\""}};
    pr::PayloadRequest caught = payload_request(
        1018, fare, {payload_attempt("openrouter", "talker-small", 0.8, 180)},
        "Recall: the Tarnished asks the fare, and nothing else is taken for granted.\nTwo coins, friend. *Bram "
        "holds out his hand.*",
        790, 41, 600, 1'380);
    pr::PayloadRequest again = payload_request(
        1019, fare, {payload_attempt("openrouter", "talker-small", 0.8, 180)},
        "Recall: the fare alone.\nTwo coins for the crossing, friend, and the river decides how dry you land.", 812,
        46, 640, 1'720);
    again.tokens_cached = 640;
    pr::PayloadAttempt slow = payload_attempt("openrouter", "talker-small", 0.8, 180);
    slow.error = pr::ErrorClass::FirstTokenTimeout;
    pr::PayloadRequest fallback = payload_request(
        1017, count,
        {slow, payload_attempt("openrouter", "talker-large", 0.8, 180)},
        "Recall: the Tarnished wants the boats counted.\nAsk me again when the lamps are lit. I count better by their "
        "light.",
        790, 52, 2'950, 4'100);
    pr::PayloadRequest streaming =
        payload_request(1020, {{"system", ysolde}, {"user", "The Tarnished: \"Is the old road safe at night?\""}},
                        {payload_attempt("openrouter", "talker-small", 0.8, 180)},
                        "Recall: the Tarnished asks about the", -1, -1, 700, -1);
    pr::PayloadAttempt thinking = payload_attempt("openrouter", "talker-small", 0.7, 400, false);
    thinking.params[2].value = R"({"effort":"low"})";  // the draft thinks first, and says so beside its answer
    pr::PayloadRequest draft = payload_request(
        1014,
        {{"system", "Turn the player's rough notes into a short draft of how a character speaks. Keep to the notes."},
         {"user", "Notes: gruff, counts everything twice, softer with children of the camp, hates the rain."}},
        {thinking},
        "Speaks in short, gruff lines and counts things aloud, twice. Grows gentle when the camp's young ones are "
        "near. Grumbles about the rain whatever the weather.",
        420, 180, 900, 3'400);
    draft.reasoning = "Four notes, so four traits.\nKeep each to a short sentence and add nothing the notes lack.";
    v.calls = {payload_call(row("world", 19), 50, {streaming}), payload_call(row("world", 18), 44, {caught, again}),
               payload_call(row("world", 17), 40, {fallback}), payload_call(row("world", 14), 31, {draft})};
    return v;
  }();
  static const pr::PayloadsView none;
  if (state == "title") return &title;
  if (state == "world" || state == "multiplayer") return &world;
  return &none;
}

}  // namespace en::overlay::test
