// eldennet-hand.dll: its one export, and what its kinds share (hand.hpp, kind.hpp): the lock, and the file's own thread,
// which looks at what each kind holds as often as that kind wants, and puts it back when nobody has called for a while.
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <new>

#include "en/hand/hand.hpp"
#include "en/proto/ffi_guard.hpp"
#include "kind.hpp"

namespace {

using namespace en::hand;
using en::proto::Component;
using en::proto::ffi_guard;

struct State {
  Shared shared;
  std::array<Kind, 2> kinds{};
  std::size_t count = 0;
  Api api;
};
constinit State* g_state = nullptr;

[[noreturn]] void keep_all() noexcept {
  // A wait of one or two ms needs a timer of its own: Windows' usual steps are as long as fifteen.
  const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
  for (;;) {
    DWORD wait = INFINITE;  // with nothing held there is nothing to look at
    for (std::size_t i = 0; i < g_state->count; ++i) {
      const Kind& kind = g_state->kinds[i];
      if (kind.work != nullptr) {
        wait = std::min(wait, kind.work(g_state->shared.now_us()));
      } else {
        const Held lock(g_state->shared);
        wait = std::min(wait, kind.tick(g_state->shared.now_us()));
      }
    }
    LARGE_INTEGER in{};
    in.QuadPart = -10'000 * static_cast<LONGLONG>(wait);  // in steps of 100 ns
    if (wait < 10 && timer != nullptr && SetWaitableTimer(timer, &in, 0, nullptr, nullptr, FALSE) != 0) {
      WaitForSingleObject(timer, 20);
    } else {
      WaitForSingleObject(g_state->shared.wake, wait);
    }
  }
}
DWORD WINAPI keep(void*) noexcept {
  ffi_guard(Component::DllMain, [] { keep_all(); });
  return 0;
}

void api_heard() noexcept {
  const Held lock(g_state->shared);
  for (std::size_t i = 0; i < g_state->count; ++i) g_state->kinds[i].heard(g_state->shared.now_us());
}
void api_stop() noexcept {
  const Held lock(g_state->shared);
  for (std::size_t i = 0; i < g_state->count; ++i) g_state->kinds[i].stop(g_state->shared.now_us());
}
std::uint32_t api_stopped() noexcept {
  const Held lock(g_state->shared);
  for (std::size_t i = 0; i < g_state->count; ++i) {
    if (g_state->kinds[i].stopped()) return 1;
  }
  return 0;
}

void open_kinds(State& state) noexcept {
#if EN_HAND_LINES
  state.kinds[state.count++] = open_lines(state.shared, state.api);
#endif
#if EN_HAND_TURN
  state.kinds[state.count++] = open_turn(state.shared, state.api);
#endif
  state.api.heard = &api_heard;
  state.api.stop = &api_stop;
  state.api.stopped = &api_stopped;
}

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
    state.shared.per_second = per.QuadPart > 0 ? per.QuadPart : 1;
    state.shared.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    open_kinds(state);
    g_state = &state;
    const HANDLE thread = state.shared.wake != nullptr ? CreateThread(nullptr, 0, &keep, nullptr, 0, nullptr) : nullptr;
    if (thread == nullptr) {
      g_state = nullptr;
    } else {
      // The thread that reads the game may meet the lock: whoever holds it here is not to be set aside while it does.
      SetThreadPriority(thread, THREAD_PRIORITY_TIME_CRITICAL);
      CloseHandle(thread);
    }
  }
  const Api* api = g_state != nullptr ? &g_state->api : nullptr;
  ReleaseSRWLockExclusive(&once);
  return api;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) noexcept {
  ffi_guard(Component::DllMain, [&] {
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(self);
  });
  return TRUE;
}
