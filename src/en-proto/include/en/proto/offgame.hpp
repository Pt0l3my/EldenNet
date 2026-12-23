#pragma once
// The dashboard with the game closed (O76; proposal 0014 §4): what the program that loads eldennet.dll in the game's
// place shares with it. The program exports one Host under kExport; the game's executable exports no such name, so the
// DLL takes its start without a game there alone. Each field has one writer. The fields keep their places in every
// version, so that a DLL and a program of two releases can still say that they do not fit.
#include <atomic>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace en::proto::offgame {

inline constexpr char kExport[] = "eldennet_off_game";
inline constexpr std::uint32_t kVersion = 2;  // 2: `game`

enum class State : std::uint32_t {
  Starting = 0,
  Open = 1,     // EldenNet's pages are with GraceUI
  Stopped = 2,  // asked to stop: its files are closed and every setting is written, so the program may end
  Failed = 3,   // it will not open: `why` says the reason, and the program may end
};
enum class Why : std::uint32_t {
  None = 0,
  Version = 1,    // the program and the DLL are of two releases
  Anticheat = 2,  // an anti-cheat module or parent (ARCH §5.3)
  Folder = 3,     // no data folder, or its log cannot be written
  GraceUi = 4,    // no GraceUI here, or it refused the pages
};

[[nodiscard]] constexpr std::string_view to_string(Why w) noexcept {
  switch (w) {
    case Why::None: return "none";
    case Why::Version: return "version";
    case Why::Anticheat: return "anticheat";
    case Why::Folder: return "folder";
    case Why::GraceUi: return "graceui";
  }
  return "none";
}

struct Host {
  std::uint32_t size = 40;              // the program's: sizeof(Host)
  std::uint32_t version = kVersion;     // the program's
  std::atomic<std::uint32_t> state{0};  // the DLL's: State
  std::atomic<std::uint32_t> why{0};    // the DLL's: Why, written before State::Failed
  std::atomic<std::uint32_t> stop{0};   // the program's: 1 asks the DLL to finish and answer State::Stopped
  std::atomic<std::uint32_t> port{0};   // the DLL's, once a second: the port GraceUI serves at, 0 while it holds none
  std::atomic<std::uint32_t> tabs{0};   // the DLL's, once a second: how many browser tabs are connected
  // The program's, before it loads the DLL, and left as it is from then on: the full path of the game's executable, for
  // the devkit's tools (proposal 0013 §13), or null when it has none to say. It holds the player's folders: never logged.
  const wchar_t* game = nullptr;
};
static_assert(sizeof(Host) == 40 && std::is_standard_layout_v<Host> && std::atomic<std::uint32_t>::is_always_lock_free);

}  // namespace en::proto::offgame
