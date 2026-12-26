// The devkit's reader as eldennet.dll runs it (win/reader_process.cpp), by itself. The harness runs it (its case
// launcher-devkit-reader):
//
//   eldennet_reader_check own                 with a copy of itself in the reader's place (reader-double.exe beside it),
//                                             which tells what it was given and does what it is asked
//   eldennet_reader_check kit READER GAME     eldennet-devkit.exe on a game, through en-shell's Devkit: prints the
//                                             facts, one `key=value` a line
//   eldennet_reader_check left READER         starts one, prints its process id, and dies once it is told to: `own`
//                                             looks that the reader goes with it
//
// Each failure is a line; exit 0 without one.
#include "reader_process.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using eldennet::ReaderPipe;
using en::shell::Devkit;
using en::shell::ReaderProcess;

namespace {

int g_failed = 0;
void check(bool ok, const char* what) {
  if (ok) return;
  ++g_failed;
  std::printf("FAILED: %s (error %lu)\n", what, GetLastError());
}

// ---- reader-double.exe: a line in, a line out.
std::string line_in() {
  std::string out;
  char c = 0;
  DWORD got = 0;
  while (ReadFile(GetStdHandle(STD_INPUT_HANDLE), &c, 1, &got, nullptr) && got == 1 && c != '\n') out += c;
  if (got != 1) TerminateProcess(GetCurrentProcess(), 0);  // the input is closed
  return out;
}
bool line_out(std::string text) {
  text += '\n';
  DWORD put = 0;
  return WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text.data(), static_cast<DWORD>(text.size()), &put, nullptr) != FALSE;
}
std::string narrow(std::wstring_view w) {
  std::string out;
  for (const wchar_t c : w) out += c < 0x7F ? static_cast<char>(c) : '?';
  return out;
}
int be_the_double() {
  while (true) {
    const std::string ask = line_in();
    if (ask == "line") {
      line_out(narrow(GetCommandLineW()));
    } else if (ask == "environment") {
      std::string all;
      wchar_t* const block = GetEnvironmentStringsW();
      for (const wchar_t* p = block; *p != L'\0'; p += std::wstring_view(p).size() + 1) all += narrow(p) + "|";
      FreeEnvironmentStringsW(block);
      line_out(all);
    } else if (ask == "folder") {
      std::array<wchar_t, MAX_PATH> room{};
      GetCurrentDirectoryW(MAX_PATH, room.data());
      line_out(narrow(room.data()));
    } else if (ask.rfind("handle ", 0) == 0) {  // a handle's value in the test's process: is it ours too?
      const HANDLE h = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(std::strtoull(ask.c_str() + 7, nullptr, 10)));
      line_out(SetEvent(h) ? "set" : "not ours");
    } else if (ask == "start") {  // a process of its own
      STARTUPINFOW si{};
      si.cb = sizeof si;
      PROCESS_INFORMATION pi{};
      std::array<wchar_t, MAX_PATH> room{};
      GetModuleFileNameW(nullptr, room.data(), MAX_PATH);
      const BOOL ok = CreateProcessW(room.data(), nullptr, nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi);
      if (ok) TerminateProcess(pi.hProcess, 0);
      line_out(ok ? "started" : "refused");
    } else if (ask == "memory") {
      line_out(VirtualAlloc(nullptr, SIZE_T{3} << 29, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) != nullptr ? "given" : "refused");
    } else if (ask == "flood") {  // more than a look takes, as fast as it goes
      const std::string piece(1u << 20, 'x');
      for (int i = 0; i < 16; ++i) line_out(piece);
    } else if (ask == "sleep") {
      Sleep(INFINITE);
    } else if (ask == "end") {
      TerminateProcess(GetCurrentProcess(), 7);
    }
  }
}

// ---- The test.
std::wstring beside(const wchar_t* name) {
  std::wstring path(32'768, L'\0');
  path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
  return path.substr(0, path.find_last_of(L'\\') + 1) + name;
}
std::string ask(ReaderPipe& p, std::string_view what) {
  if (!p.give(std::string(what) + "\n")) return "not given";
  std::string got;
  for (int i = 0; i < 2000 && got.find('\n') == std::string::npos; ++i) {
    if (!p.take(got)) return "closed";
    if (got.find('\n') == std::string::npos) Sleep(5);
  }
  return got.substr(0, got.find('\n'));
}
bool gone(HANDLE process) { return WaitForSingleObject(process, 5000) == WAIT_OBJECT_0; }

void own() {
  using Started = ReaderProcess::Started;
  const std::wstring twin = beside(L"reader-double.exe");
  {
    ReaderPipe none(beside(L"no such.exe")), folder(beside(L"")), odd(beside(L"not-a-program.exe"));
    check(none.start() == Started::NoProgram, "a program that is not there");
    check(folder.start() == Started::NoProgram, "a folder in its place");
    check(odd.start() == Started::No, "a file that is no program");
    std::string got;
    check(!odd.give("x") && !odd.take(got) && !odd.end(), "nothing runs after it");
  }
  // A handle that any process started with bInheritHandles would get.
  SECURITY_ATTRIBUTES inherited{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
  const HANDLE event = CreateEventW(&inherited, TRUE, FALSE, nullptr);
  SetEnvironmentVariableW(L"EN_READER_TEST", L"secret");
  ReaderPipe p(twin);
  check(p.start() == Started::Yes, "it starts");
  check(ask(p, "line") == "reader-double.exe", "its command line is its name");
  const std::string env = ask(p, "environment");
  check(env.find("SystemRoot=") != std::string::npos && env.find("secret") == std::string::npos, "its environment");
  std::printf("environment=%s\n", env.c_str());
  std::printf("folder=%s\n", ask(p, "folder").c_str());
  const std::string given = ask(p, "handle " + std::to_string(reinterpret_cast<std::uintptr_t>(event)));
  check(given == "not ours" || WaitForSingleObject(event, 0) != WAIT_OBJECT_0, "it has no handle but its pipes");
  std::printf("start=%s\n", ask(p, "start").c_str());
  std::printf("memory=%s\n", ask(p, "memory").c_str());

  // It says more than a look takes: a look ends all the same, and nothing is lost.
  check(p.give("flood\n"), "asked for a flood");
  std::string all;
  std::size_t most = 0;
  for (int i = 0; i < 4000 && all.size() < 16 * ((1u << 20) + 1); ++i) {
    const std::size_t before = all.size();
    check(p.take(all), "it is open");
    most = std::max(most, all.size() - before);
    Sleep(2);
  }
  check(all.size() == 16 * ((1u << 20) + 1), "all of a flood");
  check(most <= (4u << 20) + 64 * 1024, "a look's most");

  // It reads nothing: what it is given is refused once there is no room, and nobody waits.
  check(p.give("sleep\n"), "asked to sleep");
  const ULONGLONG t0 = GetTickCount64();
  bool took = true;
  for (int i = 0; i < 64 && took; ++i) took = p.give(std::string(64 * 1024, 'y'));
  check(!took, "a question it has no room for is refused");
  check(GetTickCount64() - t0 < 2000, "and nobody waited");
  HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, p.id());
  check(process != nullptr && WaitForSingleObject(process, 0) == WAIT_TIMEOUT, "it runs");
  check(!p.end(), "it had not ended by itself");
  check(process != nullptr && gone(process), "ended while it sleeps");
  if (process != nullptr) CloseHandle(process);

  // The same object starts another; one that ends by itself says its code.
  check(p.start() == Started::Yes, "it starts again");
  check(p.give("end\n"), "asked to end");
  std::string rest;
  int looks = 0;
  while (p.take(rest) && ++looks < 1000) Sleep(5);
  check(looks < 1000 && rest.empty(), "its end is seen");
  const auto code = p.end();
  check(code && *code == 7, "its code");
  CloseHandle(event);
}

// Whoever started the reader is killed: the reader goes too, though nobody ended it.
void left(const std::wstring& twin) {
  SECURITY_ATTRIBUTES inherited{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
  HANDLE in = nullptr, tell = nullptr, hear = nullptr, out = nullptr;
  check(CreatePipe(&in, &tell, &inherited, 0) && CreatePipe(&hear, &out, &inherited, 0), "two pipes");
  STARTUPINFOW si{};
  si.cb = sizeof si;
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdInput = in;
  si.hStdOutput = out;
  PROCESS_INFORMATION pi{};
  std::wstring line = L"starter left \"" + twin + L"\"";
  std::array<wchar_t, MAX_PATH> self{};
  GetModuleFileNameW(nullptr, self.data(), MAX_PATH);
  const BOOL runs = CreateProcessW(self.data(), line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi);
  CloseHandle(in);
  CloseHandle(out);
  check(runs != FALSE, "a starter");
  if (!runs) return;
  std::string id;
  char c = 0;
  DWORD n = 0;
  while (ReadFile(hear, &c, 1, &n, nullptr) && n == 1 && c != '\n') id += c;
  const HANDLE reader = OpenProcess(SYNCHRONIZE, FALSE, std::strtoul(id.c_str(), nullptr, 10));
  check(reader != nullptr && WaitForSingleObject(reader, 0) == WAIT_TIMEOUT, "its reader runs");
  WriteFile(tell, "\n", 1, &n, nullptr);
  check(gone(pi.hProcess), "the starter is dead");
  check(reader != nullptr && gone(reader), "the reader goes with whoever started it");
  if (reader != nullptr) CloseHandle(reader);
  for (const HANDLE h : {tell, hear, pi.hThread, pi.hProcess}) CloseHandle(h);
}

const char* word(en::overlay::DevkitFault f) {
  constexpr std::array<const char*, 12> kWords = {"none", "not_found", "busy", "io", "malformed", "damaged",
                                                  "too_large", "unsupported", "no_key", "no_oodle", "stopped", "failed"};
  return kWords[static_cast<std::size_t>(f)];
}

void kit(const std::wstring& reader, const std::wstring& game) {
  std::string path(3 * game.size(), '\0');
  path.resize(static_cast<std::size_t>(WideCharToMultiByte(CP_UTF8, 0, game.data(), static_cast<int>(game.size()), path.data(),
                                                           static_cast<int>(path.size()), nullptr, nullptr)));
  ReaderPipe p(reader);
  Devkit d(p, EN_LABEL, path);
  using State = en::overlay::DevkitFacts::State;
  const ULONGLONG t0 = GetTickCount64();
  while (GetTickCount64() - t0 < 60'000) {
    d.step(true, {true, false}, GetTickCount64());
    if (d.facts().state == State::Stopped || d.facts().own.known) break;
    Sleep(10);
  }
  const auto& f = d.facts();
  std::printf("state=%d\nwhy=%d\ngame=%s\narchives=%u\nusable=%u\noodle=%s\nchecked=%d\nparts=", static_cast<int>(f.state),
              static_cast<int>(f.why), word(f.game), f.archives, f.usable, word(f.oodle), f.checked);
  for (const auto part : f.parts) std::printf("%s ", word(part));
  std::printf("\nown=%s %u %u %zu", word(f.own.why), f.own.lines, f.own.names, f.own.places.size());
  std::printf("\nnotes=");
  HANDLE process = p.id() != 0 ? OpenProcess(SYNCHRONIZE, FALSE, p.id()) : nullptr;
  d.close(GetTickCount64());
  for (const Devkit::Note& n : d.take_notes()) {
    std::printf("%d:%.*s:%.*s", static_cast<int>(n.what), static_cast<int>(n.asked.size()), n.asked.data(),
                static_cast<int>(n.how.size()), n.how.data());
    if (n.exit) std::printf(":%u", static_cast<unsigned>(*n.exit));
    std::printf(" ");
  }
  std::printf("\n");
  if (process != nullptr) {
    check(gone(process), "the reader is gone once closed");
    CloseHandle(process);
  }
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  std::array<wchar_t, MAX_PATH> self{};
  GetModuleFileNameW(nullptr, self.data(), MAX_PATH);
  if (std::wstring_view(self.data()).ends_with(L"reader-double.exe")) return be_the_double();
  const std::wstring_view how = argc > 1 ? argv[1] : L"";
  if (how == L"own") {
    own();
    left(beside(L"reader-double.exe"));
  } else if (how == L"kit" && argc == 4) {
    kit(argv[2], argv[3]);
  } else if (how == L"left" && argc == 3) {
    ReaderPipe p(argv[2]);
    check(p.start() == ReaderProcess::Started::Yes, "it starts");
    std::printf("%lu\n", p.id());
    std::fflush(stdout);
    (void)line_in();
    TerminateProcess(GetCurrentProcess(), 0);
  } else {
    return 2;
  }
  std::fflush(stdout);
  return g_failed == 0 ? 0 : 1;
}
