// The entries of requests.log and replies.log (callfiles.hpp; O240): a header and one JSON object each, paired by the
// request's id, whole however long; the keys, the paths, the addresses and the SteamIDs masked and the rest as it was;
// and no entry for what is no end of a request. Every key, name, address and text here is invented.
#include <doctest.h>

#include <string>

#include <nlohmann/json.hpp>

#include "en/core/calls.hpp"
#include "en/proto/payloads.hpp"
#include "en/shell/callfiles.hpp"

using namespace en::shell;
namespace proto = en::proto;
namespace core = en::core;
using nlohmann::json;

namespace {

constexpr std::string_view kKey = "lantern-key-of-the-tests";  // invented, and shaped like no real key
constexpr std::string_view kWhen = "2026-12-24 21:04:05.123";
constexpr std::string_view kBuild = "0.1.0-prealpha.3";

std::string scrub(std::string_view text) {
  std::string out(text);
  for (std::size_t at = out.find(kKey); at != std::string::npos; at = out.find(kKey, at)) {
    out.replace(at, kKey.size(), proto::kKeyMask);
  }
  return out;
}

proto::AttemptInfo info(std::string provider, std::string model) {
  proto::AttemptInfo a;
  a.provider = std::move(provider);
  a.model = std::move(model);
  return a;
}

std::string body(std::string_view model, std::string_view line) {
  return json{{"model", model},
              {"temperature", 0.8},
              {"stop", {"\n\n"}},
              {"messages",
               {{{"role", "system"}, {"content", "You are an invented lamp-keeper.\nSpeak plainly."}},
                {{"role", "user"}, {"content", {{{"type", "text"}, {"text", line}}}}}}}}
      .dump();
}

// The entry's object, its header checked: `[date time] `, then the object, then a line's end.
json object_of(const std::string& entry) {
  const std::string head = "[" + std::string(kWhen) + "] ";
  REQUIRE(entry.rfind(head + "{\n", 0) == 0);
  REQUIRE(entry.back() == '\n');
  return json::parse(entry.substr(head.size()));
}

core::CallRecord with_reply(proto::RequestId id) {
  core::CallRecord calls;
  calls.note(core::CallNote{core::CallNote::What::Sent, id, 1, 1, "dialogue", "Old Lamplighter", {}}, 1000);
  return calls;
}

proto::LlmEvent ended(proto::RequestId id, std::string raw) {
  proto::ChatResult r;
  r.provider = "invented-cloud";
  r.model = "invented-model";
  r.raw_text = std::move(raw);
  r.text = "never this: the text after its thinking went";
  r.reasoning = "An invented plan.";
  r.message = "a server's own words, never kept";
  r.finish_reason = "stop";
  r.usage.prompt_tokens = 812;
  r.usage.completion_tokens = 9;
  r.first_token = std::chrono::milliseconds(400);
  r.total = std::chrono::milliseconds(900);
  r.attempts = {info("invented-cloud", "invented-model")};
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = id;
  e.chat = std::move(r);
  return e;
}

}  // namespace

TEST_CASE("call files: a request as it went out and its answer as it came, paired by the request's id") {
  const core::CallRecord calls = with_reply(7);
  const json sent = object_of(request_entry(calls, scrub, kBuild, kWhen, 1200, 7, 0, info("invented-cloud", "invented-model"),
                                            body("invented-model", "Where does the road go?")));
  CHECK(sent["request"] == 7);
  CHECK(sent["eldennet"] == "0.1.0-prealpha.3");  // each entry says which build it is from
  CHECK(sent["attempt"] == 1);
  CHECK(sent["t"] == 1200);
  CHECK(sent["purpose"] == proto::to_string(proto::CallPurpose::Reply));
  CHECK(sent["speaker"] == "Old Lamplighter");
  CHECK(sent["provider"] == "invented-cloud");
  CHECK_FALSE(sent.contains("backup"));
  CHECK(sent["body"] == json::parse(body("invented-model", "Where does the road go?")));  // nothing to mask: as sent

  const json came = object_of(reply_entry(calls, scrub, kBuild, kWhen, 2100, ended(7, "Recall: none\nDown to the shore.")));
  CHECK(came["request"] == 7);
  CHECK(came["eldennet"] == "0.1.0-prealpha.3");
  CHECK(came["speaker"] == "Old Lamplighter");
  CHECK(came["content"] == "Recall: none\nDown to the shore.");
  CHECK(came["reasoning"] == "An invented plan.");
  CHECK(came["finish_reason"] == "stop");
  CHECK(came["prompt_tokens"] == 812);
  CHECK(came["first_token_ms"] == 400);
  CHECK_FALSE(came.contains("cached_tokens"));  // not reported: not said
  CHECK_FALSE(came.contains("attempts"));       // one attempt that went well says nothing more
}

TEST_CASE("call files: the entries of a person's own list stand in neither what was sent nor what came back (O285)") {
  core::CallRecord calls;
  core::CallNote note{core::CallNote::What::Sent, 7, 1, 1, "dialogue", "Old Lamplighter", {}};
  note.titles = {"Ask after \"the ford\"", "Lamps"};
  calls.note(note, 1000);
  CHECK(calls.game_titles(7).size() == 2);
  CHECK(calls.game_titles(8).empty());
  CHECK(calls.game_words(7).empty());
  const std::string told = "They can ask of you here: \"Ask after 'the ford'\", \"Lamps\". Lamps burn at the shore.";
  const json sent = object_of(request_entry(calls, scrub, kBuild, kWhen, 1200, 7, 0,
                                            info("invented-cloud", "invented-model"), body("invented-model", told)));
  CHECK(sent["body"]["messages"][1]["content"][0]["text"] ==
        "They can ask of you here: [a line of the game's own, left out], [a line of the game's own, left out]. Lamps "
        "burn at the shore.");
  const std::string answer = "Recall: Ask after 'the ford'\nThe lamps? \"Lamps\", then.";
  const json came = object_of(reply_entry(calls, scrub, kBuild, kWhen, 2100, ended(7, answer)));
  CHECK(came["content"] == "Recall: [a line of the game's own, left out]\nThe lamps? [a line of the game's own, left "
                           "out], then.");
}

TEST_CASE("call files: the game's own lines that a prompt carries stand in neither the entry nor the calls' view") {
  const std::string lines = "The miller's ford is lost. He said \"never again\", and went.";
  core::CallRecord calls;
  calls.note(core::CallNote{core::CallNote::What::Sent, 7, 1, 1, "dialogue", "Old Lamplighter", lines}, 1000);
  calls.note(core::CallNote{core::CallNote::What::Sent, 8, 1, 1, "dialogue", "Old Lamplighter", {}}, 1000);
  CHECK(calls.game_words(7) == lines);
  CHECK(calls.game_words(8).empty());  // the same reply's next request, without them
  CHECK(calls.view().rows.at(0).text.empty());
  const auto entry_of = [&calls](proto::RequestId id, std::string_view line) {
    return request_entry(calls, scrub, kBuild, kWhen, 1200, id, 0, info("invented-cloud", "invented-model"),
                         body("invented-model", line));
  };
  const std::string task =
      "You have this to tell the Tarnished: \"The miller's ford is lost. He said 'never again', and went.\" Answer.";
  json sent = object_of(entry_of(7, task));
  CHECK(sent["body"]["messages"][1]["content"][0]["text"] ==
        "You have this to tell the Tarnished: \"[a line of the game's own, left out]\" Answer.");
  CHECK(sent["body"]["messages"][0]["content"] == "You are an invented lamp-keeper.\nSpeak plainly.");
  CHECK(object_of(entry_of(8, task))["body"] == json::parse(body("invented-model", task)));  // it was told of none
  // Not as they were given (a template that turns them round): the message goes whole.
  const std::string turned = entry_of(7, "Tell this: THE MILLER'S FORD IS LOST.");
  CHECK(turned.find("FORD") == std::string::npos);
  CHECK(object_of(turned)["body"]["messages"][1] ==
        json{{"role", "user"}, {"content", "[a line of the game's own, left out]"}});
  // A body that is no object, or has no messages: nothing of it.
  for (const std::string_view odd : {"The miller's ford is lost.", R"({"prompt": "The miller's ford is lost."})"}) {
    const std::string text = request_entry(calls, scrub, kBuild, kWhen, 1200, 7, 0, info("p", "m"), odd);
    CHECK(text.find("miller") == std::string::npos);
    CHECK(object_of(text)["body"] == "[a line of the game's own, left out]");
  }
}

TEST_CASE("call files: the names read for what was typed stand with the request, masked as it is (Lore's B87)") {
  core::CallRecord calls = with_reply(7);
  const auto entry_now = [&calls] {
    return object_of(request_entry(calls, scrub, kBuild, kWhen, 1200, 7, 0, info("invented-cloud", "invented-model"),
                                   body("invented-model", "Who is malania?")));
  };
  CHECK_FALSE(entry_now().contains("names_read"));
  for (const auto& [typed, name] : {std::pair{"malania", "malenia"}, std::pair{"C:\\Users\\someone", "radahn"}}) {
    calls.note(core::CallNote{core::CallNote::What::NameRead, 7, 1, 1, {}, {}, typed, name}, 1000);
  }
  CHECK(entry_now()["names_read"] == json::array({json{{"typed", "malania"}, {"read_as", "malenia"}},
                                                  json{{"typed", "[path]"}, {"read_as", "radahn"}}}));
  const json came = object_of(reply_entry(calls, scrub, kBuild, kWhen, 2100, ended(7, "Down to the shore.")));
  CHECK_FALSE(came.contains("names_read"));  // said once, beside what was sent
  // A word typed with a slip is told on the page alone (B200).
  calls.note(core::CallNote{core::CallNote::What::WordRead, 7, 1, 1, {}, {}, "mercahnt", "merchant"}, 1000);
  REQUIRE(calls.view().rows[0].words_read.size() == 1);
  CHECK(entry_now().dump().find("mercahnt") == std::string::npos);
}

TEST_CASE("call files: the request's fields stay in their order, the pairing first") {
  const core::CallRecord calls = with_reply(7);
  const std::string text = request_entry(calls, scrub, kBuild, kWhen, 1200, 7, 1, info("invented-cloud", "invented-model"),
                                         body("invented-model", "Where?"));
  CHECK(text.find("\"request\": 7") < text.find("\"attempt\": 2"));
  CHECK(text.find("\"attempt\": 2") < text.find("\"purpose\""));
  CHECK(text.find("\"speaker\"") < text.find("\"body\""));
}

TEST_CASE("call files: whole, however long, where the page would cut") {
  const core::CallRecord calls = with_reply(7);
  std::string line;
  while (line.size() < 2 * proto::kPayloadMessagesMax) line += "A long road, and a lamp at each bend of it. ";
  const json sent = object_of(request_entry(calls, scrub, kBuild, kWhen, 0, 7, 0, info("p", "m"), body("m", line)));
  CHECK(sent["body"]["messages"][1]["content"][0]["text"] == line);
  const json came = object_of(reply_entry(calls, scrub, kBuild, kWhen, 0, ended(7, line)));
  CHECK(came["content"] == line);
}

TEST_CASE("call files: keys, paths, addresses and SteamIDs are masked, the name in a message is not") {
  const core::CallRecord calls = with_reply(7);
  // The SteamID is made of its own prefix and a run of ones.
  const std::string steam = std::string("7656119") + std::string(10, '1');
  const std::string line = "Wren of the Fen says " + std::string(kKey) + " at \\\\nas\\models\\wren.gguf by http://127.0.0.1:8080/v1 as " + steam;
  const std::string text = request_entry(calls, scrub, kBuild, kWhen, 0, 7, 0, info("p", "\\\\nas\\models\\wren.gguf"),
                                         body("\\\\nas\\models\\wren.gguf", line));
  const json sent = object_of(text);
  CHECK(sent["body"]["model"] == std::string(proto::kPathMask));
  CHECK(sent["body"]["messages"][1]["content"][0]["text"] ==
        "Wren of the Fen says [key] at [path] by [address] as [SteamID]");
  const std::string back = reply_entry(calls, scrub, kBuild, kWhen, 0, ended(7, line));
  CHECK(object_of(back)["content"] == "Wren of the Fen says [key] at [path] by [address] as [SteamID]");
  for (const std::string& t : {text, back}) {
    CHECK(t.find(kKey) == std::string::npos);
    CHECK(t.find("nas") == std::string::npos);
    CHECK(t.find("127.0.0.1") == std::string::npos);
    CHECK(t.find(steam) == std::string::npos);
    CHECK(t.find("a server's own words") == std::string::npos);
  }
}

TEST_CASE("call files: a failed answer says each attempt's error, never the server's words") {
  const core::CallRecord calls = with_reply(7);
  proto::LlmEvent e = ended(7, "");
  e.chat->error = proto::ErrorClass::FirstTokenTimeout;
  e.chat->attempts[0].error = proto::ErrorClass::FirstTokenTimeout;
  e.chat->attempts[0].message = "a server's own words, never kept";
  proto::AttemptInfo second = info("invented-home", "invented-small");
  second.error = proto::ErrorClass::Server;
  second.http_status = 503;
  e.chat->attempts.push_back(second);
  const std::string text = reply_entry(calls, scrub, kBuild, kWhen, 0, e);
  const json came = object_of(text);
  CHECK(came["error"] == proto::to_string(proto::ErrorClass::FirstTokenTimeout));
  REQUIRE(came["attempts"].size() == 2);
  CHECK(came["attempts"][1]["provider"] == "invented-home");
  CHECK(came["attempts"][1]["http_status"] == 503);
  CHECK(text.find("server's own words") == std::string::npos);
}

TEST_CASE("call files: a decision's pick, and nothing for what is no request's end") {
  const core::CallRecord calls;  // a call the record has no row of: no purpose, and still an entry
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = 9;
  proto::DecisionPick pick;
  pick.key = "B";
  pick.by = proto::DecidedBy::Model;
  pick.task = "addressee";
  pick.provider = "invented-home";
  pick.model = "invented-small";
  e.pick = pick;
  const json came = object_of(reply_entry(calls, scrub, kBuild, kWhen, 0, e));
  CHECK(came["pick"] == "B");
  CHECK(came["task"] == "addressee");
  CHECK(came["picked_by_rules"] == false);
  CHECK_FALSE(came.contains("purpose"));
  for (const proto::EventKind k : {proto::EventKind::Started, proto::EventKind::Delta, proto::EventKind::Reset}) {
    proto::LlmEvent other;
    other.kind = k;
    other.id = 9;
    other.text = "streamed";
    CHECK(reply_entry(calls, scrub, kBuild, kWhen, 0, other).empty());
  }
  CHECK(reply_entry(calls, scrub, kBuild, kWhen, 0, proto::LlmEvent{}).empty());
}
