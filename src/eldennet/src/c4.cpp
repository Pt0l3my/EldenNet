// C4 for own-initiative lines (c4.hpp).
#include "en/shell/c4.hpp"

#include <variant>

namespace en::shell {

bool bark_slot(std::string_view slot) noexcept { 
  return slot == proto::kBarkLive || slot == proto::kBarkFight || slot == proto::kBarkPool;
 }

std::string_view slot_of(const proto::LlmRequest& r) noexcept {
  if (const auto* chat = std::get_if<proto::ChatRequest>(&r.body)) return chat->slot;
  if (const auto* call = std::get_if<proto::DecisionCall>(&r.body)) return call->slot;
  return {};
}

bool BarkRequests::admit(const proto::LlmRequest& r, bool gate_open, bool dormant) noexcept {
  if (!bark_slot(slot_of(r))) return true;
  if (!gate_open || dormant) {
    ++refused;
    return false;
  }
  ++sent;
  return true;
}

}  // namespace en::shell
