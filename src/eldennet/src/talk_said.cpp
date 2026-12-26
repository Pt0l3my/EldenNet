#include "en/shell/talk_said.hpp"

#include <algorithm>

namespace en::shell {

void TalkSaid::want(const std::optional<core::TalkWant>& want, std::uint64_t now_ms) {
  if (want == want_) return;
  if (want_ && !said_.empty()) {
    Note n;
    n.named = static_cast<std::uint32_t>(named_.size());
    n.said = static_cast<std::uint32_t>(said_.size());
    const auto at = std::ranges::find(named_, said_.front());
    if (at != named_.end()) n.first = static_cast<std::uint32_t>(at - named_.begin()) + 1;
    const auto end = std::ranges::mismatch(said_, named_);
    n.in_order = static_cast<std::uint32_t>(end.in1 - said_.begin());
    n.known_ms = known_ms_;
    n.first_ms = first_ms_;
    notes_.push_back(n);
  }
  if (!want || !want_ || want->body != want_->body) now_ = 0;
  want_ = want;
  since_ms_ = now_ms;
  named_.clear();
  said_.clear();
  known_ms_ = 0;
  first_ms_ = 0;
}

void TalkSaid::named(std::span<const core::GameLine> lines, std::uint64_t now_ms) {
  if (!want_) return;
  named_.clear();  // a flag may have changed since they were named before
  for (const core::GameLine& l : lines) {
    if (named_.size() < kMost) named_.push_back(l.id);
  }
  known_ms_ = static_cast<std::uint32_t>(std::max<std::uint64_t>(now_ms - since_ms_, 1));
}

void TalkSaid::line(std::uint32_t id, std::uint64_t now_ms) {
  if (!want_ || id == std::exchange(now_, id) || id == 0 || said_.size() >= kMost) return;
  if (said_.empty()) first_ms_ = static_cast<std::uint32_t>(std::max<std::uint64_t>(now_ms - since_ms_, 1));
  said_.push_back(id);
}

}  // namespace en::shell
