// --talk-keys: the fake game reads its keyboard once a frame, as a game does through DirectInput, and its talk windows
// take their keys from there: Up and Down move the lit line, E chooses it, each at a fresh press. dinput8.dll is loaded
// by name, so every other case runs without it; the objects' ids and the keyboard's format are written out here, for
// the same reason.
#define DIRECTINPUT_VERSION 0x0800
#define INITGUID
#include <windows.h>

#include <dinput.h>

#include <array>

#include "program.hpp"

namespace fakegame {
namespace {

IDirectInputDevice8W* g_keyboard = nullptr;
std::array<BYTE, 256> g_before{};

void open_keyboard(HWND window) {
  static bool tried = false;
  if (tried) return;
  tried = true;
  using Create = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, void**, IUnknown*);
  const HMODULE dll = LoadLibraryW(L"dinput8.dll");
  const auto create = reinterpret_cast<Create>(
      reinterpret_cast<void*>(dll != nullptr ? GetProcAddress(dll, "DirectInput8Create") : nullptr));
  static std::array<DIOBJECTDATAFORMAT, 256> keys;
  for (DWORD i = 0; i < keys.size(); ++i) {
    keys[i] = {&GUID_Key, i, 0x80000000u | DIDFT_BUTTON | DIDFT_MAKEINSTANCE(i), 0};
  }
  const DIDATAFORMAT format{sizeof(DIDATAFORMAT), sizeof(DIOBJECTDATAFORMAT), DIDF_RELAXIS, 256, 256, keys.data()};
  IDirectInput8W* input = nullptr;
  const bool ok = create != nullptr &&
                  SUCCEEDED(create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8W,
                                   reinterpret_cast<void**>(&input), nullptr)) &&
                  SUCCEEDED(input->CreateDevice(GUID_SysKeyboard, &g_keyboard, nullptr)) &&
                  SUCCEEDED(g_keyboard->SetDataFormat(&format)) &&
                  SUCCEEDED(g_keyboard->SetCooperativeLevel(window, DISCL_NONEXCLUSIVE | DISCL_BACKGROUND));
  if (!ok) g_keyboard = nullptr;
  if (ok) (void)g_keyboard->Acquire();
  status("keyboard ok=%d", ok ? 1 : 0);
}

}  // namespace

ListKeys read_list_keys(HWND window) {
  open_keyboard(window);
  std::array<BYTE, 256> now{};
  if (g_keyboard != nullptr && FAILED(g_keyboard->GetDeviceState(static_cast<DWORD>(now.size()), now.data()))) {
    (void)g_keyboard->Acquire();
    if (FAILED(g_keyboard->GetDeviceState(static_cast<DWORD>(now.size()), now.data()))) now.fill(0);
  }
  ListKeys out;
  for (std::size_t i = 0; i < now.size(); ++i) {
    if ((now[i] & 0x80) == 0 || (g_before[i] & 0x80) != 0) continue;
    if (i == DIK_UP) ++out.up;
    else if (i == DIK_DOWN) ++out.down;
    else if (i == DIK_E) ++out.choose;
    else if (i == DIK_LEFT) ++out.left;
    else if (i == DIK_RIGHT) ++out.right;
    else if (i == DIK_Q) ++out.back;
    else ++out.other;
  }
  g_before = now;
  return out;
}

}  // namespace fakegame
