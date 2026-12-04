#pragma once
// AI › Payloads (PAGES §4.6.2's Requests and its payloads, by the owner's O183 to O187 and their Later notes; proposal
// 0007 §9; roadmap S13.2.k): each model call's request exactly as it was sent and its response exactly as it came back,
// for the calls the model calls' record keeps (calls.hpp: kCallsKept, kCallsKeptDeveloper with debug.panel), in plain
// data that en-overlay's space publishes on `payloads` and `payload/<row>` (it links no en-shell, ARCH §2.3). The DLL
// keeps it on T6 (en-shell's payloads.hpp), in memory alone: a payload goes when its call's row leaves the record, all
// of them at a forget and when the game closes, and nothing of it is ever written, logged, recorded, reported, traced
// or searched (PV4).
//
// Invariant 1's one exception (PAGES §3, SP1, by the owner's word): the prompt as sent and the model's whole text, its
// reasoning and every part the speech pipeline later removed included, the Tarnished's name too, shown to every player
// in both views with no gate. What is never in it (PV2, PV5): a configured key's value (the DLL masks it, kKeyMask,
// wherever it appears), a base URL, a server's own message, the request's headers, and a model id shaped like a path
// (shown_model; kPathMask in its place); en-overlay masks a word shaped like a path or a local address and a SteamID's
// shape as it publishes.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/calls.hpp"
#include "en/proto/llm.hpp"

namespace en::proto {

inline constexpr std::size_t kPayloadMessagesMax = 64 * 1024;  // bytes of one request's messages, in all
inline constexpr std::size_t kPayloadResponseMax = 64 * 1024;  // bytes of one response: its content, then its reasoning
inline constexpr std::size_t kPayloadParamsMax = 8 * 1024;     // bytes of one attempt's parameters' values, in all
inline constexpr std::size_t kPayloadAttemptsMax = 4;          // attempts kept of one request (the rest counted)
inline constexpr std::size_t kPayloadRequestsMax = 2;          // requests kept of one call (a reply has two at most)
inline constexpr std::size_t kPayloadPendingMax = 16;          // requests kept before their call's row is known

// What stands in a text for what is never shown (PV2, PV5): visibly, so that a reader knows something was there.
inline constexpr std::string_view kKeyMask = "[key]";
inline constexpr std::string_view kPathMask = "[path]";
inline constexpr std::string_view kAddressMask = "[address]";
inline constexpr std::string_view kSteamIdMask = "[SteamID]";

// One field of the request's body other than its messages, as the body carried it: its name, and its value written
// out (a string as itself, anything else as compact JSON), cut within kPayloadParamsMax.
struct PayloadParam {
  std::string name;   // "max_tokens", "temperature", "stop", "response_format", ...
  std::string value;  // "180", "0.8", ["\n\n","Tarnished:"], ...

  friend bool operator==(const PayloadParam&, const PayloadParam&) = default;
};

// One message of the request, in its order: its role and its text, its parts joined as sent, nothing trimmed.
struct PayloadMessage {
  std::string role;  // "system", "user", "assistant", as the body named it
  std::string text;

  friend bool operator==(const PayloadMessage&, const PayloadMessage&) = default;
};

// One attempt of a request (the request itself, a retry, the fallback or a backup): the provider that took it and
// its body's parameters. Every attempt carries the same messages, the first's.
struct PayloadAttempt {
  std::string provider;  // a providers.toml id
  std::string model;     // as the configuration names it; kPathMask when it looks like a path (PV5)
  bool backup = false;
  bool stripped = false;  // sent without the optional fields (a retry after a BadRequest)
  bool minimal_effort = false;
  std::vector<PayloadParam> params;  // the body's fields but its messages, in the body's order
  std::size_t params_cut = 0;        // bytes of their values left out past kPayloadParamsMax
  ErrorClass error = ErrorClass::None;  // how it ended, once its request ended
  int http_status = 0;

  friend bool operator==(const PayloadAttempt&, const PayloadAttempt&) = default;
};

// One request of a call: what was sent and what came back.
struct PayloadRequest {
  RequestId id = 0;
  // Sent: its first attempt's messages, and each attempt's parameters.
  bool sent = false;  // a body went out
  std::vector<PayloadMessage> messages;
  std::size_t messages_cut = 0;  // bytes left out past kPayloadMessagesMax (the messages after the cut whole)
  std::vector<PayloadAttempt> attempts;
  std::size_t attempts_cut = 0;  // attempts past kPayloadAttemptsMax, counted alone
  // Received: what streamed so far, then the content exactly as it came, its <think> sections and Recall line and all
  // the speech pipeline later removed included, and the reasoning the provider sent beside it.
  bool ended = false;
  std::string content;
  std::string reasoning;
  std::size_t response_cut = 0;  // bytes of the content and the reasoning left out past kPayloadResponseMax
  std::string finish;            // the provider's finish reason
  std::string served_model;      // as the provider named it; empty when it looks like a path (PV5)
  ErrorClass error = ErrorClass::None;
  int http_status = 0;           // the last attempt's that had one, with the error
  std::int32_t tokens_in = -1;   // as reported; -1: not reported
  std::int32_t tokens_out = -1;
  std::int32_t tokens_cached = -1;
  std::int64_t first_token_ms = -1;  // from the request's start; -1: no words came
  std::int64_t total_ms = -1;        // -1 while it waits

  friend bool operator==(const PayloadRequest&, const PayloadRequest&) = default;
};

// One call of the record that keeps a payload: its row's words, and its requests in order (a reply's regeneration
// after a lint hit is its second).
struct PayloadCall {
  std::uint64_t row = 0;       // the calls record's row id (CallRow::id), the member's key
  std::uint64_t revision = 0;  // changes whenever anything of this call does
  std::uint64_t at_ms = 0;     // when it was sent, since T1's start
  std::string slot;
  CallPurpose purpose = CallPurpose::Reply;
  std::string speaker;  // as shown (SP3), or a type label; empty when nobody speaks
  std::string provider;
  std::string model;    // as the configuration names it; empty when it looks like a path (PV5)
  CallOutcome outcome = CallOutcome::Waiting;
  std::vector<PayloadRequest> requests;
  std::size_t requests_cut = 0;  // its requests past kPayloadRequestsMax, counted alone

  friend bool operator==(const PayloadCall&, const PayloadCall&) = default;
};

struct PayloadsView {
  std::uint64_t revision = 0;     // changes whenever anything below does
  std::vector<PayloadCall> calls;  // newest first, as the record's rows, those with a payload alone

  [[nodiscard]] const PayloadCall* find(std::uint64_t row) const noexcept {
    for (const PayloadCall& c : calls) {
      if (c.row == row) return &c;
    }
    return nullptr;
  }

  friend bool operator==(const PayloadsView&, const PayloadsView&) = default;
};

// A request's label on the page, by its place in its call: "First request", "Regeneration", then "Request 3".
[[nodiscard]] std::string request_words(std::size_t index);

}  // namespace en::proto
