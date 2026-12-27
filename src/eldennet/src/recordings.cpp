#include "en/shell/recordings.hpp"

#include <algorithm>
#include <variant>

namespace en::shell {

namespace msg = dk::messages;

namespace {

using What = Recordings::Note::What;
using Said = ReaderTalk::Said;

template <class... Fs>
struct Each : Fs... {
  using Fs::operator()...;
};

// One piece of a person's sayings: as many as a message takes.
constexpr std::uint32_t kPiece = static_cast<std::uint32_t>(msg::kMostSayings);

}  // namespace

Recordings::Recordings(ReaderProcess& process, ReaderProcess& files, std::string label, std::string game)
    : reader_(process, label, std::move(game), kOpenMs), files_(files, std::move(label)) {}

std::uint32_t Recordings::add(When when, decltype(Ask::of) of) {
  (void)next_ref();
  if (!off_.empty() || waiting_.size() >= kMostWaiting) {
    tell_why(refs_, off_.empty() ? std::string_view("full") : off_);
    return refs_;
  }
  // Behind the last one that is waited for as this is.
  const auto at = when == When::Idle ? waiting_.end()
                                     : std::ranges::find(waiting_, When::Idle, &Ask::when);
  waiting_.insert(at, Ask{refs_, when, of});
  return refs_;
}

std::uint32_t Recordings::who(When when) { return add(when, std::monostate{}); }
std::uint32_t Recordings::says(std::uint32_t key, When when) { return add(when, key); }
std::uint32_t Recordings::sound(Recording recording, When when) { return add(when, recording); }

std::uint32_t Recordings::file(std::string bytes) {
  files_.add(next_ref(), std::move(bytes));
  tell_files();
  return refs_;
}

std::optional<Recordings::Heard> Recordings::take_heard(std::uint32_t ref) {
  const auto at = std::ranges::find(heard_, ref, &Heard::ref);
  if (at == heard_.end()) return std::nullopt;
  Heard out = std::move(*at);
  heard_.erase(at);
  return out;
}

void Recordings::tell_why(std::uint32_t ref, std::string_view why) {
  Heard h;
  h.ref = ref;
  h.what = why;
  heard_.push_back(std::move(h));
}

void Recordings::tell_files() {
  for (PlayerFiles::Told& t : files_.take_told()) {
    Note n;
    n.what = What::File;
    n.ms = t.ms;
    n.exit = t.exit;
    Heard h;
    h.ref = t.ref;
    if (auto* file = std::get_if<PlayerFile>(&t.what)) {
      n.how = msg::to_string(file->why);
      n.kind = to_string(file->kind);
      n.count = file->millis;
      h.what = std::move(*file);
    } else {
      n.how = std::get<std::string_view>(t.what);
      h.what = n.how;
    }
    if (!t.dropped) heard_.push_back(std::move(h));
    notes_.push_back(n);
  }
}

void Recordings::drop(std::uint32_t ref) {
  files_.drop(ref);
  std::erase_if(waiting_, [ref](const Ask& a) { return a.ref == ref; });
  if (now_ && now_->ref == ref) now_->dropped = true;
}

void Recordings::again() noexcept {
  off_ = {};
  starts_ = 0;
  stopped_ = false;
}

void Recordings::stopped(const Said& said, std::uint64_t now_ms) {
  Note n;
  n.what = What::Stopped;
  n.how = said.why;
  n.ms = said.ms;
  n.exit = said.exit;
  notes_.push_back(n);
  stopped_ = true;
  stopped_ms_ = now_ms;
  if (said.for_good || starts_ >= kMostStarts) off_ = said.why;
  if (now_ && !now_->dropped) tell_why(now_->ref, said.why);
  now_.reset();
  for (const Ask& a : waiting_) tell_why(a.ref, said.why);
  waiting_.clear();
}

void Recordings::start(std::uint64_t now_ms) {
  ++starts_;
  looked_ = false;
  stopped_ = false;
  const Said said = reader_.start(now_ms);
  if (said.what == Said::What::Ended) return stopped(said, now_ms);
  Note n;
  n.how = "ok";
  notes_.push_back(n);
}

void Recordings::close(std::uint64_t now_ms) {
  files_.close(now_ms);
  now_.reset();
  waiting_.clear();
  if (!reader_.runs()) return;
  const Said said = reader_.close(now_ms);
  Note n;
  n.what = What::Closed;
  n.how = said.why;
  n.ms = said.ms;
  n.exit = said.exit;
  notes_.push_back(n);
}

void Recordings::step(bool may, std::uint64_t now_ms) {
  files_.step(now_ms);
  tell_files();
  read(now_ms);
  const auto next = [&] { return !waiting_.empty() && (may || waiting_.front().when == When::Soon); };
  if (!reader_.runs()) {
    if (next() && off_.empty() && (!stopped_ || now_ms - stopped_ms_ >= kAgainMs)) start(now_ms);
    return;
  }
  if (!reader_.open() || reader_.waits()) return;
  if (now_) {
    // Between two pieces of one answer. One that nobody waits for gives way here, and begins anew later.
    if (now_->dropped) {
      now_.reset();
    } else if (now_->when == When::Idle && (!may || (next() && waiting_.front().when == When::Soon))) {
      waiting_.insert(std::ranges::find(waiting_, When::Idle, &Ask::when), *now_);
      now_.reset();
    } else {
      return send(now_ms);
    }
  }
  if (waiting_.empty()) {
    if (now_ms - told_ms_ >= kLingerMs) close(now_ms);
    return;
  }
  if (!next()) return;
  now_ = waiting_.front();
  waiting_.pop_front();
  since_ms_ = now_ms;
  sayings_ = {};
  sound_ = {};
  send(now_ms);
}

void Recordings::send(std::uint64_t now_ms) {
  const std::uint32_t id = reader_.next_id();
  std::uint64_t within = kAnswerMs;
  const msg::Question question = std::visit(
      Each{[&](std::monostate) -> msg::Question {
             within = kWhoMs;
             return msg::Speakers{id};
           },
           [&](std::uint32_t key) -> msg::Question {
             if (!looked_) within = kWhoMs;
             return msg::Says{id, key, static_cast<std::uint32_t>(sayings_.all.size()), kPiece};
           },
           [&](const Recording& r) -> msg::Question {
             return msg::Sound{id, r.voice, r.which, static_cast<std::uint32_t>(sound_.samples.size() / 2)};
           }},
      now_->of);
  if (const Said said = reader_.ask(question, within, now_ms); said.what == Said::What::Ended) stopped(said, now_ms);
}

void Recordings::read(std::uint64_t now_ms) {
  for (;;) {
    Said said = reader_.read(now_ms);
    switch (said.what) {
      case Said::What::Nothing: return;
      case Said::What::Ended: return stopped(said, now_ms);
      case Said::What::Opened: {
        Note n;
        n.what = What::Opened;
        n.how = "ok";
        n.ms = said.ms;
        notes_.push_back(n);
        told_ms_ = now_ms;
        break;
      }
      case Said::What::Answer:
        told_ms_ = now_ms;
        if (!take(said.answer, now_ms)) return stopped(reader_.refuse(now_ms), now_ms);
        break;
    }
  }
}

void Recordings::done(std::string_view how, std::uint32_t count, decltype(Heard::what) what, std::uint64_t now_ms) {
  Note n;
  n.what = std::visit(Each{[](std::monostate) { return What::Who; }, [](std::uint32_t) { return What::Says; },
                           [](const Recording&) { return What::Sound; }},
                      now_->of);
  n.how = how;
  n.ms = now_ms - since_ms_;
  n.count = count;
  if (const auto* who = std::get_if<Speakers>(&what)) n.unread = who->unread;
  notes_.push_back(n);
  if (!now_->dropped) heard_.push_back({now_->ref, std::move(what)});
  now_.reset();
}

bool Recordings::take(msg::Answer& answer, std::uint64_t now_ms) {
  if (!now_) return false;
  if (const auto* fault = std::get_if<msg::Fault>(&answer)) {
    // An answer too: the reader works, and has not this one.
    starts_ = 0;
    const std::string_view why = msg::to_string(fault->why);
    done(why, 0, why, now_ms);
    return true;
  }
  const bool dropped = now_->dropped;
  const bool fits = std::visit(
      Each{[&](std::monostate) {
             auto* found = std::get_if<msg::SpeakersFound>(&answer);
             if (found == nullptr) return false;
             looked_ = true;
             Speakers out;
             out.unread = found->unread;
             out.more = found->more;
             out.all.reserve(found->speakers.size());
             for (auto& s : found->speakers) {
               out.all.push_back({s.key, std::move(s.rows), std::move(s.talks), s.recordings, s.fitting});
             }
             const auto count = static_cast<std::uint32_t>(out.all.size());
             done("ok", count, std::move(out), now_ms);
             return true;
           },
           [&](std::uint32_t key) {
             auto* found = std::get_if<msg::SaysFound>(&answer);
             if (found == nullptr) return false;
             looked_ = true;
             sayings_.key = key;
             const std::size_t had = sayings_.all.size();
             for (auto& s : found->sayings) {
               sayings_.all.push_back({{s.voice, s.which}, s.millis, s.sure, std::move(s.words), std::move(s.rows)});
             }
             const std::size_t has = sayings_.all.size();
             if (has > found->total) return false;
             // Pieces may be shorter than was asked for; one that holds nothing is the end, whatever the total says.
             if (has < found->total && has > had && !dropped) return true;
             done("ok", static_cast<std::uint32_t>(has), std::move(sayings_), now_ms);
             return true;
           },
           [&](const Recording& r) {
             auto* found = std::get_if<msg::SoundFound>(&answer);
             if (found == nullptr) return false;
             const bool begins = sound_.samples.empty();
             if (begins && found->rate == 0) {
               done("none", 0, std::string_view("none"), now_ms);
               return true;
             }
             if (!begins && found->rate != sound_.rate) return false;
             sound_.recording = r;
             sound_.rate = found->rate;
             sound_.samples += found->sound;
             const std::size_t has = sound_.samples.size() / 2;
             if (has > found->total || (found->sound.empty() && has < found->total)) return false;
             if (has < found->total && !dropped) return true;
             const std::uint64_t ms = std::uint64_t{1'000} * has / sound_.rate;
             done("ok", static_cast<std::uint32_t>(ms), std::move(sound_), now_ms);
             return true;
           }},
      now_->of);
  if (fits) starts_ = 0;
  return fits;
}

std::string_view to_string(What what) noexcept {
  switch (what) {
    case What::Started: return "started";
    case What::Opened: return "opened";
    case What::Who: return "who";
    case What::Says: return "says";
    case What::Sound: return "sound";
    case What::File: return "file";
    case What::Stopped: return "stopped";
    case What::Closed: return "closed";
  }
  return "started";
}

}  // namespace en::shell
