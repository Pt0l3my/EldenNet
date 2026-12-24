#pragma once
// AI › Payloads' keeping (PAGES §4.6.2; O183 to O187; en-proto's payloads.hpp), portable and tested on Linux: each
// model call's requests exactly as they went out and its answers exactly as they came back, for the calls the model
// calls' record keeps, joined to its rows. The DLL keeps one on T6, always (not only with Developer views), and feeds
// it from ai.cpp: each attempt's body the model client sent (en-llm's SentBody, its own serialised JSON), each event of
// the client's, then the record, once its events are in (sync). Nothing here is written anywhere: a payload goes when
// its row leaves the record (kCallsKept, or kCallsKeptDeveloper with debug.panel), all of them at a forget (clear), and
// everything when the game closes (PV4). The calls' two files are callfiles.hpp's (O240), from the same bodies and ends.
//
// - **Sent**: the first attempt's messages in order, each with its role and its text (a message sent as parts is its
//   parts joined, as en-llm joins them: every attempt carries the same words), and each attempt's other fields of the
//   body (model, temperature, max_tokens, stop, response_format, reasoning, stream, ...), a string as itself and
//   anything else as compact JSON, with the provider that took it. A model id shaped like a path is kPathMask (PV5).
// - **Received**: what streamed so far while the request runs, then the content exactly as it came (en-llm's raw text:
//   its <think> sections, its Recall line and all the speech pipeline later removed), the reasoning the provider sent
//   beside it, the finish reason, the tokens, the times, and each attempt's error class and HTTP status. Never the
//   result's message (a server's own words), a header or a base URL: none is taken.
// - **Keys**: every text goes through the DLL's scrub first, which puts kKeyMask for each configured key's value.
//   Nothing else is masked here: not the Tarnished's name (the owner's word: payloads are seen whole); en-overlay masks
//   the shapes of paths, local addresses and SteamIDs as it publishes.
// - **Bounds**: a request's messages to kPayloadMessagesMax, its response (content first, then reasoning) to
//   kPayloadResponseMax, an attempt's parameters to kPayloadParamsMax, kPayloadAttemptsMax attempts and
//   kPayloadRequestsMax requests a call, each cut at a character's start and the bytes left out counted; requests not
//   joined to a row yet, kPayloadPendingMax.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>

#include "en/core/calls.hpp"
#include "en/proto/llm.hpp"
#include "en/proto/payloads.hpp"

namespace en::shell {

// What a text goes through before it is kept (the DLL's: each configured key's value, kKeyMask in its place).
using PayloadScrub = std::function<std::string(std::string_view)>;

class Payloads {
 public:
  void set_scrub(PayloadScrub scrub) { scrub_ = std::move(scrub); }
  // Everything kept, gone (Forget this NPC, Forget this journey): the calls of the rows `calls` holds now stay out of
  // the view for good, and what still comes for their requests is not kept.
  void clear(const core::CallRecord& calls);

  // T6: an attempt's body as it went out (en-llm's SentBody): `attempt` is its place among its request's attempts.
  void body(proto::RequestId id, std::size_t attempt, const proto::AttemptInfo& info, std::string_view body);
  // T6: an event of the model client's: Delta and Reset (what streams), Ended (the answer); others change nothing.
  void event(const proto::LlmEvent& e);
  // T6, after the record has taken the same events: the payloads joined to its rows (newest first), those of rows it
  // no longer keeps gone, what streamed scrubbed into the view, and the view's revisions moved where anything changed.
  void sync(const core::CallRecord& calls);

  [[nodiscard]] const proto::PayloadsView& view() const noexcept { return view_; }
  // Requests kept and not joined to a row yet (the tests').
  [[nodiscard]] std::size_t pending() const noexcept { return pending_.size(); }

 private:
  [[nodiscard]] std::string scrubbed(std::string_view text) const;
  [[nodiscard]] proto::PayloadRequest* find(proto::RequestId id);
  // The request, found or kept pending when there is room; nullptr when not kept (a forgotten row's, no room).
  [[nodiscard]] proto::PayloadRequest* take(proto::RequestId id);
  void sent(proto::PayloadRequest& r, std::size_t attempt, const proto::AttemptInfo& info, std::string_view body);
  void ended(proto::PayloadRequest& r, const proto::LlmEvent& e);
  void set_response(proto::PayloadRequest& r, std::string_view content, std::string_view reasoning) const;

  PayloadScrub scrub_;
  proto::PayloadsView view_;
  std::map<proto::RequestId, proto::PayloadRequest> pending_;  // kept before their row is known
  std::map<proto::RequestId, std::string> streams_;  // what streamed so far, before its scrub, while a request runs
  std::set<proto::RequestId> dirty_;  // requests changed since the last sync
  std::uint64_t forgotten_ = 0;  // rows up to this id were forgotten (clear): never shown again
  std::optional<std::uint64_t> record_;  // the record's revision at the last sync: nothing to do while it stands
  std::uint64_t revision_ = 0;   // the last revision given, to a call or to the view
};

}  // namespace en::shell
