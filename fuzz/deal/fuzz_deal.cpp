// en_fuzz_deal: a thing bought or sold for the player on the game's own page (the shell's goods_deal.hpp), held to an
// invented page with the rules of the game's. The input deals the goods, the time that each look and each tap takes, and
// a player who meddles: who moves the light, changes the box's number, buys by hand, leaves, or opens the other page.
// A finding, besides any sanitizer report: our press of OK on anything but the wanted thing, on the other of the two
// pages, or in a box with another number than 1; more than one of them; any of them before the light was shown to go
// right, in a fight, or with no order; "bought" told where nothing was, or more than one piece; the pages shut for the
// rest of the game where nothing went wrong; an order that never ends.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <optional>
#include <utility>
#include <vector>

#include "en/shell/goods_deal.hpp"

namespace {

using namespace en;
using namespace en::shell;
using proto::Ui;
using Side = GoodsDeal::Side;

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
  std::uint32_t below(std::uint32_t n) { return n == 0 ? 0 : byte() % n; }
  bool one_in(std::uint32_t n) { return byte() % n == n - 1; }
};

constexpr std::uint64_t kStepMs = 16;
constexpr std::uint64_t kHeldByGrace = 150;      // for so long GraceUI keeps the player's keys from the game
constexpr std::uint64_t kEndsWithin = kDealMostMs + 500;  // or the core has given it up
constexpr std::uint32_t kHandles = 0x5000'0000;

struct Cell {
  std::uint32_t number = 0;  // 0: nothing stands there
  std::uint32_t one = 0;     // its handle in the player's list
  std::uint32_t price = 0;
  std::uint32_t many = 0;
};
enum class Front : std::uint8_t { None, Page, Box, Question };

// The game.
struct Game {
  std::vector<Cell> shop;               // what the merchant sells
  std::vector<std::vector<Cell>> sack;  // the player's own, a page for each kind of things
  std::uint32_t across = 5;
  std::uint32_t runes = 0;
  bool box = true, question = false;
  std::uint32_t box_says = 1;
  bool closes = false;  // the page goes with the sale

  Front front = Front::None;
  Side side = Side::Buy;
  std::uint32_t tab = 0, window = 300;
  std::uint32_t lit = 0, pieces = 1;
  std::uint32_t taken = 0;  // pieces bought or sold, whoever pressed

  std::vector<Cell>& page() { return side == Side::Sell ? sack[tab] : shop; }
  void open(Side s, std::uint32_t t) {
    side = s;
    tab = s == Side::Sell ? t : 0;
    lit = 0;
    ++window;
    front = Front::Page;
  }
  void pay() {
    Cell& c = page()[lit];
    front = closes ? Front::None : Front::Page;
    if (side == Side::Buy) {
      if (c.price * pieces > runes) return;
      runes -= c.price * pieces;
    } else {
      if (c.many < pieces) return;
      runes += c.price * pieces;
      c.many -= pieces;
      if (c.many == 0) c = {};
    }
    taken += pieces;
  }
  void press(PageTap t) {
    const auto n = static_cast<std::uint32_t>(page().size());
    if (front == Front::None) return;
    if (t == PageTap::Back) {
      front = front == Front::Page ? Front::None : Front::Page;
      return;
    }
    if (front == Front::Question) {
      if (t == PageTap::Choose) pay();
      return;
    }
    if (front == Front::Box) {
      if (t == PageTap::Up) ++pieces;
      if (t == PageTap::Down && pieces > 1) --pieces;
      if (t != PageTap::Choose) return;
      if (question) front = Front::Question;
      else pay();
      return;
    }
    switch (t) {
      case PageTap::Choose:
        if (n == 0 || page()[lit].number == 0) return;
        pieces = box ? box_says : 1;
        if (box) front = Front::Box;
        else if (question) front = Front::Question;
        else pay();
        return;
      case PageTap::Left: lit = lit > 0 ? lit - 1 : lit; return;
      case PageTap::Right: lit = lit + 1 < n ? lit + 1 : lit; return;
      case PageTap::Up: lit = lit >= across ? lit - across : lit; return;
      case PageTap::Down: lit = lit + across < n ? lit + across : lit; return;
      case PageTap::NextKind:
      case PageTap::PreviousKind: {
        if (side != Side::Sell) return;
        const auto all = static_cast<std::uint32_t>(sack.size());
        tab = (tab + (t == PageTap::NextKind ? 1 : all - 1)) % all;
        lit = 0;
        return;
      }
      case PageTap::Back:
      case PageTap::None: return;
    }
  }
};

// The game, the looks at it, GraceUI between it and the two hands, and the deal.
class Play {
 public:
  explicit Play(In in) : in_(in) {
    const auto cell = [&](std::uint32_t number) {
      return Cell{number, kHandles + number, 10 * (1 + in_.below(6)), 1 + in_.below(5)};
    };
    game_.across = 1 + in_.below(6);
    const std::uint32_t goods = 1 + in_.below(24);
    std::uint32_t number = 100;
    for (std::uint32_t i = 0; i < goods; ++i) game_.shop.push_back(cell(number++));
    game_.sack.resize(proto::kWareTabs.size());
    for (std::uint32_t t = 0; t < 4; ++t) {
      for (std::uint32_t sort = in_.below(4); sort > 0; --sort) {  // each sort begins a row
        while (game_.sack[t].size() % game_.across != 0) game_.sack[t].push_back({});
        for (std::uint32_t i = 1 + in_.below(7); i > 0; --i) game_.sack[t].push_back(cell(number++));
      }
    }
    game_.runes = 20 * in_.byte();
    const std::uint32_t how = in_.byte();
    game_.box = (how & 1) == 0;
    game_.question = (how & 6) == 6;
    game_.box_says = (how & 24) == 24 ? 2 : 1;
    game_.closes = (how & 96) == 96;
    look_ms_ = 50 + 10 * in_.below(12);
    sent_ms_ = kStepMs * in_.below(4);
    light_ms_ = 10 * in_.below(5);  // never later than GraceUI's taps and our waits allow for
    meddles_ = in_.below(4) == 0 ? 0 : 3 + in_.byte();
    if (in_.one_in(4)) list_ms_ = 400;
  }

  void run() {
    for (std::uint32_t order = 0; order < 8 && in_.left > 0; ++order) one();
  }

 private:
  struct Shown {
    std::uint64_t at = 0;
    Ui ui;
    std::uint32_t runes = 0;
    Side side = Side::Unknown;
  };

  // One press of "Buy" or "Sell" on our screen, and the way in that opens the page for it.
  void one() {
    const Side side = in_.one_in(2) ? Side::Sell : Side::Buy;
    const std::uint32_t tab = side == Side::Sell ? in_.below(4) : 0;
    auto& all = side == Side::Sell ? game_.sack[tab] : game_.shop;
    if (all.empty()) return;
    const Cell wanted = all[in_.below(static_cast<std::uint32_t>(all.size()))];
    if (wanted.number == 0) return;
    side_ = side;
    wanted_ = wanted;
    choices_ = counts_ = 0;
    hand_after_ = pressed_ = false;
    peace_ = true;
    trusted_ = deal_.trusted(side == Side::Sell);
    const std::uint64_t since = now_;
    GoodsDeal::What what{{proto::ItemKind::Goods, wanted.number}};
    if (side == Side::Sell) what.tab = static_cast<proto::WareTab>(tab);
    const bool sells = side == Side::Sell;
    deal_.want({{}, sells ? wanted.one : 7'000 + wanted.number, wanted.price, sells}, what, now_);
    led_ = now_ + 64 * in_.byte();  // their list takes its time, and the page a little more
    opens_ = led_ + 16 * in_.below(64);
    const Side opened = in_.one_in(16) ? (side == Side::Buy ? Side::Sell : Side::Buy) : side;
    const std::uint32_t at_tab = in_.one_in(2) ? tab : in_.below(6);
    busy_ = true;
    for (;;) {
      if (opens_ != 0 && now_ >= opens_) {
        opens_ = 0;  // where the player has one up, the order to open it does nothing
        if (game_.front == Front::None) game_.open(opened, at_tab);
      }
      if (const auto end = wake()) {
        const bool done = told(end->how) == core::BuyEnd::Bought;
        if (done && !hand_after_ && game_.taken - before_ != 1) fail("told as bought or sold, and it wasn't one piece");
        if (end->chose != pressed_) fail("whether it was chosen isn't what the deal says");
        const bool shut = told(end->how) == core::BuyEnd::Wrong || (end->how == GoodsEnd::Differs && !shut_);
        if (shut && !hand_after_) fail("shut for the rest of the game, and nothing went wrong");
        shut_ = shut_ || shut;
        break;
      }
      if (now_ > since + kEndsWithin) fail("an order that never ends");
    }
    busy_ = false;
    if (in_.one_in(2)) game_.front = Front::None;
    for (std::uint32_t idle = in_.below(40); idle > 0; --idle) {
      if (wake()) fail("an end with no order");
    }
  }

  std::optional<GoodsDeal::End> wake() {
    player();
    tap();
    look();
    const Shown& s = seen_;
    hand_.look(s.at);
    if (list_begun_ != 0 && now_ >= list_begun_ + list_ms_) deal_.list(list_, std::exchange(list_begun_, 0));
    if (list_begun_ == 0 && deal_.wants_list()) {
      list_begun_ = now_;
      list_.clear();
      for (const auto& page : game_.sack) {
        for (const Cell& c : page) {
          if (c.number == 0) continue;
          list_.push_back({.ware = {proto::ItemKind::Goods, c.number}, .one = c.one, .many = c.many, .worn = false});
        }
      }
    }
    const auto end = deal_.step({&s.ui, s.side, s.runes, s.at, true, now_ < led_}, {true, false}, peace_, now_,
                                [&](PageTap t) { return ask(t); });
    now_ += kStepMs;
    return end;
  }

  LineTaps::Asked ask(PageTap t) {
    if (!busy_) fail("a tap with no order");
    if (!peace_ && !pressed_) fail("a tap in a fight");
    if (t == PageTap::Choose || t == PageTap::Back) {
      const Tapped free = hand_.now(false, t == PageTap::Choose, now_, [&] {
        held_to_ = now_ + kHeldByGrace;
        return Tapped::Taken;
      });
      if (free != Tapped::Taken) return {free, 0};
    }
    if (under_way_ != PageTap::None || in_.one_in(23)) return {Tapped::Later, 0};
    under_way_ = t;
    if (t == PageTap::Choose && !std::exchange(pressed_, true)) before_ = game_.taken;
    read_ = now_ + 10 + 10 * in_.below(6);
    ends_ = read_ + 10 * in_.below(6);
    was_read_ = false;
    how_ = in_.one_in(61) ? Tapped::Unread : Tapped::Given;
    return {Tapped::Taken, ++ticket_};
  }

  // GraceUI's tap: the game reads it some time after it was asked for.
  void tap() {
    if (under_way_ == PageTap::None) return;
    if (!was_read_ && now_ >= read_) {
      was_read_ = true;
      if (how_ != Tapped::Unread) ours();
    }
    if (now_ < ends_) return;
    under_way_ = PageTap::None;
    deal_.over({ticket_, how_});
  }

  // Our press reaches the game.
  void ours() {
    if (under_way_ == PageTap::Choose && game_.front != Front::None) {
      if (game_.side != side_) fail("OK on the other of the two pages");
      if (game_.front == Front::Question) fail("OK to a yes or no");
      if (game_.front == Front::Box) {
        if (++counts_ > 1) fail("OK twice in the box");
        if (game_.pieces != 1) fail("OK in a box with another number than 1");
      } else {
        if (!trusted_) fail("something chosen before the light was shown to go right");
        if (++choices_ > 1) fail("more than one thing chosen");
      }
      const auto& page = game_.page();
      if (page.empty() || page[game_.lit].number != wanted_.number) fail("OK on another thing than the wanted one");
    }
    game_.press(under_way_);
    moved();
  }

  // The player's own hand. What GraceUI holds back never reaches the game; what comes into a tap of ours ends it.
  void player() {
    if (meddles_ == 0 || in_.left == 0 || in_.byte() % meddles_ != 0) return;
    const std::uint32_t what = in_.below(13);
    if (what == 12) {  // a fight begins, or is over
      peace_ = !peace_;
      return;
    }
    if (now_ < held_to_ || under_way_ == PageTap::Choose || under_way_ == PageTap::Back) return;
    if (under_way_ != PageTap::None) how_ = Tapped::Player;
    if (pressed_) hand_after_ = true;
    if (what == 11) {  // another page, by hand
      game_.open(in_.one_in(2) ? Side::Sell : Side::Buy, in_.below(5));
    } else if (what == 10) {  // something dies of its wounds
      game_.runes += 10 * (1 + in_.below(9));
    } else {
      constexpr PageTap kKeys[] = {PageTap::Left, PageTap::Right, PageTap::Up, PageTap::Down, PageTap::Right,
                                   PageTap::Down, PageTap::Choose, PageTap::Back, PageTap::NextKind, PageTap::PreviousKind};
      game_.press(kKeys[what]);
    }
    moved();
  }
  void moved() { moved_ = now_; }

  // A look at the game, and its way to the deal. The light shows a little later where it went, and its number with it.
  void look() {
    if (now_ >= moved_ + light_ms_) light_ = game_.lit, light_tab_ = game_.tab, light_window_ = game_.window;
    if (now_ >= looked_ + look_ms_) {
      looked_ = now_;
      Shown s;
      s.at = now_;
      s.runes = game_.runes;
      s.ui.talk_window_number = game_.window;
      if (game_.front == Front::Question) s.ui.talk_kind = Ui::Window::Question;
      if (game_.front == Front::Page || game_.front == Front::Box) {
        s.side = game_.side;
        page(s.ui);
      }
      on_way_.push_back(std::move(s));
    }
    while (!on_way_.empty() && now_ >= on_way_.front().at + sent_ms_) {
      seen_ = std::move(on_way_.front());
      on_way_.pop_front();
    }
  }
  void page(Ui& ui) {
    const auto& all = game_.page();
    Ui::Page p;
    p.cells = static_cast<std::uint16_t>(all.size());
    p.across = static_cast<std::uint8_t>(game_.across);
    p.tab = static_cast<std::uint8_t>(game_.side == Side::Sell ? game_.tab : Ui::kNoTab);
    p.box = game_.front == Front::Box;
    if (p.box) p.pieces = game_.pieces;
    std::uint32_t lit = game_.lit;
    if (light_tab_ == game_.tab && light_window_ == game_.window && light_ < all.size()) lit = light_;
    p.lit = static_cast<std::uint16_t>(lit);
    const bool sells = game_.side == Side::Sell;
    if (!p.box && lit < all.size()) {
      p.told = !in_.one_in(53);
      const Cell& c = all[lit];
      p.kind = proto::ItemKind::Goods;
      p.number = c.number;
      p.one = sells ? c.one : 0;
      p.many = c.number == 0 ? 0 : 1;
    }
    if (!in_.one_in(53)) {
      for (const Cell& c : all) {
        const std::uint32_t is = c.number == 0 ? 0 : proto::page_thing(proto::ItemKind::Goods, c.number);
        if (!ui.page_things.try_push_back({is, sells ? c.one : 0})) break;
      }
    }
    ui.shop_page = p;
  }

  In in_;
  Game game_;
  GoodsDeal deal_;
  HeldBack hand_;
  std::uint64_t now_ = 10'000;

  Side side_ = Side::Buy;
  Cell wanted_;
  bool busy_ = false, trusted_ = false, hand_after_ = false, pressed_ = false, shut_ = false, peace_ = true;
  std::uint32_t choices_ = 0, counts_ = 0, before_ = 0;
  std::uint64_t led_ = 0, opens_ = 0, held_to_ = 0;

  PageTap under_way_ = PageTap::None;
  std::uint64_t read_ = 0, ends_ = 0, ticket_ = 40;
  bool was_read_ = false;
  Tapped how_ = Tapped::Given;

  std::uint64_t look_ms_ = 100, sent_ms_ = 0, light_ms_ = 0, list_ms_ = 150, looked_ = 0, moved_ = 0;
  std::uint32_t light_ = 0, light_tab_ = 0, light_window_ = 0, meddles_ = 0;
  std::deque<Shown> on_way_;
  Shown seen_;
  std::uint64_t list_begun_ = 0;
  std::vector<Carried> list_;
};

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size > 4'096) return 0;
  Play(In{data, size}).run();
  return 0;
}
