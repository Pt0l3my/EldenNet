#include "en/ledger/turn_post.hpp"

#include <utility>

namespace en::ledger {

std::int32_t TurnPost::open(const TurnAsk& ask) noexcept {
  if (stopped_) return static_cast<std::int32_t>(No::Stopped);
  if (open_) return static_cast<std::int32_t>(No::Full);
  orders_.open = ask;
  orders_.id = ++last_;
  open_ = true;
  return last_;
}

void TurnPost::aim(float to) noexcept {
  if (open_) orders_.aim = to;
}

void TurnPost::back(bool now) noexcept {
  if (!open_) return;
  orders_.back = true;
  orders_.back_now = orders_.back_now || now;
}

void TurnPost::stop() noexcept { orders_.stop = stopped_ = true; }

std::int32_t TurnPost::refused(std::int32_t id) const noexcept {
  return id == last_ && id == outcome_.id ? outcome_.refused : 0;
}

TurnTold TurnPost::told(std::int32_t id) const noexcept {
  return id == last_ && id == outcome_.id ? outcome_.told : TurnTold{};
}

TurnPost::Orders TurnPost::take() noexcept { return std::exchange(orders_, Orders{}); }

void TurnPost::give(const Outcome& outcome) noexcept {
  outcome_ = outcome;
  if (outcome.id == last_) open_ = outcome.open;  // not of one asked for since
}

TurnPost::Outcome TurnWork::step(const TurnPost::Orders& orders, std::uint64_t now_us) noexcept {
  if (orders.heard_us != 0) turner_.heard(orders.heard_us);
  if (orders.stop) turner_.stop(now_us);
  if (orders.open) {
    id_ = orders.id;
    in_turner_ = turner_.open(*orders.open, now_us);
    refused_ = in_turner_ < 0 ? in_turner_ : 0;
  }
  if (orders.aim) turner_.aim(*orders.aim);
  if (orders.back) turner_.back(orders.back_now, now_us);
  turner_.tick(now_us);
  return {id_, turner_.open_now(), refused_, in_turner_ >= 0 ? turner_.told(in_turner_) : TurnTold{}};
}

}  // namespace en::ledger
