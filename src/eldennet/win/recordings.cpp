// The recordings of the game's people in the DLL (dll.hpp; en-shell's recordings.hpp; O270): the devkit's reader run
// for them beside the game, and for the dashboard with the game closed. T6 alone. The log has what was asked, how long
// it took, how it went and how many there were; never whose, which, a word or a sound. The player's own sound files go
// the same way (O277), to a process of their own that opens no game; the log has of one its kind, how it went and how
// long its sound lasts, never its name.
//
// A probe build with a game's path in ELDENNET_TEST_RECORDINGS opens that game; with ELDENNET_TEST_RECORDINGS_ASK set
// too it asks by itself: who there is, what the first of them says, and the sound of the first of it.
#include "en/shell/recordings.hpp"

#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "dll.hpp"
#include "en/core/core.hpp"
#include "en/proto/ffi_guard.hpp"
#include "reader_process.hpp"

namespace eldennet {
namespace {

using en::shell::Line;
using en::shell::LogLevel;
using en::shell::Recordings;

struct Asking {
  ReaderPipe process, files;
  Recordings recordings;
  Asking(const std::wstring& program, std::string game)
      : process(program), files(program), recordings(process, files, std::string(kVersionLabel), std::move(game)) {}
};
constinit Asking* g_asking = nullptr;  // T6's: made when somebody first asks, never destroyed

void write_notes(Asking& a) {
  using What = Recordings::Note::What;
  for (const Recordings::Note& n : a.recordings.take_notes()) {
    Line l("recordings");
    l.word("what", en::shell::to_string(n.what)).word("result", n.how).num("ms", n.ms);
    switch (n.what) {
      case What::Who: l.num("people", n.count).num("unread", n.unread); break;
      case What::Says: l.num("recordings", n.count); break;
      case What::Sound: l.num("length_ms", n.count); break;
      case What::File:
        if (!n.kind.empty()) l.word("kind", n.kind);
        l.num("length_ms", n.count);
        break;
      default: break;
    }
    if (n.exit) l.hex("exit", *n.exit);
    log(l, n.what == What::Stopped ? LogLevel::Warn : LogLevel::Info);
  }
}

#if EN_PROBE
const std::string& test_game() {
  static const std::string& game = *new std::string([] {  // never destroyed, as whatever the DLL holds
    std::wstring room(32'768, L'\0');
    const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_RECORDINGS", room.data(), static_cast<DWORD>(room.size()));
    return n > 0 && n < room.size() ? utf8_of(std::wstring_view(room.data(), n)) : std::string();
  }());
  return game;
}

bool test_asks() {
  static const bool asks = GetEnvironmentVariableW(L"ELDENNET_TEST_RECORDINGS_ASK", nullptr, 0) > 0;
  return asks;
}

// The tests' own asker. Its answers are its own: with it, no other asks.
void test_ask(Asking& a) {
  using en::shell::Speakers;
  using en::shell::Sayings;
  static bool begun = false;
  if (!std::exchange(begun, true)) (void)a.recordings.who(Recordings::When::Idle);
  for (const Recordings::Heard& h : a.recordings.take_heard()) {
    if (const auto* who = std::get_if<Speakers>(&h.what); who != nullptr && !who->all.empty()) {
      (void)a.recordings.says(who->all.front().key, Recordings::When::Soon);
    } else if (const auto* says = std::get_if<Sayings>(&h.what); says != nullptr && !says->all.empty()) {
      (void)a.recordings.sound(says->all.front().recording, Recordings::When::Soon);
    }
  }
}
#endif

}  // namespace

std::string reader_game(const Shell& s) {
#if EN_PROBE
  if (!test_game().empty()) return test_game();
#endif
  return game_path(s);
}

Recordings& recordings(const Shell& s) {
  if (g_asking == nullptr) {
    g_asking = new Asking(s.paths.dll_dir + L"\\eldennet-devkit.exe", reader_game(s));
  }
  return g_asking->recordings;
}

void recordings_tick(const Shell& s, const en::core::Core& core, std::uint64_t now) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
#if EN_PROBE
    if (test_asks()) {
      (void)recordings(s);
      test_ask(*g_asking);
    }
#else
    (void)s;
#endif
    if (g_asking == nullptr) return;
    const en::core::Conversation& talk = core.conversation();
    g_asking->recordings.step(!talk.box_open() && !talk.danger(), now);
    write_notes(*g_asking);
  });
}

unsigned long recordings_wait() noexcept { return g_asking != nullptr && g_asking->recordings.quick() ? 10 : 100; }

void recordings_stop(std::uint64_t now) noexcept {
  if (g_asking == nullptr) return;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    g_asking->recordings.close(now);
    write_notes(*g_asking);
  });
}

}  // namespace eldennet
