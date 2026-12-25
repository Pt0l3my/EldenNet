// Where the loader enters our DLLs (/ENTRY, en_dll_entry in the root CMakeLists.txt). Windows and clang-cl only.
//
// As a process ends, Windows stops every other thread where it stands and then tells each DLL. DllMain does nothing
// then (R14), but the C++ runtime behind it does: it closes the files it holds. One that a stopped thread was just
// opening is half made, the runtime takes that for a fault of ours, and the game's process ends as if it had crashed
// (0xC0000409), which the launcher would tell the player. So at the process's end the runtime is not called either: the
// process's memory and handles go with it.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

// The runtime's own entry, which sets it up and calls DllMain (Microsoft's documented name for it).
extern "C" BOOL WINAPI _DllMainCRTStartup(HINSTANCE module, DWORD reason, LPVOID reserved);

// `reserved` is not null at a detach when the process ends, and null when the DLL alone is unloaded. No ffi_guard: at
// the attach nothing of the runtime is there yet.
extern "C" BOOL WINAPI en_dll_entry(HINSTANCE module, DWORD reason, LPVOID reserved) noexcept {
  if (reason == DLL_PROCESS_DETACH && reserved != nullptr) return TRUE;
  return _DllMainCRTStartup(module, reason, reserved);
}
