// eldennet-trial.dll: the ledger over the game's memory, its own thread, and the tester's key (End). Loaded by
// eldennet.dll in the package of the trials alone, for a job whose start file carries --allow-write (O268).
//
// It reads and writes by en-ledger's hands alone (src/en-ledger/win/hands.cpp).
// It does not open beside eldennet-hand.dll, the file that takes a talk over in play.
#include <windows.h>

#include <cstddef>
#include <new>

#include "en/ledger/hands.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/trial/trial.hpp"

namespace {

using namespace en::trial;
using en::proto::Component;
using en::proto::ffi_guard;

struct State {
  en::ledger::Process memory;
  Ledger ledger{memory};
  en::ledger::Turner turner{memory, en::ledger::kTrialTurn};
  en::ledger::Switcher switcher{memory, en::ledger::kTrialSwitch};
  SRWLOCK lock = SRWLOCK_INIT;
  HANDLE wake = nullptr;
  std::int64_t per_second = 1;
};
State* g_state = nullptr;

std::uint64_t now_us() noexcept {
  LARGE_INTEGER t{};
  QueryPerformanceCounter(&t);
  const auto per = g_state->per_second;
  return static_cast<std::uint64_t>(t.QuadPart / per * 1'000'000 + t.QuadPart % per * 1'000'000 / per);
}

class Held {
 public:
  Held() noexcept { AcquireSRWLockExclusive(&g_state->lock); }
  ~Held() { ReleaseSRWLockExclusive(&g_state->lock); }
  Held(const Held&) = delete;
  Held& operator=(const Held&) = delete;
};

// While a look is open, somebody is turned or the compass is away about a thousand times a second, else forty times: the
// rows' and the key's step.
void keep_rows() {
  // The key counts while it is down, and when it was struck and let go since the look before (the low bit; what it holds
  // from before this file was loaded is taken off here).
  (void)GetAsyncKeyState(VK_END);
  const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
  for (;;) {
    bool fast = false;
    {
      const Held held;
      const std::uint64_t now = now_us();
      if ((GetAsyncKeyState(VK_END) & 0x8001) != 0 && !g_state->ledger.stopped()) {
        g_state->ledger.stop(now);
        g_state->turner.stop(now);
        g_state->switcher.stop(now);
      }
      g_state->ledger.tick(now);
      g_state->turner.tick(now);
      g_state->switcher.tick(now);
      fast = g_state->ledger.look_open() || g_state->turner.open_now() || g_state->switcher.open_now();
    }
    LARGE_INTEGER in{};
    in.QuadPart = -10'000;  // a millisecond, in steps of 100 ns
    if (fast && timer != nullptr && SetWaitableTimer(timer, &in, 0, nullptr, nullptr, FALSE) != 0) {
      WaitForSingleObject(timer, 20);
    } else {
      WaitForSingleObject(g_state->wake, fast ? 1 : 25);
    }
  }
}
DWORD WINAPI keep(void*) noexcept {
  ffi_guard(Component::DllMain, [] { keep_rows(); });
  return 0;
}

std::int32_t api_open(const Ask* ask) noexcept {
  if (ask == nullptr) return static_cast<std::int32_t>(No::Unknown);
  const Ask copy = *ask;
  std::int32_t id = 0;
  {
    const Held held;
    id = g_state->ledger.open(copy, now_us());
  }
  if (id >= 0) SetEvent(g_state->wake);
  return id;
}
void api_close(std::int32_t id) noexcept {
  const Held held;
  g_state->ledger.close(id, now_us());
}
void api_close_all() noexcept {
  const Held held;
  const std::uint64_t now = now_us();
  g_state->ledger.close_all(now);
  g_state->turner.back(true, now);
  g_state->switcher.back(now);
}
void api_heard() noexcept {
  const Held held;
  const std::uint64_t now = now_us();
  g_state->ledger.heard(now);
  g_state->turner.heard(now);
  g_state->switcher.heard(now);
}
std::uint32_t api_stopped() noexcept {
  const Held held;
  return g_state->ledger.stopped() ? 1u : 0u;
}
std::uint32_t api_count() noexcept {
  const Held held;
  return g_state->ledger.count();
}
std::uint32_t api_told(std::int32_t id, Told* out) noexcept {
  if (out == nullptr) return 0;
  const Held held;
  if (id < 0 || static_cast<std::uint32_t>(id) >= g_state->ledger.count()) return 0;
  *out = g_state->ledger.told(id);
  return 1;
}

std::uint32_t api_give(std::uint32_t longest, std::uint32_t shorter) noexcept {
  const Held held;
  return g_state->ledger.give({longest, shorter}) ? 1u : 0u;
}

std::int32_t api_turn(const TurnAsk* ask) noexcept {
  if (ask == nullptr) return static_cast<std::int32_t>(No::Unknown);
  const TurnAsk copy = *ask;
  std::int32_t id = 0;
  {
    const Held held;
    id = g_state->turner.open(copy, now_us());
  }
  if (id >= 0) SetEvent(g_state->wake);
  return id;
}
void api_turn_aim(float to) noexcept {
  const Held held;
  g_state->turner.aim(to);
}
void api_turn_back(std::uint32_t now) noexcept {
  const Held held;
  g_state->turner.back(now != 0, now_us());
}
std::uint32_t api_turn_open() noexcept {
  const Held held;
  return g_state->turner.open_now() ? 1u : 0u;
}
std::uint32_t api_turn_told(std::int32_t id, TurnTold* out) noexcept {
  if (out == nullptr) return 0;
  const Held held;
  if (id < 0 || static_cast<std::uint32_t>(id) >= g_state->turner.count()) return 0;
  *out = g_state->turner.told(id);
  return 1;
}

std::int32_t api_switch_off(const SwitchAsk* ask) noexcept {
  if (ask == nullptr) return static_cast<std::int32_t>(No::Unknown);
  const SwitchAsk copy = *ask;
  std::int32_t id = 0;
  {
    const Held held;
    id = g_state->switcher.open(copy, now_us());
  }
  if (id >= 0) SetEvent(g_state->wake);
  return id;
}
void api_switch_back() noexcept {
  const Held held;
  g_state->switcher.back(now_us());
}
std::uint32_t api_switch_open() noexcept {
  const Held held;
  return g_state->switcher.open_now() ? 1u : 0u;
}
std::uint32_t api_switch_told(std::int32_t id, SwitchTold* out) noexcept {
  if (out == nullptr) return 0;
  const Held held;
  if (id < 0 || static_cast<std::uint32_t>(id) >= g_state->switcher.count()) return 0;
  *out = g_state->switcher.told(id);
  return 1;
}

constexpr Api kApi{kAbi,       sizeof(Api),  &api_open,  &api_close, &api_close_all,
                   &api_heard, &api_stopped, &api_count, &api_told,  &api_give,
                   &api_turn,  &api_turn_aim, &api_turn_back, &api_turn_open, &api_turn_told,
                   &api_switch_off, &api_switch_back, &api_switch_open, &api_switch_told};

}  // namespace

// The first call makes the state and the thread, which live as long as the game does: the file is never unloaded.
extern "C" __declspec(dllexport) const en::trial::Api* EldenNetTrial_Open(std::uint32_t abi) {
  static SRWLOCK once = SRWLOCK_INIT;
  if (abi != kAbi) return nullptr;
  if (GetModuleHandleW(L"eldennet-hand.dll") != nullptr) return nullptr;  // two ledgers would undo each other's work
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
