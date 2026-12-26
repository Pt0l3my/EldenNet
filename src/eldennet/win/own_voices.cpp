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
#include "en/proto/ffi_guard.hpp"
#include "own_voices.hpp"

namespace eldennet {

namespace {

namespace ev = en::voice;
using en::shell::Line;
using en::shell::LogLevel;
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
};
struct OwnWork {
  std::vector<ev::OwnVoices::Out> files;
  std::optional<std::string> kept;
  std::optional<Want> want;
  std::optional<Unjudged> judge;
};

namespace {

constexpr std::size_t kListMax = std::size_t{4} << 20;  // files.json

struct OwnRun {
  ev::OwnVoices book;
  bool read = false;
  std::vector<ev::OwnVoices::Out> files;  // to write, until T10 has taken the last work
  std::optional<std::string> kept;
  std::vector<Unjudged> judge;
  std::optional<Want> asked;  // what T10 reads now
  bool judging = false;
  std::optional<OwnAdded> added;
  std::uint64_t given = 0;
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
    if (root.empty()) return;
    auto read = std::make_unique<OwnRead>();
    read->kept = read_text(root + L"\\files.json", kListMax).value_or(std::string());
    hand_over(s, std::move(read));
  });
}

void work_own(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const std::unique_ptr<OwnWork> work(s.own_work.exchange(nullptr, std::memory_order_acq_rel));
    if (!work) return;
    const std::wstring root = own_folder(s);
    if (root.empty()) return;
    std::uint32_t wrote = 0, gone = 0, failed = 0;
    if ((!work->files.empty() || work->kept) && !make_dirs(root)) ++failed;
    for (const ev::OwnVoices::Out& f : work->files) {
      const std::wstring id = wide_id(f.id);
      if (id.empty()) continue;
      const std::wstring folder = root + L"\\" + id, path = folder + L"\\" + std::to_wstring(f.number) + L".wav";
      if (f.wav.empty()) {
        DeleteFileW(path.c_str());
        RemoveDirectoryW(folder.c_str());  // once nothing is in it
        ++gone;
        continue;
      }
      ++(make_dirs(folder) && write_text(path, f.wav) ? wrote : failed);
    }
    if (work->kept && !write_text(root + L"\\files.json", *work->kept)) ++failed;
    if (!work->files.empty() || work->kept) {
      log(Line("own_voices_kept").num("wrote", wrote).num("gone", gone).num("failed", failed),
          failed != 0 ? LogLevel::Warn : LogLevel::Debug);
    }
    if (!work->want && !work->judge) return;
    auto read = std::make_unique<OwnRead>();
    if (work->want) {
      read->of = work->want;
      const std::wstring id = wide_id(work->want->id);
      const std::optional<std::string> wav =
          id.empty() ? std::nullopt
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
    if (read->judged) {
      r.judging = false;
      const bool voice = read->judged->file.has_value();
      const ev::OwnVoices::Person* const p = r.book.person(read->judged->person);
      const bool full = p != nullptr && p->files.size() >= ev::OwnVoices::kFilesEach;
      const bool added = voice && r.book.add(read->judged->person, std::move(*read->judged->file)).has_value();
      r.added = added ? OwnAdded::Good : !voice ? OwnAdded::NoVoice : full ? OwnAdded::Full : OwnAdded::NotKept;
    }
  }
  if (!r.read) return false;

  // Kept here until T10 has taken the work before it. A file's removal goes after its writing, and never before.
  for (ev::OwnVoices::Out& f : r.book.take_files()) {
    std::erase_if(r.files, [&](const auto& x) { return x.id == f.id && x.number == f.number; });
    r.files.push_back(std::move(f));
  }
  if (std::optional<std::string> kept = r.book.take_kept()) r.kept = std::move(kept);
  if (s.own_work.load(std::memory_order_acquire) == nullptr && !r.asked && !r.judging) {
    auto work = std::make_unique<OwnWork>();
    work->files = std::exchange(r.files, {});
    work->kept = std::exchange(r.kept, std::nullopt);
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

void own_add(std::string_view person, ev::Sound sound) {
  run().added.reset();
  run().judge.push_back({std::string(person), std::move(sound)});
}

std::optional<OwnAdded> own_added() { return std::exchange(run().added, std::nullopt); }

}  // namespace eldennet
