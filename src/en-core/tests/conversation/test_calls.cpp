// The model calls' record (calls.hpp; PAGES §4.6.2's AI › Payloads, §4.6.1's Model calls card) and Pause AI (D15;
// core.hpp's CoreInput::Pause): the ring's bounds and order, each purpose and outcome in PAGES' words, a reply's
// regeneration and fallback as one row, the usage, PV4 (no unshown text, prompt, key or address in any row), and the
// pause's L2, its refusal of every request, and the ladder's return. All data is invented.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <vector>

#include "en/core/calls.hpp"
#include "en/core/core.hpp"
#include "en/core/stubs.hpp"
#include "../snapshots.hpp"
#include "../test_files.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

using proto::CallOutcome;
using proto::CallPurpose;
using proto::ErrorClass;

proto::LlmEvent started(proto::RequestId id, std::string provider, std::string model) {
  proto::LlmEvent e;
  e.kind = proto::EventKind::Started;
  e.id = id;
  e.provider = std::move(provider);
  e.model = std::move(model);
  return e;
}

proto::AttemptInfo attempt(std::string provider, std::string model, ErrorClass error = ErrorClass::None,
                           int status = 0) {
  proto::AttemptInfo a;
  a.provider = std::move(provider);
  a.model = std::move(model);
  a.error = error;
  a.http_status = status;
  return a;
}

// A request's end: the answer from `provider`/`model` after the attempts given (one ok attempt when none is).
proto::LlmEvent ended(proto::RequestId id, ErrorClass error = ErrorClass::None,
                      std::vector<proto::AttemptInfo> tries = {}, int in = -1, int out = -1, double cost = -1) {
  proto::ChatResult r;
  r.error = error;
  r.provider = tries.empty() ? "invented-cloud" : tries.back().provider;
  r.model = tries.empty() ? "invented-model-a" : tries.back().model;
  r.attempts = tries.empty() ? std::vector<proto::AttemptInfo>{attempt(r.provider, r.model, error)} : std::move(tries);
  r.usage.prompt_tokens = in;
  r.usage.completion_tokens = out;
  r.usage.cost = cost;
  r.first_token = std::chrono::milliseconds(error == ErrorClass::None ? 400 : -1);
  r.total = std::chrono::milliseconds(900);
  r.text = "An answer nobody saw.";
  r.message = "the server said: key sk-invented-0000 for the base invented-host-base";
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = id;
  e.chat = std::move(r);
  return e;
}

proto::LlmEvent listed(std::uint64_t id, std::string provider, ErrorClass error = ErrorClass::None, int status = 200) {
  proto::LlmEvent e;
  e.kind = proto::EventKind::ModelsEnded;
  e.id = id;
  e.provider = std::move(provider);
  e.models.error = error;
  e.models.status = status;
  e.models.models = {"invented-model-a", "C:\\Users\\someone\\models\\invented.gguf"};
  e.models.time = std::chrono::milliseconds(120);
  return e;
}

CallNote sent_note(proto::RequestId id, proto::ConvId conv, proto::ReplyId reply) {
  return CallNote{CallNote::What::Sent, id, conv, reply, "dialogue", "Lantern-Keeper", {}};
}

const proto::CallRow& only(const CallRecord& calls) {
  REQUIRE(calls.view().rows.size() == 1);
  return calls.view().rows.front();
}

// Every text a row holds, for PV4's checks.
std::string texts_of(const proto::CallsView& v) {
  std::string all;
  for (const proto::CallRow& r : v.rows) {
    all += r.slot + "|" + r.speaker + "|" + r.provider + "|" + r.model + "|" + r.text + "\n";
  }
  return all;
}

}  // namespace

TEST_CASE("the record keeps the newest 20, 200 in developer mode, newest first, and counts every call") {
  CallRecord calls;
  for (proto::RequestId id = 1; id <= 25; ++id) {
    calls.sent(id, CallStart{"draft", CallPurpose::ProfileDraft, ""}, 1000 * id);
  }
  const proto::CallsView& v = calls.view();
  CHECK(v.kept == proto::kCallsKept);
  REQUIRE(v.rows.size() == 20);
  CHECK(v.rows.front().at_ms == 25'000);
  CHECK(v.rows.back().at_ms == 6'000);
  for (std::size_t i = 1; i < v.rows.size(); ++i) {
    CHECK(v.rows[i - 1].at_ms > v.rows[i].at_ms);
    CHECK(v.rows[i - 1].id > v.rows[i].id);
  }
  CHECK(v.usage.calls == 25);
  calls.set_kept(proto::kCallsKeptDeveloper);
  CHECK(calls.view().kept == 200);
  CHECK(calls.view().rows.size() == 25);  // the record held them: none was lost to the smaller view
  for (proto::RequestId id = 26; id <= 300; ++id) {
    calls.sent(id, CallStart{"draft", CallPurpose::ProfileDraft, ""}, 1000 * id);
  }
  CHECK(calls.view().rows.size() == 200);
  CHECK(calls.view().rows.front().at_ms == 300'000);
  CHECK(calls.view().usage.calls == 300);
  calls.set_kept(proto::kCallsKept);
  CHECK(calls.view().rows.size() == 20);
  CHECK(calls.view().rows.back().at_ms == 281'000);
  // A row made at its end (a self-test's, its request never seen sent) goes where it was sent, among the others.
  const CallStart test{"selftest", CallPurpose::SelfTest, ""};
  calls.event(ended(9001), 295'500, &test);  // sent 900 ms before
  const auto& rows = calls.view().rows;
  REQUIRE(rows.size() == 20);
  CHECK(rows[5].at_ms == 295'000);
  CHECK(rows[6].purpose == CallPurpose::SelfTest);
  CHECK(rows[6].at_ms == 294'600);
  CHECK(rows[7].at_ms == 294'000);
}

TEST_CASE("each purpose and outcome has PAGES' words, and each its own name") {
  std::set<std::string> words;
  std::set<std::string> names;
  for (std::size_t i = 0; i < proto::kCallPurposes; ++i) {
    words.insert(proto::words(static_cast<CallPurpose>(i)));
    names.insert(proto::to_string(static_cast<CallPurpose>(i)));
  }
  CHECK(words == std::set<std::string>{"reply", "unasked line", "call-out reply", "prepared-line batch",
                                       "memory work", "self-test", "model list", "profile draft", "decision"});
  CHECK(names.size() == proto::kCallPurposes);
  words.clear();
  names.clear();
  for (std::size_t i = 0; i < proto::kCallOutcomes; ++i) {
    words.insert(proto::words(static_cast<CallOutcome>(i)));
    names.insert(proto::to_string(static_cast<CallOutcome>(i)));
  }
  CHECK(words == std::set<std::string>{"waiting", "shown", "not shown", "fallback model", "timed out", "refused",
                                       "failed", "pool filled", "answered"});
  CHECK(names.size() == proto::kCallOutcomes);
  // Every error class but None in words of a sentence; a server that answered is told from one that was not reached.
  for (int e = 1; e <= static_cast<int>(ErrorClass::Dropped); ++e) {
    const std::string w = proto::error_words(static_cast<ErrorClass>(e), 0);
    CHECK(w.size() > 10);
    CHECK(w.back() == '.');
  }
  CHECK(std::string(proto::error_words(ErrorClass::None, 0)).empty());
  CHECK(std::string(proto::error_words(ErrorClass::Server, 0)) != proto::error_words(ErrorClass::Server, 503));
}

TEST_CASE("a reply: waiting, then shown with its displayed text alone, once a page reached the screen") {
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 5000);
  CHECK(only(calls).outcome == CallOutcome::Waiting);
  CHECK(only(calls).speaker == "Lantern-Keeper");
  CHECK(only(calls).slot == "dialogue");
  CHECK(only(calls).purpose == CallPurpose::Reply);
  CHECK(only(calls).total_ms == -1);
  calls.event(started(7, "invented-cloud", "invented-model-a"), 5050);
  CHECK(only(calls).provider == "invented-cloud");
  calls.shown(1, 1, "The lamp burns low.", 5600);  // the first page shows while the answer streams
  CHECK(only(calls).outcome == CallOutcome::Shown);
  calls.event(ended(7, ErrorClass::None, {}, 812, 9, 0.0004), 5950);
  calls.shown(1, 1, "It still burns.", 6100);
  const proto::CallRow& r = only(calls);
  CHECK(r.outcome == CallOutcome::Shown);
  CHECK(r.text == "The lamp burns low. It still burns.");
  CHECK(r.first_token_ms == 450);  // the client began 50 ms after it was sent (its end less its 900), and 400 after
  CHECK(r.total_ms == 950);
  CHECK(r.tokens_in == 812);
  CHECK(r.tokens_out == 9);
  CHECK(r.tokens() == 821);
  CHECK(r.attempts == 1);
  CHECK(r.model == "invented-model-a");
  CHECK(r.error == ErrorClass::None);
  const proto::CallUsage& u = calls.view().usage;
  CHECK(u.calls == 1);
  CHECK(u.tokens_in == 812);
  CHECK(u.tokens_out == 9);
  CHECK(u.failures == 0);
  CHECK(u.cost_calls == 1);
  CHECK(u.cost == doctest::Approx(0.0004));
}

TEST_CASE("a reply answered and never shown reads not shown, and turns shown when a page comes after its end") {
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 0);
  calls.event(ended(7), 900);
  CHECK(only(calls).outcome == CallOutcome::NotShown);
  CHECK(only(calls).text.empty());
  calls.shown(1, 1, "Late, but shown.", 1500);  // pacing: the page shows after the stream ended
  CHECK(only(calls).outcome == CallOutcome::Shown);
  // Stopped before anything showed (its conversation closed): not shown, the class kept for the drawer.
  calls.note(sent_note(8, 1, 2), 2000);
  calls.event(ended(8, ErrorClass::Cancelled), 2100);
  CHECK(calls.view().rows.front().outcome == CallOutcome::NotShown);
  CHECK(calls.view().rows.front().error == ErrorClass::Cancelled);
  CHECK(calls.view().usage.failures == 0);
}

TEST_CASE("each failure in PAGES' words, counted while it stands") {
  CallRecord calls;
  const auto end_as = [&](proto::RequestId id, ErrorClass e, int status = 0) {
    calls.note(sent_note(id, 1, id), id * 1000);
    calls.event(ended(id, e, {attempt("invented-cloud", "invented-model-a", e, status)}), id * 1000 + 900);
    return calls.view().rows.front();
  };
  CHECK(end_as(1, ErrorClass::FirstTokenTimeout).outcome == CallOutcome::TimedOut);
  CHECK(end_as(2, ErrorClass::TotalTimeout).outcome == CallOutcome::TimedOut);
  CHECK(end_as(3, ErrorClass::Refused).outcome == CallOutcome::Refused);
  const proto::CallRow auth = end_as(4, ErrorClass::Auth, 401);
  CHECK(auth.outcome == CallOutcome::Failed);
  CHECK(auth.http_status == 401);
  CHECK(std::string(proto::error_words(auth.error, auth.http_status)) == "Refused the key, or was sent none.");
  CHECK(end_as(5, ErrorClass::Server, 503).outcome == CallOutcome::Failed);
  CHECK(end_as(6, ErrorClass::GateClosed).outcome == CallOutcome::Failed);
  CHECK(end_as(7, ErrorClass::Preempted).outcome == CallOutcome::NotShown);
  CHECK(calls.view().usage.failures == 6);
  // A reply that broke after its text came keeps what came: shown once its page is, and no longer a failure.
  CHECK(end_as(8, ErrorClass::TotalTimeout).outcome == CallOutcome::TimedOut);
  CHECK(calls.view().usage.failures == 7);
  calls.shown(1, 8, "Half a thought.", 9000);
  CHECK(calls.view().rows.front().outcome == CallOutcome::Shown);
  CHECK(calls.view().rows.front().error == ErrorClass::TotalTimeout);
  CHECK(calls.view().usage.failures == 6);
  // A request the model client did not take.
  calls.note(sent_note(9, 1, 9), 9000);
  calls.not_sent(9, ErrorClass::NoHealthyProvider, 9001);
  CHECK(calls.view().rows.front().outcome == CallOutcome::Failed);
  CHECK(calls.view().rows.front().attempts == 0);
  CHECK(std::string(proto::error_words(ErrorClass::NoHealthyProvider, 0)).rfind("Not sent:", 0) == 0);
  CHECK(calls.view().usage.failures == 7);
  CHECK(calls.view().usage.calls == 9);
}

TEST_CASE("a fallback model's answer, shown: fallback model, with why the first did not answer") {
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 0);
  calls.event(ended(7, ErrorClass::None,
                    {attempt("invented-cloud", "invented-model-a", ErrorClass::FirstTokenTimeout),
                     attempt("invented-cloud", "invented-model-b")}),
              3000);
  CHECK(only(calls).outcome == CallOutcome::NotShown);  // until a page shows
  calls.shown(1, 1, "From the second model.", 3100);
  const proto::CallRow& r = only(calls);
  CHECK(r.outcome == CallOutcome::FallbackModel);
  CHECK(r.fallback);
  CHECK(r.model == "invented-model-b");
  CHECK(r.attempts == 2);
  CHECK(r.error == ErrorClass::FirstTokenTimeout);
  CHECK(calls.view().usage.failures == 0);
}

TEST_CASE("a regeneration joins its reply's row: the attempts and tokens summed, the second answer counting") {
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 1000);
  calls.note(sent_note(8, 1, 1), 1400);                              // the lint's regeneration, same reply
  calls.event(ended(7, ErrorClass::Cancelled, {}, 300, 12), 1450);    // the first, cancelled for it
  CHECK(only(calls).outcome == CallOutcome::Waiting);
  calls.event(ended(8, ErrorClass::None, {}, 340, 20), 2400);
  calls.shown(1, 1, "A better answer.", 2500);
  const proto::CallRow& r = only(calls);
  CHECK(r.outcome == CallOutcome::Shown);
  CHECK(r.attempts == 2);
  CHECK(r.tokens_in == 640);
  CHECK(r.tokens_out == 32);
  CHECK(r.total_ms == 1400);
  CHECK(r.first_token_ms == 900);  // the second request's: sent at 1500 (its end less its 900), its first after 400
  CHECK(calls.view().usage.calls == 1);
  CHECK(calls.view().usage.tokens_in == 640);
}

TEST_CASE("an answer a check withheld reads not shown, and the persona's own line in its place is no text of it") {
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 0);
  calls.note(CallNote{CallNote::What::Withheld, 7, 1, 1, {}, {}, {}}, 300);  // the lint's deflection
  calls.event(ended(7, ErrorClass::Cancelled), 320);
  calls.shown(1, 1, "The persona's own deflection.", 400);
  CHECK(only(calls).outcome == CallOutcome::NotShown);
  CHECK(only(calls).text.empty());
}

TEST_CASE("a reply's Recall line is never kept in its row; requests() joins a row to its requests in order") {
  // O181, O183: the conversation's note of the line the sanitizer dropped (an invented one) leaves the row as it was;
  // AI › Payloads shows it in the whole answer, joined to the row by its requests.
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 1000);
  const proto::CallRow before = only(calls);
  calls.note(CallNote{CallNote::What::RecallLine, 7, 1, 1, {}, {}, "an invented first check"}, 1100);
  CHECK(only(calls) == before);
  calls.note(sent_note(8, 1, 1), 1400);  // the regeneration joins its reply's row
  calls.event(ended(8, ErrorClass::None, {}, 340, 20), 2400);
  calls.shown(1, 1, "A better answer.", 2500);
  const proto::CallRow& r = only(calls);
  CHECK(r.text == "A better answer.");  // the displayed text is the pages' alone
  CHECK(r.outcome == CallOutcome::Shown);
  CHECK(calls.requests(r.id) == std::vector<proto::RequestId>{7, 8});
  CHECK(calls.requests(r.id + 1).empty());  // a row the record does not hold
}

TEST_CASE("an NPC's own lines: one row each, an own-initiative line's, never joined to another") {
  // The core's note of an own line carries no conversation (conv 0, reply 0): each is a call of its own.
  CallRecord calls;
  calls.note(CallNote{CallNote::What::Sent, 21, 0, 0, "bark_live", "Old Lamplighter", {}}, 1000);
  calls.note(CallNote{CallNote::What::Sent, 22, 0, 0, "bark_live", "Old Lamplighter", {}}, 9000);
  REQUIRE(calls.view().rows.size() == 2);
  for (const proto::CallRow& r : calls.view().rows) {
    CHECK(r.purpose == CallPurpose::OwnInitiative);
    CHECK(r.speaker == "Old Lamplighter");
    CHECK(calls.requests(r.id).size() == 1);
  }
  CHECK(calls.requests(calls.view().rows[0].id) == std::vector<proto::RequestId>{22});  // newest first
  CHECK(calls.view().usage.own_initiative_hour == 2);
}

TEST_CASE("a decision call: a row of its own from the core's note, ended by its pick; one not noted is no row") {
  // ARCH §11.8: the addressee decision (NPC §9.2) is a call like any other on AI › Payloads, as "decision".
  CallRecord calls;
  const auto pick = [](proto::RequestId id, proto::DecidedBy by, ErrorClass error, std::string provider) {
    proto::DecisionPick p;
    p.key = "B";
    p.by = by;
    p.error = error;
    p.latency = std::chrono::milliseconds(700);
    p.provider = provider;
    p.model = provider.empty() ? "" : "invented-model-a";
    p.task = "addressee";
    p.option_keys = {"A", "B"};
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = id;
    e.pick = std::move(p);
    return e;
  };
  Outputs out;
  out.calls.push_back(CallNote{CallNote::What::Decision, 21, 3, 0, "decisions", {}, {}});
  out.calls.push_back(CallNote{CallNote::What::Decision, 22, 3, 0, "decisions", {}, {}});
  record_step(calls, out, 1000);
  calls.event(started(21, "invented-cloud", "invented-model-a"), 1050);
  calls.event(pick(21, proto::DecidedBy::Model, ErrorClass::None, "invented-cloud"), 1600);
  calls.event(pick(22, proto::DecidedBy::Rules, ErrorClass::Cancelled, ""), 4000);  // late: the conversation stopped it
  calls.event(pick(23, proto::DecidedBy::Model, ErrorClass::None, "invented-cloud"), 4100);  // never noted
  const auto& rows = calls.view().rows;
  REQUIRE(rows.size() == 2);
  const proto::CallRow& late = rows[0];  // newest first: sent at the same time, the later row's id is higher
  const proto::CallRow& answered = rows[1];
  CHECK(late.id > answered.id);
  CHECK(answered.purpose == CallPurpose::Decision);
  CHECK(answered.slot == "decisions");
  CHECK(answered.speaker.empty());
  CHECK(answered.provider == "invented-cloud");
  CHECK(answered.model == "invented-model-a");
  CHECK(answered.outcome == CallOutcome::Answered);
  CHECK(answered.attempts == 1);
  CHECK(answered.total_ms == 700);  // the pick's latency, which the 600 ms since its note does not reach
  CHECK(answered.first_token_ms == -1);
  CHECK(answered.text.empty());
  CHECK(late.purpose == CallPurpose::Decision);
  CHECK(late.outcome == CallOutcome::NotShown);
  CHECK(late.error == ErrorClass::Cancelled);
  CHECK(late.attempts == 0);  // no Started came: it never left
  CHECK(late.total_ms == 3000);
  CHECK(calls.view().usage.failures == 0);
}

TEST_CASE("a prepared-line batch: a row of its own, pool filled when its lines went in, not shown when refused") {
  // NPC §9.5 (pools part d): the job's call on AI › Payloads, the card's label as its speaker, no text.
  CallRecord calls;
  Outputs out;
  out.calls.push_back(CallNote{CallNote::What::Batch, 31, 0, 0, "bark_pool", "Ragged watchman", {}});
  out.calls.push_back(CallNote{CallNote::What::Batch, 32, 0, 0, "bark_pool", "Ragged watchman", {}});
  out.calls.push_back(CallNote{CallNote::What::Batch, 33, 0, 0, "bark_pool", "Ragged watchman", {}});
  record_step(calls, out, 1000);
  for (const proto::CallRow& row : calls.view().rows) CHECK(row.outcome == CallOutcome::Waiting);
  calls.event(ended(31), 2000);
  calls.event(ended(32), 2100);
  calls.event(ended(33, ErrorClass::TotalTimeout), 2200);
  CHECK(calls.view().rows[2].outcome == CallOutcome::Answered);  // until the core judged its lines
  out = Outputs{};
  out.calls.push_back(CallNote{CallNote::What::Filled, 31, 0, 0, {}, {}, {}});
  out.calls.push_back(CallNote{CallNote::What::Withheld, 32, 0, 0, {}, {}, {}});
  out.calls.push_back(CallNote{CallNote::What::Filled, 99, 0, 0, {}, {}, {}});  // no row: nothing
  record_step(calls, out, 2300);
  const auto& rows = calls.view().rows;
  REQUIRE(rows.size() == 3);
  const proto::CallRow& filled = rows[2];
  CHECK(filled.purpose == CallPurpose::PreparedBatch);
  CHECK(filled.slot == "bark_pool");
  CHECK(filled.speaker == "Ragged watchman");
  CHECK(filled.outcome == CallOutcome::PoolFilled);
  CHECK(filled.text.empty());
  CHECK(filled.provider == "invented-cloud");
  CHECK(rows[1].outcome == CallOutcome::NotShown);
  CHECK(rows[0].outcome == CallOutcome::TimedOut);
  CHECK(calls.view().usage.failures == 1);
  CHECK(calls.traces().summary.calls == 0);  // a batch is no line: not traced
  CHECK(calls.traces().rows.empty());
}

TEST_CASE("a call-out's reply: a row that shows its line, or keeps what came of the answer a written line stood in for") {
  // NPC §9.7: the call is noted as it is made, and its line as it shows; a written line in its place has no text here.
  CallRecord calls;
  Outputs out;
  for (const std::uint64_t id : {41, 42, 43}) {
    out.calls.push_back(CallNote{CallNote::What::CallOut, id, 0, 0, "bark_live", "Castle soldier", {}});
  }
  record_step(calls, out, 1000);
  for (const proto::CallRow& row : calls.view().rows) {
    CHECK(row.purpose == CallPurpose::CallOut);
    CHECK(row.speaker == "Castle soldier");
    CHECK(row.outcome == CallOutcome::Waiting);
  }
  calls.event(ended(41), 1600);
  calls.event(ended(42), 1700);
  calls.event(ended(43, ErrorClass::TotalTimeout), 4000);
  out = Outputs{};
  out.calls.push_back(CallNote{CallNote::What::Withheld, 42, 0, 0, {}, {}, {}});  // it broke a rule
  out.calls.push_back(CallNote{CallNote::What::Shown, 41, 0, 0, {}, {}, "None that you may pass."});
  out.calls.push_back(CallNote{CallNote::What::Shown, 42, 0, 0, {}, {}, {}});
  out.calls.push_back(CallNote{CallNote::What::Shown, 43, 0, 0, {}, {}, {}});
  out.calls.push_back(CallNote{CallNote::What::Shown, 99, 0, 0, {}, {}, "Nobody's."});  // no row: nothing
  record_step(calls, out, 4100);
  const auto& rows = calls.view().rows;
  REQUIRE(rows.size() == 3);
  CHECK(rows[2].outcome == CallOutcome::Shown);
  CHECK(rows[2].text == "None that you may pass.");
  CHECK(rows[1].outcome == CallOutcome::NotShown);
  CHECK(rows[1].text.empty());
  CHECK(rows[0].outcome == CallOutcome::TimedOut);
  CHECK(rows[0].text.empty());
}

TEST_CASE("the light check's catches: counted by what came of each on the call's row, short ids only (K286 h)") {
  // O224: a reply's catch by its conversation and reply, any other call's by its request; at most three ids, sorted,
  // none twice; a note with no row, or naming no end, still counts nothing wrongly.
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 1000);
  calls.note(CallNote{CallNote::What::Light, 7, 1, 1, "again", {}, "b22222"}, 1100);
  calls.note(CallNote{CallNote::What::Light, 8, 1, 1, "aside", {}, "a11111 b22222"}, 1200);  // its regeneration's
  CHECK(only(calls).light == std::array<std::uint32_t, proto::kLightEnds>{1, 1, 0, 0});
  CHECK(only(calls).light_ids == std::vector<std::string>{"a11111", "b22222"});
  calls.note(CallNote{CallNote::What::Light, 7, 1, 1, "cut", {}, "c33333 d44444"}, 1300);
  CHECK(only(calls).light_ids == std::vector<std::string>{"a11111", "b22222", "c33333"});  // three at most, the first
  CHECK(only(calls).light[static_cast<std::size_t>(proto::LightEnd::Cut)] == 1);
  CHECK(only(calls).text.empty());  // never shown text
  Outputs out;
  out.calls.push_back(CallNote{CallNote::What::Batch, 31, 0, 0, "bark_pool", "Ragged watchman", {}});
  out.calls.push_back(CallNote{CallNote::What::Light, 31, 0, 0, "dropped", {}, "e55555"});
  out.calls.push_back(CallNote{CallNote::What::Light, 31, 0, 0, "dropped", {}, "e55555"});
  out.calls.push_back(CallNote{CallNote::What::Light, 99, 0, 0, "dropped", {}, "f66666"});  // no row: nothing
  record_step(calls, out, 1400);
  const auto& rows = calls.view().rows;
  REQUIRE(rows.size() == 2);
  CHECK(rows[0].purpose == CallPurpose::PreparedBatch);
  CHECK(rows[0].light[static_cast<std::size_t>(proto::LightEnd::Dropped)] == 2);
  CHECK(rows[0].light_ids == std::vector<std::string>{"e55555"});
  CHECK(proto::light_end_of("again") == proto::LightEnd::Again);
  CHECK_FALSE(proto::light_end_of("lost").has_value());
  CHECK(std::string(proto::words(proto::LightEnd::Aside)) == "turned aside");
}

TEST_CASE("the names read for what was typed: on the reply's row, each once, four at most (Lore's B87)") {
  CallRecord calls;
  const auto read = [](proto::RequestId request, std::string typed, std::string name) {
    return CallNote{CallNote::What::NameRead, request, 1, 1, {}, {}, std::move(typed), std::move(name)};
  };
  calls.note(read(7, "malania", "malenia"), 900);  // no row yet: nothing
  calls.note(sent_note(7, 1, 1), 1000);
  CHECK(only(calls).names_read.empty());
  calls.note(read(7, "malania", "malenia"), 1000);
  calls.note(read(8, "malania", "malenia"), 1200);  // its regeneration's
  calls.note(read(7, "radan", "radahn"), 1200);
  CHECK(only(calls).names_read == std::vector<proto::NameRead>{{"malania", "malenia"}, {"radan", "radahn"}});
  for (const char* typed : {"godrik", "rany", "blaid"}) calls.note(read(7, typed, "x"), 1300);
  CHECK(only(calls).names_read.size() == proto::kCallNamesRead);
  CHECK(only(calls).words_read.empty());
  calls.note(CallNote{CallNote::What::WordRead, 7, 1, 1, {}, {}, "mercahnt", "merchant"}, 1300);  // a slip's (B200)
  CHECK(only(calls).words_read == std::vector<proto::NameRead>{{"mercahnt", "merchant"}});
  CHECK(only(calls).names_read.size() == proto::kCallNamesRead);
  CHECK(only(calls).text.empty());  // never shown text
  CallRecord other;
  other.note(sent_note(7, 1, 1), 1000);
  other.note(read(7, std::string(80, 'a'), "malenia"), 1000);
  CHECK(only(other).names_read[0].typed == std::string(proto::kCallNameMaxBytes, 'a'));
}

TEST_CASE("the self-test, the model lists and a profile draft: answered, each by its purpose") {
  CallRecord calls;
  const CallStart latency{"selftest", CallPurpose::SelfTest, ""};
  const CallStart list_of_test{"", CallPurpose::SelfTest, ""};
  const CallStart list{"", CallPurpose::ModelList, ""};
  calls.event(listed(1, "invented-cloud"), 1120, &list_of_test);
  calls.event(started(11, "invented-cloud", "invented-model-a"), 1200, &latency);
  calls.event(ended(11), 2100, &latency);
  calls.event(listed(2, "invented-local", ErrorClass::GateClosed, 0), 3000, &list);
  calls.event(listed(3, "invented-cloud", ErrorClass::Auth, 401), 4000, &list);
  calls.sent(1ull << 44, CallStart{"draft", CallPurpose::ProfileDraft, ""}, 5000);
  calls.event(ended(1ull << 44), 6000);
  const auto& rows = calls.view().rows;
  REQUIRE(rows.size() == 5);
  CHECK(rows[0].purpose == CallPurpose::ProfileDraft);
  CHECK(rows[0].outcome == CallOutcome::Answered);
  CHECK(rows[0].text.empty());
  CHECK(rows[1].purpose == CallPurpose::ModelList);
  CHECK(rows[1].outcome == CallOutcome::Failed);
  CHECK(rows[1].http_status == 401);
  CHECK(rows[1].attempts == 1);
  CHECK(rows[2].outcome == CallOutcome::Failed);
  CHECK(rows[2].error == ErrorClass::GateClosed);
  CHECK(rows[2].attempts == 0);  // never left
  CHECK(rows[3].purpose == CallPurpose::SelfTest);
  CHECK(rows[3].slot == "selftest");
  CHECK(rows[3].at_ms == 1200);
  CHECK(rows[3].outcome == CallOutcome::Answered);
  CHECK(rows[4].purpose == CallPurpose::SelfTest);
  CHECK(rows[4].slot.empty());
  CHECK(rows[4].at_ms == 1000);
  CHECK(rows[4].total_ms == 120);
  CHECK(rows[4].model.empty());
  CHECK(calls.view().usage.calls == 5);
  CHECK(calls.view().usage.failures == 2);
  // An event of a call the record was not told of, with nothing to say what it is: left alone.
  calls.event(ended(99), 7000);
  calls.event(listed(4, "invented-cloud"), 7000);
  CHECK(calls.view().rows.size() == 5);
}

TEST_CASE("PV4 and PV5: no unshown answer, prompt, key, address or path in any row") {
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 0);
  calls.event(ended(7, ErrorClass::Server, {attempt("invented-cloud", "invented-model-a", ErrorClass::Server, 502)}),
              900);
  calls.note(sent_note(8, 1, 2), 1000);
  calls.event(started(8, "invented-local", "/home/someone/models/invented.gguf"), 1010);
  CHECK(calls.view().rows.front().model.empty());
  calls.event(ended(8, ErrorClass::None, {attempt("invented-local", "C:\\Users\\someone\\invented.gguf")}), 1900);
  const std::string all = texts_of(calls.view());
  for (const char* never : {"nobody saw", "sk-invented", "invented-host", "http", "Users", "home", "gguf"}) {
    CHECK_MESSAGE(all.find(never) == std::string::npos, never);
  }
  CHECK(proto::shown_model("invented-model-a"));
  CHECK(proto::shown_model("org/invented-model:free"));
  for (const char* path : {"/models/x.gguf", "~/x.gguf", "C:\\x.gguf", "c:x", "a/home/b", "x\\y", ""}) {
    CHECK_FALSE_MESSAGE(proto::shown_model(path), path);
  }
}

TEST_CASE("a page's text is cut within its bound, at a character's start") {
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 0);
  calls.shown(1, 1, std::string(1500, 'a'), 100);
  // The second page, after its space, has 547 bytes' room: its two-byte character at bytes 546 and 547 does not fit.
  calls.shown(1, 1, std::string(546, 'b') + "\xC3\xA9" + "cc", 200);
  const std::string& text = only(calls).text;
  CHECK(text.size() == proto::kCallTextMaxBytes - 1);
  CHECK(text.back() == 'b');
  calls.shown(1, 1, "More.", 300);  // full: nothing more is added
  CHECK(only(calls).text.size() == proto::kCallTextMaxBytes - 1);
}

TEST_CASE("the usage: tokens and costs where reported, own-initiative calls in the last hour, the bound") {
  CallRecord calls;
  calls.sent(1, CallStart{"bark_live", CallPurpose::OwnInitiative, "Soldier"}, 10'000);
  calls.sent(2, CallStart{"bark_live", CallPurpose::OwnInitiative, "Soldier"}, 2'000'000);
  calls.sent(3, CallStart{"draft", CallPurpose::ProfileDraft, ""}, 2'100'000);
  calls.event(ended(1, ErrorClass::None, {}, 100, -1), 11'000);
  calls.event(ended(2, ErrorClass::None, {}, -1, -1, 0.002), 2'001'000);
  calls.event(ended(3, ErrorClass::None, {}, 50, 25, 0.001), 2'101'000);
  calls.hour(37, 600, 2'200'000);
  proto::CallUsage u = calls.view().usage;
  CHECK(u.calls == 3);
  CHECK(u.tokens_in == 150);
  CHECK(u.tokens_out == 25);
  CHECK(u.cost_calls == 2);
  CHECK(u.cost == doctest::Approx(0.003));
  CHECK(u.own_initiative_hour == 2);
  CHECK(u.requests_hour == 37);
  CHECK(u.bound == 600);
  CHECK(calls.view().rows.back().tokens() == 100);
  CHECK(calls.view().rows[1].tokens() == -1);  // none reported
  const std::uint64_t rev = calls.view().revision;
  calls.hour(37, 600, 2'200'500);
  CHECK(calls.view().revision == rev);  // nothing changed
  calls.hour(37, 600, 3'610'001);       // an hour after the first: it no longer counts
  CHECK(calls.view().usage.own_initiative_hour == 1);
  calls.hour(5, 600, 5'600'001);
  CHECK(calls.view().usage.own_initiative_hour == 0);
  CHECK(calls.view().usage.calls == 3);  // the session's, whatever the hour
}

TEST_CASE("a request refused before it left (Pause AI) is no call: its row and what it added go") {
  CallRecord calls;
  calls.sent(1, CallStart{"bark_live", CallPurpose::OwnInitiative, "Soldier"}, 1000);
  calls.withdraw(1);
  CHECK(calls.view().rows.empty());
  CHECK(calls.view().usage.calls == 0);
  CHECK(calls.view().usage.own_initiative_hour == 0);
  // A regeneration's: the reply's row stays, its earlier request stopped for it.
  calls.note(sent_note(7, 1, 1), 2000);
  calls.note(sent_note(8, 1, 1), 2400);
  calls.withdraw(8);
  CHECK(only(calls).outcome == CallOutcome::NotShown);
  CHECK(calls.view().usage.calls == 1);
}

// ---- System › Traces (en-proto's traces.hpp): the lines among the rows, their times and verdicts, the session's ----

namespace {

const proto::TraceRow& only_trace(const CallRecord& calls) {
  REQUIRE(calls.traces().rows.size() == 1);
  return calls.traces().rows.front();
}

// A reply's request ended at `end_ms`: the client began it `wait_ms` after it was sent and sent its first attempt
// `sent_ms` after that; its first text came 400 ms after its start, its end 900 ms after it.
proto::LlmEvent ended_after(proto::RequestId id, std::int64_t sent_ms, ErrorClass error = ErrorClass::None) {
  proto::LlmEvent e = ended(id, error);
  e.chat->attempts.front().sent_at = std::chrono::milliseconds(sent_ms);
  return e;
}

}  // namespace

TEST_CASE("a reply's trace: its queue, first token, first page shown and total from its send, its verdict, no text") {
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 5000);
  // Waiting: the line's row with its kind and job, and none of its times yet.
  proto::TraceRow t = only_trace(calls);
  CHECK(t.id == only(calls).id);
  CHECK(t.at_ms == 5000);
  CHECK(t.kind == proto::LineKind::Reply);
  CHECK(t.slot == "dialogue");
  CHECK(t.queue_ms == -1);
  CHECK(t.first_page_ms == -1);
  CHECK(t.verdict == proto::LineVerdict::None);
  CHECK(calls.traces().summary.calls == 1);
  CHECK(calls.traces().summary.lines == 0);
  calls.event(started(7, "invented-cloud", "invented-model-a"), 5080);
  calls.shown(1, 1, "The lamp burns low.", 5650);  // its first page while it streams
  t = only_trace(calls);
  CHECK(t.first_page_ms == 650);
  CHECK(t.verdict == proto::LineVerdict::Quick);
  // Its end, 980 ms after its send: the client began it 80 ms after (its end less its 900) and sent it 30 ms later.
  calls.event(ended_after(7, 30), 5980);
  calls.shown(1, 1, "It still burns.", 7000);  // a later page: the first page stays the first's
  t = only_trace(calls);
  CHECK(t.queue_ms == 110);
  CHECK(t.first_token_ms == 480);
  CHECK(t.first_page_ms == 650);
  CHECK(t.total_ms == 980);
  CHECK(only(calls).queue_ms == 110);  // the record's row holds them too, which Requests does not show
  CHECK(only(calls).first_page_ms == 650);
  const proto::TraceSummary& s = calls.traces().summary;
  CHECK(s.calls == 1);
  CHECK(s.lines == 1);
  CHECK(s.unshown == 0);
  CHECK(s.first_page_median_ms == 650);
  CHECK(s.first_page_p90_ms == -1);  // one line is no 90th percentile
  CHECK(s.first_token_median_ms == 480);
}

TEST_CASE("only lines are traced: the self-test, a model list and a profile draft are not, nor counted") {
  CallRecord calls;
  const CallStart latency{"selftest", CallPurpose::SelfTest, ""};
  const CallStart list{"", CallPurpose::ModelList, ""};
  calls.event(started(11, "invented-cloud", "invented-model-a"), 1200, &latency);
  calls.event(ended(11), 2100, &latency);
  calls.event(listed(2, "invented-cloud"), 3000, &list);
  calls.sent(3, CallStart{"draft", CallPurpose::ProfileDraft, ""}, 4000);
  calls.sent(4, CallStart{"bark_live", CallPurpose::OwnInitiative, "Soldier"}, 4500);
  calls.event(ended(4), 5400);
  CHECK(calls.view().rows.size() == 4);
  REQUIRE(calls.traces().rows.size() == 1);
  const proto::TraceRow& own = calls.traces().rows.front();
  CHECK(own.kind == proto::LineKind::OwnInitiative);
  CHECK(own.slot == "bark_live");
  CHECK(own.queue_ms == 0);
  CHECK(own.verdict == proto::LineVerdict::None);
  CHECK(calls.traces().summary.calls == 1);
  CHECK(calls.traces().summary.unshown == 1);  // it ended, and nothing of it reached the screen
}

TEST_CASE("a line with no page: no first page and no verdict, counted unshown until a page comes after its end") {
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 0);
  calls.event(ended_after(7, 0, ErrorClass::FirstTokenTimeout), 6000);
  proto::TraceRow t = only_trace(calls);
  CHECK(t.first_page_ms == -1);
  CHECK(t.first_token_ms == -1);
  CHECK(t.total_ms == 6000);
  CHECK(t.queue_ms == 5100);  // the client began it at 5100 (its end less its 900): it waited that long for its turn
  CHECK(t.verdict == proto::LineVerdict::None);
  CHECK(calls.traces().summary.unshown == 1);
  CHECK(calls.traces().summary.lines == 0);
  // A reply answered whose page shows after its end (pacing): a line shown, slow at 3.4 s.
  calls.note(sent_note(8, 1, 2), 10'000);
  calls.event(ended_after(8, 0), 10'900);
  CHECK(calls.traces().summary.unshown == 2);
  calls.shown(1, 2, "Late, but shown.", 13'400);
  CHECK(calls.traces().rows.front().verdict == proto::LineVerdict::Slow);
  CHECK(calls.traces().summary.unshown == 1);
  CHECK(calls.traces().summary.lines == 1);
  // A request the model client did not take never left: no queue.
  calls.note(sent_note(9, 1, 3), 20'000);
  calls.not_sent(9, ErrorClass::NoHealthyProvider, 20'001);
  CHECK(calls.traces().rows.front().queue_ms == -1);
  CHECK(calls.traces().rows.front().total_ms == 1);
  CHECK(calls.traces().summary.unshown == 2);
  CHECK(calls.traces().summary.calls == 3);
}

TEST_CASE("an answer withheld: the persona's own line's page is the first page, the row's text stays empty") {
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 0);
  calls.note(CallNote{CallNote::What::Withheld, 7, 1, 1, {}, {}, {}}, 300);
  calls.event(ended_after(7, 0, ErrorClass::Cancelled), 320);
  calls.shown(1, 1, "The persona's own deflection.", 700);
  CHECK(only(calls).outcome == CallOutcome::NotShown);
  CHECK(only(calls).text.empty());
  CHECK(only_trace(calls).first_page_ms == 700);
  CHECK(only_trace(calls).verdict == proto::LineVerdict::Quick);
  CHECK(calls.traces().summary.lines == 1);
}

TEST_CASE("a regeneration's trace: the queue its first request's, the times the row's; a withdrawn call leaves none") {
  CallRecord calls;
  calls.note(sent_note(7, 1, 1), 1000);
  calls.note(sent_note(8, 1, 1), 1400);                                // the lint's regeneration
  calls.event(ended_after(7, 20, ErrorClass::Cancelled), 1450);         // began at 1000 (its end less its 900): +0
  calls.event(ended_after(8, 50), 2400);
  calls.shown(1, 1, "A better answer.", 2600);
  const proto::TraceRow t = only_trace(calls);
  CHECK(t.queue_ms == 20);
  CHECK(t.first_token_ms == 900);
  CHECK(t.total_ms == 1400);
  CHECK(t.first_page_ms == 1600);
  CHECK(t.verdict == proto::LineVerdict::Quick);
  // Pause AI refuses a line's request before it leaves: it was no call, so its trace goes and nothing is counted.
  calls.sent(9, CallStart{"bark_live", CallPurpose::OwnInitiative, "Soldier"}, 3000);
  CHECK(calls.traces().rows.size() == 2);
  CHECK(calls.traces().summary.calls == 2);
  calls.withdraw(9);
  CHECK(calls.traces().rows.size() == 1);
  CHECK(calls.traces().summary.calls == 1);
}

TEST_CASE("the session's lines: the median from the first, the 90th from the tenth, the rows as the view keeps") {
  CallRecord calls;
  // 25 replies, the n-th's first page at n × 200 ms: the newest 20 rows kept, every line counted.
  for (proto::ReplyId n = 1; n <= 25; ++n) {
    const std::uint64_t at = 10'000 * n;
    calls.note(sent_note(n, 1, n), at);
    calls.event(ended_after(n, 0), at + 900);
    calls.shown(1, n, "A line.", at + 200 * n);
    const proto::TraceSummary& s = calls.traces().summary;
    CHECK(s.lines == n);
    if (n <= 9) {
      CHECK(s.first_page_p90_ms == -1);  // up to nine lines none: it would be the slowest
    }
    if (n == 10) CHECK(s.first_page_p90_ms == 1800);  // from ten: at ten rank 9 of 10, the ninth's
  }
  const proto::TracesView& v = calls.traces();
  REQUIRE(v.rows.size() == proto::kCallsKept);
  CHECK(v.rows.front().at_ms == 250'000);
  CHECK(v.rows.back().at_ms == 60'000);
  CHECK(v.summary.calls == 25);
  CHECK(v.summary.first_page_median_ms == 2600);  // rank 13 of 25
  CHECK(v.summary.first_page_p90_ms == 4600);     // rank 23 of 25
  CHECK(v.summary.first_token_median_ms == 400);
  CHECK(v.rows.front().verdict == proto::LineVerdict::Slow);    // the 25th, at 5,000 ms
  CHECK(v.rows[16].verdict == proto::LineVerdict::Acceptable);  // the ninth, at 1,800 ms
  CHECK(v.rows[17].verdict == proto::LineVerdict::Quick);       // the eighth, at 1,600 ms
  CHECK(v.rows.back().verdict == proto::LineVerdict::Quick);    // the sixth
  calls.set_kept(proto::kCallsKeptDeveloper);
  CHECK(calls.traces().kept == proto::kCallsKeptDeveloper);
  CHECK(calls.traces().rows.size() == proto::kCallsKept);  // the rows past the view were not kept for it
  // Other calls never push a line out of the traces.
  calls.set_kept(proto::kCallsKept);
  for (proto::RequestId id = 100; id < 200; ++id) {
    calls.sent(id, CallStart{"draft", CallPurpose::ProfileDraft, ""}, 300'000 + id);
  }
  CHECK(calls.traces().rows.size() == proto::kCallsKept);
  CHECK(calls.traces().rows.front().at_ms == 250'000);
}

// ---- Through the core: the conversation's notes and commits, and Pause AI ----

namespace {

proto::WorldSnapshot with_keeper(proto::WorldSnapshot s) {
  s.player->handle = proto::ChrHandle{1};
  s.player->hp = proto::Meter{400, 400};
  s.ui.hud = proto::HudState::Default;
  s.ui.subtitles_on = true;
  proto::Chr c;
  c.handle = proto::ChrHandle{0x500};
  c.param = 81100;
  c.dist_m = 2.0f;
  c.bearing_deg = 3.0f;
  c.hp = proto::Meter{100, 100};
  (void)s.chars.try_push_back(c);
  return s;
}

// A session on the stubs' speech, every step's notes and commits into a record, as the DLL's T6 does.
struct Session {
  stubs::StubSpeech speech;
  Core core{speech.parts()};
  CallRecord calls;
  Mono t = 0;
  std::vector<proto::LlmRequest> requests;
  Outputs last;

  Outputs feed(CoreInput in) {
    Outputs o = core.step(std::move(in), t);
    record_step(calls, o, t);
    for (auto& r : o.requests) requests.push_back(r);
    last = o;
    return o;
  }
  void world(int snapshots) {
    for (int i = 0; i < snapshots; ++i) {
      t += 250;
      const Outputs o = feed(in(with_keeper(test::world(t))));
      if (o.ui.page && o.ui.page->kind == proto::PageKind::Speech) {
        t += 10;
        (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{o.ui.page->id, t}}});
      }
    }
  }
  void open() {
    REQUIRE(core.load_content(content_with_overrides(), Realm::Eval).empty());
    (void)feed(in(data_ready()));
    (void)feed(CoreInput{proto::NetHealth{true}});
    (void)feed(in(playthrough_ready()));
    world(30);
    REQUIRE(core.state().level == Level::L4);
    REQUIRE(feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}}).ui.chat.view ==
            proto::BoxView::Open);
  }
  void reply(proto::RequestId id, const std::string& text) {
    proto::LlmEvent d;
    d.kind = proto::EventKind::Delta;
    d.id = id;
    d.text = text;
    calls.event(d, t);
    (void)feed(CoreInput{d});
    proto::LlmEvent e = ended(id);
    calls.event(e, t);
    (void)feed(CoreInput{e});
  }
  Outputs pause(bool on) {
    t += 10;
    return feed(CoreInput{CoreInput::Pause{on}});
  }
};

}  // namespace

TEST_CASE("a reply through the core: its row from the note, the speaker as shown, the pages shown its only text") {
  Session s;
  s.open();
  const Outputs said = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Is the lamp yours?"}}});
  REQUIRE(said.requests.size() == 1);
  REQUIRE(said.calls.size() == 1);
  CHECK(said.calls[0].request == said.requests[0].id);
  CHECK(only(s.calls).speaker == "Lantern-Keeper");
  CHECK(only(s.calls).outcome == CallOutcome::Waiting);
  s.reply(said.requests[0].id, "Hm. It keeps me as I keep it. ");
  s.world(20);
  const proto::CallRow& r = only(s.calls);
  CHECK(r.outcome == CallOutcome::Shown);
  CHECK(r.text == s.core.log().events().back().text);
  CHECK(r.text == "Hm. It keeps me as I keep it.");
  const std::string all = texts_of(s.calls.view());
  CHECK(all.find("lamp yours") == std::string::npos);    // the player's line, which the prompt carries
  CHECK(all.find("invented frame") == std::string::npos);  // the prompt's own words
  CHECK(all.find("nobody saw") == std::string::npos);      // the result's text, never read
}

TEST_CASE("a banned word: the regeneration joins the reply's row, and the deflection after it reads not shown") {
  Session s;
  s.open();
  const Outputs said = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Tell me."}}});
  REQUIRE(said.requests.size() == 1);
  const proto::RequestId first = said.requests[0].id;
  proto::LlmEvent d;
  d.kind = proto::EventKind::Delta;
  d.id = first;
  d.text = "A BANNED word. ";
  const Outputs regen = s.feed(CoreInput{d});
  REQUIRE(regen.requests.size() == 1);  // the regeneration
  CHECK(regen.calls.size() == 1);
  CHECK(only(s.calls).outcome == CallOutcome::Waiting);
  d.id = regen.requests[0].id;
  const Outputs deflected = s.feed(CoreInput{d});  // again in the regeneration: the persona's own deflection
  REQUIRE(deflected.calls.size() == 1);
  CHECK(deflected.calls[0].what == CallNote::What::Withheld);
  s.calls.event(ended(first, ErrorClass::Cancelled), s.t);
  s.calls.event(ended(regen.requests[0].id, ErrorClass::Cancelled), s.t);
  s.world(20);
  CHECK(s.core.log().events().back().kind == Commit::Kind::NpcSaid);  // the deflection was shown and committed
  const proto::CallRow& r = only(s.calls);
  CHECK(r.outcome == CallOutcome::NotShown);
  CHECK(r.text.empty());
  CHECK(r.attempts == 2);
}

TEST_CASE("Pause AI: L2 with the flag, the box closed, nothing sent; off, the ladder back to L4, or L3") {
  Session s;
  s.open();
  Outputs o = s.pause(true);
  CHECK(s.core.state().ai_paused);
  CHECK(s.core.state().level == Level::L2);
  REQUIRE(o.changes.size() == 1);
  CHECK(o.changes[0].what == Change::What::Level);
  CHECK(o.changes[0].to == static_cast<std::uint8_t>(Level::L2));
  CHECK(o.ai_allowed);  // the gate is not the pause: the handle's gate stays open, and EldenNet refuses its own calls
  s.world(2);
  CHECK(s.last.ui.chat.view == proto::BoxView::Closed);  // as when the ladder falls
  // Whatever the player does, nothing goes out; the health changing keeps L2.
  for (int i = 0; i < 4; ++i) {
    (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Hello?"}}});
    (void)s.feed(CoreInput{proto::NetHealth{true}});
    s.world(2);
  }
  CHECK(s.requests.empty());
  CHECK(s.calls.view().rows.empty());
  CHECK(s.core.state().level == Level::L2);
  o = s.pause(false);
  CHECK_FALSE(s.core.state().ai_paused);
  CHECK(s.core.state().level == Level::L4);
  REQUIRE(o.changes.size() == 1);
  CHECK(o.changes[0].to == static_cast<std::uint8_t>(Level::L4));
  // With an optional group tripped, back to L3; with no healthy model, L2 stays.
  (void)s.pause(true);
  (void)s.feed(in(tripped(proto::Group::Camera)));
  (void)s.pause(false);
  CHECK(s.core.state().level == Level::L3);
  (void)s.pause(true);
  (void)s.feed(CoreInput{proto::NetHealth{false}});
  (void)s.pause(false);
  CHECK(s.core.state().level == Level::L2);
}

TEST_CASE("Pause AI while a reply streams: the stream already sent ends as it ends, a regeneration is not sent") {
  Session s;
  s.open();
  const Outputs said = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Tell me."}}});
  REQUIRE(said.requests.size() == 1);
  (void)s.pause(true);
  proto::LlmEvent d;
  d.kind = proto::EventKind::Delta;
  d.id = said.requests[0].id;
  d.text = "A BANNED word. ";
  const Outputs o = s.feed(CoreInput{d});
  CHECK(o.requests.empty());  // the lint would regenerate: refused, the "…" page and its toast instead
  CHECK(o.calls.empty());
  CHECK(std::any_of(o.ui.toasts.begin(), o.ui.toasts.end(),
                    [](const proto::Toast& t) { return t.text == "No answer: no model is ready"; }));
  REQUIRE(o.cancels.size() == 1);
  CHECK(o.cancels[0] == said.requests[0].id);
  CHECK(s.requests.size() == 1);
}

TEST_CASE("Pause AI before T1 is ready: L2 once ready, never L4, until it is off") {
  stubs::StubSpeech speech;
  Core core{speech.parts()};
  Mono t = 0;
  (void)core.step(CoreInput{CoreInput::Pause{true}}, t);
  CHECK(core.state().level == Level::Starting);
  CHECK(core.state().ai_paused);
  (void)core.step(in(data_ready()), t += 100);
  (void)core.step(CoreInput{proto::NetHealth{true}}, t += 100);
  CHECK(core.state().level == Level::L2);
  (void)core.step(CoreInput{CoreInput::Pause{false}}, t += 100);
  CHECK(core.state().level == Level::L4);
  // A pause at L1 changes no level: L1 is for the session.
  (void)core.step(in(tripped(proto::Group::World)), t += 100);
  (void)core.step(CoreInput{CoreInput::Pause{true}}, t += 100);
  (void)core.step(CoreInput{CoreInput::Pause{false}}, t += 100);
  CHECK(core.state().level == Level::L1);
}
