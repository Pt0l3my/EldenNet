#include "en/voice/voices.hpp"

#include <algorithm>
#include <utility>

namespace en::voice {

using At = proto::SpeechState::At;
using What = proto::SpeechOrder::What;

namespace {

std::uint32_t ms_of(double seconds) { return static_cast<std::uint32_t>(std::max(0.0, seconds) * 1000.0 + 0.5); }

}  // namespace

Voices::Voices(std::shared_ptr<llm::TransportFactory> transport, std::shared_ptr<llm::Clock> clock)
    : speech_(std::move(transport), std::move(clock)), mixer_(std::make_shared<Mixer>()), output_(mixer_) {}

void Voices::tell_voiced() {
  now_.voiced.clear();
  if (!cast_.on || cast_.server.base.empty() || resting()) return;
  const bool all = cast_.everyone || !cast_.everyone_voice.empty();
  for (const std::string& p : cast_.people) {
    // The player has the voice they chose for themself (O277), and none that is anybody's.
    if ((all && p != proto::kPlayerVoice) || cast_.samples.contains(p)) now_.voiced.push_back(p);
  }
}

void Voices::use(Cast cast) {
  cast_ = std::move(cast);
  for (Speaker& s : speakers_) silence(s);
  for (Piece& p : pieces_) {  // the core still holds their numbers, until it forgets them
    if (p.state.at != At::Done) p.state.at = At::Failed;
    p.job = 0;
    p.sound = {};
  }
  if (trial_.at == Trial::At::Running) {
    trial_asked_.fault = Fault::Stopped;
    trial_ = {Trial::At::Done, std::move(trial_.persona), trial_asked_, OutputState::Idle};
    trial_job_ = 0;
  }
  failures_ = 0;
  rest_until_ = 0;
  mixer_->volume(cast_.volume);
  speech_.use(cast_.server);
  tell_voiced();
}

void Voices::learn(std::map<std::string, std::shared_ptr<const Sample>, std::less<>> samples) {
  cast_.samples = std::move(samples);  // who has a voice now: the next poll() tells
}

Voices::Speaker& Voices::speaker(proto::SpeechId voice) {
  const auto it = std::find_if(speakers_.begin(), speakers_.end(), [&](const Speaker& s) { return s.voice == voice; });
  if (it != speakers_.end()) return *it;
  Speaker s;
  s.voice = voice;
  s.channel = ++channels_;
  speakers_.push_back(std::move(s));
  return speakers_.back();
}

Voices::Piece* Voices::piece(proto::SpeechId id) {
  const auto it = std::find_if(pieces_.begin(), pieces_.end(), [&](const Piece& p) { return p.state.id == id; });
  return it == pieces_.end() ? nullptr : &*it;
}

Line Voices::line_of(const std::string& persona, std::string text) const {
  Line l;
  l.text = std::move(text);
  if (persona == proto::kPlayerVoice) {
    l.called = "Tarnished";
  } else if (const auto who = called_.find(persona); who != called_.end()) {
    l.called = who->second;
  } else {
    l.called = persona;
  }
  if (const auto it = cast_.samples.find(persona); it != cast_.samples.end()) {
    l.sample = it->second;
  } else {
    l.sample = cast_.everyone;
    l.voice = cast_.everyone_voice;
  }
  return l;
}

SpeechNote Voices::note_of(const Line& l) const {
  SpeechNote n;
  n.letters = l.text.size();
  if (l.sample) {
    n.of = l.sample == cast_.everyone ? Of::Everyone : l.sample->from_game ? Of::Game : Of::File;
    n.sample_ms = l.sample->length_ms;
    n.sample = l.sample->id;
  } else if (!l.voice.empty()) {
    n.of = Of::Named;
  }
  return n;
}

void Voices::silence(Speaker& s) {
  mixer_->stop(s.channel);
  s.channel = ++channels_;  // what fades takes no more
  s.placed = false;
  for (const proto::SpeechId id : std::exchange(s.given, {})) {
    if (Piece* p = piece(id); p != nullptr && p->state.at != At::Done) {
      p->state.at = At::Ready;
      p->state.heard_ms = 0;
    }
  }
}

// Its words went by without it, or the talk was over: the log says so, for nothing else would (WHY§2062, WHY§2075).
void Voices::let_go(Piece& p) {
  if (p.job == 0) return;
  const bool with_server = speech_.drop(std::exchange(p.job, 0));
  const auto since = [&](std::uint64_t t) {
    return static_cast<std::uint32_t>(std::min<std::uint64_t>(ms_ - std::min(ms_, t), 3'600'000));
  };
  SpeechNote note = p.asked;
  note.fault = Fault::Stopped;
  note.took_ms = since(p.since_ms);
  if (with_server) {
    note.alone_ms = since(std::max(p.since_ms, last_made_ms_));  // it has one of ours at a time
    note.behind = std::exchange(let_go_, true);
    last_made_ms_ = ms_;                                         // and from now on the next one
  }
  notes_.push_back(std::move(note));
}

void Voices::take(std::span<const proto::SpeechOrder> orders) {
  for (const proto::SpeechOrder& o : orders) {
    switch (o.what) {
      case What::Make: {
        speaker(o.voice).body = o.body;
        Piece p;
        p.state.id = o.id;
        p.voice = o.voice;
        Line line = line_of(o.persona, as_said(to_say(o.text), cast_.names));
        line.unasked = o.unasked;
        p.asked = note_of(line);
        if (!line.text.empty() && cast_.on && !cast_.server.base.empty()) p.job = speech_.ask(line);
        if (p.job != 0) p.line = std::move(line);
        p.since_ms = ms_;
        if (p.job == 0) p.state.at = At::Failed;  // nothing to say, or nobody to say it
        pieces_.push_back(std::move(p));
        break;
      }
      case What::Play: {
        Piece* p = piece(o.id);
        if (p == nullptr || p->state.at != At::Ready) break;
        Speaker& s = speaker(o.voice);
        mixer_->add(s.channel, p->sound, s.given.empty() ? 0 : kPauseMs);
        s.given.push_back(o.id);
        output_.wake();
        break;
      }
      case What::Drop: {
        Piece* p = piece(o.id);
        if (p == nullptr) break;
        let_go(*p);
        p->line = {};
        p->sound = {};
        p->dropped = true;
        break;
      }
      case What::Stop:
        silence(speaker(o.voice));
        break;
      case What::Forget: {
        for (Piece& p : pieces_) {
          if (p.voice == o.voice) let_go(p);
        }
        std::erase_if(pieces_, [&](const Piece& p) { return p.voice == o.voice; });
        for (Speaker& s : speakers_) {
          if (s.voice == o.voice) mixer_->stop(s.channel);
        }
        std::erase_if(speakers_, [&](const Speaker& s) { return s.voice == o.voice; });
        break;
      }
    }
  }
}

void Voices::forget_all() {
  for (const Piece& p : pieces_) {
    if (p.job != 0) speech_.drop(p.job);
  }
  for (const Speaker& s : speakers_) mixer_->stop(s.channel);
  pieces_.clear();
  speakers_.clear();
}

std::string_view of_name(Of of) noexcept {
  switch (of) {
    case Of::Any: return "any";
    case Of::File: return "file";
    case Of::Game: return "game";
    case Of::Everyone: return "everyone";
    case Of::Named: return "named";
  }
  return "any";
}

// Whether a sentence's sound is far longer than anybody would take over it: some models run on when they miss the
// sentence's end (WHY§1878), and a minute of breath under one line is worse than the line alone.
bool ran_on(std::uint32_t length_ms, std::size_t letters) noexcept {
  return length_ms > Voices::kLongestMs + Voices::kLetterMs * static_cast<std::uint64_t>(letters);
}

std::optional<bool> ran_past(const SpeechNote& note) noexcept {
  // By a speech server's own sheet of 10,693 sentences: 42 took longer than a second and a half and half their sound's
  // length, and most of those had been made anew (WHY§2075).
  const auto late = [&](std::uint64_t length_ms) { return note.alone_ms > 1'500 + length_ms / 2; };
  if (note.again) return std::nullopt;
  if (note.behind && late(note.fault == Fault::None ? note.length_ms : note.letters * 60)) return std::nullopt;
  switch (note.fault) {
    case Fault::None: return late(note.length_ms);
    case Fault::NoSound:
    case Fault::TooLarge:
    case Fault::Server: return true;
    case Fault::Stopped: return late(note.letters * 60) ? std::optional(true) : std::nullopt;
    default: return std::nullopt;
  }
}

// Whether the same sentence may well come out at another try: a speech model draws lots at each (WHY§2062). Where the
// server broke down over it (Fault::Server), Client::speak has asked twice already, or it took seconds to.
bool chance(Fault fault) noexcept { return fault == Fault::NoSound || fault == Fault::TooLarge; }

// A sentence refused for its own sake (one without sound, say) doesn't count against the server.
void Voices::judge(Fault fault) {
  if (fault == Fault::None) {
    failures_ = 0;
    return;
  }
  if (fault == Fault::NoSound || fault == Fault::TooLarge || fault == Fault::Stopped) return;
  if (++failures_ < kFailures) return;
  failures_ = 0;
  rest_until_ = ms_ + kRestMs;
}

void Voices::took(Made& made) {
  last_made_ms_ = ms_;
  const bool behind = std::exchange(let_go_, false);
  const auto told = [&](SpeechNote note) {
    note.fault = made.reply.fault;
    note.status = made.reply.status;
    note.took_ms = static_cast<std::uint32_t>(made.reply.took.count());
    note.alone_ms = note.took_ms;  // asked of the server once those before it had come
    note.behind = behind;
    note.length_ms = ms_of(made.reply.sound.seconds());
    if (note.fault == Fault::None && ran_on(note.length_ms, note.letters)) note.fault = Fault::TooLarge;
    return note;
  };
  SpeechNote note;
  if (made.job == trial_job_ && trial_job_ != 0) {
    trial_job_ = 0;
    note = told(trial_asked_);
    trial_.at = Trial::At::Done;
    trial_.note = note;
    if (note.fault == Fault::None) {
      mixer_->add(++channels_, std::move(made.reply.sound));
      mixer_->close(channels_);
      output_.wake();
      rest_until_ = 0;  // it answers again
    }
  } else {
    const auto it = std::find_if(pieces_.begin(), pieces_.end(), [&](const Piece& p) { return p.job == made.job; });
    if (it == pieces_.end()) return;
    it->job = 0;
    note = told(it->asked);
    Line line = std::exchange(it->line, {});
    if (note.fault == Fault::None) {
      it->state.at = At::Ready;
      it->state.length_ms = note.length_ms;
      it->sound = std::move(made.reply.sound);
    } else {
      if (chance(note.fault) && !line.text.empty()) it->job = speech_.ask(std::move(line), true);
      it->asked.again = it->job != 0;
      if (it->job == 0) it->state.at = At::Failed;
    }
    if (it->job == 0) judge(note.fault);  // one bad sentence counts once
  }
  notes_.push_back(note);
}

bool Voices::poll(std::uint64_t ms) {
  ms_ = ms;
  for (Made& m : speech_.take()) took(m);
  if (rest_until_ != 0 && ms >= rest_until_) rest_until_ = 0;
  for (const VoiceState& v : mixer_->states()) {
    const auto s =
        std::find_if(speakers_.begin(), speakers_.end(), [&](const Speaker& k) { return k.channel == v.voice; });
    if (s == speakers_.end()) continue;
    double before = 0;  // what of it sounded in the sentences that are over
    for (std::size_t i = 0; i < s->given.size(); ++i) {
      Piece* p = piece(s->given[i]);
      if (p == nullptr) continue;
      if (i < v.sounds) {
        before += p->sound.seconds();
        p->state.at = At::Done;
        p->state.heard_ms = p->state.length_ms;
      } else if (i == v.sounds) {
        p->state.at = At::Playing;
        p->state.heard_ms = std::min(p->state.length_ms, ms_of(v.heard_s - before));
      }
    }
  }
  if (trial_.at == Trial::At::Done && trial_.note.fault == Fault::None) trial_.output = output_.state();
  proto::SpeechNow was = std::move(now_);
  now_ = {};
  tell_voiced();
  for (const Piece& p : pieces_) {
    if (!p.dropped) now_.lines.push_back(p.state);
  }
  return !(now_ == was);
}

void Voices::place(const Ear& ear, const std::function<std::optional<std::array<float, 3>>(proto::ChrHandle)>& where) {
  mixer_->listen(ear);
  for (Speaker& s : speakers_) {
    if (s.given.empty()) continue;
    const std::optional<std::array<float, 3>> at = where(s.body);
    if (at || !s.placed) mixer_->place(s.channel, at);
    s.placed = s.placed || at.has_value();
  }
}

void Voices::try_it(std::string_view text, std::string_view persona) {
  if (trial_.at == Trial::At::Running) return;
  std::string say = as_said(to_say(text), cast_.names);
  trial_ = {};
  trial_.persona = persona;
  Line l = line_of(std::string(persona), std::move(say));
  if (persona.empty() && !l.sample && l.voice.empty() && !cast_.samples.empty()) l.sample = cast_.samples.begin()->second;
  trial_asked_ = note_of(l);
  trial_job_ = cast_.server.base.empty() ? 0 : speech_.ask(std::move(l));
  trial_.at = trial_job_ == 0 ? Trial::At::Done : Trial::At::Running;
  if (trial_job_ == 0) {
    trial_.note = trial_asked_;
    trial_.note.fault = Fault::Address;
  }
}

void Voices::play(Sound sound) {
  if (played_ != 0) mixer_->stop(played_);
  played_ = ++channels_;
  mixer_->add(played_, std::move(sound));
  mixer_->close(played_);
  output_.wake();
}

std::vector<SpeechNote> Voices::notes() { return std::exchange(notes_, {}); }

}  // namespace en::voice
