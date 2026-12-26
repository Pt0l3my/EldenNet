// Tools › Devkit in the DLL (en-overlay's devkit.hpp, en-shell's devkit.hpp; proposal 0013 §13): the devkit's reader,
// run for the dashboard with the game closed and never in the game. T6 alone. The log has what was asked, how long it
// took and how it went, and where EldenNet's own texts have words of the game's; never a path, a name or a text.
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>

#include "dll.hpp"
#include "en/overlay/overlay.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/devkit.hpp"
#include "reader_process.hpp"

namespace eldennet {
namespace {

using en::shell::Devkit;
using en::shell::Line;
using en::shell::LogLevel;

struct Tools {
  ReaderPipe process;
  Devkit devkit;
  Tools(std::wstring program, std::string game)
      : process(std::move(program)), devkit(process, std::string(kVersionLabel), std::move(game)) {}
};
constinit Tools* g_tools = nullptr;  // made at T6's first look, never destroyed

// The game's path for the reader's first question; empty for none, or for one no UTF-8 can write.
std::string utf8_path(const wchar_t* path) {
  const std::wstring_view w(path != nullptr ? path : L"");
  if (w.empty() || w.size() > 32'767) return {};
  const int n = static_cast<int>(w.size());
  std::string out(3 * w.size(), '\0');
  const int got = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, w.data(), n, out.data(),
                                      static_cast<int>(out.size()), nullptr, nullptr);
  out.resize(static_cast<std::size_t>(std::max(got, 0)));
  return out;
}

// A file of ours as a word of the log's: its folders divided by dots, its end if it is too long.
std::string log_word(std::string file) {
  std::replace(file.begin(), file.end(), '/', '.');
  return file.size() > en::shell::kMaxWord ? file.substr(file.size() - en::shell::kMaxWord) : file;
}

void write_own_words(const en::overlay::DevkitOwnWords& own, std::uint64_t ms) {
  constexpr std::array<std::string_view, 3> kKinds = {"part", "whole", "name"};
  const std::uint64_t all = std::uint64_t{own.lines} + own.names;
  const std::uint64_t beyond = all > own.places.size() ? all - own.places.size() : 0;  // places that aren't listed
  log(Line("devkit").word("what", "own_words").num("files", own.files).num("words", own.words).num("texts", own.texts)
          .num("lines", own.lines).num("names", own.names).num("beyond", beyond).num("ms", ms), LogLevel::Info);
  for (const auto& p : own.places) {
    log(Line("devkit").word("what", "same_words").word("file", log_word(p.file)).num("line", p.line).num("word", p.word)
            .num("words", p.words).num("texts", p.texts).word("kind", kKinds[static_cast<std::size_t>(p.kind)]),
        LogLevel::Info);
  }
}

void write_notes(Devkit& devkit) {
  using What = Devkit::Note::What;
  for (const Devkit::Note& n : devkit.take_notes()) {
    if (n.own) {
      write_own_words(*n.own, n.ms);
      continue;
    }
    Line l("devkit");
    switch (n.what) {
      case What::Started: l.word("what", "start"); break;
      case What::Asked: l.word("what", n.asked).word("result", n.how).num("ms", n.ms); break;
      case What::Tiles:
        l.word("what", "tiles").num("count", n.tiles).word("result", n.how).num("ms", n.ms);
        if (n.failed != 0) l.num("failed", n.failed);
        break;
      case What::Stopped: l.word("what", "stopped").word("why", n.how).num("ms", n.ms); break;
      case What::Closed: l.word("what", "closed").num("ms", n.ms); break;
      case What::Own: break;
    }
    if (n.exit) l.hex("exit", *n.exit);
    log(l, n.what == What::Stopped ? LogLevel::Warn : LogLevel::Info);
  }
}

}  // namespace

std::string game_path(const Shell& s) {
  if (s.host != nullptr) return utf8_path(s.host->game);
  std::wstring room(32'768, L'\0');
  const DWORD n = GetModuleFileNameW(nullptr, room.data(), static_cast<DWORD>(room.size()));
  return n > 0 && n < room.size() ? utf8_of(std::wstring_view(room.data(), n)) : std::string();
}

const en::overlay::DevkitFacts* devkit_tick(Shell& s, en::overlay::Space& space, std::uint64_t now) noexcept {
  if (s.host == nullptr) return nullptr;
  return en::proto::ffi_guard(en::proto::Component::DllMain, static_cast<const en::overlay::DevkitFacts*>(nullptr), [&] {
    if (g_tools == nullptr) {
      g_tools = new Tools(s.paths.dll_dir + L"\\eldennet-devkit.exe", game_path(s));
    }
    if (space.take_devkit_check()) g_tools->devkit.check();
    if (const auto text = space.take_devkit_ask()) g_tools->devkit.show(*text);
    if (const auto picture = space.take_devkit_picture()) g_tools->devkit.look(*picture);
    if (const auto model = space.take_devkit_model()) g_tools->devkit.turn(*model);
    const Devkit::Open open{space.devkit_open(), space.devkit_texts_open(), space.devkit_map_open(),
                            space.devkit_pictures_open(), space.devkit_models_open()};
    g_tools->devkit.step(space.devkit_allowed(), open, now);
    write_notes(g_tools->devkit);
    return &g_tools->devkit.facts();
  });
}

void devkit_tiles(en::overlay::Space& space, en::overlay::Overlay& overlay, std::uint64_t now) noexcept {
  if (g_tools == nullptr) return;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    for (const en::overlay::DevkitTileAsked& t : space.take_devkit_tiles()) g_tools->devkit.draw(t, now);
    for (const en::overlay::DevkitTileDrawn& t : g_tools->devkit.take_tiles()) {
      (void)overlay.answer_tile(t.reply, t.pixels);
    }
  });
}

void devkit_stop(std::uint64_t now) noexcept {
  if (g_tools == nullptr) return;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    g_tools->devkit.close(now);
    write_notes(g_tools->devkit);
  });
}

}  // namespace eldennet
