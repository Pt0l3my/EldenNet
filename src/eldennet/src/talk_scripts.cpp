#include "en/shell/talk_scripts.hpp"

#include <algorithm>
#include <limits>
#include <variant>

namespace en::shell {

namespace msg = dk::messages;

namespace {

using What = TalkScripts::Note::What;
using Why = msg::LinesFound::Why;

// A question in the reader's words; none for one that its rules don't take, which would end the talk with it.
std::optional<msg::Question> message_of(const TalkQuestion& q, std::uint32_t id) {
  msg::Lines out;
  out.id = id;
  out.map = q.whose.map;
  out.entity = q.whose.entity;
  out.row = q.whose.row;
  if (out.map == 0 || (out.entity == 0 && out.row == 0) || out.row > std::numeric_limits<std::int32_t>::max()) {
    return std::nullopt;
  }
  std::vector<std::pair<std::uint32_t, bool>> flags = q.flags;
  std::ranges::sort(flags);
  if (flags.size() > msg::kMostFlags || q.chosen.size() > msg::kMostChosen) return std::nullopt;
  for (std::size_t i = 0; i < flags.size(); ++i) {
    const auto& [flag, set] = flags[i];
    if (flag == 0 || (i > 0 && flags[i - 1].first == flag)) continue;
    (set ? out.on : out.off).push_back(flag);
  }
  for (const std::int64_t answer : q.chosen) {
    if (!std::in_range<std::int32_t>(answer)) return std::nullopt;
    out.chosen.push_back(static_cast<std::int32_t>(answer));
  }
  return out;
}

// Whether a road is known to its halt: the choice, or where nothing more is said for now. At any other the script does
// what the reader can't tell, and the lines up to there hold.
bool known(Why why) noexcept {
  return why == Why::Over || why == Why::Again || why == Why::Round || why == Why::Waits || why == Why::Choice;
}

std::string_view word_of(const msg::LinesFound& f) noexcept {
  switch (f.of) {
    case msg::LinesFound::Of::Unknown: return "nobody";
    case msg::LinesFound::Of::Silent: return "silent";
    case msg::LinesFound::Of::Talk: break;
  }
  switch (f.why) {
    case Why::Over: return "over";
    case Why::Again: return "again";
    case Why::Round: return "round";
    case Why::Waits: return "waits";
    case Why::Asks: return "asks";
    case Why::Flag: return "flag";
    case Why::Unclear: return "unclear";
    case Why::Odd: return "odd";
    case Why::TooLong: return "too_long";
    case Why::Choice: return "choice";
  }
  return "odd";
}

TalkRoad road_of(msg::LinesFound& f) {
  TalkRoad out;
  out.known = f.of == msg::LinesFound::Of::Talk && known(f.why);
  out.lines = std::move(f.lines);
  for (msg::LinesFound::Offer& o : f.behind) {
    std::optional<std::uint32_t> text;
    if (o.text && *o.text > 0) text = static_cast<std::uint32_t>(*o.text);
    out.answers.push_back({o.answer, text, std::move(o.lines)});
  }
  out.needs = std::move(f.needs);
  return out;
}

}  // namespace

TalkScripts::TalkScripts(ReaderProcess& process, std::string label, std::string game)
    : process_(process), label_(std::move(label)), game_(std::move(game)) {}

void TalkScripts::forget() {
  in_.clear();
  if (asked_) heard_.push_back({*asked_, std::nullopt});
  if (next_) heard_.push_back({next_->ref, std::nullopt});
  asked_.reset();
  next_.reset();
}

void TalkScripts::stop(std::string_view why, std::uint64_t now_ms, bool for_good) {
  Note n;
  n.what = What::Stopped;
  n.how = why;
  n.ms = now_ms - started_ms_;
  n.exit = process_.end();
  notes_.push_back(n);
  state_ = for_good || starts_ >= kMostStarts ? State::Off : State::Stopped;
  stopped_ms_ = now_ms;
  forget();
}

void TalkScripts::start(std::uint64_t now_ms) {
  started_ms_ = now_ms;
  ++starts_;
  if (game_.empty()) return stop("no_game", now_ms, true);
  switch (process_.start()) {
    case ReaderProcess::Started::Yes: break;
    case ReaderProcess::Started::NoProgram: return stop("no_program", now_ms, true);
    case ReaderProcess::Started::No: return stop("no_start", now_ms);
  }
  Note n;
  n.how = "ok";
  notes_.push_back(n);
  state_ = State::Opening;
  asked_ms_ = now_ms;
  if (!process_.give(msg::bytes_of(msg::Question{msg::Open{game_}}))) stop("ended", now_ms);
}

void TalkScripts::step(bool wanted, std::uint64_t now_ms) {
  if (!wanted) {
    if (runs()) {
      Note n;
      n.what = What::Closed;
      n.how = "ok";
      n.ms = now_ms - started_ms_;
      n.exit = process_.end();
      notes_.push_back(n);
      state_ = State::Closed;
      if (starts_ > 0) --starts_;  // an ending of ours isn't counted
    }
    forget();
    return;
  }
  if (state_ == State::Closed || (state_ == State::Stopped && now_ms - stopped_ms_ >= kAgainMs)) start(now_ms);
  if (runs()) read(now_ms);
  if (state_ == State::Stopped || state_ == State::Off) return forget();  // nobody is there to ask
  if (state_ != State::Open || asked_ || !next_ || now_ms - told_ms_ < kBetweenMs) return;
  const TalkQuestion q = *std::exchange(next_, std::nullopt);
  id_ = id_ == 0xFFFF'FFFFu ? 1 : id_ + 1;
  const std::optional<msg::Question> question = message_of(q, id_);
  if (!question) {
    heard_.push_back({q.ref, std::nullopt});
    return;
  }
  asked_ = q.ref;
  asked_ms_ = now_ms;
  if (!process_.give(msg::bytes_of(*question))) stop("ended", now_ms);
}

void TalkScripts::read(std::uint64_t now_ms) {
  const bool more = process_.take(in_);
  std::size_t at = 0;
  for (;;) {
    NextAnswer next = next_answer(in_, at);
    if (next.got == NextAnswer::Got::Broken) return stop("broken", now_ms);
    if (next.got == NextAnswer::Got::Short) break;
    if (!take(next.answer, now_ms)) return;
  }
  in_.erase(0, at);
  if (!more) return stop("ended", now_ms);
  const bool waits = state_ == State::Opening || asked_.has_value();
  if (waits && now_ms - asked_ms_ >= (state_ == State::Opening ? kOpenMs : kAnswerMs)) stop("no_answer", now_ms);
}

bool TalkScripts::take(msg::Answer& answer, std::uint64_t now_ms) {
  const auto* fault = std::get_if<msg::Fault>(&answer);
  Note n;
  n.ms = now_ms - asked_ms_;
  if (state_ == State::Opening) {
    const auto* ready = std::get_if<msg::Ready>(&answer);
    if (fault != nullptr && fault->id == 0) {
      stop(msg::to_string(fault->why), now_ms, fault->why != msg::Outcome::Busy);
      return false;
    }
    if (ready == nullptr) {
      stop("broken", now_ms);
      return false;
    }
    if (ready->label != label_) {
      stop("release", now_ms, true);
      return false;
    }
    state_ = State::Open;
    n.what = What::Opened;
    n.how = "ok";
    notes_.push_back(n);
    return true;
  }
  auto* found = std::get_if<msg::LinesFound>(&answer);
  if (!asked_ || msg::id_of(answer) != id_ || (fault == nullptr && found == nullptr)) {
    stop("broken", now_ms);
    return false;
  }
  n.what = What::Road;
  told_ms_ = now_ms;
  Heard h{*std::exchange(asked_, std::nullopt), std::nullopt};
  if (fault != nullptr) {
    n.how = msg::to_string(fault->why);
  } else {
    n.how = word_of(*found);
    // Which kind of question it is that the reader can't answer; a flag's number stays out of the log.
    if (found->why == Why::Asks) n.asks = found->asks;
    n.more = found->more;
    h.road = road_of(*found);
    n.lines = static_cast<std::uint32_t>(h.road->lines.size());
    n.answers = static_cast<std::uint32_t>(h.road->answers.size());
    n.needs = static_cast<std::uint32_t>(h.road->needs.size());
  }
  notes_.push_back(n);
  heard_.push_back(std::move(h));
  return true;
}

std::string_view to_string(What what) noexcept {
  switch (what) {
    case What::Started: return "started";
    case What::Opened: return "opened";
    case What::Road: return "road";
    case What::Stopped: return "stopped";
    case What::Closed: return "closed";
  }
  return "started";
}

}  // namespace en::shell
