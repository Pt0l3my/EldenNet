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
bool get(std::uint64_t address, void* to, SIZE_T size) noexcept {
  SIZE_T n = 0;
  return ReadProcessMemory(GetCurrentProcess(), place(address), to, size, &n) != 0 && n == size;
}
bool put(std::uint64_t address, const void* from, SIZE_T size) noexcept {
  SIZE_T n = 0;
  return WriteProcessMemory(GetCurrentProcess(), own_place(address), from, size, &n) != 0 && n == size;
}

}  // namespace

bool Process::plain(std::uint64_t address, std::uint32_t size) noexcept {
  std::uint64_t from = 0, to = 0;
  return plain_around(address, size, from, to);
}

bool Process::plain_around(std::uint64_t address, std::uint32_t size, std::uint64_t& from, std::uint64_t& to) noexcept {
  MEMORY_BASIC_INFORMATION m{};
  if (VirtualQuery(place(address), &m, sizeof m) == 0 || m.State != MEM_COMMIT || m.Type != MEM_PRIVATE ||
      m.Protect != PAGE_READWRITE) {
    return false;
  }
  from = number(m.BaseAddress);
  to = from + m.RegionSize;
  return address >= from && address + size <= to;
}

bool Process::read(std::uint64_t address, std::uint32_t size, std::uint64_t& value) noexcept {
  std::uint64_t v = 0;
  if (size > sizeof v || !get(address, &v, size)) return false;
  value = v;
  return true;
}

bool Process::write(std::uint64_t address, std::uint32_t size, std::uint64_t value) noexcept {
  return size <= sizeof value && put(address, &value, size);
}

bool Process::read_heading(std::uint64_t address, Heading& value) noexcept {
  Heading v;
  if (!get(address, &v, sizeof v)) return false;
  value = v;
  return true;
}

bool Process::write_heading(std::uint64_t address, const Heading& value) noexcept {
  return put(address, &value, sizeof value);
}

}  // namespace en::ledger
