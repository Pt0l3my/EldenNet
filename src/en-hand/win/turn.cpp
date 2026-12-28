// Somebody turned to the player while the two talk (O261; hand.hpp). The place is ready and nothing is turned yet: its
// table has no calls, and it never holds anything.
#include <windows.h>

#include "kind.hpp"

namespace en::hand {
namespace {

constinit bool g_stopped = false;

constexpr Turn kTurn{sizeof(Turn), "eldennet-hand kind: turn"};

DWORD tick(std::uint64_t) noexcept { return INFINITE; }
void heard(std::uint64_t) noexcept {}
void stop(std::uint64_t) noexcept { g_stopped = true; }
bool stopped() noexcept { return g_stopped; }

}  // namespace

Kind open_turn(Shared&, Api& api) noexcept {
  api.turn = &kTurn;
  return {&tick, &heard, &stop, &stopped};
}

}  // namespace en::hand
