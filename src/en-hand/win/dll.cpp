// eldennet-hand.dll: the held rows of en-ledger over the game's memory, one lock round them, and the file's own thread,
// which looks at what it holds every 25 ms and puts it back when nobody has called for a second (hand.hpp).
#include <windows.h>

#include <cstddef>
#include <new>

#include "en/hand/hand.hpp"
#include "en/ledger/hands.hpp"
#include "en/ledger/rows.hpp"
#include "en/proto/ffi_guard.hpp"

namespace {

using namespace en::hand;
using en::ledger::No;
using en::ledger::RowPlace;
using en::proto::Component;
using en::proto::ffi_guard;

struct State {
  en::ledger::Process memory;
  en::ledger::HeldRows rows{memory};
  SRWLOCK lock = SRWLOCK_INIT;
  HANDLE wake = nullptr;
  std::int64_t per_second = 1;
};
constinit State* g_state = nullptr;

class Held {
 public:
  Held() noexcept { AcquireSRWLockExclusive(&g_state->lock); }
  ~Held() { ReleaseSRWLockExclusive(&g_state->lock); }
  Held(const Held&) = delete;
  Held& operator=(const Held&) = delete;
};

std::uint64_t now_us() noexcept {
  LARGE_INTEGER n{};
  QueryPerformanceCounter(&n);
  const std::int64_t f = g_state->per_second;
  return static_cast<std::uint64_t>(n.QuadPart / f * 1'000'000 + n.QuadPart % f * 1'000'000 / f);
}

[[noreturn]] void keep_rows() noexcept {
  for (;;) {
    std::uint32_t open = 0;
    {
      const Held lock;
      g_state->rows.tick(now_us());
      open = g_state->rows.places().open_count();
    }
    WaitForSingleObject(g_state->wake, open != 0 ? 25 : INFINITE);  // with nothing open there is nothing to look at
  }
}
DWORD WINAPI keep(void*) noexcept {
  ffi_guard(Component::DllMain, [] { keep_rows(); });
  return 0;
}

std::uint32_t api_give(std::uint32_t longest, std::uint32_t shorter) noexcept {
  const Held lock;
  return g_state->rows.give({longest, shorter}) ? 1u : 0u;
}
std::int32_t api_hold(const RowPlace* row, std::uint32_t sound) noexcept {
  if (row == nullptr) return static_cast<std::int32_t>(No::Unknown);
  const RowPlace copy = *row;
  std::int32_t id = 0;
  {
    const Held lock;
    id = g_state->rows.hold(copy, sound, now_us());
  }
  if (id >= 0) SetEvent(g_state->wake);
  return id;
}
std::int32_t api_exchange(std::int32_t id, std::uint32_t sound) noexcept {
  const Held lock;
  return g_state->rows.exchange(id, sound, now_us());
}
void api_let_go(std::int32_t id) noexcept {
  const Held lock;
  g_state->rows.let_go(id, now_us());
}
void api_let_go_all() noexcept {
  const Held lock;
  g_state->rows.let_go_all(now_us());
}
std::uint32_t api_stands(std::int32_t id) noexcept {
  const Held lock;
  return g_state->rows.stands(id) ? 1u : 0u;
}
void api_heard() noexcept {
  const Held lock;
  g_state->rows.heard(now_us());
}
void api_stop() noexcept {
  const Held lock;
  g_state->rows.stop(now_us());
}
std::uint32_t api_stopped() noexcept {
  const Held lock;
  return g_state->rows.stopped() ? 1u : 0u;
}
std::uint32_t api_told(Told* out) noexcept {
  if (out == nullptr) return 0;
  const Held lock;
  *out = {g_state->rows.held(), g_state->rows.count(), g_state->rows.places().ended()};
  return 1;
}

constexpr Api kApi{kAbi,        sizeof(Api), &api_give,  &api_hold, &api_exchange, &api_let_go, &api_let_go_all,
                   &api_stands, &api_heard,  &api_stop, &api_stopped, &api_told};

}  // namespace

// The first call makes the state and the thread, which live as long as the game does: the file is never unloaded.
extern "C" __declspec(dllexport) const en::hand::Api* EldenNetHand_Open(std::uint32_t abi) {
  static SRWLOCK once = SRWLOCK_INIT;
  if (abi != kAbi) return nullptr;
  if (GetModuleHandleW(L"eldennet-trial.dll") != nullptr) return nullptr;  // one writer in one game
  AcquireSRWLockExclusive(&once);
  if (g_state == nullptr) {
    alignas(State) static std::byte room[sizeof(State)];  // never destroyed: it lives as long as the game
    State& state = *new (room) State;
    LARGE_INTEGER per{};
    QueryPerformanceFrequency(&per);
    state.per_second = per.QuadPart > 0 ? per.QuadPart : 1;
    state.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_state = &state;
    const HANDLE thread = state.wake != nullptr ? CreateThread(nullptr, 0, &keep, nullptr, 0, nullptr) : nullptr;
    if (thread == nullptr) {
      g_state = nullptr;
    } else {
      // The thread that reads the game may meet the lock: whoever holds it here is not to be set aside while it does.
      SetThreadPriority(thread, THREAD_PRIORITY_TIME_CRITICAL);
      CloseHandle(thread);
    }
  }
  const Api* api = g_state != nullptr ? &kApi : nullptr;
  ReleaseSRWLockExclusive(&once);
  return api;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) noexcept {
  ffi_guard(Component::DllMain, [&] {
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(self);
  });
  return TRUE;
}
