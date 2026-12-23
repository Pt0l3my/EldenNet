#pragma once
// The speed test of a cloud preset's models (O88, O229; ARCH §11.4; DESIGN §1.4): real prompts sent as the game sends
// them, one after another on their slots, and nothing but times and counts kept of the answers. The sending is the
// caller's (a function), so the whole of it is tested without a provider.
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/llm/client.hpp"
#include "en/llm/config.hpp"
#include "en/llm/message.hpp"
#include "en/llm/secret.hpp"

namespace en::tools {

// What the design asks of the two jobs a player waits for (DESIGN §1.4): a middle value, and one that 9 calls in 10
// stay within (O128). Of a reply, its first page, for which its first full sentence stands here; of the answer to a
// shout, the whole line, and the first word within its slot's first-token time (ARCH §11.4).
inline constexpr std::int64_t kPageMedianMs = 1600;
inline constexpr std::int64_t kPageLateMs = 3000;
inline constexpr std::int64_t kShoutMedianMs = 1500;
inline constexpr std::int64_t kShoutLateMs = 2500;
inline constexpr std::int64_t kShoutFirstMs = 1500;
inline constexpr std::size_t kSpeedCountMax = 40;  // calls a slot

struct SpeedItem {
  std::string slot;  // `dialogue` or `bark_live`
  en::llm::ChatRequest request;
};

// `count` items of a jobpack that `eval --jobpack` wrote (eval_x1.hpp), evenly spread over it, as requests on `slot`
// with the pack's own sampling: X1's for the replies, Q9's for the shouts. Throws std::runtime_error with what is
// wrong, never the pack's text.
[[nodiscard]] std::vector<SpeedItem> speed_items(const nlohmann::json& jobpack, std::string_view slot,
                                                 std::size_t count);

// One call, as numbers: nothing of the prompt or the answer. A time that never came is -1.
struct SpeedCall {
  std::string slot;
  std::string model;  // the one that answered, or that failed last
  en::llm::ErrorClass error = en::llm::ErrorClass::None;
  int http_status = 0;
  std::int64_t first_ms = -1;     // to the first word
  std::int64_t sentence_ms = -1;  // to the end of the first sentence, or of a reply that is one
  std::int64_t total_ms = 0;
  int tokens_in = -1;
  int tokens_cached = -1;
  int tokens_out = -1;
  bool second_sent = false;  // the slot's other model was asked too
  bool second_won = false;   // and its answer is the one kept

  friend bool operator==(const SpeedCall&, const SpeedCall&) = default;
};

// Watches a reply stream for the end of its first sentence. `now_ms` counts from the request's start.
class SentenceClock final : public en::llm::StreamSink {
 public:
  explicit SentenceClock(std::function<std::int64_t()> now_ms) : now_ms_(std::move(now_ms)) {}
  void on_delta(std::string_view text) override;
  void on_reset() override;
  [[nodiscard]] std::int64_t sentence_ms() const noexcept { return at_; }

 private:
  std::function<std::int64_t()> now_ms_;
  std::int64_t at_ = -1;
  bool words_ = false;  // a letter or digit came
  bool stop_ = false;   // a full stop, question or exclamation mark was the last thing but closing marks
};

using SpeedSend = std::function<en::llm::ChatResult(const en::llm::ChatRequest&, en::llm::StreamSink*)>;

// One item sent, and what it took.
[[nodiscard]] SpeedCall speed_call(const SpeedItem& item, const SpeedSend& send,
                                   const std::function<std::int64_t()>& now_ms);

// A call after which the rest would fail the same way: no key or a refused one, or a request the provider won't take.
[[nodiscard]] bool speed_stops(const SpeedCall& call) noexcept;

// Over every call of a slot: one that brought no answer stands after all the others, and a rank that falls on it is -1.
struct SpeedSummary {
  std::string slot;
  std::size_t calls = 0;
  std::size_t answered = 0;
  std::size_t second_sent = 0;
  std::size_t second_won = 0;
  std::int64_t first_median = -1;
  std::int64_t first_late = -1;   // 9 calls in 10 were this fast or faster
  std::int64_t shown_median = -1;  // what the player reads first: a reply's first sentence, a shout's whole answer
  std::int64_t shown_late = -1;
  bool meets = false;  // the slot's aims above

  friend bool operator==(const SpeedSummary&, const SpeedSummary&) = default;
};

// By slot, in the calls' own order.
[[nodiscard]] std::vector<SpeedSummary> summarise(std::span<const SpeedCall> calls);

// For people, plain ASCII, one line a slot and its verdict; and the report file, numbers and names of models alone.
[[nodiscard]] std::string speed_text(std::span<const SpeedSummary> summaries);
[[nodiscard]] nlohmann::json speed_report(std::span<const SpeedCall> calls, std::string_view engine_version,
                                          std::string_view preset);

// The configuration of a preset of `models_text` on its own, with no file of the player's: its providers as the
// AI pages would add them, each with the key `key_of` gives for its name. Throws en::llm::ConfigError.
[[nodiscard]] en::llm::Config speed_config(std::string_view models_text, std::string_view preset,
                                           const std::function<en::llm::Secret(const std::string&)>& key_of);

}  // namespace en::tools
