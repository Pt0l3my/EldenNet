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

// What both kinds of question begin with: whose talk, and the flags as they stand. False where its rules don't take it.
template <class Out>
bool begin(Out& out, const TalkWhose& whose, std::vector<std::pair<std::uint32_t, bool>> flags) {
  out.map = whose.map;
  out.entity = whose.entity;
  out.row = whose.row;
  if (out.map == 0 || (out.entity == 0 && out.row == 0) || out.row > std::numeric_limits<std::int32_t>::max()) {
    return false;
  }
  std::ranges::sort(flags);
  if (flags.size() > msg::kMostFlags) return false;
  for (std::size_t i = 0; i < flags.size(); ++i) {
    const auto& [flag, set] = flags[i];
    if (flag == 0 || (i > 0 && flags[i - 1].first == flag)) continue;
    (set ? out.on : out.off).push_back(flag);
  }
  return true;
}

// A question in the reader's words; none for one that its rules don't take, which would end the talk with it.
std::optional<msg::Question> message_of(const RowsQuestion& q, std::uint32_t id) {
  msg::Choices out;
  out.id = id;
  if (!begin(out, q.whose, q.flags)) return std::nullopt;
  return out;
}

std::optional<msg::Question> message_of(const TalkQuestion& q, std::uint32_t id) {
  msg::Lines out;
  out.id = id;
  if (q.chosen.size() > msg::kMostChosen || !begin(out, q.whose, q.flags)) return std::nullopt;
  for (const std::int64_t answer : q.chosen) {
    if (!std::in_range<std::int32_t>(answer)) return std::nullopt;
    out.chosen.push_back(static_cast<std::int32_t>(answer));
  }
  return out;
}

std::optional<msg::Question> message_of(const Wares::PictureAsk& q, std::uint32_t id) {
  static_assert(std::ranges::find(msg::kSmallSides, kWaresCell) != msg::kSmallSides.end());
  msg::Small out;
  out.id = id;
  out.number = q.icon;
  out.side = kWaresCell;
  return out;
}

std::optional<msg::Question> message_of(const WaresCensus::PicturedAsk& q, std::uint32_t id) {
  static_assert(kCensusRows <= msg::kMostPictured);
  msg::Pictured out;
  out.id = id;
  out.numbers = q.numbers;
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

// The goods to buy behind an entry: of what it opens the first of that kind, where all on the way to it holds. Another
// kind is for selling, or something else.
std::optional<ShopRows> goods_of(const msg::ChoicesFound::Row& row) noexcept {
  constexpr std::uint32_t kBuying = 22;  // the call's own number (LIKELY, QS83)
  for (const msg::ChoicesFound::Opens& o : row.opens) {
    if (o.kind != kBuying || !o.sure || o.first < 0 || o.last < o.first) continue;
    return ShopRows{row.answer, static_cast<std::uint32_t>(o.first), static_cast<std::uint32_t>(o.last)};
  }
  return std::nullopt;
}

// Whether it opens the page on which the player sells, where all on the way to that holds.
bool sells(const msg::ChoicesFound::Row& row) noexcept {
  constexpr std::uint32_t kSelling = 46;  // the call's own number (LIKELY, QS83)
  return std::ranges::any_of(row.opens, [](const auto& o) { return o.kind == kSelling && o.sure; });
}

core::TalkRow::Leads leads_of(const msg::ChoicesFound::Row& row) noexcept {
  using From = msg::ChoicesFound::Leads;
  using To = core::TalkRow::Leads;
  switch (row.leads) {
    case From::Lines:
    case From::List: return To::Talk;
    case From::Leaves:
    case From::Nothing: return To::Leave;  // the talk ends there: nothing to offer
    case From::Calls: return goods_of(row) ? To::Shop : sells(row) ? To::Sell : To::Other;
    case From::Unknown: break;
  }
  return To::Unknown;
}

// The entries that hold of the list that the talk begins with: of several, the first that has any.
RowsFound rows_of(msg::ChoicesFound& f) {
  RowsFound out;
  out.lists = static_cast<std::uint32_t>(f.lists.size());
  out.needs = std::move(f.needs);
  out.more = f.more;
  for (const msg::ChoicesFound::List& l : f.lists) {
    TalkList& to = out.every.emplace_back();
    to.mark = l.mark;
    to.box = l.box;
    to.first = l.first;
    to.words = l.words;
    for (const msg::ChoicesFound::Under& u : l.under) to.under.push_back({u.list, u.answer});
    for (const msg::ChoicesFound::Row& row : l.rows) {
      to.rows.push_back({row.answer, row.words, row.sure, leads_of(row)});
    }
  }
  for (msg::ChoicesFound::List& l : f.lists) {
    if (!l.first || l.box) continue;
    out.all = static_cast<std::uint32_t>(l.rows.size());
    out.asks.clear();
    out.mute = 0;
    for (msg::ChoicesFound::Row& row : l.rows) {
      for (const std::uint32_t ask : row.asks) {
        if (std::ranges::find(out.asks, ask) == out.asks.end()) out.asks.push_back(ask);
      }
      if (!row.sure) continue;
      if (row.words.empty()) {
        ++out.mute;
        continue;
      }
      out.rows.push_back({row.answer, std::move(row.words), leads_of(row)});
      if (const auto goods = goods_of(row); goods && out.rows.back().leads == core::TalkRow::Leads::Shop) {
        out.shops.push_back(*goods);
      }
    }
    if (!out.rows.empty()) break;
  }
  return out;
}

}  // namespace

TalkScripts::TalkScripts(ReaderProcess& process, std::string label, std::string game)
    : reader_(process, std::move(label), std::move(game), kOpenMs) {}

void TalkScripts::nothing(Asked asked) {
  switch (asked.of) {
    case Of::Lines: return heard_.push_back({asked.ref, std::nullopt});
    case Of::Rows: return heard_rows_.push_back({asked.ref, std::nullopt});
    case Of::Picture: return heard_pictures_.push_back({asked.ref, std::nullopt});
    case Of::Pictured: return heard_pictured_.push_back({asked.ref, std::nullopt});
  }
}

static_assert(TalkScripts::kPicturesAhead < msg::kMostWaiting);  // and room for one thing else behind them

void TalkScripts::forget() {
  for (const Asked& a : asked_) nothing(a);
  if (next_) nothing({Of::Lines, next_->ref});
  if (next_rows_) nothing({Of::Rows, next_rows_->ref});
  for (const Wares::PictureAsk& p : next_pictures_) nothing({Of::Picture, p.ref});
  if (next_pictured_) nothing({Of::Pictured, next_pictured_->ref});
  asked_.clear();
  next_.reset();
  next_rows_.reset();
  next_pictures_.clear();
  next_pictured_.reset();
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
  while (reader_.open() && ask_next(now_ms)) {
  }
}

// One question more, where the reader may have it now. True when another may go after it.
bool TalkScripts::ask_next(std::uint64_t now_ms) {
  if (!asked_.empty() && asked_.back().of != Of::Picture) return false;  // nothing goes behind it
  const bool pictures = !next_ && !next_rows_ && !next_pictures_.empty();
  if (pictures && asked_.size() >= kPicturesAhead) return false;
  if (!drew_ && now_ms - told_ms_ < kBetweenMs) return false;
  Asked now;
  std::optional<msg::Question> question;
  const auto put = [&](const auto& next, Of of) {
    now = {of, next.ref};
    question = message_of(next, reader_.next_id());
  };
  if (next_) {
    put(*std::exchange(next_, std::nullopt), Of::Lines);
  } else if (next_rows_) {
    put(*std::exchange(next_rows_, std::nullopt), Of::Rows);
  } else if (pictures) {
    put(next_pictures_.front(), Of::Picture);
    next_pictures_.pop_front();
  } else if (next_pictured_) {
    put(*std::exchange(next_pictured_, std::nullopt), Of::Pictured);
  } else {
    return false;
  }
  if (!question) {
    nothing(now);
    return true;
  }
  asked_.push_back(now);
  if (const ReaderTalk::Said said = reader_.ask(*question, kAnswerMs, now_ms); said.what == Said::What::Ended) {
    stopped(said, now_ms);
    return false;
  }
  return true;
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
  auto* choices = std::get_if<msg::ChoicesFound>(&said.answer);
  auto* drawn = std::get_if<msg::SmallDrawn>(&said.answer);
  const auto* pictured = std::get_if<msg::PicturedFound>(&said.answer);
  const Of of = asked_.empty() ? Of::Lines : asked_.front().of;
  const bool fits = !asked_.empty() && (fault != nullptr || (of == Of::Lines     ? found != nullptr
                                                             : of == Of::Rows    ? choices != nullptr
                                                             : of == Of::Picture ? drawn != nullptr
                                                                                 : pictured != nullptr));
  if (!fits) {
    stopped(reader_.refuse(now_ms), now_ms);
    return false;
  }
  const Asked asked = asked_.front();
  asked_.pop_front();
  drew_ = asked.of == Of::Picture;
  if (drew_) {
    told_ms_ = now_ms;
    HeardPicture h{asked.ref, std::nullopt};
    if (!pictures_) pictures_.emplace();
    pictures_->ms += said.ms;
    pictures_->most_ms = std::max(pictures_->most_ms, said.ms);
    if (drawn != nullptr && drawn->seen != 0) h.picture = WarePicture{drawn->width, drawn->height, std::move(drawn->pixels)};
    ++(h.picture ? pictures_->drawn : drawn != nullptr ? pictures_->blank : pictures_->missing);
    heard_pictures_.push_back(std::move(h));
    return true;
  }
  if (asked.of == Of::Pictured) {
    told_ms_ = now_ms;
    std::optional<std::uint32_t> n;
    if (pictured != nullptr) n = static_cast<std::uint32_t>(pictured->numbers.size());
    heard_pictured_.push_back({asked.ref, n});
    return true;
  }
  Note n;
  if (asked.of == Of::Rows) {
    n.what = What::Rows;
    n.ms = said.ms;
    told_ms_ = now_ms;
    HeardRows h{asked.ref, std::nullopt};
    if (fault != nullptr) {
      n.how = msg::to_string(fault->why);
    } else {
      n.how = choices->of == msg::LinesFound::Of::Talk     ? "talk"
              : choices->of == msg::LinesFound::Of::Silent ? "silent"
                                                           : "nobody";
      n.more = choices->more;
      n.needs = static_cast<std::uint32_t>(choices->needs.size());
      h.rows = rows_of(*choices);
    }
    notes_.push_back(n);
    heard_rows_.push_back(std::move(h));
    return true;
  }
  n.what = What::Road;
  n.ms = said.ms;
  told_ms_ = now_ms;
  Heard h{asked.ref, std::nullopt};
  if (fault != nullptr) {
    n.how = msg::to_string(fault->why);
  } else {
    n.how = word_of(*found);
    // Which kind of question it is that the reader can't answer; a flag's number stays out of the log.
    if (found->why == Why::Asks) n.asks = found->asks;
    n.more = found->more;
    if (!found->stays.empty()) {
      n.stays = found->stays;
      n.stays_again = found->stays == stays_;
      stays_ = found->stays;
    }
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
    case What::Rows: return "rows";
    case What::Stopped: return "stopped";
    case What::Closed: return "closed";
  }
  return "started";
}

std::vector<Line> lines_of(const TalkScripts::Note& n) {
  std::vector<Line> out;
  Line l("game_lines");
  l.word("what", "reader").word("does", to_string(n.what)).word("how", n.how).num("ms", n.ms);
  if (n.what == What::Road) {
    l.num("lines", n.lines).num("answers", n.answers).num("needs", n.needs);
    if (n.asks) l.num("asks", *n.asks);
    if (n.more) l.flag("more", true);
    if (!n.stays.empty()) l.num("stays", n.stays.size());
    if (n.stays_again) l.flag("again", true);
  }
  if (n.exit) l.hex("exit", *n.exit);
  out.push_back(l);
  if (n.stays_again) return out;
  for (const msg::LinesFound::Stay& s : n.stays) {
    Line stay("game_lines");
    stay.word("what", "stay").num("question", s.question).word("asked", word_of(s.how));
    if (s.with) stay.num("with", *s.with);
    stay.num("times", s.times);
    if (s.calling) stay.flag("calling", true);
    out.push_back(stay);
  }
  return out;
}

}  // namespace en::shell
