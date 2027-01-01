// The game's own lines, held unseen and unheard while EldenNet says them (O267; hand.hpp): en-ledger's held rows.
#include <windows.h>

#include <cstddef>
#include <new>

#include "en/ledger/rows.hpp"
#include "kind.hpp"

namespace en::hand {
namespace {

using ledger::No;
using ledger::RowPlace;

constinit Shared* g_shared = nullptr;
constinit ledger::HeldRows* g_rows = nullptr;

std::uint32_t give(std::uint32_t longest, std::uint32_t shorter) noexcept {
  const Held lock(*g_shared);
  return g_rows->give({longest, shorter}) ? 1u : 0u;
}
std::int32_t hold(const RowPlace* row, std::uint32_t sound) noexcept {
  if (row == nullptr) return static_cast<std::int32_t>(No::Unknown);
  const RowPlace copy = *row;
  std::int32_t id = 0;
  {
    const Held lock(*g_shared);
    id = g_rows->hold(copy, sound, g_shared->now_us());
  }
  if (id >= 0) SetEvent(g_shared->wake);
  return id;
}
std::int32_t exchange(std::int32_t id, std::uint32_t sound) noexcept {
  const Held lock(*g_shared);
  return g_rows->exchange(id, sound, g_shared->now_us());
}
void let_go(std::int32_t id) noexcept {
  const Held lock(*g_shared);
  g_rows->let_go(id, g_shared->now_us());
}
void let_go_all() noexcept {
  const Held lock(*g_shared);
  g_rows->let_go_all(g_shared->now_us());
}
std::uint32_t stands(std::int32_t id) noexcept {
  const Held lock(*g_shared);
  return g_rows->stands(id) ? 1u : 0u;
}
std::uint32_t told(Lines::Told* out) noexcept {
  if (out == nullptr) return 0;
  const Held lock(*g_shared);
  *out = {g_rows->held(), g_rows->count(), g_rows->places().ended()};
  return 1;
}

constexpr Lines kLines{sizeof(Lines), "eldennet-hand kind: lines", &give, &hold, &exchange, &let_go, &let_go_all,
                       &stands, &told};

DWORD tick(std::uint64_t now_us) noexcept {
  g_rows->tick(now_us);
  return g_rows->places().open_count() != 0 ? 25 : INFINITE;
}
void heard(std::uint64_t now_us) noexcept { g_rows->heard(now_us); }
void stop(std::uint64_t now_us) noexcept { g_rows->stop(now_us); }
bool stopped() noexcept { return g_rows->stopped(); }

}  // namespace

Kind open_lines(Shared& shared, Api& api) noexcept {
  alignas(ledger::HeldRows) static std::byte room[sizeof(ledger::HeldRows)];  // never destroyed
  g_shared = &shared;
  g_rows = new (room) ledger::HeldRows{shared.memory};
  api.lines = &kLines;
  return {&tick, nullptr, &heard, &stop, &stopped};
}

}  // namespace en::hand
