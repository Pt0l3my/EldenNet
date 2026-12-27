#pragma once
// The player's own sound files (O277, proposal 0022 §4), read by the devkit's reader in a process that opens no game: a
// file is a stranger's, so nothing of it is parsed here, and whatever state the game's own recordings are in, or another
// question about them, it isn't waited for.
//
// - One file at a time, in the order they came; each is answered once, with what was read of it or with a word for why
//   nothing could be. One that was dropped, not at all.
// - A process that stops takes with it the file it had, and no other: the next has a new one. One that never came up
//   takes the first that waits, or it would be tried for ever.
// - Our copy of a file goes as soon as its last piece is given. In memory alone, and in no log but its kind, how it went
//   and how long its sound lasts.
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "en/shell/reader_talk.hpp"

namespace en::shell {

// What was read of a file.
struct PlayerFile {
  using Kind = dk::messages::FileTaken::Kind;
  using Why = dk::messages::Outcome;
  Kind kind = Kind::Other;  // by what it holds, never by its name
  // Ok, or: Unsupported, a kind of file or of sound that isn't read (for an XWM or a FUZ, LIKELY that this Windows came
  // without its decoder); Malformed, no sound in it that can be read; TooLarge.
  Why why = Why::Ok;
  std::uint32_t rate = 0, channels = 0;  // the file's own; 0 where they weren't found
  std::uint32_t millis = 0;              // of what follows: ten minutes at most, 0 unless Ok
  bool longer = false;                   // the file went on past that
  std::string samples;  // one channel, kPlayerFileRate a second, each a signed number of 16 bits, low byte first
};
inline constexpr std::uint32_t kPlayerFileRate = dk::messages::kFileRate;
inline constexpr std::size_t kPlayerFileMost = dk::messages::kMostFile;  // bytes
[[nodiscard]] std::string_view to_string(PlayerFile::Kind kind) noexcept;

class PlayerFiles {
 public:
  static constexpr std::uint64_t kOpenMs = 30'000;    // from the start to the process's first word
  static constexpr std::uint64_t kAnswerMs = 45'000;  // each piece; with the last the file is read
  static constexpr std::uint64_t kLingerMs = 5'000;   // from the last answer to the end of the process
  static constexpr std::size_t kMostWaiting = 4;      // files; a further one is answered at once with "full"

  PlayerFiles(ReaderProcess& process, std::string label);

  void add(std::uint32_t ref, std::string bytes);
  void drop(std::uint32_t ref);
  void step(std::uint64_t now_ms);
  void close(std::uint64_t now_ms);  // the session ends: whatever waits is dropped

  struct Told {
    std::uint32_t ref = 0;
    std::variant<std::string_view, PlayerFile> what;  // a word for why nothing could be read, or the file
    std::uint64_t ms = 0;                             // since its first piece went
    std::optional<std::uint32_t> exit;                // of a process that had ended by itself
    bool dropped = false;                             // nobody waits for it any more
  };
  [[nodiscard]] std::vector<Told> take_told() { return std::exchange(told_, {}); }

  [[nodiscard]] bool runs() const noexcept { return reader_.runs(); }
  [[nodiscard]] bool idle() const noexcept { return waiting_.empty(); }
  // Pieces go to and fro, each with its answer at once: a step soon is worth it. While the file is being read it isn't.
  [[nodiscard]] bool quick() const noexcept { return begun_ && (whole_ || sent_ != total_); }

 private:
  struct Waiting {
    std::uint32_t ref = 0;
    std::string bytes;
  };
  void stopped(const ReaderTalk::Said& said, std::uint64_t now_ms);
  void read(std::uint64_t now_ms);
  void send(std::uint64_t now_ms);
  bool take(dk::messages::Answer& answer, std::uint64_t now_ms);
  void done(decltype(Told::what) what, std::uint64_t now_ms, std::optional<std::uint32_t> exit = {});

  ReaderTalk reader_;
  std::deque<Waiting> waiting_;  // the first of them is at hand once `begun_`
  bool begun_ = false;
  bool dropped_ = false;         // and nobody waits for it any more
  std::uint64_t since_ms_ = 0;
  std::uint32_t total_ = 0;      // its bytes,
  std::uint32_t sent_ = 0;       // and so many of them are with the reader
  bool whole_ = false;           // it has been read; the pieces of its sound come
  PlayerFile file_;
  std::uint32_t samples_ = 0;    // that its sound has
  std::uint64_t told_ms_ = 0;
  bool served_ = false;          // this process has answered for a file
  std::vector<Told> told_;
};

}  // namespace en::shell
