#pragma once
// What a person's own list holds now (O285; proposal 0024 §3): the core says whose is wanted (Outputs::rows_want), the
// reader, a process of its own, walks that talk's script and tells which entries hold, given the flags of the moment,
// which the game's thread reads. This is the order of it, beside the takeover's (talk_read.hpp), whose rings and reader
// it shares.
//
// - **First which flags, then what holds.** The first question for a person has no flags and tells which are asked
//   about; they are read, and the next has them. A way may open behind a flag that was not known, so the questions go
//   on until none is new, kRowsQuestions at most. For somebody met before, the flags are read first.
// - **An entry holds or it isn't told.** The reader gives the words of an entry only where all that the script asks on
//   its way is known and holds; what it isn't sure of comes as a number, and is counted here for the log.
// - **As long as they are wanted, looked at again.** Every kTalkLookMs the flags are read, and where one has changed the
//   entries are asked for anew. Until the answer comes the ones before hold; where none comes they go.
// - **Nothing waits for ever.** A question that gets no answer within kTalkReadMs is given up, and asked again after
//   kRowsAgainMs, a few times.
//
// Pure. The words are the game's: in memory alone, and gone with the want.
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/core.hpp"
#include "en/proto/talk_read.hpp"
#include "en/shell/talk_read.hpp"

namespace en::shell {

inline constexpr std::uint32_t kRowsQuestions = 5;
inline constexpr std::uint64_t kRowsAgainMs = 10'000;
inline constexpr std::uint32_t kRowsTries = 3;       // for one person, until somebody else is wanted
inline constexpr std::size_t kRowsPeople = 8;        // whose flags are kept
inline constexpr std::uint32_t kRowsRefs = 1u << 31;  // set in every ref of these, and in none of talk_read.hpp's

// For the reader.
struct RowsQuestion {
  std::uint32_t ref = 0;
  TalkWhose whose;
  std::vector<std::pair<std::uint32_t, bool>> flags;

  friend bool operator==(const RowsQuestion&, const RowsQuestion&) = default;
};

// The goods behind an entry: the first and the last row of the shops' table (wares.hpp). For nobody's log.
struct ShopRows {
  std::int64_t entry = 0;  // core::TalkRow's
  std::uint32_t first = 0, last = 0;

  friend bool operator==(const ShopRows&, const ShopRows&) = default;
};

// Any list or question of the talk, further ones too, as the reader tells them: for open_question.hpp.
struct TalkList {
  struct Row {
    std::int64_t answer = 0;
    std::string words;  // empty where there are none
    bool sure = false;  // all that is asked on the way to it is known, and holds: only then, or where the screen tells that
                        // it stands there, may its words be shown to anybody
    core::TalkRow::Leads leads = core::TalkRow::Leads::Unknown;

    friend bool operator==(const Row&, const Row&) = default;
  };
  struct Under {  // it comes up behind that answer of that list
    std::uint32_t list = 0;  // its place among all of them
    std::int64_t answer = 0;

    friend bool operator==(const Under&, const Under&) = default;
  };
  std::uint32_t mark = 0;  // the same at every reading of the talk, whatever the flags are, and of the same list behind
                           // another answer; 0: the reader gives none
  bool box = false;      // a question with a box of its own: the answers are 1 and 2, and have no words
  bool first = false;    // it may come up before anything was chosen
  std::string words;     // a box's own
  std::vector<Under> under;
  std::vector<Row> rows;

  friend bool operator==(const TalkList&, const TalkList&) = default;
};

// And from it: the entries of the list that the talk begins with, those that hold with their words.
struct RowsFound {
  std::vector<core::TalkRow> rows;   // that hold, in the script's order
  std::vector<ShopRows> shops;       // of them, one for each that leads to goods to buy
  std::vector<std::int64_t> sells;   // and those that open the page on which the player sells
  std::uint32_t lists = 0;           // that the talk has, further ones and questions among them
  std::uint32_t all = 0;             // the entries of the one it begins with, held or not
  std::uint32_t mute = 0;            // of them, those that hold but came without words
  std::vector<std::uint32_t> asks;   // what is asked on the way to one that isn't told, and is no flag: the questions'
                                     // own numbers, each once
  std::vector<std::uint32_t> needs;  // flags it hadn't been told
  bool more = false;                 // something was left out for a limit
  std::vector<TalkList> every;       // all of them
};

class RowsReading {
 public:
  // For the log: numbers and fixed words.
  struct Note {
    std::string_view what;  // "known", or why nothing is: "failed" (the reader had no answer), "flags", "late"
    std::uint32_t lists = 0, all = 0, held = 0, flags = 0, questions = 0, ms = 0;
    std::array<std::uint32_t, 5> leads{};  // of those that hold, by core::TalkRow::Leads
    std::uint32_t mute = 0;                // as RowsFound's
    std::uint32_t left = 0;                // flags it still asked for with its last question used up
    std::string asks;                      // as RowsFound's, "9-14", the first few
    bool changed = false;  // a flag did: asked for anew
    bool more = false;
  };

  void want(std::optional<proto::ChrHandle> body, const TalkWhose& whose, std::uint64_t now_ms);
  // The next question for the reader, once; and the next ask for the game's thread, once.
  [[nodiscard]] std::optional<RowsQuestion> question() { return std::exchange(question_, std::nullopt); }
  [[nodiscard]] std::optional<proto::TalkAsk> ask();
  // The reader's answer to the question `ref`; none: it failed.
  void found(std::uint32_t ref, std::optional<RowsFound> found, std::uint64_t now_ms);
  void told(const proto::TalkTold& told, std::uint64_t now_ms);
  void tick(std::uint64_t now_ms);
  // For the core, once: the entries that hold now, none where nothing is known.
  [[nodiscard]] std::optional<core::CoreInput::Rows> rows() { return std::exchange(rows_, std::nullopt); }
  [[nodiscard]] std::vector<Note> notes() { return std::exchange(notes_, {}); }
  // The goods behind an entry of the person wanted, while the entries told hold; none where it leads elsewhere. Without
  // an entry: of the first that leads to any.
  [[nodiscard]] std::optional<ShopRows> shop_of(std::optional<std::int64_t> entry = std::nullopt) const;
  // Whether this entry of theirs, or any, opens the page on which the player sells.
  [[nodiscard]] bool sells(std::optional<std::int64_t> entry = std::nullopt) const;
  // All the talk's lists while they are known, and since when no flag they hang on has changed: by the last look that
  // was made, or up to now where they hang on none.
  struct Lists {
    const std::vector<TalkList>& all;
    bool whole;  // none was left out
    std::uint64_t as_of_ms;
  };
  [[nodiscard]] std::optional<Lists> lists(std::uint64_t now_ms) const;
  // The next look at the flags is to be made at once.
  void look_now() noexcept { hurry_ = true; }

 private:
  enum class Step : std::uint8_t { Idle, Flags, Asking, Look };
  struct Met {
    TalkWhose whose;
    std::vector<std::uint32_t> needs;
  };
  void begin(std::uint64_t now_ms);
  void read_flags(std::uint64_t now_ms);
  void put_question();
  void give(std::vector<core::TalkRow> rows);
  void fail(std::string_view why, std::uint64_t now_ms);
  void rest(std::uint64_t now_ms);
  Met& met();
  std::uint32_t next_ref() noexcept { return ref_ = kRowsRefs | (ref_ + 1); }

  std::optional<proto::ChrHandle> body_;
  TalkWhose whose_;
  Step step_ = Step::Idle;
  std::uint32_t ref_ = kRowsRefs;  // of what is asked now: an answer to one before is let go
  std::uint32_t questions_ = 0;
  std::uint32_t failed_ = 0;
  std::uint64_t since_ms_ = 0;
  std::uint64_t rested_ms_ = 0;
  std::vector<Met> people_;  // the last one last
  std::vector<proto::TalkAsk> asks_;      // to be given out
  std::vector<proto::TalkAsk> awaiting_;  // given out and not answered
  std::vector<std::pair<std::uint32_t, bool>> flags_;  // as the entries were asked for
  std::vector<std::pair<std::uint32_t, bool>> seen_;   // by a look
  std::vector<ShopRows> shops_;                        // of the entries the core holds
  std::vector<std::int64_t> sells_;                    // likewise
  std::vector<TalkList> lists_;
  bool whole_ = false;
  std::uint64_t flags_ms_ = 0;  // since when the flags of the step under way are read
  std::uint64_t as_of_ms_ = 0;  // and those by which the lists were told
  bool hurry_ = false;
  bool known_ = false;    // an answer came for this person: the flags are looked at again
  bool given_ = false;    // the core holds entries of theirs
  bool changed_ = false;
  std::optional<RowsQuestion> question_;
  std::optional<core::CoreInput::Rows> rows_;
  std::vector<Note> notes_;
};

}  // namespace en::shell
