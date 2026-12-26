// SPDX-License-Identifier: MIT
// --usage-every N (a long play's cases): one `usage` line every N frames of what this process holds, so that a run of
// hours shows what grows: its private memory, its handles and threads, the process heap in use (every module with a
// static CRT allocates there: EldenNet's DLL and GraceUI's among them), and, since the line before, the frames' times
// and the processor's time. Counts alone; no name, no address.
#include "program.hpp"

#include <psapi.h>
#include <tlhelp32.h>

namespace fakegame {
namespace {

std::uint32_t thread_count() {
  const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
  if (all == INVALID_HANDLE_VALUE) return 0;
  THREADENTRY32 t{};
  t.dwSize = sizeof t;
  std::uint32_t n = 0;
  for (BOOL more = Thread32First(all, &t); more != 0; more = Thread32Next(all, &t)) {
    n += t.th32OwnerProcessID == GetCurrentProcessId() ? 1u : 0u;
  }
  CloseHandle(all);
  return n;
}

// Windows says how many; Wine 9 says none, so there each value a handle could have is asked after, until 1,024 in a row
// are no handle (a handle's values are multiples of four, given lowest first).
std::uint32_t handle_count() {
  DWORD said = 0;
  if (GetProcessHandleCount(GetCurrentProcess(), &said) != 0 && said != 0) return said;
  std::uint32_t n = 0;
  for (std::uintptr_t i = 1, none = 0; none < 1024; ++i) {
    DWORD flags = 0;
    // SAFETY: a number tried as a handle: the call answers whether it is one, and reads nothing through it.
    const bool is = GetHandleInformation(reinterpret_cast<HANDLE>(i * 4), &flags) != 0;
    n += is ? 1u : 0u;
    none = is ? 0 : none + 1;
  }
  return n;
}

// The bytes in use in the process heap, walked with the heap held: a frame's time or more, so only as often as asked.
std::uint64_t heap_bytes() {
  std::uint64_t bytes = 0;
  const HANDLE heap = GetProcessHeap();
  if (heap == nullptr || HeapLock(heap) == 0) return 0;
  PROCESS_HEAP_ENTRY e{};
  while (HeapWalk(heap, &e) != 0) {
    if ((e.wFlags & PROCESS_HEAP_ENTRY_BUSY) != 0) bytes += e.cbData;
  }
  HeapUnlock(heap);
  return bytes;
}

std::uint64_t cpu_ms() {
  FILETIME made{}, ended{}, kernel{}, user{};
  if (GetProcessTimes(GetCurrentProcess(), &made, &ended, &kernel, &user) == 0) return 0;
  const auto of = [](const FILETIME& t) {
    return (static_cast<std::uint64_t>(t.dwHighDateTime) << 32 | t.dwLowDateTime) / 10'000;
  };
  return of(kernel) + of(user);
}

}  // namespace

void usage_frame(std::uint64_t frame, double frame_ms, bool by_hand) {
  static double sum_ms = 0.0, max_ms = 0.0;
  static std::uint64_t frames = 0, cpu_before = 0;
  const Options& o = options();
  if (o.usage_every == 0) return;
  if (!by_hand) {
    sum_ms += frame_ms;
    max_ms = frame_ms > max_ms ? frame_ms : max_ms;
    ++frames;
  }
  if (frame % o.usage_every != 0) return;
  PROCESS_MEMORY_COUNTERS_EX m{};
  m.cb = sizeof m;
  // SAFETY: PROCESS_MEMORY_COUNTERS_EX begins with PROCESS_MEMORY_COUNTERS, as the function's page says to pass it.
  (void)GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m);
  const std::uint64_t cpu = cpu_ms();
  status("usage frame=%llu private_kb=%llu heap_kb=%llu handles=%u threads=%u ms_mean=%.2f ms_max=%.1f cpu_ms=%llu",
         static_cast<unsigned long long>(frame), static_cast<unsigned long long>(m.PrivateUsage / 1024),
         static_cast<unsigned long long>(heap_bytes() / 1024), handle_count(), thread_count(),
         frames != 0 ? sum_ms / static_cast<double>(frames) : 0.0, max_ms, static_cast<unsigned long long>(cpu - cpu_before));
  status_flush();
  blocks_round(frame);
  sum_ms = max_ms = 0.0;
  frames = 0;
  cpu_before = cpu;
}

}  // namespace fakegame
