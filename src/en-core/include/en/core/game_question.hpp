// A question of the game's, or somebody's open list, answered by what the Tarnished says (O286; proposal 0024 §9).
//
// While a question of the game's waits, the chat box stands open with the answers in it, and over them the question.
// What is said there is matched to an answer, by rule (answer_meant.hpp) or by a model; the shell then lights that line
// in the game's window and chooses it (ChosenAnswer). Nobody is asked twice, and no key is the player's to press.
//
// - **Over somebody's open list** no box opens by itself, each time it comes up, and nobody speaks of a choice: the
//   talk key opens one (the owner, 2027-01-02). For an entry that the player wished for before (way_in.hpp) a box that
//   shows nothing holds their keys until it is chosen (ChatBox::unseen).
// - **Words that give no answer** bring the question back: the person takes them up in a few words and puts the choice
//   again (question_task.hpp). Never a guess.
// - **After kSilenceMs without a word** the person says once that there is a choice to make, and what it is. The time
//   stands still while the player types, and while anybody speaks.
// - **The box stays** while the window does: it holds the answers, and the player's keys away from the game's window.
//   Escape puts it away, and the window is the player's to answer by hand; the talk key brings it back.
// - **Where the answers aren't known** (none, or a list nobody could read) no box opens, for nothing could be chosen in
//   it: the person still says that they wait for a word.
// - **By hand too** when the answers aren't known whole (`GameQuestion::whole`), or the choice didn't come about: a
//   notice says which one to choose.
//
// The question and its answers are the game's words: in memory, on our own surfaces and in the prompt, and in no log
// and no file. Pure.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/conversation.hpp"
#include "en/core/own_lines.hpp"
#include "en/core/question_task.hpp"
#include "en/core/spoken_line.hpp"
#include "en/core/talk_rows.hpp"
#include "en/core/taken_lines.hpp"
#include "en/proto/ui.hpp"

namespace en::core {

inline constexpr proto::RequestId kQuestionRequests = kTakenRequests + (proto::RequestId{1} << 45);
inline constexpr std::uint32_t kQuestionViewIds = 0x7000'0000u;
inline constexpr proto::SpeechId kQuestionSpeechIds = proto::SpeechId{1} << 42;
inline constexpr proto::ConvId kQuestionBoxes = proto::ConvId{3} << 30;  // its boxes' numbers, above the call-out's

struct GameAnswer {
  std::int64_t number = 0;  // the script's own, which the game gives for it once it is chosen
  std::string words;        // as the game shows them, on one line; empty in a box of yes and no
  TalkRow::Leads leads = TalkRow::Leads::Unknown;
  bool sure = false;

  friend bool operator==(const GameAnswer&, const GameAnswer&) = default;
};

struct GameQuestion {
  proto::ChrHandle body;  // who asks, or whose list it is
  std::uint32_t id = 0;   // counts the windows: another one, another number
  bool list = false;
  std::string says;                 // the question's own words; empty for a list, or where they aren't known
  std::vector<GameAnswer> answers;  // in the window's order; none: not known, or not yet
  bool whole = false;               // as many as the window has lines, each of them sure: one may be chosen

  friend bool operator==(const GameQuestion&, const GameQuestion&) = default;
};

struct ChosenAnswer {
  std::uint32_t id = 0;     // the question's
  std::uint32_t index = 0;  // its place in the window, from 0
  std::int64_t number = 0;  // the script's own
  std::uint32_t lines = 0;  // how many the window had as its place was told, for in another it is another's; 0: not told

  friend bool operator==(const ChosenAnswer&, const ChosenAnswer&) = default;
};
enum class ChoiceEnd : std::uint8_t {
  Done,    // the game gave the number
  ByHand,  // it didn't come about, or the player took it over: the window still stands
};

// The game's own talk with somebody, to be opened by one press of its talk key: an entry of their list was pressed on a
// screen of ours ("Purchase", "Sell"; proposal 0024 §6). Their list comes as it always does, and the entry is chosen
// there, as an answer given in words is. The screen on which it was pressed (the chat box, or the one beside them) stays
// until CoreInput::TalkOpened comes: once it has gone, nothing is pressed.
struct OpenTalk {
  proto::ChrHandle body;

  friend bool operator==(const OpenTalk&, const OpenTalk&) = default;
};
enum class TalkEnd : std::uint8_t {
  Opened,      // it is under way, by our press or the player's own
  NotOffered,  // the game offers no talk with them now
  OtherAct,    // they are at hand, but the same key does something else first: a thing that lies there is picked up
  ByHand,      // it didn't come about, or the player took it over: the key is theirs to press
};

struct QuestionNote {  // for the log, in numbers and fixed words
  enum class What : std::uint8_t {
    Opened,   // `n` answers; `ok`: whole
    Said,     // a line that gives an answer: `n` from 1, `ok` by rule, else by the model, in `ms`
    Neither,  // one that gives none, in `ms`; `ok`: a model said so
    Told,     // the person said that there is a choice, or put it again; `ms` from its asking
    Failed,   // their line didn't come, or not as it may be said
    Asked,    // the shell is asked for a choice, `n` from 1
    Done,     // it came about, in `ms`
    ByHand,   // it is the player's to make
    PutAway,  // by the player
  };
  What what = What::Opened;
  std::uint32_t id = 0, n = 0;
  std::uint64_t ms = 0;
  bool ok = false;

  friend bool operator==(const QuestionNote&, const QuestionNote&) = default;
};
[[nodiscard]] std::string_view to_string(QuestionNote::What what) noexcept;

struct QuestionIn {
  Mono now = 0;
  bool allowed = false;    // it is switched on, the world is there, no danger, and no other box or talk of ours
  bool calls = false;      // a call may go
  bool page_free = true;   // nobody else's page is up
  const proto::LlmEvent* llm = nullptr;
  const proto::UiEvent* page_ui = nullptr;  // a PageShown of no conversation's
  const proto::UiEvent* ui = nullptr;       // an event of its box's (takes)
  std::optional<proto::Clock> clock;
  bool decisions = false;  // the `decisions` slot is usable; else the dialogue's stands in
  Mono decisions_bound_ms = 0;
  std::span<const ContentFile> decision_prompts;
  const SpeechParts* parts = nullptr;
  Safety safety = Safety::Faithful;
  const LightList* light = nullptr;
  const proto::SpeechNow* voice = nullptr;
  std::optional<std::int64_t>
      wanted;  // the player's wish for an entry of this list, made before it opened (way_in.hpp)
  std::function<std::optional<TakenPerson>(proto::ChrHandle)> person;  // none: EldenNet doesn't speak for them
  std::function<std::optional<RenderedPrompt>(std::size_t persona, proto::ChrHandle, const QuestionTask&)> prompt;
};

struct QuestionOut {
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  std::vector<CallNote> calls;
  std::vector<proto::SpeechOrder> voice;
  std::optional<proto::PageView> page;
  std::optional<ChosenAnswer> choose;
  std::optional<bool> wanted;  // what came of that wish: the entry is taken, or the list hasn't got it
  std::optional<std::string> notice;
  std::vector<TakenSaid> said;
  std::vector<proto::DecisionPick> decided;
  std::vector<QuestionNote> notes;
  bool opened = false;  // a box opened: an input epoch
};

class QuestionBox {
 public:
  static constexpr Mono kSilenceMs = 12000;  // the owner's ten to fifteen seconds, with the line's own way in them
  static constexpr Mono kAgainMs = 3000;     // a box that couldn't open, or lost its input, is tried again
  static constexpr Mono kShutMs = 5000;      // how long the overlay's close of a box shut by the core is waited for
  static constexpr Mono kChooseMs = 8000;    // without an end by then the choice is the player's
  static constexpr Mono kMatchMs = 8000;     // a model's answer, where the slot has no bound of its own
  static constexpr Mono kWholeMs = 1500;     // how long an entry wished for waits for its list to be known whole

  // The window as the shell reads it; none once it is gone. Another number is another window.
  void known(std::optional<GameQuestion> q);
  // How the choice that was asked for ended.
  void chosen(std::uint32_t id, ChoiceEnd end);

  [[nodiscard]] QuestionOut step(const QuestionIn& in);
  // Loading, the title, a content load.
  void clear();

  // Whether a surface event is this box's and not the conversation's.
  [[nodiscard]] bool takes(const proto::UiEvent& e, Mono now) const;
  [[nodiscard]] bool open() const noexcept { return box_.has_value(); }
  // Who asks, or whose list it is, while a window waits.
  [[nodiscard]] std::optional<proto::ChrHandle> body() const { return q_ ? std::optional(q_->body) : std::nullopt; }
  // Whether what waits is `who`'s own list, and no question of theirs.
  [[nodiscard]] bool list_of(proto::ChrHandle who) const noexcept { return q_ && q_->list && q_->body == who; }
  // Whose picture stands beside the open box.
  [[nodiscard]] std::optional<std::size_t> persona() const {
    return box_ && who_ ? std::optional(who_->persona) : std::nullopt;
  }
  // A box is up, or the person says something of theirs: nobody else begins.
  [[nodiscard]] bool busy() const noexcept { return box_.has_value() || line_.has_value(); }
  // The model's box, or the hint that brings it back.
  void show(proto::UiModel& ui) const;

 private:
  struct Box {
    proto::ConvId id = 0;
    std::uint32_t returned = 0;
    std::string note;
    bool unseen = false;  // it only holds the keys for an entry that was wished for
  };
  struct Match {
    proto::RequestId request = 0;
    std::string line;
    Mono at = 0, bound = 0;
  };
  struct Asked {
    proto::RequestId request = 0;
    std::string raw;
    std::string said;  // the Tarnished's words that it takes up; empty: the silence
    Mono at = 0;
    std::shared_ptr<const LightKeys> light;
  };
  struct Choosing {
    std::uint32_t index = 0;
    Mono at = 0;
  };
  [[nodiscard]] std::vector<std::string> words() const;
  void drop(bool line);  // the calls, and the person's line with them
  void hear(const QuestionIn& in, QuestionOut& out);
  void on_ui(const proto::UiEvent& e, const QuestionIn& in, QuestionOut& out);
  void say(std::string line, const QuestionIn& in, QuestionOut& out);
  void neither(std::string line, bool by_model, Mono ms, const QuestionIn& in, QuestionOut& out);
  void take_wanted(std::int64_t entry, const QuestionIn& in, QuestionOut& out);
  void choose(std::size_t index, bool by_rule, Mono ms, const QuestionIn& in, QuestionOut& out);
  void by_hand(std::uint32_t index, QuestionOut& out);
  void ask(std::string said, const QuestionIn& in, QuestionOut& out);
  void answered(const Asked& a, const QuestionIn& in, QuestionOut& out);
  void line_over(const QuestionIn& in, QuestionOut& out);
  void give_back(std::string text);
  void shut(Mono now);
  void note(QuestionNote::What what, QuestionOut& out, std::uint32_t n = 0, Mono ms = 0, bool ok = false) const;

  std::optional<GameQuestion> q_;
  std::optional<TakenPerson> who_;  // as of the last step
  bool live_ = false;               // a window waits, and may be answered here
  bool fresh_ = false;              // it has just come up
  bool opened_ = false;             // its box has been up
  std::optional<Box> box_;
  std::optional<Mono> shut_;
  bool put_away_ = false;  // by the player, for this window
  bool unasked_ = false;   // a list for which the talk key wasn't pressed: no box opens by itself
  bool done_ = false;      // chosen: the window is about to go
  bool told_ = false;      // the silence was spoken to
  Mono known_at_ = 0;      // when its answers were first there
  Mono again_at_ = 0;
  Mono quiet_since_ = 0;
  std::vector<proto::HistoryLine> history_;
  std::vector<QuestionSaid> talk_;
  std::optional<Match> match_;
  std::optional<Asked> asked_;
  std::optional<SpokenLine> line_;
  Mono line_asked_ = 0;
  std::optional<Choosing> choosing_;
  std::optional<ChoiceEnd> ended_;
  std::vector<proto::RequestId> cancel_;
  std::vector<proto::RequestId> matches_;  // sent and not ended yet, for their rows
  VoiceBook voices_{kQuestionSpeechIds};
  std::uint32_t boxes_ = 0;
  std::uint32_t views_ = 0;
  proto::RequestId next_ = 1;
};

}  // namespace en::core
