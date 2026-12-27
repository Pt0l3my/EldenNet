#include "en/shell/player_files.hpp"

#include <algorithm>

namespace en::shell {

namespace msg = dk::messages;
using Said = ReaderTalk::Said;

PlayerFiles::PlayerFiles(ReaderProcess& process, std::string label)
    : reader_(process, std::move(label), std::nullopt, kOpenMs) {}

void PlayerFiles::add(std::uint32_t ref, std::string bytes) {
  Told t;
  t.ref = ref;
  if (bytes.empty() || bytes.size() > kPlayerFileMost) {
    PlayerFile unread;
    unread.why = bytes.empty() ? msg::Outcome::Malformed : msg::Outcome::TooLarge;
    t.what = std::move(unread);
  } else if (waiting_.size() >= kMostWaiting) {
    t.what = std::string_view("full");
  } else {
    waiting_.push_back({ref, std::move(bytes)});
    return;
  }
  told_.push_back(std::move(t));
}

void PlayerFiles::drop(std::uint32_t ref) {
  const auto at = std::ranges::find(waiting_, ref, &Waiting::ref);
  if (at == waiting_.end()) return;
  if (begun_ && at == waiting_.begin()) {
    dropped_ = true;
  } else {
    waiting_.erase(at);
  }
}

void PlayerFiles::done(decltype(Told::what) what, std::uint64_t now_ms, std::optional<std::uint32_t> exit) {
  Told t;
  t.ref = waiting_.front().ref;
  t.what = std::move(what);
  t.ms = begun_ ? now_ms - since_ms_ : 0;
  served_ = served_ || begun_;
  t.exit = exit;
  t.dropped = dropped_;
  told_.push_back(std::move(t));
  waiting_.pop_front();
  begun_ = dropped_ = whole_ = false;
  file_ = {};
}

void PlayerFiles::stopped(const Said& said, std::uint64_t now_ms) {
  // It went while it had no file, after it had answered for one: what waits came since, and gets a process of its own.
  if (!begun_ && served_) return;
  if (!waiting_.empty()) done(said.why, now_ms, said.exit);
}

void PlayerFiles::close(std::uint64_t now_ms) {
  waiting_.clear();
  begun_ = dropped_ = whole_ = false;
  file_ = {};
  if (reader_.runs()) (void)reader_.close(now_ms);
}

void PlayerFiles::step(std::uint64_t now_ms) {
  read(now_ms);
  if (!reader_.runs()) {
    if (waiting_.empty()) return;
    served_ = false;
    if (const Said said = reader_.start(now_ms); said.what == Said::What::Ended) stopped(said, now_ms);
    return;
  }
  if (!reader_.open() || reader_.waits()) return;
  if (begun_ && dropped_) done(std::string_view("dropped"), now_ms);
  if (waiting_.empty()) {
    if (now_ms - told_ms_ >= kLingerMs) (void)reader_.close(now_ms);
    return;
  }
  send(now_ms);
}

void PlayerFiles::send(std::uint64_t now_ms) {
  std::string& bytes = waiting_.front().bytes;
  if (!begun_) {
    begun_ = true;
    since_ms_ = now_ms;
    total_ = static_cast<std::uint32_t>(bytes.size());
    sent_ = 0;
  }
  const std::uint32_t id = reader_.next_id();
  msg::Question question;
  if (whole_) {
    question = msg::FileSound{id, static_cast<std::uint32_t>(file_.samples.size() / 2)};
  } else {
    std::string piece = bytes.substr(sent_, msg::kMostAsked);
    const std::uint32_t from = std::exchange(sent_, sent_ + static_cast<std::uint32_t>(piece.size()));
    if (sent_ == total_) bytes = {};
    question = msg::File{id, total_, from, std::move(piece)};
  }
  if (const Said said = reader_.ask(question, kAnswerMs, now_ms); said.what == Said::What::Ended) stopped(said, now_ms);
}

void PlayerFiles::read(std::uint64_t now_ms) {
  for (;;) {
    Said said = reader_.read(now_ms);
    switch (said.what) {
      case Said::What::Nothing: return;
      case Said::What::Ended: return stopped(said, now_ms);
      case Said::What::Opened: told_ms_ = now_ms; break;
      case Said::What::Answer:
        told_ms_ = now_ms;
        if (!take(said.answer, now_ms)) return stopped(reader_.refuse(now_ms), now_ms);
        break;
    }
  }
}

bool PlayerFiles::take(msg::Answer& answer, std::uint64_t now_ms) {
  if (!begun_) return false;
  if (const auto* fault = std::get_if<msg::Fault>(&answer)) {
    done(msg::to_string(fault->why), now_ms);
    return true;
  }
  if (dropped_) return true;  // whatever it is; the next step leaves the file
  if (!whole_) {
    const auto* taken = std::get_if<msg::FileTaken>(&answer);
    if (taken == nullptr || taken->whole != (sent_ == total_)) return false;
    if (!taken->whole) return true;
    whole_ = true;
    file_.kind = taken->kind;
    file_.why = taken->why;
    file_.rate = taken->rate;
    file_.channels = taken->channels;
    file_.longer = taken->longer;
    file_.millis = static_cast<std::uint32_t>(std::uint64_t{1'000} * taken->total / kPlayerFileRate);
    samples_ = taken->total;
    file_.samples.reserve(std::size_t{2} * samples_);
  } else {
    const auto* sound = std::get_if<msg::SoundFound>(&answer);
    if (sound == nullptr || sound->rate != kPlayerFileRate || sound->total != samples_ || sound->sound.empty() ||
        file_.samples.size() + sound->sound.size() > std::size_t{2} * samples_) {
      return false;
    }
    file_.samples += sound->sound;
  }
  if (file_.samples.size() == std::size_t{2} * samples_) done(std::move(file_), now_ms);
  return true;
}

std::string_view to_string(PlayerFile::Kind kind) noexcept {
  using Kind = PlayerFile::Kind;
  switch (kind) {
    case Kind::Other: break;
    case Kind::Wav: return "wav";
    case Kind::Mp3: return "mp3";
    case Kind::Xwm: return "xwm";
    case Kind::Fuz: return "fuz";
    case Kind::Ogg: return "ogg";
  }
  return "other";
}

}  // namespace en::shell
