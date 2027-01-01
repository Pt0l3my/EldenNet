// A merchant's goods as GraceUI's grid (wares.hpp).
#include "en/shell/wares.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <tuple>
#include <utility>

#include <nlohmann/json.hpp>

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
  if (open_ && first == first_ && last == last_) {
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
    forget_shown();
    return;
  }
  shown_ = true;
  shown_ms_ = now_ms;
  tab_ = std::string(kAll);
  turns_ = 0;
  body_new_ = body_now_ = true;
  place_cells();
}

// The words and the pictures go with what is shown; the goods stay, for the player may ask for them again.
void Wares::forget_shown() {
  shown_ = false;
  if (asked_ == Asked::Words) {
    asked_ = Asked::Nothing;
    ask_.reset();
  }
  words_.clear();
  word_ = {};
  cells_.clear();
  across_ = 0;
  picture_ref_ = 0;
  picture_ask_.reset();
  sheet_new_ = false;
  // The pictures don't stay on the player's graphics card.
  sheet_ = sheet_given_ ? std::optional<WareSheet>(WareSheet{}) : std::nullopt;
  sheet_given_ = false;
  body_.reset();
  last_body_.clear();
  body_new_ = body_now_ = false;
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
  known_ = unread_ = false;
}

Wares::Note Wares::note(std::string_view what) const {
  Note n = counts_;
  n.what = what;
  n.asked = last_ - first_ + 1;
  n.held = static_cast<std::uint32_t>(goods_.size());
  std::vector<std::uint32_t> icons;
  for (const Good& g : goods_) {
    if (g.icon && std::ranges::find(icons, *g.icon) == icons.end()) icons.push_back(*g.icon);
  }
  n.icons = static_cast<std::uint32_t>(icons.size());
  n.words = static_cast<std::uint32_t>(words_.size());
  n.pictures = static_cast<std::uint32_t>(std::ranges::count(cells_, Cell::State::Here, &Cell::state));
  n.blank = static_cast<std::uint32_t>(std::ranges::count(cells_, Cell::State::None, &Cell::state));
  return n;
}

void Wares::told(const WaresTold& told, std::uint64_t now_ms) {
  if (asked_ == Asked::Nothing || told.ref != asked_ref_) return;
  now_ms_ = now_ms;
  using What = WaresTold::What;
  if (asked_ == Asked::Words) {
    if (told.what == What::Short) word_.brief = std::string(told.text.view());
    if (told.what == What::Long) word_.full = std::string(told.text.view());
    if (told.what != What::End) return;
    asked_ = Asked::Nothing;
    words_.push_back(std::exchange(word_, {}));
    body_new_ = true;
    return;
  }
  if (told.what == What::End) return taken(told, now_ms);
  if (told.what != What::Good) return;
  ++counts_.rows;
  // For sale while all that is asked for it is known and holds; and only what has a name can be told of.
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
  g.row = told.row;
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
    g.left = amount - ware_sold(told.sold.value_or(0), amount);
    if (*g.left == 0) return;  // sold out: the game's window has it no more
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
  put_in_order(goods_);
}

// Kind after kind, whatever shelf each stands on: in the order of the inventory's own tabs (kTabs), which a merchant's page
// of the game goes by too, arrows before shields and notes last (the first merchant's, seen in play on 2027-01-01). What
// has no kind stands at the end. In a kind by the game's number, where that can be told to be one to sort by; what has
// none then stands behind, and all the rest by the shop's rows, whatever order they stood in before.
void Wares::put_in_order(std::vector<Good>& goods) const {
  std::ranges::sort(goods, {}, [&](const Good& g) {
    const bool by = g.thing && g.order && ordered_[static_cast<std::size_t>(*g.thing)];
    return std::tuple(g.tab ? static_cast<std::size_t>(*g.tab) : kTabs.size(),
                      by ? *g.order : std::numeric_limits<std::uint32_t>::max(), g.row);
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
  put_in_order(coming_);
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
// sheet is laid out anew.
void Wares::place_cells() {
  if (!known_) return;
  for (const Good& g : goods_) {
    if (g.icon && std::ranges::find(cells_, *g.icon, &Cell::icon) == cells_.end()) {
      cells_.emplace_back();
      cells_.back().icon = *g.icon;
    }
  }
  const auto across = static_cast<std::uint32_t>(std::ceil(std::sqrt(static_cast<double>(cells_.size()))));
  if (across_ != 0 && across <= across_) return;
  if (across_ != 0 && sheet_given_) {  // the numbers mean other cells now: the one before goes first
    sheet_ = WareSheet{};
    sheet_given_ = false;
    for (Cell& c : cells_) c.on_sheet = false;
    sheet_new_ = true;
    body_new_ = body_now_ = true;
  }
  across_ = across;
}

void Wares::drawn(std::uint32_t ref, std::optional<WarePicture> picture, std::uint64_t now_ms) {
  if (ref == 0 || ref != picture_ref_) return;
  now_ms_ = now_ms;
  picture_ref_ = 0;
  const auto cell = std::ranges::find(cells_, Cell::State::Asked, &Cell::state);
  if (cell == cells_.end()) return;
  const bool whole = picture && picture->width != 0 && picture->height != 0 && picture->width <= kWaresCell &&
                     picture->height <= kWaresCell &&
                     picture->rgba.size() == std::size_t{4} * picture->width * picture->height;
  cell->state = whole ? Cell::State::Here : Cell::State::None;
  if (!whole) return;
  cell->picture = std::move(*picture);
  sheet_new_ = true;
}

void Wares::held(std::optional<std::uint32_t> runes) {
  if (runes == runes_) return;
  runes_ = runes;
  body_new_ = true;
}

void Wares::turn(std::string_view tab) {
  if (tab == tab_ || (tab != kAll && std::ranges::find(kShelves, tab, &ShelfWords::id) == kShelves.end())) return;
  tab_ = std::string(tab);
  ++turns_;
  body_new_ = body_now_ = true;
}

std::vector<const Wares::Good*> Wares::under(std::string_view tab) const {
  std::vector<const Good*> out;
  for (const Good& g : goods_) {
    const ShelfWords* s = shelf_of(g);
    if (tab == kAll || (s != nullptr && s->id == tab)) out.push_back(&g);
  }
  return out;
}

std::vector<const Wares::Good*> Wares::by_turn() const {
  std::vector<const Good*> out = under(tab_);
  if (tab_ != kAll) std::ranges::copy(under(kAll), std::back_inserter(out));
  return out;
}

const Wares::Words* Wares::words_of(const Good& good) const {
  const auto at = std::ranges::find_if(
      words_, [&](const Words& w) { return good.thing == w.thing && good.number == w.number; });
  return at == words_.end() ? nullptr : &*at;
}

const Wares::Good* Wares::chosen(std::string_view id) const {
  const auto at = std::ranges::find_if(goods_, [&](const Good& g) { return id == "g" + std::to_string(g.row); });
  return at == goods_.end() ? nullptr : &*at;
}

void Wares::next_words(std::uint64_t now_ms) {
  for (const Good* g : by_turn()) {
    if (!g->thing || words_of(*g) != nullptr) continue;
    WaresAsk ask;
    ask.ref = next_ref();
    ask.kind = WaresAsk::Kind::Words;
    ask.thing = *g->thing;
    ask.number = g->number;
    word_ = Words{*g->thing, g->number, {}, {}};
    asked_ = Asked::Words;
    asked_ref_ = ask.ref;
    asked_ms_ = now_ms;
    ask_ = ask;
    return;
  }
}

void Wares::next_picture() {
  for (const Good* g : by_turn()) {
    const auto cell = g->icon ? std::ranges::find(cells_, *g->icon, &Cell::icon) : cells_.end();
    if (cell == cells_.end() || cell->state != Cell::State::Wanted) continue;
    cell->state = Cell::State::Asked;
    picture_ref_ = next_ref();
    picture_ask_ = PictureAsk{picture_ref_, cell->icon};
    return;
  }
}

void Wares::make_sheet() {
  const auto down = static_cast<std::uint32_t>((cells_.size() + across_ - 1) / across_);
  WareSheet s;
  s.width = across_ * kWaresCell;
  s.height = down * kWaresCell;
  s.rgba.resize(std::size_t{4} * s.width * s.height);
  for (std::size_t i = 0; i < cells_.size(); ++i) {
    Cell& c = cells_[i];
    if (c.state != Cell::State::Here) continue;
    c.on_sheet = true;
    const std::size_t left = i % across_ * kWaresCell + (kWaresCell - c.picture.width) / 2;
    const std::size_t top = i / across_ * kWaresCell + (kWaresCell - c.picture.height) / 2;
    const std::size_t line = std::size_t{4} * c.picture.width;
    for (std::size_t y = 0; y < c.picture.height; ++y) {
      std::memcpy(s.rgba.data() + 4 * ((top + y) * s.width + left), c.picture.rgba.data() + y * line, line);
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
  json at = {{"title", cut_words(title_.empty() ? std::string_view("Wares") : std::string_view(title_), 80)},
             {"layout", "grid"},
             {"choose", false},  // to look at: nothing is bought by it (O285), and the foot doesn't promise it
             {"empty", !known_ ? (unread_ ? "The goods can't be read." : "Looking...")
                       : tab_ == kAll ? "Nothing for sale now."
                                      : "Nothing of this kind."}};
  if (runes_) at["note"] = figure(*runes_);
  at["tab"] = tab_;
  json& tabs = at["tabs"] = json::array({{{"id", kAll}, {"label", "All goods"}}});
  for (const ShelfWords& t : kShelves) {
    const std::vector<const Good*> there = under(t.id);
    // Only what holds something, and the open one, whose last good may have gone while the player looks at it. With all
    // of it on one shelf there is nothing to turn to.
    if (t.id != tab_ && (there.empty() || there.size() == goods_.size())) continue;
    json one = {{"id", t.id}, {"label", t.label}};
    for (const Good* g : there) {  // its sign is the first of its goods with a picture
      if (const auto cell = cell_of(*g)) {
        one["picture"] = *cell;
        break;
      }
    }
    tabs.push_back(std::move(one));
  }
  json& rows = at["rows"] = json::array();
  for (const Good* g : under(tab_)) {
    json row = {{"id", "g" + std::to_string(g->row)},
                {"label", cut_words(g->set > 1 ? g->name + " (" + std::to_string(g->set) + ")" : g->name, 200)}};
    if (g->price >= 0 && g->runes) {
      row["value"] = figure(static_cast<std::uint32_t>(g->price));
      if (runes_ && static_cast<std::uint32_t>(g->price) > *runes_) row["dear"] = true;
    }
    if (g->left) row["value_note"] = std::to_string(*g->left);
    if (g->tab) row["kind"] = kTabs[static_cast<std::size_t>(*g->tab)].one;
    if (!g->runes) row["facts"] = json::array({{{"label", "Paid with"}, {"value", "something else than runes"}}});
    if (const auto cell = cell_of(*g)) row["picture"] = *cell;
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
    if ((shown_ || (!known_ && !unread_)) && now_ms - looked_ms_ >= kWaresLookMs) {
      look(now_ms);
    } else if (shown_ && known_) {
      next_words(now_ms);
    }
  }
  if (!shown_) return;
  if (picture_ref_ == 0) next_picture();
  if (sheet_new_ && (!sheet_given_ || now_ms - sheet_ms_ >= kWaresSheetMs || picture_ref_ == 0) && !sheet_) {
    make_sheet();
    sheet_new_ = false;
    sheet_ms_ = now_ms;
    body_new_ = true;
  }
  if (body_new_ && (body_now_ || now_ms - body_ms_ >= kWaresBodyMs)) {
    make_body();
    body_new_ = body_now_ = false;
    body_ms_ = now_ms;
  }
}

}  // namespace en::shell
