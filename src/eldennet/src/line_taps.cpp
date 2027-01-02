#include "en/shell/line_taps.hpp"

#include <utility>

namespace en::shell {

const std::optional<WindowSeen>& WindowLook::look(const proto::Ui& ui, std::uint64_t at_ms) {
  static constexpr std::optional<proto::Ui::Lines> kNone;
  const std::optional<proto::Ui::Lines>& lines = ui.talk_kind == proto::Ui::Window::List       ? ui.talk_list
                                                 : ui.talk_kind == proto::Ui::Window::Question ? ui.talk_question
                                                                                               : kNone;
  std::optional<std::int64_t> chosen;
  if (ui.talk_choice && *ui.talk_choice != proto::Ui::kNoEntry) chosen = *ui.talk_choice;
  const bool same = seen_ && seen_->id == ui.talk_window_number;
  if (lines) {
    seen_ = WindowSeen{ui.talk_window_number, lines->count, lines->lit, chosen, at_ms};
  } else if (same && chosen) {  // gone with the choice: its lines as they were last
    seen_->chosen = chosen;
    seen_->at = at_ms;
  } else if (const bool next = seen_ && !seen_->chosen && ui.talk_window_number == seen_->id + 1;
             next && chosen && at_ms < seen_->at + kGoneMs) {
    seen_->after = chosen;
  } else if (seen_ && (!same || at_ms >= seen_->at + kGoneMs)) {
    seen_.reset();
  }
  return seen_;
}

void HeldBack::look(std::uint64_t at_ms) noexcept {
  if (at_ms <= at_) return;
  gap_ = at_ == 0 ? 0 : at_ms - at_;
  at_ = at_ms;
}

Tapped HeldBack::now(bool all, bool anew, std::uint64_t now, const Ask& ask) {
  if (all) return Tapped::Taken;
  if (from_ == 0 || now >= from_ + kHeldMs) {
    if (from_ != 0 && now < from_ + kAgainMs) return Tapped::Later;
    // The next look would come too late, or too soon.
    if (anew && (now + kDueMs < at_ + gap_ || now + kSettleMs > at_ + gap_)) return Tapped::Later;
    if (const Tapped said = ask(); said != Tapped::Taken) return said;
    from_ = now;
  }
  return !anew || at_ >= from_ + kSettleMs ? Tapped::Taken : Tapped::Later;
}

void LineTaps::want(const core::ChosenAnswer& answer, std::uint32_t lines, std::uint64_t now) {
  if (pick_.busy()) pick_.stop();
  wanted_ = answer;
  lines_ = lines;
  id_ = answer.id;
  since_ = now;
  ticket_ = 0;
  later_ = chose_ = false;
  news_.clear();
  end_.reset();
  if (!pick_.begin(answer, lines, now)) end_ = End{id_, pick_.spoiled() ? PickEnd::Refused : PickEnd::Changed, 0, 0};
}

void LineTaps::stop() noexcept {
  pick_.stop();
  ticket_ = 0;
  later_ = false;
  news_.clear();
  end_.reset();
}

// One step of the picker, and the tap that it asks for: GraceUI's answer is the picker's at once, but for "later", which
// waits for the next wake.
void LineTaps::take(const LinePick::In& in, const Ask& ask) {
  LinePick::Out out = pick_.step(in);
  if (out.tap != Tap::None) {
    const Asked a = ask(out.tap);
    later_ = a.now == Tapped::Later;
    if (later_) return;
    if (a.now == Tapped::Taken) {
      ticket_ = a.ticket;
      chose_ = chose_ || out.tap == Tap::Choose;
    }
    LinePick::In told = in;
    told.tapped = a.now;
    out = pick_.step(told);
  }
  if (out.end) end_ = End{id_, *out.end, pick_.taps(), in.now - since_, pick_.chose(), pick_.said()};
}

std::optional<LineTaps::End> LineTaps::step(const std::optional<WindowSeen>& seen, Hand hand, bool stands,
                                            std::uint64_t now, const Ask& ask) {
  if (!stands && !end_ && pick_.busy() && !chose_) {
    const End over{id_, PickEnd::Player, pick_.taps(), now - since_};
    stop();
    return over;
  }
  // At the wake that hears of its end, the camera turned until a moment ago: the light may have moved since the last look.
  const bool turned = std::exchange(turned_, hand.turns) || hand.turns;
  if (turned && !end_ && pick_.busy() && !chose_) {
    // A tap under way was let go, and nobody knows whether the game had read it: the next look at the light tells.
    pick_.stop();
    (void)pick_.begin(wanted_, lines_, now, true);
    ticket_ = 0;
    later_ = hand.ours = false;
    news_.clear();
    if (now >= since_ + kTurnsMs) {
      const End over{id_, PickEnd::Late, 0, now - since_};
      stop();
      return over;
    }
  }
  LinePick::In in{now, seen, hand.ours, later_ ? Tapped::Later : Tapped::Nothing};
  later_ = false;
  for (const Over& o : std::exchange(news_, {})) {
    if (o.ticket == 0 || o.ticket != ticket_) continue;  // an earlier one's
    ticket_ = 0;
    in.tapped = o.how;
  }
  if (!end_ && pick_.busy()) take(in, ask);
  return std::exchange(end_, std::nullopt);
}

}  // namespace en::shell
