// What the player carries, to sell from (own_goods.hpp).
#include "en/shell/own_goods.hpp"

#include <algorithm>
#include <map>
#include <span>
#include <string>
#include <tuple>
#include <unordered_set>

namespace en::shell {

using proto::WareThing;
using proto::WaresAsk;
using proto::WaresTold;

namespace {

std::tuple<proto::ItemKind, std::uint32_t> key(const WareThing& w) noexcept { return {w.kind, w.number}; }

}  // namespace

std::uint32_t ware_level(const WareThing& ware) noexcept { return ware.number - proto::item_name_id(ware.kind, ware.number); }

std::string_view to_string(ByHand b) noexcept {
  switch (b) {
    case ByHand::None: return "none";
    case ByHand::Worn: return "worn";
    case ByHand::Stronger: return "stronger";
    case ByHand::Unsummed: return "unsummed";
    case ByHand::Twin: return "twin";
  }
  return "none";
}

ByHand by_hand(const Wares::Good& good) noexcept {
  if (good.worn) return ByHand::Worn;
  if (good.level != 0) return ByHand::Stronger;
  if (good.price < 0) return ByHand::Unsummed;
  return good.twin ? ByHand::Twin : ByHand::None;
}

void OwnGoods::open(std::uint64_t now_ms) {
  if (open_) return;
  open_ = true;
  since_ms_ = now_ms;
}

void OwnGoods::close() {
  const std::uint32_t ref = ref_;
  const Wares::Kinds valued = valued_;
  *this = {};
  ref_ = ref;  // what is still under way answers nobody
  valued_ = valued;
}

void OwnGoods::valued(const Wares::Kinds& kinds, std::uint64_t now_ms) {
  if (kinds == valued_) return;
  valued_ = kinds;
  if (listed_) make_news(now_ms);
}

const OwnGoods::Known* OwnGoods::known(const WareThing& ware) const {
  const auto at = std::ranges::lower_bound(known_, key(ware), {}, [](const Known& k) { return key(k.ware); });
  return at != known_.end() && at->ware == ware ? &*at : nullptr;
}

void OwnGoods::carried(std::vector<Carried> all, std::uint64_t now_ms) {
  if (!open_ || (listed_ && all == all_)) return;
  if (all.size() > kCarriedMost) all.resize(kCarriedMost);
  if (std::exchange(listed_, true)) since_ms_ = now_ms;
  all_ = std::move(all);
  make_news(now_ms);
  if (!asked_ && again_ms_ == 0) next(now_ms);
}

// The things of the list that nothing is known of yet, as many as one question takes: the goods first, whose tab is the
// first one, then kind after kind.
void OwnGoods::next(std::uint64_t now_ms) {
  WaresAsk a;
  a.kind = WaresAsk::Kind::Things;
  for (std::size_t kind = 0; kind < proto::kItemKinds; ++kind) {
    for (const Carried& c : all_) {
      if (a.how_many == a.some.size()) break;
      const auto so_far = std::span(a.some).first(a.how_many);
      if (static_cast<std::size_t>(c.ware.kind) != kind || c.many == 0 || known(c.ware) != nullptr ||
          std::ranges::find(so_far, c.ware) != so_far.end()) {
        continue;
      }
      a.some[a.how_many++] = c.ware;
    }
  }
  asked_.reset();
  ask_.reset();
  if (a.how_many == 0) return;
  ref_ = (ref_ + 1) % kOwnRefs | kOwnRefs;
  a.ref = ref_;
  things_asked_ += a.how_many;
  asked_ms_ = now_ms;
  ask_ = asked_ = a;
}

void OwnGoods::told(const WaresTold& told, std::uint64_t now_ms) {
  if (!asked_ || told.ref != asked_->ref) return;
  if (told.what == WaresTold::What::Good && told.row < asked_->how_many) {
    Known k;
    k.ware = asked_->some[told.row];
    // An answer about another thing than this one is none.
    k.read = told.got == WaresTold::Got::Read && told.thing == k.ware.kind && told.number == k.ware.number;
    k.good.thing = k.ware.kind;
    k.good.number = k.ware.number;
    k.good.level = ware_level(k.ware);
    k.good.tab = told.tab;
    k.good.name = std::string(told.text.view());
    k.good.icon = told.icon;
    k.good.order = told.order;
    k.sell = told.sell;
    const auto at = std::ranges::lower_bound(known_, key(k.ware), {}, [](const Known& o) { return key(o.ware); });
    if (at == known_.end() || at->ware != k.ware) known_.insert(at, std::move(k));
    return;
  }
  if (told.what != WaresTold::What::End) return;
  if (told.got == WaresTold::Got::Unread) {  // the tables themselves: not proved yet, or no longer
    asked_.reset();
    again_ms_ = now_ms + kWaresLookMs;
    return;
  }
  // A thing that wasn't told of is none that can be read: it isn't asked for again, or the questions would never end.
  for (const WareThing& w : std::span(asked_->some).first(asked_->how_many)) {
    const auto at = std::ranges::lower_bound(known_, key(w), {}, [](const Known& o) { return key(o.ware); });
    if (at == known_.end() || at->ware != w) known_.insert(at, Known{w, false, {}, std::nullopt});
  }
  next(now_ms);
  make_news(now_ms);
}

void OwnGoods::tick(std::uint64_t now_ms) {
  if (!open_) return;
  const bool late = asked_ && now_ms >= asked_ms_ + kWaresLateMs;  // nobody answered
  if (!late && (again_ms_ == 0 || now_ms < again_ms_)) return;
  again_ms_ = 0;
  next(now_ms);
}

void OwnGoods::make_news(std::uint64_t now_ms) {
  News out;
  Note n;
  n.carried = static_cast<std::uint32_t>(all_.size());
  std::unordered_set<std::uint32_t> ones;
  std::map<std::tuple<proto::ItemKind, std::uint32_t>, std::uint32_t> numbers;
  for (const Carried& c : all_) numbers[key(c.ware)] += c.many != 0 ? 1 : 0;
  std::size_t open = 0;
  for (const Carried& c : all_) {
    if (c.many == 0) continue;
    const Known* const k = known(c.ware);
    if (k == nullptr) {
      ++open;
      continue;
    }
    const std::optional<std::int32_t> sell = valued_[static_cast<std::size_t>(c.ware.kind)] ? k->sell : std::nullopt;
    if (!k->read) {
      ++n.unread;
    } else if (k->good.name.empty()) {
      ++n.nameless;
    } else if (sell && *sell < 0) {
      ++n.kept;
    } else if (!ones.insert(c.one).second) {
      ++n.twice;
    } else {
      Wares::Good g = k->good;
      g.row = c.one;
      g.at = static_cast<std::uint32_t>(&c - all_.data());
      g.many = c.many;
      g.worn = c.worn;
      g.twin = numbers[key(c.ware)] > 1;
      // Whether a stronger weapon sells for more than the table's sum nobody has seen yet.
      g.price = sell && g.level == 0 ? *sell : -1;
      n.unsummed += g.price < 0 ? 1 : 0;
      n.worn += g.worn ? 1 : 0;
      n.stronger += g.level != 0 ? 1 : 0;
      n.by_hand += by_hand(g) != ByHand::None ? 1 : 0;
      out.goods.push_back(std::move(g));
    }
  }
  out.carried = all_.size();
  out.whole = open == 0;
  if (out.whole) {  // once for each list, for nothing more is told of it then
    n.held = static_cast<std::uint32_t>(out.goods.size());
    n.asked = things_asked_;
    n.ms = static_cast<std::uint32_t>(now_ms - since_ms_);
    note_ = n;
  }
  news_ = std::move(out);
}

}  // namespace en::shell
