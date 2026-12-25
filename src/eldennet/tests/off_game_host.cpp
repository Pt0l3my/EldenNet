// A small program in the place of the dashboard's (O76; proposal 0014 §4), for the tests: it exports what eldennet.dll
// looks for (offgame.hpp), loads GraceUI if it is given one and has it serve alone (GraceUI_ServeOnly, D408), then
// EldenNet, and says what became of it, the port and the tabs it was told among it. After `--seconds` it asks EldenNet
// to finish and waits for its answer. It exits 0 when the dashboard opened and stopped in time, 2 when a DLL did not
// load or GraceUI would not serve alone, 3 when EldenNet said it would not open (with its reason), 4 when it said
// nothing in time and 5 when it did not stop in time. `--version N` claims another version of the export; `--game PATH`
// says where the game's executable is, for the devkit's tools; `--late 1` asks for GraceUI's table before it asks it to
// serve alone, which GraceUI refuses.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

#include "en/proto/offgame.hpp"

namespace og = en::proto::offgame;

extern "C" {
__declspec(dllexport) constinit og::Host eldennet_off_game{};
}

namespace {

og::State state() { return static_cast<og::State>(eldennet_off_game.state.load(std::memory_order_acquire)); }

HMODULE load(const wchar_t* what, const std::wstring& path) {
  const HMODULE m = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
  std::printf("loaded %ls=%d error=%lu\n", what, m != nullptr, m != nullptr ? 0ul : GetLastError());
  std::fflush(stdout);
  return m;
}

void ask_table(HMODULE grace) {
  using Fn = const void* (*)(std::uint32_t);
  // SAFETY: the export's published signature (graceui.h's GraceUiRequestApiFn).
  const auto f = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(grace, "GraceUI_RequestApi")));
  std::printf("table=%d\n", f != nullptr && f(1) != nullptr);
}

// As the dashboard's program asks it: before anything asks for GraceUI's table.
bool serve_only(HMODULE grace) {
  using Fn = std::uint32_t (*)();
  // SAFETY: the export's published signature (graceui.h's GraceUiServeOnlyFn).
  const auto f = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(grace, "GraceUI_ServeOnly")));
  const std::uint32_t answer = f != nullptr ? f() : ~0u;
  std::printf("serve_only known=%d answer=%u\n", f != nullptr, answer);
  std::fflush(stdout);
  return answer == 0;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  static std::wstring game;
  std::wstring dll, grace;
  int seconds = 5;
  bool late = false;
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::wstring_view k = argv[i];
    if (k == L"--dll") dll = argv[i + 1];
    if (k == L"--grace") grace = argv[i + 1];
    if (k == L"--game") eldennet_off_game.game = (game = argv[i + 1]).c_str();
    if (k == L"--seconds") seconds = _wtoi(argv[i + 1]);
    if (k == L"--late") late = _wtoi(argv[i + 1]) != 0;
    if (k == L"--version") eldennet_off_game.version = static_cast<std::uint32_t>(_wtoi(argv[i + 1]));
  }
  if (!grace.empty()) {
    const HMODULE g = load(L"graceui", grace);
    if (g == nullptr) return 2;
    if (late) ask_table(g);
    if (!serve_only(g)) {
      std::fflush(stdout);
      TerminateProcess(GetCurrentProcess(), 2);  // GraceUI may have begun: it is not made to be unloaded
    }
  }
  if (load(L"eldennet", dll) == nullptr) return 2;
  const ULONGLONG t0 = GetTickCount64();
  while (state() == og::State::Starting && GetTickCount64() - t0 < 60000) Sleep(20);
  if (state() == og::State::Failed) {
    const std::string_view why = og::to_string(static_cast<og::Why>(eldennet_off_game.why.load()));
    std::printf("failed why=%.*s\n", static_cast<int>(why.size()), why.data());
    std::fflush(stdout);
    Sleep(300);  // the log's turn
    TerminateProcess(GetCurrentProcess(), 3);
  }
  if (state() != og::State::Open) {
    std::printf("no answer\n");
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 4);
  }
  std::printf("open ms=%llu\n", GetTickCount64() - t0);
  std::fflush(stdout);
  Sleep(static_cast<DWORD>(seconds) * 1000);
  std::printf("served port=%u tabs=%u\n", eldennet_off_game.port.load(), eldennet_off_game.tabs.load());
  const ULONGLONG t1 = GetTickCount64();
  eldennet_off_game.stop.store(1, std::memory_order_release);
  while (state() != og::State::Stopped && GetTickCount64() - t1 < 5000) Sleep(20);
  const bool stopped = state() == og::State::Stopped;
  std::printf("stopped=%d ms=%llu port=%u\n", stopped, GetTickCount64() - t1, eldennet_off_game.port.load());
  std::fflush(stdout);
  // Neither DLL is made to be unloaded (R14; GraceUI's own rule): the process ends with them in it.
  TerminateProcess(GetCurrentProcess(), stopped ? 0 : 5);
  return 0;
}
