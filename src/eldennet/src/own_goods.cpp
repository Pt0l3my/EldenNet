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
    case ByHand::MayBeWorn: return "may_be_worn";
    case ByHand::Stronger: return "stronger";
    case ByHand::Unsummed: return "unsummed";
    case ByHand::Nothing: return "nothing";
    case ByHand::Twin: return "twin";
  }
  return "none";
}

ByHand by_hand(const Wares::Good& good) noexcept {
  if (!good.worn) return ByHand::MayBeWorn;
  if (*good.worn) return ByHand::Worn;
  if (good.level != 0) return ByHand::Stronger;
  if (good.price < 0) return ByHand::Unsummed;
  if (good.price == 0) return ByHand::Nothing;
  return good.twin ? ByHand::Twin : ByHand::None;
}

void OwnList::open(std::uint64_t now_ms) {
  if (std::exchange(open_, true)) return;
  next_ms_ = now_ms;
}

void OwnList::close() {
  const std::uint32_t ref = ref_;
  const bool never = never_;
  *this = {};
  ref_ = ref;  // what is still under way answers nobody
  never_ = never;
}

void OwnList::tick(std::uint64_t now_ms) {
  if (!open_ || never_) return;
  if (asked_) {
    if (now_ms - asked_ms_ < kWaresLateMs) return;
    asked_ = false;  // nobody answered: a title, a loading
  }
  // Read once, it is looked at again only while it is to be seen.
  if (!again_ && (now_ms < next_ms_ || (!shown_ && noted_ && noted_->read))) return;
  again_ = false;
  WaresAsk a;
  a.kind = WaresAsk::Kind::Own;
  ref_ = (ref_ + 1) % kListRefs | kListRefs;
  a.ref = ref_;
  asked_ = true;
  asked_ms_ = now_ms;
  coming_.clear();
  lost_ = 0;
  ask_ = a;
}

void OwnList::told(const WaresTold& told, std::uint64_t now_ms) {
  if (!asked_ || told.ref != ref_) return;
  if (told.what == WaresTold::What::Own) {
    // Each part says how many were told before it: one that is missing makes the whole of it nothing.
    lost_ += told.row != coming_.size() ? 1 : 0;
    for (std::size_t i = 0; i < proto::own_count(told) && coming_.size() < proto::kOwnMost; ++i) {
      if (const auto one = proto::own_thing(told, i)) {
        coming_.push_back(*one);
      } else {
        ++lost_;
      }
    }
    return;
  }
  if (told.what != WaresTold::What::End) return;
  Note n;
  n.read = told.got == WaresTold::Got::Read && lost_ == 0 && told.row == coming_.size();
  n.miss = told.got == WaresTold::Got::Read ? proto::OwnMiss::None : static_cast<proto::OwnMiss>(told.number);
  n.things = static_cast<std::uint32_t>(coming_.size());
  n.ms = static_cast<std::uint32_t>(now_ms - asked_ms_);
  n.lost = lost_;
  over(n, now_ms);
}

void OwnList::over(Note n, std::uint64_t now_ms) {
  asked_ = false;
  next_ms_ = now_ms + kWaresLookMs;
  never_ = n.miss == proto::OwnMiss::NoLayout;
  if (n.read) {
    list_ = std::move(coming_);
    begun_ms_ = asked_ms_;
  }
  coming_ = {};
  if (!noted_ || noted_->read != n.read || noted_->miss != n.miss) note_ = n;
  noted_ = n;
}

void OwnGoods::open(std::uint64_t now_ms) {
  if (open_) return;
  open_ = true;
  since_ms_ = opened_ms_ = now_ms;
}

// What a thing is stays known. One that couldn't be read may be the next time.
void OwnGoods::close() {
  OwnGoods next;
  next.ref_ = ref_;  // what is still under way answers nobody
  next.valued_ = valued_;
  next.judged_ = judged_;
  next.waited_ = waited_;
  if (known_.size() <= kThingsKept) next.known_ = std::move(known_);
  std::erase_if(next.known_, [](const Known& k) { return !k.read; });
  *this = std::move(next);
}

void OwnGoods::valued(const Wares::Kinds& kinds, const Wares::Kinds& judged, std::uint64_t now_ms) {
  if (kinds == valued_ && judged == judged_) return;
  valued_ = kinds;
  judged_ = judged;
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
  if (!waited_ && now_ms - opened_ms_ >= kOwnWaitMs) {
    waited_ = true;
    if (listed_ && std::ranges::count(judged_, false) != 0) make_news(now_ms);
  }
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
    const auto kind = static_cast<std::size_t>(c.ware.kind);
    const std::int32_t* const sell = valued_[kind] && k->sell ? &*k->sell : nullptr;
    if (k->read && !judged_[kind]) {
      if (!waited_) {
        ++open;
        continue;
      }
      ++n.unjudged;
    }
    if (!k->read) {
      ++n.unread;
    } else if (k->good.name.empty()) {
      ++n.nameless;
    } else if (sell != nullptr && *sell < 0) {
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
      g.price = sell != nullptr && g.level == 0 ? *sell : -1;
      n.unsummed += g.price < 0 ? 1 : 0;
      n.worn += g.worn == true ? 1 : 0;
      n.may_be_worn += g.worn ? 0 : 1;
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
