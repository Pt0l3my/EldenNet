#include "en/core/spoken_line.hpp"

#include <utility>

namespace en::core {

std::vector<Sentence> spoken_sentences(std::string_view text, const TakenPerson& p, const SpeechParts& parts) {
  const OwnReading read = own_reading(*p.who, p.stage, p.name);
  auto stream = parts.sanitizer.open(SanitizeContext{read.self});
  std::vector<Sentence> out;
  stream->feed(text, out);
  stream->finish(out);
  return out;
}

std::vector<Page> spoken_pages(std::string_view text, const TakenPerson& p, const SpeechParts& parts, Mono now) {
  auto pager = parts.pager.open(PageContext{0xFFFF, 0xFF});
  for (Sentence& x : spoken_sentences(text, p, parts)) {
    if (pager->push(std::move(x)) != Take::Kept) break;
  }
  pager->end();
  std::vector<Page> out;
  for (Sealing x = pager->next(now); x.kind == Sealing::Kind::Page; x = pager->next(now)) {
    if (!x.page.text.empty()) out.push_back(std::move(x.page));
  }
  return out;
}

std::string spoken_text(const std::vector<Page>& pages) {
  std::string out;
  for (const Page& p : pages) {
    if (!out.empty()) out += ' ';
    out += p.text;
  }
  return out;
}

SpokenLine::SpokenLine(TakenPerson who, proto::ChrHandle body, std::uint32_t view, std::vector<Page> pages,
                       const SpeechParts& parts, VoiceBook* voices)
    : who_(std::move(who)), body_(body), view_(view), pages_(std::move(pages)) {
  if (pages_.empty()) state_ = State::Said;
  if (pages_.empty() || voices == nullptr || who_.voice.empty()) return;
  voiced_ = std::make_unique<Voiced>(voices->last(), who_.voice, body_);
  // A sentence at a time: the first is heard while the others are still being made.
  std::string so_far;
  for (const Sentence& x : spoken_sentences(spoken_text(pages_), who_, parts)) {
    so_far += (so_far.empty() ? "" : " ") + x.text;
    voiced_->text(so_far, false);
  }
  voiced_->text(so_far, true);
}

Voiced::Share SpokenLine::share() const {
  Voiced::Share s;
  for (std::size_t i = 0; i < at_; ++i) s.from += solid(pages_[i].text);
  s.to = s.from + solid(pages_[at_].text);
  return s;
}

std::optional<proto::PageView> SpokenLine::step(Mono now, bool page_free, const proto::UiEvent* ui,
                                                const proto::SpeechNow* voice) {
  if (state_ != State::Up) return std::nullopt;
  if (voiced_ && voice != nullptr) voiced_->told(voice->lines);
  if (ui != nullptr && up_ && !shown_) {
    const auto* p = std::get_if<proto::UiEvent::PageShown>(&ui->event);
    if (p != nullptr && p->page == proto::PageId{0, view_, static_cast<std::uint8_t>(at_)}) {
      shown_ = static_cast<Mono>(p->t_ms);
      if (!said_.empty()) said_ += ' ';
      said_ += pages_[at_].text;
      if (voiced_) voiced_->up(share(), *shown_);
    }
  }
  if (shown_) {
    const std::uint32_t hold = pages_[at_].hold_ms;
    if (voiced_ ? voiced_->over(share(), *shown_, hold, now) : now >= *shown_ + hold) {
      if (at_ + 1 == pages_.size()) {
        state_ = State::Said;
        return std::nullopt;
      }
      ++at_;
      up_.reset();
      shown_.reset();
    }
  } else if (up_ && now - *up_ >= kOwnDrawMs) {
    state_ = said_.empty() ? State::Undrawn : State::Said;
    return std::nullopt;
  }
  if (!up_ && page_free && (!voiced_ || voiced_->ready(share(), now))) up_ = now;
  if (!up_ || !page_free) return std::nullopt;
  proto::PageView v;
  v.id = proto::PageId{0, view_, static_cast<std::uint8_t>(at_)};
  v.kind = proto::PageKind::Speech;
  v.surface = proto::Surface::LowerThird;
  v.speaker = who_.name;
  v.text = pages_[at_].text;
  v.count = static_cast<std::uint8_t>(pages_.size());
  v.last = at_ + 1 == pages_.size();
  v.hold_ms = pages_[at_].hold_ms;
  v.body = body_;
  return v;
}

}  // namespace en::core
