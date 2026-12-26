// The logs of the last sessions as one file (System › Logs; O258): every log in %APPDATA%\EldenNet\logs, the crash
// watcher's records and GraceUI's own log, packed into one .7z by EldenNet's own writer (archive.hpp).
//
// - **Where it goes.** For a page in this PC's browser it is made in memory and handed over with the answer (GraceUI's
//   D464): the browser saves it, and nothing of it is written here. For the menu in the game, which can save nothing, it
//   is written beside the logs and their folder opens; one past GraceUI's 64 MiB goes there too.
//
// - **On a thread of its own**, at the lowest rank and begun by the press alone: the logs' thread goes on writing them
//   meanwhile, and what it adds stands in the archive as far as it was read. One at a time.
// - **What goes in** is chosen by name: `*.log` of the logs folder, `*.json` of the crash records (numbers and module
//   names; never a dump, which none of ours writes and O71 keeps on the PC) and GraceUI's own logs. No recording, no
//   memory, no setting.
// - **A test build's steps** (O265) go with them: what the tester answered, their notes and the pictures they took, by
//   the launcher's own folder for each start (`steps\<list>-<n>`), the newest starts and pictures first, as many as leave
//   room for the browser's most. The answer says how many pictures there are, and how many were too many.
// - **One archive stands in the folder**, the last: the one before it goes, and a part file that a closed game left. A
//   forget takes it too, and one being made then comes to nothing: the calls' files in it hold what was said.
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#include "dll.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/archive.hpp"

namespace eldennet {

namespace {

constexpr std::uint64_t kBrowserMax = std::uint64_t{64} << 20;  // GRACEUI_FILE_MAX
constexpr std::uint64_t kPicturesMax = std::uint64_t{44} << 20;  // of a test's: the rest is the logs'
constexpr std::size_t kStarts = 8, kPictures = 400;              // the starts of a test that go in, and their pictures

struct Ask {
  std::wstring logs, crashes, grace, steps;
  bool browser = false;
  std::uint32_t forgets = 0;  // as many as had been at the press
};
constinit std::atomic<std::uint32_t> g_forgets{0};
constexpr const wchar_t* kArchives[] = {L"EldenNet-logs-*.7z", L"EldenNet-logs-*.part"};
constinit std::atomic<bool> g_packing{false};
constinit std::atomic<LogsPacked*> g_packed{nullptr};

struct Found {
  std::wstring path;
  std::string name;  // in the archive
  en::shell::Weighed weighs;
  bool picture = false;
};

class File {
 public:
  explicit File(HANDLE h) noexcept : h_(h) {}
  ~File() {
    if (up()) CloseHandle(h_);
  }
  File(const File&) = delete;
  File& operator=(const File&) = delete;
  [[nodiscard]] bool up() const noexcept { return h_ != INVALID_HANDLE_VALUE; }
  [[nodiscard]] HANDLE get() const noexcept { return h_; }

 private:
  HANDLE h_;
};

// The files of a folder by their pattern, plain files alone (or its plain folders), by name.
std::vector<Found> files_of(const std::wstring& folder, const wchar_t* pattern, std::string_view under,
                            std::size_t most = 100, bool folders = false) {
  std::vector<Found> out;
  if (folder.empty()) return out;
  const std::wstring in = folder.back() == L'\\' ? folder : folder + L"\\";
  WIN32_FIND_DATAW fd{};
  HANDLE h = FindFirstFileExW((in + pattern).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0);
  if (h == INVALID_HANDLE_VALUE) return out;
  do {
    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 ||
        ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) != folders || fd.cFileName[0] == L'.') {
      continue;
    }
    std::string name = utf8_of(fd.cFileName);
    if (name.empty()) continue;
    const auto both = [](DWORD high, DWORD low) { return std::uint64_t{high} << 32 | low; };
    out.push_back({in + fd.cFileName, std::string(under) + name,
                   {both(fd.nFileSizeHigh, fd.nFileSizeLow),
                    both(fd.ftLastWriteTime.dwHighDateTime, fd.ftLastWriteTime.dwLowDateTime)}});
  } while (out.size() < most && FindNextFileW(h, &fd) != 0);
  FindClose(h);
  std::sort(out.begin(), out.end(), [](const Found& a, const Found& b) { return a.name < b.name; });
  return out;
}

// The answers, notes and pictures of a test's last starts. `left`: the pictures there was no room for.
std::vector<Found> steps_of(const std::wstring& folder, std::size_t& left) {
  std::vector<Found> starts = files_of(folder, L"*", "steps/", 1000, true);
  std::vector<en::shell::Weighed> weighed;
  for (const Found& f : starts) weighed.push_back({0, f.weighs.written});
  const std::vector<bool> last = en::shell::newest_within(weighed, 0, kStarts);
  std::vector<Found> out, shots;
  for (std::size_t i = 0; i < starts.size(); ++i) {
    if (!last[i]) continue;
    const std::string under = starts[i].name + "/";
    for (const wchar_t* one : {L"answers.jsonl", L"notes.txt"}) {
      for (Found& f : files_of(starts[i].path, one, under)) out.push_back(std::move(f));
    }
    for (Found& f : files_of(starts[i].path + L"\\shots", L"*.jpg", under + "shots/", 2000)) shots.push_back(std::move(f));
  }
  weighed.clear();
  for (const Found& f : shots) weighed.push_back(f.weighs);
  const std::vector<bool> kept = en::shell::newest_within(weighed, kPicturesMax, kPictures);
  for (std::size_t i = 0; i < shots.size(); ++i) {
    shots[i].picture = true;
    if (kept[i]) {
      out.push_back(std::move(shots[i]));
    } else {
      ++left;
    }
  }
  return out;
}

void remove_archives(const std::wstring& logs) {
  for (const wchar_t* pattern : kArchives) {
    for (const Found& f : files_of(logs, pattern, "")) DeleteFileW(f.path.c_str());
  }
}

LogsPacked pack(const Ask& ask, bool browser) {
  LogsPacked out;
  SYSTEMTIME t{};
  GetLocalTime(&t);
  // Named by the build that packed it, so that a report says at a glance which version it is of.
  constexpr std::size_t kLabelMax = 32;
  char name[80];
  std::snprintf(name, sizeof name, "EldenNet-logs-%.*s-%04u-%02u-%02u-%02u%02u%02u",
                static_cast<int>(std::min(kVersionLabel.size(), kLabelMax)), kVersionLabel.data(), t.wYear % 10000u,
                t.wMonth % 100u, t.wDay % 100u, t.wHour % 100u, t.wMinute % 100u, t.wSecond % 100u);
  const auto forgotten = [&] { return g_forgets.load(std::memory_order_acquire) != ask.forgets; };
  std::vector<Found> all = files_of(ask.logs, L"*.log", "");
  for (Found& f : files_of(ask.crashes, L"*.json", "crashes/")) all.push_back(std::move(f));
  for (Found& f : files_of(ask.grace, L"graceui*.log", "GraceUI/")) all.push_back(std::move(f));
  for (Found& f : steps_of(ask.steps, out.left)) all.push_back(std::move(f));
  std::vector<std::unique_ptr<File>> held;
  std::vector<en::shell::ArchiveFile> files;
  for (const Found& f : all) {
    // Shared with its writer in every way: neither waits for the other.
    held.push_back(std::make_unique<File>(CreateFileW(f.path.c_str(), GENERIC_READ,
                                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                                      OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)));
    if (!held.back()->up()) {
      ++out.unread;
      continue;
    }
    en::shell::ArchiveFile a;
    a.name = f.name;
    a.stored = f.picture;
    out.pictures += f.picture ? 1 : 0;
    BY_HANDLE_FILE_INFORMATION info{};
    if (GetFileInformationByHandle(held.back()->get(), &info) != 0) {
      a.written = std::uint64_t{info.ftLastWriteTime.dwHighDateTime} << 32 | info.ftLastWriteTime.dwLowDateTime;
    }
    a.read = [h = held.back()->get()](std::span<std::uint8_t> to) -> std::optional<std::size_t> {
      DWORD got = 0;
      if (ReadFile(h, to.data(), static_cast<DWORD>(to.size()), &got, nullptr) == 0) return std::nullopt;
      return got;
    };
    files.push_back(std::move(a));
  }
  out.files = files.size();
  if (files.empty()) return out;
  if (browser) {
    bool over = false;
    const auto made = en::shell::write_7z(files, [&](std::uint64_t at, std::span<const std::uint8_t> bytes) {
      if (at > kBrowserMax || bytes.size() > kBrowserMax - at) {
        over = true;
        return false;
      }
      const auto from = static_cast<std::size_t>(at);
      if (out.data.size() < from + bytes.size()) out.data.resize(from + bytes.size());
      std::copy(bytes.begin(), bytes.end(), out.data.begin() + static_cast<std::ptrdiff_t>(from));
      return true;
    }, forgotten);
    if (over) return pack(ask, false);
    if (!made || forgotten()) {
      out.data.clear();
      return out;
    }
    out.ok = true;
    out.file = std::string(name) + ".7z";
    out.bytes = made->bytes;
    out.unpacked = made->unpacked;
    return out;
  }
  remove_archives(ask.logs);  // the one before, and what a pack that was cut off left
  const std::wstring stem = ask.logs + L"\\" + std::wstring(name, name + std::strlen(name));  // ASCII
  const std::wstring path = stem + L".7z";
  const std::wstring part = stem + L".part";
  std::optional<en::shell::ArchiveMade> made;
  {
    const File to(CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!to.up()) return out;
    made = en::shell::write_7z(files, [&](std::uint64_t at, std::span<const std::uint8_t> bytes) {
      LARGE_INTEGER place{};
      place.QuadPart = static_cast<LONGLONG>(at);
      DWORD put = 0;
      return SetFilePointerEx(to.get(), place, nullptr, FILE_BEGIN) != 0 &&
             WriteFile(to.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &put, nullptr) != 0 &&
             put == bytes.size();
    }, forgotten);
  }
  if (!made || forgotten() || MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) == 0) {
    DeleteFileW(part.c_str());
    return out;
  }
  if (forgotten()) {  // between the look and the name: a forget that found the part file still held
    DeleteFileW(path.c_str());
    return out;
  }
  out.ok = true;
  out.file = std::string(name) + ".7z";
  out.bytes = made->bytes;
  out.unpacked = made->unpacked;
  return out;
}

DWORD WINAPI pack_main(void* param) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const std::unique_ptr<Ask> ask{static_cast<Ask*>(param)};
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    const std::uint64_t from = GetTickCount64();
    auto done = std::make_unique<LogsPacked>();
    try {
      *done = pack(*ask, ask->browser);
    } catch (...) {  // no memory for it: told as any other failure
      done->ok = false;
    }
    log(en::shell::Line("logs_pack").flag("ok", done->ok)
            .word("to", !done->ok ? "none" : done->data.empty() ? "folder" : "browser")
            .num("files", done->files).num("unread", done->unread)
            .num("pictures", done->pictures).num("left", done->left)
            .num("bytes", done->unpacked).num("packed", done->bytes).num("ms", GetTickCount64() - from),
        done->ok ? en::shell::LogLevel::Info : en::shell::LogLevel::Warn);
    if (done->ok && done->data.empty()) (void)open_folder(ask->logs);
    delete g_packed.exchange(done.release(), std::memory_order_acq_rel);
  });
  g_packing.store(false, std::memory_order_release);
  if (Shell* sh = shell(); sh != nullptr && sh->wake != nullptr) SetEvent(sh->wake);  // T6 answers at once
  return 0;
}

}  // namespace

bool start_logs_pack(const Shell& s, std::wstring grace, bool browser) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, false, [&] {
    if (s.paths.data.empty() || g_packing.exchange(true, std::memory_order_acq_rel)) return false;
    auto ask = std::make_unique<Ask>();
    ask->logs = s.paths.data + L"\\logs";
    ask->crashes = s.paths.data + L"\\crashes";
    ask->grace = std::move(grace);
    ask->steps = s.paths.data + L"\\steps";
    ask->browser = browser;
    ask->forgets = g_forgets.load(std::memory_order_acquire);
    HANDLE t = CreateThread(nullptr, 0, &pack_main, ask.get(), 0, nullptr);
    if (t == nullptr) {
      g_packing.store(false, std::memory_order_release);
      return false;
    }
    (void)ask.release();  // the thread's now
    CloseHandle(t);
    return true;
  });
}

bool take_logs_packed(LogsPacked& out) noexcept {
  const std::unique_ptr<LogsPacked> done{g_packed.exchange(nullptr, std::memory_order_acq_rel)};
  if (done) out = std::move(*done);
  return done != nullptr;
}

void forget_logs_pack(const std::wstring& logs) noexcept {
  g_forgets.fetch_add(1, std::memory_order_acq_rel);
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] { remove_archives(logs); });
}

}  // namespace eldennet
