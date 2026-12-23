// The dashboard's side of the devkit's reader (devkit.hpp).
#include "en/shell/devkit.hpp"

#include <algorithm>
#include <array>
#include <utility>
#include <variant>

namespace en::shell {
namespace {

namespace msg = dk::messages;
using overlay::DevkitFault;
using Facts = overlay::DevkitFacts;

DevkitFault fault_of(msg::Outcome o) noexcept {
  switch (o) {
    case msg::Outcome::Ok: return DevkitFault::None;
    case msg::Outcome::NotFound: return DevkitFault::NotFound;
    case msg::Outcome::Busy: return DevkitFault::Busy;
    case msg::Outcome::Io: return DevkitFault::Io;
    case msg::Outcome::Malformed: return DevkitFault::Malformed;
    case msg::Outcome::Damaged: return DevkitFault::Damaged;
    case msg::Outcome::TooLarge: return DevkitFault::TooLarge;
    case msg::Outcome::Unsupported: return DevkitFault::Unsupported;
    case msg::Outcome::NoKey: return DevkitFault::NoKey;
    case msg::Outcome::NoOodle: return DevkitFault::NoOodle;
    case msg::Outcome::Stopped: return DevkitFault::Stopped;
    case msg::Outcome::Failed: return DevkitFault::Failed;
  }
  return DevkitFault::Failed;
}

std::string_view word_of(const msg::Question& q) noexcept {
  constexpr std::array<std::string_view, std::variant_size_v<msg::Question>> kWords = {"open", "check",  "maps",
                                                                                       "tile", "tables", "text"};
  return kWords[q.index()];
}

std::string_view word_of(Facts::Why w) noexcept {
  switch (w) {
    case Facts::Why::None: return "none";
    case Facts::Why::NoProgram: return "no_program";
    case Facts::Why::NoStart: return "no_start";
    case Facts::Why::NoGame: return "no_game";
    case Facts::Why::Release: return "release";
    case Facts::Why::Broken: return "broken";
    case Facts::Why::NoAnswer: return "no_answer";
    case Facts::Why::Ended: return "ended";
  }
  return "none";
}

}  // namespace

static_assert(msg::kParts == overlay::kDevkitParts);
static_assert(static_cast<int>(msg::Part::Model) == static_cast<int>(overlay::DevkitPart::Model));

Devkit::Devkit(ReaderProcess& process, std::string label, std::string game)
    : process_(process), label_(std::move(label)), game_(std::move(game)) {}

std::vector<Devkit::Note> Devkit::take_notes() { return std::exchange(notes_, {}); }

void Devkit::close(std::uint64_t now) {
  if (facts_.state == Facts::State::Opening || facts_.state == Facts::State::Open) {
    notes_.push_back({Note::What::Closed, {}, "ok", now - started_, process_.end()});
  }
  facts_ = {};
  waiting_.clear();
  in_.clear();
}

void Devkit::stop(Facts::Why why, std::uint64_t now) {
  const DevkitFault game = facts_.game;
  notes_.push_back({Note::What::Stopped, {}, word_of(why), now - started_, process_.end()});
  facts_ = {};
  facts_.state = Facts::State::Stopped;
  facts_.why = why;
  facts_.game = game;
  waiting_.clear();
  in_.clear();
}

void Devkit::start(std::uint64_t now) {
  started_ = now;
  facts_ = {};
  if (game_.empty()) {
    facts_.game = DevkitFault::NotFound;
    return stop(Facts::Why::NoGame, now);
  }
  switch (process_.start()) {
    case ReaderProcess::Started::Yes: break;
    case ReaderProcess::Started::NoProgram: return stop(Facts::Why::NoProgram, now);
    case ReaderProcess::Started::No: return stop(Facts::Why::NoStart, now);
  }
  notes_.push_back({Note::What::Started, {}, "ok", 0, {}});
  facts_.state = Facts::State::Opening;
  ask(msg::Open{game_}, now);
}

void Devkit::ask(msg::Question question, std::uint64_t now) {
  if (!process_.give(msg::bytes_of(question))) return stop(Facts::Why::Ended, now);
  if (waiting_.empty()) oldest_since_ = now;
  waiting_.push_back({std::move(question), now});
}

void Devkit::step(bool allowed, bool open, std::uint64_t now) {
  const bool again = std::exchange(again_, false);
  if (!allowed) {
    if (facts_.state != Facts::State::Closed) close(now);
    return;
  }
  if (open) open_until_ = now + kLingerMs;
  if (again && (facts_.state == Facts::State::Stopped || (facts_.state == Facts::State::Open && !facts_.checking))) {
    close(now);
  }
  switch (facts_.state) {
    case Facts::State::Stopped: return;
    case Facts::State::Closed:
      if (open) start(now);
      return;
    case Facts::State::Opening:
    case Facts::State::Open: break;
  }
  if (now >= open_until_) return close(now);
  read(now);
  if (facts_.state == Facts::State::Open && !facts_.checked && !facts_.checking) {  // the self-test comes first
    facts_.checking = true;
    const std::uint32_t id = next_id_;
    next_id_ = next_id_ == 0xffff'ffffu ? 1 : next_id_ + 1;
    ask(msg::Check{id}, now);
  }
}

void Devkit::read(std::uint64_t now) {
  const bool more = process_.take(in_);
  std::size_t at = 0;
  while (in_.size() - at >= msg::kLengthsBytes) {
    std::array<char, msg::kLengthsBytes> begin{};
    std::copy_n(in_.data() + at, begin.size(), begin.begin());
    const auto lengths = msg::answer_lengths(begin);
    if (!lengths) return stop(Facts::Why::Broken, now);
    if (in_.size() - at - begin.size() < lengths->head + lengths->body) break;
    at += begin.size();
    const std::string_view whole(in_);
    auto answer = msg::read_answer(whole.substr(at, lengths->head), whole.substr(at + lengths->head, lengths->body));
    at += lengths->head + lengths->body;
    if (!answer) return stop(Facts::Why::Broken, now);
    if (!take(*answer, now)) return;  // stopped
  }
  in_.erase(0, at);
  if (!more) return stop(Facts::Why::Ended, now);
  if (!waiting_.empty()) {
    const bool opening = std::holds_alternative<msg::Open>(waiting_.front().question);
    if (now - oldest_since_ >= (opening ? kOpenMs : kAnswerMs)) return stop(Facts::Why::NoAnswer, now);
  }
}

bool Devkit::take(msg::Answer& answer, std::uint64_t now) {
  const auto broken = [&] {
    stop(Facts::Why::Broken, now);
    return false;
  };
  if (waiting_.empty() || msg::id_of(answer) != msg::id_of(waiting_.front().question)) return broken();
  const msg::Question asked = std::move(waiting_.front().question);
  const std::uint64_t took = now - waiting_.front().at;
  waiting_.pop_front();
  oldest_since_ = now;
  const auto* fault = std::get_if<msg::Fault>(&answer);
  notes_.push_back({Note::What::Asked, word_of(asked), msg::to_string(fault != nullptr ? fault->why : msg::Outcome::Ok),
                    took, {}});
  if (std::holds_alternative<msg::Open>(asked)) {
    if (fault != nullptr) {
      facts_.game = fault_of(fault->why);
      stop(Facts::Why::NoGame, now);
      return false;
    }
    const auto* ready = std::get_if<msg::Ready>(&answer);
    if (ready == nullptr) return broken();
    if (ready->label != label_) {
      stop(Facts::Why::Release, now);
      return false;
    }
    facts_.state = Facts::State::Open;
    facts_.version = ready->game;
    facts_.archives = ready->archives;
    facts_.usable = ready->usable;
    facts_.oodle = fault_of(ready->oodle);
    facts_.lowered = ready->lowered;
    return true;
  }
  if (std::holds_alternative<msg::Check>(asked)) {
    facts_.checking = false;
    facts_.checked = true;
    if (fault != nullptr) {
      facts_.parts.fill(fault_of(fault->why));
      facts_.millis = 0;
      return true;
    }
    const auto* checked = std::get_if<msg::Checked>(&answer);
    if (checked == nullptr) return broken();
    std::transform(checked->parts.begin(), checked->parts.end(), facts_.parts.begin(), fault_of);
    facts_.millis = checked->millis;
    return true;
  }
  return broken();
}

}  // namespace en::shell
