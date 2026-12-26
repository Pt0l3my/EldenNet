// Sound files that the player puts into a character's own folder by hand (O277; proposal 0022 §3), as the DLL has them:
// en-voice's PutIn on T6 says when to look and which file is next; T10 looks, reads and moves. A file goes the same way
// as one from the page's drop zone (own_voices.cpp), and is moved into the folder's `taken` once it is somebody's voice.
// Nothing of it is ever deleted here.
//
// The log has numbers and fixed words alone: never whose folder it is, nor what a file is called.
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "dll.hpp"
#include "en/overlay/space.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/voice/put_in.hpp"
#include "own_voices.hpp"

namespace eldennet {

namespace {

namespace ev = en::voice;
namespace ov = en::overlay;
using en::shell::Line;
using en::shell::LogLevel;

constexpr std::size_t kFileMost = std::size_t{32} << 20;  // as the drop zone's
constexpr std::uint64_t kToldMs = 120'000;

}  // namespace

// For T10: one of the three, for one person's folder.
struct PutWork {
  std::string person;
  std::optional<ev::PutIn::File> read, move;  // neither: look
};
struct PutRead {
  std::string person;
  std::vector<ev::PutIn::File> there;     // of a look
  std::optional<ev::PutIn::File> file;    // of a reading, with
  std::optional<std::string> bytes;       // what is in it; none: held by somebody
};

namespace {

struct PutRun {
  ev::PutIn in;
  bool out = false;                        // T10 has work of ours
  std::optional<PutWork> next;             // what it does after that
  std::optional<PutWork> taking;           // the file on its way to a voice
  std::string told_of, told;               // whose folder the last file was in, and what came of it,
  std::uint64_t told_at = 0;               // told for kToldMs, or until another page is opened
  std::uint64_t change = 0;
};
PutRun* g_put = nullptr;

PutRun& run() {
  if (g_put == nullptr) g_put = new PutRun();
  return *g_put;
}

// The file's words on the page; and whether it is to be left alone from now on, as it is.
void ended(PutRun& r, const ov::FileEnded& how) {
  PutWork t = std::move(*r.taking);
  r.taking.reset();
  r.told_of = t.person;
  r.told = ov::file_end_words(how, t.person == ov::kVoiceYou);
  r.told_at = since_ms();
  ++r.change;
  using End = ov::FileEnd;
  const bool now_not = how.end == End::NoReader || how.end == End::Stopped;
  if (now_not) {
    r.in.later(since_ms());
  } else {
    r.in.tried(t.person, *t.read);
  }
  log(Line("own_voice_put_in").flag("taken", how.end == End::InUse).flag("again", now_not));
  // One that couldn't be written yet is theirs all the same: taken once more, it would be there twice.
  if (how.end == End::InUse || how.end == End::NotKept) r.next = PutWork{std::move(t.person), std::nullopt, std::move(t.read)};
}

std::vector<ev::PutIn::File> there(const std::wstring& folder) {
  std::vector<ev::PutIn::File> out;
  WIN32_FIND_DATAW f{};
  HANDLE h = FindFirstFileW((folder + L"\\*").c_str(), &f);
  if (h == INVALID_HANDLE_VALUE) return out;
  do {
    if ((f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0) continue;
    if (!ev::PutIn::sound(f.cFileName)) continue;
    out.push_back({f.cFileName, (std::uint64_t{f.nFileSizeHigh} << 32) | f.nFileSizeLow,
                   (std::uint64_t{f.ftLastWriteTime.dwHighDateTime} << 32) | f.ftLastWriteTime.dwLowDateTime});
  } while (out.size() < ev::PutIn::kMost && FindNextFileW(h, &f) != FALSE);
  FindClose(h);
  return out;
}

// What is in it; nothing while anybody has it open for writing, as whoever still copies it has.
std::optional<std::string> read_settled(const std::wstring& path) {
  HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return std::nullopt;
  std::optional<std::string> out;
  LARGE_INTEGER size{};
  if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && static_cast<std::uint64_t>(size.QuadPart) <= kFileMost) {
    std::string bytes(static_cast<std::size_t>(size.QuadPart), '\0');
    DWORD got = 0;
    if (ReadFile(f, bytes.data(), static_cast<DWORD>(bytes.size()), &got, nullptr) && got == bytes.size()) {
      out = std::move(bytes);
    }
  }
  CloseHandle(f);
  return out;
}

// Into the folder's `taken`, under a name that is free there: never over another file.
bool move_aside(const std::wstring& folder, const std::wstring& name) {
  const std::wstring to = folder + L"\\taken";
  if (!make_dirs(to)) return false;
  const std::size_t dot = name.rfind(L'.');
  for (int n = 1; n <= 100; ++n) {
    const std::wstring other = n == 1 ? name : name.substr(0, dot) + L" (" + std::to_wstring(n) + L")" + name.substr(dot);
    if (MoveFileExW((folder + L"\\" + name).c_str(), (to + L"\\" + other).c_str(), 0) != FALSE) return true;
    const DWORD why = GetLastError();
    if (why != ERROR_ALREADY_EXISTS && why != ERROR_FILE_EXISTS) return false;
  }
  return false;
}

}  // namespace

void work_put(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const std::unique_ptr<PutWork> work(s.put_work.exchange(nullptr, std::memory_order_acq_rel));
    if (!work) return;
    auto read = std::make_unique<PutRead>();
    read->person = work->person;
    const std::wstring root = voices_folder(s), below = own_files_folder(work->person);
    if (!root.empty() && !below.empty()) {
      const std::wstring folder = root + L"\\" + below;
      if (work->move) {
        // Another file may have been put there by the same name meanwhile: that one hasn't been read.
        const std::vector<ev::PutIn::File> now = there(folder);
        const bool same = std::ranges::find(now, *work->move) != now.end();
        if (!same || !move_aside(folder, work->move->name)) log(Line("own_voice_left_in"), LogLevel::Warn);
      } else if (work->read) {
        read->file = work->read;
        read->bytes = read_settled(folder + L"\\" + work->read->name);
      } else {
        read->there = there(folder);
      }
    }
    const std::unique_ptr<PutRead> older(s.put_next.exchange(read.release(), std::memory_order_acq_rel));
    SetEvent(s.wake);
  });
}

void put_in_asked(Shell& s, ov::Space& space) {
  PutRun& r = run();
  if (std::unique_ptr<PutRead> read{s.put_next.exchange(nullptr, std::memory_order_acq_rel)}) {
    r.out = false;
    if (read->file) {
      if (read->bytes && own_free()) {
        own_put(s, {r.taking->person, std::vector<std::uint8_t>(read->bytes->begin(), read->bytes->end())});
      } else {
        r.taking.reset();  // held for the moment, or the page has sent one meanwhile: found again at the next look
      }
      if (read->bytes) std::ranges::fill(*read->bytes, '\0');
    } else if (!r.taking && !r.next && own_free()) {
      std::erase_if(read->there, [&](const ev::PutIn::File& f) {
        const std::uint32_t number = ev::PutIn::number(f.name);
        return number != 0 && own_number(read->person, number);
      });
      if (std::optional<ev::PutIn::File> f = r.in.seen(read->person, std::move(read->there))) {
        const bool large = f->size > kFileMost;
        r.taking = PutWork{std::move(read->person), std::move(f), std::nullopt};
        if (large) {
          ended(r, {ov::FileEnd::TooLarge});
        } else {
          r.next = r.taking;
        }
      }
    }
  }
  if (!r.told.empty() && (space.sample_person() != r.told_of || since_ms() - r.told_at > kToldMs)) {
    r.told.clear();
    ++r.change;
  }
  if (r.taking) {
    if (const std::optional<ov::FileEnded> how = own_put_ended()) ended(r, *how);
  }
  if (r.out) return;
  if (!r.next && !r.taking && own_free()) {
    const ov::SampleFacts* const facts = voice_samples(s);
    const std::string_view open = space.sample_person();
    const bool ours = facts != nullptr && ov::file_refusal(*facts, open).empty();
    if (std::optional<std::string> who = r.in.look(ours ? open : std::string_view(), since_ms())) {
      r.next = PutWork{std::move(*who), std::nullopt, std::nullopt};
    }
  }
  if (!r.next) return;
  s.put_work.store(new PutWork(*std::exchange(r.next, std::nullopt)), std::memory_order_release);
  r.out = true;
  if (s.watch_wake != nullptr) SetEvent(s.watch_wake);
}

std::string_view put_in_words(std::string_view person) { return run().told_of == person ? run().told : std::string_view(); }
std::uint64_t put_in_change() { return run().change; }

}  // namespace eldennet
