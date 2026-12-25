#pragma once
// C4 for own-initiative lines (DESIGN §1.3's C4, §16.3: its 0 requests widened to bark_live and bark_pool at v0.4): a
// model request on the bark_live or the bark_pool slot is refused by the DLL before it reaches the model client while
// the core is dormant or its gate is closed, and counted. The core sends no request then (Outputs::requests is cleared
// while AI is not allowed), and the model client ends one at once without sending it (GateClosed): this is a third
// wall of our own, and its counters are what the fake game's online case reads. Pure, so every build tests it.
#include <cstdint>
#include <string_view>

#include "en/proto/llm.hpp"

namespace en::shell {

// Whether a slot is one of the own-initiative lines' (bark_live, bark_fight, bark_pool).
[[nodiscard]] bool bark_slot(std::string_view slot) noexcept;
// The request's slot (a chat request's or a decision call's).
[[nodiscard]] std::string_view slot_of(const proto::LlmRequest& r) noexcept;

// The bark slots' requests the DLL saw: sent on to the model client, and refused while dormant or gated.
struct BarkRequests {
  std::uint64_t sent = 0;
  std::uint64_t refused = 0;
  // Whether `r` may go on: false for a bark slot's request while `dormant` or the gate is closed, counted either way
  // for a bark slot's request.
  bool admit(const proto::LlmRequest& r, bool gate_open, bool dormant) noexcept;
};

}  // namespace en::shell
