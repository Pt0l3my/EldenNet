// Reading and writing go through the system's own calls on this very process, which answer with a failure where the
// memory is not there, instead of ending the game.
#include "en/ledger/hands.hpp"

#include <windows.h>

#include <cstddef>

namespace en::ledger {

namespace {

// SAFETY: an address as a number and back, for the system's own calls alone (VirtualQuery, ReadProcessMemory and
// WriteProcessMemory), which check it themselves: nothing here reads or writes through the pointer.
const void* place(std::uint64_t address) noexcept {
  return reinterpret_cast<const void*>(static_cast<std::uintptr_t>(address));
}
void* own_place(std::uint64_t address) noexcept { return reinterpret_cast<void*>(static_cast<std::uintptr_t>(address)); }
std::uint64_t number(const void* at) noexcept {
  return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(at));
}

}  // namespace

bool Process::plain(std::uint64_t address, std::uint32_t size) noexcept {
  MEMORY_BASIC_INFORMATION m{};
  if (VirtualQuery(place(address), &m, sizeof m) == 0 || m.State != MEM_COMMIT || m.Type != MEM_PRIVATE ||
      m.Protect != PAGE_READWRITE) {
    return false;
  }
  const auto from = number(m.BaseAddress);
  return address >= from && address + size <= from + m.RegionSize;
}

bool Process::read(std::uint64_t address, std::uint32_t size, std::uint64_t& value) noexcept {
  std::uint64_t v = 0;
  SIZE_T n = 0;
  if (size > sizeof v || ReadProcessMemory(GetCurrentProcess(), place(address), &v, size, &n) == 0 || n != size) {
    return false;
  }
  value = v;
  return true;
}

bool Process::write(std::uint64_t address, std::uint32_t size, std::uint64_t value) noexcept {
  SIZE_T n = 0;
  return size <= sizeof value && WriteProcessMemory(GetCurrentProcess(), own_place(address), &value, size, &n) != 0 &&
         n == size;
}

}  // namespace en::ledger
