#pragma once
// The Win32 work of eldennet.dll's load and of its crash filter that needs an address turned into a pointer or a
// module (ARCH §2.4: such casts live in `sys`, and the `eldennet` module holds none; §3.1). Windows only, built with
// NativeSys (src/sys/boot.cpp).
// - on_attach: DllMain's one step (ARCH §3.1): DisableThreadLibraryCalls and CreateThread(init), nothing else under
//   the loader lock; `init` gets the module's handle.
// - pin: the module pinned for the life of the process (ARCH §1.5), so no FreeLibrary can unload code the game's hub
//   and the crash filter point into.
// - fault_site: where a faulting address lies, for the crash record: its module's file name (no folder) and the
//   offset in it. Allocation-free and with a small stack (a crash filter after a stack overflow), and it touches no
//   memory but the loader's own lists.
// - module_path: the full path of the module whose code holds a function another module handed over (GraceUI's
//   table's connect, for the files beside the copy EldenNet connects to), by the loader's lists alone.
// - program_export: something the process's own executable exports by name (the dashboard's program, proposal 0014 §4).
#include <cstddef>
#include <cstdint>

namespace en::gal::sys::boot {

using InitMain = unsigned long (*)(void* module) noexcept;

// False when the thread could not be started (nothing else is tried under the loader lock).
bool on_attach(void* module, InitMain init) noexcept;
// Pins the module holding `module` (its handle); false when the loader refused.
bool pin(void* module) noexcept;

struct FaultSite {
  bool in_module = false;
  std::uint64_t offset = 0;  // from the module's base
  wchar_t name[64] = {};     // the module's file name, cut at 63 characters
  std::size_t name_len = 0;
};
// `address` is the exception record's ExceptionAddress, as a number.
void fault_site(std::uint64_t address, FaultSite& out) noexcept;

// The calls that led to a fault, the last first, by the exception's own record of the registers (its CONTEXT) and each
// program's own tables: the addresses they return to, at most `room` of them, and their count. It stops where the
// stack's end is, or where it can't be followed, and never faults. Without allocation, for a crash filter; not after a
// stack overflow, for it needs some two kilobytes.
[[nodiscard]] std::size_t calls_before(const void* context, std::uint64_t* out, std::size_t room) noexcept;

// The address of our own module's marker export, or of any symbol in it, as a number (the module's base for `pin`).
[[nodiscard]] std::uint64_t address_of_module(void* module) noexcept;

// What the process's executable exports as `name`, or null: for the caller to read as what that export is documented to
// be. The game exports nothing of ours.
[[nodiscard]] void* program_export(const char* name) noexcept;

// The full path of the module whose code holds `address` (a function's, as a number), written to `path`: its length
// in characters, or 0 for no module, or a path that does not fit in `capacity` with its terminator.
[[nodiscard]] std::size_t module_path(std::uint64_t address, wchar_t* path, std::size_t capacity) noexcept;
// A function pointer's value as such a number: nothing is called or read through it.
template <class R, class... A>
[[nodiscard]] std::uint64_t address_of_function(R (*fn)(A...)) noexcept {
  // SAFETY: the pointer's value alone, for the loader to look up in its lists.
  return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(fn));
}

}  // namespace en::gal::sys::boot
