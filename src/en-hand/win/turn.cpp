// Somebody turned to the player while the two talk (O261; hand.hpp): en-ledger's Turner, one person at a time.
#include <windows.h>

#include <cstddef>
#include <new>

#include "en/ledger/turn.hpp"
#include "kind.hpp"

namespace en::hand {
namespace {

using ledger::No;
using ledger::TurnAsk;
using ledger::TurnTold;

constinit Shared* g_shared = nullptr;
constinit ledger::Turner* g_turner = nullptr;
constinit bool g_stopped = false;

std::int32_t open(const TurnAsk* ask) noexcept {
  if (ask == nullptr) return static_cast<std::int32_t>(No::Unknown);
  const TurnAsk copy = *ask;
  std::int32_t id = 0;
  {
    const Held lock(*g_shared);
    id = g_turner->open(copy, g_shared->now_us());
  }
  if (id >= 0) SetEvent(g_shared->wake);
  return id;
}
void aim(float to) noexcept {
  const Held lock(*g_shared);
  g_turner->aim(to);
}
void back(std::uint32_t now) noexcept {
  const Held lock(*g_shared);
  g_turner->back(now != 0, g_shared->now_us());
}
std::uint32_t open_now() noexcept {
  const Held lock(*g_shared);
  return g_turner->open_now() ? 1u : 0u;
}
std::uint32_t told(std::int32_t id, TurnTold* out) noexcept {
  if (out == nullptr) return 0;
  const Held lock(*g_shared);
  *out = g_turner->told(id);
  return out->copies != 0 ? 1u : 0u;
}

constexpr Turn kTurn{sizeof(Turn), "eldennet-hand kind: turn", &open, &aim, &back, &open_now, &told};

DWORD tick(std::uint64_t now_us) noexcept {
  g_turner->tick(now_us);
  return g_turner->open_now() ? 1 : INFINITE;
}
void heard(std::uint64_t now_us) noexcept { g_turner->heard(now_us); }
void stop(std::uint64_t now_us) noexcept {
  g_turner->stop(now_us);
  g_stopped = true;
}
bool stopped() noexcept { return g_stopped; }

}  // namespace

Kind open_turn(Shared& shared, Api& api) noexcept {
  alignas(ledger::Turner) static std::byte room[sizeof(ledger::Turner)];  // never destroyed
  g_shared = &shared;
  g_turner = new (room) ledger::Turner{shared.memory, ledger::kPlayTurn};
  api.turn = &kTurn;
  return {&tick, &heard, &stop, &stopped};
}

}  // namespace en::hand
