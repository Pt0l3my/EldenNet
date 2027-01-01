// The answer that the Tarnished gave in words, lit and chosen for them in the game's own list or question (O286): only
// in the eldennet.dll of a build with EN_ANSWERS. The core names it (Outputs::choose); line_taps.hpp makes of it one tap
// at a time, on what the newest snapshot shows of the window; and GraceUI gives the game each tap, in the game's own read
// of its keyboard and nowhere else, once the player has allowed EldenNet that on GraceUI's Installed mods page.
//
// And the game's own talk opened by one tap of its talk key (talk_open.hpp), when an entry of the person's list was
// pressed on a screen of ours (Outputs::open_talk): the same build, the same switch, the same road.
//
// - All of it on T6, and only while features.game_answers is on in a world: turned off, or out of it, no key is pressed.
// - The player's own hand is out of the way of the choice and of the talk key: our screen holds it, or GraceUI holds
//   the rest of it back for that moment (HeldBack).
// - A window counts only where the build's layout says which kind it is (Ui::talk_kind): a page of goods is of neither,
//   so there is never a tap on one.
// - The keys are those the game has in its default layout, until it can be read which ones the player has.
//
// The log has the window's number, the line's, counts and times.
#include <string_view>
#include <utility>

#include "dll.hpp"
#include "en/overlay/overlay.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/line_taps.hpp"
#include "en/shell/talk_open.hpp"

namespace eldennet {

using en::shell::HeldBack;
using en::shell::Line;
using en::shell::LineTaps;
using en::shell::TalkOpen;
using en::shell::Tap;
using en::shell::Tapped;

namespace {

struct Key {
  std::uint32_t action = 0;
  std::uint32_t key = 0;
};
Key key_of(Tap t) noexcept {
  switch (t) {
    case Tap::Up: return {GRACEUI_TAP_UP, VK_UP};
    case Tap::Down: return {GRACEUI_TAP_DOWN, VK_DOWN};
    case Tap::Choose: return {GRACEUI_TAP_CHOOSE, 'E'};
    case Tap::None: break;
  }
  return {};
}

// The game's talk key, E in its default layout: an action of its own in GraceUI, since the player allows it by its name.
// A GraceUI that has none refuses it, and the key stays the player's to press.
constexpr std::uint32_t kTalkTap = GRACEUI_TAP_TALK;

// What GraceUI answered last that was no "taken", and how a tap ended that wasn't read, for the log.
std::string_view word_of(std::uint32_t answer) noexcept {
  switch (answer) {
    case GRACEUI_TAP_TAKEN: return "none";
    case GRACEUI_TAP_NOT_ALLOWED: return "not_allowed";
    case GRACEUI_TAP_INPUT_HELD: return "input_held";
    case GRACEUI_TAP_PLAYER: return "player";
    case GRACEUI_TAP_UNDER_WAY: return "under_way";
    case GRACEUI_TAP_NOT_HELD_BACK: return "not_held_back";
    case GRACEUI_TAP_TOO_MANY: return "too_many";
    case GRACEUI_TAP_NOT_NOW: return "not_now";
    case kNoTaps: return "no_taps";
    default: return "other";
  }
}
Tapped tapped_of(std::uint32_t answer) noexcept {
  switch (answer) {
    case GRACEUI_TAP_TAKEN: return Tapped::Taken;
    case GRACEUI_TAP_PLAYER: return Tapped::Player;
    case GRACEUI_TAP_INPUT_HELD:  // GraceUI's menu, over the box: the box has it again after it
    case GRACEUI_TAP_UNDER_WAY:
    case GRACEUI_TAP_NOT_HELD_BACK:
    case GRACEUI_TAP_NOT_NOW: return Tapped::Later;
    default: return Tapped::Refused;
  }
}

// To the asking to hold the player back: "too many" there is one within the last half second, and the next will do.
Tapped held_of(std::uint32_t answer) noexcept {
  return answer == GRACEUI_TAP_TOO_MANY ? Tapped::Later : tapped_of(answer);
}

// Where our screen holds all that the player has in hand, "the player" can only be the camera that they turn under it, or
// have just begun to (GraceUI's D540): the key waits for its end.
Tapped under(const Holds& h, Tapped t) noexcept { return h.all && t == Tapped::Player ? Tapped::Later : t; }

struct Answers {
  en::shell::WindowLook window;
  LineTaps taps;
  HeldBack hand;
  std::optional<en::core::ChosenAnswer> wanted;  // since the last wake
  en::proto::ConvId box = 0;  // the chat box in which it was said, and whether that one is open still
  bool stands = false;
  std::uint32_t said = GRACEUI_TAP_TAKEN;
};
struct Opening {
  TalkOpen open;
  std::optional<en::core::OpenTalk> wanted;  // since the last wake
  // Where it was pressed, and whether that stands still: a chat box, by its number, or else the screen beside them.
  en::proto::ConvId box = 0;
  bool stands = false;
  std::uint64_t ticket = 0;  // the tap under way; 0: none
  std::uint64_t since = 0;
  Tapped next = Tapped::Nothing;  // for the next step
  std::uint32_t said = GRACEUI_TAP_TAKEN;
};
// T6's, and never destroyed.
Answers& answers() {
  static Answers* const a = new Answers;
  return *a;
}
Opening& opening() {
  static Opening* const o = new Opening;
  return *o;
}

Tapped ended_as(std::uint32_t end) noexcept {
  return end == GRACEUI_TAP_END_GIVEN    ? Tapped::Given
         : end == GRACEUI_TAP_END_UNREAD ? Tapped::Unread
                                         : Tapped::Player;
}

// In a world, with the gate open and the player's switch on.
bool may_tap(const Shell& s, const en::core::Core& core, const en::proto::WorldSnapshot* snapshot) noexcept {
  return s.host == nullptr && snapshot != nullptr && snapshot->life.screen == en::proto::Screen::InGame &&
         core.state().gate_open && core.behaviour().features.game_answers;
}

}  // namespace

void answer_want(const std::optional<en::core::ChosenAnswer>& answer, const en::proto::ChatBox& chat) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    Answers& a = answers();
    const bool open = chat.view == en::proto::BoxView::Open;
    if (answer) {
      a.wanted = answer;
      a.box = open ? chat.conv : 0;
    }
    a.stands = open && chat.conv == a.box;
  });
}

void answer_over(std::uint64_t ticket, std::uint32_t end) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const Tapped how = ended_as(end);
    if (how != Tapped::Given) {
      log(Line("own_answer").word("what", "tap").word("how", how == Tapped::Unread             ? "unread"
                                                             : end == GRACEUI_TAP_END_PLAYER ? "player"
                                                                                             : "stopped"));
    }
    answers().taps.over({ticket, how});
    Opening& o = opening();
    if (o.ticket == 0 || o.ticket != ticket) return;
    o.ticket = 0;
    o.next = how;
  });
}

std::optional<en::core::CoreInput::Chosen> answer_tick(Shell& s, const en::core::Core& core,
                                                       const en::proto::WorldSnapshot* snapshot,
                                                       std::uint64_t now) noexcept {
  std::optional<en::core::CoreInput::Chosen> out;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    Answers& a = answers();
    const auto wanted = std::exchange(a.wanted, std::nullopt);
    if (!may_tap(s, core, snapshot)) {
      if (a.taps.busy()) log(Line("own_answer").word("what", "stopped"));
      a.taps.stop();
      a.window.clear();
      return;
    }
    const std::optional<en::shell::WindowSeen>& seen = a.window.look(snapshot->ui, snapshot->mono_ms);
    a.hand.look(snapshot->mono_ms);
    if (wanted) {
      a.said = GRACEUI_TAP_TAKEN;
      const std::uint32_t lines = seen && seen->id == wanted->id ? seen->lines : 0;
      log(Line("own_answer").word("what", "begun").num("id", wanted->id).num("line", wanted->index).num("lines", lines)
              .num("lit", lines != 0 ? seen->lit : 0));
      a.taps.want(*wanted, lines, now);
    }
    const Holds holds = overlay_holds(s);
    const auto ask = [&](Tap t) {
      if (t == Tap::Choose) {
        const Tapped free = a.hand.now(holds.all, true, now, [&] {
          const std::uint32_t said = overlay_hold_back(s);
          if (said != GRACEUI_TAP_TAKEN) a.said = said;
          return held_of(said);
        });
        if (free != Tapped::Taken) return LineTaps::Asked{free, 0};
      }
      const Key k = key_of(t);
      const TapSaid said = overlay_tap(s, k.action, k.key);
      if (said.answer != GRACEUI_TAP_TAKEN) a.said = said.answer;
      return LineTaps::Asked{under(holds, tapped_of(said.answer)), said.ticket};
    };
    if (const auto end = a.taps.step(seen, {holds.keys, holds.turns}, a.stands, now, ask)) {
      log(Line("own_answer").word("what", "over").num("id", end->id).word("how", en::shell::to_string(end->how))
              .num("taps", end->taps).flag("chose", end->chose).word("said", en::shell::to_string(end->said))
              .num("ms", end->ms).word("why", word_of(a.said)));
      if (const auto told = en::shell::told(end->how)) out = en::core::CoreInput::Chosen{end->id, *told};
    }
  });
  return out;
}

void open_want(const std::optional<en::core::OpenTalk>& talk, const en::proto::UiModel& ui) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    Opening& o = opening();
    const bool open = ui.chat.view == en::proto::BoxView::Open;
    if (talk) {
      o.wanted = talk;
      o.box = open ? ui.chat.conv : 0;
    }
    const auto who = o.wanted ? std::optional(o.wanted->body) : o.open.who();
    o.stands = o.box != 0 ? open && ui.chat.conv == o.box : who && ui.person && ui.person->body == *who;
  });
}

std::optional<en::core::CoreInput::TalkOpened> open_tick(Shell& s, const en::core::Core& core,
                                                         const en::proto::WorldSnapshot* snapshot,
                                                         std::uint64_t now) noexcept {
  std::optional<en::core::CoreInput::TalkOpened> out;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    Opening& o = opening();
    const auto wanted = std::exchange(o.wanted, std::nullopt);
    if (!may_tap(s, core, snapshot)) {
      // The core gets its answer all the same: whoever asked waits for one.
      const auto who = wanted ? std::optional(wanted->body) : o.open.who();
      if (who) {
        log(Line("talk_key").word("what", "stopped"));
        out = en::core::CoreInput::TalkOpened{*who, en::core::TalkEnd::ByHand};
      }
      o.open.stop();
      o.ticket = 0;
      o.next = Tapped::Nothing;
      return;
    }
    if (wanted) {
      log(Line("talk_key").word("what", "begun").flag("offered", snapshot->ui.offer_talk.value_or(false)));
      o.open.want(wanted->body, now);
      o.since = now;
      o.ticket = 0;
      o.next = Tapped::Nothing;
      o.said = GRACEUI_TAP_TAKEN;
    }
    const auto who = o.open.who();
    if (!who) return;
    const Holds holds = overlay_holds(s);
    TalkOpen::In in{now, &snapshot->ui, snapshot->mono_ms, holds.keys, o.stands,
                    std::exchange(o.next, Tapped::Nothing)};
    TalkOpen::Out step = o.open.step(in);
    if (step.tap) {
      // The mouse changes nothing of what the game offers, so the look before the holding back does.
      Tapped how = answers().hand.now(holds.all, false, now, [&] {
        o.said = overlay_hold_back(s);
        return held_of(o.said);
      });
      if (how == Tapped::Taken) {
        const TapSaid said = overlay_tap(s, kTalkTap, 'E');
        if (said.answer != GRACEUI_TAP_TAKEN) o.said = said.answer;
        o.ticket = said.ticket;
        how = under(holds, tapped_of(said.answer));
      }
      if (how == Tapped::Later) {
        o.next = how;
      } else {
        in.tapped = how;
        step = o.open.step(in);
      }
    }
    if (step.end) {
      o.ticket = 0;
      log(Line("talk_key").word("what", "over").word("how", en::shell::to_string(*step.end)).num("ms", now - o.since)
              .word("why", word_of(o.said)));
      out = en::core::CoreInput::TalkOpened{*who, en::shell::told(*step.end)};
    }
  });
  return out;
}

}  // namespace eldennet
