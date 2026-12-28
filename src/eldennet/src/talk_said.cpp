#include "en/shell/talk_said.hpp"

#include <algorithm>

namespace en::shell {

void TalkSaid::want(const std::optional<core::TalkWant>& want, std::uint64_t now_ms) {
  if (want == want_) return;
  if (want_ && (!said_.empty() || !entry_.all.empty() || !choice_.all.empty())) {
    Note n;
    n.named = static_cast<std::uint32_t>(named_.size());
    n.said = static_cast<std::uint32_t>(said_.size());
    const auto at = said_.empty() ? named_.end() : std::ranges::find(named_, said_.front());
    if (at != named_.end()) n.first = static_cast<std::uint32_t>(at - named_.begin()) + 1;
    const auto end = std::ranges::mismatch(said_, named_);
    n.in_order = static_cast<std::uint32_t>(end.in1 - said_.begin());
    n.known_ms = known_ms_;
    n.first_ms = first_ms_;
    n.offers = static_cast<std::uint32_t>(offers_.size());
    n.chose = static_cast<std::uint32_t>(entry_.all.size());
    n.on_offer = entry_.among(offers_);
    n.picked = static_cast<std::uint32_t>(choice_.all.size());
    n.picked_on_offer = choice_.among(offers_);
    notes_.push_back(n);
  }
  if (!want || !want_ || want->body != want_->body) now_ = 0;
  want_ = want;
  since_ms_ = now_ms;
  named_.clear();
  said_.clear();
  offers_.clear();
  entry_.all.clear();
  choice_.all.clear();
  known_ms_ = 0;
  first_ms_ = 0;
}

void TalkSaid::named(std::span<const core::GameLine> lines, std::span<const core::TalkAhead::Answer> answers,
                     std::uint64_t now_ms) {
  if (!want_) return;
  named_.clear();  // a flag may have changed since they were named before
  for (const core::GameLine& l : lines) {
    if (named_.size() < kMost) named_.push_back(l.id);
  }
  offers_.clear();
  for (const core::TalkAhead::Answer& a : answers) offers_.push_back(a.answer);
  known_ms_ = static_cast<std::uint32_t>(std::max<std::uint64_t>(now_ms - since_ms_, 1));
}

void TalkSaid::line(std::uint32_t id, std::uint64_t now_ms) {
  if (!want_ || id == std::exchange(now_, id) || id == 0 || said_.size() >= kMost) return;
  if (said_.empty()) first_ms_ = static_cast<std::uint32_t>(std::max<std::uint64_t>(now_ms - since_ms_, 1));
  said_.push_back(id);
}

void TalkSaid::entry(std::optional<std::uint32_t> number) {
  if (!number) return;
  const std::uint32_t before = std::exchange(entry_.last, *number);
  const bool chosen = *number != proto::Ui::kNoEntry && *number != 0;  // 0: no list was up
  if (chosen && *number != before && before != 0 && entry_.all.size() < kMost) entry_.all.push_back(*number);
}

void TalkSaid::choice(std::optional<std::uint32_t> number) {
  if (!number) return;
  const std::uint32_t before = std::exchange(choice_.last, *number);
  const bool chosen = *number != proto::Ui::kNoEntry && before == proto::Ui::kNoEntry;  // 0: they took leave
  if (chosen && choice_.all.size() < kMost) choice_.all.push_back(*number);
}

std::uint32_t TalkSaid::Chosen::among(const std::vector<std::int64_t>& offers) const {
  return static_cast<std::uint32_t>(std::ranges::count_if(
      all, [&](std::uint32_t c) { return std::ranges::find(offers, std::int64_t{c}) != offers.end(); }));
}

}  // namespace en::shell
