// en_fuzz_wares: a merchant's goods as a grid (the shell's wares.hpp), or the player's own (own_goods.hpp), and the count
// that finds where their pictures' numbers stand (wares_census.hpp), and the look whether they can be put in order
// (wares_order.hpp). What they are told comes from the game's own tables and memory, whose places may be wrong, and from
// the devkit's reader, a process that may answer late, twice or never. The input is a run of doings, a byte each and what
// that one takes. A finding, besides an exception and any sanitizer report: a list that GraceUI would refuse (its
// list_view.cpp's rules: the bytes, each text's length, ids given twice, a tab that isn't there); a good shown that the
// game's own page wouldn't have, or not known to be there; one that is sold out and can be pressed; one of the player's
// own that they don't have, or that can't be sold; a picture's number that the sheet hasn't got, or whose cell has
// another good's; a sheet too large; something told of goods that aren't shown, or their pictures left with GraceUI; a
// count that never ends though it is answered.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/shell/for_sale.hpp"
#include "en/shell/own_goods.hpp"
#include "en/shell/page_order.hpp"
#include "en/shell/wares.hpp"
#include "en/shell/wares_census.hpp"
#include "en/shell/wares_order.hpp"

namespace {

using namespace en;
using namespace en::shell;
using proto::WaresAsk;
using proto::WaresTold;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

struct In {
  const std::uint8_t* at;
  std::size_t left;
  std::uint32_t byte() {
    if (left == 0) return 0;
    --left;
    return *at++;
  }
  std::uint32_t two() {
    const std::uint32_t low = byte();
    return low | byte() << 8;
  }
};

// As the game's text comes out of UTF-16: whole characters, of any length, marks and breaks among them.
std::string words(In& in, std::size_t bytes) {
  static constexpr std::string_view kPieces[] = {"a", "tin", " ", ". ", "! ", "\n", "\xC3\xA9", "\xE2\x80\x99",
                                                 "\xE7\x81\xAF", "\xF0\x9F\x95\xAF", "\"", "\\", "\x01", "ferryman", "  ", "?"};
  const std::string_view piece = kPieces[in.byte() % std::size(kPieces)];
  const std::string_view other = kPieces[in.byte() % std::size(kPieces)];
  std::string out;
  for (std::size_t n = in.byte() * 8; n != 0 && out.size() + piece.size() + other.size() <= bytes; --n) {
    out += piece;
    if (n % 5 == 0) out += other;
  }
  return out;
}

std::size_t characters(std::string_view text) {
  return static_cast<std::size_t>(
      std::ranges::count_if(text, [](char c) { return (static_cast<unsigned char>(c) & 0xC0u) != 0x80u; }));
}

// GraceUI's own rules.
constexpr std::size_t kBytes = 65'536, kRows = 200, kTabs = 24, kSide = 2'048;
// The grid's shelves (wares.cpp's), which the player turns between.
constexpr std::array<std::string_view, 9> kShelfIds = {"tools", "upgrades", "keys", "magic", "ashes",
                                                       "weapons", "arrows", "armour", "talismans"};

void text_of(const nlohmann::json& at, const char* name, std::size_t most, bool must = false) {
  const auto found = at.find(name);
  if (found == at.end()) {
    if (must) fail("a text that must be there");
    return;
  }
  if (!found->is_string()) fail("a text that is none");
  const auto& s = found->get_ref<const std::string&>();
  if (characters(s) > most) fail("a text longer than GraceUI takes");
  if (must && s.empty()) fail("an empty text");
}

class Shop {
 public:
  void run(In in) {
    while (in.left != 0) {
      doing(in);
      look();
    }
  }

 private:
  void doing(In& in) {
    switch (in.byte() % 20) {
      case 0: {
        const std::uint32_t first = in.two();
        const std::uint32_t last = first + in.byte();
        const std::string title = words(in, 400);
        if (!open_ || own_ || first != first_ || last != last_) sale_.clear();
        open_ = true;
        put_away();
        first_ = first;
        last_ = last;
        w_.open(first, last, title, now_);
        break;
      }
      case 1: w_.show(true, now_); break;
      case 2: w_.show(false, now_); break;
      case 3:
        w_.close(now_);
        open_ = false;
        put_away();
        sale_.clear();
        break;
      case 4:
      case 5:
      case 6: good(in); break;
      case 7: {  // the end of what is being told
        WaresTold t;
        t.ref = ref(in);
        t.got = static_cast<WaresTold::Got>(in.byte() % 3);
        if (asked_ && asked_->kind == WaresAsk::Kind::Goods && t.ref == asked_->ref && t.got != WaresTold::Got::Unread) {
          sale_.insert(coming_.begin(), coming_.end());  // no row comes twice in a run
        }
        w_.told(t, now_);
        if (asked_ && t.ref == asked_->ref) asked_.reset();
        break;
      }
      case 8: {
        WaresTold t;
        t.ref = ref(in);
        const std::uint32_t how = in.byte();
        t.what = how % 2 == 0 ? WaresTold::What::Short : WaresTold::What::Long;
        t.row = how / 2 % 40;
        (void)t.text.try_assign(words(in, proto::kWareText));
        w_.told(t, now_);
        break;
      }
      case 9: {
        const std::uint32_t which = in.byte();
        // Any of those asked for, in its turn or out of it, and one that has come already.
        Wares::PictureAsk of{which, 0};
        if (which < 128 && !drawing_.empty()) of = drawing_[which / 4 % drawing_.size()];
        if (which >= 192) of = drawn_;
        std::optional<WarePicture> p;
        if (which % 4 != 0) {
          p.emplace();
          p->width = in.byte();
          p->height = in.byte();
          p->rgba.assign(std::size_t{4} * p->width * p->height + (which % 4 == 3 ? 1 : 0), shade(of.icon));
        }
        w_.drawn(of.ref, std::move(p), now_);
        std::erase_if(drawing_, [&](const auto& d) { return d.ref == of.ref; });
        drawn_ = of;
        break;
      }
      case 10: w_.held(in.byte() % 3 == 0 ? std::nullopt : std::optional(in.two() * 997)); break;
      case 11: {
        const std::uint32_t tab = in.byte();
        std::string id(tab < 192 ? kShelfIds[tab % kShelfIds.size()] : tab % 2 == 0 ? Wares::kAll : "others");
        if (tab >= 96 && tab < 192) id += "_" + std::to_string(tab / 16 - 4);
        w_.turn(id);
        break;
      }
      case 12: {  // many goods alike
        const std::uint32_t many = in.byte();
        In last = in;
        for (std::uint32_t i = 0; i < many; ++i) {
          last = in;
          good(last);
        }
        in = last;
        break;
      }
      case 13: {  // a reader that answers all that it is asked, for a while
        const std::uint32_t many = in.byte(), side = in.byte();
        const std::string said = words(in, proto::kWareText);
        for (std::uint32_t i = 0; i < many; ++i) {
          now_ += 60;
          look();
          if (things_) things(in.left % 251);
          if (asked_ && asked_->kind == WaresAsk::Kind::Words) {
            WaresTold t;
            t.ref = asked_->ref;
            t.what = WaresTold::What::Short;
            (void)t.text.try_assign(said);
            for (; t.row < asked_->how_many; ++t.row) w_.told(t, now_);
            t.what = WaresTold::What::End;
            w_.told(t, now_);
            asked_.reset();
          }
          const std::uint32_t wide = side % 129;
          for (const auto& d : std::exchange(drawing_, {})) {
            w_.drawn(d.ref, WarePicture{wide, wide, std::string(std::size_t{4} * wide * wide, shade(d.icon))}, now_);
          }
        }
        break;
      }
      case 14: {  // which kinds can be put in order, and have sums
        const std::uint32_t is = in.byte(), over = in.byte() % 3 == 0 ? is : 0xFF;
        for (std::size_t k = 0; k < kinds_.size(); ++k) kinds_[k] = (is >> k & 1) != 0;
        for (std::size_t k = 0; k < kinds_.size(); ++k) judged_[k] = (over >> k & 1) != 0;
        o_.valued(kinds_, judged_, now_);
        if (!w_.shown()) ordered_ = kinds_;
        w_.ordered(kinds_);
        break;
      }
      case 15: {  // the player's own goods, in place of a shop's
        const std::string title = words(in, 400);
        open_ = own_ = true;
        w_.open_own(title, now_);
        if (!o_.is_open()) wanted_ms_ = now_;
        o_.open(now_);
        l_.open(now_);
        l_.shown(w_.shown());
        break;
      }
      case 16: {  // what they carry now
        // A list as long as the longest four times at most: each later step goes through all of it.
        std::uint32_t many = in.byte() * (1 + in.byte() % 12);
        const std::uint32_t step = 1 + in.byte() % 50, twice = in.byte();
        if (many > 300 && long_lists_++ >= 4) many %= 300;
        std::vector<Carried> all;
        for (std::uint32_t i = 0; i < many; ++i) {
          Carried c;
          c.ware = {static_cast<proto::ItemKind>(i / 16 % proto::kItemKinds), i * step};
          c.one = twice != 0 && i % twice == 3 ? i / 2 : i;
          c.many = i % 23 == 5 ? 0 : 1 + i % 99;
          if (i % 29 != 1) c.worn = i % 31 == 0;
          all.push_back(c);
        }
        if (listed_ && !list(all, twice)) break;
        if (own_) has_ = all;
        o_.carried(std::move(all), now_);
        break;
      }
      case 17: things(in.byte()); break;
      case 18: {  // the tables can't be read, or an answer that nobody waits for
        WaresTold t;
        t.ref = in.byte() % 2 == 0 || !things_ ? kOwnRefs | in.byte() : things_->ref;
        t.got = WaresTold::Got::Unread;
        o_.told(t, now_);
        if (things_ && t.ref == things_->ref) things_.reset();
        if (listed_ && in.byte() % 2 == 0) {
          t.ref = listed_->ref;
          t.number = in.byte() % 7;
          l_.told(t, now_);
          listed_.reset();
          if (l_.list() || !l_.unread()) fail("a list that couldn't be read, read");
        }
        break;
      }
      default: {
        const std::uint32_t much = in.byte();
        now_ += much * 40;
        if (much % 8 != 7 || w_.goods().empty()) break;
        pressed_ = w_.goods()[much % w_.goods().size()].row;  // "Buy" or "Sell" on one of them
        w_.pressed(*pressed_);
      }
    }
  }

  void put_away() {
    own_ = false;
    o_.close();
    l_.close();
    things_.reset();
    listed_.reset();
    has_.clear();
  }

  // The same, as the game's thread tells it to whoever asked, whole or not. Whether it was told whole.
  bool list(const std::vector<Carried>& all, std::uint32_t how) {
    const std::uint32_t ref = std::exchange(listed_, std::nullopt)->ref;
    bool right = true;
    std::uint32_t part = 0;
    for (std::size_t at = 0; at < all.size(); ++part) {
      WaresTold t;
      t.what = WaresTold::What::Own;
      t.got = WaresTold::Got::Read;
      t.ref = ref;
      t.row = static_cast<std::uint32_t>(at);
      while (at < all.size() && proto::put_own(t, all[at])) ++at;
      const bool lost = how % 11 == 3 && part == how / 11;
      right = right && !lost;
      if (!lost) l_.told(t, now_);
      if (how % 11 == 5 && part == how / 11) {  // and once more
        l_.told(t, now_);
        right = false;
      }
    }
    WaresTold end;
    end.ref = ref;
    end.got = WaresTold::Got::Read;
    end.row = static_cast<std::uint32_t>(all.size());
    l_.told(end, now_);
    const auto got = l_.list();
    if (got.has_value() != right) fail(right ? "a whole list that isn't told" : "a list told that isn't whole");
    if (got && *got != all) fail("another list than was told");
    return right;
  }

  // What the tables say of a thing, made of its number and its kind alone: the same every time.
  static std::uint32_t mixed(const proto::WareThing& x) {
    return (x.number * 2'654'435'761u + static_cast<std::uint32_t>(x.kind) * 977u) >> 7;
  }
  static std::optional<std::int32_t> sum_of(const proto::WareThing& x) {
    const std::uint32_t h = mixed(x);
    if (h % 7 == 1) return std::nullopt;
    return static_cast<std::int32_t>(h % 13 == 1 ? -1 : h % 100'000);
  }
  static WaresTold table(const proto::WareThing& x, std::uint32_t seed) {
    const std::uint32_t h = mixed(x);
    WaresTold t;
    t.what = WaresTold::What::Good;
    t.thing = x.kind;
    t.number = x.number;
    t.got = h % 37 == 1 ? WaresTold::Got::Unread : WaresTold::Got::Read;
    if (h % 41 != 1) t.tab = static_cast<proto::WareTab>(h % (1 + seed % proto::kWareTabs.size()));
    if (h % 11 != 1) t.icon = 1 + h % 900;
    t.sell = sum_of(x);
    if (h % 5 != 1) t.order = h % 4'000;
    if (h % 43 != 1) (void)t.text.try_assign(h % 97 == 1 ? std::string(1'500, 'w') : "tin " + std::to_string(h % 1'000));
    return t;
  }

  // An answer to the things asked for last, whole or with some left out.
  void things(std::uint32_t how) {
    if (!things_) return;
    const WaresAsk a = *std::exchange(things_, std::nullopt);
    if (a.how_many == 0 || a.how_many > a.some.size()) fail("a question for no thing, or for too many");
    for (std::uint32_t i = 0; i < a.how_many; ++i) {
      if (how % 9 == 4 && i % 5 == 2) continue;
      WaresTold t = table(a.some[i], how / 64 + 4);
      t.ref = a.ref;
      t.row = how % 17 == 6 ? i + 20 : i;
      o_.told(t, now_);
    }
    WaresTold end;
    end.ref = a.ref;
    o_.told(end, now_);
  }

  // What a picture is filled with, by the number it was asked by.
  static char shade(std::uint32_t icon) { return static_cast<char>(icon * 31 % 251 + 1); }

  // Where a good stands: its tab, its number where its kind goes by that, and its row.
  [[nodiscard]] std::array<std::uint32_t, 4> place(const Wares::Good& g) const {
    const bool by = g.thing && g.order && ordered_[static_cast<std::size_t>(*g.thing)];
    return {static_cast<std::uint32_t>(g.tab ? static_cast<std::size_t>(*g.tab) : proto::kWareTabs.size()),
            by ? *g.order : ~0u, g.many != 0 ? g.number : 0u, g.at};
  }
  std::uint32_t ref(In& in) { return in.byte() % 8 == 0 ? in.byte() : asked_ ? asked_->ref : 0; }

  void good(In& in) {
    WaresTold t;
    t.what = WaresTold::What::Good;
    t.ref = ref(in);
    const std::uint32_t is = in.byte(), more = in.byte();
    row_ += 1 + more % 4;
    t.row = row_;
    t.got = is % 16 == 0 ? WaresTold::Got::Unread : WaresTold::Got::Read;
    if (const std::uint32_t k = in.byte() % (proto::kItemKinds + 1); k < proto::kItemKinds) t.thing = static_cast<proto::ItemKind>(k);
    if (const std::uint32_t k = in.byte() % 20; k < proto::kWareTabs.size()) t.tab = static_cast<proto::WareTab>(k);
    t.number = in.byte();
    if ((is & 1) != 0) t.price = static_cast<std::int32_t>(in.two() << 16 | in.two());
    if ((is & 2) != 0) t.coin = static_cast<std::uint8_t>(in.byte() % 3);
    if ((is & 4) != 0) t.amount = static_cast<std::int16_t>(in.two());
    if ((is & 8) != 0) t.set = static_cast<std::uint16_t>(in.two());
    if ((is & 16) != 0) t.icon = in.two();
    if ((is & 32) != 0) t.sold = static_cast<std::uint8_t>(in.byte());
    if ((more & 128) != 0) t.offer_flag = 5;
    if ((more & 64) != 0) t.stock_flag = 6;
    if ((more & 48) != 0) t.offered = (more & 48) != 16;
    if ((more & 8) != 0) t.order = 1 + t.number * 7 % 11;
    if ((more & 16) != 0) t.sell = static_cast<std::int32_t>(in.byte()) * 100 - 100;
    (void)t.text.try_assign(words(in, proto::kWareText));
    if (asked_ && asked_->kind == WaresAsk::Kind::Goods && t.ref == asked_->ref) {
      if (told_n_++ >= proto::kWaresMost) return;  // more are never told
      if (t.offered == true && t.got == WaresTold::Got::Read) coming_.emplace(t.row, t);
    }
    w_.told(t, now_);
  }

  void look() {
    l_.tick(now_);
    if (const auto a = l_.ask()) {
      if (!own_ || a->kind != WaresAsk::Kind::Own || (a->ref & kListRefs) == 0) fail("a question that isn't the list's");
      listed_ = a;
      listed_ms_ = now_;
    } else if (listed_ && now_ - listed_ms_ >= kWaresLateMs) {
      listed_.reset();  // given up: an answer now is nobody's
    }
    if (const auto n = l_.note(); n && n->read && (n->lost != 0 || n->miss != proto::OwnMiss::None)) fail("a list read with a part lost");
    o_.tick(now_);
    waited_ = waited_ || (o_.is_open() && now_ - wanted_ms_ >= kOwnWaitMs);
    if (auto n = o_.news()) {
      if (n->goods.size() > n->carried) fail("more goods than the player carries");
      w_.own(std::move(n->goods), n->carried, n->whole, now_);
    }
    if (const auto n = o_.note()) {
      if (n->held + n->unread + n->nameless + n->kept + n->twice > n->carried || n->worn > n->held) fail("more counted than there are");
    }
    if (auto a = o_.ask()) {
      if (!own_ || a->kind != WaresAsk::Kind::Things || (a->ref & kOwnRefs) == 0) fail("a question that isn't the own goods'");
      things_ = a;
    }
    w_.tick(now_);
    if (auto a = w_.ask()) {
      if (!open_) fail("something asked for no shop");
      asked_ = a;
      if (a->kind == WaresAsk::Kind::Goods) {
        if (own_) fail("a shop's rows asked for, and there is no shop");
        coming_.clear();
        told_n_ = 0;
      } else if (a->how_many == 0 || a->how_many > a->some.size()) {
        fail("a question for no thing's words, or for too many");
      } else {
        for (std::uint32_t i = 0; i < a->how_many; ++i) {
          const auto before = std::span(a->some).first(i);
          if (std::ranges::find(before, a->some[i]) != before.end()) fail("a thing's words asked for twice");
        }
      }
    }
    while (const auto p = w_.picture()) {
      if (p->ref == 0 || !w_.shown()) fail("a picture asked for that nobody sees");
      if (std::ranges::find(drawing_, p->icon, &Wares::PictureAsk::icon) != drawing_.end()) fail("a picture asked for twice");
      drawing_.push_back(*p);
      if (drawing_.size() > kWaresAtOnce) fail("more pictures asked for than the reader takes");
    }
    std::array<bool, proto::kWareTabs.size() + 1> been{};
    for (std::size_t i = 1; i < w_.goods().size(); ++i) {
      const auto at = place(w_.goods()[i]), before = place(w_.goods()[i - 1]);
      if (at[0] == before[0] && at < before) fail("a good before another that comes first");
      if (at[0] != before[0]) been[before[0]] = true;
      if (been[at[0]]) fail("a kind in two places");
    }
    for (const Wares::Good& g : w_.goods()) {
      if (g.name.empty()) fail("a good without a name");
      if (own_) {
        if (g.at >= has_.size()) fail("a thing that the player hasn't got");
        const Carried& c = has_[g.at];
        if (g.row != c.one || g.number != c.ware.number || g.thing != c.ware.kind || g.many != c.many || g.many == 0) {
          fail("another thing than the player has");
        }
        if (!judged_[static_cast<std::size_t>(c.ware.kind)] && !waited_) fail("one of which nobody knows yet whether it can be sold");
        const auto sell = sum_of(c.ware);
        const bool kind_has = kinds_[static_cast<std::size_t>(c.ware.kind)];
        if (g.price >= 0 && !kind_has) fail("a sum of a kind that has none");
        if (sell && ((*sell < 0 && kind_has) || (g.price >= 0 && g.price != *sell))) {
          fail("one that can't be sold, or not for that");
        }
        if (g.price >= 0 && !sell) fail("a sum that nobody knows");
        continue;
      }
      const auto at = sale_.find(g.row);
      if (at == sale_.end()) fail("a good that was not told as for sale");
      if (g.name.empty()) fail("a good without a name");
      const std::int32_t amount = at->second.amount.value_or(-1);
      const auto all = static_cast<std::uint32_t>(std::max(amount, 0));
      const auto left = amount < 0 ? std::nullopt : std::optional(all - ware_sold(at->second.sold.value_or(0), all));
      if (g.left != left) fail("more or fewer left of a good than there are");
    }
    for (const core::WareNow& x : for_sale(w_)) {
      const auto at = std::ranges::find(w_.goods(), x.ware, &Wares::Good::row);
      if (at == w_.goods().end() || at->left == 0u) fail("one for sale that isn't there, or is sold out");
    }
    if (const auto s = w_.sheet()) {
      if (s->rgba.size() != std::size_t{4} * s->width * s->height) fail("a sheet of another size than it says");
      if (s->width % kWaresCell != 0 || s->height % kWaresCell != 0) fail("a sheet of no whole cells");
      if (s->width > kSide || s->height > kSide) fail("a sheet larger than GraceUI takes");
      cells_ = std::size_t{s->width / kWaresCell} * (s->height / kWaresCell);
      sheet_ = std::move(*s);
    }
    if (cells_ != 0 && !w_.shown()) fail("pictures of a shop that isn't shown");  // new ones, or those it had
    if (const auto b = w_.body()) body(*b);
    for (const Wares::Note& n : w_.notes()) {
      if (n.what != "goods" && n.what != "unread" && n.what != "shown") fail("a note of no kind");
    }
  }

  void body(const std::string& b) {
    if (!w_.shown()) fail("a list of a shop that isn't shown");
    if (b.size() > kBytes) fail("a list longer than GraceUI takes");
    const nlohmann::json at = nlohmann::json::parse(b, nullptr, false);
    if (at.is_discarded() || !at.is_object()) fail("a list that is no JSON");
    text_of(at, "title", 80, true);
    text_of(at, "note", 40);
    text_of(at, "empty", 200);
    std::vector<std::string> ids;
    const auto id = [&](const nlohmann::json& one) {
      const std::string s = one.at("id").get<std::string>();
      const bool ours = !s.empty() && s.size() <= 64 && std::ranges::all_of(s, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
      });
      if (!ours) fail("an id that GraceUI doesn't take");
      if (std::ranges::find(ids, s) != ids.end()) fail("an id given twice");
      ids.push_back(s);
    };
    const auto picture = [&](const nlohmann::json& one) {
      if (const auto p = one.find("picture"); p != one.end() && p->get<std::size_t>() >= cells_) fail("a picture that the sheet hasn't got");
    };
    const auto its_own = [&](const nlohmann::json& one, const Wares::Good& good) {
      const auto p = one.find("picture");
      if (p == one.end()) return;
      if (!good.icon) fail("a picture of a good that has none");
      const std::size_t across = sheet_.width / kWaresCell, cell = p->get<std::size_t>(), middle = (kWaresCell - 1) / 2;
      const std::size_t x = cell % across * kWaresCell + middle, y = cell / across * kWaresCell + middle;
      if (sheet_.rgba[4 * (y * sheet_.width + x)] != static_cast<std::uint8_t>(shade(*good.icon))) fail("another good's picture");
    };
    if (at.at("tabs").size() > kTabs || at.at("rows").size() > kRows) fail("more than GraceUI takes");
    for (const auto& one : at.at("tabs")) {
      id(one);
      text_of(one, "label", 24, true);
      picture(one);
    }
    if (std::ranges::find(ids, at.at("tab").get<std::string>()) == ids.end()) fail("a tab that isn't there");
    ids.clear();
    std::uint32_t marked = 0;
    for (const auto& one : at.at("rows")) {
      id(one);
      text_of(one, "label", 200, true);
      text_of(one, "note", 400);
      text_of(one, "value", 24);
      text_of(one, "value_note", 40);
      text_of(one, "kind", 60);
      picture(one);
      const Wares::Good* const good = w_.chosen(one.at("id").get<std::string>());
      if (good == nullptr) fail("a row that is no good");
      its_own(one, *good);
      const bool none = good->left == 0u;
      if (one.value("press", true) == none || one.contains("why") != none) {
        fail("one that is sold out can be pressed, or another can't");
      }
      if (!one.contains("marked")) continue;
      if (++marked > 1) fail("the light waits on two");
      if (good->row != pressed_) fail("the light waits on a good that the player didn't press last");
    }
  }

  Wares w_;
  OwnGoods o_;
  OwnList l_;
  std::optional<WaresAsk> listed_;   // its question
  std::uint64_t listed_ms_ = 0;      // and when it came
  std::vector<Carried> has_;         // what the player carries, while their own goods are open
  std::uint32_t long_lists_ = 0;
  std::optional<WaresAsk> things_;   // the question for some of them
  bool open_ = false, own_ = false;
  std::uint32_t first_ = 0, last_ = 0;
  std::uint64_t now_ = 1'000;
  std::uint32_t row_ = 0;
  std::optional<std::uint32_t> pressed_;
  std::vector<Wares::PictureAsk> drawing_;  // pictures asked for and not answered
  Wares::PictureAsk drawn_{};               // the one answered last
  std::uint64_t wanted_ms_ = 0;             // the player's own goods, since when
  bool waited_ = false;                     // for the kinds that aren't judged, long enough
  std::size_t cells_ = 0, told_n_ = 0;
  WareSheet sheet_;
  std::optional<WaresAsk> asked_;
  Wares::Kinds kinds_{}, judged_{}, ordered_{};  // as told last, and as told while nothing was shown
  std::map<std::uint32_t, WaresTold> coming_, sale_;  // told as for sale: of the reading at hand, and of those before
};

// Asked and answered every time, be it that nothing was found, a count comes to its end, with a note for each kind it was given a place of.
void count(In in) {
  WaresCensus::Places places;
  std::size_t kinds = 0;
  for (auto& p : places) {
    if (const std::uint32_t at = in.byte(); at % 3 != 0) {
      p = at * 2;
      ++kinds;
    }
  }
  const bool never = in.byte() % 4 == 3;  // the game's picture sheets are never found
  WaresCensus c(places);
  std::size_t told = 0;
  for (std::size_t turn = 0;; ++turn) {
    if (turn > 4 * proto::kItemKinds * (proto::kWareRow + 4)) fail("a count that never ends");
    const bool over = c.step();
    for (const auto& n : c.notes()) {
      if (n.pictured > n.numbers || n.held > n.rows) fail("more counted than there are");
      told += n.own ? 1 : 0;
    }
    if (over) break;
    if (const auto a = c.ask()) {
      if ((a->ref & kCensusRefs) == 0) fail("a question's number like a shop's");
      WaresTold t;
      t.ref = a->ref;
      const std::uint32_t bytes = std::min<std::uint32_t>(in.byte() * 4, proto::kWareRow), rows = in.byte() % 80;
      const std::uint32_t seed = in.byte();
      t.what = WaresTold::What::Raw;
      for (std::uint32_t r = 0; r < rows; ++r) {
        t.got = seed != 0 && r % seed == 7 ? WaresTold::Got::Unread : WaresTold::Got::Read;
        t.bytes = r % 9 == 8 ? bytes / 2 : bytes;
        for (std::uint32_t i = 0; i < t.bytes; ++i) t.raw[i] = static_cast<std::byte>(i % (seed + 1) == 0 ? r : i % 7 == 0 ? 0xFF : 0);
        c.told(t);
      }
      t.what = WaresTold::What::End;
      c.told(t);
    }
    if (const auto p = c.pictured()) {
      if (p->numbers.empty() || !std::ranges::is_sorted(p->numbers) || p->numbers.front() == 0) fail("numbers that are none");
      const std::uint32_t how = in.byte();
      c.found(p->ref, never || how % 5 == 1 ? std::nullopt : std::optional(static_cast<std::uint32_t>(how % (p->numbers.size() + 1))));
    }
  }
  if (told > kinds) fail("a kind's own place told twice");
}

// Likewise whether a number can be one to sort by; and a kind is never said to hold that has too few things with one.
void order(In in) {
  WaresOrder::Places places;
  for (auto& p : places) {
    if (const std::uint32_t at = in.byte(); at % 3 != 0) p = at;
  }
  const std::uint32_t how = in.byte();
  const bool search = how % 2 == 0;
  WaresOrder::Places worths;
  for (std::size_t k = 0; k < worths.size(); ++k) {
    if (how >> (k + 1) & 1u) worths[k] = 4 * in.byte();
  }
  WaresOrder o(places, search, worths);
  std::size_t own_worths = 0, valued = 0;
  std::size_t own = 0, held = 0;
  bool across = false;
  for (std::size_t turn = 0;; ++turn) {
    if (turn > 2 * proto::kItemKinds + 2) fail("a look at the order that never ends");
    const bool over = o.step();
    for (const auto& n : o.notes()) {
      if (n.held > n.rows || n.numbers > n.held || n.sorts > n.runs || n.runs > n.held || n.back >= std::max(1u, n.held)) {
        fail("more counted than there are");
      }
      if (n.holds && (n.rows < kOrderLeast || n.held * 2 < n.rows)) fail("an order of too few things");
      if (n.own && !places[static_cast<std::size_t>(n.thing)]) fail("a kind that has no place");
      own += n.own ? 1 : 0;
      held += n.own && n.holds ? 1 : 0;
    }
    const auto aparts = o.aparts();
    if (aparts.size() > kApartTold || (!aparts.empty() && !search)) fail("bytes looked for that aren't asked for");
    for (const auto& a : aparts) {
      if (a.sorts > a.runs || a.runs > a.rows || a.chance > a.rows) fail("more of a byte's than there are");
      if (a.place >= a.by && a.place - a.by < 4) fail("the number told as what stands beside it");
    }
    for (const auto& w : o.worths()) {
      if (w.none + w.zero + w.some + w.odd != w.rows || w.sums > w.some || w.round > w.some) fail("more sums than there are things");
      if (w.holds && (w.rows < kOrderLeast || w.odd != 0 || w.some == 0)) fail("sums where none can be");
      if (!worths[static_cast<std::size_t>(w.thing)] || (!w.own && (!search || !w.holds))) fail("sums of a kind that has no place");
      own_worths += w.own ? 1 : 0;
      valued += w.own && w.holds ? 1 : 0;
    }
    for (const proto::ItemKind k : o.valued()) {
      if (!worths[static_cast<std::size_t>(k)] || valued-- == 0) fail("a kind with sums that has none");
    }
    for (const proto::ItemKind k : o.held()) {
      if (!places[static_cast<std::size_t>(k)] || held-- == 0) fail("a kind in order that isn't");
    }
    if (const auto a = o.across()) {
      if (across || !over || a->runs < a->tabs.size()) fail("the tabs told wrongly");
      across = true;
    }
    if (over) break;
    if (const auto a = o.ask()) {
      if ((a->ref & kOrderRefs) == 0 || (a->ref & kCensusRefs) != 0) fail("a question's number like another's");
      WaresTold t;
      t.ref = a->ref;
      t.what = WaresTold::What::Raw;
      const std::uint32_t rows = in.byte() % 80, by = in.byte(), sorts = 1 + in.byte() % 24;
      for (std::uint32_t r = 0; r < rows; ++r) {
        const std::uint32_t is = in.byte();
        t.row = r;
        t.got = is == 255 ? WaresTold::Got::Unread : WaresTold::Got::Read;
        t.group = is % 7 == 6 ? std::nullopt : std::optional(r % sorts);
        t.order = is % 5 == 4 ? std::nullopt : std::optional(1 + (by % 2 == 0 ? r % sorts * 1000 : 0) + is);
        t.tab = is % 11 == 10 ? std::nullopt : std::optional(static_cast<proto::WareTab>(r % sorts % proto::kWareTabs.size()));
        t.bytes = in.byte() % 3 == 0 ? is : 40;
        for (std::uint32_t i = 0; i < t.bytes; ++i) t.raw[i] = static_cast<std::byte>(i % 4 == 0 ? r % sorts * by : i % 4 == 1 ? is : 0);
        t.sell = is % 13 == 12 ? std::nullopt : std::optional(by % 5 == 0 ? static_cast<std::int32_t>(is) - 2 : 10 * static_cast<std::int32_t>(is % 9));
        o.told(t);
      }
      t.what = WaresTold::What::End;
      o.told(t);
    }
  }
  if (own_worths != static_cast<std::size_t>(std::ranges::count_if(worths, [](const auto& p) { return p.has_value(); }))) {
    fail("not one count of sums for each kind");
  }
  if (own != static_cast<std::size_t>(std::ranges::count_if(places, [](const auto& p) { return p.has_value(); }))) {
    fail("not one note for each kind");
  }
}

// And what a page is in order by: whatever pages come and whatever is answered, one question at a time and none while a
// page is up, no more told than there is, each page's kind once, and it comes to its end.
void sorted(In in) {
  PageOrder o;
  proto::Ui ui;
  std::set<std::tuple<bool, std::uint8_t, proto::ItemKind>> been;
  std::optional<WaresAsk> asked;
  bool up = false;
  // Once nothing comes any more, what is left is asked about: thirty pages of 400 things, 32 at a time.
  for (std::size_t left = 30 * 14; left != 0; left -= in.left == 0 ? 1 : 0) {
    const std::uint32_t what = in.left == 0 ? 255 : in.byte();
    if (what % 4 == 0) {  // a page, and its things
      const std::uint32_t n = in.byte(), from = in.byte(), step = in.byte(), many = in.byte();
      proto::Ui::Page& page = ui.shop_page.emplace();
      page.across = static_cast<std::uint8_t>(what % 32 == 0 ? in.byte() : 5);
      page.tab = static_cast<std::uint8_t>(many % 16 == 15 ? 0xFF : many % 16);
      ui.page_things.clear();
      for (std::uint32_t i = 0; i < n + (many / 16) * 10; ++i) {
        const std::uint32_t thing = from + i * step;
        const auto kind = static_cast<proto::ItemKind>(what % 64 == 4 ? thing % 9 : 4);
        (void)ui.page_things.try_push_back({thing % 13 == 1 ? 0 : proto::page_thing(kind, thing % 251), i});
      }
      o.look(&ui, many % 32 < 16);
      up = true;
    } else {
      o.look(nullptr, false);
      up = false;
    }
    if (const auto a = o.ask()) {
      if (up) fail("a question while the page is up");
      if (asked) fail("two questions at once");
      if ((a->ref & kSortedRefs) == 0 || a->ref >= 2 * kSortedRefs) fail("a question's number like another's");
      if (a->kind != WaresAsk::Kind::Things || !a->raw || a->how_many == 0 || a->how_many > a->some.size()) {
        fail("an odd question");
      }
      asked = a;
    }
    if (asked && what % 2 == 1) {
      WaresTold t;
      t.ref = asked->ref;
      const std::uint32_t seed = in.left == 0 ? 3 : in.byte();
      for (std::uint32_t i = 0; i < asked->how_many + seed % 3; ++i) {
        const std::uint32_t is = asked->some[i % asked->some.size()].number;
        t.what = WaresTold::What::Good;
        t.row = i;
        t.got = is % 17 == 16 ? WaresTold::Got::Unread : WaresTold::Got::Read;
        t.order = is % 5 == 4 ? std::nullopt : std::optional(is * seed);
        t.group = is % 7 == 6 ? std::nullopt : std::optional(is / 16);
        t.bytes = seed % 32 == 31 ? ~0u : is % 11 == 10 ? is : 40;
        for (std::uint32_t b = 0; b < 40; ++b) {
          t.raw[b] = static_cast<std::byte>(b % 4 == 0 ? is : b % 4 == 1 ? is / 16 : is * seed + b);
        }
        o.told(t);
      }
      t.what = WaresTold::What::End;
      o.told(t);
      asked.reset();
    }
    for (const auto& n : o.notes()) {
      if (!been.insert({n.of.sells, n.of.tab, n.of.thing}).second) fail("a page's kind told twice");
      if (n.things < 2 || n.things > proto::kMostPageThings || n.pairs + n.lines >= n.things) {
        fail("more pairs than there are");
      }
      if (n.by_order.rises + n.by_order.falls > n.pairs || n.by_number.rises + n.by_number.falls > n.pairs ||
          n.group_off > n.pairs + n.lines || (n.lines != 0 && !n.of.sells)) {
        fail("more counted of a page than there is");
      }
    }
    for (const auto& n : o.sorted()) {
      if (n.run.falls > n.run.rises || n.place % n.wide != 0 || n.place + n.wide > proto::kWareRow) {
        fail("a place that is none");
      }
    }
    for (const auto& n : o.lined()) {
      if (!n.of.sells || n.place >= proto::kWareRow) fail("a line where none is drawn");
    }
  }
  if (o.ask() || asked) fail("a page's order that never ends");
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size == 0) return 0;
  const In in{data + 1, size - 1};
  if (data[0] % 16 == 13) {
    sorted(in);
  } else if (data[0] % 8 == 7) {
    count(in);
  } else if (data[0] % 8 == 6) {
    order(in);
  } else {
    Shop{}.run(in);
  }
  return 0;
}
