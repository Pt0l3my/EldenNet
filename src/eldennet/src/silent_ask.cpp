#include "en/shell/silent_ask.hpp"

#include <utility>
#include <variant>

namespace en::shell {

namespace msg = dk::messages;

SilentAsk::SilentAsk(ReaderProcess& process, std::string label, std::string game)
    : talk_(process, std::move(label), std::move(game), kOpenMs) {}

void SilentAsk::end(State state, std::string_view why, std::uint64_t now_ms) {
  state_ = state;
  why_ = why;
  took_ms_ = asked_ms_ != 0 ? now_ms - asked_ms_ : 0;
  if (talk_.runs()) (void)talk_.close(now_ms);
}

void SilentAsk::hear(const ReaderTalk::Said& said, std::uint64_t now_ms) {
  using What = ReaderTalk::Said::What;
  switch (said.what) {
    case What::Nothing: return;
    case What::Opened: open_ms_ = said.ms; return;
    case What::Ended:
      if (said.for_good || starts_ == kStarts) return end(State::Failed, said.why, now_ms);
      again_ms_ = now_ms + kAgainMs;
      return;
    case What::Answer: break;
  }
  if (const auto* fault = std::get_if<msg::Fault>(&said.answer)) {
    return end(State::Failed, msg::to_string(fault->why), now_ms);
  }
  const auto* found = std::get_if<msg::SilenceFound>(&said.answer);
  if (found == nullptr) return hear(talk_.refuse(now_ms), now_ms);
  told_ = static_cast<std::uint32_t>(found->voices.size());
  for (const auto& v : found->voices) {  // the longest first
    const Sound one{static_cast<std::uint32_t>(v.voice), v.millis, v.where == msg::SilenceFound::Where::Own};
    if (longest_.number == 0) longest_ = one;
    if (shorter_.number == 0 && one.ms * 2 <= longest_.ms) shorter_ = one;
  }
  end(longest_.number != 0 ? State::Found : State::None, "", now_ms);
}

void SilentAsk::ask(std::uint64_t now_ms) {
  if (asked_ms_ == 0) asked_ms_ = now_ms;
  const msg::Silence question{talk_.next_id(), static_cast<std::int32_t>(voice_)};
  hear(talk_.ask(msg::Question{question}, kAnswerMs, now_ms), now_ms);
}

void SilentAsk::step(std::uint64_t now_ms) {
  if (over()) return;
  state_ = State::Asking;
  if (!talk_.runs()) {
    if (now_ms < again_ms_) return;
    ++starts_;
    return hear(talk_.start(now_ms), now_ms);
  }
  hear(talk_.read(now_ms), now_ms);
  if (voice_ != 0 && talk_.open() && !talk_.waits() && !over()) ask(now_ms);
}

void SilentAsk::close(std::uint64_t now_ms) {
  if (!over() && state_ != State::Nothing) end(State::Failed, "closed", now_ms);
}

}  // namespace en::shell
