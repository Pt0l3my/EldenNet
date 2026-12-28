#include "en/core/voiced.hpp"

#include <algorithm>
#include <initializer_list>
#include <utility>

namespace en::core {

using At = proto::SpeechState::At;
using What = proto::SpeechOrder::What;

std::size_t solid(std::string_view text) noexcept {
  return text.size() - static_cast<std::size_t>(std::count(text.begin(), text.end(), ' '));
}

std::string past(std::string_view text, std::size_t n) {
  std::size_t i = 0;
  while (i < text.size() && (n > 0 || text[i] == ' ')) {
    if (text[i] != ' ') --n;
    ++i;
  }
  return std::string(text.substr(i));
}

std::size_t sentence_end(std::string_view text) noexcept {
  const auto letter = [](char c) {
    const auto u = static_cast<unsigned char>(c);
    // 0xE2 begins the dashes, the dots and the quotation marks.
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || (u >= 0xC3 && u != 0xE2);
  };
  // How long the mark is that stands at `i`, one of `marks`; 0 for none.
  const auto mark = [text](std::size_t i, std::initializer_list<std::string_view> marks) -> std::size_t {
    for (const std::string_view m : marks) {
      if (text.substr(i).starts_with(m)) return m.size();
    }
    return 0;
  };
  bool words = false;
  for (std::size_t i = 0; i < text.size();) {
    std::size_t end = i, one = 0;
    while (end < text.size() && (one = mark(end, {".", "!", "?", "\xE2\x80\xA6"})) > 0) end += one;
    if (end == i) {
      words = words || letter(text[i]);
      ++i;
      continue;
    }
    const std::string_view marks = text.substr(i, end - i);
    const bool dots = marks.ends_with("...") || marks.ends_with("\xE2\x80\xA6");
    const std::string_view before = text.substr(0, i);
    const bool saint = marks == "." && before.ends_with("St") && (i == 2 || !letter(before[i - 3]));
    while (end < text.size() && (one = mark(end, {"\"", "'", "\xE2\x80\x9D", "\xE2\x80\x99"})) > 0) end += one;
    i = end;
    if (!words || saint) continue;
    if (end == text.size()) return end;
    if (text[end] != ' ') continue;
    const std::size_t next = text.find_first_not_of(' ', end);
    if (dots && next != std::string_view::npos && text[next] >= 'a' && text[next] <= 'z') continue;
    return end;
  }
  return 0;
}

Voiced::Voiced(proto::SpeechId& next, std::string persona, proto::ChrHandle body)
    : next_(next), voice_(++next), persona_(std::move(persona)), body_(body) {}

void Voiced::order(What what, proto::SpeechId id) {
  proto::SpeechOrder o;
  o.what = what;
  o.id = id;
  o.voice = voice_;
  orders_.push_back(std::move(o));
}

// The first `bytes` of what waits, as a sentence of its own.
void Voiced::make(std::size_t bytes) {
  std::string said = pending_.substr(0, bytes);
  pending_.erase(0, std::min(pending_.find_first_not_of(' ', bytes), pending_.size()));
  if (said.empty()) return;
  Line l;
  l.id = ++next_;
  l.from = made_;
  l.to = made_ + solid(said);
  l.state.id = l.id;
  lines_.push_back(l);
  proto::SpeechOrder o;
  o.what = What::Make;
  o.id = l.id;
  o.voice = voice_;
  o.persona = persona_;
  o.body = body_;
  o.text = std::move(said);
  o.unasked = unasked_;
  orders_.push_back(std::move(o));
  made_ = l.to;
}

void Voiced::text(std::string_view whole, bool ended) {
  if (cut_) return;
  const std::size_t all = solid(whole);
  if (all > taken_) {
    const std::string more = past(whole, taken_);
    pending_ += (pending_.empty() ? "" : " ") + more;
    taken_ = all;
  }
  ended_ = ended;
  while (const std::size_t end = sentence_end(pending_)) make(end);
  if (ended) make(pending_.size());
}

void Voiced::told(std::span<const proto::SpeechState> lines) {
  for (Line& l : lines_) {
    const auto it = std::find_if(lines.begin(), lines.end(), [&](const proto::SpeechState& s) { return s.id == l.id; });
    if (it != lines.end()) l.state = *it;
  }
}

void Voiced::give_up(Line& l) {
  if (l.given_up || l.state.at == At::Done) return;
  l.given_up = true;
  if (l.state.at != At::Failed) order(What::Drop, l.id);
}

bool Voiced::ready(Share page, Mono now, Mono wait) {
  if (taken_ > made_ && page.to > made_) {
    // No sentence yet, and the reply goes on: the rest of it is most likely on its way.
    if (!waits_since_) waits_since_ = now;
    if (!ended_ && !late_ && now - *waits_since_ < kNextMs) return false;
    make(pending_.size());
  }
  const auto it = std::find_if(lines_.begin(), lines_.end(), [&](const Line& l) { return touches(l, page); });
  const bool waits = !late_ && it != lines_.end() && !it->given_up && it->state.at == At::Making;
  if (!waits) {
    waits_since_.reset();
    return true;
  }
  if (!waits_since_) waits_since_ = now;
  if (now - *waits_since_ < wait) return false;
  waits_since_.reset();
  return true;
}

// In the text's order: one that is still being made holds back those after it.
void Voiced::play() {
  if (!up_) return;
  for (Line& l : lines_) {
    if (l.from >= up_->to) return;
    if (l.played || l.given_up || l.state.at == At::Failed || l.state.at == At::Done) continue;
    if (l.from < up_->from) {  // its page has gone
      give_up(l);
      continue;
    }
    if (l.state.at != At::Ready) return;
    l.played = true;
    order(What::Play, l.id);
  }
}

void Voiced::up(Share page, Mono now) {
  if (!up_ || up_->from != page.from || up_->to != page.to) {
    up_ = page;
    quiet_since_ = now;
  }
  play();
}

bool Voiced::over(Share page, Mono shown, Mono reading_ms, Mono now) {
  up(page, now);
  bool sounds = false, waits = false, unsaid = false;
  for (const Line& l : lines_) {
    if (!touches(l, page)) continue;
    if (l.given_up || l.state.at == At::Failed) {
      unsaid = true;
    } else if (l.state.at == At::Playing && l.to > page.to && l.state.length_ms > 0) {
      // A sentence that goes on past the page: said up to its end, as far as its letters tell.
      sounds = sounds || std::uint64_t{l.state.heard_ms} * (l.to - l.from) <
                             std::uint64_t{l.state.length_ms} * (page.to - l.from);
    } else if (l.state.at == At::Playing || (l.played && l.state.at == At::Ready)) {
      sounds = true;
    } else if (l.state.at != At::Done) {
      waits = true;
    }
  }
  if (sounds) {
    quiet_since_ = now;
    return false;
  }
  const Mono quiet = quiet_since_.value_or(shown);
  if (waits) {
    if (now < std::max(quiet + kWaitMs, shown + reading_ms)) return false;
    late_ = true;
    for (Line& l : lines_) {
      if (touches(l, page)) give_up(l);
    }
    return true;
  }
  return now >= std::max(quiet + kAfterMs, shown + (unsaid ? reading_ms : kLeastMs));
}

Mono Voiced::takes(Share page, Mono reading_ms) const {
  std::uint64_t sound = 0;
  std::size_t known = page.from;
  for (const Line& l : lines_) {
    if (!touches(l, page)) continue;
    if (l.given_up || l.state.at == At::Failed || l.state.length_ms == 0) return reading_ms;
    const std::size_t part = std::min(l.to, page.to) - std::max(l.from, page.from);
    sound += std::uint64_t{l.state.length_ms} * part / (l.to - l.from);
    known = std::max(known, std::min(l.to, page.to));
  }
  if (known < page.to) return reading_ms;
  return std::max(static_cast<Mono>(sound) + kAfterMs, kLeastMs);
}

void Voiced::skip(Share page, Mono now) {
  bool sounding = false;
  for (Line& l : lines_) {
    if (!touches(l, page)) continue;
    sounding = sounding || (l.played && l.state.at != At::Done && l.state.at != At::Failed);
    give_up(l);
  }
  if (sounding) order(What::Stop, 0);
  quiet_since_ = now - std::min(now, kAfterMs);
}

void Voiced::cut() {
  cut_ = true;
  pending_.clear();
  for (Line& l : lines_) {
    if (!l.played) give_up(l);
  }
}

void Voiced::hold() {
  if (!up_) return;
  bool sounding = false;
  for (Line& l : lines_) {
    if (!l.played || l.given_up || l.state.at == At::Done || l.state.at == At::Failed) continue;
    sounding = true;
    if (l.from < up_->from) {
      give_up(l);
    } else {
      l.played = false;
      l.state.at = At::Ready;
      l.state.heard_ms = 0;
    }
  }
  if (sounding) order(What::Stop, 0);
  up_.reset();
  quiet_since_.reset();
}

std::vector<proto::SpeechOrder> Voiced::orders() { return std::exchange(orders_, {}); }

std::uint32_t Voiced::length_ms() const noexcept {
  std::uint32_t all = 0;
  for (const Line& l : lines_) {
    if (l.state.length_ms == 0) return 0;
    all += l.state.length_ms;
  }
  return all;
}

void VoiceBook::orders(std::span<Voiced* const> speaking, std::vector<proto::SpeechOrder>& out) {
  std::vector<proto::SpeechId> now;
  for (const Voiced* v : speaking) {
    if (v != nullptr) now.push_back(v->voice());
  }
  for (const proto::SpeechId id : voices_) {
    if (std::find(now.begin(), now.end(), id) != now.end()) continue;
    proto::SpeechOrder o;
    o.what = proto::SpeechOrder::What::Forget;
    o.voice = id;
    out.push_back(std::move(o));
  }
  for (Voiced* v : speaking) {
    if (v == nullptr) continue;
    std::vector<proto::SpeechOrder> more = v->orders();
    out.insert(out.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
  }
  voices_ = std::move(now);
}

}  // namespace en::core
