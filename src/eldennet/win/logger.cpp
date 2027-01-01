// The scrubbed logger (dll.hpp; ARCH §1.2's T11): any thread pushes a line onto a ring of fixed lines and never waits;
// T11 writes them to logs\eldennet.log as `[date time] ELDENNET <event> key=value ... t=<ms>` (log_stamp.hpp: when the
// line was made, by the PC's clock), rotating it past its size (one older file kept), and the model calls' entries to
// requests.log and replies.log beside it (callfiles.hpp, O240). Each file, and each start of the game in one, begins with
// a line that names the build (`log version=...`; the owner, 2026-12-25). Lines made before the logger starts (T1's Pin and Gate)
// wait in the ring, so a second copy, which never starts it, never writes to the shared log (ARCH §3.2's Safety). When
// the ring is full a line is dropped and counted.
#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <deque>

#include "dll.hpp"
#include "en/core/profile.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/proto/log_stamp.hpp"
#include "en/shell/report.hpp"

namespace eldennet {

namespace {

// The file's size before it is put aside. A round's log goes back to us whole and may hold thousands of lines more: one
// answer of a search is a few MiB. (The launcher sends 16 MiB of a log at the most.)
#if EN_PROBE
constexpr std::uint64_t kRotateBytes = 8u << 20;
#else
constexpr std::uint64_t kRotateBytes = 1u << 20;
#endif

// Made on first use by a constant-initialised pointer and never freed (R14).
constinit std::atomic<en::shell::LogRing*> g_ring{nullptr};
// The lines T11 wrote, for T6's logs stream (EldenNet's pages, System › Logs): T11 the producer, T6 the consumer; a
// line that finds it full is not offered (the page's ring is 500 rows; T6 drains this one every wake).
using TailRing = en::shell::SpscRing<en::shell::LogEntry, 256>;
constinit std::atomic<TailRing*> g_tail{nullptr};
// settings.toml's edits from the pages, posted by T6 and written here, off the core thread (D14): the newest batch
// only, each holding every edit of the session so far.
constinit std::atomic<std::vector<en::shell::SettingsEdit>*> g_edits{nullptr};
constinit wchar_t g_settings[MAX_PATH] = {};
// The AI pages' changes to providers.toml and secrets.toml, posted by T6 (a list pushed without a lock) and made here
// in the order posted.
struct AiWriteNode {
  AiWriteNode* next = nullptr;
  AiWrite write;
};
constinit std::atomic<AiWriteNode*> g_ai_writes{nullptr};
// The profile editor's writes (profiles.cpp): T6 the producer, T11 the consumer, eight at most waiting (C17); and what T11
// made of each, back to T6.
using ProfileRing = en::shell::SpscRing<ProfileWrite, 8>;
using ProfileDoneRing = en::shell::SpscRing<ProfileWritten, 8>;
constinit std::atomic<ProfileRing*> g_profile_writes{nullptr};
constinit std::atomic<ProfileDoneRing*> g_profile_done{nullptr};
// The bug report to save (report.cpp), one at a time, and what T11 made of it.
constinit std::atomic<ReportWrite*> g_report_write{nullptr};
constinit std::atomic<ReportWritten*> g_report_done{nullptr};
// The folder to open (System › Logs, Voice › Text-to-speech), and how that went.
enum class FolderOpen : std::uint8_t { None, Logs, Voices, Opened, Failed };
constinit std::atomic<FolderOpen> g_folder{FolderOpen::None};
constinit std::atomic<std::wstring*> g_folder_below{nullptr};  // set before g_folder is, by T6 alone
// The calls' entries for requests.log and replies.log (callfiles.hpp), posted by T6 like the AI pages' changes and
// written here in the order posted; a node with no text is a forget: both files go. Bytes waiting are counted.
struct CallEntryNode {
  CallEntryNode* next = nullptr;
  en::shell::CallFile file = en::shell::CallFile::Requests;
  bool forget = false;
  std::string text;
};
constinit std::atomic<CallEntryNode*> g_call_entries{nullptr};
constinit std::atomic<std::size_t> g_call_waiting{0};
constinit std::atomic<bool> g_call_left_out{false};  // said once a session
constinit wchar_t g_call_folder[MAX_PATH] = {};      // the log's own, with its last backslash
constinit wchar_t g_call_prefix[32] = {};            // nothing in the game, "dashboard-" off game
constinit bool g_call_begun[en::shell::kCallFileNames.size()] = {};  // T11's: the last run's file is moved aside
constinit wchar_t g_ai_folder[MAX_PATH] = {};
constinit bool g_probe_build = false;
constinit std::atomic<int> g_level{static_cast<int>(en::shell::LogLevel::Info)};
constinit std::atomic<bool> g_started{false};
constinit std::atomic<bool> g_working{false};  // T11 is at a round: what it took is not yet written
#if EN_PROBE
// A read round has left (Shell::round_left): the log is closed for good, and a line logged after it is dropped and
// counted, never written.
constinit std::atomic<bool> g_closed{false};
constinit std::atomic<std::uint64_t> g_dropped_closed{0};
#endif
constinit wchar_t g_file[MAX_PATH] = {};
constinit wchar_t g_older[MAX_PATH] = {};

en::shell::LogRing* ring() noexcept {
  en::shell::LogRing* r = g_ring.load(std::memory_order_acquire);
  if (r != nullptr) return r;
  auto* made = new (std::nothrow) en::shell::LogRing();
  if (made == nullptr) return nullptr;
  if (!g_ring.compare_exchange_strong(r, made, std::memory_order_acq_rel)) {
    delete made;  // another thread made it first
    return r;
  }
  return made;
}

TailRing* tail() noexcept {
  TailRing* t = g_tail.load(std::memory_order_acquire);
  if (t != nullptr) return t;
  auto* made = new (std::nothrow) TailRing();
  if (made == nullptr) return nullptr;
  if (!g_tail.compare_exchange_strong(t, made, std::memory_order_acq_rel)) {
    delete made;
    return t;
  }
  return made;
}

// What became of a change to one of the config folder's files. Waits: the file could not be read or written now, so the
// change is kept and tried again; the first time alone is logged. Refused: the file as it stands, or the change, can't be
// taken, which another try would not mend.
enum class Made : std::uint8_t { Yes, Waits, Refused };
Made made_of(bool held, bool edited, bool wrote) noexcept {
  return held ? Made::Waits : !edited ? Made::Refused : wrote ? Made::Yes : Made::Waits;
}
void log_made(en::shell::Line line, Made made, bool held, std::string_view refused, bool again) {
  if (made == Made::Waits && again) return;
  log(line.flag("ok", made == Made::Yes).word("why", made == Made::Yes ? "none" : held ? "held"
                                                     : made == Made::Waits ? "write" : refused),
      made == Made::Yes ? en::shell::LogLevel::Info : en::shell::LogLevel::Warn);
}

// One batch of the pages' edits written to settings.toml: read again, edited (en_shell's edit_settings, which never
// writes over a file the parse refuses), written beside it and renamed over it.
Made write_settings(const std::vector<en::shell::SettingsEdit>& edits, bool again) {
  const std::wstring file(g_settings);
  if (file.empty()) return Made::Refused;
  const ConfigText now = read_config(file, en::shell::kMaxSettingsBytes);
  en::shell::EditedSettings edited;
  bool wrote = false;
  if (!now.held) {
    edited = en::shell::edit_settings(now.text.value_or(""), edits, g_probe_build);
    const std::size_t cut = file.find_last_of(L'\\');
    if (edited.ok && cut != std::wstring::npos) (void)make_dirs(file.substr(0, cut));
    wrote = edited.ok && write_text(file, edited.text);
  }
  const Made made = made_of(now.held, edited.ok, wrote);
  log_made(en::shell::Line("settings_write").num("keys", edits.size()), made, now.held, edited.why, again);
  return made;
}

// One of the AI pages' changes, made on the file as it is now (read again, en-llm's edit, written beside it and renamed
// over it); a file whose text fails its checks is never written over. secrets.toml gets this user's access alone.
Made write_ai(const AiWrite& w, bool again) {
  const std::wstring folder(g_ai_folder);
  if (folder.empty()) return Made::Refused;
  (void)make_dirs(folder);
  constexpr std::size_t kMax = 64u << 10;
  if (w.file == AiWrite::File::Providers) {
    const std::wstring file = folder + L"\\providers.toml";
    const ConfigText now = read_config(file, kMax);
    en::llm::EditedText edited;
    if (!now.held) edited = en::llm::edit_providers(now.text.value_or(""), w.edit);
    const Made made = made_of(now.held, edited.ok, edited.ok && write_text(file, edited.text));
    log_made(en::shell::Line("ai_write").word("file", "providers"), made, now.held, edited.why, again);
    return made;
  }
  const std::wstring file = folder + L"\\secrets.toml";
  ConfigText now = read_config(file, kMax);
  const en::llm::Secret keys(now.text ? std::move(*now.text) : std::string());
  en::llm::EditedSecrets edited;
  if (!now.held) edited = en::llm::edit_secrets(keys.reveal(), w.name, w.key ? &*w.key : nullptr);
  const Made made = made_of(now.held, edited.ok, edited.ok && write_private(file, edited.text.reveal()));
  log_made(en::shell::Line("ai_write").word("file", "secrets"), made, now.held, edited.why, again);
  return made;
}

// The changes that wait to be written, T11's alone: settings.toml's newest batch, which holds every edit of the session,
// and for each of the AI files its own, in the order they were made, each on the file as the one before it leaves it: a
// file that can't be written holds up no other. `unsaved` reads which files one could not be written to.
constexpr std::uint64_t kTryAgainMs = 5000;
constinit std::atomic<bool> g_unsaved_settings{false}, g_unsaved_providers{false}, g_unsaved_secrets{false};
constinit std::atomic<std::uint64_t> g_saved_ms{0};

struct Waiting {
  std::optional<std::vector<en::shell::SettingsEdit>> settings;
  std::uint64_t settings_at = 0;  // the next try (mono_ms), 0 at once
  struct File {
    std::deque<AiWrite> changes;
    std::uint64_t at = 0;
  };
  File providers, secrets;

  void take(AiWrite w) { (w.file == AiWrite::File::Providers ? providers : secrets).changes.push_back(std::move(w)); }

  void write(std::uint64_t now) {
    if (settings && now >= settings_at) {
      if (write_settings(*settings, settings_at != 0) == Made::Waits) {
        settings_at = now + kTryAgainMs;
      } else {
        settings.reset();
        if (settings_at != 0) g_saved_ms.store(since_ms(), std::memory_order_release);
        settings_at = 0;
      }
      g_unsaved_settings.store(settings_at != 0, std::memory_order_release);
    }
    for (File* f : {&providers, &secrets}) {
      while (!f->changes.empty() && now >= f->at) {
        if (write_ai(f->changes.front(), f->at != 0) == Made::Waits) {
          f->at = now + kTryAgainMs;
        } else {
          f->changes.pop_front();
          if (f->at != 0) g_saved_ms.store(since_ms(), std::memory_order_release);
          f->at = 0;
        }
      }
    }
    g_unsaved_providers.store(providers.at != 0, std::memory_order_release);
    g_unsaved_secrets.store(secrets.at != 0, std::memory_order_release);
  }
};

template <class R>
R* ring_of(std::atomic<R*>& slot) noexcept {
  R* r = slot.load(std::memory_order_acquire);
  if (r != nullptr) return r;
  auto* made = new (std::nothrow) R();
  if (made == nullptr) return nullptr;
  if (!slot.compare_exchange_strong(r, made, std::memory_order_acq_rel)) {
    delete made;
    return r;
  }
  return made;
}

// A layer's path, checked again here: a persona's or a character's file in the overrides' layers folder (profile.hpp's
// layer_target, which reads the path), nothing else.
bool layer_rel(std::string_view rel) { return en::core::layer_target(rel).has_value(); }

// One of the profile editor's changes, made on the file as it is now (NPC §4.7's save path). The previous version stays
// as <file>.bak; a removal leaves the file as the .bak; a read of the .bak gives its text, at most 8 KB. The editor
// also saves over a file that the load refused, by hand and too long or broken: that one stays as <file>.old besides.
ProfileWritten write_profile(const ProfileWrite& w) {
  ProfileWritten out;
  out.token = w.token;
  if (w.folder.empty() || !layer_rel(w.rel)) return out;
  std::wstring rel(w.rel.begin(), w.rel.end());  // ASCII: checked above
  for (wchar_t& c : rel) c = c == L'/' ? L'\\' : c;
  const std::wstring file = w.folder + L"\\" + rel;
  const std::wstring bak = file + L".bak";
  switch (w.op) {
    case ProfileWrite::Op::Write: {
      const std::size_t cut = file.find_last_of(L'\\');
      (void)make_dirs(file.substr(0, cut));
      // The previous version, for restore; the editor's own files alone have a revision that can be read.
      out.ok = replace_kept(file, w.text, [](std::string_view was) { return en::core::layer_rev(was) != 0; });
      break;
    }
    case ProfileWrite::Op::Remove:
      out.ok = MoveFileExW(file.c_str(), bak.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
      break;
    case ProfileWrite::Op::ReadBak:
      if (std::optional<std::string> text = read_text(bak, 8u << 10)) {
        out.text = std::move(*text);
        out.ok = true;
      }
      break;
  }
  log(en::shell::Line("profile_file").word("op", w.op == ProfileWrite::Op::Write    ? "write"
                                                 : w.op == ProfileWrite::Op::Remove ? "remove"
                                                                                    : "read_bak")
          .flag("ok", out.ok).num("bytes", w.op == ProfileWrite::Op::ReadBak ? out.text.size() : w.text.size()),
      out.ok ? en::shell::LogLevel::Info : en::shell::LogLevel::Warn);
  return out;
}

std::wstring call_file(std::wstring_view prefix, std::size_t file, bool older) {
  const std::string_view name = en::shell::kCallFileNames[file];
  std::wstring path = std::wstring(g_call_folder).append(prefix);
  path.append(name.begin(), name.end());  // ASCII
  return path + (older ? L".1.log" : L".log");
}

// One entry put at the end of its file, opened for it alone: a call comes a few times a minute at most.
bool write_call_entry(std::size_t file, std::string_view text) {
  if (g_call_folder[0] == L'\0') return false;
  const std::wstring path = call_file(g_call_prefix, file, false);
  const std::wstring older = call_file(g_call_prefix, file, true);
  if (!g_call_begun[file]) {  // the run's first: what the last one left is kept beside it
    g_call_begun[file] = true;
    MoveFileExW(path.c_str(), older.c_str(), MOVEFILE_REPLACE_EXISTING);
  }
  HANDLE f = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;
  DWORD put = 0;
  const bool ok = WriteFile(f, text.data(), static_cast<DWORD>(text.size()), &put, nullptr) != 0 && put == text.size();
  LARGE_INTEGER size{};
  const bool full = GetFileSizeEx(f, &size) != 0 && static_cast<std::uint64_t>(size.QuadPart) > en::shell::kCallFileBytes;
  CloseHandle(f);
  if (full) MoveFileExW(path.c_str(), older.c_str(), MOVEFILE_REPLACE_EXISTING);
  return ok;
}

// A forget: what they hold can't be told apart by person, so every one goes, the game's and the dashboard's alike.
void forget_call_files() {
  bool ok = g_call_folder[0] != L'\0';
  for (const std::wstring_view prefix : {std::wstring_view(), std::wstring_view(L"dashboard-")}) {
    for (std::size_t file = 0; ok && file < en::shell::kCallFileNames.size(); ++file) {
      for (const bool older : {false, true}) {
        if (DeleteFileW(call_file(prefix, file, older).c_str()) == 0 && GetLastError() != ERROR_FILE_NOT_FOUND) ok = false;
      }
    }
  }
  if (g_call_folder[0] != L'\0') forget_logs_pack(g_call_folder);  // the archive of them all holds the same (O258)
  log(en::shell::Line("call_files").word("op", "forget").flag("ok", ok),
      ok ? en::shell::LogLevel::Info : en::shell::LogLevel::Warn);
}

// The report's file, made anew: a name taken already is passed over for the day's next, up to the 99th.
ReportWritten write_report(const ReportWrite& w) {
  ReportWritten out;
  const std::wstring stem = w.folder + L"\\";
  bool ok = !w.folder.empty() && make_dirs(w.folder);
  int copy = 0;
  while (ok && out.file.empty() && ++copy < 100) {
    const std::string name = en::shell::report_file(w.file, copy);
    const std::wstring path = stem + std::wstring(name.begin(), name.end());  // ASCII: the space made it
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
      ok = GetLastError() == ERROR_FILE_EXISTS;
      continue;
    }
    DWORD put = 0;
    ok = WriteFile(f, w.text.data(), static_cast<DWORD>(w.text.size()), &put, nullptr) != 0 && put == w.text.size();
    CloseHandle(f);
    if (ok) {
      out.file = name;
    } else {
      DeleteFileW(path.c_str());  // the part of it that was written
    }
  }
  log(en::shell::Line("report").flag("saved", !out.file.empty()).num("bytes", w.text.size()).num("copy", copy),
      out.file.empty() ? en::shell::LogLevel::Warn : en::shell::LogLevel::Info);
  return out;
}

// The PC's date and time at `at_ms` of the log's clock, a moment gone by: a line may have waited in the ring.
en::proto::LogTime time_at(std::uint64_t at_ms) noexcept {
  FILETIME file{};
  GetSystemTimeAsFileTime(&file);
  const std::uint64_t now_ms = since_ms();
  ULARGE_INTEGER at{};
  at.LowPart = file.dwLowDateTime;
  at.HighPart = file.dwHighDateTime;
  at.QuadPart -= (now_ms > at_ms ? now_ms - at_ms : 0) * 10'000;  // in steps of 100 ns
  file.dwLowDateTime = at.LowPart;
  file.dwHighDateTime = at.HighPart;
  SYSTEMTIME utc{}, t{};
  if (FileTimeToSystemTime(&file, &utc) == 0 || SystemTimeToTzSpecificLocalTime(nullptr, &utc, &t) == 0) {
    GetLocalTime(&t);
  }
  return {t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds};
}

HANDLE open_log() noexcept {
  HANDLE f = CreateFileW(g_file, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
  return f;
}

// The line each file and each start begins with: which build wrote what follows. Its bytes.
DWORD head_line(HANDLE f, bool goes_on) {
  if (f == INVALID_HANDLE_VALUE) return 0;
  char out[160];
  const std::uint64_t now = since_ms();
  const int n = std::snprintf(out, sizeof out, "%sELDENNET log version=%.*s part=%s t=%" PRIu64 "\r\n",
                              en::proto::stamp_text(time_at(now)).c_str(), static_cast<int>(kVersionLabel.size()),
                              kVersionLabel.data(), goes_on ? "goes_on" : "start", now);
  DWORD put = 0;
  if (n > 0) WriteFile(f, out, static_cast<DWORD>(n), &put, nullptr);
  return put;
}

DWORD WINAPI writer_main(void*) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, DWORD{1}, []() -> DWORD {
    HANDLE f = open_log();
    LARGE_INTEGER size{};
    std::uint64_t written = f != INVALID_HANDLE_VALUE && GetFileSizeEx(f, &size) ? static_cast<std::uint64_t>(size.QuadPart) : 0;
    written += head_line(f, false);
    en::shell::LogEntry e;
    char out[en::shell::kLineBytes + 96];
    Waiting waiting;
    for (;;) {
      g_working.store(true);  // before anything is taken, so that logger_busy never sees neither
      bool any = false;
      while (en::shell::LogRing* r = ring()) {
        if (!r->try_pop(e)) break;
        any = true;
        const int n = std::snprintf(out, sizeof out, "%sELDENNET %.*s t=%" PRIu64 "\r\n",
                                    en::proto::stamp_text(time_at(e.at_ms)).c_str(), static_cast<int>(e.len),
                                    e.text.data(), e.at_ms);
        if (n <= 0) continue;
        if (TailRing* t = tail()) (void)t->try_push(e);  // the pages' copy, written or not
        if (f == INVALID_HANDLE_VALUE) continue;
        DWORD put = 0;
        WriteFile(f, out, static_cast<DWORD>(n), &put, nullptr);
        written += put;
        if (written > kRotateBytes) {
          CloseHandle(f);
          MoveFileExW(g_file, g_older, MOVEFILE_REPLACE_EXISTING);
          f = open_log();
          written = head_line(f, true);
        }
      }
      if (any && f != INVALID_HANDLE_VALUE) FlushFileBuffers(f);
#if EN_PROBE
      // The round has left and nothing waits in the ring: the handle is closed, the log is never opened again,
      // and this thread only sleeps.
      if (Shell* sh = shell(); !any && sh != nullptr && sh->round_left.load(std::memory_order_acquire)) {
        g_closed.store(true, std::memory_order_release);
        // (A line that came between the last look at the ring and the closing is counted with the dropped.)
        while (en::shell::LogRing* r = ring()) {
          if (!r->try_pop(e)) break;
          g_dropped_closed.fetch_add(1, std::memory_order_relaxed);
        }
        if (f != INVALID_HANDLE_VALUE) {
          FlushFileBuffers(f);
          CloseHandle(f);
        }
        for (;;) Sleep(1000);
      }
#endif
      if (const std::unique_ptr<std::vector<en::shell::SettingsEdit>> edits{
              g_edits.exchange(nullptr, std::memory_order_acq_rel)}) {
        waiting.settings = std::move(*edits);
      }
      if (AiWriteNode* list = g_ai_writes.exchange(nullptr, std::memory_order_acq_rel)) {
        AiWriteNode* ordered = nullptr;  // pushed newest first: turned round, oldest first
        while (list != nullptr) {
          AiWriteNode* next = list->next;
          list->next = ordered;
          ordered = list;
          list = next;
        }
        while (ordered != nullptr) {
          AiWriteNode* next = ordered->next;
          waiting.take(std::move(ordered->write));
          delete ordered;
          ordered = next;
        }
      }
      waiting.write(mono_ms());
      if (CallEntryNode* list = g_call_entries.exchange(nullptr, std::memory_order_acq_rel)) {
        CallEntryNode* ordered = nullptr;  // pushed newest first: turned round, oldest first
        while (list != nullptr) {
          CallEntryNode* next = list->next;
          list->next = ordered;
          ordered = list;
          list = next;
        }
        bool ok = true;
        while (ordered != nullptr) {
          CallEntryNode* next = ordered->next;
          if (ordered->forget) {
            forget_call_files();
          } else {
            ok = write_call_entry(static_cast<std::size_t>(ordered->file), ordered->text) && ok;
            g_call_waiting.fetch_sub(ordered->text.size(), std::memory_order_relaxed);
          }
          delete ordered;
          ordered = next;
        }
        if (!ok && !g_call_left_out.exchange(true)) {
          log(en::shell::Line("call_files").word("op", "write").flag("ok", false), en::shell::LogLevel::Warn);
        }
      }
      if (ProfileRing* q = g_profile_writes.load(std::memory_order_acquire)) {
        ProfileWrite w;
        bool made = false;
        while (q->try_pop(w)) {
          ProfileWritten done = write_profile(w);
          if (ProfileDoneRing* back = ring_of(g_profile_done)) made = back->try_push(done) || made;
        }
        if (made) {
          if (Shell* sh = shell(); sh != nullptr && sh->wake != nullptr) SetEvent(sh->wake);  // T6 answers at once
        }
      }
      if (const std::unique_ptr<ReportWrite> w{g_report_write.exchange(nullptr, std::memory_order_acq_rel)}) {
        delete g_report_done.exchange(new ReportWritten(write_report(*w)), std::memory_order_acq_rel);
        if (Shell* sh = shell(); sh != nullptr && sh->wake != nullptr) SetEvent(sh->wake);  // T6 answers at once
      }
      if (const FolderOpen which = g_folder.load(std::memory_order_acquire);
          which == FolderOpen::Logs || which == FolderOpen::Voices) {
        const Shell* sh = shell();
        const bool logs = which == FolderOpen::Logs;
        std::wstring folder = sh == nullptr ? std::wstring() : logs ? sh->paths.data + L"\\logs" : voices_folder(*sh);
        const std::unique_ptr<std::wstring> below{g_folder_below.exchange(nullptr, std::memory_order_acq_rel)};
        if (below && !folder.empty()) folder += L"\\" + *below;
        // The recordings' folder is the player's to fill, so nothing has made it before; T10 sees it come.
        if (!logs && !folder.empty()) (void)make_dirs(folder);
        const bool ok = !folder.empty() && open_folder(folder);
        log(en::shell::Line("folder").word("which", logs ? "logs" : "voices").flag("opened", ok), en::shell::LogLevel::Info);
        g_folder.store(ok ? FolderOpen::Opened : FolderOpen::Failed, std::memory_order_release);
        if (sh != nullptr && sh->wake != nullptr) SetEvent(sh->wake);  // T6 answers at once
      }
      g_working.store(false);
      Sleep(50);
    }
  });
}

}  // namespace

void log(const en::shell::Line& line, en::shell::LogLevel level) noexcept {
  if (static_cast<int>(level) > g_level.load(std::memory_order_relaxed)) return;
#if EN_PROBE
  if (g_closed.load(std::memory_order_acquire)) {
    g_dropped_closed.fetch_add(1, std::memory_order_relaxed);
    return;
  }
#endif
  if (en::shell::LogRing* r = ring()) (void)r->try_push(line.text(), since_ms(), level);
}

void set_log_level(en::shell::LogLevel level) noexcept { g_level.store(static_cast<int>(level), std::memory_order_relaxed); }

bool take_log_tail(en::shell::LogEntry& out) noexcept {
  TailRing* t = g_tail.load(std::memory_order_acquire);
  return t != nullptr && t->try_pop(out);
}

void set_settings_file(const std::wstring& path, bool probe_build) noexcept {
  if (path.size() >= MAX_PATH) return;
  path.copy(g_settings, path.size());
  g_probe_build = probe_build;
}

void post_settings_write(std::vector<en::shell::SettingsEdit> edits) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    auto* batch = new std::vector<en::shell::SettingsEdit>(std::move(edits));
    delete g_edits.exchange(batch, std::memory_order_acq_rel);  // an older batch not yet written: this one holds it all
  });
}

Unsaved unsaved() noexcept {
  return {g_unsaved_settings.load(std::memory_order_acquire), g_unsaved_providers.load(std::memory_order_acquire),
          g_unsaved_secrets.load(std::memory_order_acquire), g_saved_ms.load(std::memory_order_acquire)};
}

void set_ai_folder(const std::wstring& config) noexcept {
  if (config.size() >= MAX_PATH) return;
  config.copy(g_ai_folder, config.size());
}

void post_ai_write(AiWrite write) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    auto* node = new AiWriteNode();
    node->write = std::move(write);
    node->next = g_ai_writes.load(std::memory_order_relaxed);
    while (!g_ai_writes.compare_exchange_weak(node->next, node, std::memory_order_release, std::memory_order_relaxed)) {
    }
  });
}

namespace {

void push_call_node(CallEntryNode* node) noexcept {
  node->next = g_call_entries.load(std::memory_order_relaxed);
  while (!g_call_entries.compare_exchange_weak(node->next, node, std::memory_order_release, std::memory_order_relaxed)) {
  }
}

}  // namespace

void post_call_entry(en::shell::CallFile file, std::string text) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (text.empty()) return;
    if (g_call_waiting.load(std::memory_order_relaxed) + text.size() > en::shell::kCallFileWaiting) {
      if (!g_call_left_out.exchange(true)) {
        log(en::shell::Line("call_files").word("op", "wait").flag("ok", false), en::shell::LogLevel::Warn);
      }
      return;
    }
    auto* node = new CallEntryNode();
    node->file = file;
    node->text = std::move(text);
    g_call_waiting.fetch_add(node->text.size(), std::memory_order_relaxed);
    push_call_node(node);
  });
}

void post_call_files_forget() noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    auto* node = new CallEntryNode();
    node->forget = true;
    push_call_node(node);
  });
}

std::string local_time_text() { return en::proto::time_text(time_at(since_ms())); }

bool post_profile_write(ProfileWrite& write) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, false, [&] {
    ProfileRing* q = ring_of(g_profile_writes);
    return q != nullptr && q->try_push(write);
  });
}

bool take_profile_written(ProfileWritten& out) noexcept {
  ProfileDoneRing* back = g_profile_done.load(std::memory_order_acquire);
  return back != nullptr && back->try_pop(out);
}

bool post_report_write(ReportWrite write) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, false, [&] {
    auto w = std::make_unique<ReportWrite>(std::move(write));
    ReportWrite* none = nullptr;
    if (!g_report_write.compare_exchange_strong(none, w.get(), std::memory_order_acq_rel)) return false;
    (void)w.release();  // T11's now
    return true;
  });
}

bool take_report_written(ReportWritten& out) noexcept {
  const std::unique_ptr<ReportWritten> done{g_report_done.exchange(nullptr, std::memory_order_acq_rel)};
  if (done) out = std::move(*done);
  return done != nullptr;
}

bool post_folder(en::overlay::Folder which, std::wstring below) {
  if (g_folder.load(std::memory_order_acquire) != FolderOpen::None) return false;  // T6 alone sets it back to None
  delete g_folder_below.exchange(below.empty() ? nullptr : new std::wstring(std::move(below)), std::memory_order_acq_rel);
  g_folder.store(which == en::overlay::Folder::Logs ? FolderOpen::Logs : FolderOpen::Voices, std::memory_order_release);
  return true;
}

std::optional<bool> take_folder_opened() noexcept {
  for (const FolderOpen end : {FolderOpen::Opened, FolderOpen::Failed}) {
    FolderOpen seen = end;
    if (g_folder.compare_exchange_strong(seen, FolderOpen::None, std::memory_order_acq_rel)) {
      return end == FolderOpen::Opened;
    }
  }
  return std::nullopt;
}

std::uint64_t log_dropped() noexcept {
  en::shell::LogRing* r = g_ring.load(std::memory_order_acquire);
#if EN_PROBE
  return (r == nullptr ? 0 : r->dropped()) + g_dropped_closed.load(std::memory_order_relaxed);
#else
  return r == nullptr ? 0 : r->dropped();
#endif
}

bool logger_busy() noexcept {
  if (!g_started.load()) return false;
  // The queues first: one T11 has emptied by then was taken after it said it was working.
  if (const en::shell::LogRing* r = g_ring.load(); r != nullptr && r->waiting()) return true;
  if (g_edits.load() != nullptr || g_ai_writes.load() != nullptr || g_report_write.load() != nullptr) return true;
  if (g_call_entries.load() != nullptr) return true;
  if (const ProfileRing* q = g_profile_writes.load(); q != nullptr && q->size() != 0) return true;
  return g_working.load();
}

bool start_logger(const std::wstring& folder, const wchar_t* name) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, false, [&] {
    if (g_started.exchange(true)) return true;
    const std::wstring file = folder + L"\\" + name + L".log";
    const std::wstring older = folder + L"\\" + name + L".1.log";
    if (folder.empty() || file.size() >= MAX_PATH || older.size() >= MAX_PATH || !make_dirs(folder)) return false;
    file.copy(g_file, file.size());
    older.copy(g_older, older.size());
    // The calls' files, beside it (callfiles.hpp): the game's by their plain names, the dashboard's with its own.
    const std::wstring prefix = std::wstring_view(name) == L"eldennet" ? std::wstring() : std::wstring(name) + L"-";
    if (folder.size() + prefix.size() + 24 < MAX_PATH && prefix.size() < std::size(g_call_prefix)) {
      (folder + L"\\").copy(g_call_folder, folder.size() + 1);
      prefix.copy(g_call_prefix, prefix.size());
    }
    HANDLE t = CreateThread(nullptr, 0, &writer_main, nullptr, 0, nullptr);
    if (t == nullptr) return false;
    CloseHandle(t);
    return true;
  });
}

}  // namespace eldennet
