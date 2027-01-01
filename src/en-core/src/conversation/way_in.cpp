#include "en/core/way_in.hpp"

#include <algorithm>
#include <utility>

namespace en::core {

std::string_view to_string(WayNote::What what) noexcept {
  switch (what) {
    case WayNote::What::Asked: return "asked";
    case WayNote::What::Opened: return "opened";
    case WayNote::What::Chosen: return "chosen";
    case WayNote::What::Far: return "far";
    case WayNote::What::OtherAct: return "other_act";
    case WayNote::What::ByHand: return "by_hand";
    case WayNote::What::Gone: return "gone";
    case WayNote::What::NoEntry: return "no_entry";
  }
  return "";
}

void WayIn::note(WayNote::What what, Mono now) {
  notes_.push_back(WayNote{what, static_cast<std::uint64_t>(std::max<Mono>(now - at_->since, 0))});
}

void WayIn::over(WayNote::What what, Mono now) {
  note(what, now);
  const Wish& w = at_->wish;
  if (what == WayNote::What::Far) {
    notice_ = "Step closer to " + w.name + ": the game doesn't offer the talk from here.";
  } else if (what == WayNote::What::OtherAct) {
    notice_ = "The game offers something else here first, such as a thing to pick up. Then ask " + w.name + " again.";
  } else if (what == WayNote::What::ByHand) {
    notice_ = "Talk to " + w.name + " with the game's own key, and choose \"" + w.words + "\".";
  } else if (what == WayNote::What::NoEntry) {
    notice_ = "\"" + w.words + "\" isn't on " + w.name + "'s list any more.";
  }
  at_.reset();
}

void WayIn::want(Wish wish, Mono now) {
  if (at_ && at_->asked) return;
  at_ = At{std::move(wish), now};
  end_.reset();
}

void WayIn::opened(proto::ChrHandle body, TalkEnd end) {
  if (at_ && at_->asked && at_->wish.body == body) end_ = end;
}

void WayIn::met(bool chosen, Mono now) {
  if (at_) over(chosen ? WayNote::What::Chosen : WayNote::What::NoEntry, now);
}

WayIn::Out WayIn::step(const In& in) {
  Out out;
  const auto end = std::exchange(end_, std::nullopt);
  if (at_ && end) {
    if (*end == TalkEnd::Opened) {
      note(WayNote::What::Opened, in.now);
    } else {
      over(*end == TalkEnd::NotOffered ? WayNote::What::Far
           : *end == TalkEnd::OtherAct ? WayNote::What::OtherAct
                                       : WayNote::What::ByHand,
           in.now);
    }
  }
  if (at_) {
    const bool another = in.native && in.with.raw != 0 && in.with != at_->wish.body;
    const bool ended = at_->native && !in.native;
    at_->native = in.native;
    if (!in.may || another || ended) {
      over(WayNote::What::Gone, in.now);
    } else if (!at_->asked && in.native) {
      at_->asked = true;  // it runs already: their list is all that is waited for
    } else if (!at_->asked && !in.offered) {
      if (in.now - at_->since >= kOfferMs) over(WayNote::What::Far, in.now);
    } else if (!at_->asked) {
      at_->asked = true;
      out.open = OpenTalk{at_->wish.body};
      note(WayNote::What::Asked, in.now);
    } else if (!in.native && in.now - at_->since >= kOpenMs) {
      over(WayNote::What::ByHand, in.now);
    }
  }
  out.notice = std::exchange(notice_, std::nullopt);
  out.notes = std::exchange(notes_, {});
  return out;
}

}  // namespace en::core
