#include "ask_file.hpp"

#include <cstdio>
#include <utility>

#ifdef _WIN32
#include <array>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <commdlg.h>
#include <objbase.h>
#include <shobjidl.h>
#endif

namespace en::dk::cmd {

#ifdef _WIN32

Asked ask_executable() {
  std::array<wchar_t, 4096> path{};
  OPENFILENAMEW ask{};
  ask.lStructSize = sizeof(ask);
  ask.lpstrFilter = L"The game (eldenring.exe)\0eldenring.exe\0Programs (*.exe)\0*.exe\0";
  ask.lpstrFile = path.data();
  ask.nMaxFile = static_cast<DWORD>(path.size());
  ask.lpstrTitle = L"EldenNet devkit: choose eldenring.exe in your game's Game folder";
  ask.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
  if (GetOpenFileNameW(&ask) == 0) return Asked{std::nullopt, CommDlgExtendedError()};
  return Asked{std::filesystem::path(path.data()), 0};
}

namespace {

HRESULT show_folder_window(std::filesystem::path& chosen) {
  IFileOpenDialog* window = nullptr;
  HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&window));
  if (FAILED(hr)) return hr;
  FILEOPENDIALOGOPTIONS options = 0;
  hr = window->GetOptions(&options);
  if (SUCCEEDED(hr)) {
    hr = window->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR |
                            FOS_DONTADDTORECENT);
  }
  if (SUCCEEDED(hr)) hr = window->SetTitle(L"EldenNet devkit: choose the folder Smithbox unpacked the game into");
  if (SUCCEEDED(hr)) hr = window->Show(nullptr);
  IShellItem* item = nullptr;
  if (SUCCEEDED(hr)) hr = window->GetResult(&item);
  if (SUCCEEDED(hr)) {
    PWSTR path = nullptr;
    hr = item->GetDisplayName(SIGDN_FILESYSPATH, &path);
    if (SUCCEEDED(hr)) chosen = std::filesystem::path(path);
    CoTaskMemFree(path);
    item->Release();
  }
  window->Release();
  return hr;
}

}  // namespace

Asked ask_folder() {
  const HRESULT started = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  if (FAILED(started)) return Asked{std::nullopt, static_cast<unsigned long>(started)};
  std::filesystem::path chosen;
  const HRESULT hr = show_folder_window(chosen);
  CoUninitialize();
  if (SUCCEEDED(hr)) return Asked{std::move(chosen), 0};
  return Asked{std::nullopt, hr == HRESULT_FROM_WIN32(ERROR_CANCELLED) ? 0 : static_cast<unsigned long>(hr)};
}

#else

Asked ask_executable() { return Asked{std::nullopt, 1}; }
Asked ask_folder() { return Asked{std::nullopt, 1}; }

#endif

std::optional<std::filesystem::path> asked(Asked answer, const char* what) {
  if (!answer.path) {
    if (answer.error == 0) {
      std::fprintf(stderr, "devkit: the window was closed without choosing %s, so nothing was read\n", what);
    } else {
      std::fprintf(stderr, "devkit: Windows could not open the window for choosing %s (its error 0x%lx), so nothing was "
                           "read. The README says how to go on without it.\n", what, answer.error);
    }
  }
  return std::move(answer.path);
}

}  // namespace en::dk::cmd
