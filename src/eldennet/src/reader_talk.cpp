#include "en/shell/reader_talk.hpp"

#include <utility>
#include <variant>

namespace en::shell {

namespace msg = dk::messages;
using Said = ReaderTalk::Said;

ReaderTalk::ReaderTalk(ReaderProcess& process, std::string label, std::optional<std::string> game,
                       std::uint64_t open_ms)
    : process_(process), label_(std::move(label)), game_(std::move(game)), open_ms_(open_ms) {}

Said ReaderTalk::over(std::string_view why, std::uint64_t now_ms, bool for_good) {
  Said out;
  out.what = Said::What::Ended;
  out.why = why;
  out.ms = now_ms - started_ms_;
  out.for_good = for_good;
  out.exit = process_.end();
  state_ = State::Closed;
  asked_ = 0;
  in_.clear();
  return out;
}

Said ReaderTalk::start(std::uint64_t now_ms) {
  started_ms_ = now_ms;
  if (game_ && game_->empty()) return over("no_game", now_ms, true);
  switch (process_.start()) {
    case ReaderProcess::Started::Yes: break;
    case ReaderProcess::Started::NoProgram: return over("no_program", now_ms, true);
    case ReaderProcess::Started::No: return over("no_start", now_ms);
  }
  state_ = State::Opening;
  asked_ms_ = now_ms;
  within_ms_ = open_ms_;
  const msg::Question first = game_ ? msg::Question{msg::Open{*game_}} : msg::Question{msg::NoGame{}};
  if (!process_.give(msg::bytes_of(first))) return over("ended", now_ms);
  return {};
}

std::uint32_t ReaderTalk::next_id() noexcept {
  id_ = id_ == 0xFFFF'FFFFu ? 1 : id_ + 1;
  return id_;
}

Said ReaderTalk::ask(const msg::Question& question, std::uint64_t within_ms, std::uint64_t now_ms) {
  asked_ = msg::id_of(question);
  asked_ms_ = now_ms;
  within_ms_ = within_ms;
  if (!process_.give(msg::bytes_of(question))) return over("ended", now_ms);
  return {};
}

Said ReaderTalk::opened(const msg::Answer& answer, std::uint64_t now_ms) {
  if (const auto* fault = std::get_if<msg::Fault>(&answer); fault != nullptr && fault->id == 0) {
    return over(msg::to_string(fault->why), now_ms, fault->why != msg::Outcome::Busy);
  }
  const auto* ready = std::get_if<msg::Ready>(&answer);
  if (ready == nullptr) return over("broken", now_ms);
  if (ready->label != label_) return over("release", now_ms, true);
  state_ = State::Open;
  Said out;
  out.what = Said::What::Opened;
  out.ms = now_ms - asked_ms_;
  return out;
}

Said ReaderTalk::read(std::uint64_t now_ms) {
  if (state_ == State::Closed) return {};
  const bool more = process_.take(in_);
  std::size_t at = 0;
  NextAnswer next = next_answer(in_, at);
  if (next.got == NextAnswer::Got::Broken) return over("broken", now_ms);
  if (next.got == NextAnswer::Got::Whole) {
    in_.erase(0, at);
    if (state_ == State::Opening) return opened(next.answer, now_ms);
    if (asked_ == 0 || msg::id_of(next.answer) != asked_) return over("broken", now_ms);
    asked_ = 0;
    Said out;
    out.what = Said::What::Answer;
    out.ms = now_ms - asked_ms_;
    out.answer = std::move(next.answer);
    return out;
  }
  if (!more) return over("ended", now_ms);
  if ((state_ == State::Opening || asked_ != 0) && now_ms - asked_ms_ >= within_ms_) return over("no_answer", now_ms);
  return {};
}

}  // namespace en::shell
