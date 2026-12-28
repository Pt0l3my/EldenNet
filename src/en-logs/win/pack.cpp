#include "en/logs/pack.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include <windows.h>

#include "en/logs/archive.hpp"

namespace en::logs {

namespace {

constexpr std::size_t kStarts = 8, kPictures = 400;  // the starts of a test that go in, and their pictures
constexpr int kDeep = 4;                             // the folders in the caller's, one in another
constexpr int kNumbers = 999;                        // the archives by one name
constexpr const wchar_t* kLast = L"EldenNet-logs-*.7z";     // the one by our own name: a new one takes its place
constexpr const wchar_t* kAny = L"EldenNet-*.7z";           // and one by a name of the caller's
constexpr const wchar_t* kCutOff = L"EldenNet-logs-*.part";

struct Found {
  std::wstring path;
  std::string name;  // in the archive
  Weighed weighs;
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

// Empty for a name that is no valid UTF-16.
std::string utf8_of(const wchar_t* w) {
  const int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, w, -1, nullptr, 0, nullptr, nullptr);
  if (n <= 1) return {};
  std::string out(static_cast<std::size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, w, -1, out.data(), n, nullptr, nullptr);
  out.pop_back();
  return out;
}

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

// The answers and notes of a test's last starts, and the pictures the launcher took: one by another name is the
// tester's own, and stays where it is.
void steps_of(const std::wstring& folder, std::vector<Found>& out, std::vector<Found>& shots) {
  std::vector<Found> starts = files_of(folder, L"*", "steps/", 1000, true);
  std::vector<Weighed> weighed;
  for (const Found& f : starts) weighed.push_back({0, f.weighs.written});
  const std::vector<bool> last = newest_within(weighed, 0, kStarts);
  for (std::size_t i = 0; i < starts.size(); ++i) {
    if (!last[i]) continue;
    const std::string under = starts[i].name + "/";
    for (const wchar_t* one : {L"answers.jsonl", L"notes.txt"}) {
      for (Found& f : files_of(starts[i].path, one, under)) out.push_back(std::move(f));
    }
    for (Found& f : files_of(starts[i].path + L"\\shots", L"shot-*.jpg", under + "shots/", 2000)) {
      shots.push_back(std::move(f));
    }
  }
}

bool same_name(std::string_view a, std::string_view b) {
  return a.size() == b.size() && _strnicmp(a.data(), b.data(), a.size()) == 0;
}

// All of the caller's folder but what they leave out, what isn't theirs (counted in `others`) and what no archive of
// ours holds. `path`: where in it this folder lies.
void whole_of(const Ask& ask, const std::wstring& folder, const std::string& path, int deep, std::vector<Found>& out,
              std::vector<Found>& shots, std::size_t& others) {
  const std::string top = ask.whole_as.empty() ? std::string() : ask.whole_as + "/";
  for (Found& f : files_of(folder, L"*", "", 5000)) {
    const auto is = [&](const std::string& name) { return same_name(name, f.name); };
    if (kept_back(f.name) || std::any_of(ask.without.begin(), ask.without.end(), is)) continue;
    const std::string within = path + f.name;
    if (ask.takes && !ask.takes(within)) {
      ++others;
      continue;
    }
    f.name = top + within;
    (f.name.ends_with(".jpg") ? shots : out).push_back(std::move(f));
  }
  if (deep == 0) return;
  for (const Found& f : files_of(folder, L"*", path, 200, true)) {
    whole_of(ask, f.path, f.name + "/", deep - 1, out, shots, others);
  }
}

// The caller's single files, there or not: one that can't be opened is counted.
void ones_of(const std::vector<One>& files, std::vector<Found>& out) {
  for (const One& one : files) {
    const std::string own = utf8_of(one.path.substr(one.path.find_last_of(L"\\/") + 1).c_str());
    if (one.name.empty() || kept_back(own) || kept_back(std::string_view(one.name).substr(one.name.rfind('/') + 1))) {
      continue;
    }
    WIN32_FILE_ATTRIBUTE_DATA is{};
    const bool there = GetFileAttributesExW(one.path.c_str(), GetFileExInfoStandard, &is) != 0;
    out.push_back({one.path, one.name,
                   {there ? std::uint64_t{is.nFileSizeHigh} << 32 | is.nFileSizeLow : 0, 0}});
  }
}

// Of the pictures, the newest there is room for. The others are counted.
std::size_t add_pictures(std::vector<Found>& all, std::vector<Found>& shots, std::optional<std::uint64_t> most) {
  std::vector<Weighed> weighed;
  for (const Found& f : shots) weighed.push_back(f.weighs);
  const std::vector<bool> kept =
      most ? newest_within(weighed, *most, kPictures) : std::vector<bool>(shots.size(), true);
  std::size_t left = 0;
  for (std::size_t i = 0; i < shots.size(); ++i) {
    shots[i].picture = true;
    if (kept[i]) {
      all.push_back(std::move(shots[i]));
    } else {
      ++left;
    }
  }
  return left;
}

// All that goes in, the logs folder's own first: `logs` of them. `left`: the pictures there was no room for.
std::vector<Found> all_of(const Ask& ask, std::size_t& logs, std::size_t& left, std::size_t& others) {
  const Places& p = ask.places;
  std::vector<Found> all = files_of(p.logs, L"*.log", "");
  logs = all.size();
  for (Found& f : files_of(p.crashes, L"*.json", "crashes/")) all.push_back(std::move(f));
  for (Found& f : files_of(p.grace, L"graceui*.log", "GraceUI/")) all.push_back(std::move(f));
  std::vector<Found> shots;
  steps_of(p.steps, all, shots);
  whole_of(ask, ask.whole, "", kDeep, all, shots, others);
  ones_of(ask.files, all);
  left = add_pictures(all, shots, ask.pictures_most);
  return all;
}

bool folder_there(const std::wstring& folder) {
  const DWORD what = GetFileAttributesW(folder.c_str());
  return what != INVALID_FILE_ATTRIBUTES && (what & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring wide_of(std::string_view ascii) { return {ascii.begin(), ascii.end()}; }

// Windows' own for files that are being made, with its `\` at the end.
std::wstring scratch_folder() {
  wchar_t at[MAX_PATH + 2];
  const DWORD n = GetTempPathW(MAX_PATH + 2, at);
  return n != 0 && n < MAX_PATH + 2 ? std::wstring(at, n) : std::wstring();
}

// Puts a whole archive into a folder of the caller's by the first of its names that is free: `<stem>.7z`, `<stem>-2.7z`
// and so on. Empty where it can't.
std::string put_beside(const std::wstring& part, const std::wstring& in, const std::string& stem) {
  for (int n = 1; n <= kNumbers; ++n) {
    std::string name = stem + (n == 1 ? std::string() : "-" + std::to_string(n)) + ".7z";
    // Never in another's place. The folder may lie on another drive.
    if (MoveFileExW(part.c_str(), (in + wide_of(name)).c_str(), MOVEFILE_COPY_ALLOWED) != 0) return name;
    const DWORD why = GetLastError();
    if (why != ERROR_ALREADY_EXISTS && why != ERROR_FILE_EXISTS) return {};
  }
  return {};
}

void remove_all(const std::wstring& in, std::initializer_list<const wchar_t*> patterns) {
  for (const wchar_t* pattern : patterns) {
    for (const Found& f : files_of(in, pattern, "", 5000)) DeleteFileW(f.path.c_str());
  }
}

bool there(const std::wstring& path) {
  if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return true;
  const DWORD why = GetLastError();
  return why != ERROR_FILE_NOT_FOUND && why != ERROR_PATH_NOT_FOUND;
}

// Which file it is, whatever its name. None on a drive that doesn't say.
struct Which {
  DWORD volume = 0;
  std::uint64_t index = 0;
  bool operator==(const Which&) const = default;
};

std::optional<Which> which(HANDLE h) {
  BY_HANDLE_FILE_INFORMATION info{};
  if (GetFileInformationByHandle(h, &info) == 0) return std::nullopt;
  return Which{info.dwVolumeSerialNumber, std::uint64_t{info.nFileIndexHigh} << 32 | info.nFileIndexLow};
}

std::optional<Which> stands_at(const std::wstring& path) {
  const File now(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
  return now.up() ? which(now.get()) : std::nullopt;
}

struct Said {  // a log that was opened
  std::wstring path;
  std::optional<Which> file;
};

// Whether one of them was deleted meanwhile. The name alone doesn't tell: a log's writer makes a new one by the old
// name at once. A full log that its writer put aside stands beside the new one as `<name>.1.log`, and what stood there
// before has gone for it.
bool one_deleted(const std::vector<Said>& said) {
  constexpr std::wstring_view kLog = L".log";
  return std::any_of(said.begin(), said.end(), [&](const Said& s) {
    const std::wstring aside = s.path.substr(0, s.path.size() - kLog.size()) + L".1.log";
    if (!s.file) return !there(s.path) && !there(aside);
    const std::optional<Which> now = stands_at(s.path);
    if (now == s.file || stands_at(aside) == s.file) return false;
    return !now || std::none_of(said.begin(), said.end(), [&](const Said& other) { return other.file == now; });
  });
}

}  // namespace

There look(const Places& places) {
  std::size_t logs = 0, left = 0, others = 0;
  There out;
  Ask ask;
  ask.places = places;
  for (const Found& f : all_of(ask, logs, left, others)) {
    ++out.files;
    out.bytes += f.weighs.bytes;
  }
  return out;
}

void remove_archives(const std::wstring& logs) { remove_all(logs, {kAny, kCutOff}); }

Packed pack(const Ask& ask) {
  Packed out;
  if (ask.folder.empty() ? ask.places.logs.empty() : !folder_there(ask.folder)) return out;
  SYSTEMTIME t{};
  GetLocalTime(&t);
  constexpr std::size_t kLabelMax = 32;
  char name[80];
  std::snprintf(name, sizeof name, "EldenNet-logs-%.*s-%04u-%02u-%02u-%02u%02u%02u",
                static_cast<int>(std::min(ask.label.size(), kLabelMax)), ask.label.c_str(), t.wYear % 10000u,
                t.wMonth % 100u, t.wDay % 100u, t.wHour % 100u, t.wMinute % 100u, t.wSecond % 100u);
  std::size_t logs = 0;
  const std::vector<Found> all = all_of(ask, logs, out.left, out.others);
  std::uint64_t whole = 0, done = 0, packed = 0;
  for (const Found& f : all) whole += f.weighs.bytes;
  std::vector<std::unique_ptr<File>> held;
  std::vector<ArchiveFile> files;
  std::vector<Said> said;
  for (std::size_t i = 0; i < all.size(); ++i) {
    const Found& f = all[i];
    // Shared with its writer in every way: neither waits for the other.
    held.push_back(std::make_unique<File>(CreateFileW(f.path.c_str(), GENERIC_READ,
                                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                                      OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)));
    if (!held.back()->up()) {
      ++out.unread;
      continue;
    }
    if (i < logs) said.push_back({f.path, which(held.back()->get())});
    ArchiveFile a;
    a.name = f.name;
    a.stored = f.picture || f.weighs.bytes > ask.packed_most - packed;
    if (!a.stored) packed += f.weighs.bytes;
    out.pictures += f.picture ? 1 : 0;
    BY_HANDLE_FILE_INFORMATION info{};
    if (GetFileInformationByHandle(held.back()->get(), &info) != 0) {
      a.written = std::uint64_t{info.ftLastWriteTime.dwHighDateTime} << 32 | info.ftLastWriteTime.dwLowDateTime;
    }
    a.read = [&, h = held.back()->get()](std::span<std::uint8_t> to) -> std::optional<std::size_t> {
      DWORD got = 0;
      if (ReadFile(h, to.data(), static_cast<DWORD>(to.size()), &got, nullptr) == 0) return std::nullopt;
      done += got;
      if (ask.tell) ask.tell(std::min(done, whole), whole);
      return got;
    };
    files.push_back(std::move(a));
  }
  out.files = files.size();
  if (files.empty()) return out;
  const auto stop = [&] { return ask.stop && ask.stop(); };
  // A forget deletes the calls' files first and an archive after them, so one that is seen here had its look too early.
  const auto forgotten = [&] {
    held.clear();  // a file that is held is there until it is let go
    return stop() || one_deleted(said);
  };
  const std::string given = file_stem(ask.name);
  const std::string stem = given.empty() ? std::string(name) : given;
  const auto finish = [&](const ArchiveMade& made, std::string file) {
    out.ok = true;
    out.file = std::move(file);
    out.bytes = made.bytes;
    out.unpacked = made.unpacked;
    return std::move(out);
  };
  if (ask.in_memory != 0) {
    bool over = false;
    const auto made = write_7z(files, [&](std::uint64_t at, std::span<const std::uint8_t> bytes) {
      if (at > ask.in_memory || bytes.size() > ask.in_memory - at) {
        over = true;
        return false;
      }
      const auto from = static_cast<std::size_t>(at);
      if (out.data.size() < from + bytes.size()) out.data.resize(from + bytes.size());
      std::copy(bytes.begin(), bytes.end(), out.data.begin() + static_cast<std::ptrdiff_t>(from));
      return true;
    }, stop);
    if (over) {
      files.clear();
      held.clear();  // or a log that a forget takes meanwhile would still be there for the second look
      Ask again = ask;
      again.in_memory = 0;
      return pack(again);
    }
    if (made && !forgotten()) return finish(*made, stem + ".7z");
    out.data.clear();
    return out;
  }
  const bool ours = ask.folder.empty() && given.empty();
  if (ours) remove_all(ask.places.logs, {kLast, kCutOff});  // the one before, and what a pack that was cut off left
  const std::wstring in = (ask.folder.empty() ? ask.places.logs : ask.folder) + L"\\";
  const std::wstring made_in = ask.places.logs.empty() ? scratch_folder() : ask.places.logs + L"\\";
  if (made_in.empty()) return out;
  if (ask.places.logs.empty()) remove_all(made_in, {kCutOff});
  const std::wstring part = made_in + wide_of(name) + L".part";
  std::optional<ArchiveMade> made;
  {
    const File to(CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!to.up()) return out;
    made = write_7z(files, [&](std::uint64_t at, std::span<const std::uint8_t> bytes) {
      LARGE_INTEGER place{};
      place.QuadPart = static_cast<LONGLONG>(at);
      DWORD put = 0;
      return SetFilePointerEx(to.get(), place, nullptr, FILE_BEGIN) != 0 &&
             WriteFile(to.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &put, nullptr) != 0 &&
             put == bytes.size();
    }, stop);
  }
  std::string file;
  if (made && !stop()) {
    if (!ours) {
      file = put_beside(part, in, stem);
    } else if (MoveFileExW(part.c_str(), (in + wide_of(stem) + L".7z").c_str(), MOVEFILE_REPLACE_EXISTING) != 0) {
      file = stem + ".7z";
    }
  }
  if (file.empty()) {
    DeleteFileW(part.c_str());
    return out;
  }
  // Looked for once it has its name: a forget from here on finds it by that, and takes it.
  if (forgotten()) {
    DeleteFileW((in + wide_of(file)).c_str());
    return out;
  }
  return finish(*made, std::move(file));
}

}  // namespace en::logs
