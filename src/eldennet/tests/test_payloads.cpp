// AI › Payloads' keeping (payloads.hpp): the requests as sent and the answers as they came, joined to the calls
// record's rows; a regeneration under its reply's row; payloads leaving with their rows, at a forget, and with the
// record's size; the key's mask, a model id shaped like a path, and the Tarnished's name kept; and the bounds. Every
// key, name and text here is invented.
#include <doctest.h>

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/calls.hpp"
#include "en/shell/payloads.hpp"

using namespace en::shell;
namespace proto = en::proto;
namespace core = en::core;
using nlohmann::json;
using proto::CallPurpose;
using proto::ErrorClass;

namespace {

constexpr std::string_view kKey = "lantern-key-of-the-tests";  // invented, and shaped like no real key

// The DLL's scrub, as the tests make it: the configured key's value, kKeyMask in its place.
std::string scrub(std::string_view text) {
  std::string out(text);
  for (std::size_t at = out.find(kKey); at != std::string::npos; at = out.find(kKey, at)) {
    out.replace(at, kKey.size(), proto::kKeyMask);
  }
  return out;
}

Payloads keeper() {
  Payloads p;
  p.set_scrub(scrub);
  return p;
}

proto::AttemptInfo info(std::string provider, std::string model) {
  proto::AttemptInfo a;
  a.provider = std::move(provider);
  a.model = std::move(model);
  return a;
}

// A body as en-llm writes one (its keys sorted): two messages, the second sent as parts, and the parameters.
std::string body(std::string_view model, std::string_view player_line) {
  json b;
  b["model"] = model;
  b["max_tokens"] = 180;
  b["temperature"] = 0.8;
  b["stream"] = true;
  b["stop"] = {"\n\n", "Tarnished:"};
  b["reasoning"] = {{"enabled", false}};
  b["messages"] = json::array(
      {{{"role", "system"}, {"content", "You are an invented lamp-keeper.\nSpeak plainly."}},
       {{"role", "user"},
        {"content",
         {{{"type", "text"}, {"text", "Ondrel says: "}, {"cache_control", {{"type", "ephemeral"}}}},
          {{"type", "text"}, {"text", std::string(player_line)}}}}}});
  return b.dump();
}

proto::LlmEvent ev(proto::EventKind kind, proto::RequestId id, std::string text = {}) {
  proto::LlmEvent e;
  e.kind = kind;
  e.id = id;
  e.text = std::move(text);
  return e;
}

proto::LlmEvent ended(proto::RequestId id, std::string raw, ErrorClass error = ErrorClass::None) {
  proto::ChatResult r;
  r.error = error;
  r.raw_text = std::move(raw);
  r.text = "never this: the text after the speech pipeline";
  r.reasoning = "An invented plan.";
  r.message = "a server's own words, never kept";
  r.finish_reason = "stop";
  r.served_model = "invented-model-2026";
  r.usage.prompt_tokens = 812;
  r.usage.completion_tokens = 9;
  r.usage.cached_tokens = 640;
  r.first_token = std::chrono::milliseconds(400);
  r.total = std::chrono::milliseconds(900);
  proto::AttemptInfo a = info("invented-cloud", "invented-model");
  a.error = error;
  a.http_status = error == ErrorClass::None ? 200 : 503;
  r.attempts = {a};
  proto::LlmEvent e = ev(proto::EventKind::Ended, id);
  e.chat = std::move(r);
  return e;
}

core::CallNote note(proto::RequestId id, proto::ConvId conv, proto::ReplyId reply) {
  return core::CallNote{core::CallNote::What::Sent, id, conv, reply, "dialogue", "Old Lamplighter", {}};
}

// The DLL's order for one event: the record first, then the keeper.
void both(core::CallRecord& calls, Payloads& p, const proto::LlmEvent& e, std::uint64_t at) {
  calls.event(e, at);
  p.event(e);
}

const proto::PayloadCall& only(const Payloads& p) {
  REQUIRE(p.view().calls.size() == 1);
  return p.view().calls.front();
}

std::string param(const proto::PayloadAttempt& a, std::string_view name) {
  for (const proto::PayloadParam& p : a.params) {
    if (p.name == name) return p.value;
  }
  return "(none)";
}

}  // namespace

TEST_CASE("payloads: a reply's request exactly as sent and its answer exactly as it came, under its row") {
  core::CallRecord calls;
  Payloads p = keeper();
  calls.note(note(7, 1, 1), 1000);
  p.sync(calls);
  {  // the row's call is there before anything went out: one blank request, nothing sent yet
    const proto::PayloadCall& c = only(p);
    CHECK(c.row == calls.view().rows.front().id);
    CHECK(c.speaker == "Old Lamplighter");
    REQUIRE(c.requests.size() == 1);
    CHECK_FALSE(c.requests[0].sent);
  }
  const std::uint64_t r0 = p.view().revision;
  p.body(7, 0, info("invented-cloud", "invented-model"), body("invented-model", "Where does the road go?"));
  both(calls, p, ev(proto::EventKind::Delta, 7, "Recall: nothing"), 1300);
  p.sync(calls);
  CHECK(p.view().revision > r0);
  {
    const proto::PayloadRequest& r = only(p).requests[0];
    CHECK(r.sent);
    REQUIRE(r.messages.size() == 2);
    CHECK(r.messages[0].role == "system");
    CHECK(r.messages[0].text == "You are an invented lamp-keeper.\nSpeak plainly.");  // line breaks kept
    CHECK(r.messages[1].role == "user");
    CHECK(r.messages[1].text == "Ondrel says: Where does the road go?");  // parts joined; the name kept
    REQUIRE(r.attempts.size() == 1);
    const proto::PayloadAttempt& a = r.attempts[0];
    CHECK(a.provider == "invented-cloud");
    CHECK(param(a, "model") == "invented-model");
    CHECK(param(a, "max_tokens") == "180");
    CHECK(param(a, "temperature") == "0.8");
    CHECK(param(a, "stop") == R"(["\n\n","Tarnished:"])");  // verbatim, as compact JSON
    CHECK(param(a, "reasoning") == R"({"enabled":false})");
    CHECK(param(a, "stream") == "true");
    CHECK(param(a, "messages") == "(none)");  // the messages are shown as messages
    std::vector<std::string> names;
    for (const proto::PayloadParam& x : a.params) names.push_back(x.name);
    CHECK(names == std::vector<std::string>{"max_tokens", "model", "reasoning", "stop", "stream", "temperature"});
    CHECK_FALSE(r.ended);
    CHECK(r.content == "Recall: nothing");  // what streamed so far
  }
  both(calls, p, ended(7, "<think>a plan</think>Recall: nothing taken for granted.\nThe road goes west."), 1900);
  p.sync(calls);
  const proto::PayloadRequest& r = only(p).requests[0];
  CHECK(r.ended);
  CHECK(r.content == "<think>a plan</think>Recall: nothing taken for granted.\nThe road goes west.");  // whole
  CHECK(r.reasoning == "An invented plan.");
  CHECK(r.finish == "stop");
  CHECK(r.served_model == "invented-model-2026");
  CHECK(r.tokens_in == 812);
  CHECK(r.tokens_out == 9);
  CHECK(r.tokens_cached == 640);
  CHECK(r.first_token_ms == 400);
  CHECK(r.total_ms == 900);
  CHECK(r.http_status == 200);
  CHECK(r.attempts[0].http_status == 200);
  // Never the result's message (a server's words) or its text after the speech pipeline.
  const std::string all = json(only(p).requests[0].content).dump() + json(r.reasoning).dump();
  CHECK(all.find("server") == std::string::npos);
  CHECK(all.find("never this") == std::string::npos);
  CHECK(p.pending() == 0);
}

TEST_CASE("payloads: a regeneration is its reply's second request, under the same row") {
  core::CallRecord calls;
  Payloads p = keeper();
  calls.note(note(7, 1, 1), 1000);
  p.body(7, 0, info("invented-cloud", "invented-model"), body("invented-model", "First."));
  both(calls, p, ended(7, "A line the lint caught."), 1500);
  calls.note(note(8, 1, 1), 1600);  // the regeneration joins its reply's row
  p.body(8, 0, info("invented-cloud", "invented-model"), body("invented-model", "First, again."));
  both(calls, p, ended(8, "A better line."), 2400);
  p.sync(calls);
  REQUIRE(calls.view().rows.size() == 1);
  const proto::PayloadCall& c = only(p);
  REQUIRE(c.requests.size() == 2);
  CHECK(c.requests[0].id == 7);
  CHECK(c.requests[0].content == "A line the lint caught.");
  CHECK(c.requests[1].id == 8);
  CHECK(c.requests[1].content == "A better line.");
  CHECK(c.requests_cut == 0);
  CHECK(proto::request_words(0) == "First request");
  CHECK(proto::request_words(1) == "Regeneration");
  CHECK(proto::request_words(2) == "Request 3");
}

TEST_CASE("payloads: each attempt's parameters, a later attempt's messages the first's, and past the bound counted") {
  core::CallRecord calls;
  Payloads p = keeper();
  calls.note(note(7, 1, 1), 1000);
  p.body(7, 0, info("invented-cloud", "invented-model"), body("invented-model", "Hello."));
  proto::AttemptInfo fallback = info("invented-other", "invented-model-b");
  fallback.stripped = true;
  p.body(7, 1, fallback, body("invented-model-b", "Hello."));
  for (std::size_t i = 2; i < proto::kPayloadAttemptsMax + 2; ++i) {
    p.body(7, i, info("invented-cloud", "invented-model"), body("invented-model", "Hello."));
  }
  p.sync(calls);
  const proto::PayloadRequest& r = only(p).requests[0];
  REQUIRE(r.attempts.size() == proto::kPayloadAttemptsMax);
  CHECK(r.attempts_cut == 2);
  CHECK(r.attempts[1].provider == "invented-other");
  CHECK(param(r.attempts[1], "model") == "invented-model-b");
  CHECK(r.attempts[1].stripped);
  CHECK(r.messages.size() == 2);
}

TEST_CASE("payloads: rows that leave the record take their payloads; the developer's size keeps more") {
  core::CallRecord calls(proto::kCallsKeptDeveloper);
  Payloads p = keeper();
  for (proto::RequestId id = 1; id <= 30; ++id) {
    calls.sent(id, core::CallStart{"draft", CallPurpose::ProfileDraft, ""}, 1000 * id);
    p.body(id, 0, info("invented-cloud", "invented-model"), body("invented-model", "Draft " + std::to_string(id)));
    both(calls, p, ended(id, "Draft answer " + std::to_string(id)), 1000 * id + 500);
  }
  p.sync(calls);
  CHECK(p.view().calls.size() == 30);
  CHECK(p.view().calls.front().requests[0].id == 30);  // newest first, as the rows
  const std::uint64_t before = p.view().revision;
  calls.set_kept(proto::kCallsKept);  // Developer views off: the record keeps 20, and so do the payloads
  p.sync(calls);
  CHECK(p.view().calls.size() == proto::kCallsKept);
  CHECK(p.view().find(calls.view().rows.back().id) != nullptr);
  CHECK(p.view().calls.back().requests[0].id == 11);
  CHECK(p.view().revision > before);
  CHECK(p.pending() == 0);
}

TEST_CASE("payloads: a forget takes them all, and nothing of those rows comes back") {
  core::CallRecord calls;
  Payloads p = keeper();
  calls.note(note(7, 1, 1), 1000);
  p.body(7, 0, info("invented-cloud", "invented-model"), body("invented-model", "Hello."));
  both(calls, p, ev(proto::EventKind::Delta, 7, "Half"), 1200);
  p.sync(calls);
  REQUIRE(p.view().calls.size() == 1);
  p.clear(calls);
  CHECK(p.view().calls.empty());
  both(calls, p, ev(proto::EventKind::Delta, 7, " a line"), 1300);  // the forgotten call still streams
  p.sync(calls);
  CHECK(p.view().calls.empty());
  both(calls, p, ended(7, "Half a line."), 1400);
  p.sync(calls);
  CHECK(p.view().calls.empty());
  CHECK(p.pending() == 0);  // what came for it after the forget is gone at its end
  calls.note(note(9, 1, 2), 2000);  // a later call is kept as ever
  p.body(9, 0, info("invented-cloud", "invented-model"), body("invented-model", "Again."));
  p.sync(calls);
  CHECK(only(p).requests[0].id == 9);
}

TEST_CASE("payloads: the key's value masked wherever it is, a path-shaped model id masked, the name kept") {
  core::CallRecord calls;
  Payloads p = keeper();
  calls.note(note(7, 1, 1), 1000);
  const std::string with_key = "Ondrel pasted " + std::string(kKey) + " here.";
  p.body(7, 0, info("invented-local", "C:\\Users\\someone\\models\\invented.gguf"),
         body("C:\\Users\\someone\\models\\invented.gguf", with_key));
  proto::LlmEvent e = ended(7, "It said " + std::string(kKey) + ".");
  e.chat->served_model = "/home/someone/models/invented.gguf";
  both(calls, p, e, 1500);
  p.sync(calls);
  const proto::PayloadRequest& r = only(p).requests[0];
  CHECK(r.messages[1].text == "Ondrel says: Ondrel pasted [key] here.");  // the Tarnished's name is never masked
  CHECK(r.content == "It said [key].");
  CHECK(r.attempts[0].model == proto::kPathMask);
  CHECK(param(r.attempts[0], "model") == proto::kPathMask);
  CHECK(r.served_model.empty());
  const std::string all = json(r.messages[1].text).dump() + r.content + param(r.attempts[0], "model");
  CHECK(all.find(kKey) == std::string::npos);
  CHECK(all.find("someone") == std::string::npos);
}

TEST_CASE("payloads: a request's messages and its answer cut at 64 KiB at a character's start, the rest counted") {
  core::CallRecord calls;
  Payloads p = keeper();
  calls.note(note(7, 1, 1), 1000);
  const std::string system = "You are an invented lamp-keeper.\nSpeak plainly.";
  const std::string says = "Ondrel says: ";
  std::string long_line(proto::kPayloadMessagesMax, 'x');
  // A two-byte character across the cut: its second byte where the room ends.
  long_line.replace(proto::kPayloadMessagesMax - system.size() - says.size() - 1, 2, "\xC3\xA9");
  p.body(7, 0, info("invented-cloud", "invented-model"), body("invented-model", long_line));
  std::string answer(proto::kPayloadResponseMax + 100, 'y');
  both(calls, p, ended(7, answer), 1500);
  p.sync(calls);
  const proto::PayloadRequest& r = only(p).requests[0];
  std::size_t kept = 0;
  for (const proto::PayloadMessage& m : r.messages) kept += m.text.size();
  CHECK(kept <= proto::kPayloadMessagesMax);
  CHECK(kept + r.messages_cut == system.size() + says.size() + long_line.size());
  CHECK(kept == proto::kPayloadMessagesMax - 1);  // the character left out whole
  CHECK(r.messages.back().text.back() == 'x');    // never half a character
  CHECK(r.content.size() == proto::kPayloadResponseMax);
  CHECK(r.reasoning.empty());  // the content took the whole room
  CHECK(r.response_cut == 100 + std::string("An invented plan.").size());
}

TEST_CASE("payloads: a call's requests past the bound are counted, and events of no request change nothing") {
  core::CallRecord calls;
  Payloads p = keeper();
  calls.note(note(7, 1, 1), 1000);
  calls.note(note(8, 1, 1), 1100);
  calls.note(note(9, 1, 1), 1200);  // a third request under one reply (never so today)
  p.body(9, 0, info("invented-cloud", "invented-model"), body("invented-model", "Third."));
  both(calls, p, ended(9, "Third answer."), 1300);
  p.sync(calls);
  CHECK(only(p).requests.size() == proto::kPayloadRequestsMax);
  CHECK(only(p).requests_cut == 1);
  CHECK(p.pending() == 0);
  const std::uint64_t r = p.view().revision;
  proto::LlmEvent list = ev(proto::EventKind::ModelsEnded, 7);  // a model list's id is its own, not a request's
  p.event(list);
  p.sync(calls);
  CHECK(p.view().revision == r);
}
