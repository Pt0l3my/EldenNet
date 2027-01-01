#include "en/shell/rows_read.hpp"

#include <algorithm>

namespace en::shell {

using proto::TalkAsk;
using proto::TalkTold;

namespace {

constexpr std::size_t kAsksWord = 48;  // a word of the log's

std::vector<TalkAsk> flags_asked(std::uint32_t ref, const std::vector<std::uint32_t>& ids) {
  std::vector<TalkAsk> out;
  for (const std::uint32_t id : ids) {
    if (out.empty() || out.back().ids.size() == proto::kTalkIds) out.push_back({ref, TalkAsk::Kind::Flags, {}});
    (void)out.back().ids.try_push_back(id);
  }
  return out;
}

}  // namespace

RowsReading::Met& RowsReading::met() {
  const auto at = std::ranges::find(people_, whose_, &Met::whose);
  if (at != people_.end()) {
    std::rotate(at, at + 1, people_.end());
  } else {
    if (people_.size() == kRowsPeople) people_.erase(people_.begin());
    people_.push_back({whose_, {}});
  }
  return people_.back();
}

void RowsReading::want(std::optional<proto::ChrHandle> body, const TalkWhose& whose, std::uint64_t now_ms) {
  if (body == body_ && (!body || whose == whose_)) return;
  body_ = body;
  whose_ = whose;
  (void)next_ref();
  step_ = Step::Idle;
  failed_ = 0;
  asks_.clear();
  awaiting_.clear();
  flags_.clear();
  question_.reset();
  rows_.reset();
  shops_.clear();
  sells_.clear();
  lists_.clear();
  known_ = given_ = changed_ = hurry_ = false;
  if (body_) begin(now_ms);
}

void RowsReading::begin(std::uint64_t now_ms) {
  since_ms_ = flags_ms_ = now_ms;
  questions_ = 0;
  read_flags(now_ms);
}

// The flags that aren't known yet, then the question; with none to read it goes at once.
void RowsReading::read_flags(std::uint64_t /*now_ms*/) {
  std::vector<std::uint32_t> ids;
  for (const std::uint32_t id : met().needs) {
    if (std::ranges::find(flags_, id, &std::pair<std::uint32_t, bool>::first) == flags_.end()) ids.push_back(id);
  }
  awaiting_.clear();
  asks_ = flags_asked(next_ref(), ids);
  step_ = Step::Flags;
  if (asks_.empty()) put_question();
}

void RowsReading::put_question() {
  step_ = Step::Asking;
  ++questions_;
  question_ = RowsQuestion{next_ref(), whose_, flags_};
}

std::optional<TalkAsk> RowsReading::ask() {
  if (asks_.empty()) return std::nullopt;
  TalkAsk next = asks_.front();
  asks_.erase(asks_.begin());
  awaiting_.push_back(next);
  return next;
}

void RowsReading::told(const TalkTold& told, std::uint64_t now_ms) {
  if (told.ref != ref_ || told.kind != TalkAsk::Kind::Flags || awaiting_.empty()) return;
  const bool look = step_ == Step::Look;
  if (!look && step_ != Step::Flags) return;
  const TalkAsk asked = awaiting_.front();
  awaiting_.erase(awaiting_.begin());
  if (told.got != TalkTold::Got::Read) return look ? rest(now_ms) : fail("flags", now_ms);
  auto& into = look ? seen_ : flags_;
  for (std::size_t i = 0; i < asked.ids.size(); ++i) into.emplace_back(asked.ids[i], (told.set >> i & 1u) != 0);
  if (!asks_.empty() || !awaiting_.empty()) return;
  if (!look) return put_question();
  if (seen_ == flags_) {
    as_of_ms_ = flags_ms_;
    return rest(now_ms);
  }
  flags_ = std::move(seen_);
  since_ms_ = now_ms;
  questions_ = 0;
  changed_ = true;
  put_question();
}

void RowsReading::found(std::uint32_t ref, std::optional<RowsFound> found, std::uint64_t now_ms) {
  if (ref != ref_ || step_ != Step::Asking) return;
  if (!found) return fail("failed", now_ms);
  std::vector<std::uint32_t>& needs = met().needs;
  bool fresh = false;
  for (const std::uint32_t id : found->needs) {
    if (needs.size() >= kMostTalkFlags || std::ranges::find(needs, id) != needs.end()) continue;
    needs.push_back(id);
    fresh = true;
  }
  if (fresh && questions_ < kRowsQuestions) return read_flags(now_ms);
  Note n;
  n.what = "known";
  n.lists = found->lists;
  n.all = found->all;
  n.held = static_cast<std::uint32_t>(found->rows.size());
  n.mute = found->mute;
  for (const std::uint32_t id : found->needs) {
    if (std::ranges::find(flags_, id, &std::pair<std::uint32_t, bool>::first) == flags_.end()) ++n.left;
  }
  for (const core::TalkRow& row : found->rows) ++n.leads[static_cast<std::size_t>(row.leads)];
  for (const std::uint32_t ask : found->asks) {
    const std::string one = std::to_string(ask);
    if (n.asks.size() + 1 + one.size() > kAsksWord) break;
    n.asks += (n.asks.empty() ? "" : "-") + one;
  }
  n.flags = static_cast<std::uint32_t>(flags_.size());
  n.questions = questions_;
  n.ms = static_cast<std::uint32_t>(now_ms - since_ms_);
  n.changed = changed_;
  n.more = found->more;
  notes_.push_back(n);
  known_ = true;
  failed_ = 0;
  shops_ = std::move(found->shops);
  sells_.clear();
  for (const core::TalkRow& row : found->rows) {
    if (row.leads == core::TalkRow::Leads::Sell) sells_.push_back(row.entry);
  }
  lists_ = std::move(found->every);
  whole_ = !found->more && n.left == 0;
  as_of_ms_ = flags_ms_;
  give(std::move(found->rows));
  rest(now_ms);
}

void RowsReading::give(std::vector<core::TalkRow> rows) {
  given_ = !rows.empty();
  rows_ = core::CoreInput::Rows{core::TalkRows{*body_, std::move(rows)}};
}

std::optional<RowsReading::Lists> RowsReading::lists(std::uint64_t now_ms) const {
  if (!known_) return std::nullopt;
  return Lists{lists_, whole_, flags_.empty() ? now_ms : as_of_ms_};
}

std::optional<ShopRows> RowsReading::shop_of(std::optional<std::int64_t> entry) const {
  const auto at = entry ? std::ranges::find(shops_, *entry, &ShopRows::entry) : shops_.begin();
  return at == shops_.end() ? std::nullopt : std::optional(*at);
}

bool RowsReading::sells(std::optional<std::int64_t> entry) const {
  return entry ? std::ranges::find(sells_, *entry) != sells_.end() : !sells_.empty();
}

void RowsReading::fail(std::string_view why, std::uint64_t now_ms) {
  Note n;
  n.what = why;
  n.flags = static_cast<std::uint32_t>(flags_.size());
  n.questions = questions_;
  n.ms = static_cast<std::uint32_t>(now_ms - since_ms_);
  n.changed = changed_;
  notes_.push_back(n);
  ++failed_;
  known_ = false;
  flags_.clear();
  shops_.clear();
  sells_.clear();
  lists_.clear();
  if (given_) give({});  // what was told before may hold no longer
  rest(now_ms);
}

void RowsReading::rest(std::uint64_t now_ms) {
  (void)next_ref();
  step_ = Step::Idle;
  asks_.clear();
  awaiting_.clear();
  question_.reset();
  changed_ = false;
  rested_ms_ = now_ms;
}

void RowsReading::tick(std::uint64_t now_ms) {
  if (!body_) return;
  if (step_ != Step::Idle) {
    if (now_ms - since_ms_ <= kTalkReadMs) return;
    return step_ == Step::Look ? rest(now_ms) : fail("late", now_ms);
  }
  if (!known_) {
    if (failed_ != 0 && failed_ < kRowsTries && now_ms - rested_ms_ >= kRowsAgainMs) begin(now_ms);
    return;
  }
  if (flags_.empty() || (!hurry_ && now_ms - rested_ms_ < kTalkLookMs)) return;
  hurry_ = false;
  since_ms_ = flags_ms_ = now_ms;
  seen_.clear();
  std::vector<std::uint32_t> ids;
  for (const auto& [id, on] : flags_) ids.push_back(id);
  awaiting_.clear();
  asks_ = flags_asked(next_ref(), ids);
  step_ = Step::Look;
}

}  // namespace en::shell
