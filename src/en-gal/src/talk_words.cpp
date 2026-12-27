// ErBackend's reader of the words of the game's own talk, and of the flags its script asks about (O267; backend.hpp's
// ask_talk): an ask is answered over the readings that follow, some of it at the end of each, from what the reading's
// budget has left. The sheet and the tables of [talk_words] are proved like those of the params and the names, and
// apart from them: what fails here costs the talk's words, and no group. Pure reads, no game function called, nothing
// allocated.
#include <algorithm>
#include <array>
#include <cstring>

#include "backend_slots.hpp"
#include "en/gal/backend.hpp"
#include "text_form.hpp"

namespace en::gal {

using proto::GameThread;
using proto::Group;
using proto::TalkAsk;
using proto::TalkTold;
using roles::Fld;
using roles::Item;
using namespace slots;

namespace {

// The most copies that one line takes: its row and the row's reference; and in each of three tables the way there, its
// head, the search of its groups and the entry, and then the string.
constexpr std::uint32_t kLineCopies = 110;
constexpr std::uint32_t kProving = 128;  // left of a reading, or no proof goes on in it
constexpr std::uint32_t kWalk = 48;      // a flags' group: the tree's head, the way down, the block
constexpr std::uint8_t kTries = 3;       // readings, before a line that can't be read is told so

// A line as it is said: a break is a space, what stands in the game's own marks (<?…?>) is left out, and no space is
// doubled or stands at an end. In place; the units that are left.
std::size_t said(std::span<char16_t> units) {
  std::size_t n = 0;
  for (std::size_t i = 0; i < units.size(); ++i) {
    char16_t c = units[i];
    if (c == u'<' && i + 1 < units.size() && units[i + 1] == u'?') {
      std::size_t end = i + 2;
      while (end + 1 < units.size() && !(units[end] == u'?' && units[end + 1] == u'>')) ++end;
      if (end + 1 < units.size()) {
        i = end + 1;
        continue;
      }
    }
    if (c < 0x20 || c == 0x3000) c = u' ';
    if (c == u' ' && (n == 0 || units[n - 1] == u' ')) continue;
    units[n++] = c;
  }
  while (n != 0 && units[n - 1] == u' ') --n;
  return n;
}

}  // namespace

bool ErBackend::ask_talk(const TalkAsk& ask) noexcept {
  talk_asked_ = true;
  if (talk_busy_) return false;
  talk_ask_ = ask;
  talk_busy_ = true;
  talk_at_ = 0;
  talk_tries_ = 0;
  talk_set_ = 0;
  return true;
}

ErBackend::TalkWordsSeen ErBackend::talk_words() const noexcept {
  const std::uint32_t v = talk_seen_.load(std::memory_order_relaxed);
  TalkWordsSeen s;
  s.state = static_cast<TalkWordsSeen::State>(v & 0xF);
  s.sheet = static_cast<ParamMiss>(v >> 4 & 0xF);
  s.text = static_cast<TextMiss>(v >> 8 & 0xF);
  s.table = v >> 12;
  return s;
}

void ErBackend::talk_off(TalkWordsSeen::State state, ParamMiss sheet, TextMiss text, std::uint32_t table) noexcept {
  talk_seen_.store(static_cast<std::uint32_t>(state) | static_cast<std::uint32_t>(sheet) << 4 |
                       static_cast<std::uint32_t>(text) << 8 | table << 12,
                   std::memory_order_relaxed);
}

// The sheet first, then the tables; a table of an expansion that isn't in the form is left out, and the game's own
// turns the words off. Passed at once where all of it stood already.
PhaseA ErBackend::prove_talk(const GameThread& gt) {
  using State = TalkWordsSeen::State;
  TalkTables& t = *talk_;
  if (t.off) return PhaseA::Failed;
  if (!t.proved) talk_off(State::Proving, ParamMiss::None, TextMiss::None, 0);
  std::uint32_t read = 0;
  ParamMiss miss = ParamMiss::None;
  const PhaseA sheet = prove_rows(gt, t.sheet, read, miss);
  if (sheet == PhaseA::Failed) {
    t.off = true;
    talk_off(State::Off, miss, TextMiss::None, 0);
  }
  if (sheet != PhaseA::Passed || t.proved) return sheet;
  for (std::vector<TextProof>* const tables : {&t.lines, &t.answers}) {
    for (TextProof& p : *tables) {
      if (p.refused) continue;
      TextMiss why = TextMiss::None;
      const TextStep step = prove_table(gt, p, read, why);
      if (step == TextStep::Running) return PhaseA::Running;
      if (step == TextStep::Proved) continue;
      p.refused = true;  // left out; the game's own lines are what the rest is for
      if (p.base && tables == &t.lines) {
        t.off = true;
        talk_off(State::Off, ParamMiss::None, why, p.table);
        return PhaseA::Failed;
      }
    }
  }
  t.proved = true;
  talk_off(State::Ready, ParamMiss::None, TextMiss::None, 0);
  return PhaseA::Passed;
}

void ErBackend::talk_look(const GameThread& gt) {
  if (inert_ || !talk_busy_ || talk_told_n_ != 0) return;
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  talk_alone_ = true;
  read_talk(gt);
  talk_alone_ = false;
}

void ErBackend::read_talk(const GameThread& gt) {
  struct Quiet {
    bool& on;
    explicit Quiet(bool& q) : on(q) { on = true; }
    ~Quiet() { on = false; }
    Quiet(const Quiet&) = delete;
    Quiet& operator=(const Quiet&) = delete;
  } quiet(quiet_);
  if (talk_ask_.kind == TalkAsk::Kind::Flags) return read_talk_flags(gt);

  const auto tell = [&](std::uint32_t id, TalkTold::Got got) -> TalkTold& {
    TalkTold& t = talk_tolds_[talk_told_n_++];
    t.ref = talk_ask_.ref;
    t.kind = talk_ask_.kind;
    t.got = got;
    t.set = 0;
    t.id = id;
    t.text = {};
    t.table = 0;
    t.number = 0;
    t.units = 0;
    return t;
  };
  const auto next = [&] {
    ++talk_at_;
    talk_tries_ = 0;
    talk_busy_ = talk_at_ < talk_ask_.ids.size();
  };
  if (!talk_) talk_off(TalkWordsSeen::State::Off, ParamMiss::None, TextMiss::None, 0);
  const bool off = !talk_ || !book_.live(Group::Text) || !book_.live(Group::Params);
  if (!off) {
    // Until the names have passed their own tests in this world a table may be one that the game is still filling.
    const bool tested = talk_alone_ || (ok(Group::Text) && book_.phase_b(Group::Text) && ok(Group::Params));
    if (!tested || !room_for(kProving)) return;
  }
  const PhaseA proved = off ? PhaseA::Failed : prove_talk(gt);
  if (proved == PhaseA::Running) return;
  if (talk_ask_.ids.empty()) {
    (void)tell(0, proved == PhaseA::Passed ? TalkTold::Got::Read : TalkTold::Got::Unread);
    talk_busy_ = false;
    return;
  }
  while (talk_busy_ && talk_told_n_ < kTalkTick) {
    const std::uint32_t id = talk_ask_.ids[talk_at_];
    if (proved != PhaseA::Passed) {
      (void)tell(id, TalkTold::Got::Unread);
      next();
      continue;
    }
    if (!room_for(kLineCopies)) return;
    // The number of its words: an answer's is what was asked, a line's stands in its row.
    std::optional<std::uint32_t> text = id;
    bool read = true;
    if (talk_ask_.kind == TalkAsk::Kind::Lines) {
      std::span<const std::byte> row;
      RowSeen seen = RowSeen::Unread;
      read = row_lookup(gt, talk_->sheet, id, row, seen);
      const std::int64_t n = seen == RowSeen::Found ? ObjView(row).integer(talk_->text).value_or(0) : 0;
      text = n > 0 ? std::optional(static_cast<std::uint32_t>(n)) : std::nullopt;
    }
    const auto& tables = talk_ask_.kind == TalkAsk::Kind::Lines ? talk_->lines : talk_->answers;
    // The room of the proofs' stretches holds the string: more than its kTalkUnits, and nothing else is in use here.
    const std::span<std::byte> room = scratch_->refs().first(2 * (proto::kTalkUnits + 1));
    std::span<const std::byte> units;
    std::uint32_t table = 0;
    for (const TextProof& p : tables) {
      if (!read || !text || p.refused) continue;
      const auto found = text_units(gt, p.table, *text, room);
      read = found.has_value();
      units = found.value_or(std::span<const std::byte>{});
      if (!read || units.data() != nullptr) table = p.table;
      if (units.data() != nullptr) break;
    }
    if (!read) {
      if (++talk_tries_ < kTries) return;  // the next reading tries it again
      TalkTold& unread = tell(id, TalkTold::Got::Unread);
      unread.table = table;
      unread.number = text.value_or(0);
      next();
      continue;
    }
    std::array<char16_t, proto::kTalkUnits> line{};
    (void)text_of(units, line);
    const std::size_t n = said(std::span<char16_t>(line).first(std::min(units.size() / 2, line.size())));
    TalkTold& t = tell(id, n == 0 ? TalkTold::Got::None : TalkTold::Got::Read);
    t.table = table;
    t.number = text.value_or(0);
    t.units = static_cast<std::uint16_t>(units.size() / 2);
    // Cut nowhere: words that don't fit whole are words not read.
    if (n != 0 && !to_utf8(std::span<const char16_t>(line.data(), n), t.text)) {
      t.got = TalkTold::Got::Unread;
      t.text = {};
    }
    next();
  }
}

// The flags all together: a group's block is read once for those that follow one another in it.
void ErBackend::read_talk_flags(const GameThread& gt) {
  const auto told = [&](TalkTold::Got got) {
    TalkTold& t = talk_tolds_[talk_told_n_++];
    t = TalkTold{};
    t.ref = talk_ask_.ref;
    t.got = got;
    t.set = got == TalkTold::Got::Read ? talk_set_ : 0;
    talk_busy_ = false;
  };
  if (!book_.live(Group::Flags)) return told(TalkTold::Got::Unread);
  if (!ok(Group::Flags) || !book_.phase_b(Group::Flags) || !room_for(kWalk)) return;
  const auto flags = item_object(gt, Group::Flags, Item::EventFlags);
  const auto tree = flags && flags->integer(b_.field(Fld::Divisor)) == std::optional<std::int64_t>(kFlagDivisor)
                        ? flag_tree(gt, *flags)
                        : std::nullopt;
  if (!tree || tree->head == 0 || tree->holder == 0) {
    if (++talk_tries_ >= kTries) told(TalkTold::Got::Unread);
    return;
  }
  const std::span<std::byte> block = scratch_->block();
  std::optional<std::uint32_t> have;
  bool there = false;
  for (; talk_at_ < talk_ask_.ids.size(); ++talk_at_) {
    const std::uint32_t id = talk_ask_.ids[talk_at_];
    const std::uint32_t group = id / kFlagDivisor;
    if (have != group) {
      if (!room_for(kWalk)) return;
      quiet_hurt_ = false;
      const auto at = flag_block(gt, *tree, group);
      there = at && reader_.copy_into(gt, Group::Flags, *at, block);
      if (quiet_hurt_ || (at && !there)) {
        if (++talk_tries_ >= kTries) told(TalkTold::Got::Unread);
        return;
      }
      have = group;
    }
    // A flag of a group that the game doesn't hold reads false (ARCH §6.9).
    const std::uint32_t in = id % kFlagDivisor;
    const bool set = there && (std::to_integer<unsigned>(block[in / 8]) >> (7 - in % 8) & 1u) != 0;
    if (set) talk_set_ |= 1u << talk_at_;
  }
  told(TalkTold::Got::Read);
}

}  // namespace en::gal
