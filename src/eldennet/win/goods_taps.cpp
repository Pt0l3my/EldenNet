// One good bought, or one piece of a thing of the player's own sold, by the keys that the game's own page has for it
// (O286's note of 2027-01-01): only in the eldennet.dll of a build with EN_ANSWERS. The player pressed "Buy" or "Sell"
// on our screen; the core made one order of it (Outputs::buy) once the way into the page was chosen; goods_deal.hpp
// makes of that one tap at a time, on what the newest snapshot shows of the page; and GraceUI gives the game each of
// them.
//
// - Behind a switch of its own, features.buy_here, off until the player sets it, and behind another of GraceUI's, which
//   counts the player's own press as well: without it every tap is refused, whatever EldenNet says.
// - All of it on T6, in a world and at peace: in danger, or out of it, nothing more is pressed. The order is answered
//   all the same, whatever becomes of it, for the core waits for that.
// - The player's hand is free but for the choice and the key back, for which GraceUI holds it back a moment (HeldBack).
//   Anything they press themselves ends it, as GraceUI tells.
// - The keys are those of the game's default layout, until it can be read which ones the player has. The two that
//   change the kind of things on a page nobody has seen for certain yet: until then a thing of another kind is left to
//   them.
//
// The log has how it ended, counts and times: never which good, nor for how much.
#include <string_view>
#include <utility>

#include "dll.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/goods_deal.hpp"
#include "taps.hpp"

namespace eldennet {

using en::shell::GoodsDeal;
using en::shell::HeldBack;
using en::shell::Line;
using en::shell::LineTaps;
using en::shell::PageTap;

namespace {

#ifdef GRACEUI_TAP_ON_GOODS
struct Key {
  std::uint32_t action = 0;
  std::uint32_t key = 0;  // 0: not known
};
constexpr std::uint32_t kPreviousKindKey = 0, kNextKindKey = 0;
Key key_of(PageTap t) noexcept {
  switch (t) {
    case PageTap::Up: return {GRACEUI_TAP_UP, VK_UP};
    case PageTap::Down: return {GRACEUI_TAP_DOWN, VK_DOWN};
    case PageTap::Left: return {GRACEUI_TAP_LEFT, VK_LEFT};
    case PageTap::Right: return {GRACEUI_TAP_RIGHT, VK_RIGHT};
    case PageTap::Choose: return {GRACEUI_TAP_CHOOSE, 'E'};
    case PageTap::Back: return {GRACEUI_TAP_BACK, 'Q'};
    case PageTap::PreviousKind: return {GRACEUI_TAP_PREVIOUS_KIND, kPreviousKindKey};
    case PageTap::NextKind: return {GRACEUI_TAP_NEXT_KIND, kNextKindKey};
    case PageTap::None: break;
  }
  return {};
}
#endif

// A GraceUI without them, or a header from before them, takes no tap at all.
TapSaid press(const Shell& s, PageTap t) noexcept {
#ifdef GRACEUI_TAP_ON_GOODS
  const Key k = key_of(t);
  return k.key != 0 ? overlay_tap(s, k.action, k.key, true) : TapSaid{};
#else
  (void)s, (void)t;
  return {};
#endif
}

struct Goods {
  GoodsDeal deal;
  HeldBack hand;
  std::optional<en::core::BuyGood> wanted;  // since the last wake
  std::uint64_t ticket = 0;  // of the last tap taken
  std::uint64_t list_ms = 0;  // the player's list that it last had, by when its reading began
  std::uint32_t said = GRACEUI_TAP_TAKEN;
};
// T6's, and never destroyed.
Goods& goods() {
  static Goods* const g = new Goods;
  return *g;
}

// In a world, with the gate open, the player's two switches on and nothing that fights them.
bool may_tap(const Shell& s, const en::core::Core& core, const en::proto::WorldSnapshot* snapshot) noexcept {
  const auto& f = core.behaviour().features;
  return s.host == nullptr && snapshot != nullptr && snapshot->life.screen == en::proto::Screen::InGame &&
         core.state().gate_open && f.game_answers && f.buy_here && !core.conversation().danger();
}

GoodsDeal::Look look_at(const en::proto::WorldSnapshot* snapshot) noexcept {
  GoodsDeal::Look out;
  if (snapshot == nullptr) return out;
  out.ui = &snapshot->ui;
  out.at = snapshot->mono_ms;
#ifdef GRACEUI_TAP_ON_GOODS
  out.kinds = kPreviousKindKey != 0 && kNextKindKey != 0;
#endif
  if (snapshot->player) out.runes = snapshot->player->runes_held;
  if (!snapshot->ui.shop_page) return out;
  if (const auto entry = snapshot->ui.talk_entry) {
    if (rows_sell(*entry)) {
      out.side = GoodsDeal::Side::Sell;
    } else if (rows_shop(*entry)) {
      out.side = GoodsDeal::Side::Buy;
    }
  }
  return out;
}

}  // namespace

void goods_want(const std::optional<en::core::BuyGood>& good) noexcept {
  if (good) goods().wanted = good;
}

bool goods_over(std::uint64_t ticket, std::uint32_t end) noexcept {
  Goods& g = goods();
  if (ticket == 0 || ticket != g.ticket) return false;
  const en::shell::Tapped how = ended_as(end);
  if (how != en::shell::Tapped::Given) {
    log(Line("own_goods").word("what", "tap").word("how", how == en::shell::Tapped::Unread ? "unread"
                                                          : end == GRACEUI_TAP_END_PLAYER  ? "player"
                                                                                           : "stopped"));
  }
  g.ticket = 0;
  g.deal.over({ticket, how});
  return true;
}

std::optional<en::core::CoreInput::BuyOver> goods_tick(Shell& s, const en::core::Core& core,
                                                       const en::proto::WorldSnapshot* snapshot,
                                                       std::uint64_t now) noexcept {
  std::optional<en::core::CoreInput::BuyOver> out;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    Goods& g = goods();
    if (const auto wanted = std::exchange(g.wanted, std::nullopt)) {
      if (!g.deal.busy()) {
        g.said = GRACEUI_TAP_TAKEN;
        g.ticket = 0;
      }
      const auto what = ware_of(*wanted);
      log(Line("own_goods").word("what", "begun").flag("sells", wanted->selling).flag("known", what.has_value())
              .flag("trusted", g.deal.trusted(wanted->selling)));
      g.deal.want(*wanted, what, now);
    }
    if (!g.deal.busy()) return;
    const bool stands = may_tap(s, core, snapshot);
    GoodsDeal::Look look = look_at(snapshot);  // once it is chosen, the runes tell how it ended, come what may
    look.leading = answer_busy();
    if (look.at != 0) g.hand.look(look.at);
    if (g.deal.keeps_list()) {
      own_keep(true, g.deal.wants_list());
      if (const OwnListRead* const own = own_read(); own != nullptr && own->begun_ms != g.list_ms) {
        g.list_ms = own->begun_ms;
        g.deal.list(own->things, own->begun_ms);
      }
    }
    const auto ask = [&](PageTap t) {
      if (t == PageTap::Choose || t == PageTap::Back) {
        // Nothing of ours holds anything here: the game's page is up, and our screen has gone.
        const en::shell::Tapped free = g.hand.now(false, t == PageTap::Choose, now, [&] {
          const std::uint32_t said = overlay_hold_back(s);
          if (said != GRACEUI_TAP_TAKEN) g.said = said;
          return held_of(said);
        });
        if (free != en::shell::Tapped::Taken) return LineTaps::Asked{free, 0};
      }
      const TapSaid said = press(s, t);
      if (said.answer != GRACEUI_TAP_TAKEN) g.said = said.answer;
      if (said.answer == GRACEUI_TAP_TAKEN) g.ticket = said.ticket;
      return LineTaps::Asked{tapped_of(said.answer), said.ticket};
    };
    const auto end = g.deal.step(look, {true, false}, stands, now, ask);
    if (!end) return;
    if (!g.deal.keeps_list()) own_keep(false, false);
    log(Line("own_goods").word("what", "over").flag("sells", end->good.selling)
            .word("how", en::shell::to_string(end->how)).num("taps", end->taps).num("cells", end->cells)
            .flag("chose", end->chose).num("ms", end->ms).word("why", word_of(g.said)));
    out = en::core::CoreInput::BuyOver{end->good.ware, en::shell::told(end->how), end->good.selling};
  });
  return out;
}

}  // namespace eldennet
