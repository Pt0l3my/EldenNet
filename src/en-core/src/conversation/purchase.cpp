#include "en/core/purchase.hpp"

#include <algorithm>
#include <utility>

namespace en::core {

std::string_view to_string(BuyEnd e) noexcept {
  switch (e) {
    case BuyEnd::Bought: return "bought";
    case BuyEnd::Shown: return "shown";
    case BuyEnd::Gone: return "gone";
    case BuyEnd::Slow: return "slow";
    case BuyEnd::Unsure: return "unsure";
    case BuyEnd::Differs: return "differs";
    case BuyEnd::Player: return "player";
    case BuyEnd::Refused: return "refused";
    case BuyEnd::Asks: return "asks";
    case BuyEnd::Nothing: return "nothing";
    case BuyEnd::Untold: return "untold";
    case BuyEnd::Wrong: return "wrong";
  }
  return "";
}

std::string_view to_string(BuyNote::What what) noexcept {
  switch (what) {
    case BuyNote::What::Short: return "short";
    case BuyNote::What::Left: return "left";
    case BuyNote::What::ByHand: return "by_hand";
    case BuyNote::What::Asked: return "asked";
    case BuyNote::What::Over: return "over";
  }
  return "";
}

namespace {

// What the player reads. Each says whether something was bought, and what is left to them.
std::string words_for(BuyEnd end, std::uint32_t price) {
  switch (end) {
    case BuyEnd::Bought: return "Bought, for " + std::to_string(price) + " runes.";
    case BuyEnd::Shown:
      return "Found in the shop, nothing bought yet: EldenNet tries its way there once after each start. Press Buy again "
             "to buy it.";
    case BuyEnd::Gone: return "The shop closed before anything was bought.";
    case BuyEnd::Slow:
      return "Nothing was bought: their talk took too long. Buy it in the shop yourself, or press Buy again after it.";
    case BuyEnd::Unsure:
      return "Nothing was bought: EldenNet couldn't be sure of the right thing in the shop. You can buy it there "
             "yourself.";
    case BuyEnd::Differs:
      return "Nothing was bought: the shop isn't as EldenNet read it. Until you start the game again, Buy only opens the "
             "shop.";
    case BuyEnd::Player: return "You took over, so EldenNet presses nothing more. The rest is yours.";
    case BuyEnd::Refused:
      return "Nothing was bought: GraceUI doesn't let EldenNet buy for you. Allow it in GraceUI: Installed mods.";
    case BuyEnd::Asks: return "The game asks you something about it: the answer is yours.";
    case BuyEnd::Nothing: return "It was chosen, but your runes are still the same: nothing was bought.";
    case BuyEnd::Untold: return "EldenNet can't tell whether it was bought. Look among your things before you try again.";
    case BuyEnd::Wrong:
      return "Your runes fell by something else than its price: look among your things. Until you start the game again, "
             "Buy only opens the shop.";
  }
  return {};
}

// Likewise of a sale.
std::string words_sold(BuyEnd end, std::uint32_t price) {
  switch (end) {
    case BuyEnd::Bought: return "Sold, for " + std::to_string(price) + " runes.";
    case BuyEnd::Shown:
      return "Found in the shop, nothing sold yet: EldenNet tries its way there once after each start. Press the "
             "button "
             "again to sell it.";
    case BuyEnd::Gone: return "The shop closed before anything was sold.";
    case BuyEnd::Slow:
      return "Nothing was sold: their talk took too long. Sell it in the shop yourself, or press the button again after "
             "it.";
    case BuyEnd::Unsure:
      return "Nothing was sold: EldenNet couldn't be sure of the right thing in the shop. You can sell it there "
             "yourself.";
    case BuyEnd::Differs:
      return "Nothing was sold: the shop isn't as EldenNet read it. Until you start the game again, you sell there "
             "yourself.";
    case BuyEnd::Refused:
      return "Nothing was sold: GraceUI doesn't let EldenNet sell for you. Allow it in GraceUI: Installed mods.";
    case BuyEnd::Nothing: return "It was chosen, but you have as many of it as before: nothing was sold.";
    case BuyEnd::Untold: return "EldenNet can't tell whether it was sold. Look among your things before you try again.";
    case BuyEnd::Wrong:
      return "What is gone isn't one piece of this for its price: look among your things. Until the next start you "
             "sell "
             "in the shop yourself.";
    case BuyEnd::Player:
    case BuyEnd::Asks: return words_for(end, price);
  }
  return {};
}

}  // namespace

void Purchase::note(BuyNote::What what, Mono since, Mono now, std::optional<BuyEnd> end) {
  notes_.push_back(BuyNote{what, static_cast<std::uint64_t>(std::max<Mono>(now - since, 0)), end, selling_});
}

bool Purchase::want(proto::ChrHandle body, std::uint32_t ware, std::uint32_t runes, Mono now) {
  if (at_) return false;
  if (shut_) return true;
  const auto it = std::ranges::find(wares_, ware, &WareNow::ware);
  if (selling_ && (it == wares_.end() || it->price == 0)) {
    note(BuyNote::What::ByHand, now, now);
    notice_ =
        "EldenNet sells only tools and materials that you have two or more of. This one is yours to sell, in the "
        "shop.";
    return true;
  }
  if (it == wares_.end()) {
    note(BuyNote::What::Left, now, now);
    notice_ = "It isn't for sale any more.";
    return false;
  }
  if (it->price == 0) {
    note(BuyNote::What::ByHand, now, now);
    notice_ = "This one isn't paid for in runes: buy it in the shop yourself.";
    return true;
  }
  if (!selling_ && it->price > runes) {
    note(BuyNote::What::Short, now, now);
    const std::uint32_t lacks = it->price - runes;
    notice_ = "You need " + std::to_string(lacks) + (lacks == 1 ? " more rune for it." : " more runes for it.");
    return false;
  }
  at_ = At{BuyGood{body, ware, it->price, selling_}, now};
  return true;
}

void Purchase::led(bool chosen) noexcept {
  if (!at_ || at_->in) return;
  if (chosen) at_->in = true;
  else at_.reset();  // the way in says why itself
}

void Purchase::ended(BuyEnd end, Mono now) {
  note(BuyNote::What::Over, at_->since, now, end);
  notice_ = selling_ ? words_sold(end, at_->good.price) : words_for(end, at_->good.price);
  if (end == BuyEnd::Wrong || end == BuyEnd::Differs) shut_ = true;
  at_.reset();
}

void Purchase::over(std::uint32_t ware, BuyEnd end, Mono now) {
  if (at_ && at_->asked && at_->good.ware == ware) ended(end, now);
}

Purchase::Out Purchase::step(Mono now) {
  Out out;
  if (at_ && at_->in && !at_->asked) {
    at_->asked = now;
    out.buy = at_->good;
    note(BuyNote::What::Asked, at_->since, now);
  } else if (at_ && (at_->asked ? now - *at_->asked >= kAnswerMs : now - at_->since >= kMostMs)) {
    // Asked, and no answer: nobody can say what came of it. Not asked yet, and nothing was pressed in the shop.
    ended(at_->asked ? BuyEnd::Untold : BuyEnd::Slow, now);
  }
  out.notice = std::exchange(notice_, std::nullopt);
  out.notes = std::exchange(notes_, {});
  return out;
}

}  // namespace en::core
