#pragma once
// The recordings of the game's people, as the devkit's reader finds them in the player's own files (O260, O270; the
// devkit's proposal 0013): who has some, what each one says and how long it lasts, and the sound of one. For the page
// that lists them, and for the sample that a person's own voice is made after. And the player's own sound files (O277),
// which a process of their own reads (player_files.hpp).
//
// - One question at a time, in the background: those somebody waits for first, the others in the order they were asked,
//   each of which gives way between two pieces of its answer. A long answer comes in pieces and is told whole.
// - Each ask is answered once, with what was found or with why it can't be had; one that was dropped, not at all.
// - While it may not (somebody is spoken to, or a fight), only what somebody waits for is asked. What was asked still
//   comes.
// - The process runs while there is something to ask and a while longer, for to open the game costs it some seconds. It
//   is not the talk scripts' (talk_scripts.hpp): there a person waits for the answer, and here a question may take a
//   while.
// - One that stops answers whatever waits with why. The next ask starts another, not before a while has passed; and
//   after a few in a row that answered nothing, or one that can't read this game, none is started any more, until the
//   player asks to look again.
// - The words and the sound are the game's: in memory alone, in no file and no log of ours. For the log there are a
//   word and counts.
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "en/shell/player_files.hpp"
#include "en/shell/reader_talk.hpp"

namespace en::shell {

// Which recording: the number of its voice and which of its takes, the same from start to start.
struct Recording {
  std::int32_t voice = 0;
  std::uint32_t which = 0;
  friend bool operator==(const Recording&, const Recording&) = default;
};
struct Speaker {
  std::uint32_t key = 0;             // whose, the same from start to start, and LIKELY from one version of the game to
                                     // the next
  std::vector<std::int32_t> rows;    // the character's rows of their bodies on the maps, rising; none when no map tells
  std::vector<std::uint32_t> talks;  // and those bodies' talks
  std::uint32_t recordings = 0;      // how many they have, and how many of them last long enough for a sample, but not
  std::uint32_t fitting = 0;         // too long
  friend bool operator==(const Speaker&, const Speaker&) = default;
};
struct Speakers {
  std::vector<Speaker> all;  // by rising key, each with a recording or more
  std::uint32_t unread = 0;  // files that could not be read: somebody may be missing
  bool more = false;         // something was left out for a limit of the message
};
struct Saying {
  Recording recording;
  std::uint32_t millis = 0;
  bool sure = false;  // that the words are this recording's, as the line has only one
  std::string words;  // the English table's, UTF-8; none where it has no text
  std::vector<std::int32_t> rows = {};  // the bodies whose talk says it, rising; none where no script is known to
  friend bool operator==(const Saying&, const Saying&) = default;
};
struct Sayings {
  std::uint32_t key = 0;
  std::vector<Saying> all;  // by rising voice, then `which`
};
struct Sound {
  Recording recording;
  std::uint32_t rate = 0;  // samples a second
  std::string samples;     // one channel, each a signed number of 16 bits, low byte first
};

class Recordings {
 public:
  static constexpr std::uint64_t kOpenMs = 60'000;    // for the answer to `open`, beside a game that loads
  // The first question of a process on who there is or what they say: every map and every talk script is opened for it.
  static constexpr std::uint64_t kWhoMs = 120'000;
  static constexpr std::uint64_t kAnswerMs = 45'000;  // each other; the first sound looks through the voices alone
  static constexpr std::uint64_t kLingerMs = 60'000;  // from the last answer to the end of the process
  static constexpr std::uint64_t kAgainMs = 10'000;   // from a stop to the next start
  static constexpr std::uint32_t kMostStarts = 3;     // in a row that answered nothing
  static constexpr std::size_t kMostWaiting = 64;     // asks; a further one is answered at once with "full"

  // As Devkit's: this build's label, and the game's executable as UTF-8, or empty when it isn't known. `files` is the
  // process for the player's own files.
  Recordings(ReaderProcess& process, ReaderProcess& files, std::string label, std::string game);

  enum class When : std::uint8_t { Soon, Idle };  // somebody waits for it; or whenever there is time
  // Each gives the number under which its answer comes.
  std::uint32_t who(When when);
  std::uint32_t says(std::uint32_t key, When when);
  std::uint32_t sound(Recording recording, When when);
  // A sound file of the player's own, all of its bytes, kPlayerFileMost at most: somebody always waits for it, so it is
  // read whatever `may` says, beside whatever else is asked, and with no game that could be opened too.
  std::uint32_t file(std::string bytes);
  void drop(std::uint32_t ref);
  // The player asks to look again: the next ask starts a process, though none was started any more.
  void again() noexcept;

  struct Heard {
    std::uint32_t ref = 0;
    // What was asked for, or a word for why not: "none" for a sound that the game's files don't have. A file that the
    // reader looked into and can't use is a PlayerFile, which says why.
    std::variant<std::string_view, Speakers, Sayings, Sound, PlayerFile> what;
  };
  // Every answer that is there: for whoever is the only one to ask (the tests). The DLL's askers share one reader.
  [[nodiscard]] std::vector<Heard> take_heard() { return std::exchange(heard_, {}); }
  // The answer with this number alone, once it is there; the others stay for whoever asked for them.
  [[nodiscard]] std::optional<Heard> take_heard(std::uint32_t ref);

  void step(bool may, std::uint64_t now_ms);
  void close(std::uint64_t now_ms);  // the session ends: whatever waits is dropped

  struct Note {
    enum class What : std::uint8_t { Started, Opened, Who, Says, Sound, File, Stopped, Closed } what = What::Started;
    std::string_view how;      // "ok", "none", a fault's word, or why it stopped
    std::uint64_t ms = 0;      // since it was asked, all its pieces together, or since the start
    std::uint32_t count = 0;   // the people of Who, the recordings of Says, the milliseconds of Sound and of File
    std::uint32_t unread = 0;  // of Who alone
    std::string_view kind;     // of File alone, once it was looked into: "mp3" and so on
    std::optional<std::uint32_t> exit;  // of a process that had ended by itself
  };
  [[nodiscard]] std::vector<Note> take_notes() { return std::exchange(notes_, {}); }

  [[nodiscard]] bool runs() const noexcept { return reader_.runs(); }  // the game's
  [[nodiscard]] bool idle() const noexcept { return !now_ && waiting_.empty() && files_.idle(); }
  // A file of the player's goes to and fro in pieces: a step within some milliseconds is worth it.
  [[nodiscard]] bool quick() const noexcept { return files_.quick(); }

 private:
  struct Ask {
    std::uint32_t ref = 0;
    When when = When::Idle;
    // Who there is; what the one with this key says; the sound of this one.
    std::variant<std::monostate, std::uint32_t, Recording> of;
    bool dropped = false;
  };
  std::uint32_t next_ref() noexcept { return refs_ = refs_ == 0xFFFF'FFFFu ? 1 : refs_ + 1; }
  std::uint32_t add(When when, decltype(Ask::of) of);
  void tell_why(std::uint32_t ref, std::string_view why);
  void tell_files();
  void start(std::uint64_t now_ms);
  void read(std::uint64_t now_ms);
  void send(std::uint64_t now_ms);  // the next piece of the question at hand
  // False when it was no answer to what was asked, or didn't fit the pieces before it.
  bool take(dk::messages::Answer& answer, std::uint64_t now_ms);
  void done(std::string_view how, std::uint32_t count, decltype(Heard::what) what, std::uint64_t now_ms);
  void stopped(const ReaderTalk::Said& said, std::uint64_t now_ms);

  ReaderTalk reader_;
  PlayerFiles files_;
  std::deque<Ask> waiting_;
  std::optional<Ask> now_;        // the question at hand,
  std::uint64_t since_ms_ = 0;    // since when,
  Sayings sayings_;               // and what of its answer is here
  Sound sound_;
  std::uint32_t refs_ = 0;
  std::uint32_t starts_ = 0;      // in a row that answered nothing
  bool looked_ = false;           // the process at hand has opened the maps and the scripts
  std::string_view off_;          // why none is started any more; empty while one may be
  bool stopped_ = false;
  std::uint64_t stopped_ms_ = 0;
  std::uint64_t told_ms_ = 0;     // the last answer, or the opening
  std::vector<Heard> heard_;
  std::vector<Note> notes_;
};

[[nodiscard]] std::string_view to_string(Recordings::Note::What what) noexcept;

}  // namespace en::shell
