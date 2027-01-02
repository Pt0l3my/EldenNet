#pragma once
// The game's own side of the reader of talk scripts (O267; the devkit's proposal 0013 §20): when eldennet-devkit.exe
// runs beside the game, what it is asked, and when it is given up. The questions are TalkReading's (talk_read.hpp),
// RowsReading's (rows_read.hpp; O285) and those for the pictures of a merchant's goods (wares.hpp; O285); the process
// and its pipes stand behind ReaderProcess (devkit.hpp), as the dashboard's do.
//
// - It runs while the game's own talk is to be taken over (debug.game_talk), or somebody's own list is told
//   (features.offers), and the Tarnished is in the world, and ends with that. What it opened stays open between two talks: the first of a session waits for it, no other does.
// - One question at a time, and of each kind the newest alone waits: whoever is asked about now, the one before is of
//   no use. The lines go first: a talk stands still for them, and for a list nothing does; the pictures go last. Of
//   those the reader has kPicturesAhead at a time, for a shop has dozens, each soon made, and the next wake may be far;
//   anything else waits behind no more than those.
// - A process that stopped, was stopped for what it said, or said nothing, is started again after a while, a few times a
//   session, and then no more. A game that can't be read, or another build's program, isn't tried twice.
// - T6 steps this and never waits.
// - For the log there are a word and counts. What a question or an answer holds is the game's.
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/shell/logline.hpp"
#include "en/shell/reader_talk.hpp"
#include "en/shell/rows_read.hpp"
#include "en/shell/talk_read.hpp"
#include "en/shell/wares.hpp"
#include "en/shell/wares_census.hpp"

namespace en::shell {

// Pictures have no note each: how many came, had nothing on them or weren't there, and the time they took. (Outside the
// class, for clang with libstdc++ makes no optional of a class's own part while the class isn't whole.)
struct PictureCount {
  std::uint32_t drawn = 0, blank = 0, missing = 0;
  std::uint64_t ms = 0, most_ms = 0;
};

class TalkScripts {
 public:
  static constexpr std::uint64_t kOpenMs = 60'000;    // for the answer to `open`, beside a game that loads
  // For each other. A body whose talk has no script costs one look at every map, once in a session of the reader: the
  // talk has long gone on without it (kTalkReadMs), and the look is let end, since every later question gains by it.
  static constexpr std::uint64_t kAnswerMs = 60'000;
  static constexpr std::uint64_t kAgainMs = 30'000;   // from a stop to the next start
  static constexpr std::uint32_t kMostStarts = 3;     // of a session
  static constexpr std::uint64_t kBetweenMs = 100;    // from an answer that was no picture to the next question
  static constexpr std::size_t kPicturesAhead = kWaresAtOnce;

  // As Devkit's: this build's label, and the game's executable as UTF-8, or empty when it isn't known.
  TalkScripts(ReaderProcess& process, std::string label, std::string game);

  void step(bool wanted, std::uint64_t now_ms);
  void ask(TalkQuestion question) { next_ = std::move(question); }
  void ask(RowsQuestion question) { next_rows_ = std::move(question); }
  void ask(Wares::PictureAsk question) { next_pictures_.push_back(question); }  // all of them are answered
  void ask(WaresCensus::PicturedAsk question) { next_pictured_ = std::move(question); }

  // A question's end: its number, and what the script says; none when it could not be asked or answered.
  struct Heard {
    std::uint32_t ref = 0;
    std::optional<TalkRoad> road;
  };
  [[nodiscard]] std::vector<Heard> take_heard() { return std::exchange(heard_, {}); }
  struct HeardRows {
    std::uint32_t ref = 0;
    std::optional<RowsFound> rows;
  };
  [[nodiscard]] std::vector<HeardRows> take_rows() { return std::exchange(heard_rows_, {}); }
  struct HeardPicture {
    std::uint32_t ref = 0;
    std::optional<WarePicture> picture;  // none too where the game has none of that number
  };
  [[nodiscard]] std::vector<HeardPicture> take_pictures() { return std::exchange(heard_pictures_, {}); }

  struct HeardPictured {
    std::uint32_t ref = 0;
    std::optional<std::uint32_t> how_many;
  };
  [[nodiscard]] std::vector<HeardPictured> take_pictured() { return std::exchange(heard_pictured_, {}); }

  struct Note {
    enum class What : std::uint8_t { Started, Opened, Road, Rows, Stopped, Closed } what = What::Started;
    std::string_view how;  // "ok", a fault's word, or why it halted there or stopped
    std::uint64_t ms = 0;  // since it was asked, or since the start
    std::uint32_t lines = 0, answers = 0, needs = 0;  // of Road, as are the next two; of Rows the last alone
    std::optional<std::uint32_t> asks;  // the kind of question it halted at, by the game's number for the kind
    bool more = false;                  // something was left out for a limit of the message
    // What the script asks where it stays (the devkit's 0013 §20.13); of flags how many, and nothing says which.
    std::vector<dk::messages::LinesFound::Stay> stays;
    bool stays_again = false;                                   // the same as the last road's that had any
    std::optional<std::uint32_t> exit;                          // of a process that had ended by itself
  };
  // Since this was last asked for; none when none was asked for.
  [[nodiscard]] std::optional<PictureCount> take_picture_count() { return std::exchange(pictures_, std::nullopt); }
  [[nodiscard]] std::vector<Note> take_notes() { return std::exchange(notes_, {}); }

  [[nodiscard]] bool open() const noexcept { return reader_.open(); }
  [[nodiscard]] bool runs() const noexcept { return reader_.runs(); }

 private:
  void start(std::uint64_t now_ms);
  [[nodiscard]] bool ask_next(std::uint64_t now_ms);
  void read(std::uint64_t now_ms);
  // False when it was no answer to a question of a talk, and the reader was stopped for it.
  bool take(ReaderTalk::Said& said, std::uint64_t now_ms);
  void stopped(const ReaderTalk::Said& said, std::uint64_t now_ms);
  enum class Of : std::uint8_t { Lines, Rows, Picture, Pictured };
  struct Asked {
    Of of = Of::Lines;
    std::uint32_t ref = 0;
  };
  void nothing(Asked asked);  // no answer comes to it
  void forget();

  ReaderTalk reader_;
  bool stopped_ = false;  // and not yet started again
  bool off_ = false;      // for good
  std::uint32_t starts_ = 0;
  std::uint64_t stopped_ms_ = 0;
  std::optional<TalkQuestion> next_;    // not asked yet
  std::optional<RowsQuestion> next_rows_;
  std::deque<Wares::PictureAsk> next_pictures_;
  std::optional<WaresCensus::PicturedAsk> next_pictured_;
  std::deque<Asked> asked_;             // what waits for its answer: pictures, and at the end one thing else at most
  std::uint64_t told_ms_ = 0;           // the last answer
  bool drew_ = false;                   // it was a picture's
  std::vector<Heard> heard_;
  std::vector<HeardRows> heard_rows_;
  std::vector<HeardPicture> heard_pictures_;
  std::vector<HeardPictured> heard_pictured_;
  std::optional<PictureCount> pictures_;
  std::vector<Note> notes_;
  std::vector<dk::messages::LinesFound::Stay> stays_;  // of the last road that had any
};

[[nodiscard]] std::string_view to_string(TalkScripts::Note::What what) noexcept;
// A note for the log: its own line, and one more for each question the script stays at, unless they are the last road's.
[[nodiscard]] std::vector<Line> lines_of(const TalkScripts::Note& note);

}  // namespace en::shell
