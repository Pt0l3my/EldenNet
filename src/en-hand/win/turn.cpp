// Somebody turned to the player while the two talk (O261; hand.hpp): en-ledger's Turner, one person at a time. The
// callers leave their orders in the post and take what came of them from there; the file's own thread alone looks at
// the game's memory and writes, under no lock (turn_post.hpp says why).
#include <windows.h>

#include <cstddef>
#include <new>

#include "en/ledger/turn_post.hpp"
#include "kind.hpp"

namespace en::hand {
namespace {

using ledger::No;
using ledger::TurnAsk;
using ledger::TurnPost;
using ledger::TurnTold;

// From one step to the next, while somebody is held: each takes up to some 5 ms of its own besides, in a game.
constexpr DWORD kStepMs = 4;

constinit Shared* g_shared = nullptr;
constinit TurnPost g_post;                     // under the lock
constinit ledger::TurnWork* g_work = nullptr;  // the file's own thread's

std::int32_t open(const TurnAsk* ask) noexcept {
  if (ask == nullptr) return static_cast<std::int32_t>(No::Unknown);
  const TurnAsk copy = *ask;
  std::int32_t id = 0;
  {
    const Held lock(*g_shared);
    id = g_post.open(copy);
  }
  if (id >= 0) SetEvent(g_shared->wake);
  return id;
}
std::int32_t refused(std::int32_t id) noexcept {
  const Held lock(*g_shared);
  return g_post.refused(id);
}
void aim(float to) noexcept {
  const Held lock(*g_shared);
  g_post.aim(to);
}
void back(std::uint32_t now) noexcept {
  const Held lock(*g_shared);
  g_post.back(now != 0);
}
std::uint32_t open_now() noexcept {
  const Held lock(*g_shared);
  return g_post.open_now() ? 1u : 0u;
}
std::uint32_t told(std::int32_t id, TurnTold* out) noexcept {
  if (out == nullptr) return 0;
  const Held lock(*g_shared);
  *out = g_post.told(id);
  return out->copies != 0 ? 1u : 0u;
}

constexpr Turn kTurn{sizeof(Turn), "eldennet-hand kind: turn", &open, &refused, &aim, &back, &open_now, &told};

DWORD work(std::uint64_t now_us) noexcept {
  TurnPost::Orders orders;
  {
    const Held lock(*g_shared);
    orders = g_post.take();
  }
  const TurnPost::Outcome outcome = g_work->step(orders, now_us);
  const Held lock(*g_shared);
  g_post.give(outcome);
  return g_post.open_now() ? kStepMs : INFINITE;
}
void heard(std::uint64_t now_us) noexcept { g_post.heard(now_us); }
void stop(std::uint64_t) noexcept {
  g_post.stop();
  SetEvent(g_shared->wake);
}
bool stopped() noexcept { return g_post.stopped(); }

}  // namespace

Kind open_turn(Shared& shared, Api& api) noexcept {
  alignas(ledger::TurnWork) static std::byte room[sizeof(ledger::TurnWork)];  // never destroyed
  g_shared = &shared;
  g_work = new (room) ledger::TurnWork{shared.memory, ledger::kPlayTurn};
  api.turn = &kTurn;
  return {nullptr, &work, &heard, &stop, &stopped};
}

}  // namespace en::hand
