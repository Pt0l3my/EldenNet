// The player's own voice files (O277; proposal 0022), as the DLL has them: en-voice's OwnVoices on T6; its files written,
// read and judged by T10 in the voices folder's `custom`, a folder for each person, with the list of them beside.
//
// The log has numbers alone: never whose a file is, nor what it says.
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
using Want = ev::OwnVoices::Want;

// Somebody's sound that is to be judged, and what came of it.
struct Judged {
  std::string person;
  std::optional<ev::VoiceFile> file;
};
struct Unjudged {
  std::string person;
  ev::Sound sound;
};

}  // namespace

struct OwnRead {
  std::optional<std::string> kept;  // once, at the start
  std::optional<Want> of;
  std::optional<ev::Sound> sound;  // of `of`: none, and the file is gone
  std::optional<Judged> judged;
  std::optional<bool> wrote;  // the work's files and their list, all of them
};
struct OwnWork {
  std::vector<ev::OwnVoices::Out> files;
  std::optional<std::string> kept;
  std::optional<Want> want;
  std::optional<Unjudged> judge;
};

namespace {

constexpr std::size_t kListMax = std::size_t{4} << 20;  // files.json
constexpr std::uint64_t kAddMs = 80'000;  // for a file that is added, before GraceUI answers for us (90 s)

struct OwnRun {
  ev::OwnVoices book;
  bool read = false;
  std::vector<ev::OwnVoices::Out> files;  // to write, until T10 has taken the last work
  std::optional<std::string> kept;
  std::vector<Unjudged> judge;
  std::optional<Want> asked;  // what T10 reads now
  bool judging = false;
  bool writing = false;
  std::uint64_t given = 0;

  // The file being added, one at a time as the page has it: with the reader, then with T10, then written.
  struct Adding {
    std::string person;
    bool put = false;  // out of their folder: no page waits for it
    std::uint64_t since = 0;
    std::uint32_t ref = 0;      // the reader's, until it has answered
    std::uint32_t millis = 0;
    bool longer = false;
    std::uint32_t number = 0;   // once it is theirs
    std::uint32_t kept_ms = 0;
    bool given = false;         // to T10, to be written
    std::optional<ov::FileEnd> end;
  };
  std::optional<Adding> adding;
  std::optional<ov::FileEnded> put_end;  // of one that came out of a folder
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

// OwnVoices takes ids of small letters, digits, `_` and `-` alone, so that each is a folder's name as it stands.
std::wstring wide_id(std::string_view id) {
  std::wstring out;
  for (const char c : id) {
    const bool good = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    if (!good) return {};
    out.push_back(static_cast<wchar_t>(c));
  }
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
    const std::wstring root = own_folder(s);
    auto read = std::make_unique<OwnRead>();
    read->kept = root.empty() ? std::string() : read_text(root + L"\\files.json", kListMax).value_or(std::string());
    hand_over(s, std::move(read));
  });
}

void work_own(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const std::unique_ptr<OwnWork> work(s.own_work.exchange(nullptr, std::memory_order_acq_rel));
    if (!work) return;
    const std::wstring root = own_folder(s);
    std::uint32_t wrote = 0, gone = 0, failed = 0;
    const bool writes = !work->files.empty() || work->kept;
    if (writes && (root.empty() || !make_dirs(root))) {  // T6 waits for the answer all the same
      ++failed;
      work->files.clear();
      work->kept.reset();
    }
    for (const ev::OwnVoices::Out& f : work->files) {
      const std::wstring id = wide_id(f.id);
      if (id.empty()) continue;
      const std::wstring folder = root + L"\\" + id, path = folder + L"\\" + std::to_wstring(f.number) + L".wav";
      if (f.wav.empty()) {
        DeleteFileW(path.c_str());
        ++gone;
        continue;
      }
      ++(make_dirs(folder) && write_text(path, f.wav) ? wrote : failed);
    }
    if (work->kept && !write_text(root + L"\\files.json", *work->kept)) ++failed;
    if (writes) {
      log(Line("own_voices_kept").num("wrote", wrote).num("gone", gone).num("failed", failed),
          failed != 0 ? LogLevel::Warn : LogLevel::Debug);
    }
    auto read = std::make_unique<OwnRead>();
    if (writes) read->wrote = failed == 0;
    if (!work->want && !work->judge && !read->wrote) return;
    if (work->want) {
      read->of = work->want;
      const std::wstring id = wide_id(work->want->id);
      const std::optional<std::string> wav =
          id.empty() || root.empty()
              ? std::nullopt
              : read_text(root + L"\\" + id + L"\\" + std::to_wstring(work->want->number) + L".wav",
                          ev::kSampleMaxBytes);
      if (wav) read->sound = ev::read_wav(*wav);
    }
    if (work->judge) {
      const std::uint64_t at = since_ms();
      const double seconds = work->judge->sound.seconds();
      read->judged = Judged{std::move(work->judge->person), ev::kept_voice(std::move(work->judge->sound))};
      log(Line("own_voice_judged")
              .num("length_ms", static_cast<std::uint64_t>(seconds * 1000.0))
              .num("parts", read->judged->file ? read->judged->file->parts.size() : 0)
              .num("ms", since_ms() - at));
    }
    hand_over(s, std::move(read));
  });
}

bool own_tick(Shell& s) {
  OwnRun& r = run();
  if (std::unique_ptr<OwnRead> read{s.own_next.exchange(nullptr, std::memory_order_acq_rel)}) {
    if (read->kept && !r.read) {
      r.book.read_kept(*read->kept);
      r.read = true;
      std::size_t files = 0, used = 0;
      for (const auto& [id, p] : r.book.people()) files += p.files.size(), used += p.use != 0 ? 1 : 0;
      log(Line("own_voices").num("people", r.book.people().size()).num("files", files).num("used", used));
    }
    if (read->of && r.asked == read->of) {
      r.asked.reset();
      r.book.told(*read->of, std::move(read->sound));
    }
    if (read->wrote) {
      r.writing = false;
      if (r.adding && r.adding->given) r.adding->end = *read->wrote ? ov::FileEnd::InUse : ov::FileEnd::NotKept;
    }
    if (read->judged) {
      r.judging = false;
      // Whoever asked may have gone; the file is kept all the same, as it was added.
      std::optional<OwnRun::Adding>& a = r.adding;
      const bool theirs = a && a->ref == 0 && a->person == read->judged->person;
      if (!read->judged->file) {
        if (theirs) a->end = ov::FileEnd::NoVoice;
      } else if (const auto number = r.book.add(read->judged->person, std::move(*read->judged->file)); !number) {
        if (theirs) a->end = ov::FileEnd::Full;
      } else if (theirs) {
        const ev::OwnVoices::File* const f = r.book.file(read->judged->person, *number);
        a->number = *number;
        a->kept_ms = f != nullptr ? f->length_ms : 0;
      }
    }
  }
  if (!r.read) return false;

  // Kept here until T10 has taken the work before it. A file's removal goes after its writing, and never before.
  for (ev::OwnVoices::Out& f : r.book.take_files()) {
    std::erase_if(r.files, [&](const auto& x) { return x.id == f.id && x.number == f.number; });
    r.files.push_back(std::move(f));
  }
  if (std::optional<std::string> kept = r.book.take_kept()) r.kept = std::move(kept);
  if (s.own_work.load(std::memory_order_acquire) == nullptr && !r.asked && !r.judging && !r.writing) {
    auto work = std::make_unique<OwnWork>();
    work->files = std::exchange(r.files, {});
    work->kept = std::exchange(r.kept, std::nullopt);
    r.writing = !work->files.empty() || work->kept;
    if (r.writing && r.adding && r.adding->number != 0) r.adding->given = true;
    if (!r.judge.empty()) {
      work->judge = std::move(r.judge.front());
      r.judge.erase(r.judge.begin());
      r.judging = true;
    }
    work->want = r.asked = r.book.want();
    if (!work->files.empty() || work->kept || work->want || work->judge) {
      s.own_work.store(work.release(), std::memory_order_release);
      if (s.watch_wake != nullptr) SetEvent(s.watch_wake);
    }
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

// One at a time. One that came before, of a page that is gone or out of a folder, gives way.
void begin(Shell& s, ov::AddedFile f, bool put) {
  OwnRun& r = run();
  en::shell::Recordings& reader = recordings(s);
  if (r.adding) {
    if (r.adding->ref != 0) reader.drop(r.adding->ref);
    if (r.adding->put) r.put_end = ov::FileEnded{ov::FileEnd::Stopped};
  }
  r.adding.emplace();
  r.adding->person = std::move(f.person);
  r.adding->put = put;
  r.adding->since = since_ms();
  r.adding->ref = reader.file(std::string(f.bytes.begin(), f.bytes.end()));
  std::ranges::fill(f.bytes, std::uint8_t{0});
}

}  // namespace

bool own_free() { return run().read && !run().adding && !run().put_end; }

void own_put(Shell& s, ov::AddedFile file) { begin(s, std::move(file), true); }

std::optional<ov::FileEnded> own_put_ended() { return std::exchange(run().put_end, std::nullopt); }

std::wstring own_files_folder(std::string_view person) {
  const std::wstring id = wide_id(person);
  return id.empty() ? id : L"custom\\" + id;
}

void own_asked(Shell& s, ov::Space& space) {
  OwnRun& r = run();
  en::shell::Recordings& reader = recordings(s);
  if (std::optional<ov::AddedFile> f = space.take_voice_file()) begin(s, std::move(*f), false);
  if (!r.adding) return;
  OwnRun::Adding& a = *r.adding;
  std::optional<en::shell::Recordings::Heard> heard;
  if (a.ref != 0) heard = reader.take_heard(a.ref);
  if (!heard && !a.end && since_ms() - a.since > kAddMs) {
    if (a.ref != 0) reader.drop(a.ref);
    a.end = ov::FileEnd::Stopped;
  }
  if (heard) {
    a.ref = 0;
    if (const auto* const file = std::get_if<PlayerFile>(&heard->what)) {
      a.millis = file->millis;
      a.longer = file->longer;
      if (file->why == PlayerFile::Why::Ok) {
        r.judge.push_back({a.person, sound_of(*file)});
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
  const ov::FileEnded how{*a.end, a.number, a.kept_ms, a.millis > a.kept_ms + 1000, a.longer};
  if (a.put) {
    r.put_end = how;
  } else {
    space.voice_file_ended(how);
  }
  r.adding.reset();
}

}  // namespace eldennet
