#include "ask_file.hpp"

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
#endif

namespace en::dk::cmd {

std::optional<std::filesystem::path> ask_executable() {
#ifdef _WIN32
  std::array<wchar_t, 4096> path{};
  OPENFILENAMEW ask{};
  ask.lStructSize = sizeof(ask);
  ask.lpstrFilter = L"The game (eldenring.exe)\0eldenring.exe\0Programs (*.exe)\0*.exe\0";
  ask.lpstrFile = path.data();
  ask.nMaxFile = static_cast<DWORD>(path.size());
  ask.lpstrTitle = L"EldenNet devkit: choose eldenring.exe in your game's Game folder";
  ask.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
  if (GetOpenFileNameW(&ask) == 0) return std::nullopt;
  return std::filesystem::path(path.data());
#else
  return std::nullopt;
#endif
}

}  // namespace en::dk::cmd
