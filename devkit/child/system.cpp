#include "system.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdlib>

// werapi.h, which MinGW's headers don't have whole.
extern "C" __declspec(dllimport) HRESULT WINAPI WerSetFlags(DWORD flags);
#else
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#endif

namespace en::dk::child {

#ifdef _WIN32
namespace {

constexpr std::size_t kPiece = 1u << 20;  // of one call to the system
constexpr DWORD kNoMemory = 1;            // WER_FAULT_REPORTING_FLAG_NOHEAP

LONG WINAPI crashed(EXCEPTION_POINTERS*) {
  TerminateProcess(GetCurrentProcess(), kCrashed);
  return EXCEPTION_EXECUTE_HANDLER;
}

DWORD level_of(HANDLE token) noexcept {
  alignas(TOKEN_MANDATORY_LABEL) std::byte room[sizeof(TOKEN_MANDATORY_LABEL) + SECURITY_MAX_SID_SIZE];
  DWORD used = 0;
  if (!GetTokenInformation(token, TokenIntegrityLevel, room, sizeof room, &used)) return MAXDWORD;
  // SAFETY: the label the call wrote into `room`, which is aligned for it.
  const PSID sid = reinterpret_cast<const TOKEN_MANDATORY_LABEL*>(room)->Label.Sid;
  const UCHAR parts = *GetSidSubAuthorityCount(sid);
  return parts == 0 ? MAXDWORD : *GetSidSubAuthority(sid, parts - 1u);
}

}  // namespace

void no_crash_reports() noexcept {
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
  SetUnhandledExceptionFilter(crashed);
  std::set_terminate([] { end(kCrashed); });
#ifdef _MSC_VER
  _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
  // For the crashes that no handler sees, such as a damaged heap: a report without the memory.
  WerSetFlags(kNoMemory);
}

bool lower_rights() noexcept {
  HANDLE token = nullptr;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_ADJUST_DEFAULT, &token)) return false;
  SID low{SID_REVISION, 1, SECURITY_MANDATORY_LABEL_AUTHORITY, {SECURITY_MANDATORY_LOW_RID}};
  TOKEN_MANDATORY_LABEL label{{&low, SE_GROUP_INTEGRITY}};
  const bool set = SetTokenInformation(token, TokenIntegrityLevel, &label, sizeof label + GetLengthSid(&low)) != 0;
  const bool lowered = set && level_of(token) <= SECURITY_MANDATORY_LOW_RID;
  CloseHandle(token);
  return lowered;
}

bool has_pipes() noexcept {
  return GetFileType(GetStdHandle(STD_INPUT_HANDLE)) == FILE_TYPE_PIPE &&
         GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) == FILE_TYPE_PIPE;
}

bool take(std::span<char> into) noexcept {
  const HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
  while (!into.empty()) {
    DWORD got = 0;
    if (!ReadFile(in, into.data(), static_cast<DWORD>(std::min(into.size(), kPiece)), &got, nullptr)) return false;
    if (got == 0) return false;  // a write of nothing at the other end, or how Wine tells of a closed pipe
    into = into.subspan(got);
  }
  return true;
}

bool give(std::string_view bytes) noexcept {
  const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
  while (!bytes.empty()) {
    DWORD put = 0;
    if (!WriteFile(out, bytes.data(), static_cast<DWORD>(std::min(bytes.size(), kPiece)), &put, nullptr)) return false;
    bytes.remove_prefix(put);
  }
  return true;
}

void end(int code) noexcept {
  TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));
  std::abort();
}

#else  // the tests' build: a pipe is all it shares with Windows

void no_crash_reports() noexcept { std::signal(SIGPIPE, SIG_IGN); }  // a pipe nobody reads fails the write instead
bool lower_rights() noexcept { return false; }

bool has_pipes() noexcept {
  const auto pipe = [](int fd) {
    struct stat about {};
    return fstat(fd, &about) == 0 && S_ISFIFO(about.st_mode);
  };
  return pipe(STDIN_FILENO) && pipe(STDOUT_FILENO);
}

bool take(std::span<char> into) noexcept {
  while (!into.empty()) {
    const auto got = read(STDIN_FILENO, into.data(), into.size());
    if (got < 0 && errno == EINTR) continue;
    if (got <= 0) return false;
    into = into.subspan(static_cast<std::size_t>(got));
  }
  return true;
}

bool give(std::string_view bytes) noexcept {
  while (!bytes.empty()) {
    const auto put = write(STDOUT_FILENO, bytes.data(), bytes.size());
    if (put < 0 && errno == EINTR) continue;
    if (put <= 0) return false;
    bytes.remove_prefix(static_cast<std::size_t>(put));
  }
  return true;
}

void end(int code) noexcept { _exit(code); }

#endif

}  // namespace en::dk::child
