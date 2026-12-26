#include "en/shell/talk_read.hpp"

#include <algorithm>
#include <span>

namespace en::shell {

using proto::TalkAsk;
using proto::TalkTold;

namespace {

std::vector<TalkAsk> asks_for(std::uint32_t ref, TalkAsk::Kind kind, std::span<const std::uint32_t> ids) {
  std::vector<TalkAsk> out;
  for (const std::uint32_t id : ids) {
    if (out.empty() || out.back().ids.size() == proto::kTalkIds) out.push_back({ref, kind, {}});
    (void)out.back().ids.try_push_back(id);
  }
  return out;
}

}  // namespace

void TalkReading::want(const std::optional<core::TalkWant>& want, const TalkWhose& whose, std::uint64_t now_ms) {
  if (want == want_ && (!want || whose == whose_)) return;
  want_ = want;
  whose_ = whose;
  ++ref_;
  step_ = Step::Idle;
  questions_ = 0;
  asks_.clear();
  awaiting_.clear();
  flags_.clear();
  question_.reset();
  road_ = {};
  words_.clear();
  lines_.reset();
  if (!want_) return;
  since_ms_ = now_ms;
  notes_.push_back({});
  if (needs_of_ != whose_) needs_.clear();
  needs_of_ = whose_;
  read_flags(needs_);
}

// The flags as they stand now, then the question; with none to read the question goes at once.
void TalkReading::read_flags(std::vector<std::uint32_t> ids) {
  flags_.clear();
  asks_ = asks_for(ref_, TalkAsk::Kind::Flags, ids);
  step_ = Step::Flags;
  if (asks_.empty()) put_question();
}

void TalkReading::put_question() {
  step_ = Step::Asking;
  ++questions_;
  question_ = TalkQuestion{ref_, whose_, flags_, want_->chosen};
}

std::optional<TalkQuestion> TalkReading::question() { return std::exchange(question_, std::nullopt); }

std::optional<TalkAsk> TalkReading::ask() {
  if (asks_.empty()) return std::nullopt;
  TalkAsk next = asks_.front();
  asks_.erase(asks_.begin());
  if (next.kind == TalkAsk::Kind::Flags) awaiting_.push_back(next);
  return next;
}

void TalkReading::road(std::uint32_t ref, std::optional<TalkRoad> road, std::uint64_t now_ms) {
  if (ref != ref_ || step_ != Step::Asking) return;
  if (!road) return end(Note::What::Unknown, now_ms, "failed");
  // Flags it asks about and hadn't been told: read them, and ask again; the second time what it doesn't know stays so.
  if (!road->needs.empty()) {
    for (const std::uint32_t id : road->needs) {
      if (needs_.size() < kMostTalkFlags && std::ranges::find(needs_, id) == needs_.end()) needs_.push_back(id);
    }
    if (questions_ < 2) {
      ++ref_;
      return read_flags(needs_);
    }
  }
  if (!road->known) road->answers.clear();
  if (road->lines.empty() && road->answers.empty()) return end(Note::What::Unknown, now_ms, "empty");
  road_ = std::move(*road);
  road_.lines.resize(std::min(road_.lines.size(), kMostTalkLines));
  road_.answers.resize(std::min(road_.answers.size(), kMostTalkAnswers));
  std::vector<std::uint32_t> rows = road_.lines, texts;
  for (TalkRoad::Answer& a : road_.answers) {
    a.lines.resize(std::min(a.lines.size(), kMostTalkLines));
    rows.insert(rows.end(), a.lines.begin(), a.lines.end());
    if (a.text) texts.push_back(*a.text);
  }
  const auto once = [](std::vector<std::uint32_t>& ids) {  // in their order, each once
    std::vector<std::uint32_t> out;
    for (const std::uint32_t id : ids) {
      if (std::ranges::find(out, id) == out.end()) out.push_back(id);
    }
    ids = std::move(out);
  };
  once(rows);
  once(texts);
  words_.clear();
  for (const std::uint32_t id : rows) words_.push_back({id, false, std::nullopt, {}});
  for (const std::uint32_t id : texts) words_.push_back({id, true, std::nullopt, {}});
  asks_ = asks_for(ref_, TalkAsk::Kind::Lines, rows);
  for (TalkAsk& a : asks_for(ref_, TalkAsk::Kind::Answers, texts)) asks_.push_back(std::move(a));
  step_ = Step::Words;
}

void TalkReading::told(const TalkTold& told, std::uint64_t now_ms) {
  if (told.ref != ref_) return;
  if (told.kind == TalkAsk::Kind::Flags) {
    if (step_ != Step::Flags || awaiting_.empty()) return;
    const TalkAsk asked = awaiting_.front();
    awaiting_.erase(awaiting_.begin());
    if (told.got != TalkTold::Got::Read) return end(Note::What::Unknown, now_ms, "flags");
    for (std::size_t i = 0; i < asked.ids.size(); ++i) flags_.emplace_back(asked.ids[i], (told.set >> i & 1u) != 0);
    if (asks_.empty() && awaiting_.empty()) put_question();
    return;
  }
  if (step_ != Step::Words) return;
  const bool answer = told.kind == TalkAsk::Kind::Answers;
  const auto w = std::ranges::find_if(words_, [&](const Word& x) { return x.id == told.id && x.answer == answer; });
  if (w == words_.end()) return;
  w->got = told.got;
  w->text = std::string(told.text.view());
  if (std::ranges::all_of(words_, [](const Word& x) { return x.got.has_value(); })) words_read(now_ms);
}

void TalkReading::words_read(std::uint64_t now_ms) {
  const auto word = [&](std::uint32_t id, bool answer) -> const Word& {
    return *std::ranges::find_if(words_, [&](const Word& x) { return x.id == id && x.answer == answer; });
  };
  // Up to the first line that can't be read; a row the game has no words for is said by nobody, and left out.
  bool whole = true;
  const auto of = [&](const std::vector<std::uint32_t>& rows) {
    std::vector<core::GameLine> out;
    whole = true;
    for (const std::uint32_t id : rows) {
      const Word& w = word(id, false);
      if (w.got == TalkTold::Got::Unread) {
        whole = false;
        break;
      }
      if (!w.text.empty()) out.push_back({id, w.text});
    }
    return out;
  };
  core::CoreInput::GameLines out;
  out.body = want_->body;
  out.talk = want_->talk;
  out.choices = static_cast<std::uint32_t>(want_->chosen.size());
  out.ahead = of(road_.lines);
  if (whole) {
    for (const TalkRoad::Answer& a : road_.answers) {
      out.answers.push_back({a.answer, a.text ? word(*a.text, true).text : std::string(), of(a.lines)});
    }
  }
  if (out.ahead.empty() && out.answers.empty()) return end(Note::What::Unknown, now_ms, "words");
  lines_ = std::move(out);
  end(Note::What::Known, now_ms);
}

void TalkReading::tick(std::uint64_t now_ms) {
  if (step_ != Step::Idle && now_ms - since_ms_ > kTalkReadMs) end(Note::What::Late, now_ms);
}

std::optional<core::CoreInput::GameLines> TalkReading::lines() { return std::exchange(lines_, std::nullopt); }

// The want is answered, or given up: what was on its way for it is let go, and nothing is asked until it changes.
void TalkReading::end(Note::What what, std::uint64_t now_ms, std::string_view why) {
  Note n;
  n.what = what;
  n.flags = static_cast<std::uint32_t>(flags_.size());
  n.lines = lines_ ? static_cast<std::uint32_t>(lines_->ahead.size()) : 0;
  n.answers = lines_ ? static_cast<std::uint32_t>(lines_->answers.size()) : 0;
  n.questions = questions_;
  n.ms = static_cast<std::uint32_t>(now_ms - since_ms_);
  n.why = why;
  notes_.push_back(n);
  ++ref_;
  step_ = Step::Idle;
  asks_.clear();
  awaiting_.clear();
  question_.reset();
  road_ = {};
  words_.clear();
}

std::string_view to_string(TalkReading::Note::What what) noexcept {
  switch (what) {
    case TalkReading::Note::What::Wanted: return "wanted";
    case TalkReading::Note::What::Known: return "known";
    case TalkReading::Note::What::Unknown: return "unknown";
    case TalkReading::Note::What::Late: return "late";
  }
  return "?";
}

}  // namespace en::shell
