// eldennet-trial.dll: the ledger over the game's memory, its own thread, and the tester's key (End). Loaded by
// eldennet.dll in the package of the trials alone, for a job whose start file carries --allow-write (O268).
//
// Reading and writing go through the system's own calls on this very process, which answer with a failure where the
// memory is not there, instead of ending the game.
#include <windows.h>

#include <cstddef>
#include <new>

#include "en/proto/ffi_guard.hpp"
#include "en/trial/trial.hpp"

namespace {

using namespace en::trial;
using en::proto::Component;
using en::proto::ffi_guard;

// SAFETY: an address as a number and back, for the system's own calls alone (VirtualQuery, ReadProcessMemory and
// WriteProcessMemory), which check it themselves: nothing here reads or writes through the pointer.
const void* place(std::uint64_t address) noexcept {
  return reinterpret_cast<const void*>(static_cast<std::uintptr_t>(address));
}
void* own_place(std::uint64_t address) noexcept { return reinterpret_cast<void*>(static_cast<std::uintptr_t>(address)); }
std::uint64_t number(const void* at) noexcept {
  return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(at));
}

class Process final : public Memory {
 public:
  bool plain(std::uint64_t address, std::uint32_t size) noexcept override {
    MEMORY_BASIC_INFORMATION m{};
    if (VirtualQuery(place(address), &m, sizeof m) == 0 || m.State != MEM_COMMIT || m.Type != MEM_PRIVATE ||
        m.Protect != PAGE_READWRITE) {
      return false;
    }
    const auto from = number(m.BaseAddress);
    return address >= from && address + size <= from + m.RegionSize;
  }
  bool read(std::uint64_t address, std::uint32_t size, std::uint64_t& value) noexcept override {
    std::uint64_t v = 0;
    SIZE_T n = 0;
    if (size > sizeof v || ReadProcessMemory(GetCurrentProcess(), place(address), &v, size, &n) == 0 || n != size) {
      return false;
    }
    value = v;
    return true;
  }
  bool write(std::uint64_t address, std::uint32_t size, std::uint64_t value) noexcept override {
    SIZE_T n = 0;
    return size <= sizeof value && WriteProcessMemory(GetCurrentProcess(), own_place(address), &value, size, &n) != 0 &&
           n == size;
  }
};

struct State {
  Process memory;
  Ledger ledger{memory};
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

// While a look is open about a thousand times a second, else forty times: the rows' and the key's step.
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
      if ((GetAsyncKeyState(VK_END) & 0x8001) != 0 && !g_state->ledger.stopped()) g_state->ledger.stop(now);
      g_state->ledger.tick(now);
      fast = g_state->ledger.look_open();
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
  g_state->ledger.close_all(now_us());
}
void api_heard() noexcept {
  const Held held;
  g_state->ledger.heard(now_us());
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

constexpr Api kApi{kAbi,       sizeof(Api),  &api_open,  &api_close, &api_close_all,
                   &api_heard, &api_stopped, &api_count, &api_told,  &api_give};

}  // namespace

// The first call makes the state and the thread, which live as long as the game does: the file is never unloaded.
extern "C" __declspec(dllexport) const en::trial::Api* EldenNetTrial_Open(std::uint32_t abi) {
  static SRWLOCK once = SRWLOCK_INIT;
  if (abi != kAbi) return nullptr;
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
