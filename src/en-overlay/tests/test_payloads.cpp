// AI › Payloads' topics (payloads.hpp): the master list, a call's payload as a document (GraceUI D251) as sent and as
// received, a regeneration in turn, the masks of a path, a local address and a SteamID's shape (and what is no path),
// GraceUI's caps on a document with a call at en-proto's bounds, and the space's publishing: a watched member alone,
// and the one line for a call not kept. Every prompt, answer, name and id here is invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "calls_fixture.hpp"
#include "en/overlay/payloads.hpp"
#include "en/overlay/space.hpp"
#include "en/overlay/surfaces.hpp"

using namespace en::overlay;
namespace pr = en::proto;
using nlohmann::json;

namespace {

std::string sub(std::string_view topic) {
  return json{{"v", 1}, {"t", "sub"}, {"space", "eldennet"}, {"id", 0}, {"topic", topic}}.dump();
}

std::string unsub(std::string_view topic) {
  return json{{"v", 1}, {"t", "unsub"}, {"space", "eldennet"}, {"id", 0}, {"topic", topic}}.dump();
}

// The document's headings in order, each as "<level>:<text>".
std::vector<std::string> headings(const json& doc) {
  std::vector<std::string> out;
  for (const json& b : doc["blocks"]) {
    if (b.contains("heading")) {
      out.push_back(std::to_string(b["level"].get<int>()) + ":" + b["heading"].get<std::string>());
    }
  }
  return out;
}

// The blocks under the `nth` heading named `name` (0 the first), up to the next heading.
std::vector<json> under(const json& doc, std::string_view name, int nth = 0) {
  std::vector<json> out;
  bool in = false;
  for (const json& b : doc["blocks"]) {
    if (b.contains("heading")) {
      if (in) break;
      if (b["heading"].get<std::string>() == name && nth-- == 0) in = true;
      continue;
    }
    if (in) out.push_back(b);
  }
  return out;
}

// The code under a heading, its blocks joined by the line break each split took.
std::string code_under(const json& doc, std::string_view name, int nth = 0) {
  std::string out;
  bool first = true;
  for (const json& b : under(doc, name, nth)) {
    if (!b.contains("code")) continue;
    out += (first ? "" : "\n") + b["code"].get<std::string>();
    first = false;
  }
  return out;
}

// The list's items under a heading (how a request ended sits after its Answer, or its Reasoning).
std::vector<std::string> facts_after(const json& doc, std::string_view name, int nth = 0) {
  std::vector<std::string> out;
  for (const json& b : under(doc, name, nth)) {
    if (b.contains("list")) {
      for (const json& item : b["list"]) out.push_back(item.get<std::string>());
    }
  }
  return out;
}

bool holds_line(const json& doc, std::string_view kind, std::string_view words) {
  for (const json& b : doc["blocks"]) {
    if (b.contains(kind) && b[std::string(kind)].is_string() &&
        b[std::string(kind)].get<std::string>().find(words) != std::string::npos) {
      return true;
    }
  }
  return false;
}

// GraceUI's rules for a document member (its document.h, document.ts): the whole within kDocBytesMax as published, at
// most kDocBlocksMax blocks, each of one kind and within its own cap. A block past its cap would be left out silently.
void check_caps(const json& doc) {
  const std::string text = doc.dump(-1, ' ', false, json::error_handler_t::replace);
  CHECK(text.size() <= kPayloadDocMax);
  CHECK(text.size() < kDocBytesMax);
  REQUIRE(doc["blocks"].is_array());
  CHECK(doc["blocks"].size() <= kDocBlocksMax);
  if (doc.contains("title")) CHECK(surfaces::chars(doc["title"].get<std::string>()) <= kDocHeadingMax);
  for (const json& b : doc["blocks"]) {
    int kinds = 0;
    for (const char* k : {"heading", "paragraph", "list", "note", "code", "table", "column"}) kinds += b.contains(k) ? 1 : 0;
    CHECK(kinds == 1);
    if (b.contains("code")) {
      CHECK_FALSE(b["code"].get<std::string>().empty());
      CHECK(b["code"].get<std::string>().size() <= kDocCodeMax);
    }
    if (b.contains("heading")) {
      CHECK_FALSE(b["heading"].get<std::string>().empty());
      CHECK(surfaces::chars(b["heading"].get<std::string>()) <= kDocHeadingMax);
      CHECK((b["level"] == 2 || b["level"] == 3));
    }
    for (const char* k : {"paragraph", "note"}) {
      if (b.contains(k)) CHECK(surfaces::chars(b[k].get<std::string>()) <= kDocTextMax);
    }
    if (b.contains("list")) {
      CHECK(b["list"].size() <= kDocItemsMax);
      for (const json& item : b["list"]) CHECK(surfaces::chars(item.get<std::string>()) <= kDocTextMax);
    }
  }
}

// The number a "<N> bytes of this <what> left out, to fit the page." line says, under a heading; 0 for none.
std::size_t left_out(const json& doc, std::string_view name, int nth = 0) {
  for (const json& b : under(doc, name, nth)) {
    if (!b.contains("note")) continue;
    std::string said = b["note"];
    const std::size_t end = said.find(" byte");
    if (end == std::string::npos || said.find("to fit the page.") == std::string::npos) continue;
    said.resize(end);
    said.erase(std::remove(said.begin(), said.end(), ','), said.end());
    return std::stoull(said);
  }
  return 0;
}

const pr::PayloadsView& world() { return *test::payloads_fixture("world"); }

// A text of `bytes` bytes, lines of a speech with quotes in them, the worst for a document's escaped size.
std::string quoted(std::size_t bytes, char mark) {
  std::string line = "He said \"stay\", she said \"go\", and ";
  line += mark;
  line += " said \"wait\".\n";
  std::string out;
  while (out.size() + line.size() <= bytes) out += line;
  out.append(bytes - out.size(), mark);
  return out;
}

}  // namespace

TEST_CASE("payloads: a line for each call, newest first, by the record's row id, with the record's figures") {
  const pr::CallsView& calls = *test::calls_fixture("world");
  const json b = payloads_body(&world(), &calls);
  std::vector<std::string> columns;
  for (const json& c : b["columns"]) columns.push_back(c["label"]);
  CHECK(columns == std::vector<std::string>{"Call", "Speaker", "Model", "First words", "In all", "Tokens", "Ended", "Time"});
  REQUIRE(b["rows"].size() == calls.rows.size());  // every call the record keeps, its payload kept or not (O239)
  CHECK(b["rows"][0] == json{{"id", "19"}, {"call", "reply"}, {"job", "Dialogue"}, {"job_tone", "kind1"},
                             {"who", "Ysolde"}, {"model", "talker-small"}, {"ended", "waiting"}, {"time", "1:05:05"},
                             {"at_ms", 3905000}});  // no colour and no figures while it waits
  CHECK(b["rows"][1] == json{{"id", "18"}, {"call", "reply"}, {"job", "Dialogue"}, {"job_tone", "kind1"},
                             {"who", "Old Bram"}, {"model", "talker-small"}, {"first", "1.18 s"}, {"first_ms", 1180},
                             {"first_tone", "moss"}, {"total", "1.72 s"}, {"total_ms", 1720}, {"tokens", "858"}, {"tokens_sum", 858},
                             {"ended", "shown"}, {"ended_tone", "moss"}, {"time", "1:00:55"}, {"at_ms", 3655000}});
  CHECK(b["rows"][2]["ended_tone"] == "ember");  // another model answered
  CHECK(b["rows"][2]["first"] == "3.42 s");       // when they were on the screen, not when the model began (2.95 s)
  CHECK(b["rows"][2]["first_tone"] == "rot");    // past 3.0 s: Traces' "slow"
  // A draft: its own chip, nobody speaking, and no colour on a time no player waits for in the game.
  const json& draft = b["rows"][5];
  CHECK(draft["call"] == "profile draft");
  CHECK(draft["job_tone"] == "kind6");
  CHECK(draft["first"] == "0.90 s");  // it shows nothing on the screen: when its answer began
  for (const char* k : {"who", "first_tone"}) CHECK_FALSE(draft.contains(k));
  // How each ended, in its colour; one that failed has no figure the record hasn't.
  const std::vector<std::string> ended = {"waiting", "shown", "fallback model", "not shown", "timed out", "answered",
                                          "failed", "shown"};
  const std::vector<std::string> tones = {"", "moss", "ember", "", "rot", "moss", "rot", "moss"};
  for (std::size_t i = 0; i < ended.size(); ++i) {
    CHECK(b["rows"][i]["ended"] == ended[i].c_str());
    CHECK(b["rows"][i].value("ended_tone", "") == tones[i]);
  }
  for (const char* k : {"first", "first_ms", "tokens", "tokens_sum"}) CHECK_FALSE(b["rows"][4].contains(k));
  // A model list has no job and no model: the provider asked stands there.
  const json title = payloads_body(test::payloads_fixture("title"), test::calls_fixture("title"));
  REQUIRE(title["rows"].size() == 5);
  CHECK(title["rows"][0]["call"] == "model list");
  CHECK(title["rows"][0]["model"] == "lantern-box");
  CHECK_FALSE(title["rows"][0].contains("job"));
  // A model id shaped like a path is left out (PV5), its provider in its place.
  pr::CallsView odd = calls;
  odd.rows[1].model = "C:\\Users\\someone\\models\\invented.gguf";
  odd.rows[2].model = "/home/someone/invented.gguf";
  const json masked = payloads_body(&world(), &odd);
  CHECK(masked["rows"][1]["model"] == "openrouter");
  CHECK(masked.dump().find("someone") == std::string::npos);
  // No word of a prompt or an answer in the list.
  CHECK(b.dump().find("Tarnished") == std::string::npos);
  CHECK(b.dump().find("Recall") == std::string::npos);
  // Without facts, an empty list.
  CHECK(payloads_body(nullptr, nullptr)["rows"].empty());
  CHECK(payloads_body(nullptr, &calls)["rows"].size() == calls.rows.size());
  // Without the record, the payloads' own lines, without the figures.
  const json bare = payloads_body(&world(), nullptr);
  REQUIRE(bare["rows"].size() == 4);
  for (const char* k : {"first", "total", "tokens", "first_ms", "total_ms"}) CHECK_FALSE(bare["rows"][1].contains(k));
}

TEST_CASE("payloads: a call's payload as a document, sent then received, a regeneration in turn, lines kept") {
  const json b = payload_body(&world(), test::calls_fixture("world"), "18");
  check_caps(b);
  CHECK(b["title"] == "1:00:55 · reply");
  CHECK(headings(b) == std::vector<std::string>{"2:Sent · First request", "3:1. System", "3:2. User",
                                                "2:Sent · Regeneration", "3:1. System", "3:2. User",
                                                "2:Received · First request", "3:Answer",
                                                "2:Received · Regeneration", "3:Answer",
                                                "2:What EldenNet made of it", "3:Shown on the screen"});
  // What was sent and what came back stand side by side: one break, right before the first "Received".
  CHECK(std::ranges::count_if(b["blocks"], [](const json& x) { return x.contains("column"); }) == 1);
  const auto cut = std::ranges::find_if(b["blocks"], [](const json& x) { return x.contains("column"); });
  CHECK(*cut == json{{"column", true}});
  CHECK((*std::next(cut))["heading"] == "Received · First request");
  // The settings: the provider, then each field of the body as the body carried it, one a line.
  CHECK(under(b, "Sent · First request")[0] == json{{"paragraph", "Provider: openrouter."}});
  CHECK(code_under(b, "Sent · First request") ==
        "max_tokens: 180\nmodel: talker-small\nreasoning: {\"enabled\":false}\nstop: [\"\\n\\n\",\"Tarnished:\"]\n"
        "stream: true\nstream_options: {\"include_usage\":true}\ntemperature: 0.8");
  // Each message under its role, in code blocks: its line breaks kept.
  const std::string system = code_under(b, "1. System");
  CHECK(system.find("thirty years") != std::string::npos);
  CHECK(system.find("promises.\nSpeak") != std::string::npos);
  CHECK(code_under(b, "2. User") == "The Tarnished: \"How much for the crossing?\"");
  CHECK(code_under(b, "2. User", 1) == "The Tarnished: \"How much for the crossing?\"");
  // Received: the whole answer as it came, its Recall line and its narration with it, then how it ended.
  CHECK(code_under(b, "Answer") ==
        "Recall: the Tarnished asks the fare, and nothing else is taken for granted.\nTwo coins, friend. *Bram "
        "holds out his hand.*");
  // What reached the screen is not the answer word for word: it stands below, as the record has it (O239).
  CHECK(headings(b).back() == "3:Shown on the screen");
  CHECK(code_under(b, "Shown on the screen") ==
        "Two coins for the crossing, friend, and the river decides how dry you land.");
  const std::vector<std::string> again = facts_after(b, "Answer", 1);
  CHECK(again == std::vector<std::string>{"Finish reason: stop", "Tokens: 812 in, 46 out, 640 cached",
                                          "Time: the answer began after 0.64 s; 1.72 s in all", "Ended: Answered."});
  // Never a long text in a list or a paragraph: those wrap word by word in game at every layout.
  for (const json& block : b["blocks"]) {
    if (block.contains("paragraph")) CHECK(block["paragraph"].get<std::string>().size() < 200);
  }
}

TEST_CASE("payloads: each attempt of a request, one still streaming, and a reasoning beside its answer") {
  const json fallback = payload_body(&world(), test::calls_fixture("world"), "17");
  check_caps(fallback);
  CHECK(headings(fallback) == std::vector<std::string>{"2:Sent", "3:Settings of attempt 2",
                                                       "3:1. System", "3:2. User", "2:Received", "3:Answer",
                                                       "2:What EldenNet made of it", "3:Shown on the screen"});
  CHECK(code_under(fallback, "Settings of attempt 2").find("model: talker-large") != std::string::npos);
  const std::vector<std::string> facts = facts_after(fallback, "Answer");
  CHECK(std::find(facts.begin(), facts.end(),
                  "Attempt 1: openrouter · talker-small: Took too long to start its answer.") != facts.end());
  CHECK(std::find(facts.begin(), facts.end(), "Attempt 2: openrouter · talker-large: Answered.") != facts.end());
  const json streaming = payload_body(&world(), test::calls_fixture("world"), "19");
  CHECK(code_under(streaming, "Answer") == "Recall: the Tarnished asks about the");
  const std::vector<std::string> now = facts_after(streaming, "Answer");
  CHECK(std::find(now.begin(), now.end(), "Ended: Not yet: waiting.") != now.end());
  CHECK(std::none_of(now.begin(), now.end(), [](const std::string& f) { return f.rfind("Finish reason", 0) == 0; }));
  // A draft that thought first: its reasoning beside its answer, line breaks kept, and the effort the body asked for.
  const json draft = payload_body(&world(), test::calls_fixture("world"), "14");
  const std::string settings = code_under(draft, "Sent");
  CHECK(settings.find("reasoning: {\"effort\":\"low\"}") != std::string::npos);
  CHECK(settings.find("stop:") == std::string::npos);
  CHECK(code_under(draft, "Reasoning") ==
        "Four notes, so four traits.\nKeep each to a short sentence and add nothing the notes lack.");
}

TEST_CASE("payloads: what EldenNet made of an answer: the words shown where they differ, and the light check's catches") {
  pr::CallsView calls = *test::calls_fixture("world");
  // The words shown are the answer's own, whatever breaks stood between them: said once.
  pr::PayloadsView v = world();
  v.calls[1].requests.back().content = "Two coins for the crossing,\nfriend, and the river decides  how dry you land.\n";
  const auto has = [](const json& doc, const char* words) { return doc.dump().find(words) != std::string::npos; };
  CHECK_FALSE(has(payload_body(&v, &calls, "18"), "What EldenNet made of it"));
  // A long line the record cut: the start of the answer is the answer's own.
  std::string words = "word";
  while (words.size() < 4000) words += " word";
  v.calls[1].requests.back().content = words;
  calls.rows[1].text = words.substr(0, pr::kCallTextMaxBytes - 1);
  CHECK_FALSE(has(payload_body(&v, &calls, "18"), "What EldenNet made of it"));
  // The light check's catches (O224; K286 h), by what came of each, with the keys' short ids, never a word.
  calls.rows[1].light = {1, 1, 0, 0};
  calls.rows[1].light_ids = {"3f9a2c", "81b0e4"};
  const json caught = payload_body(&v, &calls, "18");
  check_caps(caught);
  CHECK(headings(caught).back() == "2:What EldenNet made of it");
  CHECK(caught["blocks"].back() ==
        json{{"list", json::array({"Light check: 1 asked again, 1 turned aside (keys 3f9a2c 81b0e4)"})}});
  // Nothing of an answer that never reached the screen.
  CHECK_FALSE(has(payload_body(&v, &calls, "19"), "What EldenNet made of it"));
}

TEST_CASE("payloads: the names read for what was typed stand under what was sent (Lore's B87)") {
  pr::CallsView calls = *test::calls_fixture("world");
  CHECK(payload_body(&world(), &calls, "18").dump().find("Names in your line") == std::string::npos);
  calls.rows[1].names_read = {{"malania", "malenia"}, {"general radan", "radahn"}};
  const json doc = payload_body(&world(), &calls, "18");
  check_caps(doc);
  const json& blocks = doc["blocks"];
  const auto column = std::find(blocks.begin(), blocks.end(), json{{"column", true}});
  REQUIRE(column != blocks.end());
  REQUIRE(column - blocks.begin() >= 2);
  CHECK(*(column - 1) == json{{"list", json::array({"\"malania\" was read as \"malenia\"",
                                                    "\"general radan\" was read as \"radahn\""})}});
  CHECK((*(column - 2))["heading"] == "Names in your line");
  // And the words typed with a slip after them (B200).
  calls.rows[1].words_read = {{"mercahnt", "merchant"}};
  const json both = payload_body(&world(), &calls, "18")["blocks"];
  const auto after = std::find(both.begin(), both.end(), json{{"column", true}});
  REQUIRE(after - both.begin() >= 4);
  CHECK(*(after - 1) == json{{"list", json::array({"\"mercahnt\" was read as \"merchant\""})}});
  CHECK((*(after - 2))["heading"] == "Words in your line");
  CHECK((*(after - 4))["heading"] == "Names in your line");
}

TEST_CASE("payloads: a call whose payload was not kept shows its figures alone") {
  const json slow = payload_body(&world(), test::calls_fixture("world"), "13");
  check_caps(slow);
  CHECK(slow["title"] == "0:58:20 · reply");
  CHECK(slow["blocks"][0] ==
        json{{"paragraph", "Only this call's figures are kept, not what was sent and what came back."}});
  CHECK(slow["blocks"][1]["list"] == json::array({"Provider: openrouter", "Time: 2.20 s in all",
                                                  "Ended: Failed on the provider's side. HTTP 503."}));
  const json list = payload_body(test::payloads_fixture("title"), test::calls_fixture("title"), "5");
  CHECK(list["title"] == "0:11:45 · model list");
  CHECK(list["blocks"][1]["list"] ==
        json::array({"Provider: lantern-box", "Time: 0.14 s in all", "Ended: Answered."}));
}

TEST_CASE("payloads: a call no longer kept, or a key that names no row, is the one line that says so") {
  const json gone = payload_gone();
  CHECK(gone == json{{"blocks", json::array({json{{"paragraph", "This call is no longer kept."}}})}});
  CHECK(payload_body(&world(), test::calls_fixture("world"), "999") == gone);
  CHECK(payload_body(&world(), test::calls_fixture("world"), "eighteen") == gone);
  CHECK(payload_body(&world(), test::calls_fixture("world"), "") == gone);
  CHECK(payload_body(nullptr, nullptr, "18") == gone);
  CHECK(payload_row("18") == 18);
  CHECK(payload_row("18a") == 0);
  CHECK(payload_row("99999999999999999999") == 0);
}

TEST_CASE("payloads: a path, a local address and a SteamID's shape masked visibly; what is no path left alone") {
  CHECK(payload_scrubbed("Read C:\\Users\\someone\\notes.txt, then /home/someone/x and ~/lamps.") ==
        "Read [path] then [path] and [path]");
  // Invented private addresses, built by number (the sweep's ip rule), as en-llm's config tests do.
  const std::string lan = std::to_string(192) + ".168.1.20";
  const std::string ten = std::to_string(10) + ".0.0.7";
  CHECK(payload_scrubbed("Served at http://" + lan + ":8080/v1 or " + ten + ":11434 or localhost:1234.") ==
        "Served at [address] or [address] or [address]");
  CHECK(payload_scrubbed("Account 76561198000000000 and 1234567890") == "Account [SteamID] and 1234567890");
  CHECK(payload_scrubbed("models=C:\\m\\x.gguf here") == "models=[path] here");
  // Never a path: a lone mark, an option's key, a fraction, a Recall line, a version.
  const std::string plain = "A: go left / B: go right, and/or 1/2 of it.\nRecall: nothing. Version 1.2.3, \"quoted\".";
  CHECK(payload_scrubbed(plain) == plain);
  CHECK(payload_scrubbed("line one\n\n  line two\tend") == "line one\n\n  line two\tend");  // spaces kept
}

TEST_CASE("payloads: a call at en-proto's bounds fits GraceUI's caps on a document, saying what it left out") {
  // Two requests, each at every bound: 64 KiB of messages, 64 KiB of answer and reasoning, four attempts of 8 KiB of
  // settings, every text lines of speech with quotes (each escaped in the published JSON).
  pr::PayloadsView v;
  pr::PayloadCall c;
  c.row = 7;
  c.revision = 1;
  for (pr::RequestId id : {1, 2}) {
    pr::PayloadRequest r;
    r.id = id;
    r.sent = true;
    r.ended = true;
    r.messages = {{"system", quoted(40 * 1024, 's')}, {"user", quoted(24 * 1024, 'u')}};
    r.content = quoted(48 * 1024, 'c');
    r.reasoning = quoted(16 * 1024, 'r');
    for (int k = 0; k < 4; ++k) {
      pr::PayloadAttempt a;
      a.provider = "openrouter";
      a.model = "talker-small";
      a.params = {{"response_format", quoted(8 * 1024 - 64, 'p')}, {"model", "talker-small"}};
      r.attempts.push_back(a);
    }
    c.requests.push_back(r);
  }
  v.calls.push_back(c);
  const json b = payload_body(&v, nullptr, "7");
  check_caps(b);
  // Every text is shown or said to be left out; the left-out lines are visible, the document is never empty.
  CHECK(holds_line(b, "note", "left out, to fit the page."));
  CHECK(code_under(b, "Answer").size() > 0);
  for (int nth : {0, 1}) {
    for (const char* message : {"1. System", "2. User"}) {
      const std::string original = c.requests[static_cast<std::size_t>(nth)].messages[message[0] == '1' ? 0 : 1].text;
      const std::string kept = code_under(b, message, nth);
      INFO(message << " " << nth);
      CHECK(original.substr(0, kept.size()) == kept);  // the head of it, exactly
      CHECK(kept.size() + left_out(b, message, nth) == original.size());
    }
  }
}

TEST_CASE("payloads: the messages are cut first, the longest first, and the answer last") {
  pr::PayloadsView v;
  pr::PayloadCall c;
  c.row = 8;
  pr::PayloadRequest r;
  r.id = 3;
  r.sent = true;
  r.ended = true;
  r.messages = {{"system", quoted(40 * 1024, 's')}, {"user", quoted(12 * 1024, 'u')}};
  r.content = quoted(12 * 1024, 'c');
  r.attempts = {pr::PayloadAttempt{}};
  r.attempts[0].provider = "openrouter";
  r.attempts[0].params = {{"model", "talker-small"}};
  c.requests.push_back(r);
  v.calls.push_back(c);
  const json b = payload_body(&v, nullptr, "8");
  check_caps(b);
  CHECK(left_out(b, "1. System") > 0);                   // the longest message, cut
  CHECK(code_under(b, "2. User") == r.messages[1].text);  // the shorter, whole
  CHECK(left_out(b, "2. User") == 0);
  CHECK(code_under(b, "Answer") == r.content);  // and the answer, whole
  // A text past a code block's cap is split at a line break, no block over it.
  CHECK(under(b, "Answer").size() >= 1);
  const json one = payload_body(&v, nullptr, "8");
  CHECK(one == b);  // the same call, the same document
}

TEST_CASE("payloads: the space publishes the list and a watched member alone; the one line when a call goes") {
  Space s;
  SpaceFacts f;
  pr::PayloadsView v = world();
  f.payloads = &v;
  std::vector<std::string> frames;
  s.collect(f, 0, frames);
  CHECK(frames.empty());  // nothing watched
  s.watched(sub("payloads"));
  s.watched(sub("payload/18"));
  s.watched(sub("payload/12"));  // a row with no payload kept: the one line
  s.collect(f, 10, frames);
  REQUIRE(frames.size() == 3);
  std::vector<json> got;
  for (const std::string& fr : frames) got.push_back(json::parse(fr));
  const auto of = [&got](std::string_view topic) {
    for (const json& j : got) {
      if (j.value("topic", std::string()) == topic) return j["body"];
    }
    return json();
  };
  CHECK(of("payloads")["rows"].size() == 4);
  CHECK(headings(of("payload/18")).size() == 10);
  CHECK(of("payload/12") == payload_gone());
  frames.clear();
  s.collect(f, 20, frames);
  CHECK(frames.empty());  // nothing changed
  // The streaming call is published only once it is watched, and again as it changes, at most every 250 ms.
  s.watched(sub("payload/19"));
  s.collect(f, 30, frames);
  REQUIRE(frames.size() == 1);
  frames.clear();
  v.calls[0].requests[0].content += " old road";
  v.calls[0].revision = 60;
  s.collect(f, 100, frames);
  CHECK(frames.empty());  // within 250 ms of the last
  s.collect(f, 300, frames);
  REQUIRE(frames.size() == 1);
  CHECK(code_under(json::parse(frames[0])["body"], "Answer") == "Recall: the Tarnished asks about the old road");
  frames.clear();
  // The record lets call 18 go: its member says so once, then nothing.
  v.calls.erase(v.calls.begin() + 1);
  v.revision = 99;
  s.collect(f, 2000, frames);
  int said = 0;
  for (const std::string& fr : frames) {
    const json j = json::parse(fr);
    if (j["topic"] == "payload/18") {
      CHECK(j["body"] == payload_gone());
      ++said;
    }
  }
  CHECK(said == 1);
  frames.clear();
  s.collect(f, 4000, frames);
  for (const std::string& fr : frames) CHECK(json::parse(fr)["topic"] != "payload/18");
  // Unwatched, a member is published no more.
  frames.clear();
  s.unwatched(unsub("payload/19"));
  v.calls[0].revision = 70;
  v.calls[0].requests[0].content += " at night";
  s.collect(f, 6000, frames);
  for (const std::string& fr : frames) CHECK(json::parse(fr)["topic"] != "payload/19");
}
