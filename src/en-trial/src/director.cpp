#include "en/trial/director.hpp"

#include <algorithm>
#include <cmath>

namespace en::trial {

namespace {

constexpr std::uint64_t kNobody = ~std::uint64_t{0};

bool empty_handle(std::uint64_t h) noexcept { return h == 0 || h == kNobody; }

// How far somebody has moved. The game shifts the world's origin by whole steps of 8 m now and then: no move of theirs.
float moved(const std::array<float, 3>& from, const std::array<float, 3>& to) noexcept {
  float sum = 0;  // (not std::hypot of three, which may tell nought where one of them is no number)
  for (std::size_t i = 0; i < to.size(); ++i) {
    const float by = std::remainder(to[i] - from[i], 8.0f);
    sum += by * by;
  }
  return std::sqrt(sum);
}

}  // namespace

std::string_view to_string(What what) noexcept {
  switch (what) {
    case What::Look: return "look";
    case What::Row: return "row";
    case What::Learn: return "learn";
    case What::Text: return "text";
    case What::Voice: return "voice";
    case What::Both: return "both";
    case What::Hush: return "hush";
    case What::HushFar: return "hush_far";
    case What::HushBoth: return "hush_both";
    case What::Mute: return "mute";
    case What::MuteShort: return "mute_short";
    case What::MuteBoth: return "mute_both";
    case What::Turn: return "turn";
    case What::TurnAll: return "turn_all";
    case What::SwitchOff: return "switch_off";
    case What::SwitchHold: return "switch_hold";
  }
  return "";
}

Director::Director(Hands& hands, Rows& rows, std::span<const Span> spans)
    : hands_(hands), rows_(rows), spans_(spans.begin(), spans.end()), told_(spans.size()) {
  for (std::size_t i = 0; i < spans_.size(); ++i) {
    told_[i].what = spans_[i].what;
    told_[i].ids.reserve(Ledger::kTold);  // the reader's thread allocates nothing
  }
  talk_.reserve(kMostLines);
  open_.reserve(Ledger::kPlaces);
  stood_.reserve(kStood);
}

void Director::heard(std::uint32_t marks, std::uint32_t line, std::uint64_t now_us) noexcept {
  if (heard_ != 0) {
    Stood& s = stood_.back();
    s.ms = static_cast<std::uint32_t>((now_us - heard_us_) / 1000);
    // (The talk being learned has the line at the next look, a moment after it began.)
    const auto known = std::find(talk_.begin(), talk_.end(), heard_);
    if (known != talk_.end()) s.place = static_cast<std::uint32_t>(known - talk_.begin()) + 1;
  }
  if (line == heard_) return;
  heard_ = 0;
  const bool talk = std::any_of(spans_.begin(), spans_.end(), [&](const Span& s) {
    return s.mark == marks && talks(s.what);
  });
  if (line == 0 || !talk || stood_.size() == kStood) return;
  const bool first = heard_mark_ != marks || stood_.empty();
  if (first) first_us_ = now_us;
  stood_.push_back({marks, first ? 1 : stood_.back().nth + 1, 0, static_cast<std::uint32_t>((now_us - first_us_) / 1000), 0});
  heard_ = line;
  heard_mark_ = marks;
  heard_us_ = now_us;
}

bool Director::give(const Mutes& mutes) noexcept {
  answered_ = true;
  if (mutes.longest == 0 || !hands_.give(mutes)) return false;
  mutes_ = mutes;
  return true;
}

void Director::begin(std::size_t i, const Seen& seen) noexcept {
  now_ = i;
  tries_ = 0;
  done_ = false;
  person_ = 0;
  line_ = 0;
  line_us_ = seen.now_us;
  next_ = 0;
  open_.clear();
  SpanTold& t = told_[i];
  t.begun = true;
  t.begun_ms = seen.since_mark_ms;
  if (t.what == What::Learn) talk_.clear();
  t.learned = static_cast<std::uint32_t>(talk_.size());
  if (talks(t.what) && t.what != What::Learn && talk_.empty()) finish(Why::NothingLearned);
}

// Everything of the span's goes back; the span stays the current one until its time is over.
void Director::finish(Why why) noexcept {
  if (now_ == SIZE_MAX || told_[now_].ended) return;
  SpanTold& t = told_[now_];
  if (turns(t.what)) {
    hands_.turn_back(why != Why::None);  // softly when the step is over, at once for any other reason
  } else if (switches(t.what)) {
    hands_.switch_back();
  } else if (t.what != What::Learn) {
    hands_.close_all();
  }
  t.ended = true;
  t.why = why;
  open_.clear();
}

void Director::leave() noexcept {
  finish(Why::None);
  hands_.close_all();
}

bool Director::take(const Ask& ask, std::int32_t* id) noexcept {
  SpanTold& t = told_[now_];
  const std::int32_t got = hands_.open(ask);
  if (got < 0) {
    t.refused = got;
    return false;
  }
  ++t.opened;
  if (t.ids.size() < t.ids.capacity()) t.ids.push_back(got);
  if (id != nullptr) *id = got;
  return true;
}

Ask Director::ask_of(const RowPlace& row, Place place, What what) const noexcept {
  const std::uint32_t is = ledger::number_of(row, place).is;
  const bool voice = ledger::is_voice(place);
  std::uint32_t ours = kNone;
  switch (what) {
    case What::Hush:
    case What::HushFar:
    case What::HushBoth: ours = voice ? soundless(is, what == What::HushFar) : kNone; break;
    case What::Mute:
    case What::MuteBoth: ours = voice ? mutes_.longest : kNone; break;
    case What::MuteShort: ours = voice ? mutes_.shorter : kNone; break;
    default: break;
  }
  return ledger::ask_of(row, place, ours);
}

void Director::look(const Seen& seen) noexcept {
  std::size_t want = SIZE_MAX;
  for (std::size_t i = 0; i < spans_.size(); ++i) {
    const Span& s = spans_[i];
    if (s.mark == seen.marks && seen.since_mark_ms >= s.from_ms && seen.since_mark_ms < s.to_ms) want = i;
  }
  if (want != now_) {
    finish(Why::None);
    now_ = SIZE_MAX;
    if (want == SIZE_MAX) return;
    begin(want, seen);
  }
  if (now_ == SIZE_MAX || told_[now_].ended) return;
  if (seen.busy) return finish(Why::Busy);
  switch (told_[now_].what) {
    case What::Look: return step_look(seen);
    case What::Turn:
    case What::TurnAll: return step_turn(seen);
    case What::SwitchOff:
    case What::SwitchHold: return step_switch(seen);
    case What::Row: return step_row();
    case What::Learn: return learn(seen);
    case What::Text:
    case What::Voice:
    case What::Both:
    case What::Hush:
    case What::HushFar:
    case What::HushBoth:
    case What::Mute:
    case What::MuteShort:
    case What::MuteBoth: return step_talk(seen);
  }
}

void Director::step_look(const Seen& seen) noexcept {
  const Person* p = seen.person;
  if (seen.line != 0) return finish(Why::Strayed);  // somebody speaks: that look is the game's own
  if (done_) {
    if (p == nullptr || p->handle != person_ || !p->fit || p->distance_cm > kLeaveCm) finish(Why::Far);
    return;
  }
  if (++tries_ > kTries) return finish(told_[now_].refused != 0 ? Why::Refused : Why::Nobody);
  if (p == nullptr || !p->fit || p->distance_cm > kReachCm || seen.me == 0 || p->handle == seen.me ||
      empty_handle(p->handle) || !empty_handle(p->looks)) {
    return;
  }
  Ask a;
  a.place = Place::Look;
  a.guards = 2;
  a.address = p->look_at;
  a.rest = p->looks;
  a.ours = seen.me;
  a.guard[0] = {p->handle_at, p->handle, 8, 0};
  a.guard[1] = {p->speech_at, p->speech, 8, 0};
  if (take(a, nullptr)) {
    done_ = true;
    person_ = p->handle;
  }
}

// Somebody who speaks may be turned: that is what it is for.
void Director::step_turn(const Seen& seen) noexcept {
  SpanTold& t = told_[now_];
  const Person* const p = seen.person;
  if (done_) {
    if (!hands_.turn_open()) return finish(Why::LetGo);
    if (p == nullptr || p->handle != person_ || !p->fit || p->distance_cm > kLeaveCm) return finish(Why::Far);
    const Stance& s = p->stance;
    if (s.copies == 0) return;  // not read in this look: the hands look for themselves
    if (s.rests || !(moved(stood_at_, s.place) <= kMovedM)) return finish(Why::Moved);
    // (Not the ledger's round_to: eldennet.dll has this plan and none of the ledger's program.)
    if (s.to_told && std::abs(std::remainder(s.to - to_, 6.2831853f)) > kTurnAgain) {
      to_ = s.to;
      hands_.turn_aim(to_);
    }
    return;
  }
  if (++tries_ > kTries) return finish(t.refused != 0 ? Why::Refused : Why::Nobody);
  if (p == nullptr || !p->fit || p->distance_cm > kReachCm || seen.me == 0 || p->handle == seen.me ||
      empty_handle(p->handle) || p->stance.copies == 0 || p->stance.rests || !p->stance.to_told) {
    return;
  }
  const Stance& s = p->stance;
  TurnAsk a;
  a.copies = t.what == What::Turn ? 1 : s.copies;
  a.guards = 1 + s.guards;
  a.guard[0] = {p->handle_at, p->handle, 8, 0};
  std::copy(s.part.begin(), s.part.end(), a.guard.begin() + 1);
  a.address = s.at;
  a.rest = s.is;
  a.to = s.to;
  const std::int32_t got = hands_.turn(a);
  if (got < 0) {
    t.refused = got;
    return;
  }
  ++t.opened;
  t.turn = got;
  done_ = true;
  person_ = p->handle;
  stood_at_ = s.place;
  to_ = s.to;
}

// The hands refuse it while a menu is open or the compass is away as it is: it is asked for again, a look each.
void Director::step_switch(const Seen& seen) noexcept {
  SpanTold& t = told_[now_];
  if (done_) {
    if (!hands_.switch_open()) finish(Why::LetGo);
    return;
  }
  if (++tries_ > kTries) return finish(t.refused != 0 ? Why::Refused : Why::Nobody);
  const Compass& c = seen.compass;
  if (!c.read) return;
  SwitchAsk a;
  a.guard = c.guard;
  a.address = c.address;
  a.cover = c.cover;
  a.hold = t.what == What::SwitchHold ? 1 : 0;
  const std::int32_t got = hands_.switch_off(a);
  if (got < 0) {
    t.refused = got;
    return;
  }
  ++t.opened;
  t.away = got;
  done_ = true;
}

void Director::step_row() noexcept {
  if (done_) return;
  if (++tries_ > kTries) return finish(told_[now_].refused != 0 ? Why::Refused : Why::NoRow);
  RowPlace row;
  if (rows_.last(row) && row.text.is != kNone) done_ = take(ask_of(row, Place::LineText, What::Row), nullptr);
}

void Director::learn(const Seen& seen) noexcept {
  if (seen.line == 0 || seen.line == line_) return;
  line_ = seen.line;
  SpanTold& t = told_[now_];
  if (std::find(talk_.begin(), talk_.end(), seen.line) != talk_.end()) return;
  if (talk_.size() == kMostLines) return;
  talk_.push_back(seen.line);
  t.lines = t.learned = static_cast<std::uint32_t>(talk_.size());
}

bool Director::open_row(std::uint32_t at) noexcept {
  RowPlace row;
  if (at >= talk_.size() || !rows_.row(talk_[at], row) || row.id != talk_[at]) return false;
  const What what = told_[now_].what;
  Open o;
  o.row = at;
  std::size_t n = 0;
  bool any = false;
  const auto one = [&](Place place, const RowPlace::Number& number) {
    if (number.is == kNone || number.is == 0) return;  // it has none as it is
    any = take(ask_of(row, place, what), &o.ids[n++]) || any;
  };
  if (what == What::Text || what == What::Both || what == What::HushBoth || what == What::MuteBoth) {
    one(Place::LineText, row.text);
    one(Place::LineTextOther, row.text_other);
  }
  if (what != What::Text) {
    one(Place::LineVoice, row.voice);
    one(Place::LineVoiceOther, row.voice_other);
  }
  if (any) open_.push_back(o);
  return any;
}

void Director::close_rows_before(std::uint32_t at) noexcept {
  for (const Open& o : open_) {
    if (o.row >= at) continue;
    for (const std::int32_t id : o.ids) {
      if (id >= 0) hands_.close(id);
    }
  }
  std::erase_if(open_, [&](const Open& o) { return o.row < at; });
}

// The whole talk before it begins, up to kAhead rows, then as many from the spoken one on: the game reads a row once, as
// its line begins, and a line may be over in no time (round 58: with two rows at a time the third was not reached).
void Director::step_talk(const Seen& seen) noexcept {
  SpanTold& t = told_[now_];
  // The silent sound may still be asked for when its step begins: the talk is changed once it has come, or not at all.
  const bool shorter = t.what == What::MuteShort;
  if ((shorter || t.what == What::Mute || t.what == What::MuteBoth) && (shorter ? mutes_.shorter : mutes_.longest) == 0) {
    if (answered_ || seen.line != 0) finish(Why::NoSound);
    return;
  }
  std::uint32_t at = 0;
  if (seen.line != 0) {
    const auto found = std::find(talk_.begin(), talk_.end(), seen.line);
    if (found == talk_.end()) return finish(Why::Strayed);
    at = static_cast<std::uint32_t>(found - talk_.begin());
    if (seen.line != line_) ++t.lines;
    line_ = seen.line;
    line_us_ = seen.now_us;
    close_rows_before(at);
  } else if (line_ != 0) {
    // Between two lines, or after the last.
    if (seen.now_us - line_us_ > kOverUs) return finish(Why::None);
    return;
  }
  while (next_ < talk_.size() && next_ < at + kAhead) {
    if (!open_row(next_)) {
      if (next_ == 0 && ++tries_ <= kTries && seen.line == 0) return;  // the first may be asked for again
      if (next_ == 0) return finish(told_[now_].refused != 0 ? Why::Refused : Why::NoRow);
    }
    ++next_;
  }
}

}  // namespace en::trial
