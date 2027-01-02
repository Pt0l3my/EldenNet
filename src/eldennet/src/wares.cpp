// A merchant's goods as GraceUI's grid (wares.hpp).
#include "en/shell/wares.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <nlohmann/json.hpp>
#include <set>
#include <tuple>
#include <utility>

#include "en/shell/for_sale.hpp"

namespace en::shell {

using proto::WareTab;
using proto::WaresAsk;
using proto::WaresTold;

namespace {

static_assert(std::size(Wares::Note{}.things) == proto::kItemKinds + 1);

// The kinds the player turns between: fewer than the game's own windows have, for a merchant has little of most of them
// (the owner, 2027-01-01). In the grid's order.
enum class Shelf : std::uint8_t { Tools, Upgrades, Keys, Magic, Ashes, Weapons, Arrows, Armour, Talismans };
struct ShelfWords {
  Shelf shelf;
  std::string_view id;     // in the grid
  std::string_view label;  // over its goods; and in its place, until it has a picture, so a short one
};
constexpr std::array<ShelfWords, 9> kShelves{{
    {Shelf::Tools, "tools", "Tools"},
    {Shelf::Upgrades, "upgrades", "Upgrades"},
    {Shelf::Keys, "keys", "Key items"},
    {Shelf::Magic, "magic", "Magic"},
    {Shelf::Ashes, "ashes", "Ashes"},
    {Shelf::Weapons, "weapons", "Weapons"},
    {Shelf::Arrows, "arrows", "Arrows"},
    {Shelf::Armour, "armour", "Armour"},
    {Shelf::Talismans, "talismans", "Talismans"},
}};
static_assert(std::ranges::all_of(kShelves, [](const ShelfWords& w) {
  return &w - kShelves.data() == static_cast<std::ptrdiff_t>(w.shelf);
}));

struct TabWords {
  WareTab tab;
  Shelf shelf;
  std::string_view one;  // what one of them is
};
constexpr std::array<TabWords, proto::kWareTabs.size()> kTabs{{
    {WareTab::Tools, Shelf::Tools, "Tool"},
    {WareTab::Spirits, Shelf::Ashes, "Spirit ashes"},
    {WareTab::Crafting, Shelf::Tools, "Crafting material"},
    {WareTab::Upgrading, Shelf::Upgrades, "Upgrade material"},
    {WareTab::Keys, Shelf::Keys, "Key item"},
    {WareTab::Sorceries, Shelf::Magic, "Sorcery"},
    {WareTab::Incantations, Shelf::Magic, "Incantation"},
    {WareTab::WarAshes, Shelf::Ashes, "Ash of war"},
    {WareTab::Melee, Shelf::Weapons, "Weapon"},
    {WareTab::Ranged, Shelf::Weapons, "Ranged weapon or catalyst"},
    {WareTab::Ammunition, Shelf::Arrows, "Arrows and bolts"},
    {WareTab::Shields, Shelf::Weapons, "Shield or torch"},
    {WareTab::Head, Shelf::Armour, "Head armour"},
    {WareTab::Body, Shelf::Armour, "Body armour"},
    {WareTab::Hands, Shelf::Armour, "Hand armour"},
    {WareTab::Legs, Shelf::Armour, "Leg armour"},
    {WareTab::Talismans, Shelf::Talismans, "Talisman"},
    {WareTab::Notes, Shelf::Tools, "Note"},
}};
static_assert(std::ranges::all_of(kTabs, [](const TabWords& t) { return &t - kTabs.data() == static_cast<std::ptrdiff_t>(t.tab); }));

// Which shelf a good stands on; none: under "All goods" alone.
const ShelfWords* shelf_of(const Wares::Good& g) {
  return g.tab ? &kShelves[static_cast<std::size_t>(kTabs[static_cast<std::size_t>(*g.tab)].shelf)] : nullptr;
}

// "1,240"
std::string figure(std::uint64_t n) {
  std::string out = std::to_string(n);
  for (std::size_t at = out.size(); at > 3; at -= 3) out.insert(at - 3, 1, ',');
  return out;
}

// The kind of a tab: a kind with more goods than one list holds has tabs of its own for the rest, "weapons_2" and so on.
std::string_view kind_of(std::string_view tab) noexcept { return tab.substr(0, tab.find('_')); }

template <class In, class Id>
bool there_is(const In& in, std::string_view id, Id of) {
  return std::ranges::any_of(in, [&](const auto& one) { return one.*of == id; });
}

constexpr std::string_view kOthers = "others";  // of no kind that is known, where there is no tab for all

bool starts_character(char c) noexcept { return (static_cast<unsigned char>(c) & 0xC0u) != 0x80u; }

}  // namespace

std::string cut_words(std::string_view words, std::size_t most) {
  std::size_t characters = 0, end = 0;
  for (; end < words.size(); ++end) {
    if (starts_character(words[end]) && characters++ == most) break;
  }
  if (end == words.size()) return std::string(words);
  const std::string_view fits = words.substr(0, end);
  // The last sentence that ends in it: one that is whole says more than a longer one that breaks off.
  std::size_t stop = std::string_view::npos;
  for (std::size_t i = fits.size(); i-- > 1;) {
    if (fits[i] == ' ' && (fits[i - 1] == '.' || fits[i - 1] == '!' || fits[i - 1] == '?')) {
      stop = i;
      break;
    }
  }
  if (stop != std::string_view::npos && stop >= fits.size() / 3) return std::string(fits.substr(0, stop));
  // Else as many whole words as leave room for the mark behind them.
  std::size_t at = fits.rfind(' ');
  if (at == std::string_view::npos || at == 0) {
    at = fits.size();
    do {
      --at;
    } while (at > 0 && !starts_character(fits[at]));
  }
  return std::string(fits.substr(0, at)) + "\xE2\x80\xA6";
}

std::uint32_t ware_sold(std::uint8_t flags, std::uint32_t amount) noexcept {
  const int width = std::min(static_cast<int>(std::bit_width(amount)), static_cast<int>(proto::kWareSoldBits));
  std::uint32_t sold = 0;
  for (int i = 0; i < width; ++i) sold |= (flags >> (7 - i) & 1u) << i;
  return std::min(sold, amount);
}

void Wares::open(std::uint32_t first, std::uint32_t last, std::string title, std::uint64_t now_ms) {
  if (open_ && !own_ && first == first_ && last == last_) {
    if (title != title_) {
      title_ = std::move(title);
      body_new_ = true;
    }
    return;
  }
  close(now_ms);
  open_ = true;
  first_ = first;
  last_ = last;
  title_ = std::move(title);
  opened_ms_ = looked_ms_ = now_ms;
  look(now_ms);
}

void Wares::open_own(std::string title, std::uint64_t now_ms) {
  if (open_ && own_) {
    if (title != title_) {
      title_ = std::move(title);
      body_new_ = true;
    }
    return;
  }
  close(now_ms);
  open_ = own_ = true;
  title_ = std::move(title);
  opened_ms_ = looked_ms_ = now_ms;
}

void Wares::own(std::vector<Good> goods, std::size_t carried, bool whole, std::uint64_t now_ms) {
  if (!open_ || !own_) return;
  now_ms_ = now_ms;
  unread_ = false;
  if (whole != whole_ || carried != carried_) body_new_ = true;
  whole_ = whole;
  carried_ = carried;
  put_in_order(goods, ordered_);
  const bool changed = goods != goods_;
  goods_ = std::move(goods);
  if (!std::exchange(known_, true)) body_now_ = true;
  stay_on_a_tab();
  if (!changed) return;
  body_new_ = true;
  if (shown_) place_cells();
}

void Wares::own_unread(std::uint64_t now_ms) {
  if (!open_ || !own_ || std::exchange(unread_, true)) return;
  body_new_ = body_now_ = true;
  Note n = note("unread");
  n.ms = static_cast<std::uint32_t>(now_ms - opened_ms_);
  notes_.push_back(n);
}

void Wares::look(std::uint64_t now_ms) {
  WaresAsk ask;
  ask.ref = next_ref();
  ask.first = first_;
  ask.last = last_;
  asked_ = Asked::Goods;
  asked_ref_ = ask.ref;
  asked_ms_ = now_ms;
  coming_.clear();
  counts_ = {};
  ask_ = ask;
}

void Wares::show(bool shown, std::uint64_t now_ms) {
  if (!open_ || shown == shown_) return;
  if (!shown) {
    Note n = note("shown");
    n.turns = turns_;
    n.ms = static_cast<std::uint32_t>(now_ms - shown_ms_);
    notes_.push_back(n);
    left_ = Left{own_, first_, tab_, pressed_ ? pressed_ : marked_, now_ms};
    forget_shown();
    return;
  }
  shown_ = true;
  shown_ms_ = now_ms;
  const auto left = std::exchange(left_, std::nullopt);
  const bool again = left && left->own == own_ && (own_ || left->first == first_) && now_ms - left->ms < kWaresBackMs;
  back_ = again ? left->tab : std::string();
  marked_ = again ? left->row : std::nullopt;
  pressed_.reset();
  tab_ = back_.empty() ? std::string(kAll) : back_;
  if (!own_ && !back_.empty()) {  // the last of that kind may have gone since
    const std::vector<Page> there = pages();
    const auto p = std::ranges::find(there, tab_, &Page::id);
    if (known_ && (p == there.end() || p->goods.empty())) tab_ = back_ = std::string(kAll);
  }
  turns_ = 0;
  sheet_wait_ms_ = kWaresSheetMs;
  stay_on_a_tab();
  body_new_ = body_now_ = true;
  place_cells();
}

// The sheet goes, and the goods stay, with their words and their pictures, for the player may ask for them again. That
// a picture didn't come may have been the reader's trouble: it is asked for once more then.
void Wares::forget_shown() {
  shown_ = false;
  if (asked_ == Asked::Words) {
    asked_ = Asked::Nothing;
    ask_.reset();
  }
  reading_.clear();
  cells_.clear();
  std::erase_if(pictures_, [](const auto& p) { return p.second.of.rgba.empty(); });
  std::erase_if(words_, [](const auto& w) { return w.second.brief.empty() && w.second.full.empty(); });
  across_ = 0;
  drawing_.resize(given_);  // what the reader has been asked comes, and is kept
  wanting_ = false;
  sheet_new_ = false;
  // The pictures don't stay on the player's graphics card.
  sheet_ = sheet_given_ ? std::optional<WareSheet>(WareSheet{}) : std::nullopt;
  sheet_given_ = false;
  body_.reset();
  last_body_.clear();
  body_new_ = body_now_ = body_words_ = false;
}

void Wares::close(std::uint64_t now_ms) {
  if (!open_) return;
  show(false, now_ms);
  open_ = false;
  asked_ = Asked::Nothing;
  ask_.reset();
  coming_.clear();
  goods_.clear();
  title_.clear();
  known_ = unread_ = own_ = whole_ = false;
  carried_ = 0;
  counts_ = {};
}

Wares::Note Wares::note(std::string_view what) const {
  Note n = counts_;
  n.what = what;
  n.own = own_;
  n.asked = own_ ? static_cast<std::uint32_t>(carried_) : last_ - first_ + 1;
  n.held = static_cast<std::uint32_t>(goods_.size());
  std::set<std::uint32_t> icons;
  std::set<Thing> things;
  for (const Good& g : goods_) {
    n.sold_out += g.sold_out() ? 1 : 0;
    if (g.icon && icons.insert(*g.icon).second) {
      const WarePicture* const p = picture_of(*g.icon);
      n.pictures += p != nullptr && !p->rgba.empty() ? 1 : 0;
      n.blank += p != nullptr && p->rgba.empty() ? 1 : 0;
    }
    if (words_of(g) != nullptr && things.emplace(*g.thing, g.number).second) ++n.words;
  }
  n.icons = static_cast<std::uint32_t>(icons.size());
  return n;
}

void Wares::told(const WaresTold& told, std::uint64_t now_ms) {
  if (asked_ == Asked::Nothing || told.ref != asked_ref_) return;
  now_ms_ = now_ms;
  using What = WaresTold::What;
  if (asked_ == Asked::Words) {
    if (told.row < reading_.size()) {
      Words& words = reading_[told.row].second;
      if (told.what == What::Short) words.brief = std::string(told.text.view());
      if (told.what == What::Long) words.full = std::string(told.text.view());
    }
    if (told.what != What::End) return;
    asked_ = Asked::Nothing;
    if (words_.size() >= kWaresWords) {  // those on the screen stay
      std::set<Thing> seen;
      for (const Good* g : by_turn()) {
        if (g->thing) seen.emplace(*g->thing, g->number);
      }
      std::erase_if(words_, [&](const auto& w) { return !seen.contains(w.first); });
    }
    for (auto& [thing, words] : std::exchange(reading_, {})) words_.insert_or_assign(thing, std::move(words));
    body_words_ = true;
    return;
  }
  if (told.what == What::End) return taken(told, now_ms);
  if (told.what != What::Good) return;
  ++counts_.rows;
  // On the page while all that is asked for it is known and holds; and only what has a name can be told of.
  const bool counted = told.amount.value_or(-1) >= 0;
  if (told.offer_flag != 0) ++counts_.flagged;
  if (counted) ++counts_.finite;
  if (told.amount && counted != (told.stock_flag != 0)) {
    ++counts_.odd;
    if (counted) ++counts_.bare;
  }
  if (const std::int64_t sell = told.sell.value_or(0); sell > 0) {
    ++counts_.sells;
    const bool runes = told.coin.value_or(0) == 0 && told.price.value_or(0) > 0;
    if (runes && sell * std::max<std::int64_t>(1, told.set.value_or(1)) > *told.price) ++counts_.dear;
  }
  ++counts_.things[told.thing ? static_cast<std::size_t>(*told.thing) : proto::kItemKinds];
  if (!told.offered || told.got != WaresTold::Got::Read || (counted && told.stock_flag != 0 && !told.sold)) {
    ++counts_.unsure;
    return;
  }
  if (!*told.offered) return;
  Good g;
  g.row = g.at = told.row;
  g.thing = told.thing;
  g.tab = told.tab;
  g.number = told.number;
  g.name = std::string(told.text.view());
  g.price = told.price.value_or(-1);
  g.runes = told.coin.value_or(0) == 0;
  g.set = told.set.value_or(1);
  g.icon = told.icon;
  g.order = told.order;
  if (counted) {
    const auto amount = static_cast<std::uint32_t>(*told.amount);
    g.left = amount - ware_sold(told.sold.value_or(0), amount);  // none left: it keeps its place, as on the game's page
  }
  if (g.name.empty()) {
    ++counts_.nameless;
    return;
  }
  if (!g.runes) ++counts_.strange;
  coming_.push_back(std::move(g));
}

void Wares::ordered(const Kinds& kinds) {
  if (shown_ || kinds == ordered_) return;
  ordered_ = kinds;
  put_in_order(goods_, ordered_);
}

// Kind after kind, whatever shelf each stands on: in the order of the inventory's own tabs (kTabs), which a merchant's page
// of the game goes by too, arrows before shields and notes last (the first merchant's, seen in play on 2027-01-01). What
// has no kind stands at the end. In a kind by the game's number, where that can be told to be one to sort by; what has
// none then stands behind, and all the rest by the shop's rows. Of the player's own things those stand by their own
// numbers, LIKELY as the game has them: the ashes have 0 in all 81 rows looked at where the others have that number
// (2027-01-02), and how the game's list of what they carry happens to lie is no order.
void Wares::put_in_order(std::vector<Good>& goods, const Kinds& ordered) {
  std::ranges::sort(goods, {}, [&](const Good& g) {
    const bool by = g.thing && g.order && ordered[static_cast<std::size_t>(*g.thing)];
    return std::tuple(g.tab ? static_cast<std::size_t>(*g.tab) : kTabs.size(),
                      by ? *g.order : std::numeric_limits<std::uint32_t>::max(), g.many != 0 ? g.number : 0u, g.at);
  });
}

void Wares::taken(const WaresTold& told, std::uint64_t now_ms) {
  asked_ = Asked::Nothing;
  looked_ms_ = now_ms;
  if (told.got == WaresTold::Got::Unread) {
    if (!std::exchange(unread_, true)) {
      Note n = note("unread");
      n.ms = static_cast<std::uint32_t>(now_ms - opened_ms_);
      notes_.push_back(n);
    }
    return;  // what was known before stands
  }
  unread_ = false;
  counts_.more = told.got == WaresTold::Got::More;
  put_in_order(coming_, ordered_);
  const bool changed = !known_ || coming_ != goods_;
  goods_ = std::exchange(coming_, {});
  const bool first = !std::exchange(known_, true);
  if (first) body_now_ = true;
  if (!changed) return;
  body_new_ = true;
  Note n = note("goods");
  n.ms = static_cast<std::uint32_t>(now_ms - (first ? opened_ms_ : asked_ms_));
  notes_.push_back(n);
  if (shown_) place_cells();
}

// A cell for each picture that the goods have. Those that have one keep it; where there is no room for the new ones the
// sheet is laid out anew. All pictures of a shop find room on one sheet. Those of the player's own goods may not: then
// it has the open tab's alone, and one for the sign of each other tab. And they come in a few at a time, so their sheet
// has its full width from the first on: no more of them moves a cell then.
void Wares::place_cells() {
  if (!known_) return;
  wanting_ = true;
  ++round_;
  std::vector<std::uint32_t> icons;  // without a cell, each once
  const auto wanted = [&](const Good& g, bool anew) {
    if (!g.icon) return;
    if (const auto p = pictures_.find(*g.icon); p != pictures_.end()) p->second.wanted = round_;
    if (std::ranges::find(icons, *g.icon) != icons.end()) return;
    if (anew || std::ranges::find(cells_, *g.icon, &Cell::icon) == cells_.end()) icons.push_back(*g.icon);
  };
  const auto look_at = [&](bool anew) {
    icons.clear();
    if (own_) {
      for (const Good* g : by_turn()) wanted(*g, anew);
    } else {
      for (const Good& g : goods_) wanted(g, anew);
    }
  };
  look_at(false);
  if (icons.empty() && across_ != 0) return;
  const bool anew = cells_.size() + icons.size() > kWaresCells;
  if (anew) {
    look_at(true);
    cells_.clear();
  }
  for (const std::uint32_t icon : icons) {
    cells_.push_back({icon});
    const WarePicture* const p = picture_of(icon);
    if (p != nullptr && !p->rgba.empty()) sheet_new_ = true;
  }
  const auto across = own_ ? kWaresAcross
                           : static_cast<std::uint32_t>(std::ceil(std::sqrt(static_cast<double>(cells_.size()))));
  if (!anew && across_ != 0 && across <= across_) return;
  if (across_ != 0 && sheet_given_) {  // the numbers mean other cells now: the one before goes first
    sheet_ = WareSheet{};
    sheet_given_ = false;
    for (Cell& c : cells_) c.on_sheet = false;
    sheet_new_ = true;
    body_new_ = body_now_ = true;
  }
  across_ = across;
}

const WarePicture* Wares::picture_of(std::uint32_t icon) const {
  const auto at = pictures_.find(icon);
  return at == pictures_.end() ? nullptr : &at->second.of;
}

bool Wares::asked_for(std::uint32_t icon) const {
  return std::ranges::find(drawing_, icon, &PictureAsk::icon) != drawing_.end();
}

// Of those that no cell has now, the longest not wanted make room.
void Wares::keep(std::uint32_t icon, WarePicture picture) {
  Picture& to = pictures_[icon];
  picture_bytes_ -= to.of.rgba.size();
  to = {std::move(picture), round_};
  picture_bytes_ += to.of.rgba.size();
  while (picture_bytes_ > kWaresKept) {
    auto old = pictures_.end();
    for (auto at = pictures_.begin(); at != pictures_.end(); ++at) {
      if (at->second.of.rgba.empty() || std::ranges::find(cells_, at->first, &Cell::icon) != cells_.end()) continue;
      if (old == pictures_.end() || at->second.wanted < old->second.wanted) old = at;
    }
    if (old == pictures_.end()) return;  // all of them are on the sheet, which has a bound of its own
    picture_bytes_ -= old->second.of.rgba.size();
    pictures_.erase(old);
  }
}

std::optional<Wares::PictureAsk> Wares::picture() {
  if (given_ == drawing_.size()) return std::nullopt;
  return drawing_[given_++];
}

void Wares::drawn(std::uint32_t ref, std::optional<WarePicture> picture, std::uint64_t now_ms) {
  const auto asked = std::ranges::find(drawing_, ref, &PictureAsk::ref);
  if (asked == drawing_.end()) return;
  now_ms_ = now_ms;
  const std::uint32_t icon = asked->icon;
  if (asked - drawing_.begin() < static_cast<std::ptrdiff_t>(given_)) --given_;
  drawing_.erase(asked);
  const bool whole = picture && picture->width != 0 && picture->height != 0 && picture->width <= kWaresCell &&
                     picture->height <= kWaresCell &&
                     picture->rgba.size() == std::size_t{4} * picture->width * picture->height;
  keep(icon, whole ? std::move(*picture) : WarePicture{});
  if (whole && std::ranges::find(cells_, icon, &Cell::icon) != cells_.end()) sheet_new_ = true;
}

void Wares::held(std::optional<std::uint32_t> runes) {
  if (runes == runes_) return;
  runes_ = runes;
  body_new_ = true;
}

void Wares::turn(std::string_view tab) {
  if (tab == tab_) return;
  const bool there = own_ ? there_is(pages(), tab, &Page::id)
                          : tab == kAll || there_is(kShelves, tab, &ShelfWords::id);
  if (!there) return;
  tab_ = std::string(tab);
  back_.clear();
  marked_.reset();
  ++turns_;
  body_new_ = body_now_ = true;
  sheet_wait_ms_ = kWaresSheetMs;
  if (own_) place_cells();
}

std::vector<Wares::Page> Wares::pages() const {
  std::array<std::vector<const Good*>, kShelves.size()> on;
  std::vector<const Good*> all, others;
  for (const Good& g : goods_) {
    const ShelfWords* const s = shelf_of(g);
    (s != nullptr ? on[static_cast<std::size_t>(s->shelf)] : others).push_back(&g);
    all.push_back(&g);
  }
  std::vector<Page> out;
  const bool together = !own_ || carried_ <= kWaresRows;
  if (together) out.push_back({std::string(kAll), "All goods", std::move(all)});
  const auto add = [&](std::string_view id, std::string_view label, const std::vector<const Good*>& there) {
    for (std::size_t from = 0, n = 1; from == 0 || from < there.size(); from += kWaresRows, ++n) {
      Page p{std::string(id), std::string(label), {}};
      if (n != 1) {
        p.id += "_" + std::to_string(n);
        p.label += " " + std::to_string(n);
      }
      p.goods.assign(there.begin() + static_cast<std::ptrdiff_t>(from),
                     there.begin() + static_cast<std::ptrdiff_t>(std::min(there.size(), from + kWaresRows)));
      out.push_back(std::move(p));
    }
  };
  for (const ShelfWords& t : kShelves) {
    const std::vector<const Good*>& there = on[static_cast<std::size_t>(t.shelf)];
    // Only what holds something, and the open one, whose last good may have gone while the player looks at it. With all
    // of it on one shelf there is nothing to turn to.
    if (t.id != kind_of(tab_) && (there.empty() || (together && there.size() == goods_.size()))) continue;
    add(t.id, t.label, there);
  }
  if (!together && !others.empty()) add(kOthers, "Other things", others);
  if (out.empty()) out.push_back({std::string(kAll), "All goods", {}});
  return out;
}

void Wares::stay_on_a_tab() {
  if (!own_) return;
  // (Those of the player's own come a few at a time, and the kind may not be there yet.)
  if (!back_.empty()) tab_ = back_;
  const std::vector<Page> there = pages();
  if (turns_ != 0 || !back_.empty()) {
    if (there_is(there, tab_, &Page::id)) return;
    // The last of its kind that is left.
    const auto of_kind = std::find_if(there.rbegin(), there.rend(), [&](const Page& p) { return kind_of(p.id) == kind_of(tab_); });
    if (of_kind != there.rend()) {
      tab_ = of_kind->id;
      return;
    }
  }
  tab_ = there.front().id;
}

std::vector<const Wares::Good*> Wares::by_turn() const {
  std::vector<Page> there = pages();
  const auto open = std::ranges::find(there, tab_, &Page::id);
  std::vector<const Good*> out;
  if (open != there.end()) out = open->goods;
  if (!own_) {
    if (tab_ != kAll) std::ranges::copy(there.front().goods, std::back_inserter(out));
    return out;
  }
  std::vector<const Good*> signs;
  for (const Page& p : there) {  // the sign of each other tab
    const auto first = std::ranges::find_if(p.goods, [](const Good* g) { return g->icon.has_value(); });
    if (p.id != tab_ && first != p.goods.end()) signs.push_back(*first);
  }
  out.insert(out.begin() + static_cast<std::ptrdiff_t>(std::min(out.size(), kWaresSeen)), signs.begin(), signs.end());
  return out;
}

const Wares::Words* Wares::words_of(const Good& good) const {
  const auto at = good.thing ? words_.find({*good.thing, good.number}) : words_.end();
  return at == words_.end() ? nullptr : &at->second;
}

const Wares::Good* Wares::chosen(std::string_view id) const {
  const auto at = std::ranges::find_if(goods_, [&](const Good& g) { return id == "g" + std::to_string(g.row); });
  return at == goods_.end() ? nullptr : &*at;
}

// As many things' as one question takes.
void Wares::next_words(std::uint64_t now_ms) {
  WaresAsk ask;
  ask.kind = WaresAsk::Kind::Words;
  reading_.clear();
  for (const Good* g : by_turn()) {
    if (ask.how_many == ask.some.size()) break;
    if (!g->thing || words_of(*g) != nullptr) continue;
    const Thing thing{*g->thing, g->number};
    if (std::ranges::find(reading_, thing, &std::pair<Thing, Words>::first) != reading_.end()) continue;
    reading_.push_back({thing, {}});
    ask.some[ask.how_many++] = {*g->thing, g->number};
  }
  if (ask.how_many == 0) return;
  ask.ref = next_ref();
  asked_ = Asked::Words;
  asked_ref_ = ask.ref;
  asked_ms_ = now_ms;
  ask_ = ask;
}

void Wares::next_pictures() {
  if (!wanting_ || drawing_.size() >= kWaresAtOnce) return;
  for (const Good* g : by_turn()) {
    if (!g->icon || picture_of(*g->icon) != nullptr || asked_for(*g->icon)) continue;
    if (std::ranges::find(cells_, *g->icon, &Cell::icon) == cells_.end()) continue;
    if (drawing_.size() == kWaresAtOnce) return;
    drawing_.push_back({next_ref(), *g->icon});
  }
  wanting_ = false;
}

void Wares::make_sheet() {
  const auto down = static_cast<std::uint32_t>((cells_.size() + across_ - 1) / across_);
  WareSheet s;
  s.width = across_ * kWaresCell;
  s.height = down * kWaresCell;
  s.rgba.resize(std::size_t{4} * s.width * s.height);
  for (std::size_t i = 0; i < cells_.size(); ++i) {
    const WarePicture* const p = picture_of(cells_[i].icon);
    if (p == nullptr || p->rgba.empty()) continue;
    cells_[i].on_sheet = true;
    const std::size_t left = i % across_ * kWaresCell + (kWaresCell - p->width) / 2;
    const std::size_t top = i / across_ * kWaresCell + (kWaresCell - p->height) / 2;
    const std::size_t line = std::size_t{4} * p->width;
    for (std::size_t y = 0; y < p->height; ++y) {
      std::memcpy(s.rgba.data() + 4 * ((top + y) * s.width + left), p->rgba.data() + y * line, line);
    }
  }
  sheet_ = std::move(s);
  sheet_given_ = true;
}

void Wares::make_body() {
  using nlohmann::json;
  const auto cell_of = [&](const Good& g) -> std::optional<std::size_t> {
    const auto c = g.icon ? std::ranges::find(cells_, *g.icon, &Cell::icon) : cells_.end();
    if (c == cells_.end() || !c->on_sheet) return std::nullopt;
    return static_cast<std::size_t>(c - cells_.begin());
  };
  const std::string_view plain = own_ ? "Your goods" : "Wares";
  json at = {{"title", cut_words(title_.empty() ? plain : std::string_view(title_), 80)},
             {"layout", "grid"},
             {"choose", false},  // to look at: nothing is bought by it (O285), and the foot doesn't promise it
             {"empty", !known_ || (own_ && !whole_) ? (unread_ ? "The goods can't be read." : "Looking...")
                       : tab_ != kAll ? "Nothing of this kind."
                       : own_         ? "You have nothing to sell."
                                      : "Nothing for sale now."}};
  if (runes_) at["note"] = figure(*runes_);
  at["tab"] = tab_;
  json& tabs = at["tabs"] = json::array();
  std::vector<const Good*> here;
  for (Page& p : pages()) {
    json one = {{"id", p.id}, {"label", p.label}};
    for (const Good* g : p.goods) {  // its sign is the first of its goods with a picture
      if (p.id == kAll) break;
      if (const auto cell = cell_of(*g)) {
        one["picture"] = *cell;
        break;
      }
    }
    tabs.push_back(std::move(one));
    if (p.id == tab_) here = std::move(p.goods);
  }
  json& rows = at["rows"] = json::array();
  for (const Good* g : here) {
    std::string name = g->name;
    if (g->level != 0) name += " +" + std::to_string(g->level);
    if (g->set > 1) name += " (" + std::to_string(g->set) + ")";
    json row = {{"id", "g" + std::to_string(g->row)}, {"label", cut_words(name, 200)}};
    if (g->price >= 0 && g->runes) {
      row["value"] = figure(static_cast<std::uint32_t>(g->price));
      if (!own_ && !g->sold_out() && runes_ && static_cast<std::uint32_t>(g->price) > *runes_) row["dear"] = true;
    }
    if (marked_ == g->row) row["marked"] = true;
    if (g->many > 1) row["value_note"] = std::to_string(g->many);
    if (g->left) row["value_note"] = std::to_string(*g->left);
    if (g->sold_out()) {  // to look at, and not to buy
      row["press"] = false;
      row["why"] = "Sold out";
    }
    if (g->tab) row["kind"] = kTabs[static_cast<std::size_t>(*g->tab)].one;
    json facts = json::array();
    if (!g->runes) facts.push_back({{"label", "Paid with"}, {"value", "something else than runes"}});
    if (g->worn != false) facts.push_back({{"label", "In use"}, {"value", g->worn ? "now" : g->twin ? "one like it is" : "not known"}});
    if (own_ && g->price < 0) facts.push_back({{"label", "Sells for"}, {"value", "not known"}});
    if (!facts.empty()) row["facts"] = std::move(facts);
    if (const auto cell = cell_of(*g)) row["picture"] = *cell;
    // Where its button does something else than the rest's: en-overlay has the words for it (beside::to_buy), and
    // GraceUI passes the mark itself over. What is sold out has no button to say it on.
    if (own_ ? sold_here(*g) : !g->runes && !g->sold_out()) row["here"] = own_;
    if (const Words* w = words_of(*g)) {
      std::string note = cut_words(w->brief.empty() ? w->full : w->brief, kWaresNote);
      if (!note.empty()) row["note"] = std::move(note);
    }
    rows.push_back(std::move(row));
  }
  // The words are what fills a body: where all of it is too long the last goods go without theirs, and where names alone
  // are too long, the last goods themselves. Each takes at least its own bytes away.
  const auto text = [](const json& of) { return of.dump(-1, ' ', false, json::error_handler_t::replace); };
  std::string out = text(at);
  if (out.size() > kWaresBytes) {
    std::size_t over = out.size() - kWaresBytes;
    for (std::size_t i = rows.size(); over != 0 && i-- > 0;) {
      const auto note = rows[i].find("note");
      if (note == rows[i].end()) continue;
      over -= std::min(over, text(*note).size());
      rows[i].erase(note);
    }
    while (over != 0 && !rows.empty()) {
      over -= std::min(over, text(rows.back()).size());
      rows.erase(rows.size() - 1);
    }
    out = text(at);
  }
  if (out == last_body_) return;
  last_body_ = out;
  body_ = std::move(out);
}

void Wares::tick(std::uint64_t now_ms) {
  now_ms_ = now_ms;
  if (!open_) return;
  if (asked_ != Asked::Nothing && now_ms - asked_ms_ >= kWaresLateMs) {
    // Nobody answered: a title, a loading. Asked again, the goods first.
    asked_ = Asked::Nothing;
    ask_.reset();
    looked_ms_ = now_ms - kWaresLookMs;
  }
  if (asked_ == Asked::Nothing) {
    if (!own_ && (shown_ || (!known_ && !unread_)) && now_ms - looked_ms_ >= kWaresLookMs) {
      look(now_ms);
    } else if (shown_ && known_ && (!own_ || whole_)) {  // the player's own names go first
      next_words(now_ms);
    }
  }
  if (!shown_) return;
  next_pictures();
  if (sheet_new_ && (!sheet_given_ || now_ms - sheet_ms_ >= sheet_wait_ms_ || drawing_.empty()) && !sheet_) {
    if (sheet_given_) {
      sheet_wait_ms_ = std::min(2 * sheet_wait_ms_, kWaresSheetMostMs);
    } else {
      body_now_ = true;
    }
    make_sheet();
    sheet_new_ = false;
    sheet_ms_ = now_ms;
    body_new_ = true;
  }
  const std::uint64_t since = now_ms - body_ms_;
  if (body_now_ || (body_new_ && since >= kWaresBodyMs) || (body_words_ && since >= kWaresWordsMs)) {
    make_body();
    body_new_ = body_now_ = body_words_ = false;
    body_ms_ = now_ms;
  }
}

}  // namespace en::shell
