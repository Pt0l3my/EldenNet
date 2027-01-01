#include "en/shell/goods_taps.hpp"

#include <utility>

namespace en::shell {

bool GoodsTaps::want(const GoodWanted& wanted, std::uint32_t runes, std::uint64_t now) {
  if (!pick_.begin(wanted, runes, now)) return false;
  since_ = now;
  ticket_ = 0;
  later_ = chose_ = false;
  news_.clear();
  return true;
}

void GoodsTaps::stop() noexcept {
  pick_.stop();
  ticket_ = 0;
  later_ = chose_ = false;
  news_.clear();
}

std::optional<GoodsTaps::End> GoodsTaps::step(const Look& look, LineTaps::Hand hand, bool stands, std::uint64_t now,
                                              const Ask& ask) {
  if (!pick_.busy()) return std::nullopt;
  GoodsPick::In in{now, look.seen, look.runes, hand.ours, later_ ? Tapped::Later : Tapped::Nothing};
  later_ = false;
  for (const LineTaps::Over& o : std::exchange(news_, {})) {
    if (o.ticket == 0 || o.ticket != ticket_) continue;  // an earlier one's
    ticket_ = 0;
    in.tapped = o.how;
  }
  // Our screen has gone, or the mouse turned the camera: as a key of the player's. Before the choice that is the end; a
  // tap under way may still be read, which moves the light and no more.
  if (!stands || hand.turns) in.tapped = Tapped::Player;

  GoodsPick::Out out = pick_.step(in);
  if (out.tap != PageTap::None) {
    const LineTaps::Asked a = ask(out.tap);
    later_ = a.now == Tapped::Later;
    if (later_) return std::nullopt;
    if (a.now == Tapped::Taken) {
      ticket_ = a.ticket;
      chose_ = chose_ || out.tap == PageTap::Choose;
    }
    in.tapped = a.now;
    out = pick_.step(in);
  }
  if (!out.end) return std::nullopt;
  ticket_ = 0;
  return End{*out.end, pick_.taps(), now - since_, chose_};
}

}  // namespace en::shell
