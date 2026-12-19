#pragma once
// System One (ARCH §11.8; O96, O159): a decision call sent to a `system_one` provider as one typed question rather
// than as chat messages, as TypeSafe's API reference and OpenRouter's describe it (read 2026-12-19; WHY§1344):
// POST base_url + "/systemone" with the model, the call's records as `state` and one named question, answered in one
// JSON body (no stream) with the question's typed answer and its probabilities. The pure parts are here; the
// client sends it (Client::decide), and the call's chat retry and rules stand behind it.
#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/llm/config.hpp"
#include "en/llm/transport.hpp"
#include "en/proto/llm.hpp"

namespace en::llm {

// The question's name in the request and its answer: one question a call.
inline constexpr std::string_view kSystemOneQuestion = "pick";

// The body: the model; the call's records as `state`, an object of name to quoted text (a name that repeats takes
// " (2)", " (3)" and on, so none is lost); and one question named "pick": a `choice` whose criteria are the option
// keys, each with the line code wrote for it, or a yes-or-no question (`noul`), the call's question as its
// instructions. No reasoning switch, no extra body: the protocol takes none.
nlohmann::json build_system_one_body(const en::proto::DecisionCall& call, const std::string& model);

// The request: POST base_url + "/systemone", JSON both ways, the provider's headers and its key as a secret header.
HttpRequest build_system_one_request(const ProviderConfig& provider, const nlohmann::json& body);

// The call's prompt hash, over the typed question (its state and question, not the model): FNV-1a, as the chat
// messages' hash is, so the row says which wording went out without keeping it.
std::string hash_system_one(const nlohmann::json& body);

struct SystemOneAnswer {
  std::optional<std::string> key;  // one of the call's keys; empty when the answer is not one
  bool refused = false;            // the provider declined the question (OpenRouter's `refusal` answer)
  std::vector<en::proto::KeyProbability> probabilities;  // the call's keys only, most likely first
  std::string served_model;        // the response's `model`, which may differ from the alias asked for
  en::proto::Usage usage;          // input and output tokens, and a cost where the response gives one
  std::string problem;             // why no key was read, for the log: never the answer's text
};

// Reads a 200 response's body. A `choice` answer's choice must be one of the call's option keys and a `noul`
// answer's probability is read as yes above one half and no below it (exactly one half is no answer); anything
// else (another question's type, a key not offered, a body that is no such JSON) is a miss, `key` empty.
SystemOneAnswer read_system_one_answer(std::string_view body, const en::proto::DecisionCall& call);

// Where a System One call's chat retry starts (ARCH §11.8's fallback chain): the slot's models after the one that
// took the typed question, within what is left of the slot's total time, its attempts numbered after the first.
struct ChatFrom {
  std::size_t after_model = 0;
  std::chrono::milliseconds total_left{0};
  std::size_t attempts_before = 1;
};

// What the System One attempt came to, when the slot's first usable model is on a system_one provider.
struct SystemOneTry {
  bool ran = false;  // false: the slot's first usable model is a chat provider's, and the call goes as chat
  std::size_t model_index = 0;
  std::string provider;
  std::string model;
  en::proto::ErrorClass error = en::proto::ErrorClass::None;  // None with no key is a miss
  std::string message;
  SystemOneAnswer answer;
  std::string prompt_hash;
  std::chrono::milliseconds latency{0};
  std::chrono::milliseconds total_left{0};  // the slot's total time less the attempt's

  bool ok() const { return error == en::proto::ErrorClass::None && answer.key.has_value(); }
};

}  // namespace en::llm
