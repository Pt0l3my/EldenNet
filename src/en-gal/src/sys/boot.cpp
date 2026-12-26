// eldennet.dll's load and its crash filter's look-up (sys_boot.hpp; ARCH §3.1, §1.5): the casts the `eldennet` module
// may not hold (ARCH §2.4), each with its SAFETY note. Windows and clang-cl only.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "en/gal/sys_boot.hpp"

namespace en::gal::sys::boot {

bool on_attach(void* module, InitMain init) noexcept {
  // SAFETY: `module` is the HINSTANCE the loader gave DllMain; DisableThreadLibraryCalls takes it as an HMODULE.
  DisableThreadLibraryCalls(static_cast<HMODULE>(module));
  // InitMain is LPTHREAD_START_ROUTINE on x64 (one calling convention), less its noexcept.
  const LPTHREAD_START_ROUTINE start = init;
  HANDLE t = CreateThread(nullptr, 0, start, module, 0, nullptr);
  if (t == nullptr) return false;
  CloseHandle(t);
  return true;
}

bool pin(void* module) noexcept {
  HMODULE pinned = nullptr;
  // SAFETY: the API's documented use: with FROM_ADDRESS, the "name" is an address inside the module (its base here).
  return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            static_cast<LPCWSTR>(module), &pinned) != FALSE;
}

std::uint64_t address_of_module(void* module) noexcept {
  // SAFETY: a handle is the module's base address; only its number is kept.
  return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(module));
}

void* program_export(const char* name) noexcept {
  const HMODULE program = GetModuleHandleW(nullptr);
  // SAFETY: the export's address alone; nothing is read or called through it here.
  return program == nullptr ? nullptr : reinterpret_cast<void*>(GetProcAddress(program, name));
}

std::size_t module_path(std::uint64_t address, wchar_t* path, std::size_t capacity) noexcept {
  if (path == nullptr || capacity < 2 || capacity > 0x8000 || address == 0) return 0;
  HMODULE module = nullptr;
  // SAFETY: a function's address as a number another module's table gave; the loader only looks it up in its lists.
  const auto at = reinterpret_cast<LPCWSTR>(static_cast<std::uintptr_t>(address));
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, at,
                          &module) ||
      module == nullptr) {
    return 0;
  }
  const DWORD n = GetModuleFileNameW(module, path, static_cast<DWORD>(capacity));
  if (n == 0 || n >= capacity - 1) return 0;  // none, or cut to fit
  return n;
}

void fault_site(std::uint64_t address, FaultSite& out) noexcept {
  out = FaultSite{};
  HMODULE module = nullptr;
  // SAFETY: the faulting address, as a number the exception record gave; the loader only looks it up in its lists.
  const auto at = reinterpret_cast<LPCWSTR>(static_cast<std::uintptr_t>(address));
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, at,
                          &module) ||
      module == nullptr) {
    return;
  }
  const std::uint64_t base = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(module));
  out.in_module = true;
  out.offset = address >= base ? address - base : 0;
  wchar_t path[MAX_PATH];
  const DWORD n = GetModuleFileNameW(module, path, MAX_PATH);
  DWORD start = 0;
  for (DWORD i = 0; i < n && i < MAX_PATH; ++i) {
    if (path[i] == L'\\' || path[i] == L'/') start = i + 1;
  }
  std::size_t k = 0;
  for (DWORD i = start; i < n && i < MAX_PATH && k + 1 < sizeof out.name / sizeof out.name[0]; ++i) out.name[k++] = path[i];
  out.name[k] = L'\0';
  out.name_len = k;
}

namespace {

// One call up, in a frame of its own (clang's SEH covers the calls a __try makes; WHY§111). A place that no table names
// is a function that calls nothing, so its caller's address stands on top of the stack.
__declspec(noinline) void call_up(CONTEXT& c) {
  DWORD64 base = 0;
  if (PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr); f != nullptr) {
    void* data = nullptr;
    DWORD64 frame = 0;
    RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame, nullptr);
    return;
  }
  // SAFETY: the stack pointer of the thread that faulted, which is this one; read under calls_before's SEH.
  c.Rip = *reinterpret_cast<const DWORD64*>(static_cast<std::uintptr_t>(c.Rsp));
  c.Rsp += sizeof(DWORD64);
}

bool called_up(CONTEXT& c) noexcept {
  __try {
    call_up(c);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

}  // namespace

std::size_t calls_before(const void* context, std::uint64_t* out, std::size_t room) noexcept {
  if (context == nullptr || out == nullptr) return 0;
  // SAFETY: the CONTEXT that the exception's pointers name (EXCEPTION_POINTERS::ContextRecord), copied.
  CONTEXT c = *static_cast<const CONTEXT*>(context);
  std::size_t n = 0;
  while (n < room) {
    const DWORD64 below = c.Rsp;
    if (!called_up(c) || c.Rip == 0 || c.Rsp <= below) break;  // each caller lies higher up the stack
    out[n++] = c.Rip;
  }
  return n;
}

}  // namespace en::gal::sys::boot
