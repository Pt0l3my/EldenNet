// The answer that the Tarnished gave in words, lit and chosen for them in the game's own list or question (O286): only
// in the eldennet.dll of a build with EN_ANSWERS. The core names it (Outputs::choose); line_taps.hpp makes of it one tap
// at a time, on what the newest snapshot shows of the window; and GraceUI gives the game each tap, in the game's own read
// of its keyboard and nowhere else, once the player has allowed EldenNet that on GraceUI's Installed mods page.
//
// - All of it on T6, and only while features.game_answers is on in a world: turned off, or out of it, no key is pressed.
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

namespace eldennet {

using en::shell::Line;
using en::shell::LineTaps;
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

struct Answers {
  en::shell::WindowLook window;
  LineTaps taps;
  std::optional<en::core::ChosenAnswer> wanted;  // since the last wake
  en::proto::ConvId box = 0;  // the chat box in which it was said, and whether that one is open still
  bool stands = false;
  std::uint32_t said = GRACEUI_TAP_TAKEN;
};
// T6's, and never destroyed.
Answers& answers() {
  static Answers* const a = new Answers;
  return *a;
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
    const Tapped how = end == GRACEUI_TAP_END_GIVEN    ? Tapped::Given
                       : end == GRACEUI_TAP_END_UNREAD ? Tapped::Unread
                                                       : Tapped::Player;
    if (how != Tapped::Given) {
      log(Line("own_answer").word("what", "tap").word("how", how == Tapped::Unread             ? "unread"
                                                             : end == GRACEUI_TAP_END_PLAYER ? "player"
                                                                                             : "stopped"));
    }
    answers().taps.over({ticket, how});
  });
}

std::optional<en::core::CoreInput::Chosen> answer_tick(Shell& s, const en::core::Core& core,
                                                       const en::proto::WorldSnapshot* snapshot,
                                                       std::uint64_t now) noexcept {
  std::optional<en::core::CoreInput::Chosen> out;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    Answers& a = answers();
    const auto wanted = std::exchange(a.wanted, std::nullopt);
    const bool on = s.host == nullptr && snapshot != nullptr && snapshot->life.screen == en::proto::Screen::InGame &&
                    core.state().gate_open && core.behaviour().features.game_answers;
    if (!on) {
      if (a.taps.busy()) log(Line("own_answer").word("what", "stopped"));
      a.taps.stop();
      a.window.clear();
      return;
    }
    const std::optional<en::shell::WindowSeen>& seen = a.window.look(snapshot->ui, snapshot->mono_ms);
    if (wanted) {
      a.said = GRACEUI_TAP_TAKEN;
      const std::uint32_t lines = seen && seen->id == wanted->id ? seen->lines : 0;
      log(Line("own_answer").word("what", "begun").num("id", wanted->id).num("line", wanted->index).num("lines", lines)
              .num("lit", lines != 0 ? seen->lit : 0));
      a.taps.want(*wanted, lines, now);
    }
    const auto ask = [&](Tap t) {
      const Key k = key_of(t);
      const TapSaid said = overlay_tap(s, k.action, k.key);
      if (said.answer != GRACEUI_TAP_TAKEN) a.said = said.answer;
      return LineTaps::Asked{tapped_of(said.answer), said.ticket};
    };
    if (const auto end = a.taps.step(seen, overlay_holds_all(s), a.stands, now, ask)) {
      log(Line("own_answer").word("what", "over").num("id", end->id).word("how", en::shell::to_string(end->how))
              .num("taps", end->taps).num("ms", end->ms).word("why", word_of(a.said)));
      if (const auto told = en::shell::told(end->how)) out = en::core::CoreInput::Chosen{end->id, *told};
    }
  });
  return out;
}

}  // namespace eldennet
