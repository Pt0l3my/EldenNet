// The devkit's reader as a process of its own (reader_process.hpp).
#include "reader_process.hpp"

#include <psapi.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>
#include <vector>

#include "en/dk/messages.hpp"

namespace eldennet {
namespace {

constexpr DWORD kQuestionRoom = 2 * static_cast<DWORD>(en::dk::messages::kMostAsked);
constexpr DWORD kAnswerRoom = static_cast<DWORD>(en::dk::messages::kMostAnswered);
constexpr DWORD kPiece = 64 * 1024;                      // of one read
constexpr std::size_t kMostTaken = std::size_t{4} << 20;  // at one look, so that no flood holds T6
constexpr SIZE_T kMostMemory = SIZE_T{1} << 30;
constexpr DWORD kEndingMs = 100;

void close(HANDLE& h) noexcept {
  if (h != nullptr) CloseHandle(h);
  h = nullptr;
}

// What the start alone holds: the reader's ends of the pipes, and the list that says it inherits them and no more.
struct Start {
  HANDLE in = nullptr, out = nullptr;
  std::vector<std::byte> room;
  LPPROC_THREAD_ATTRIBUTE_LIST list = nullptr;
  std::array<HANDLE, 2> inherited{};

  Start() = default;
  Start(const Start&) = delete;
  Start& operator=(const Start&) = delete;
  ~Start() {
    if (list != nullptr) DeleteProcThreadAttributeList(list);
    close(in);
    close(out);
  }
  bool make_list() {
    SIZE_T size = 0;
    (void)InitializeProcThreadAttributeList(nullptr, 1, 0, &size);  // says the size, and fails
    if (size == 0) return false;
    room.resize(size);
    const auto at = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(static_cast<void*>(room.data()));
    if (!InitializeProcThreadAttributeList(at, 1, 0, &size)) return false;
    list = at;
    inherited = {in, out};
    return SetHandleInformation(in, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT) &&
           SetHandleInformation(out, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT) &&
           UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited.data(),
                                     inherited.size() * sizeof(HANDLE), nullptr, nullptr);
  }
};

HANDLE make_job() noexcept {
  const HANDLE job = CreateJobObjectW(nullptr, nullptr);
  if (job == nullptr) return nullptr;
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS |
                                            JOB_OBJECT_LIMIT_PROCESS_MEMORY |
                                            JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION;
  limits.BasicLimitInformation.ActiveProcessLimit = 1;
  limits.ProcessMemoryLimit = kMostMemory;
  if (SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits)) return job;
  CloseHandle(job);
  return nullptr;
}

// Windows' own folder ("C:\Windows\system32"), or empty.
std::wstring system_folder() {
  std::array<wchar_t, MAX_PATH> room{};
  const UINT n = GetSystemDirectoryW(room.data(), static_cast<UINT>(room.size()));
  return n > 0 && n < room.size() ? std::wstring(room.data(), n) : std::wstring();
}

// The reader's whole environment: SystemRoot, which Windows' own libraries need; the block ends with an empty string.
std::wstring environment(const std::wstring& system) {
  std::wstring out = L"SystemRoot=" + system.substr(0, system.find_last_of(L'\\'));
  out += L'\0';
  out += L'\0';
  return out;
}

}  // namespace

ReaderPipe::Started ReaderPipe::start() {
  (void)end();
  const DWORD about = GetFileAttributesW(program_.c_str());
  if (about == INVALID_FILE_ATTRIBUTES || (about & FILE_ATTRIBUTE_DIRECTORY) != 0) return Started::NoProgram;
  const std::wstring system = system_folder();
  Start s;
  const auto failed = [&] {
    (void)end();
    return Started::No;
  };
  if (system.empty() || !CreatePipe(&s.in, &questions_, nullptr, kQuestionRoom) ||
      !CreatePipe(&answers_, &s.out, nullptr, kAnswerRoom)) {
    return failed();
  }
  DWORD mode = PIPE_NOWAIT;  // a question it has no room for is not waited with
  if (!SetNamedPipeHandleState(questions_, &mode, nullptr, nullptr) || !s.make_list()) return failed();
  job_ = make_job();
  if (job_ == nullptr) return failed();

  STARTUPINFOEXW si{};
  si.StartupInfo.cb = sizeof si;
  si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  si.StartupInfo.hStdInput = s.in;
  si.StartupInfo.hStdOutput = s.out;
  si.lpAttributeList = s.list;
  std::wstring line = program_.substr(program_.find_last_of(L'\\') + 1);
  std::wstring env = environment(system);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(program_.c_str(), line.data(), nullptr, nullptr, TRUE,
                      CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT,
                      env.data(), system.c_str(), &si.StartupInfo, &pi)) {
    return failed();
  }
  process_ = pi.hProcess;
  // Not one instruction of its own runs outside the job.
  const bool runs = AssignProcessToJobObject(job_, process_) && ResumeThread(pi.hThread) != static_cast<DWORD>(-1);
  CloseHandle(pi.hThread);
  return runs ? Started::Yes : failed();
}

bool ReaderPipe::give(std::string_view bytes) {
  if (questions_ == nullptr) return false;
  DWORD put = 0;
  return WriteFile(questions_, bytes.data(), static_cast<DWORD>(bytes.size()), &put, nullptr) && put == bytes.size();
}

bool ReaderPipe::take(std::string& into) {
  if (answers_ == nullptr || closed_) return false;
  const std::size_t most = into.size() + kMostTaken;
  while (into.size() < most) {
    DWORD there = 0;
    if (!PeekNamedPipe(answers_, nullptr, 0, nullptr, &there, nullptr)) {
      closed_ = true;
      return false;
    }
    if (there == 0) return true;
    const std::size_t have = into.size();
    into.resize(have + std::min(there, kPiece));
    DWORD got = 0;
    const bool read = ReadFile(answers_, into.data() + have, std::min(there, kPiece), &got, nullptr) != FALSE;
    into.resize(have + (read ? got : 0));
    if (!read || got == 0) {
      closed_ = true;
      return false;
    }
  }
  return true;
}

std::optional<ReaderPipe::Use> ReaderPipe::use() const noexcept {
  PROCESS_MEMORY_COUNTERS memory{};
  FILETIME from{}, to{}, kernel{}, user{};
  if (process_ == nullptr || !K32GetProcessMemoryInfo(process_, &memory, sizeof memory) ||
      !GetProcessTimes(process_, &from, &to, &kernel, &user)) {
    return std::nullopt;
  }
  const auto ticks = [](const FILETIME& t) { return std::uint64_t{t.dwHighDateTime} << 32 | t.dwLowDateTime; };
  return Use{memory.WorkingSetSize / 1024, memory.PeakWorkingSetSize / 1024, (ticks(kernel) + ticks(user)) / 10'000};
}

std::optional<std::uint32_t> ReaderPipe::end() {
  std::optional<std::uint32_t> code;
  close(questions_);
  close(answers_);
  if (process_ != nullptr) {
    DWORD exit = 0;
    if (WaitForSingleObject(process_, closed_ ? kEndingMs : 0) == WAIT_OBJECT_0) {
      if (GetExitCodeProcess(process_, &exit)) code = exit;
    } else {
      TerminateProcess(process_, 0);
    }
  }
  close(process_);
  close(job_);
  closed_ = false;
  return code;
}

}  // namespace eldennet
