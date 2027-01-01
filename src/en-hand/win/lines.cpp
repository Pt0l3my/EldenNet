// The game's own lines, held unseen and unheard while EldenNet says them (O267; hand.hpp): en-ledger's held rows. The
// callers leave their orders in the post and take what came of them from there; the file's own thread alone looks at
// the game's memory and writes, under no lock (rows_post.hpp says why).
#include <windows.h>

#include <cstddef>
#include <new>

#include "en/ledger/rows_post.hpp"
#include "kind.hpp"

namespace en::hand {
namespace {

using ledger::No;
using ledger::RowNow;
using ledger::RowPlace;
using ledger::RowsPost;

// From one look at what is held to the next.
constexpr DWORD kLookMs = 25;

constinit Shared* g_shared = nullptr;
constinit RowsPost g_post;                     // under the lock
constinit ledger::RowsWork* g_work = nullptr;  // the file's own thread's

std::uint32_t give(std::uint32_t longest, std::uint32_t shorter) noexcept {
  const Held lock(*g_shared);
  return g_post.give({longest, shorter}) ? 1u : 0u;
}
std::int32_t hold(const RowPlace* row, std::uint32_t sound) noexcept {
  if (row == nullptr) return static_cast<std::int32_t>(No::Unknown);
  const RowPlace copy = *row;
  std::int32_t id = 0;
  {
    const Held lock(*g_shared);
    id = g_post.hold(copy, sound);
  }
  if (id >= 0) SetEvent(g_shared->wake);
  return id;
}
std::int32_t change(std::int32_t id, std::uint32_t sound) noexcept {
  std::int32_t why = 0;
  {
    const Held lock(*g_shared);
    why = g_post.change(id, sound);
  }
  if (why == 0) SetEvent(g_shared->wake);
  return why;
}
void let_go(std::int32_t id) noexcept {
  {
    const Held lock(*g_shared);
    g_post.let_go(id);
  }
  SetEvent(g_shared->wake);
}
std::uint32_t row(std::int32_t id, RowNow* out) noexcept {
  if (out == nullptr) return 0;
  const Held lock(*g_shared);
  *out = g_post.row(id);
  return out->at != RowNow::At::Gone ? 1u : 0u;
}
std::uint32_t told(Lines::Told* out) noexcept {
  if (out == nullptr) return 0;
  const Held lock(*g_shared);
  const RowsPost::Outcome& is = g_post.outcome();
  *out = {is.held, is.count, is.ended};
  return 1;
}

constexpr Lines kLines{sizeof(Lines), "eldennet-hand kind: lines", &give, &hold, &change, &let_go, &row, &told};

DWORD work(std::uint64_t now_us) noexcept {
  static constinit RowsPost::Orders orders;  // the thread's own
  {
    const Held lock(*g_shared);
    orders = g_post.orders();
  }
  const RowsPost::Outcome outcome = g_work->step(orders, now_us);
  const Held lock(*g_shared);
  g_post.give_back(outcome);
  if (outcome.more) return 0;
  return outcome.held != 0 ? kLookMs : INFINITE;
}
void heard(std::uint64_t now_us) noexcept { g_post.heard(now_us); }
void stop(std::uint64_t) noexcept {
  g_post.stop();
  SetEvent(g_shared->wake);
}
bool stopped() noexcept { return g_post.stopped(); }

}  // namespace

Kind open_lines(Shared& shared, Api& api) noexcept {
  alignas(ledger::RowsWork) static std::byte room[sizeof(ledger::RowsWork)];  // never destroyed
  g_shared = &shared;
  g_work = new (room) ledger::RowsWork{shared.memory};
  api.lines = &kLines;
  return {&work, &heard, &stop, &stopped};
}

}  // namespace en::hand
