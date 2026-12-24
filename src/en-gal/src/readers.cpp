// ErBackend's readers of the flags, the text tables and the params (backend.hpp; ARCH §6.9, DESIGN §4.5): the flag
// tree's descent and its 125-byte blocks, the text tables' binary search and their strings, the param tables' proof and
// their rows; and their self-tests (ARCH §6.7). Pure reads, no game function called, nothing allocated.
#include <algorithm>
#include <cstring>
#include <string_view>

#include "backend_slots.hpp"
#include "en/gal/backend.hpp"

namespace en::gal {

using proto::GameThread;
using proto::Group;
using roles::Cls;
using roles::Fld;
using roles::Item;
using namespace slots;

namespace {

constexpr std::uint64_t kPage = 4096;
constexpr std::int64_t kMaxParamBlock = 0x1000'0000;  // a param table's block is shorter than this (256 MiB)
constexpr std::uint32_t kProofBytes = 64u << 10;      // of a group's proof, a tick, within what the tick's budget
constexpr std::uint32_t kProofSpare = 32u << 10;      //   leaves: these bytes and copies stay for the look-ups
constexpr std::uint32_t kProofCopies = 96;
constexpr std::uint64_t kPlaceEveryMs = 1000;  // the place's look-up (its flags' way is long)
constexpr std::uint64_t kMaxTextBlock = 0x7FFF'FFFF;  // a text table is shorter, where the layout has no place for its length
constexpr std::int64_t kMaxGroups = 1 << 20;

// The address of the string that a text table's entry names, or 0 where it can name none: the entry is the string's
// place in its table (by 127 of the game's 129 tables, all that hold a string: rounds 40 and 41), an even one, from
// `from` on, with room for its end before `end`.
std::uint64_t string_at(std::uint64_t table, std::uint64_t from, std::uint64_t end, std::uint64_t entry) noexcept {
  if (entry % 2 != 0 || entry >= end - table || end - table - entry < 2 || table + entry < from) return 0;
  return table + entry;
}

// UTF-16 to sanitised UTF-8 (R13's spirit): printable characters only, surrogate pairs joined, a lone surrogate dropped.
void to_utf8(std::span<const char16_t> units, proto::FixedString<256>& out) {
  std::array<char, 256> buf{};
  std::size_t n = 0;
  const auto put = [&](std::uint32_t cp) {
    std::array<char, 4> b{};
    std::size_t len = 0;
    if (cp < 0x80) {
      b[len++] = static_cast<char>(cp);
    } else if (cp < 0x800) {
      b[len++] = static_cast<char>(0xC0 | (cp >> 6));
      b[len++] = static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
      b[len++] = static_cast<char>(0xE0 | (cp >> 12));
      b[len++] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
      b[len++] = static_cast<char>(0x80 | (cp & 0x3F));
    } else {
      b[len++] = static_cast<char>(0xF0 | (cp >> 18));
      b[len++] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
      b[len++] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
      b[len++] = static_cast<char>(0x80 | (cp & 0x3F));
    }
    if (n + len > buf.size()) return false;
    for (std::size_t i = 0; i < len; ++i) buf[n++] = b[i];
    return true;
  };
  for (std::size_t i = 0; i < units.size(); ++i) {
    std::uint32_t cp = units[i];
    if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < units.size() && units[i + 1] >= 0xDC00 && units[i + 1] <= 0xDFFF) {
      cp = 0x10000 + ((cp - 0xD800) << 10) + (units[i + 1] - 0xDC00);
      ++i;
    } else if (cp >= 0xD800 && cp <= 0xDFFF) {
      continue;
    }
    if (cp < 0x20 || (cp >= 0x7F && cp < 0xA0) || cp == 0xFFFE || cp == 0xFFFF) continue;
    if (!put(cp)) break;
  }
  (void)out.assign_prefix(std::string_view(buf.data(), n));
}

bool printable_name(const proto::FixedString<256>& s) {
  // 1 to 64 characters (ARCH §6.7's text test), counted as UTF-8 lead bytes.
  std::size_t chars = 0;
  for (const char c : s.view()) {
    if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++chars;
  }
  return chars >= 1 && chars <= 64;
}

}  // namespace

// ---- Flags ----

// The copies kept back for the tests that end a reading, the structure's words apart (the proofs look for themselves).
constexpr std::uint32_t kAfterFlags = 128;
// The most copies a text takes: the way to its table, the table's head, the search of its groups, the entry, the string.
constexpr std::uint32_t kTextCopies = 48;
constexpr std::uint32_t kRowCopies = 8;  // and a row
constexpr std::uint32_t kFlagWalk = kFlagTreeDepth + 2;  // a group's flags: the tree's head, the deepest way, the block

bool ErBackend::short_of(std::uint32_t need) const noexcept {
  return reader_.copies_left() < need + static_cast<std::uint32_t>(word_count_) + kAfterFlags;
}

std::optional<ErBackend::FlagTree> ErBackend::flag_tree(const GameThread& gt, const ObjView& flags) {
  FlagTree tree;
  tree.at = inst_[roles::index(Item::EventFlags)];
  tree.head = flags.ptr(b_.field(Fld::FlagMap)).value_or(0);
  tree.count = flags.second(b_.field(Fld::FlagMap)).value_or(0);
  tree.holder = flags.ptr(b_.field(Fld::HolderBase)).value_or(0);
  if (tree.head != 0) {
    const auto h = object(gt, Group::Flags, Cls::FlagNode, tree.head, kNode);
    if (!h) return std::nullopt;
    tree.root = h->ptr(b_.field(Fld::NodeParent)).value_or(0);  // the sentinel head's parent is the root
  }
  // Nothing is kept from before the known flag has read as it must in this world: a load may make the tree anew.
  if (tree != flag_tree_ || !book_.phase_b(Group::Flags)) {
    flag_seats_.fill(FlagSeat{});
    flag_tree_ = tree;
  }
  return tree;
}

std::optional<std::uint64_t> ErBackend::flag_block_at(const FlagTree& tree, const ObjView& node) const {
  const auto mode = node.integer(b_.field(Fld::NodeMode));
  const auto value = node.u64(b_.field(Fld::NodeValue));
  // Mode 1: the value is the block's index in the holder, not a byte offset (the ninth read-only round: of the
  // game's 11,928 records only 94 hold a multiple of a block's size, and the flags decode only by index).
  if (mode == std::optional<std::int64_t>(1) && value && tree.holder != 0 &&
      *value <= (kAddressEnd - tree.holder) / kFlagBlockBytes) {
    return tree.holder + *value * kFlagBlockBytes;
  }
  if (mode == std::optional<std::int64_t>(2) && value) return *value;
  return std::nullopt;
}

std::optional<std::uint64_t> ErBackend::flag_block(const GameThread& gt, const FlagTree& tree, std::uint32_t group,
                                                   bool* moved) {
  if (tree.head == 0 || tree.holder == 0) return std::nullopt;
  // The group's place among those remembered: its own, or the first that is free, or the first of the few there are.
  const std::size_t first = (group * 0x9E37'79B1u) >> 24;
  FlagSeat* seat = &flag_seats_[first];
  for (std::size_t k = kFlagSeatsTried; k-- > 0;) {
    FlagSeat& s = flag_seats_[(first + k) % kFlagSeats];
    if (s.node == 0) seat = &s;
  }
  for (std::size_t k = 0; k < kFlagSeatsTried; ++k) {
    FlagSeat& s = flag_seats_[(first + k) % kFlagSeats];
    if (s.node != 0 && s.group == group) seat = &s;
  }
  const std::uint64_t kept = seat->node != 0 && seat->group == group ? seat->node : 0;
  if (kept != 0 && moved == nullptr) {
    // What it says of itself is asked each time. One that can't be read, or is another group's by now, is no fault: the
    // game has made its tree anew, and the group is looked for from the root.
    const auto n = object(gt, Group::Flags, Cls::FlagNode, kept, kNode, nullptr, false);
    if (n && n->integer(b_.field(Fld::NodeKey)) == std::optional<std::int64_t>(group)) {
      if (const auto at = flag_block_at(tree, *n)) return at;
    }
    if (reader_.spent()) return std::nullopt;
    *seat = FlagSeat{};
  }
  std::uint64_t node = tree.root;
  for (std::uint32_t depth = 0; depth < kFlagTreeDepth; ++depth) {
    if (node == 0 || node == tree.head) {  // no such group: its flags read false (ARCH §6.9)
      if (moved != nullptr) *moved = kept != 0;
      return std::nullopt;
    }
    const auto n = object(gt, Group::Flags, Cls::FlagNode, node, kNode);
    if (!n) return std::nullopt;
    const auto key = n->integer(b_.field(Fld::NodeKey));
    if (!key) return std::nullopt;
    if (*key == group) {
      if (moved != nullptr) *moved = kept != 0 && kept != node;
      const auto at = flag_block_at(tree, *n);
      if (!at) {
        fault(Group::Flags);  // a descriptor of no mode the design names
      } else if (book_.phase_b(Group::Flags)) {
        *seat = FlagSeat{group, node};
      }
      return at;
    }
    node = group < *key ? n->ptr(b_.field(Fld::NodeLeft)).value_or(0) : n->ptr(b_.field(Fld::NodeRight)).value_or(0);
  }
  fault(Group::Flags);  // deeper than a balanced tree of these sizes can be
  return std::nullopt;
}

std::optional<std::uint64_t> ErBackend::flag_block(const GameThread& gt, const ObjView& flags, std::uint32_t group) {
  const auto tree = flag_tree(gt, flags);
  return tree ? flag_block(gt, *tree, group) : std::nullopt;
}

void ErBackend::read_flags(const GameThread& gt, proto::WorldSnapshot& out) {
  const auto flags = item_object(gt, Group::Flags, Item::EventFlags);
  if (!flags) return;
  if (flags->integer(b_.field(Fld::Divisor)) != std::optional<std::int64_t>(kFlagDivisor)) {
    fault(Group::Flags);
    return;
  }
  // The flags are read last and can wait for the next flag frame: what is left must do for the deepest walk, the block,
  // and what ends the reading. Without this the budget ran out here and took all of the reading along.
  const auto too_little = [&] {
    if (!short_of(kFlagWalk)) return false;
    ++flags_short_;
    return true;
  };
  if (too_little()) return;
  const auto tree = flag_tree(gt, *flags);
  if (!tree) return;
  proto::FlagFrame frame;
  frame.watch_version = watch_version_;
  std::uint32_t current = 0xFFFF'FFFF, groups = 0;
  bool have_block = false;
  const std::span<std::byte> block = scratch_->block();
  for (std::size_t k = 0; k < watch_count_ && watch_; ++k) {
    const std::uint16_t idx = watch_order_[k];
    if (idx >= watch_->size()) continue;
    const std::uint32_t id = (*watch_)[idx];
    const std::uint32_t group = id / kFlagDivisor;
    if (group != current) {
      current = group;
      have_block = false;
      if (too_little()) return;
      // One group a frame, each in its turn, is looked for from the root whatever is remembered of it. Where that
      // leads elsewhere the game has left the remembered nodes behind: nothing that rests on them is told.
      bool moved = false;
      const auto at = flag_block(gt, *tree, group, groups++ == flag_again_ ? &moved : nullptr);
      if (moved) {
        flag_seats_.fill(FlagSeat{});
        return;
      }
      if (at) {
        have_block = static_cast<bool>(reader_.copy_into(gt, Group::Flags, *at, block));
        if (!have_block) fault(Group::Flags);
      }
      if (reader_.spent() || !book_.live(Group::Flags)) return;
    }
    if (!have_block) continue;  // valid stays 0: the id reads false (DESIGN §4.5)
    const std::uint32_t at = (id % kFlagDivisor) / 8;
    const unsigned bit = 7 - id % 8;
    frame.valid.set(idx);
    frame.bits.set(idx, ((static_cast<unsigned>(block[at]) >> bit) & 1u) != 0);
  }
  flag_again_ = groups == 0 ? 0 : (flag_again_ + 1) % groups;
  out.flags = frame;
}

int ErBackend::flag_group(const GameThread& gt, std::uint32_t group, std::span<std::byte, 125> states) {
  if (inert_ || !book_.live(Group::Flags)) return -1;
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  const auto flags = item_object(gt, Group::Flags, Item::EventFlags);
  if (!flags || flags->integer(b_.field(Fld::Divisor)) != std::optional<std::int64_t>(kFlagDivisor)) return -1;
  const auto block = flag_block(gt, *flags, group);
  if (!block) return reader_.spent() || book_.faulted(Group::Flags) ? -1 : 0;
  return reader_.copy_into(gt, Group::Flags, *block, states) ? 1 : -1;
}

// ---- Text ----

const char* to_string(TextMiss m) noexcept {
  switch (m) {
    case TextMiss::None: return "none";
    case TextMiss::Count: return "count";
    case TextMiss::Head: return "head";
    case TextMiss::Order: return "order";
    case TextMiss::Strings: return "strings";
  }
  return "?";
}

PhaseA ErBackend::miss_text(std::uint32_t table, TextMiss miss) noexcept {
  text_miss_.store(table << 8 | static_cast<std::uint32_t>(miss), std::memory_order_relaxed);
  return PhaseA::Failed;
}

bool ErBackend::text_refused(std::uint32_t table) const noexcept {
  return std::any_of(texts_.begin(), texts_.end(), [&](const TextProof& p) { return p.refused && p.table == table; });
}

std::optional<std::uint64_t> ErBackend::text_table(const GameThread& gt, std::uint32_t table) {
  const auto msgs = item_object(gt, Group::Text, Item::Messages);
  if (!msgs) return std::nullopt;
  const auto tables = msgs->ptr(b_.field(Fld::MsgTables));
  const auto count = msgs->integer(b_.field(Fld::MsgCount));
  if (!tables || !count || *count < 0 || *count > 4096) {
    fault(Group::Text);
    return std::nullopt;
  }
  if (table >= *count || *tables == 0) return 0;  // no such table
  // The way to the list, then the table's entry in it.
  std::uint64_t at = *tables;
  const auto step = [&](std::uint64_t from) -> std::optional<std::uint64_t> {
    const auto next = reader_.copy<std::uint64_t>(gt, Group::Text, from);
    if (next) return *next;
    fault(Group::Text);
    return std::nullopt;
  };
  if (const auto& fmg = d_.layout().fmg()) {
    for (const std::uint32_t hop : fmg->hops) {
      const auto next = step(at + hop);
      if (!next || *next == 0) return next;
      at = *next;
    }
  }
  return step(at + 8ull * table);
}

std::optional<ErBackend::TextHead> ErBackend::text_head(const GameThread& gt, std::uint64_t at, bool& read) {
  const auto fmg = object(gt, Group::Text, Cls::Fmg, at, kFmg);
  read = fmg.has_value();
  if (!fmg) return std::nullopt;
  const auto& form = d_.layout().fmg();
  const std::uint32_t stride = b_.stride_of(Cls::FmgGroup);
  const auto groups = fmg->integer(b_.field(Fld::FmgGroupCount));
  if (!form || !groups || *groups < 0 || *groups > kMaxGroups || stride == 0) return std::nullopt;
  // The length the table gives itself, where the layout has a place for it.
  std::uint64_t size = kMaxTextBlock;
  if (const FieldLayout* f = b_.field(Fld::FmgSize)) {
    const auto said = fmg->integer(f);
    if (!said || *said <= 0 || static_cast<std::uint64_t>(*said) > kMaxTextBlock) return std::nullopt;
    size = static_cast<std::uint64_t>(*said);
  }
  // The entries' address: behind the groups, and in the table.
  const auto entries = static_cast<std::uint64_t>(fmg->integer(b_.field(Fld::FmgOffsetsOff)).value_or(0));
  const std::uint64_t behind = form->groups_at + static_cast<std::uint64_t>(*groups) * stride;
  if (entries % 8 != 0 || entries < at + behind || entries - at > size) return std::nullopt;
  return TextHead{*groups, at, at + form->groups_at, entries, at + size};
}

bool ErBackend::text_lookup(const GameThread& gt, std::uint32_t table, std::uint32_t id, proto::TextEntry& out) {
  out.text.reset();
  if (text_refused(table)) return true;  // answered: nothing of it is used
  const auto block = text_table(gt, table);
  if (!block) return false;
  if (*block == 0) return true;  // answered: no such table
  bool read = false;
  const auto head = text_head(gt, *block, read);
  if (!head) {
    if (read) fault(Group::Text);
    return false;
  }
  const std::uint32_t stride = b_.stride_of(Cls::FmgGroup);
  // Binary search of the groups for first_id <= id <= last_id (ARCH §6.9).
  std::int64_t lo = 0, hi = head->groups;
  std::optional<std::int64_t> index;
  while (lo < hi) {
    const std::int64_t mid = lo + (hi - lo) / 2;
    const auto g = object(gt, Group::Text, Cls::FmgGroup, head->groups_at + static_cast<std::uint64_t>(mid) * stride,
                          kFmgGroup);
    if (!g) return false;
    const auto first = g->integer(b_.field(Fld::FgFirst));
    const auto last = g->integer(b_.field(Fld::FgLast));
    const auto oi = g->integer(b_.field(Fld::FgOffsetIndex));
    if (!first || !last || !oi || *last < *first || *oi < 0) {
      fault(Group::Text);
      return false;
    }
    if (static_cast<std::int64_t>(id) < *first) {
      hi = mid;
    } else if (static_cast<std::int64_t>(id) > *last) {
      lo = mid + 1;
    } else {
      index = *oi + (static_cast<std::int64_t>(id) - *first);
      break;
    }
  }
  if (!index || *index > 0x0FFF'FFFF) return true;  // answered: no entry
  const auto entry =
      reader_.copy<std::uint64_t>(gt, Group::Text, head->entries_at + 8ull * static_cast<std::uint64_t>(*index));
  if (!entry) {
    fault(Group::Text);
    return false;
  }
  if (*entry == 0) return true;  // no text
  const std::uint64_t at = string_at(head->at, head->entries_at + 8, head->end, *entry);
  if (at == 0) {
    fault(Group::Text);
    return false;
  }
  // The string, copied a page at a time at most (a string near a page's end must not make a copy run past it), up to
  // its NUL, at most 512 bytes.
  const std::span<std::byte> buf = scratch_->text();
  const std::size_t most = static_cast<std::size_t>(std::min<std::uint64_t>(buf.size(), head->end - at));
  std::size_t have = 0;
  std::optional<std::size_t> units;
  while (have < most && !units) {
    const std::uint64_t page_left = kPage - (at + have) % kPage;
    const std::size_t take = static_cast<std::size_t>(std::min<std::uint64_t>({64, page_left, most - have}));
    if (!reader_.copy_into(gt, Group::Text, at + have, buf.subspan(have, take))) {
      fault(Group::Text);
      return false;
    }
    for (std::size_t u = have / 2; 2 * u + 1 < have + take; ++u) {
      if (buf[2 * u] == std::byte{0} && buf[2 * u + 1] == std::byte{0}) {
        units = u;
        break;
      }
    }
    have += take;
  }
  if (!units || *units > 256) {
    fault(Group::Text);  // ARCH §6.7: a string of at most 256 UTF-16 units
    return false;
  }
  std::array<char16_t, 256> text{};
  for (std::size_t u = 0; u < *units; ++u) {
    text[u] = static_cast<char16_t>(static_cast<unsigned>(buf[2 * u]) | (static_cast<unsigned>(buf[2 * u + 1]) << 8));
  }
  proto::FixedString<256> s;
  to_utf8(std::span<const char16_t>(text.data(), *units), s);
  out.text = s;
  return true;
}

PhaseA ErBackend::text_phase_a(const GameThread& gt) {
  const auto msgs = item_object(gt, Group::Text, Item::Messages);
  if (!msgs) return tick_[roles::index(Item::Messages)] == kNull ? PhaseA::Running : PhaseA::Failed;
  const auto count = msgs->integer(b_.field(Fld::MsgCount));
  if (!count || *count < 0 || *count > 4096) {
    return ++text_count_misses_ < opts_.test_misses ? PhaseA::Running : miss_text(0, TextMiss::Count);
  }
  text_count_misses_ = 0;
  if (*count < kMinTextTables) return PhaseA::Running;  // fewer than any game has: the store is still being filled
  return prove_text(gt);
}

PhaseA ErBackend::prove_text(const GameThread& gt) {
  const std::uint32_t stride = b_.stride_of(Cls::FmgGroup);
  std::uint32_t read = 0;
  bool any = texts_.empty();
  // A table that is not in the form turns the text off where it is the game's own, once it has not been for test_misses
  // proofs running: the game may be filling it. An expansion's is left out alone, and told.
  const auto miss = [&](TextProof& p, TextMiss why) {
    p.done = p.entries = 0;
    p.last = 0;
    if (++p.misses < opts_.test_misses) return PhaseA::Running;
    (void)miss_text(p.table, why);
    p.refused = !p.base;
    return p.refused ? PhaseA::Passed : PhaseA::Failed;
  };
  for (TextProof& p : texts_) {
    if (p.refused) continue;
    if (p.passed) {
      any = true;
      continue;
    }
    const auto block = text_table(gt, p.table);
    if (!block) return PhaseA::Running;
    if (*block == 0) continue;  // the player's game has no such table (one of an expansion, say)
    bool head_read = false;
    const auto head = text_head(gt, *block, head_read);
    if (!head) {
      if (!head_read) return PhaseA::Running;
      if (const PhaseA end = miss(p, TextMiss::Head); end != PhaseA::Passed) return end;
      continue;
    }
    // The groups, a stretch a copy: each one's ids above the last one's, its first entry the one after the last one's.
    bool order = true;
    while (order && p.done < head->groups) {
      const std::span<std::byte> room = scratch_->refs();
      const auto take = static_cast<std::uint32_t>(
          std::min<std::int64_t>(static_cast<std::int64_t>(room.size() / stride), head->groups - p.done));
      if (take == 0) return PhaseA::Failed;
      if (read + take * stride > kProofBytes || reader_.bytes() + take * stride + kProofSpare > opts_.budget.bytes ||
          reader_.copies() + kProofCopies > opts_.budget.copies) {
        return PhaseA::Running;
      }
      read += take * stride;
      const std::span<std::byte> groups = room.first(std::size_t{take} * stride);
      if (!reader_.copy_into(gt, Group::Text, head->groups_at + static_cast<std::uint64_t>(p.done) * stride, groups, 4)) {
        fault(Group::Text);
        return PhaseA::Running;
      }
      for (std::uint32_t k = 0; order && k < take; ++k) {
        const ObjView g(groups.subspan(std::size_t{k} * stride, stride));
        const auto index = g.integer(b_.field(Fld::FgOffsetIndex));
        const auto first = g.integer(b_.field(Fld::FgFirst)), last = g.integer(b_.field(Fld::FgLast));
        if (!index || !first || !last || *last < *first || (p.done != 0 && *first <= p.last) || *index != p.entries) {
          order = false;
          break;
        }
        p.entries += *last - *first + 1;
        p.last = static_cast<std::int32_t>(*last);
        ++p.done;
      }
    }
    if (!order || static_cast<std::uint64_t>(p.entries) > (head->end - head->entries_at) / 8) {
      if (const PhaseA end = miss(p, order ? TextMiss::Head : TextMiss::Order); end != PhaseA::Passed) return end;
      continue;
    }
    // The first of its entries that is there, among the first 64: the place of a string behind them all.
    if (reader_.bytes() + kProofSpare > opts_.budget.bytes || reader_.copies() + kProofCopies > opts_.budget.copies) {
      return PhaseA::Running;
    }
    std::array<std::byte, 64 * 8> firsts{};
    const std::size_t n = static_cast<std::size_t>(std::min<std::int64_t>(64, p.entries));
    if (n != 0 && !reader_.copy_into(gt, Group::Text, head->entries_at, std::span<std::byte>(firsts.data(), n * 8), 8)) {
      fault(Group::Text);
      return PhaseA::Running;
    }
    const std::uint64_t behind = head->entries_at + 8 * static_cast<std::uint64_t>(p.entries);
    std::uint64_t entry = 0;
    for (std::size_t i = 0; entry == 0 && i < n; ++i) std::memcpy(&entry, firsts.data() + i * 8, 8);
    if (entry != 0 && string_at(head->at, behind, head->end, entry) == 0) {
      if (const PhaseA end = miss(p, TextMiss::Strings); end != PhaseA::Passed) return end;
      continue;
    }
    p.passed = true;
    any = true;
  }
  return any ? PhaseA::Passed : PhaseA::Running;  // none of them there: the game has not loaded its text yet
}

bool ErBackend::text_phase_b(const GameThread& gt) {
  const auto& fmg = d_.layout().fmg();
  const SelfTestIds& ids = d_.layout().selftest();
  const auto check = [&](const std::vector<std::uint32_t>& want, const std::vector<std::uint32_t>& tables) {
    for (const std::uint32_t id : want) {
      bool named = false;
      for (const std::uint32_t t : tables) {
        proto::TextEntry e;
        if (!text_lookup(gt, t, id, e)) return false;
        if (e.text) {
          named = printable_name(*e.text);
          break;
        }
      }
      if (!named) return false;
    }
    return true;
  };
  if (!fmg) return ids.npc_name_ids.empty() && ids.place_name_ids.empty();
  return check(ids.npc_name_ids, fmg->npc_names) && check(ids.place_name_ids, fmg->place_names);
}

// ---- Params ----

const char* to_string(ParamMiss m) noexcept {
  switch (m) {
    case ParamMiss::None: return "none";
    case ParamMiss::Count: return "count";
    case ParamMiss::Bounds: return "bounds";
    case ParamMiss::Size: return "size";
    case ParamMiss::Order: return "order";
    case ParamMiss::Known: return "known";
    case ParamMiss::Type: return "type";
  }
  return "?";
}

std::optional<std::uint64_t> ErBackend::param_block(const GameThread& gt, const ParamLayout& pl) {
  const auto& list = d_.layout().param_list();
  if (!list || !item_object(gt, Group::Params, Item::ParamStore)) {
    if (tick_[roles::index(Item::ParamStore)] == kNull) return 0;
    return std::nullopt;
  }
  // The list stands in the store itself: an entry's word, then the pointer at each hop.
  std::uint64_t at = inst_[roles::index(Item::ParamStore)] + list->off + std::uint64_t{list->step} * pl.slot;
  for (std::size_t i = 0; i <= list->hops.size(); ++i) {
    const auto next = reader_.copy<std::uint64_t>(gt, Group::Params, at);
    if (!next) {
      fault(Group::Params);
      return std::nullopt;
    }
    if (*next == 0) return 0;
    at = i < list->hops.size() ? *next + list->hops[i] : *next;
  }
  return at;
}

PhaseA ErBackend::miss_param(std::size_t table, ParamMiss miss) noexcept {
  param_miss_.store(static_cast<std::uint32_t>(table) << 8 | static_cast<std::uint32_t>(miss), std::memory_order_relaxed);
  return PhaseA::Failed;
}

PhaseA ErBackend::prove_params(const GameThread& gt) {
  if (b_.stride_of(Cls::ParamRow) == 0 || !d_.layout().param_list()) return PhaseA::Failed;
  std::uint32_t read = 0;
  for (std::size_t t = 0; t < params_.size(); ++t) {
    ParamMiss miss = ParamMiss::None;
    const PhaseA proved = prove_rows(gt, params_[t], read, miss);
    if (miss != ParamMiss::None) return miss_param(t, miss);
    if (proved != PhaseA::Passed) return proved;
  }
  return PhaseA::Passed;
}

PhaseA ErBackend::prove_rows(const GameThread& gt, ParamProof& p, std::uint32_t& read, ParamMiss& miss) {
  const std::uint32_t stride = b_.stride_of(Cls::ParamRow);
  const std::uint32_t refs_off = d_.layout().param_list()->refs_off;
  const ParamLayout& pl = *p.layout;
  const auto missed = [&](ParamMiss why) {  // for good once it has missed test_misses proofs running
    p.block = 0;
    p.done = 0;
    if (++p.misses < opts_.test_misses) return PhaseA::Running;
    miss = why;
    return PhaseA::Failed;
  };
  const auto block = param_block(gt, pl);
  if (!block || *block == 0) return PhaseA::Running;
  if (*block != p.block) {
    p.block = 0;
    p.done = 0;
    const auto head = object(gt, Group::Params, Cls::ParamTable, *block, kParamTable);
    if (!head) return PhaseA::Running;
    const auto n = head->integer(b_.field(Fld::PtRowCount));
    const auto first = head->integer(b_.field(Fld::PtDataOff)), end = head->integer(b_.field(Fld::PtDataEnd));
    if (!n || *n != pl.rows) return missed(ParamMiss::Count);
    if (!first || !end || *first < std::int64_t{refs_off} + std::int64_t{stride} * pl.rows ||
        *end > kMaxParamBlock || *first + std::int64_t{pl.row_size} * pl.rows > *end) {
      return missed(ParamMiss::Bounds);
    }
    if (const FieldLayout* type = b_.field(Fld::PtType); type != nullptr && pl.type_mark) {
      // Its own name, by its mark: read as far as its end, 64 bytes at the most, and kept nowhere.
      const auto at = head->integer(type);
      if (!at || *at < *first + std::int64_t{pl.row_size} * pl.rows || *at > kMaxParamBlock) {
        return missed(ParamMiss::Type);
      }
      std::uint32_t mark = 0x811C'9DC5u;
      bool ended = false;
      for (std::uint64_t from = *block + static_cast<std::uint64_t>(*at), n = 0; n < 64 && !ended;) {
        std::array<std::byte, 16> piece{};
        const std::size_t take = static_cast<std::size_t>(std::min<std::uint64_t>(16 - (from + n) % 16, 64 - n));
        if (!reader_.copy_into(gt, Group::Params, from + n, std::span(piece).first(take))) {
          fault(Group::Params);
          return PhaseA::Running;
        }
        for (std::size_t i = 0; i < take && !ended; ++i) {
          ended = piece[i] == std::byte{0};
          if (!ended) mark = (mark ^ std::to_integer<std::uint32_t>(piece[i])) * 0x0100'0193u;
        }
        n += take;
      }
      if (!ended || mark != *pl.type_mark) return missed(ParamMiss::Type);
    }
    p.block = *block;
    p.first = static_cast<std::uint32_t>(*first);
  }
  // The row references, a stretch a copy: each id above the one before, and each row's data one row's size on from
  // the last one's, the first at the place that the header gives. (So each lies in the block, by the header's end.)
  while (p.done < pl.rows) {
    const std::span<std::byte> room = scratch_->refs();
    const std::uint32_t take = std::min<std::uint32_t>(static_cast<std::uint32_t>(room.size()) / stride, pl.rows - p.done);
    if (take == 0) return PhaseA::Failed;
    if (read + take * stride > kProofBytes || reader_.bytes() + take * stride + kProofSpare > opts_.budget.bytes ||
        reader_.copies() + kProofCopies > opts_.budget.copies) {
      return PhaseA::Running;
    }
    read += take * stride;
    const std::span<std::byte> refs = room.first(std::size_t{take} * stride);
    if (!reader_.copy_into(gt, Group::Params, p.block + refs_off + std::uint64_t{p.done} * stride, refs, 4)) {
      fault(Group::Params);
      return PhaseA::Running;
    }
    for (std::uint32_t k = 0; k < take; ++k, ++p.done) {
      const ObjView ref(refs.subspan(std::size_t{k} * stride, stride));
      const auto id = ref.integer(b_.field(Fld::PrId)), at = ref.integer(b_.field(Fld::PrData));
      if (!id || *id < 0 || *id > 0xFFFF'FFFFLL || (p.done != 0 && *id <= p.ids[p.done - 1])) {
        return missed(ParamMiss::Order);
      }
      if (!at || *at != std::int64_t{p.first} + std::int64_t{pl.row_size} * p.done) return missed(ParamMiss::Size);
      p.ids[p.done] = static_cast<std::uint32_t>(*id);
    }
  }
  p.misses = 0;
  return PhaseA::Passed;
}

bool ErBackend::param_lookup(const GameThread& gt, proto::ParamKind kind, std::uint32_t id, proto::ParamRowInfo& out,
                             RowSeen& seen) {
  seen = RowSeen::Unread;
  out.param = kind;
  out.id = id;
  out.fields.clear();
  const ParamLayout* pl = d_.layout().find_param(proto::to_string(kind));
  const auto p = std::find_if(params_.begin(), params_.end(), [&](const ParamProof& q) { return q.layout == pl; });
  if (pl == nullptr || p == params_.end()) return true;  // the layout reads no such param: answered with nothing
  if (p->block == 0 || p->done != pl->rows) return false;  // not proved: prove_params comes first
  const auto at = std::lower_bound(p->ids.begin(), p->ids.end(), id);
  if (at == p->ids.end() || *at != id) {
    seen = RowSeen::Missing;
    return true;
  }
  // Its reference is read again, and still says what the proof read; then the row.
  const auto row = static_cast<std::uint32_t>(at - p->ids.begin());
  const auto ref = object(gt, Group::Params, Cls::ParamRow,
                          p->block + d_.layout().param_list()->refs_off + std::uint64_t{row} * b_.stride_of(Cls::ParamRow),
                          kParamRow);
  if (!ref) return false;
  const std::int64_t data = std::int64_t{p->first} + std::int64_t{pl->row_size} * row;
  if (ref->integer(b_.field(Fld::PrId)) != std::optional<std::int64_t>(id) ||
      ref->integer(b_.field(Fld::PrData)) != std::optional<std::int64_t>(data)) {
    p->block = 0;  // the table is another by now: proved again before the next look-up
    return false;
  }
  const std::span<std::byte> bytes = scratch_->slot(kRowData, pl->row_size);
  if (bytes.size() != pl->row_size ||
      !reader_.copy_into(gt, Group::Params, p->block + static_cast<std::uint64_t>(data), bytes)) {
    fault(Group::Params);
    return false;
  }
  const ObjView view(bytes);
  for (std::size_t k = 0; k < pl->fields.size() && k < 8; ++k) {
    (void)out.fields.try_push_back(
        proto::ParamField{static_cast<std::uint8_t>(k), view.integer(&pl->fields[k]).value_or(0)});
  }
  seen = RowSeen::Found;
  return true;
}

PhaseA ErBackend::params_phase_a(const GameThread& gt) {
  if (const PhaseA proved = prove_params(gt); proved != PhaseA::Passed) return proved;
  // The known rows are found (ids only, never text: the layout's [selftest]).
  for (const std::uint32_t id : d_.layout().selftest().npc_param_ids) {
    proto::ParamRowInfo row;
    RowSeen seen = RowSeen::Unread;
    if (!param_lookup(gt, proto::ParamKind::NpcParam, id, row, seen)) return PhaseA::Running;
    if (seen != RowSeen::Found) {
      const auto& tables = d_.layout().params();
      const auto npc = std::find_if(tables.begin(), tables.end(), [](const ParamLayout& p) {
        return p.name == proto::to_string(proto::ParamKind::NpcParam);
      });
      return miss_param(static_cast<std::size_t>(npc - tables.begin()), ParamMiss::Known);
    }
  }
  return PhaseA::Passed;
}

// ---- The place, by the rows of two tables ----

// Each table is proved as those of [param.*] are, and then what the place needs of its rows is kept: they do not change
// while the table stands. False while something of either is still to do; a table that fails its proof is let be for
// good and keeps no row, so that the other still answers.
bool ErBackend::place_rows_ready(const GameThread& gt) {
  std::uint32_t read = 0;
  for (PlaceTable& t : places_) {
    if (t.refused) continue;
    ParamMiss miss = ParamMiss::None;
    const std::uint64_t block = t.proof.block;
    const PhaseA proved = prove_rows(gt, t.proof, read, miss);
    if (t.proof.block != block) t.rows.clear();
    if (proved == PhaseA::Failed) {
      t.refused = true;
      t.rows.clear();
      continue;
    }
    if (proved != PhaseA::Passed) return false;
    const ParamLayout& pl = *t.proof.layout;
    const std::span<std::byte> room = scratch_->refs();
    while (t.rows.size() < pl.rows) {
      const auto done = static_cast<std::uint32_t>(t.rows.size());
      const std::uint32_t take = std::min(static_cast<std::uint32_t>(room.size()) / pl.row_size, pl.rows - done);
      if (take == 0) {
        t.refused = true;
        t.rows.clear();
        break;
      }
      const std::uint32_t bytes = take * pl.row_size;
      if (read + bytes > kProofBytes || reader_.bytes() + bytes + kProofSpare > opts_.budget.bytes ||
          reader_.copies() + kProofCopies > opts_.budget.copies) {
        return false;
      }
      read += bytes;
      const std::span<std::byte> chunk = room.first(bytes);
      if (!reader_.copy_into(gt, Group::Params, t.proof.block + t.proof.first + std::uint64_t{done} * pl.row_size, chunk)) {
        fault(Group::Params);
        return false;
      }
      for (std::uint32_t k = 0; k < take; ++k) {
        const ObjView row(chunk.subspan(std::size_t{k} * pl.row_size, pl.row_size));
        const auto map = static_cast<std::uint32_t>(row.integer(t.map).value_or(0));
        PlaceRow r;
        r.area = static_cast<std::uint8_t>(map);
        r.east = static_cast<std::uint8_t>(map >> 8);
        r.north = static_cast<std::uint8_t>(map >> 16);
        for (std::uint32_t c = 0; c < 3; ++c) r.pos[c] = row.f32(t.pos, c).value_or(std::numeric_limits<float>::quiet_NaN());
        r.name = static_cast<std::int32_t>(row.integer(t.name).value_or(0));
        r.flag = static_cast<std::uint32_t>(row.integer(t.flag).value_or(0));
        if (t.area != nullptr) r.area_name = static_cast<std::int32_t>(row.integer(t.area).value_or(0));
        t.rows.push_back(r);
      }
    }
  }
  return true;
}

PlaceSeen::State ErBackend::find_place(const GameThread& gt, std::uint64_t self) {
  const auto none = [this](PlaceSeen::State why) {
    place_known_ = false;
    near_place_.reset();
    near_area_.reset();
    near_lit_.reset();
    return why;
  };
  grace_way_.reset();  // measured at every read, from where the character stands now
  const auto measured = [this](std::uint32_t map, const std::array<float, 3>& pos) {
    if (near_lit_) grace_way_ = place_way(*near_lit_, map, pos);
  };
  if (places_.empty() || !book_.live(Group::Params) || !book_.live(Group::Flags)) return none(PlaceSeen::kUnplaced);
  const auto me = object(gt, Group::Player, Cls::PlayerCharacter, self, kPlayer, nullptr, false);
  if (!me) return none(PlaceSeen::kNowhere);
  const auto map = me->integer(b_.field(Fld::MapId));
  const FieldLayout* const at = b_.field(Fld::MapPos);
  const auto x = me->f32(at, 0), y = me->f32(at, 1), z = me->f32(at, 2);
  // (Nothing or all ones is no map: a loading screen, the title.)
  if (!map || *map == 0 || *map == 0xFFFF'FFFF || !x || !y || !z) return none(PlaceSeen::kNowhere);
  // Once a second, and at once on another map: the flags' way down their tree is long, and nobody walks far in one.
  const auto here = static_cast<std::uint32_t>(*map);
  const std::uint64_t now = now_ms();
  if (place_known_ && here == place_map_ && now - place_ms_ < kPlaceEveryMs) {
    measured(here, {*x, *y, *z});
    return near_place_ ? PlaceSeen::kFound : PlaceSeen::kNone;
  }
  if (!place_rows_ready(gt)) return none(PlaceSeen::kLater);
  const auto flags = item_object(gt, Group::Flags, Item::EventFlags);
  if (!flags || flags->integer(b_.field(Fld::Divisor)) != std::optional<std::int64_t>(kFlagDivisor)) {
    return none(PlaceSeen::kLater);
  }
  // Too little left of the reading for even one flag: asked again at the next, and what was found stands until then.
  const auto wait = [&] {
    if (!place_known_ || here != place_map_) return none(PlaceSeen::kLater);
    measured(here, {*x, *y, *z});
    return near_place_ ? PlaceSeen::kFound : PlaceSeen::kNone;
  };
  if (short_of(kFlagWalk)) return wait();
  const auto tree = flag_tree(gt, *flags);
  if (!tree) return none(PlaceSeen::kLater);

  class Asked final : public PlaceFlags {
   public:
    Asked(ErBackend& own, const GameThread& gt, const FlagTree& tree) : own_(own), gt_(gt), tree_(tree) {}
    [[nodiscard]] bool short_of_copies() const noexcept { return short_; }
    std::optional<bool> set(std::uint32_t flag) override {
      const std::uint32_t group = flag / kFlagDivisor, at = (flag % kFlagDivisor) / 8;
      // A place can wait, and a spent budget would drop the whole reading: what is left is looked at first.
      short_ = short_ || own_.short_of(kFlagWalk);
      if (short_) return std::nullopt;
      const auto block = own_.flag_block(gt_, tree_, group);
      if (!block) return std::nullopt;
      const auto byte = own_.reader_.copy<std::uint8_t>(gt_, Group::Flags, *block + at);
      if (!byte) {
        own_.fault(Group::Flags);
        return std::nullopt;
      }
      return ((*byte >> (7 - flag % 8)) & 1u) != 0;
    }

   private:
    ErBackend& own_;
    const GameThread& gt_;
    const FlagTree& tree_;
    bool short_ = false;
  } asked(*this, gt, *tree);

  const auto place = nearest_place(places_[0].rows, places_[1].rows, here, {*x, *y, *z}, asked);
  const auto lit = nearest_lit(places_[1].rows, here, {*x, *y, *z}, asked);
  if (reader_.spent()) return none(PlaceSeen::kLater);
  if (asked.short_of_copies()) return wait();
  near_place_ = place;
  near_lit_ = lit;
  near_area_ = nearest_area(places_[1].rows, here, {*x, *y, *z});
  measured(here, {*x, *y, *z});
  place_known_ = true;
  place_map_ = here;
  place_ms_ = now;
  return near_place_ ? PlaceSeen::kFound : PlaceSeen::kNone;
}

// ---- The core's look-ups, within the per-tick caps ----

void ErBackend::read_requests(const GameThread& gt, proto::WorldSnapshot& out) {
  // An ask that finds too little left waits for the next reading: a spent budget would drop this one and its answers.
  // Of what follows only phase B may take copies, and only until every group has passed it in this world.
  const auto room = [&](std::uint32_t need) {
    return reader_.copies_left() >= need + (phase_b_pending_ ? kAfterFlags : 0);
  };
  std::size_t done = 0;
  if (book_.live(Group::Text)) {
    // The asks wait until the texts have passed both tests: before, a table may be there that is not proved yet.
    const bool ready = ok(Group::Text) && book_.phase_b(Group::Text);
    const std::size_t take = std::min<std::size_t>({ready ? text_count_ : 0, opts_.text_per_tick, proto::kMaxNewText});
    for (; done < take && room(kTextCopies); ++done) {
      proto::TextEntry e;
      e.fmg = text_asks_[done].fmg;
      e.id = text_asks_[done].id;
      if (!text_lookup(gt, e.fmg, e.id, e)) break;
      (void)out.new_text.try_push_back(e);
    }
  } else {
    done = text_count_;  // text is off: the core falls back to its persona names (DESIGN §4.4)
  }
  std::move(text_asks_.begin() + static_cast<std::ptrdiff_t>(done), text_asks_.begin() + static_cast<std::ptrdiff_t>(text_count_),
            text_asks_.begin());
  text_count_ -= done;

  done = 0;
  const PhaseA proved =
      param_count_ != 0 && ok(Group::Params) && room(kProofCopies) ? prove_params(gt) : PhaseA::Running;
  if (proved == PhaseA::Failed) trip(Group::Params, GroupWhy::Proof);
  if (book_.live(Group::Params)) {
    if (proved != PhaseA::Passed) return;  // the asks wait for the proof
    const std::size_t take = std::min<std::size_t>({param_count_, opts_.params_per_tick, proto::kMaxNewParams});
    for (; done < take && room(kRowCopies); ++done) {
      proto::ParamRowInfo row;
      RowSeen seen = RowSeen::Unread;
      if (!param_lookup(gt, param_asks_[done].kind, param_asks_[done].id, row, seen)) break;
      // A row the table lacks is answered with no fields; one read whose fields the layout doesn't name, not at all.
      if (seen == RowSeen::Missing || row.fields.size() != 0) (void)out.new_params.try_push_back(row);
    }
  } else {
    done = param_count_;
  }
  std::move(param_asks_.begin() + static_cast<std::ptrdiff_t>(done),
            param_asks_.begin() + static_cast<std::ptrdiff_t>(param_count_), param_asks_.begin());
  param_count_ -= done;
}

}  // namespace en::gal
