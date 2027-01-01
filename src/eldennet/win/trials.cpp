#include "trials.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

#include "dll.hpp"
#include "en/shell/jobcheck.hpp"

namespace eldennet {

namespace {

namespace trial = en::trial;
using en::gal::ErBackend;

// How long somebody whom the list of who is near lacks is still looked at where they stood: a few looks.
constexpr std::uint64_t kMissedUs = 1'000'000;

std::vector<trial::Span> spans_of(const en::gal::job::JobFile& job) {
  std::vector<trial::Span> out;
  for (const en::shell::JobTrial& t : en::shell::job_trials(job)) {
    trial::Span s;
    switch (t.trial) {
      case en::gal::job::Trial::None: continue;
      case en::gal::job::Trial::Look: s.what = trial::What::Look; break;
      case en::gal::job::Trial::Row: s.what = trial::What::Row; break;
      case en::gal::job::Trial::Learn: s.what = trial::What::Learn; break;
      case en::gal::job::Trial::Text: s.what = trial::What::Text; break;
      case en::gal::job::Trial::Voice: s.what = trial::What::Voice; break;
      case en::gal::job::Trial::Both: s.what = trial::What::Both; break;
      case en::gal::job::Trial::Hush: s.what = trial::What::Hush; break;
      case en::gal::job::Trial::HushFar: s.what = trial::What::HushFar; break;
      case en::gal::job::Trial::HushBoth: s.what = trial::What::HushBoth; break;
      case en::gal::job::Trial::Mute: s.what = trial::What::Mute; break;
      case en::gal::job::Trial::MuteShort: s.what = trial::What::MuteShort; break;
      case en::gal::job::Trial::MuteBoth: s.what = trial::What::MuteBoth; break;
      case en::gal::job::Trial::Turn: s.what = trial::What::Turn; break;
      case en::gal::job::Trial::TurnAll: s.what = trial::What::TurnAll; break;
      case en::gal::job::Trial::SwitchOff: s.what = trial::What::SwitchOff; break;
      case en::gal::job::Trial::SwitchHold: s.what = trial::What::SwitchHold; break;
    }
    s.mark = t.mark;
    s.from_ms = t.from_ms;
    s.to_ms = t.to_ms == en::shell::kUntilPress ? trial::kUntilNext : t.to_ms;
    out.push_back(s);
  }
  return out;
}

// How somebody stands, and the way from them to `me`: a heading of 0 looks along the negative third axis (first-writes
// §9). An animation from 700 to 799 is a rest in a pose; one that was not read may be.
trial::Stance stance_of(const ErBackend::TurnPlace& at, const std::optional<std::array<float, 3>>& me) noexcept {
  trial::Stance s;
  s.copies = at.copies;
  s.at = at.at;
  for (std::size_t i = 0; i < at.copies; ++i) s.is[i] = {at.is[i][0], at.is[i][1], at.is[i][2], at.is[i][3]};
  s.part[0] = {at.motion_at, at.motion, 8, 0};
  s.part[1] = {at.copied_at, at.copied, 8, 0};
  s.guards = at.copied != 0 ? 2 : 1;
  s.place = at.pos;
  s.rests = !at.animation || (*at.animation >= 700 && *at.animation <= 799);
  if (me) {
    const float x = (*me)[0] - at.pos[0], z = (*me)[2] - at.pos[2];
    s.to_told = std::hypot(x, z) >= 0.4f;
    s.to = std::atan2(-x, -z);
  }
  return s;
}

}  // namespace

Trials::Trials(const trial::Api& api, const en::gal::job::JobFile& job, std::wstring reader, std::string game)
    : api_(api), spans_(spans_of(job)), director_(*this, *this, spans_), pipe_(std::move(reader)),
      ask_(pipe_, std::string(kVersionLabel), std::move(game)) {
  turns_ = std::ranges::any_of(spans_, [](const trial::Span& s) { return trial::turns(s.what); });
  switches_ = std::ranges::any_of(spans_, [](const trial::Span& s) { return trial::switches(s.what); });
  if (std::ranges::any_of(spans_, [](const trial::Span& s) { return s.what == trial::What::Row || trial::talks(s.what); })) {
    sheet_ = 1;
  }
  if (std::ranges::any_of(spans_, [](const trial::Span& s) {
        return s.what == trial::What::Mute || s.what == trial::What::MuteShort || s.what == trial::What::MuteBoth;
      })) {
    sound_[0] = 1;
  }
  // The reader's thread allocates nothing: every list has its room before that thread sees it.
  for (auto* found : {&mine_, &shared_}) {
    found->spans.reserve(spans_.size() * en::gal::lodestar::TrialsFound::kSpanColumns);
    found->places.reserve(std::size_t{trial::Ledger::kTold} * en::gal::lodestar::TrialsFound::kPlaceColumns);
    found->lines.reserve(trial::Director::kStood * en::gal::lodestar::TrialsFound::kLineColumns);
    found->turns.reserve(std::size_t{en::ledger::Turner::kTurns} * en::gal::lodestar::TrialsFound::kTurnColumns);
    found->switches.reserve(std::size_t{en::ledger::Switcher::kTimes} * en::gal::lodestar::TrialsFound::kSwitchColumns);
  }
}

void Trials::look(const en::proto::GameThread& gt, ErBackend& backend, const ErBackend::WorldAlone& alone,
                  const Look& look) noexcept {
  api_.heard();
  ++looks_;
  gt_ = &gt;
  backend_ = &backend;
  // The sheet's proof takes its time: it begins with the first look in the world, long before a step needs a row.
  if (sheet_ == 1 && alone.player) {
    const auto ready = backend.lines_ready(gt);
    sheet_ = ready == ErBackend::LinesReady::Ready ? 2 : ready == ErBackend::LinesReady::Off ? 3 : 1;
  }
  if (look.marks != marks_) {
    marks_ = look.marks;
    chosen_ = chosen_at_ = 0;
    chosen_m_ = -1.0f;
    hand_us_.reset();
  }
  const std::int32_t hp = alone.hp ? alone.hp->cur : 0;
  trial::Seen seen;
  seen.marks = look.marks;
  seen.since_mark_ms = look.since_mark_ms;
  seen.now_us = look.now_us;
  // Hurt, gone or in another place: no trial goes on through any of it.
  seen.busy = look.busy || !alone.player || hp <= 0 || hp < hp_;
  hp_ = hp;
  const std::uint32_t line = alone.talk.line.value_or(0);
  seen.line = line == 0xFFFF'FFFFu ? 0 : line;
  const std::span<const ErBackend::WorldAlone::NearOne> people(alone.near_ones.data(),
                                                             std::min<std::size_t>(alone.near_one_n, alone.near_ones.size()));
  // The one the game offers a talk with, and no other: at peace, on their feet and before the player by the game's own
  // word. Whoever that was at the span's beginning stays the one until the next press.
  if (chosen_ == 0 && alone.offer.at_hand && alone.offer.shown.value_or(0.0f) > 0.0f) {
    chosen_ = alone.offer.at_hand_handle.value_or(0);
  }
  // Or, for a turn, the one who speaks: the offer goes as a talk begins, and may be gone before the first look.
  if (chosen_ == 0 && turns_ && seen.line != 0 && alone.talk.speaker &&
      std::ranges::any_of(people, [&](const auto& n) { return n.handle == *alone.talk.speaker; })) {
    chosen_ = *alone.talk.speaker;
  }
  trial::Person person;
  const auto one = std::find_if(people.begin(), people.end(), [&](const auto& n) { return n.handle == chosen_; });
  const bool listed = chosen_ != 0 && one != people.end();
  if (listed) {
    chosen_at_ = one->at;
    chosen_us_ = look.now_us;
  }
  // The game fills that list anew while we read it, and about one look in fifty finds somebody at hand not on it
  // (round 68). They are looked at where they stood, by the same handle: whoever is gone has none there.
  if (chosen_ != 0 && chosen_at_ != 0 && look.now_us - chosen_us_ <= kMissedUs) {
    if (const auto place = backend.look_place(gt, chosen_at_); place && place->handle == chosen_) {
      person.handle = place->handle;
      person.handle_at = place->handle_at;
      person.speech = place->speech;
      person.speech_at = place->speech_at;
      person.look_at = place->looks_at;
      person.looks = place->looks;
      // The game's list gives the one at hand no distance of its own: they are within its own reach of a talk. One look
      // may catch that list so and miss the offer: they were at hand a moment ago all the same.
      if (alone.offer.at_hand && alone.offer.at_hand_handle == chosen_) hand_us_ = look.now_us;
      const bool at_hand = hand_us_ && look.now_us - *hand_us_ <= kMissedUs;
      // And one look may catch them on the list with no distance yet, and no offer with it: for a moment what it said
      // last still holds.
      if (listed && one->distance >= 0.0f && one->distance < 1000.0f) {
        chosen_m_ = one->distance;
        chosen_m_us_ = look.now_us;
      } else if (listed && look.now_us - chosen_m_us_ > kMissedUs) {
        chosen_m_ = -1.0f;
      }
      person.distance_cm = (!listed || one->distance < 0.0f) && at_hand ? 0u
                           : chosen_m_ >= 0.0f                          ? static_cast<std::uint32_t>(chosen_m_ * 100.0f)
                                                                        : 0xFFFF'FFFFu;
      person.fit = !place->dead;
      if (turns_) {
        if (const auto how = backend.turn_place(gt, chosen_at_); how && how->handle == chosen_) {
          person.stance = stance_of(*how, alone.pos);
          // Metres, from where the two stand: the list's own number is none while a talk is offered or held (round 57).
          person.distance_cm = 0xFFFF'FFFFu;
          if (alone.pos) {
            const auto& me = *alone.pos;
            const float apart = std::hypot(how->pos[0] - me[0], how->pos[1] - me[1], how->pos[2] - me[2]);
            if (apart < 1000.0f) person.distance_cm = static_cast<std::uint32_t>(apart * 100.0f);
          }
        }
      }
      seen.person = &person;
      seen.me = place->player;
    }
  }
  if (switches_) {
    if (const auto at = backend.switch_place(gt)) {
      seen.compass = {true, {trial::Guard{at->object_at, at->object, 8, 0}, trial::Guard{at->object, at->cls, 8, 0}},
                      at->address, at->cover};
    }
  }
  if (sound_[0] == 1) hand_sounds();
  director_.look(seen);
  gt_ = nullptr;
  backend_ = nullptr;
  block::probe_change(row_stands(), api_.stopped() != 0);
  tell(mine_);
  if (const std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock); lock.owns_lock()) shared_ = mine_;
}

// In a look, before the plan has it: whose voice to ask about, from the first line learned, and the answer, once.
void Trials::hand_sounds() noexcept {
  if (sheet_ == 2) begin_.store(true, std::memory_order_release);
  if (!answered_.load(std::memory_order_acquire)) {
    if (voice_.load(std::memory_order_relaxed) != 0) return;
    trial::RowPlace first;
    const std::uint32_t line = director_.learned();
    if (line == 0 || !row(line, first) || first.voice.is == trial::Director::kNone) return;
    return voice_.store(static_cast<std::uint32_t>(first.voice.is), std::memory_order_release);
  }
  using State = en::shell::SilentAsk::State;
  using Sound = en::shell::SilentAsk::Sound;
  const Sound &longest = ask_.longest(), &shorter = ask_.shorter();
  const bool taken = director_.give({longest.number, shorter.number});
  sound_[0] = ask_.state() == State::None ? 3 : taken ? 2 : 4;
  if (!taken) return;
  std::size_t at = 1;
  for (const Sound* s : {&longest, &shorter}) {
    sound_[at++] = s->number == 0 ? 0 : s->own ? 1 : 2;
    sound_[at++] = s->ms;
  }
}

bool Trials::ask(std::uint64_t now_ms) {
  if (answered_.load(std::memory_order_relaxed) || !begin_.load(std::memory_order_acquire)) return false;
  if (const auto use = pipe_.use()) use_ = *use;  // while it lives
  ask_.want(voice_.load(std::memory_order_acquire));
  ask_.step(now_ms);
  if (!ask_.over()) return false;
  answered_.store(true, std::memory_order_release);
  return true;
}

bool Trials::struck() noexcept {
  if (struck_ || api_.stopped() == 0) return false;
  return struck_ = true;
}

Trials::Silence Trials::silence() const noexcept {
  using State = en::shell::SilentAsk::State;
  const State s = ask_.state();
  return {s == State::Found ? "found" : s == State::None ? "none" : "failed", ask_.why(), ask_.starts(), ask_.told(),
          ask_.open_ms(), ask_.took_ms(), use_.most_kb, use_.cpu_ms};
}

void Trials::hear(const en::proto::GameThread& gt, ErBackend& backend, std::uint32_t marks, std::uint64_t now_us) noexcept {
  if (sheet_ != 2) return;  // no step with a talk, or its rows are not proved yet
  director_.heard(marks, backend.line_now(gt), now_us);
}

bool Trials::row(std::uint32_t id, trial::RowPlace& out) noexcept {
  if (backend_ == nullptr || gt_ == nullptr) return false;
  const auto line = backend_->line_place(*gt_, id);
  if (!line) return false;
  const auto number = [](const ErBackend::LinePlace::Number& n) { return trial::RowPlace::Number{n.at, n.is}; };
  out = {line->id, line->id_at, line->offset, line->offset_at, number(line->text), number(line->voice),
         number(line->text_f), number(line->voice_f)};
  return true;
}

bool Trials::last(trial::RowPlace& out) noexcept {
  if (backend_ == nullptr || gt_ == nullptr || backend_->lines_ready(*gt_) != ErBackend::LinesReady::Ready) return false;
  return row(backend_->last_line(), out);
}

void Trials::tell(en::gal::lodestar::TrialsFound& out) const {
  out.looks = looks_;
  out.stopped = api_.stopped() != 0;
  out.sheet = sheet_;
  out.sound = sound_;
  out.spans.clear();
  out.places.clear();
  out.lines.clear();
  out.turns.clear();
  out.switches.clear();
  for (const trial::Director::Stood& s : director_.stood()) {
    for (const std::uint32_t n : {s.mark, s.nth, s.place, s.from_ms, s.ms}) out.lines.push_back(n);
  }
  const auto told = director_.told();
  for (std::uint32_t i = 0; i < told.size(); ++i) {
    const auto& t = told[i];
    for (const std::uint32_t n :
         {static_cast<std::uint32_t>(t.what), spans_[i].mark, t.begun ? 1u : 0u, t.ended ? 1u : 0u,
          static_cast<std::uint32_t>(t.why), static_cast<std::uint32_t>(-t.refused), t.opened, t.lines, t.learned,
          t.begun_ms}) {
      out.spans.push_back(n);
    }
    for (const std::int32_t id : t.ids) {
      trial::Told p;
      if (out.places.size() == out.places.capacity() || api_.told(id, &p) == 0) continue;
      for (const std::uint32_t n : {i, static_cast<std::uint32_t>(p.place), static_cast<std::uint32_t>(p.end), p.open_ms,
                                    p.writes, p.looks, p.held, p.emptied, p.leaving_ms}) {
        out.places.push_back(n);
      }
    }
    trial::SwitchTold away;
    if (t.away >= 0 && out.switches.size() < out.switches.capacity() && api_.switch_told(t.away, &away) != 0) {
      for (const std::uint32_t n : {i, static_cast<std::uint32_t>(away.end), away.open_ms, away.leaving_ms, away.looks,
                                    away.writes, away.held, away.rested, away.covered, away.first_us}) {
        out.switches.push_back(n);
      }
    }
    trial::TurnTold p;
    if (t.turn < 0 || out.turns.size() == out.turns.capacity() || api_.turn_told(t.turn, &p) == 0) continue;
    for (const std::uint32_t n : {i, static_cast<std::uint32_t>(p.end), p.copies, p.open_ms, p.leaving_ms, p.looks,
                                  p.writes, p.farthest, p.aims}) {
      out.turns.push_back(n);
    }
    for (std::size_t c = 0; c < p.held.size(); ++c) {
      for (const std::uint32_t n : {p.held[c], p.at_rest[c], p.other[c]}) out.turns.push_back(n);
    }
  }
}

bool Trials::row_stands() const noexcept {
  for (const auto& t : director_.told()) {
    for (const std::int32_t id : t.ids) {
      trial::Told p;
      if (api_.told(id, &p) != 0 && p.place != trial::Place::Look && p.end == trial::End::Open && p.held > 0) return true;
    }
  }
  return false;
}

void Trials::leave() noexcept {
  api_.close_all();
  if (!answered_.load(std::memory_order_relaxed)) (void)pipe_.end();  // no process of ours outlives the round
  block::probe_change(false, api_.stopped() != 0);
  const std::lock_guard<std::mutex> lock(mutex_);
  tell(shared_);
}

en::gal::lodestar::TrialsFound Trials::found() const {
  const std::lock_guard<std::mutex> lock(mutex_);
  return shared_;
}

}  // namespace eldennet
