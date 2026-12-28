// The game's own talk in the person's own words: what is done of all that taken_talk.hpp decides (O267; proposal 0018).
// It looks at the game's talk (talk_watch.hpp), says what the reader is to find out (TalkWant), asks the model for each
// passage, reads its answers, shows and speaks them, and names the game's lines that are to be hidden. It reads nothing
// of the game by itself and writes nothing to it.
//
// - **A version counts only where all of the passage is in it** (game_lines.hpp): one that fails, is refused by the
//   lint or leaves something out is none, and the game's own line is seen and heard as it was made.
// - **A choice** is known by what comes after it: the game's line is the first behind one of the answers.
// - **A voice is made ahead,** for a server at home takes one to two seconds for a sentence (WHY§1884): for the next
//   passage alone, never for each of several answers.
// - **The first way to run it is dry** (`TakenWay::Dry`): the versions are made and read, nothing is shown, said or
//   hidden, and notes in numbers alone say what would have come of it.
//
// The game's words are in memory alone, and gone with the talk; no note holds one. Pure.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/behaviour.hpp"
#include "en/core/callout.hpp"
#include "en/core/conversation.hpp"
#include "en/core/own_lines.hpp"
#include "en/core/taken_pace.hpp"
#include "en/core/taken_talk.hpp"
#include "en/core/taken_task.hpp"
#include "en/core/talk_watch.hpp"
#include "en/core/voiced.hpp"

namespace en::core {

// Their own ranges, within the own lines' and apart from them.
inline constexpr proto::RequestId kTakenRequests = kCalloutRequests + (proto::RequestId{1} << 46);
inline constexpr std::uint32_t kTakenViewIds = 0x6000'0000u;
inline constexpr proto::SpeechId kTakenSpeechIds = proto::SpeechId{1} << 41;

// What the reader is to find out: where the talk with this person goes from its beginning, with the flags as they stand
// and these answers given. Asked for as long as it stands; read again when a flag has changed.
struct TalkWant {
  proto::ChrHandle body;
  std::uint32_t talk = 0;             // counts the talks: an answer for one before is of no use
  std::vector<std::int64_t> chosen;

  friend bool operator==(const TalkWant&, const TalkWant&) = default;
};
struct TalkKnown {
  proto::ChrHandle body;
  std::uint32_t talk = 0;
  TalkAhead ahead;  // its `choices` as many as were asked with
};

struct TakenPerson {
  std::size_t persona = 0;
  const Persona* who = nullptr;
  std::size_t stage = 0;
  std::string name;          // as shown
  std::uint16_t words = 0;   // of a usual reply, at most
  std::string voice;         // the id of their voice; empty: none, or not to be heard
};

struct TakenIn {
  Mono now = 0;
  std::uint64_t epoch = 0;                          // the input's: a call is cancelled with it
  const proto::WorldSnapshot* snapshot = nullptr;
  const proto::LlmEvent* llm = nullptr;             // an event of an own request
  const proto::UiEvent* ui = nullptr;               // an own page's PageShown
  TakenWay way = TakenWay::Off;
  bool allowed = false;                             // the gate is open, a call may go, and there is no danger
  bool page_free = true;                            // nobody else's page is up
  const SpeechParts* parts = nullptr;
  Safety safety = Safety::Faithful;
  const LightList* light = nullptr;
  const proto::SpeechNow* voice = nullptr;
  // What the one who hides the game's lines tells. Without it, or without a silent sound, TakenWay::Over does nothing:
  // every line is seen and heard as it was made, and nothing is asked for.
  const HushNow* hush = nullptr;
  std::span<const std::uint32_t> told;              // the game's lines told in this journey
  std::function<std::optional<TakenPerson>(proto::ChrHandle)> person;  // none: EldenNet doesn't speak for them
  std::function<std::optional<RenderedPrompt>(std::size_t persona, proto::ChrHandle, const TakenTask&)> prompt;
};

// For the log, in numbers alone.
struct TakenNote {
  enum class What : std::uint8_t {
    Known,     // the reader told something new: `lines` ahead, `more` answers behind them; `ok`: of this talk
    Asked,     // a passage of `lines`
    Answered,  // `ok`, and `ms` from the asking; `more`: the version's words
    Met,       // the game came to a passage of `lines`: `ok`, a version was ready, for `ms`
    Chosen,    // the Tarnished made a choice, `ok`: known which
    Begun,     // a talk
    Ended,
    Undrawn,   // a page of ours never came on the screen
  };
  What what = What::Known;
  std::uint32_t lines = 0, more = 0;
  std::uint64_t ms = 0;
  bool ok = false;

  friend bool operator==(const TakenNote&, const TakenNote&) = default;
};
[[nodiscard]] std::string_view to_string(TakenNote::What what) noexcept;

struct TakenSaid {  // to the Tarnished, in the person's own words
  std::size_t persona = 0;
  proto::ChrHandle speaker;
  std::string text;
  Mono at = 0;
};

struct TakenOut {
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  std::vector<CallNote> calls;
  std::optional<proto::PageView> page;
  std::vector<proto::SpeechOrder> voice;
  std::optional<TalkWant> want;
  std::vector<Hush> hide;  // the game's lines to be hidden, and silent for so long, the whole list; for kTakenLeaseMs
  std::vector<std::uint32_t> told;
  std::vector<TakenSaid> said;
  std::vector<TakenNote> notes;
};

class TakenLines {
 public:
  [[nodiscard]] TakenOut step(const TakenIn& in);
  void known(TalkKnown k);
  // Loading, the title, a content load: everything goes, and what was asked for is cancelled at the next step.
  void clear();

  // A talk runs whose lines are hidden, so the game shows no subtitle: whoever goes by that sign is told so by this.
  [[nodiscard]] bool covers() const noexcept { return covers_; }

 private:
  struct Asked {
    std::uint32_t ref = 0;
    proto::RequestId request = 0;
    TakenPerson who;
    Passage matter;
    bool again = false;
    std::string raw;
    std::shared_ptr<const LightKeys> light;
    Mono at = 0;
  };
  struct Saying {
    std::uint32_t ref = 0;
    TakenPerson who;
    proto::ChrHandle body;
    std::vector<Page> pages;
    std::size_t at = 0;
    std::uint32_t view = 0;
    std::optional<Mono> up, shown;  // the page: given to the surface, and seen there
    bool ends = false;              // with the page that is up
    std::unique_ptr<Voiced> voiced;
    std::string said;
    Mono until = 0;  // dry: when it would have been said

    [[nodiscard]] Voiced::Share share() const { return share(at); }
    [[nodiscard]] Voiced::Share share(std::size_t page) const;
    [[nodiscard]] Mono left(Mono now) const;  // until it is said to its end, as far as is known
  };

  void look(const TakenIn& in, TalkSeen& seen, TakenOut& out);
  void choices(std::uint32_t line, TakenOut& out);
  void hear(const TakenIn& in, TakenOut& out);
  [[nodiscard]] std::string version(const Asked& a, const TakenIn& in, TakenOut& out) const;
  void act(const TakenAct& a, const TakenIn& in, TakenOut& out);
  void ask(const TakenAsk& a, const TakenIn& in, TakenOut& out);
  [[nodiscard]] Saying make(std::uint32_t ref, std::string_view text, const TakenIn& in);
  void make_ahead(const TakenIn& in);
  void say(const TakenSay& a, const TakenIn& in, TakenOut& out);
  void speak(const TakenIn& in, TakenOut& out);
  void over(const TakenIn& in, TakenOut& out);
  void hide(const TakenIn& in, TakenOut& out);

  TalkWatch watch_;
  TalkWatch::Now now_;
  TakenTalk talk_;
  TakenPace pace_;
  std::vector<std::uint32_t> held_;  // as told at the last look
  std::optional<TalkKnown> known_;
  bool fresh_ = false;  // it came since the last step, and says something new
  std::vector<std::int64_t> chosen_;
  std::uint32_t line_ = 0;
  bool at_end_ = false;  // the game said the last line before a choice
  bool lost_ = false;    // a choice was made, and which isn't known: nothing more is ahead in this talk
  std::vector<Asked> asked_;
  std::optional<Saying> saying_;
  std::optional<Saying> next_up_;  // with a voice: the next to be said, whose sound is made before the game comes to it
  std::vector<proto::RequestId> cancel_;
  VoiceBook voices_{kTakenSpeechIds};
  proto::RequestId next_ = 0;
  std::uint32_t next_view_ = 0;
  bool covers_ = false;
};

}  // namespace en::core
