#include "en/shell/goods_taps.hpp"

#include <algorithm>
#include <utility>

namespace en::shell {

bool GoodsTaps::want(const GoodWanted& wanted, std::uint32_t runes, std::uint64_t now) {
  if (!pick_.begin(wanted, runes, now)) return false;
  clear();
  since_ = now;
  ware_ = wanted.sells;
  sum_ = wanted.price;
  return true;
}

void GoodsTaps::stop() noexcept {
  pick_.stop();
  clear();
}

void GoodsTaps::clear() noexcept {
  ticket_ = 0;
  later_ = chose_ = false;
  news_.clear();
  ware_.reset();
  page_ms_.reset();
  seen_runes_.reset();
  list_.clear();
  before_.clear();
  begun_ms_ = 0;
  fresh_ = false;
  proof_ = {};
}

bool GoodsTaps::wants_list() const noexcept {
  return pick_.busy() && ware_ && page_ms_ && (chose_ ? proof_.busy() : begun_ms_ < *page_ms_);
}

void GoodsTaps::list(std::span<const Carried> all, std::uint64_t begun_ms) {
  if (!pick_.busy() || !ware_) return;
  list_.assign(all.begin(), all.end());
  begun_ms_ = begun_ms;
  fresh_ = true;
}

// The proof from its beginning, at each of a sale's two choices: whichever of them sells it, its time runs from there.
bool GoodsTaps::prove() {
  proof_ = {};
  return proof_.begin(before_, *ware_, sum_, runes_);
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
  if (ware_) {
    if (look.seen.kind == PageSeen::Kind::Own && !page_ms_) page_ms_ = std::max(look.seen.at, since_);
    // Runes that moved before the choice may be a sale by the player's own hand: a list from before it proves nothing.
    if (!chose_ && page_ms_ && look.runes && std::exchange(seen_runes_, look.runes) != look.runes) {
      page_ms_ = std::max(look.seen.at, since_);
    }
    in.sale = std::exchange(fresh_, false) ? proof_.list(list_, begun_ms_, look.runes, now) : proof_.tick(look.runes, now);
  }
  const auto over = [&](GoodsEnd how) {
    const End e{how, pick_.taps(), now - since_, chose_};
    stop();
    return e;
  };

  GoodsPick::Out out = pick_.step(in);
  if (out.tap != PageTap::None) {
    const bool sells = ware_ && out.tap == PageTap::Choose;
    if (sells && !chose_) {
      if (!page_ms_ || begun_ms_ < *page_ms_ || !look.runes) {  // the list is still from before the page
        later_ = true;
        return std::nullopt;
      }
      before_ = list_;
      runes_ = *look.runes;
      if (!prove()) return over(GoodsEnd::Changed);  // there aren't two of it any more
    }
    const LineTaps::Asked a = ask(out.tap);
    later_ = a.now == Tapped::Later;
    if (later_) return std::nullopt;
    if (a.now == Tapped::Taken) {
      ticket_ = a.ticket;
      chose_ = chose_ || out.tap == PageTap::Choose;
      if (sells && prove()) proof_.chosen(now);
    }
    in.tapped = a.now;
    out = pick_.step(in);
  }
  if (!out.end) return std::nullopt;
  return over(*out.end);
}

}  // namespace en::shell
