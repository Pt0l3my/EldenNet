// The proof of the talk's words by EldenNet's own reader (lodestar_trial.hpp's WordsProof): the lines spoken while a job
// runs are kept in memory, and once the sheet and the texts have passed their proof each is looked up once. Counts
// alone leave this file: no number of a line or a text, and no word of one.
#include <algorithm>

#include "en/gal/backend.hpp"
#include "en/gal/lodestar_trial.hpp"

namespace en::gal::lodestar {

using proto::TalkAsk;
using proto::TalkTold;

WordsProof::WordsProof() {
  lines_.reserve(kLines);
  shared_.tables.reserve(2 * kTables);
  mine_.tables.reserve(2 * kTables);
}

void WordsProof::look(const proto::GameThread& gt, ErBackend& backend, std::uint32_t line) {
  ++mine_.looks;
  if (line != 0 && line != 0xFFFF'FFFFu && std::find(lines_.begin(), lines_.end(), line) == lines_.end()) {
    if (lines_.size() < kLines) {
      lines_.push_back(line);
    } else {
      ++mine_.lines_more;
    }
    mine_.lines = static_cast<std::uint32_t>(lines_.size());
  }
  if (!backend.talk_busy() && backend.talk_told().empty() && (!asked_ || (ready_ && at_ < lines_.size()))) {
    // First the proofs alone, then the lines heard so far, a few in one ask.
    TalkAsk ask;
    ask.ref = 1;
    ask.kind = TalkAsk::Kind::Lines;
    while (asked_ && at_ < lines_.size() && ask.ids.try_push_back(lines_[at_])) ++at_;
    asked_ = backend.ask_talk(ask) || asked_;
  }
  backend.talk_look(gt);
  const auto seen = backend.talk_words();
  mine_.state = static_cast<std::uint32_t>(seen.state);
  mine_.sheet_miss = static_cast<std::uint32_t>(seen.sheet);
  mine_.text_miss = static_cast<std::uint32_t>(seen.text);
  mine_.table = seen.table;
  for (const TalkTold& t : backend.talk_told()) {
    if (t.id == 0) {  // the proofs' own answer
      ready_ = t.got == TalkTold::Got::Read;
      mine_.ready_looks = mine_.looks;
      continue;
    }
    switch (t.got) {
      case TalkTold::Got::Read: ++mine_.read; break;
      case TalkTold::Got::None: ++(t.number != 0 ? mine_.wordless : mine_.no_text); break;
      case TalkTold::Got::Unread: ++mine_.unread; break;
    }
    if (t.got != TalkTold::Got::Read) continue;
    mine_.units_most = std::max<std::uint32_t>(mine_.units_most, t.units);
    std::size_t i = 0;
    while (i < mine_.tables.size() && mine_.tables[i] != t.table) i += 2;
    if (i < mine_.tables.size()) {
      ++mine_.tables[i + 1];
    } else if (mine_.tables.size() < 2 * kTables) {
      mine_.tables.insert(mine_.tables.end(), {t.table, 1u});
    }
  }
  backend.talk_taken();
  if (const std::unique_lock lock(mutex_, std::try_to_lock); lock) shared_ = mine_;
}

WordsFound WordsProof::found() const {
  const std::lock_guard lock(mutex_);
  return shared_;
}

}  // namespace en::gal::lodestar
