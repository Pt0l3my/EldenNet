// The voices the player brings (O277; proposal 0022), as the DLL has them: en-voice's OwnVoices on T6; its files
// written, read and judged by T10 in the voices folder's `custom`, with the list of them beside. A file goes from the
// disk by the player's own removal alone, and a list that can't be read is never written over: what they gave us they
// may have nowhere else.
//
// The log has numbers alone: never what a file is called, whose it is, nor what it says.
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "dll.hpp"
#include "en/overlay/space.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/recordings.hpp"
#include "own_voices.hpp"

namespace eldennet {

namespace {

namespace ev = en::voice;
namespace ov = en::overlay;
using en::shell::Line;
using en::shell::LogLevel;
using en::shell::PlayerFile;

// A sound that is to be judged, and what came of it; `adding` is the number of the adding it belongs to, and `name`
// what its file was called.
struct Judged {
  std::uint64_t adding = 0;
  std::string name;
  std::optional<ev::VoiceFile> file;
};
struct Unjudged {
  std::uint64_t adding = 0;
  std::string name;
  ev::Sound sound;
};

// The list as it stands in the folder, and the sounds that lie beside it, listed or not.
struct Listed {
  std::string text;
  bool held = false;  // it is there and can't be read now: nothing may be written until it has been
  std::vector<std::string> lying;
};

// What of a work couldn't be written or removed; nothing: all of it was.
struct Written {
  std::vector<ev::OwnVoices::Out> files;
  std::optional<std::string> kept;
};

}  // namespace

struct OwnRead {
  std::optional<Listed> list;
  std::optional<std::uint32_t> of;
  std::optional<ev::Sound> sound;  // of `of`: none, and it can't be read,
  bool gone = false;               // or isn't there any more
  std::optional<Judged> judged;
  std::optional<Written> written;
};
struct OwnWork {
  bool list = false;  // to be read again: it was held
  std::vector<ev::OwnVoices::Out> files;
  std::optional<std::string> kept;
  std::optional<std::pair<std::uint32_t, std::string>> want;  // a file's number, and where it lies
  std::optional<Unjudged> judge;
};

namespace {

constexpr std::size_t kListMax = std::size_t{4} << 20;  // files.json
constexpr std::uint64_t kAddMs = 80'000;  // for a file that is added, before GraceUI answers for us (90 s)
// From a list that was held, or a work that couldn't all be written, to the next try; twice as long after each.
constexpr std::uint64_t kAgainMs = 5'000, kAgainMostMs = 300'000;

struct OwnRun {
  ev::OwnVoices book;
  bool read = false;
  std::vector<ev::OwnVoices::Out> files;  // to write, until T10 has taken the last work
  std::optional<std::string> kept;
  std::vector<Unjudged> judge;
  std::optional<std::uint32_t> asked;  // what T10 reads now
  bool judging = false;
  bool writing = false;
  std::uint64_t given = 0;
  bool listing = false;  // T10 looks at the list again
  std::uint64_t again_at = 0, again_ms = kAgainMs;  // no writing, and no other look at a held list, before
  std::uint64_t addings = 0;                        // so many so far: the last one's number
  std::uint64_t dropped = 0;  // the adding the page was told has stopped, while T10 judged it: not kept any more

  // The file being added, one at a time as the page has it: with the reader, then with T10, then written.
  struct Adding {
    std::uint64_t which = 0;
    std::string name;
    bool put = false;  // out of the folder: no page waits for it
    std::uint64_t since = 0;
    std::uint32_t ref = 0;      // the reader's, until it has answered
    std::uint32_t millis = 0;
    bool longer = false;
    std::uint32_t number = 0;   // once it is among the voices, and `name` what it is called there
    std::uint32_t kept_ms = 0;
    bool given = false;         // to T10, to be written
    std::optional<ov::FileEnd> end;
  };
  std::optional<Adding> adding;
  std::optional<ov::FileEnded> put_end;  // of one that came out of a folder, until voice_folder.cpp has asked
};
OwnRun* g_own = nullptr;

OwnRun& run() {
  if (g_own == nullptr) g_own = new OwnRun();
  return *g_own;
}

std::wstring own_folder(const Shell& s) {
  const std::wstring voices = voices_folder(s);
  return voices.empty() ? voices : voices + L"\\custom";
}

// OwnVoices takes no place but a name in the folder itself, or an earlier EldenNet's in a character's folder; the slash
// between them is ours to turn. Empty for what is no text.
std::wstring wide_place(std::string_view at) {
  const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, at.data(), static_cast<int>(at.size()), nullptr, 0);
  if (n <= 0) return {};
  std::wstring out(static_cast<std::size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, at.data(), static_cast<int>(at.size()), out.data(), n);
  std::ranges::replace(out, L'/', L'\\');
  return out;
}

// Whether nothing stands there; a file that can't be looked at counts as there.
bool missing(const std::wstring& path) {
  if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return false;
  const DWORD why = GetLastError();
  return why == ERROR_FILE_NOT_FOUND || why == ERROR_PATH_NOT_FOUND;
}

// The sounds that lie in the folder itself; no link is followed.
std::vector<std::string> lying_in(const std::wstring& root) {
  std::vector<std::string> out;
  WIN32_FIND_DATAW found{};
  HANDLE h = FindFirstFileW((root + L"\\*.wav").c_str(), &found);
  if (h == INVALID_HANDLE_VALUE) return out;
  do {
    if ((found.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) != 0) continue;
    out.push_back(utf8_of(found.cFileName));
  } while (FindNextFileW(h, &found) != FALSE);
  FindClose(h);
  return out;
}

// A list that is broken, or a later EldenNet's, is moved aside before anything is written in its place: it may be all
// there is of what the player has told of their files.
Listed list_in(const std::wstring& root) {
  Listed out;
  if (root.empty()) return out;
  const std::wstring path = root + L"\\files.json";
  ConfigText now = read_config(path, kListMax);
  out.held = now.held;
  if (now.text && !now.text->empty() && !ev::OwnVoices::is_list(*now.text)) {
    const std::wstring old = root + L"\\files.old.json";
    const bool moved = MoveFileExW(path.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING) != FALSE;
    log(Line("own_voices_list").flag("aside", moved), LogLevel::Warn);
    out.held = !moved;
  } else if (now.text) {
    out.text = std::move(*now.text);
  }
  if (!out.held && missing(path)) {
    // An older EldenNet, which doesn't know this list's form, moved it aside: back with this one, it is taken again. One
    // that was moved aside for being no list at all isn't.
    ConfigText aside = read_config(root + L"\\files.old.json", kListMax);
    out.held = aside.held;
    if (aside.text && ev::OwnVoices::is_list(*aside.text)) out.text = std::move(*aside.text);
  }
  if (!out.held) out.lying = lying_in(root);
  return out;
}

void hand_over(Shell& s, std::unique_ptr<OwnRead> read) {
  // T6 takes each before it gives the next work, so nothing of a former one can lie here but at the end.
  const std::unique_ptr<OwnRead> older(s.own_next.exchange(read.release(), std::memory_order_acq_rel));
  SetEvent(s.wake);
}

}  // namespace

void read_own(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    auto read = std::make_unique<OwnRead>();
    read->list = list_in(own_folder(s));
    hand_over(s, std::move(read));
  });
}

void work_own(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const std::unique_ptr<OwnWork> work(s.own_work.exchange(nullptr, std::memory_order_acq_rel));
    if (!work) return;
    const std::wstring root = own_folder(s);
    std::uint32_t wrote = 0, gone = 0;
    const bool writes = !work->files.empty() || work->kept;
    Written left;
    if (writes && (root.empty() || !make_dirs(root))) {  // T6 waits for the answer all the same
      left = {std::move(work->files), std::move(work->kept)};
      work->files.clear();
      work->kept.reset();
    }
    for (ev::OwnVoices::Out& f : work->files) {
      const std::wstring place = wide_place(f.at);
      if (place.empty()) continue;
      const std::wstring path = root + L"\\" + place;
      if (f.wav.empty() && (DeleteFileW(path.c_str()) != FALSE || missing(path))) {
        ++gone;
      } else if (!f.wav.empty() && write_new(path, f.wav)) {
        ++wrote;
      } else {
        left.files.push_back(std::move(f));
      }
    }
    if (work->kept && !write_text(root + L"\\files.json", *work->kept)) left.kept = std::move(work->kept);
    if (writes) {
      const std::size_t failed = left.files.size() + (left.kept ? 1 : 0);
      log(Line("own_voices_kept").num("wrote", wrote).num("gone", gone).num("failed", failed),
          failed != 0 ? LogLevel::Warn : LogLevel::Debug);
    }
    auto read = std::make_unique<OwnRead>();
    if (writes) read->written = std::move(left);
    if (work->list) read->list = list_in(root);
    if (work->want) {
      read->of = work->want->first;
      const std::wstring place = wide_place(work->want->second);
      if (!place.empty() && !root.empty()) {
        const std::wstring path = root + L"\\" + place;
        const ConfigText wav = read_config(path, ev::kSampleMaxBytes);  // asked again for a moment where it is held
        if (wav.text) read->sound = ev::read_wav(*wav.text);
        read->gone = !wav.text && missing(path);
        if (!read->sound) log(Line("own_voice_unread").flag("gone", read->gone).flag("held", wav.held), LogLevel::Warn);
      }
    }
    if (!read->written && !read->list && !read->of && !work->judge) return;
    if (work->judge) {
      const std::uint64_t at = since_ms();
      const double seconds = work->judge->sound.seconds();
      read->judged = Judged{work->judge->adding, std::move(work->judge->name),
                            ev::kept_voice(std::move(work->judge->sound))};
      log(Line("own_voice_judged")
              .num("length_ms", static_cast<std::uint64_t>(seconds * 1000.0))
              .num("parts", read->judged->file ? read->judged->file->parts.size() : 0)
              .num("ms", since_ms() - at));
    }
    hand_over(s, std::move(read));
  });
}

namespace {

void give(Shell& s, std::unique_ptr<OwnWork> work) {
  s.own_work.store(work.release(), std::memory_order_release);
  if (s.watch_wake != nullptr) SetEvent(s.watch_wake);
}

void try_later(OwnRun& r, std::uint64_t now) {
  r.again_at = now + r.again_ms;
  r.again_ms = std::min(r.again_ms * 2, kAgainMostMs);
}

// What couldn't be written waits here for the next try, unless something newer took its place meanwhile.
void take_written(OwnRun& r, Written left, std::uint64_t now) {
  r.writing = false;
  const bool all = left.files.empty() && !left.kept;
  if (r.adding && r.adding->given) {
    const auto left_out = std::ranges::find(left.files, r.adding->number, &ev::OwnVoices::Out::number);
    r.adding->end = left.kept || left_out != left.files.end() ? ov::FileEnd::NotKept : ov::FileEnd::Kept;
  }
  for (ev::OwnVoices::Out& f : left.files) {
    const bool newer = std::ranges::find(r.files, f.number, &ev::OwnVoices::Out::number) != r.files.end();
    if (!newer) r.files.push_back(std::move(f));
  }
  if (left.kept && !r.kept) r.kept = std::move(left.kept);
  if (all) {
    r.again_at = 0, r.again_ms = kAgainMs;
  } else {
    try_later(r, now);
  }
}

}  // namespace

bool own_tick(Shell& s) {
  OwnRun& r = run();
  const std::uint64_t now = since_ms();
  if (std::unique_ptr<OwnRead> read{s.own_next.exchange(nullptr, std::memory_order_acq_rel)}) {
    if (read->list && !r.read) {
      if (read->list->held) {
        if (r.again_ms == kAgainMs) log(Line("own_voices_list").flag("held", true), LogLevel::Warn);
        try_later(r, now);
      } else {
        r.book.read_kept(read->list->text);
        for (const std::string& name : read->list->lying) r.book.lies(name);
        r.read = true;
        r.again_at = 0, r.again_ms = kAgainMs;
        std::size_t people = 0, on = 0;
        for (const auto& [id, p] : r.book.people()) {
          people += p.use != 0 || !p.like.empty() ? 1 : 0;
          on += p.use != 0 && p.on ? 1 : 0;
        }
        log(Line("own_voices").num("people", people).num("files", r.book.files().size()).num("on", on));
      }
      r.listing = false;
    }
    if (read->of && r.asked == read->of) {
      r.asked.reset();
      if (read->gone) {
        r.book.gone(*read->of);
      } else {
        r.book.told(*read->of, std::move(read->sound));
      }
    }
    if (read->written) take_written(r, std::move(*read->written), now);
    if (read->judged) r.judging = false;
    if (read->judged && read->judged->adding != r.dropped) {
      // The page that asked may have gone; the file is kept all the same, as it was added.
      std::optional<OwnRun::Adding>& a = r.adding;
      const bool waited = a && a->which == read->judged->adding;
      if (!read->judged->file) {
        if (waited) a->end = ov::FileEnd::NoVoice;
      } else if (const auto number = r.book.add(std::move(*read->judged->file), read->judged->name); !number) {
        if (waited) a->end = ov::FileEnd::Full;
      } else if (const ev::OwnVoices::File* const f = r.book.file(*number); waited && f != nullptr) {
        a->number = *number;
        a->name = f->name;
        a->kept_ms = f->length_ms;
        r.again_at = 0;  // somebody waits for this one: it is written now, whatever couldn't be before
      }
    }
  }
  if (!r.read) {
    if (r.again_at != 0 && now >= r.again_at && !r.listing && s.own_work.load(std::memory_order_acquire) == nullptr) {
      r.listing = true;
      auto work = std::make_unique<OwnWork>();
      work->list = true;
      give(s, std::move(work));
    }
    return false;
  }

  // Kept here until T10 has taken the work before it. A file's removal goes after its writing, and never before.
  for (ev::OwnVoices::Out& f : r.book.take_files()) {
    std::erase_if(r.files, [&](const auto& x) { return x.number == f.number; });
    r.files.push_back(std::move(f));
  }
  if (std::optional<std::string> kept = r.book.take_kept()) r.kept = std::move(kept);
  // One that waits to be written is read from here, for T10 would find nothing there and take it for gone.
  for (std::size_t n = r.files.size(); n > 0; --n) {
    const std::optional<std::uint32_t> want = r.book.want();
    const auto it = std::find_if(r.files.begin(), r.files.end(),
                                 [&](const auto& x) { return want && x.number == *want && !x.wav.empty(); });
    if (it == r.files.end()) break;
    r.book.told(*want, ev::read_wav(it->wav));
  }
  if (s.own_work.load(std::memory_order_acquire) == nullptr && !r.asked && !r.judging && !r.writing) {
    auto work = std::make_unique<OwnWork>();
    if (now >= r.again_at) {
      work->files = std::exchange(r.files, {});
      work->kept = std::exchange(r.kept, std::nullopt);
    }
    r.writing = !work->files.empty() || work->kept;
    if (r.writing && r.adding && r.adding->number != 0) r.adding->given = true;
    if (!r.judge.empty()) {
      work->judge = std::move(r.judge.front());
      r.judge.erase(r.judge.begin());
      r.judging = true;
    }
    r.asked = r.book.want();
    const ev::OwnVoices::File* const f = r.asked ? r.book.file(*r.asked) : nullptr;
    if (f != nullptr) work->want.emplace(f->number, f->at);
    if (!work->files.empty() || work->kept || work->want || work->judge) give(s, std::move(work));
  }
  return std::exchange(r.given, r.book.samples_change()) != r.book.samples_change();
}

ev::OwnVoices& own_voices() { return run().book; }

namespace {

// Why the reader has no sound for us, in the page's words.
ov::FileEnd unread(const PlayerFile& f) {
  switch (f.why) {
    case PlayerFile::Why::Unsupported:
      return f.kind == PlayerFile::Kind::Other ? ov::FileEnd::NotSound
             : f.kind == PlayerFile::Kind::Wav ? ov::FileEnd::OtherWav
                                               : ov::FileEnd::NoDecoder;
    case PlayerFile::Why::TooLarge:
      return ov::FileEnd::TooLarge;
    default:
      return ov::FileEnd::Damaged;
  }
}

ev::Sound sound_of(const PlayerFile& f) {
  ev::Sound out{static_cast<int>(en::shell::kPlayerFileRate), {}};
  out.samples.reserve(f.samples.size() / 2);
  for (std::size_t i = 0; i + 1 < f.samples.size(); i += 2) {
    const auto low = static_cast<unsigned char>(f.samples[i]), high = static_cast<unsigned char>(f.samples[i + 1]);
    out.samples.push_back(static_cast<std::int16_t>(static_cast<std::uint16_t>(low | (high << 8))));
  }
  return out;
}

void begin(Shell& s, ov::AddedFile f, bool put) {
  OwnRun& r = run();
  r.adding.emplace();
  r.adding->which = ++r.addings;
  r.adding->name = std::move(f.name);
  r.adding->put = put;
  r.adding->since = since_ms();
  r.adding->ref = recordings(s).file(std::string(f.bytes.begin(), f.bytes.end()));
  std::ranges::fill(f.bytes, std::uint8_t{0});
}

}  // namespace

bool own_free() { return run().read && !run().adding && !run().put_end; }

void own_put(Shell& s, ov::AddedFile file) { begin(s, std::move(file), true); }

std::optional<ov::FileEnded> own_put_ended() { return std::exchange(run().put_end, std::nullopt); }

bool own_place(std::string_view name) {
  OwnRun& r = run();
  // One that was removed and couldn't be deleted yet, or that waits to be written, is ours as well.
  const auto& ours = r.book.files();
  if (std::ranges::find(ours, name, &ev::OwnVoices::File::at) != ours.end() ||
      std::ranges::find(r.files, name, &ev::OwnVoices::Out::at) != r.files.end()) {
    return true;
  }
  r.book.lies(name);
  return false;
}

void own_asked(Shell& s, ov::Space& space) {
  OwnRun& r = run();
  en::shell::Recordings& reader = recordings(s);
  // One out of a folder ends first: it takes a moment, and the page waits longer than that.
  if (std::optional<ov::AddedFile> f = r.adding && r.adding->put ? std::nullopt : space.take_voice_file()) {
    if (r.adding && r.adding->ref != 0) reader.drop(r.adding->ref);  // of pages that are gone: nobody waits for it
    begin(s, std::move(*f), false);
  }
  if (!r.adding) return;
  OwnRun::Adding& a = *r.adding;
  std::optional<en::shell::Recordings::Heard> heard;
  if (a.ref != 0) heard = reader.take_heard(a.ref);
  if (!heard && !a.end && since_ms() - a.since > kAddMs) {
    if (a.ref != 0) reader.drop(a.ref);
    if (a.number != 0) {
      a.end = ov::FileEnd::NotKept;  // it is among the voices, and couldn't be written so far
    } else {
      // "Try once more" is what the page says now: this one must not come beside the one that is tried then.
      a.end = ov::FileEnd::Stopped;
      if (std::erase_if(r.judge, [&](const Unjudged& j) { return j.adding == a.which; }) == 0) r.dropped = a.which;
    }
  }
  if (heard) {
    a.ref = 0;
    if (const auto* const file = std::get_if<PlayerFile>(&heard->what)) {
      a.millis = file->millis;
      a.longer = file->longer;
      if (file->why == PlayerFile::Why::Ok) {
        r.judge.push_back({a.which, a.name, sound_of(*file)});
      } else {
        a.end = unread(*file);
      }
    } else {
      const auto* const word = std::get_if<std::string_view>(&heard->what);
      const bool missing = word != nullptr && (*word == "no_program" || *word == "release");
      a.end = missing ? ov::FileEnd::NoReader : ov::FileEnd::Stopped;
    }
  }
  if (!a.end) return;
  const ov::FileEnded how{*a.end, a.number != 0 ? a.name : std::string(), a.kept_ms, a.millis > a.kept_ms + 1000,
                          a.longer};
  if (a.put) {
    r.put_end = how;
  } else {
    space.voice_file_ended(how);
  }
  r.adding.reset();
}

}  // namespace eldennet
