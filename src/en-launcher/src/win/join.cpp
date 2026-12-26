// Joining a game that a start of the player's own begins (win.hpp; join.hpp; O271, proposal 0020 §4). The file is run
// as the player would run it, in its own folder, and nothing of it or beside it is changed. A job object tells of each
// process it begins; a look through the running processes finds a game that Steam starts for it.
#include "en/launcher/join.hpp"

#include <algorithm>

#include "en/launcher/installs.hpp"
#include "win.hpp"

namespace en::launcher::win {

namespace {

class Handle {
 public:
  explicit Handle(HANDLE h = nullptr) : h_(h == INVALID_HANDLE_VALUE ? nullptr : h) {}
  ~Handle() {
    if (h_ != nullptr) CloseHandle(h_);
  }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
  [[nodiscard]] HANDLE get() const { return h_; }
  [[nodiscard]] HANDLE release() {
    HANDLE h = h_;
    h_ = nullptr;
    return h;
  }
  void reset(HANDLE h) {
    if (h_ != nullptr) CloseHandle(h_);
    h_ = h;
  }

 private:
  HANDLE h_;
};

// The file a process runs, where Windows tells it: a process of an administrator's tells nobody else.
std::optional<fs::path> file_of(DWORD pid) {
  const Handle h(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
  if (h.get() == nullptr) return std::nullopt;
  std::wstring path(32768, L'\0');
  DWORD n = static_cast<DWORD>(path.size());
  if (!QueryFullProcessImageNameW(h.get(), 0, path.data(), &n)) return std::nullopt;
  path.resize(n);
  return fs::path(path);
}

// A job whose events come to a port. Whatever the player's file begins may leave it (a loader may ask for that), and
// closing it ends nobody.
struct Job {
  Handle job{CreateJobObjectW(nullptr, nullptr)};
  Handle port{CreateIoCompletionPort(INVALID_HANDLE_VALUE, nullptr, 0, 1)};
  bool ok = false;

  Job() {
    if (job.get() == nullptr || port.get() == nullptr) return;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_BREAKAWAY_OK;
    SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof limits);
    JOBOBJECT_ASSOCIATE_COMPLETION_PORT to{};
    to.CompletionKey = job.get();
    to.CompletionPort = port.get();
    ok = SetInformationJobObject(job.get(), JobObjectAssociateCompletionPortInformation, &to, sizeof to) != FALSE;
  }

  [[nodiscard]] bool runs() const {
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info{};
    if (!QueryInformationJobObject(job.get(), JobObjectBasicAccountingInformation, &info, sizeof info, nullptr)) {
      return false;
    }
    return info.ActiveProcesses > 0;
  }

  // The next event within `ms`, and the process begun where it tells of one (else 0). False: none came.
  [[nodiscard]] bool next(DWORD ms, DWORD& begun) const {
    DWORD what = 0;
    ULONG_PTR key = 0;
    LPOVERLAPPED about = nullptr;
    begun = 0;
    if (!GetQueuedCompletionStatus(port.get(), &what, &key, &about, ms)) return false;
    // SAFETY: a job's events carry the process's number in the place of the pointer; it is never followed.
    if (what == JOB_OBJECT_MSG_NEW_PROCESS) begun = static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(about));
    return true;
  }
};

std::wstring interpreter() {
  wchar_t dir[MAX_PATH] = {};
  const UINT n = GetSystemDirectoryW(dir, MAX_PATH);
  return n == 0 || n >= MAX_PATH ? std::wstring() : std::wstring(dir) + L"\\cmd.exe";
}

}  // namespace

Joined join_game(const Starter& starter, const fs::path& exe, const std::function<bool()>& stop) {
  Joined out;
  const Job job;
  const std::uint64_t t0 = mono_ms();
  std::vector<std::uint32_t> before;
  for (const ProcessEntry& p : list_processes()) before.push_back(p.pid);

  StarterCall call = starter_call(starter.file, starter.args);
  const std::wstring program = call.interpreter ? interpreter() : starter.file.wstring();
  const std::wstring dir = starter.file.parent_path().wstring();
  GameEnvironment edit;
  edit.as_invoker = admin_tick(exe);  // the file's own start of the game would meet the same refusal (E16)
  std::wstring env = environment_block(edit);
  STARTUPINFOW si{};
  si.cb = sizeof si;
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(program.c_str(), call.line.data(), nullptr, nullptr, FALSE,
                      CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT, env.data(), dir.empty() ? nullptr : dir.c_str(),
                      &si, &pi)) {
    out.code = GetLastError();
    out.end = JoinEnd::NotStarted;
    return out;
  }
  const bool in_job = job.ok && AssignProcessToJobObject(job.job.get(), pi.hProcess);
  ResumeThread(pi.hThread);
  CloseHandle(pi.hThread);
  const Handle first(pi.hProcess);
  say("starter ok=1 interpreter=%d args=%zu job=%d as_invoker=%d", call.interpreter ? 1 : 0, starter.args.size(),
      in_job ? 1 : 0, edit.as_invoker ? 1 : 0);

  JoinLook look(exe, std::move(before));
  std::optional<JoinEnd> end;
  std::uint64_t listed = 0;
  while (!end) {
    // Every event that waits, before the look through the list, which would find the same process again.
    bool more = true;
    for (DWORD wait = 20; more && !end; wait = 0) {
      DWORD pid = 0;
      more = job.next(wait, pid);
      if (pid == 0) continue;
      if (const auto file = file_of(pid)) {
        end = look.saw({pid, narrow(file->filename().wstring()), file});
        out.by_job = end.has_value();
      }
    }
    const std::uint64_t now = mono_ms() - t0;
    if (!end && now - listed >= 200) {
      listed = now;
      for (const ProcessEntry& p : list_processes()) {
        if (end || !look.asks(p.pid, p.name)) continue;
        end = look.saw({p.pid, p.name, file_of(p.pid)});
      }
    }
    if (!end && stop && stop()) end = JoinEnd::Stopped;
    if (!end) end = look.at(now, in_job ? job.runs() : WaitForSingleObject(first.get(), 0) == WAIT_TIMEOUT);
  }
  out.end = *end;
  out.found_ms = mono_ms() - t0;
  if (out.end != JoinEnd::Game) return out;

  // What a start of EldenNet's own needs of the process, and no more.
  constexpr DWORD kRights = PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION |
                            PROCESS_VM_WRITE | PROCESS_VM_READ | PROCESS_TERMINATE | SYNCHRONIZE;
  Handle game(OpenProcess(kRights, FALSE, look.pid()));
  if (game.get() == nullptr) {
    out.code = GetLastError();
    out.end = JoinEnd::Closed;
    return out;
  }
  out.pid = look.pid();
  out.process = game.release();
  return out;
}

// The loader may still be at work in the new process, before its first instruction: a thread of ours begun then would
// make Windows set the process up too early. kernel32 stands in its list once its own first thread has begun to.
bool wait_for_libraries(HANDLE process, DWORD pid, DWORD at_most_ms) {
  const std::uint64_t t0 = mono_ms();
  while (mono_ms() - t0 < at_most_ms) {
    if (module_loaded(pid, L"kernel32.dll")) return true;
    if (WaitForSingleObject(process, 5) != WAIT_TIMEOUT) return false;
  }
  return false;
}

}  // namespace en::launcher::win
