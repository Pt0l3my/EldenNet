#pragma once
// The devkit's reader as a process of its own (en-shell's devkit.hpp; proposal 0013 §13.2): eldennet-devkit.exe beside
// eldennet.dll, started by its full path with a pipe each way, and nothing else of this process:
//
// - it inherits its two ends of the pipes and no other handle;
// - its command line is its own name, its environment is SystemRoot alone, its folder is Windows' own: the game's path
//   goes through the pipe;
// - it runs in a job object: it can start no process, holds 1 GiB at most, dies without a dialogue when it crashes, and
//   ends when this process does, however that ends;
// - no call here waits for it, but for the tenth of a second in which one that has closed its pipes may end.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <optional>
#include <string>
#include <string_view>

#include "en/shell/devkit.hpp"

namespace eldennet {

class ReaderPipe final : public en::shell::ReaderProcess {
 public:
  explicit ReaderPipe(std::wstring program) : program_(std::move(program)) {}
  ReaderPipe(const ReaderPipe&) = delete;
  ReaderPipe& operator=(const ReaderPipe&) = delete;
  ~ReaderPipe() override { (void)end(); }

  Started start() override;
  bool give(std::string_view bytes) override;
  bool take(std::string& into) override;
  std::optional<std::uint32_t> end() override;

  // What the process holds now and at most held, and the processors' time it has had; none without one.
  struct Use {
    std::uint64_t held_kb = 0, most_kb = 0, cpu_ms = 0;
  };
  [[nodiscard]] std::optional<Use> use() const noexcept;
  // Of the process while it runs, for the tests; 0 without one.
  [[nodiscard]] DWORD id() const noexcept { return process_ != nullptr ? GetProcessId(process_) : 0; }

 private:
  std::wstring program_;  // its full path
  HANDLE process_ = nullptr;
  HANDLE job_ = nullptr;
  HANDLE questions_ = nullptr;  // our end: what it reads
  HANDLE answers_ = nullptr;    // our end: what it writes
  bool closed_ = false;         // it has closed its end
};

}  // namespace eldennet
