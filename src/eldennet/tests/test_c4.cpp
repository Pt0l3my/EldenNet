// C4 for own-initiative lines (c4.hpp): a bark slot's request refused while dormant or gated, and counted; every other
// request left to the core's and the model client's own walls.
#include <doctest.h>

#include "en/shell/c4.hpp"

using namespace en::shell;
namespace proto = en::proto;

namespace {

proto::LlmRequest chat_on(std::string_view slot) {
  proto::ChatRequest c;
  c.slot = std::string(slot);
  return proto::LlmRequest::chat(7, std::move(c));
}

}  // namespace

TEST_CASE("c4: bark_live and bark_pool requests are refused while dormant or gated, and counted") {
  CHECK(bark_slot(proto::kBarkLive));
  CHECK(bark_slot(proto::kBarkPool));
  CHECK(bark_slot(proto::kBarkFight));
  CHECK_FALSE(bark_slot(proto::kDialogue));
  CHECK_FALSE(bark_slot(""));
  BarkRequests c4;
  CHECK(c4.admit(chat_on(proto::kBarkLive), true, false));
  CHECK(c4.sent == 1);
  CHECK_FALSE(c4.admit(chat_on(proto::kBarkLive), true, true));   // dormant (multiplayer)
  CHECK_FALSE(c4.admit(chat_on(proto::kBarkPool), false, false));  // the gate closed
  CHECK(c4.refused == 2);
  CHECK(c4.sent == 1);
  // Not a bark slot's: neither refused nor counted here (the core and the model client keep C4 for them).
  CHECK(c4.admit(chat_on(proto::kDialogue), false, true));
  proto::DecisionCall d;
  d.slot = std::string(proto::kBarkLive);
  CHECK(slot_of(proto::LlmRequest::decision(8, d)) == proto::kBarkLive);
  CHECK_FALSE(c4.admit(proto::LlmRequest::decision(8, d), true, true));
  CHECK(c4.refused == 3);
  CHECK(c4.sent == 1);
}
