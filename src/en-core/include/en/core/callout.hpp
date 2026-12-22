#pragma once
// The call-out (NPC §9.7, §5.2 rule 6, §7.4; DESIGN §9.6; S15.1.a): the talk key on a common character some way off opens
// a one-line box, and the line gets one spoken line back. Stepped by the core before the bark scheduler (barks.hpp),
// which displays the reply. Pure.
//
// - **Its target**: a card with `replies` and a voice, by lock-on, else in the 25° cone within 20 m, that the gate
//   (callout_gate) lets speak, or would but for a fight. The hint names it once it has led for 500 ms, while there is
//   nobody to talk with (rules 0 to 5) and the moment is safe (callout_context); the key in danger gets the chat box's
//   words for it.
// - **Its box** (ChatBox::callout): 80 characters, its own input epoch. Danger, the target gone or 24 m off, or the
//   world out of play closes it and keeps the draft for 60 s; so does every close of the overlay's. While it is open its
//   events are its own, never the conversation's.
// - **The line** closes the box as it goes (as built: the player is on their feet in the open, and the world does not
//   wait). The gates are asked again; one call goes on the `bark_live` slot, the pools' frame and the card's block first,
//   then the moment. The answer is held to a pool line's rules, at most 12 words. Silence, a failure, a refused answer or
//   none within 3.5 s (impl; the client's own bound is 3 s) is one of the card's written lines instead; so is a call that
//   could not be made.
// - **Nothing is kept**: `CalloutSent` and the reply's `CalloutReplied` are for the session alone, and nothing changes in
//   the game. The player may call again.
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/augur/events.hpp"
#include "en/core/bark_pool.hpp"
#include "en/core/bark_world.hpp"
#include "en/core/conversation.hpp"
#include "en/core/live_lines.hpp"
#include "en/core/toasts.hpp"
#include "en/proto/llm.hpp"
#include "en/proto/ui.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

inline constexpr std::string_view kAddressed = "addressed";  // its row in triggers.toml and its seeds' key in a card
inline constexpr std::string_view kCalloutFolder = "prompts/callout";
// Its calls' ids: within the own lines' range, above every id of theirs and of the live lines'.
inline constexpr proto::RequestId kCalloutRequests = kLiveLineRequests + (proto::RequestId{1} << 47);
// Its boxes' numbers: above every conversation's of a session.
inline constexpr proto::ConvId kCalloutBoxes = proto::ConvId{1} << 31;

struct CalloutTimes {
  static constexpr float kReachM = 20.0f;
  static constexpr float kConeDeg = 25.0f;
  static constexpr float kLeaveM = 24.0f;   // an open box's target may step this far off
  static constexpr Mono kHintLeadMs = 500;  // a new target leads this long before the hint names it
  static constexpr Mono kDraftMs = 60000;
  static constexpr Mono kShutMs = 5000;  // how long the overlay's close of a box shut by the core is waited for
  static constexpr Mono kCallMs = 3500;
  static constexpr Mono kQuietMs = 3000;  // no NPC starts a line so soon after its answer, as after a conversation
  static constexpr int kMaxTokens = 32;
  static constexpr double kTemperature = 0.9;
  static constexpr std::uint8_t kWordsMax = 12;
  static constexpr std::uint32_t kNamedEvery = 3;  // one call in three may say "Tarnished" (the first, the fourth ...)
  static constexpr std::size_t kToldKept = 8;      // answers no other soldier repeats (six sets of Q9's were alike)
};

// A call-out's reply for the scheduler to show: the model's line, or no text, for one of the card's written ones.
struct CalledLine {
  proto::ChrHandle speaker;
  std::string text;
  proto::RequestId request = 0;  // the call it came from or stands in for; 0: none was made
  augur::EventId event;          // the call-out's
  Mono event_mono = 0;
};

struct CalloutIn {
  const proto::WorldSnapshot* snapshot = nullptr;
  const Surroundings* around = nullptr;
  const BarkWorld* world = nullptr;
  const BarkContext* ctx = nullptr;
  const LiveIn* live = nullptr;        // what a card's own live line has: the call's means, the lint, the model's event
  const LiveLines* said = nullptr;     // the speakers' own last lines
  const proto::UiEvent* ui = nullptr;  // an event of its box's (Callout::takes)
  bool nobody = false;                 // ConversationOutput::nobody, ::call
  bool call = false;
  std::function<augur::EventId()> next_id;  // Augur's, for the call-out's event
};

struct CalloutOut {
  struct Notice {  // a toast, under the core's policy (toasts.hpp)
    ToastClass cls = ToastClass::Danger;
    proto::ToastLevel level = proto::ToastLevel::Info;
    std::string text;
  };
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  std::vector<CallNote> calls;
  std::optional<augur::Event> sent;  // CalloutSent
  std::optional<CalledLine> line;
  std::optional<Notice> notice;
  bool opened = false;  // a box opened: an input epoch
};

class Callout {
 public:
  [[nodiscard]] CalloutOut step(const CalloutIn& in);
  // Loading, the title, a content load: the box, its draft, the call and the target go (its cancel with the next step).
  void clear();

  // Whether a surface event is this box's and not the conversation's.
  [[nodiscard]] bool takes(const proto::UiEvent& e, Mono now) const;
  // Someone to call out to stands at hand (ConversationWorld::callout), whatever the danger.
  [[nodiscard]] bool target() const noexcept { return target_.has_value(); }
  // Its box is open, or its reply awaited: every line of an NPC's own waits (as for a conversation).
  [[nodiscard]] bool busy() const noexcept { return box_.has_value() || call_.has_value(); }
  [[nodiscard]] std::optional<Mono> quiet_until() const noexcept { return quiet_until_; }
  // The model's box and hint, where the conversation shows neither.
  void show(proto::UiModel& ui) const;

 private:
  struct Box {
    proto::ConvId id = 0;
    proto::ChrHandle speaker;
    std::string name;
    std::string draft;
  };
  struct Draft {
    proto::ChrHandle speaker;
    std::string text;
    Mono until = 0;
  };
  struct Call {
    proto::RequestId request = 0;
    proto::ChrHandle speaker;
    PoolKey key;
    std::vector<std::string> ring;
    std::string heard;  // the shout itself
    augur::EventId event;
    Mono event_mono = 0;
    Mono sent_at = 0;
    std::uint64_t epoch = 0;
  };
  [[nodiscard]] std::optional<proto::ChrHandle> choose(const CalloutIn& in) const;
  void observe(const CalloutIn& in);
  void on_ui(const proto::UiEvent& e, const CalloutIn& in, CalloutOut& out);
  void open(const CalloutIn& in, CalloutOut& out);
  void shut(Mono now);
  void keep(proto::ChrHandle speaker, std::string text, Mono now);
  void send(std::string line, const CalloutIn& in, CalloutOut& out);
  void follow(const CalloutIn& in, CalloutOut& out);

  std::optional<proto::ChrHandle> best_;
  Mono best_since_ = 0;
  std::optional<proto::ChrHandle> target_;  // the hint's: the best once it has led
  std::string target_name_;
  bool hint_ = false;
  std::optional<Box> box_;
  std::optional<std::pair<proto::ChrHandle, Mono>> shut_;  // a box this side closed: whose, and since when
  std::optional<Draft> draft_;
  std::optional<Call> call_;
  std::optional<Mono> quiet_until_;
  std::vector<std::string> told_;  // the last kToldKept answers shown, whoever gave them: no two soldiers say the same
  std::vector<proto::RequestId> cancel_;
  std::uint32_t boxes_ = 0;
  proto::RequestId calls_ = 0;
};

// The call's messages: the pools' frame with the card's block, then prompts/callout/'s task; `named` lets the reply say
// "Tarnished". Pure.
[[nodiscard]] proto::Expected<std::vector<proto::Message>, std::string> callout_messages(
    std::span<const ContentFile> files, const Card& card, std::uint8_t variant, std::string_view line, bool hostile,
    const LiveMoment& moment, bool named);

}  // namespace en::core
