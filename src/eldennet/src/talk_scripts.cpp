#include "en/shell/talk_scripts.hpp"

#include <algorithm>
#include <limits>
#include <variant>

namespace en::shell {

namespace msg = dk::messages;

namespace {

using What = TalkScripts::Note::What;
using Said = ReaderTalk::Said;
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
    case Why::Elsewhere: return "elsewhere";
  }
  return "odd";
}

std::string_view word_of(msg::LinesFound::Stay::How how) noexcept {
  using How = msg::LinesFound::Stay::How;
  switch (how) {
    case How::Otherwise: return "otherwise";
    case How::Same: return "same";
    case How::NotSame: return "not";
    case How::Above: return "above";
    case How::AtLeast: return "at_least";
    case How::Below: return "below";
    case How::AtMost: return "at_most";
    case How::Bare: return "bare";
  }
  return "otherwise";
}

std::string stays_of(const msg::LinesFound& f) {
  std::string out;
  for (const msg::LinesFound::Stay& s : f.stays) {
    if (!out.empty()) out += ',';
    if (s.calling) out += 'c';
    out += std::to_string(s.question) + ':' + std::string(word_of(s.how)) + ':';
    out += s.with ? std::to_string(*s.with) : "-";
    out += ':' + std::to_string(s.times);
  }
  return out;
}

TalkRoad road_of(msg::LinesFound& f) {
  TalkRoad out;
  out.known = f.of == msg::LinesFound::Of::Talk && known(f.why);
  out.ends = out.known && (f.why == Why::Over || f.why == Why::Again) && !f.more;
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
    : reader_(process, std::move(label), std::move(game), kOpenMs) {}

void TalkScripts::forget() {
  if (asked_) heard_.push_back({*asked_, std::nullopt});
  if (next_) heard_.push_back({next_->ref, std::nullopt});
  asked_.reset();
  next_.reset();
}

void TalkScripts::stopped(const ReaderTalk::Said& said, std::uint64_t now_ms) {
  Note n;
  n.what = What::Stopped;
  n.how = said.why;
  n.ms = said.ms;
  n.exit = said.exit;
  notes_.push_back(n);
  off_ = said.for_good || starts_ >= kMostStarts;
  stopped_ = true;
  stopped_ms_ = now_ms;
  forget();
}

void TalkScripts::start(std::uint64_t now_ms) {
  ++starts_;
  stopped_ = false;
  const ReaderTalk::Said said = reader_.start(now_ms);
  // A program that isn't there, or didn't come up, never started.
  if (said.what == Said::What::Ended) return stopped(said, now_ms);
  Note n;
  n.how = "ok";
  notes_.push_back(n);
}

void TalkScripts::step(bool wanted, std::uint64_t now_ms) {
  if (!wanted) {
    if (reader_.runs()) {
      const ReaderTalk::Said said = reader_.close(now_ms);
      Note n;
      n.what = What::Closed;
      n.how = said.why;
      n.ms = said.ms;
      n.exit = said.exit;
      notes_.push_back(n);
      if (starts_ > 0) --starts_;  // an ending of ours isn't counted
    }
    forget();
    return;
  }
  if (!off_ && !reader_.runs() && (!stopped_ || now_ms - stopped_ms_ >= kAgainMs)) start(now_ms);
  read(now_ms);
  if (!reader_.runs()) return forget();  // nobody is there to ask
  if (!reader_.open() || asked_ || !next_ || now_ms - told_ms_ < kBetweenMs) return;
  const TalkQuestion q = *std::exchange(next_, std::nullopt);
  const std::optional<msg::Question> question = message_of(q, reader_.next_id());
  if (!question) {
    heard_.push_back({q.ref, std::nullopt});
    return;
  }
  asked_ = q.ref;
  if (const ReaderTalk::Said said = reader_.ask(*question, kAnswerMs, now_ms); said.what == Said::What::Ended) {
    stopped(said, now_ms);
  }
}

void TalkScripts::read(std::uint64_t now_ms) {
  for (;;) {
    ReaderTalk::Said said = reader_.read(now_ms);
    switch (said.what) {
      case Said::What::Nothing: return;
      case Said::What::Ended: return stopped(said, now_ms);
      case Said::What::Opened: {
        Note n;
        n.what = What::Opened;
        n.how = "ok";
        n.ms = said.ms;
        notes_.push_back(n);
        break;
      }
      case Said::What::Answer:
        if (!take(said, now_ms)) return;
        break;
    }
  }
}

bool TalkScripts::take(ReaderTalk::Said& said, std::uint64_t now_ms) {
  const auto* fault = std::get_if<msg::Fault>(&said.answer);
  auto* found = std::get_if<msg::LinesFound>(&said.answer);
  if (!asked_ || (fault == nullptr && found == nullptr)) {
    stopped(reader_.refuse(now_ms), now_ms);
    return false;
  }
  Note n;
  n.what = What::Road;
  n.ms = said.ms;
  told_ms_ = now_ms;
  Heard h{*std::exchange(asked_, std::nullopt), std::nullopt};
  if (fault != nullptr) {
    n.how = msg::to_string(fault->why);
  } else {
    n.how = word_of(*found);
    // Which kind of question it is that the reader can't answer; a flag's number stays out of the log.
    if (found->why == Why::Asks) n.asks = found->asks;
    n.more = found->more;
    n.stays = stays_of(*found);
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
