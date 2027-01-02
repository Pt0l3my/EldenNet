// ErBackend's reader of a merchant's goods (O285; proposal 0024 §6; backend.hpp's ask_wares): the rows of the shops'
// table between two numbers, each with what the game knows of it at this moment, things by their kind and number alone, as
// the player's own are, and a thing's words. It is asked and
// answered as the talk's words are (talk_words.cpp): one ask at a time, some of it at the end of each reading, from what
// the reading's budget has left. The tables of [wares] are proved like the params', and apart from them: what fails here
// costs the wares, or one kind's pictures, and no group. Pure reads, no game function called, nothing allocated, nothing
// bought.
#include <algorithm>
#include <array>
#include <cstring>

#include "backend_slots.hpp"
#include "en/gal/backend.hpp"
#include "text_form.hpp"

namespace en::gal {

using proto::GameThread;
using proto::Group;
using proto::ItemKind;
using proto::WaresAsk;
using proto::WaresTold;
using roles::Fld;
using roles::Item;
using namespace slots;

namespace {

// The most copies one text takes: in each of four tables the way there, its head, the search of its groups and the
// entry, and then the string (talk_words.cpp's kLineCopies has three).
constexpr std::uint32_t kTextCopies = 150;
constexpr std::uint32_t kWalk = 48;                             // the flags' tree, the way down, the block
constexpr std::uint32_t kGoodCopies = kTextCopies + 2 * kWalk + 8;  // and the two rows with their references
constexpr std::uint32_t kProving = 128;                         // left of a reading, or no proof goes on in it
constexpr std::uint8_t kTries = 3;                              // readings, before what can't be read is told so

// A fault within it is no group's.
struct Quiet {
  bool& on;
  explicit Quiet(bool& q) : on(q) { on = true; }
  ~Quiet() { on = false; }
  Quiet(const Quiet&) = delete;
  Quiet& operator=(const Quiet&) = delete;
};

// What sort of thing it is, its tab, its place among others and what it sells for: by its number, and by its own row where
// that was read.
template <class Thing>
void sort_out(const Thing& of, std::uint32_t number, std::span<const std::byte> row, WaresTold& out) {
  std::optional<std::int64_t> group;
  if (const auto div = of.layout->div; div != 0) group = number / div % of.layout->mod;
  if (!row.empty()) {
    const ObjView own(row);
    if (of.group != nullptr) group = own.integer(of.group);
    const std::int64_t order = of.order != nullptr ? own.integer(of.order).value_or(0) : 0;
    if (order > 0 && order <= 0x7FFF'FFFF) out.order = static_cast<std::uint32_t>(order);
    if (const auto sell = of.sell != nullptr ? own.integer(of.sell) : std::nullopt) out.sell = static_cast<std::int32_t>(*sell);
  }
  if (group && *group >= 0) out.group = static_cast<std::uint32_t>(*group);
  const auto& groups = of.layout->groups;
  const auto tab = std::ranges::find_if(groups, [&](const auto& g) { return group && g.first == *group; });
  out.tab = tab != groups.end() ? tab->second : of.layout->tab;
}

// As many bytes of a row as an answer holds.
void put_row(std::span<const std::byte> row, WaresTold& out) {
  out.bytes = static_cast<std::uint32_t>(std::min(row.size(), out.raw.size()));
  std::ranges::copy(row.first(out.bytes), out.raw.begin());
}

}  // namespace

bool ErBackend::ask_wares(const WaresAsk& ask) noexcept {
  if (wares_busy_) return false;
  wares_ask_ = ask;
  wares_busy_ = true;
  wares_begun_ = false;
  wares_at_ = 0;
  wares_told_all_ = 0;
  wares_tries_ = 0;
  return true;
}

std::array<std::optional<std::uint32_t>, proto::kItemKinds> ErBackend::ware_places(std::string_view field) const noexcept {
  std::array<std::optional<std::uint32_t>, proto::kItemKinds> out{};
  const auto& wares = d_.layout().wares();
  for (std::size_t k = 0; wares && k < out.size(); ++k) {
    const FieldLayout* const at = wares->things[k] ? wares->things[k]->sheet.field(field) : nullptr;
    if (at != nullptr) out[k] = static_cast<std::uint32_t>(at->off);
  }
  return out;
}

ErBackend::WaresSeen ErBackend::wares_seen() const noexcept {
  const std::uint32_t v = wares_seen_.load(std::memory_order_relaxed);
  WaresSeen s;
  s.state = static_cast<WaresSeen::State>(v & 0xF);
  s.miss = static_cast<ParamMiss>(v >> 4 & 0xF);
  s.table = v >> 8;
  return s;
}

WaresTold& ErBackend::tell_ware(WaresTold::What what) noexcept {
  WaresTold& t = wares_tolds_[wares_told_n_++];
  t = WaresTold{};
  t.ref = wares_ask_.ref;
  t.what = what;
  return t;
}

// The shops' table first, then each kind's. A kind's that is not what the layout says is left out for good, and its
// goods are told without a picture; the shops' own turns the wares off.
PhaseA ErBackend::prove_wares(const GameThread& gt) {
  using State = WaresSeen::State;
  WareTables& w = *wares_;
  const auto say = [&](State state, ParamMiss miss, std::size_t table) {
    wares_seen_.store(static_cast<std::uint32_t>(state) | static_cast<std::uint32_t>(miss) << 4 |
                          static_cast<std::uint32_t>(table) << 8,
                      std::memory_order_relaxed);
  };
  const WaresSeen before = wares_seen();
  if (before.state == State::Unasked) say(State::Proving, ParamMiss::None, 0);
  std::uint32_t read = 0;
  ParamMiss miss = ParamMiss::None;
  const PhaseA shop = prove_rows(gt, w.shop, read, miss);
  if (shop == PhaseA::Failed) {
    w.off = true;
    say(State::Off, miss, 0);
  }
  if (shop != PhaseA::Passed) return shop;
  for (std::size_t k = 0; k < w.things.size(); ++k) {
    if (!w.things[k] || w.things[k]->off) continue;
    const PhaseA proved = prove_rows(gt, w.things[k]->sheet, read, miss);
    if (proved == PhaseA::Running) return proved;
    if (proved != PhaseA::Failed) continue;
    w.things[k]->off = true;
    if (wares_seen().miss == ParamMiss::None) say(State::Proving, miss, k + 1);
  }
  const WaresSeen now = wares_seen();
  if (now.state != State::Ready) say(State::Ready, now.miss, now.table);
  return PhaseA::Passed;
}

void ErBackend::read_wares(const GameThread& gt) {
  const Quiet quiet(quiet_);
  const auto over = [&](WaresTold::Got got) {
    tell_ware(WaresTold::What::End).got = got;
    wares_busy_ = false;
  };
  wares_from_ = reader_.copies();
  if (!wares_ || wares_->off || !book_.live(Group::Text) || !book_.live(Group::Params)) {
    return over(WaresTold::Got::Unread);
  }
  // As for the talk's words: until these groups have passed their tests a table may be one still being filled.
  if (!ok(Group::Text) || !book_.phase_b(Group::Text) || !ok(Group::Params) || !room_for(kProving)) return;
  if (wares_ask_.kind == WaresAsk::Kind::Words) return read_ware_words(gt);
  if (wares_ask_.kind == WaresAsk::Kind::Own) return read_own(gt);
  const PhaseA proved = prove_wares(gt);
  if (proved == PhaseA::Failed) return over(WaresTold::Got::Unread);
  if (proved != PhaseA::Passed) return;
  if (wares_ask_.kind == WaresAsk::Kind::Rows) return read_ware_rows(gt);
  if (wares_ask_.kind == WaresAsk::Kind::Things) return read_ware_things(gt);
  read_goods(gt);
}

PhaseA ErBackend::shops_alone(const GameThread& gt, std::vector<ShopRow>& out) {
  // By ItemKind: what stands in the four highest bits of a thing's number.
  static constexpr std::array<std::uint32_t, proto::kItemKinds> kTags{4, 0, 1, 2, 8};
  if (inert_ || !wares_ || wares_->off || !book_.live(Group::Params)) return PhaseA::Failed;
  if (b_.stride_of(roles::Cls::ParamRow) == 0) return PhaseA::Failed;
  const Quiet quiet(quiet_);
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  ParamProof& shop = wares_->shop;
  std::uint32_t read = 0;
  ParamMiss miss = ParamMiss::None;
  if (const PhaseA proved = prove_rows(gt, shop, read, miss); proved != PhaseA::Passed) {
    out.clear();
    return proved;
  }
  const ParamLayout& pl = *shop.layout;
  const std::span<std::byte> room = scratch_->refs();
  const auto most = static_cast<std::uint32_t>(room.size() / pl.row_size);
  if (most == 0 || wares_->thing == nullptr || wares_->kind == nullptr) return PhaseA::Failed;
  while (out.size() < pl.rows) {
    const auto from = static_cast<std::uint32_t>(out.size());
    const std::span<std::byte> some = room.first(std::size_t{std::min(most, pl.rows - from)} * pl.row_size);
    if (reader_.bytes() + some.size() > opts_.budget.bytes) return PhaseA::Running;
    if (reader_.copies() + 8 > opts_.budget.copies) return PhaseA::Running;
    if (!reader_.copy_into(gt, Group::Params, shop.block + shop.first + std::uint64_t{from} * pl.row_size, some)) {
      fault(Group::Params);
      return PhaseA::Running;
    }
    for (std::size_t at = 0; at < some.size(); at += pl.row_size) {
      const ObjView row(some.subspan(at, pl.row_size));
      const std::int64_t thing = row.integer(wares_->thing).value_or(-1), kind = row.integer(wares_->kind).value_or(-1);
      const auto of = std::ranges::find_if(wares_->things, [&](const auto& t) { return t && t->kind == kind; });
      const bool known = of != wares_->things.end() && thing > 0 && thing < 0x1000'0000;
      const std::uint32_t tag = known ? kTags[static_cast<std::size_t>(of - wares_->things.begin())] << 28 : 0;
      out.push_back({shop.ids[out.size()], known ? static_cast<std::uint32_t>(thing) | tag : 0});
    }
  }
  return PhaseA::Passed;
}

// Whether one more answer, which may take `need` copies, is begun in this reading.
bool ErBackend::wares_room(std::uint32_t need) const noexcept {
  return room_for(need) && reader_.copies() - wares_from_ < kWaresShare;
}

void ErBackend::read_goods(const GameThread& gt) {
  const std::vector<std::uint32_t>& ids = wares_->shop.ids;
  if (!wares_begun_) {
    wares_at_ = static_cast<std::uint32_t>(std::ranges::lower_bound(ids, wares_ask_.first) - ids.begin());
    wares_begun_ = true;
  }
  while (wares_told_n_ < kWaresTick) {
    const bool more = wares_at_ < ids.size() && ids[wares_at_] <= wares_ask_.last;
    if (!more || wares_told_all_ == proto::kWaresMost) {
      tell_ware(WaresTold::What::End).got = more ? WaresTold::Got::More : WaresTold::Got::Read;
      wares_busy_ = false;
      return;
    }
    // The flags are read as long as their group stands; until it has passed its tests they wait.
    if (book_.live(Group::Flags) && (!ok(Group::Flags) || !book_.phase_b(Group::Flags))) return;
    if (!wares_room(kGoodCopies)) return;
    WaresTold& t = tell_ware(WaresTold::What::Good);
    quiet_hurt_ = false;
    if (!read_good(gt, ids[wares_at_], t) && ++wares_tries_ < kTries) {
      --wares_told_n_;  // the next reading tries it again
      return;
    }
    wares_tries_ = 0;
    ++wares_at_;
    ++wares_told_all_;
  }
}

bool ErBackend::read_good(const GameThread& gt, std::uint32_t row, WaresTold& out) {
  WareTables& w = *wares_;
  out.row = row;
  out.got = WaresTold::Got::Unread;
  std::span<const std::byte> bytes;
  RowSeen seen = RowSeen::Unread;
  if (!row_lookup(gt, w.shop, row, bytes, seen)) return false;
  if (seen != RowSeen::Found) return true;
  // All of it is taken now: the next row looked up lies in the same place.
  const ObjView view(bytes);
  const auto number = [&](const FieldLayout* f) { return f == nullptr ? std::nullopt : view.integer(f); };
  const std::int64_t thing = number(w.thing).value_or(-1), kind = number(w.kind).value_or(-1);
  const auto price = number(w.price), coin = number(w.coin), amount = number(w.amount), set = number(w.set);
  const auto own = number(w.icon), offer = number(w.offer), stock = number(w.stock);
  if (thing < 0 || thing > 0x7FFF'FFFF) return true;
  out.number = static_cast<std::uint32_t>(thing);
  if (price) out.price = static_cast<std::int32_t>(*price);
  if (coin) out.coin = static_cast<std::uint8_t>(*coin);
  if (amount) out.amount = static_cast<std::int16_t>(*amount);
  if (set) out.set = static_cast<std::uint16_t>(*set);

  if (offer && *offer > 0) out.offer_flag = static_cast<std::uint32_t>(*offer);
  if (stock && *stock > 0) out.stock_flag = static_cast<std::uint32_t>(*stock);

  bool whole = true;
  if (offer && *offer <= 0) {
    out.offered = true;
  } else if (offer && book_.live(Group::Flags)) {
    const auto bits = flag_bits(gt, static_cast<std::uint32_t>(*offer));
    if (bits) out.offered = (*bits & 0x80) != 0;
    whole = whole && bits.has_value();
  }
  if (stock && *stock > 0 && book_.live(Group::Flags)) {
    out.sold = flag_bits(gt, static_cast<std::uint32_t>(*stock));
    whole = whole && out.sold.has_value();
  }

  const auto k = std::ranges::find_if(w.things, [&](const auto& t) { return t && t->kind == kind; });
  if (k != w.things.end()) whole = read_thing(gt, static_cast<ItemKind>(k - w.things.begin()), out.number, out) && whole;
  if (own && *own > 0) out.icon = static_cast<std::uint32_t>(*own);
  if (whole) out.got = WaresTold::Got::Read;
  return whole;
}

bool ErBackend::read_thing(const GameThread& gt, ItemKind of, std::uint32_t number, WaresTold& out, bool raw) {
  auto& t = *wares_->things[static_cast<std::size_t>(of)];
  out.thing = of;
  out.number = number;
  bool whole = true;
  std::span<const std::byte> bytes, own_row;
  const std::uint32_t name = proto::item_name_id(of, number);
  if (!t.off && t.icon != nullptr) {
    RowSeen seen = RowSeen::Unread;
    whole = row_lookup(gt, t.sheet, name, bytes, seen);
    if (seen == RowSeen::Found) {
      const std::int64_t icon = ObjView(bytes).integer(t.icon).value_or(0);
      if (icon > 0) out.icon = static_cast<std::uint32_t>(icon);
      own_row = bytes;
    }
  }
  sort_out(t, number, own_row, out);
  if (raw) put_row(own_row, out);
  const auto& names = d_.layout().fmg()->item_names[static_cast<std::size_t>(of)];
  return ware_text(gt, names, name, out.text) != WareText::Unread && whole;
}

// What each of the things asked for is, in their order: as many a reading as fit.
void ErBackend::read_ware_things(const GameThread& gt) {
  const std::size_t all = std::min<std::size_t>(wares_ask_.how_many, wares_ask_.some.size());
  while (wares_told_n_ < kWaresTick) {
    if (wares_at_ == all) {
      tell_ware(WaresTold::What::End).got = WaresTold::Got::Read;
      wares_busy_ = false;
      return;
    }
    if (!wares_room(kGoodCopies)) return;
    const proto::WareThing thing = wares_ask_.some[wares_at_];
    WaresTold& t = tell_ware(WaresTold::What::Good);
    t.row = wares_at_;
    t.number = thing.number;
    t.got = WaresTold::Got::Unread;
    const auto k = static_cast<std::size_t>(thing.kind);
    if (k < proto::kItemKinds && wares_->things[k]) {  // one that the layout doesn't have is told as not read
      quiet_hurt_ = false;
      const bool read = read_thing(gt, thing.kind, thing.number, t, wares_ask_.raw);
      if (!read && ++wares_tries_ < kTries) {
        --wares_told_n_;
        return;
      }
      if (read) t.got = WaresTold::Got::Read;
    }
    wares_tries_ = 0;
    ++wares_at_;
  }
}

// The bytes of a kind's own rows, by their places in its table, and how each would be sorted: as many as asked for, a
// constant step apart.
void ErBackend::read_ware_rows(const GameThread& gt) {
  const auto& thing = wares_->things[static_cast<std::size_t>(wares_ask_.thing)];
  const auto over = [&](WaresTold::Got got) {
    tell_ware(WaresTold::What::End).got = got;
    wares_busy_ = false;
  };
  if (!thing || thing->off) return over(WaresTold::Got::Unread);
  if (!wares_begun_) {
    wares_at_ = wares_ask_.first;
    wares_begun_ = true;
  }
  const std::size_t to = std::min<std::size_t>(thing->sheet.ids.size(), std::size_t{wares_ask_.last} + 1);
  const std::size_t n = to > wares_ask_.first ? to - wares_ask_.first : 0;
  const std::size_t step = std::max<std::size_t>(1, n / std::max(1u, wares_ask_.number));
  while (wares_told_n_ < kWaresTick) {
    if (wares_at_ >= to) return over(WaresTold::Got::Read);
    if (!wares_room(kGoodCopies)) return;
    std::span<const std::byte> bytes;
    RowSeen seen = RowSeen::Unread;
    const std::uint32_t row = thing->sheet.ids[wares_at_];
    const bool read = row_lookup(gt, wares_->things[static_cast<std::size_t>(wares_ask_.thing)]->sheet, row, bytes, seen);
    if (!read && ++wares_tries_ < kTries) return;
    wares_tries_ = 0;
    WaresTold& t = tell_ware(WaresTold::What::Raw);
    t.row = row;
    t.got = read && seen == RowSeen::Found ? WaresTold::Got::Read : WaresTold::Got::Unread;
    if (t.got == WaresTold::Got::Read) {
      put_row(bytes, t);
      sort_out(*thing, row, bytes, t);
    }
    wares_at_ += static_cast<std::uint32_t>(step);
  }
}

std::optional<std::uint8_t> ErBackend::flag_bits(const GameThread& gt, std::uint32_t id) {
  const auto flags = item_object(gt, Group::Flags, Item::EventFlags);
  const auto tree = flags && flags->integer(b_.field(Fld::Divisor)) == std::optional<std::int64_t>(kFlagDivisor)
                        ? flag_tree(gt, *flags)
                        : std::nullopt;
  if (!tree || tree->head == 0 || tree->holder == 0) return std::nullopt;
  quiet_hurt_ = false;
  const auto at = flag_block(gt, *tree, id / kFlagDivisor);
  if (quiet_hurt_) return std::nullopt;
  if (!at) return 0;  // a flag of a group that the game doesn't hold reads false (ARCH §6.9)
  const std::span<std::byte> block = scratch_->block();
  if (!reader_.copy_into(gt, Group::Flags, *at, block)) return std::nullopt;
  std::uint32_t bits = 0;
  for (std::uint32_t i = 0; i < proto::kWareSoldBits; ++i) {
    const std::uint32_t in = id % kFlagDivisor + i;
    if (in >= kFlagDivisor) {
      bits <<= proto::kWareSoldBits - i;  // those in the next group are not read, and count as not set
      break;
    }
    bits = bits << 1 | (std::to_integer<unsigned>(block[in / 8]) >> (7 - in % 8) & 1u);
  }
  return static_cast<std::uint8_t>(bits);
}

ErBackend::WareText ErBackend::ware_text(const GameThread& gt, const std::vector<std::uint32_t>& tables,
                                         std::uint32_t id, proto::FixedString<proto::kWareText>& out) {
  // The room of the proofs' stretches holds the string, as it does the talk's.
  const std::span<std::byte> room = scratch_->refs().first(2 * (proto::kWareUnits + 1));
  for (const std::uint32_t table : tables) {
    if (text_refused(table)) continue;
    const auto units = text_units(gt, table, id, room);
    if (!units) return WareText::Unread;
    if (units->data() == nullptr) continue;
    std::array<char16_t, proto::kWareUnits> text{};
    (void)text_of(*units, text);
    const std::size_t n = said(std::span<char16_t>(text).first(std::min(units->size() / 2, text.size())));
    if (n == 0) continue;
    // Cut nowhere: words that don't fit whole are words not read.
    if (to_utf8(std::span<const char16_t>(text.data(), n), out)) return WareText::Read;
    out = {};
    return WareText::Unread;
  }
  return WareText::None;
}

// A thing's short text, its long one, and the end; or those of each of the things asked for, as many a reading as fit.
// The tables are proved first, some of them a reading; one that is not in the form is left out.
void ErBackend::read_ware_words(const GameThread& gt) {
  const auto over = [&](WaresTold::Got got) {
    tell_ware(WaresTold::What::End).got = got;
    wares_busy_ = false;
  };
  const bool many = wares_ask_.how_many != 0;
  const std::size_t all = many ? std::min<std::size_t>(wares_ask_.how_many, wares_ask_.some.size()) : 1;
  std::uint32_t read = 0;
  while (wares_at_ < 2 * all) {
    const proto::WareThing of =
        many ? wares_ask_.some[wares_at_ / 2] : proto::WareThing{wares_ask_.thing, wares_ask_.number};
    const auto kind = static_cast<std::size_t>(of.kind);
    if (kind >= wares_->things.size() || !wares_->things[kind]) {
      if (!many) return over(WaresTold::Got::Unread);
      wares_at_ = (wares_at_ / 2 + 1) * 2;  // nothing is told of it
      continue;
    }
    for (TextProof& p : wares_->things[kind]->texts) {
      if (p.refused) continue;
      TextMiss why = TextMiss::None;
      const TextStep step = prove_table(gt, p, read, why);
      if (step == TextStep::Running) return;
      p.refused = step == TextStep::Missed;
    }
    if (wares_told_n_ == kWaresTick || !wares_room(kTextCopies)) return;
    const bool brief = wares_at_ % 2 == 0;
    const auto& layout = *d_.layout().wares()->things[kind];
    WaresTold& t = tell_ware(brief ? WaresTold::What::Short : WaresTold::What::Long);
    t.row = wares_at_ / 2;
    const std::uint32_t id = proto::item_name_id(of.kind, of.number);
    const WareText got = ware_text(gt, brief ? layout.infos : layout.words, id, t.text);
    if (got != WareText::Read) --wares_told_n_;
    if (got == WareText::Unread && ++wares_tries_ < kTries) return;
    wares_tries_ = 0;
    ++wares_at_;
  }
  if (wares_told_n_ < kWaresTick) over(WaresTold::Got::Read);
}

}  // namespace en::gal
