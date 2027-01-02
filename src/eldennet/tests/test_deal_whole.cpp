// One good bought or sold from our own screen in one go (O286's note of 2027-01-01), from the press of "Buy" to the word
// about it: the whole core, which finds the way to the game's page and says how it ended, and the shell's presses (the
// talk key, the line of the merchant's list, the good on the page) together, each with its own clocks, over one merchant
// of the test's own. What the two halves ask of each other is played by each against an invented other elsewhere
// (test_market_walk.cpp, fuzz/deal); here nothing stands between them but the DLL's wiring (win/line_taps.cpp,
// win/goods_taps.cpp), which is repeated below.
//
// Whatever the merchant's greeting, the looks, the taps and the player's own hand do: one press buys one piece of that
// good at the most, no OK of ours comes once the player was told how it ended, what they are told is so, and it ends. And
// where nobody meddles and nothing is slow, each press but the first of a start brings the piece.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "../../en-core/tests/snapshots.hpp"
#include "en/core/content.hpp"
#include "en/core/core.hpp"
#include "en/core/talk_rows.hpp"
#include "en/shell/goods_deal.hpp"
#include "en/shell/line_taps.hpp"
#include "en/shell/talk_open.hpp"

using namespace en;
using namespace en::core;
using namespace en::shell;
using namespace en::core::test;
using proto::Ui;

namespace {

constexpr proto::ChrHandle kKeeper{0x500};
constexpr std::int64_t kBuy = 4, kSell = 6, kLeave = 9;  // the entries of their list
constexpr std::int64_t kEntries[] = {kBuy, kSell, kLeave};
constexpr std::uint32_t kKinds = 18, kFull[] = {0, 2, 15};  // the kinds of the page for selling, and those with things
constexpr std::uint64_t kWakeMs = 16;
constexpr std::uint64_t kGoodsPressMs = 30'000;  // GraceUI's, from the player's own press
constexpr std::uint32_t kWalks = 12;  // 1,000 took nine minutes on one core and found nothing more (2027-01-02)

struct Cell {
  std::uint32_t number = 0;  // 0: nothing stands there
  std::uint32_t one = 0;     // its handle in the player's list
  std::uint32_t price = 0;
  std::uint32_t many = 0;
};

// How the world of one walk is.
struct Ways {
  std::uint64_t greeting_ms = 2'000;  // at the most
  std::uint64_t look_ms = 100;
  std::uint32_t meddles = 0;  // one wake in so many the player's own hand does something; 0: never
  std::uint32_t slips = 0;    // one tap in so many goes wrong; 0: none
  std::uint32_t breaks = 0;   // one wake in so many, and once a walk, the core's own part fails; 0: never
  bool mouse = true;          // our screen holds the mouse as well
};

class Street {
 public:
  Street(std::uint32_t seed, const Ways& ways) : rng_(seed), ways_(ways) {
    REQUIRE(core_.load_content(builtin_content(), Realm::Eval).empty());
    Behaviour b;
    b.features.game_answers = b.features.buy_here = true;
    core_.set_behaviour(b);
    feed(in(data_ready()));
    feed(CoreInput{proto::NetHealth{true}});
    feed(in(playthrough_ready()));
    for (std::uint32_t i = 0; i < 7; ++i) shop_.push_back({101 + i, 0, 10 * (1 + pick(9)), 1});
    for (const std::uint32_t kind : kFull) {
      for (std::uint32_t i = 0; i < 8; ++i) {
        const std::uint32_t is = 10 * kind + i;
        sacks_[kind].push_back({201 + is, 0x5000'0000 + is, 10 * (1 + pick(9)), 2 + pick(5)});
      }
      sacks_[kind][3] = {};  // a sort begins a row of its own
    }
    wait(6'000);
    wares();
    REQUIRE(rows_told_);
  }

  // One press of "Buy" or "Sell", and all that comes of it. Then the player leaves the merchant's talk, or stays in it
  // for one more: after a good one the goods stand beside the game's own list.
  void deal(bool selling, bool stays = false) {
    if (up_ != Up::None && open_ != (selling ? kSell : kBuy)) leave(), wait(2'500);
    if (up_ == Up::List) ++counts_["in the same talk"];
    if (open_ != (selling ? kSell : kBuy)) {
      event(proto::UiEvent{proto::UiEvent::Ask{kKeeper, selling ? "Sell" : "Purchase"}});
      wait(1'500);
    }
    if (open_ != (selling ? kSell : kBuy)) return say("no goods");  // the player's hand was faster
    const std::uint32_t kind = kFull[pick(static_cast<std::uint32_t>(std::size(kFull)))];
    const std::vector<Cell>& from = selling ? sacks_[kind] : shop_;
    const Cell wanted = from[pick(static_cast<std::uint32_t>(from.size()))];
    if (wanted.number == 0 || (selling && wanted.many < 2)) return;
    order_ = Order{selling ? wanted.one : wanted.number, wanted, kind, selling, now_};
    ++counts_["pressed"];
    say((selling ? "sell " : "buy ") + std::to_string(wanted.number));
    event(proto::UiEvent{proto::UiEvent::Buy{order_->ware}});
    // After something went wrong there the button only opens the shop, until the next start.
    bool& shut = selling ? shut_sale_ : shut_shop_;
    const std::uint64_t until = now_ + (shut ? 30'000 : 75'000);
    while (now_ < until && !order_->told && !order_->nothing && !order_->off) wake();
    if (!order_->told && !order_->nothing && !order_->off && !shut) fault("no word about how it ended");
    if (shut && order_->told) fault("at it again after something went wrong");
    shut = shut || order_->told == BuyEnd::Wrong || order_->told == BuyEnd::Differs;
    wrong_ = wrong_ || order_->told == BuyEnd::Wrong;
    wait(1'000 + 100 * pick(30));
    // What was chosen before it was taken back is looked at until the page has gone.
    if (deal_.busy() && !order_->off) fault("the shell is at it still");
    settle();
    order_.reset();
    if (!stays) leave();
    while (up_ == Up::Page || up_ == Up::Box) {  // the first of a start only shows, and stays there
      page_at_ = 0;
      press(Key::Back, false);
    }
    wait(2'500);
    if (deal_.busy()) fault("the shell is at it with no page");
    wares();
    wait(500);
  }

  [[nodiscard]] const std::vector<std::string>& faults() const { return faults_; }
  [[nodiscard]] const std::string& trail() const { return trail_; }
  [[nodiscard]] std::map<std::string, int>& counts() { return counts_; }
  [[nodiscard]] std::optional<std::int64_t> open() const { return open_; }

 private:
  struct Order {
    std::uint32_t ware = 0;
    Cell wanted;
    std::uint32_t kind = 0;
    bool selling = false;
    std::uint64_t at = 0;
    std::uint32_t ours = 0;            // pieces that our OK bought or sold
    bool hand = false;                 // the player's own hand did something, or their runes changed
    bool slipped = false;              // a tap of ours went wrong
    bool nothing = false;              // the way in came to nothing
    bool off = false;                  // the core took it back
    std::optional<BuyEnd> told = {};
  };
  enum class Up : std::uint8_t { None, Line, List, Page, Box };
  enum class Key : std::uint8_t { None, Talk, Up, Down, Left, Right, Ok, Back, Next, Previous };

  std::uint32_t pick(std::uint32_t n) { return static_cast<std::uint32_t>(rng_() % n); }
  bool one_in(std::uint32_t n) { return n != 0 && pick(n) == 0; }
  void fault(const std::string& what) { faults_.push_back(what + " at " + std::to_string(now_)); }
  void say(const std::string& what) { trail_ += std::to_string(now_) + " " + what + "; "; }

  // ---- The core, and what the DLL does with its orders ----

  void feed(CoreInput input) {
    const Outputs out = core_.step(std::move(input), static_cast<Mono>(now_));
    open_ = out.ui.person ? out.ui.person->open : std::nullopt;
    const bool box = out.ui.chat.view == proto::BoxView::Open;
    chat_ = box;
    keys_ = box || out.ui.person;
    const bool reads = out.rows_want == kKeeper;
    if (reads && !reads_) rows_at_ = now_ + 200;
    reads_ = reads;
    // answer_want, open_want and goods_want (win/conversation.cpp), in their order.
    if (out.choose) {
      answer_ = out.choose;
      answer_box_ = box ? out.ui.chat.conv : 0;
    }
    answer_stands_ = box && out.ui.chat.conv == answer_box_;
    if (out.open_talk) {
      talk_wanted_ = true;
      talk_box_ = box ? out.ui.chat.conv : 0;
    }
    talk_stands_ =
        talk_box_ != 0 ? box && out.ui.chat.conv == talk_box_ : out.ui.person && out.ui.person->body == kKeeper;
    if (out.buy) {
      if (!order_ || out.buy->ware != order_->ware || out.buy->selling != order_->selling) {
        fault("an order nobody pressed for");
      }
      good_ = out.buy;
      say("asked");
    }
    // goods_off (win/conversation.cpp): one that isn't begun yet never is.
    if (out.buy_off) {
      ++counts_["taken back"];
      say("taken back");
      good_.reset();
      off_ = deal_.busy();
    }
    for (const WayNote& n : out.way) {
      ++counts_["way " + std::string(to_string(n.what))];
      using What = WayNote::What;
      if (n.what == What::Asked || n.what == What::Opened || n.what == What::Chosen) continue;
      say("way " + std::string(to_string(n.what)));
      if (order_) order_->nothing = true;
    }
    for (const BuyNote& n : out.bought) {
      if (n.what == BuyNote::What::Asked) continue;
      if (n.what != BuyNote::What::Over) {
        say("not begun");
        if (order_) order_->nothing = true;
        continue;
      }
      ++counts_[std::string(to_string(*n.end))];
      say("over " + std::string(to_string(*n.end)));
      if (order_) order_->told = n.end;
    }
  }
  void event(proto::UiEvent e) { feed(CoreInput{std::move(e)}); }

  void answer_tick() {
    const auto wanted = std::exchange(answer_, std::nullopt);
    const auto& seen = window_.look(seen_.ui, seen_.at);
    answer_hand_.look(seen_.at);
    if (wanted) lines_.want(*wanted, seen && seen->id == wanted->id ? seen->lines : 0, now_);
    const auto ask = [&](Tap t) {
      if (t == Tap::Choose) {
        const Tapped free = answer_hand_.now(all(), true, now_, [&] { return hold_back(); });
        if (free != Tapped::Taken) return LineTaps::Asked{free, 0};
      }
      return under(tap(t == Tap::Up ? Key::Up : t == Tap::Down ? Key::Down : Key::Ok, false));
    };
    if (const auto end = lines_.step(seen, {keys_, false}, answer_stands_, now_, ask)) {
      ++counts_["line " + std::string(to_string(end->how))];
      say("line " + std::string(to_string(end->how)));
      if (const auto how = told(end->how)) feed(CoreInput{CoreInput::Chosen{end->id, *how}});
    }
  }

  void open_tick() {
    if (std::exchange(talk_wanted_, false)) {
      talk_.want(kKeeper, now_);
      talk_ticket_ = 0;
      talk_next_ = Tapped::Nothing;
    }
    if (!talk_.busy()) return;
    TalkOpen::In in{now_, &seen_.ui, seen_.at, keys_, talk_stands_, std::exchange(talk_next_, Tapped::Nothing)};
    TalkOpen::Out step = talk_.step(in);
    if (step.tap) {
      Tapped how = answer_hand_.now(all(), false, now_, [&] { return hold_back(); });
      if (how == Tapped::Taken) {
        const LineTaps::Asked said = under(tap(Key::Talk, false));
        talk_ticket_ = said.ticket;
        how = said.now;
      }
      if (how == Tapped::Later) {
        talk_next_ = how;
      } else {
        in.tapped = how;
        step = talk_.step(in);
      }
    }
    if (!step.end) return;
    talk_ticket_ = 0;
    ++counts_["talk " + std::string(to_string(*step.end))];
    feed(CoreInput{CoreInput::TalkOpened{kKeeper, told(*step.end)}});
  }

  void goods_tick() {
    for (;;) {
      if (const auto good = std::exchange(good_, std::nullopt)) {
        const Cell& c = order_ ? order_->wanted : shop_.front();
        GoodsDeal::What what{{proto::ItemKind::Goods, c.number}};
        if (good->selling) what.tab = static_cast<proto::WareTab>(order_ ? order_->kind : 0);
        deal_.want(*good, what, now_);
      }
      if (!deal_.busy()) return;
      GoodsDeal::Look look{&seen_.ui, seen_.side, seen_.runes, seen_.at, true, answer_.has_value() || lines_.busy()};
      goods_hand_.look(seen_.at);
      if (list_at_ == 0 && deal_.wants_list()) list_at_ = now_ + 250;
      if (list_at_ != 0 && now_ >= list_at_) {
        std::vector<Carried> all;
        for (const Cell& c : mine()) {
          all.push_back({.ware = {proto::ItemKind::Goods, c.number}, .one = c.one, .many = c.many, .worn = false});
        }
        list_at_ = 0;
        deal_.list(std::move(all), now_ - 120);
      }
      const auto end = deal_.step(look, {true, false}, !off_, now_, [&](PageTap t) {
        if (off_) fault("a key for what was taken back");
        if (t == PageTap::Choose || t == PageTap::Back) {
          const Tapped free = goods_hand_.now(false, t == PageTap::Choose, now_, [&] { return hold_back(); });
          if (free != Tapped::Taken) return LineTaps::Asked{free, 0};
        }
        constexpr Key kKeys[] = {Key::None,  Key::Up, Key::Down, Key::Left, Key::Right,
                                 Key::Ok,    Key::Back, Key::Next, Key::Previous};  // in PageTap's order
        return tap(kKeys[static_cast<std::size_t>(t)], true);
      });
      if (!end) return;
      off_ = false;
      say("shell " + std::string(to_string(end->how)));
      ++counts_["shell " + std::string(to_string(end->how))];
      feed(CoreInput{CoreInput::BuyOver{end->good, told(end->how)}});
    }
  }

  // ---- GraceUI: one tap at a time, which the game reads some time later ----

  [[nodiscard]] bool all() const { return keys_ && ways_.mouse; }
  LineTaps::Asked under(LineTaps::Asked a) const {
    if (all() && a.now == Tapped::Player) a.now = Tapped::Later;
    return a;
  }
  Tapped hold_back() {
    held_to_ = now_ + 150;
    return Tapped::Taken;
  }
  LineTaps::Asked tap(Key k, bool on_goods) {
    if (key_ != Key::None) return {Tapped::Later, 0};
    if (on_goods && (!order_ || now_ > order_->at + kGoodsPressMs)) return {Tapped::Player, 0};
    key_ = k;
    key_on_goods_ = on_goods;
    key_read_ = false;
    reads_at_ = now_ + 10 + 10 * pick(5);
    ends_at_ = reads_at_ + 10 * pick(5);
    how_ = one_in(ways_.slips) ? Tapped::Unread : Tapped::Given;
    if (order_ && how_ == Tapped::Unread) order_->slipped = true;
    return {Tapped::Taken, ++ticket_};
  }
  void taps() {
    if (key_ == Key::None) return;
    if (!key_read_ && now_ >= reads_at_) {
      key_read_ = true;
      if (how_ == Tapped::Given) press(key_, true);
    }
    if (now_ < ends_at_) return;
    key_ = Key::None;
    const LineTaps::Over over{ticket_, how_};
    if (key_on_goods_) deal_.over(over);
    else if (ticket_ == talk_ticket_) talk_next_ = how_;
    else lines_.over(over);
  }

  // ---- The game ----

  void press(Key k, bool ours) {
    switch (up_) {
      case Up::None:
        if (k != Key::Talk || now_ < offer_at_) return;
        up_ = Up::Line;
        line_to_ = now_ + 200 + pick(static_cast<std::uint32_t>(ways_.greeting_ms));
        return;
      case Up::Line: return;
      case Up::List:
        if (k == Key::Up) lit_ = lit_ > 0 ? lit_ - 1 : 2;
        if (k == Key::Down) lit_ = lit_ < 2 ? lit_ + 1 : 0;
        if (k == Key::Back) return leave();
        if (k != Key::Ok) return;
        choice_ = kEntries[lit_];
        if (kEntries[lit_] == kLeave) return leave();
        entry_ = static_cast<std::uint32_t>(kEntries[lit_]);
        ++window_number_;
        say("page");
        up_ = Up::Page;
        page_at_ = now_ + 100 + pick(200);
        cell_ = 0;
        kind_ = one_in(3) ? pick(kKinds) : 0;
        return;
      case Up::Page: {
        if (now_ < page_at_) return;
        const std::vector<Cell>& all = here();
        const auto n = static_cast<std::uint32_t>(all.size());
        if (k == Key::Left && cell_ > 0) --cell_;
        if (k == Key::Right && cell_ + 1 < n) ++cell_;
        if (k == Key::Up && cell_ >= 5) cell_ -= 5;
        if (k == Key::Down && cell_ + 5 < n) cell_ += 5;
        if (k == Key::Back) return list();
        if (k == Key::Ok && cell_ < n && all[cell_].number != 0) say("box"), up_ = Up::Box;
        if (entry_ == kSell && (k == Key::Next || k == Key::Previous)) {
          kind_ = (kind_ + (k == Key::Next ? 1 : kKinds - 1)) % kKinds;
          cell_ = 0;
        }
        return;
      }
      case Up::Box:
        if (k == Key::Back) up_ = Up::Page;
        if (k == Key::Ok) pay(ours);
        return;
    }
  }
  void pay(bool ours) {
    up_ = Up::Page;
    const bool sells = entry_ == kSell;
    Cell& c = here()[cell_];
    if (!sells && c.price > runes_) return;
    if (ours) {
      if (!order_) return fault("an OK of ours with no order");
      if (order_->told) fault("an OK of ours once the player was told how it ended");
      if (order_->selling != sells || order_->wanted.number != c.number) fault("another thing than the wanted one");
      if (++order_->ours > 1) fault("more than one piece");
      say("paid");
    } else if (order_) {
      order_->hand = true;
    }
    if (sells) {
      runes_ += c.price;
      if (--c.many == 0) c = {};
    } else {
      runes_ -= c.price;
    }
  }
  // What stands on the page that is open, and all that the player has.
  [[nodiscard]] std::vector<Cell>& here() { return entry_ == kSell ? sacks_[kind_] : shop_; }
  [[nodiscard]] std::vector<Cell> mine() const {
    std::vector<Cell> out;
    for (const std::vector<Cell>& kind : sacks_) {
      std::ranges::copy_if(kind, std::back_inserter(out), [](const Cell& c) { return c.number != 0; });
    }
    return out;
  }
  void list() {
    say("list");
    up_ = Up::List;
    ++window_number_;
    choice_ = Ui::kNoEntry;
    lit_ = 0;
    list_ms_ = now_;
    asks_at_ = now_ + 100 + 50 * pick(5);
  }
  void leave() {
    if (up_ == Up::None) return;
    say("left");
    up_ = Up::None;
    offer_at_ = now_ + 700;
  }

  // The player's own hand, where nothing of ours holds the keys. It ends a tap of ours.
  void hand() {
    if (!one_in(ways_.meddles)) return;
    const std::uint32_t what = pick(11);
    if (chat_ && what == 10) {
      say("escape");
      if (order_) order_->hand = true;
      return event(proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, {}, {}}});
    }
    if (what == 9) {  // something dies of its wounds
      runes_ += 37;  // no price, nor two of them together
      if (order_) order_->hand = true;
      say("gain");
      return;
    }
    if (keys_ || now_ < held_to_) return;
    if (key_ != Key::None && !key_read_) how_ = Tapped::Player;
    if (order_) order_->hand = true;
    constexpr Key kKeys[] = {Key::Left, Key::Right, Key::Up,   Key::Down, Key::Ok,
                             Key::Ok,   Key::Back,  Key::Talk, Key::Next};
    say("hand " + std::to_string(what));
    press(kKeys[what < 9 ? what : 0], false);
  }

  // What the player was told, against what came of it. Of what the core took back they are told nothing.
  void settle() {
    if (order_ && order_->off && order_->told) fault("told of what was taken back");
    if (!order_ || !order_->told) return;
    const bool one = order_->ours == 1, theirs = order_->hand;
    switch (*order_->told) {
      case BuyEnd::Bought:
        if (!one && !theirs) fault("told that it was done, and it wasn't");
        return;
      case BuyEnd::Shown:
      case BuyEnd::Slow:
      case BuyEnd::Gone:
      case BuyEnd::Unsure:
      case BuyEnd::Differs:
      case BuyEnd::Refused:
      case BuyEnd::Nothing:
        if (order_->ours != 0) fault("told that nothing came of it, and it did");
        break;
      case BuyEnd::Wrong:
      case BuyEnd::Player:
      case BuyEnd::Asks:
      case BuyEnd::Untold: break;
    }
    // The first of a start only shows, a long greeting is nobody's fault, and nothing is done after something went
    // wrong. All else has a cause.
    const BuyEnd told = *order_->told;
    const bool well = told == BuyEnd::Shown || (told == BuyEnd::Differs && wrong_) ||
                      (told == BuyEnd::Slow && ways_.greeting_ms > 12'000);
    if (!well && !theirs && !order_->slipped) fault("nothing stood in the way, and it wasn't done");
  }

  void wares() {
    std::vector<WareNow> shop, own;
    for (const Cell& c : shop_) shop.push_back({c.number, c.price});
    for (const Cell& c : mine()) own.push_back({c.one, c.many > 1 ? c.price : 0});  // the last is for the player's hand
    feed(CoreInput{CoreInput::WaresNow{std::move(shop)}});
    feed(CoreInput{CoreInput::WaresNow{std::move(own), true}});
  }

  void wait(std::uint64_t ms) {
    for (const std::uint64_t until = now_ + ms; now_ < until;) wake();
  }
  void wake() {
    now_ += kWakeMs;
    if (order_ && !order_->told && !broken_ && one_in(ways_.breaks)) {
      broken_ = order_->off = true;
      feed(CoreInput{CoreInput::Break{Part::Remarks}});
    }
    hand();
    taps();
    if (up_ == Up::Line && now_ >= line_to_) list();
    if (now_ >= looked_ + ways_.look_ms) look();
    if (rows_at_ != 0 && now_ >= rows_at_) {
      rows_at_ = 0;
      if (reads_) {
        TalkRows r;
        r.body = kKeeper;
        r.rows = {{kBuy, "Purchase", TalkRow::Leads::Shop}, {kSell, "Sell", TalkRow::Leads::Sell}};
        rows_told_ = true;
        feed(CoreInput{CoreInput::Rows{std::move(r)}});
      }
    }
    // The reader goes by the same looks: it knows the list a little after one shows it, and then that it has gone.
    if (up_ == Up::List && asked_ != window_number_ && now_ >= asks_at_ && seen_.at >= list_ms_) {
      asked_ = window_number_;
      GameQuestion q;
      q.body = kKeeper;
      q.id = window_number_;
      q.list = q.whole = true;
      q.answers = {{kBuy, "Purchase", TalkRow::Leads::Shop, true},
                   {kSell, "Sell", TalkRow::Leads::Sell, true},
                   {kLeave, "Leave", TalkRow::Leads::Leave, true}};
      feed(CoreInput{CoreInput::Question{std::move(q)}});
    }
    if (up_ != Up::List && asked_ != 0 && seen_.at > list_gone_) {
      asked_ = 0;
      feed(CoreInput{CoreInput::Question{}});
    }
    answer_tick();
    open_tick();
    goods_tick();
  }

  void look() {
    looked_ = now_;
    if (up_ == Up::List) list_gone_ = now_;
    proto::WorldSnapshot s = test::world(static_cast<Mono>(now_));
    s.player->handle = proto::ChrHandle{1};
    s.player->hp = proto::Meter{400, 400};
    s.player->runes_held = runes_;
    Ui& ui = s.ui;
    const bool page = up_ == Up::Box || (up_ == Up::Page && now_ >= page_at_);
    ui.hud = up_ == Up::List || page ? proto::HudState::HideAll : proto::HudState::Default;
    ui.subtitles_on = true;
    ui.talk_window = up_ == Up::List || page;
    ui.talk_window_number = window_number_;
    ui.talk_entry = entry_;
    ui.talk_choice = choice_;
    proto::Chr c;
    c.handle = kKeeper;
    c.param = 32000010;
    c.dist_m = 2.0f;
    c.bearing_deg = 3.0f;
    c.hp = proto::Meter{100, 100};
    (void)s.chars.try_push_back(c);
    if (up_ == Up::None && now_ >= offer_at_) {
      ui.offer_at_hand = kKeeper;
      ui.offer_shown = ui.offer_talk = true;
      ui.offer_kind = 1;
    }
    if (up_ == Up::Line) {
      ui.talk_speaker = kKeeper;
      ui.talk_line = 41;
      ui.subtitle = true;
    }
    if (up_ == Up::List) {
      ui.talk_list = Ui::Lines{3, static_cast<std::uint8_t>(lit_)};
      ui.talk_kind = Ui::Window::List;
    }
    seen_.side = GoodsDeal::Side::Unknown;
    if (page) {
      const bool sells = entry_ == kSell;
      const std::vector<Cell>& all = here();
      Ui::Page p;
      p.cells = static_cast<std::uint16_t>(all.size());
      p.across = 5;
      p.lit = static_cast<std::uint16_t>(cell_);
      p.tab = static_cast<std::uint8_t>(sells ? kind_ : 0);
      p.box = up_ == Up::Box;
      if (p.box) p.pieces = 1;
      if (!p.box && !all.empty()) {
        p.told = true;
        p.kind = proto::ItemKind::Goods;
        p.number = all[cell_].number;
        p.one = sells ? all[cell_].one : 0;
        p.many = all[cell_].number == 0 ? 0 : 1;
      }
      for (const Cell& x : all) {
        const std::uint32_t is = x.number == 0 ? 0 : proto::page_thing(proto::ItemKind::Goods, x.number);
        (void)ui.page_things.try_push_back({is, sells ? x.one : 0});
      }
      ui.shop_page = p;
      seen_.side = sells ? GoodsDeal::Side::Sell : GoodsDeal::Side::Buy;
    }
    seen_.ui = ui;
    seen_.runes = runes_;
    seen_.at = now_;
    feed(in(s));
  }

  struct Seen {
    Ui ui;
    GoodsDeal::Side side = GoodsDeal::Side::Unknown;
    std::uint32_t runes = 0;
    std::uint64_t at = 0;
  };

  std::mt19937 rng_;
  Ways ways_;
  std::uint64_t now_ = 10'000;
  Core core_;

  // The game.
  Up up_ = Up::None;
  std::vector<Cell> shop_;
  std::array<std::vector<Cell>, kKinds> sacks_;  // the player's own, by the page's kinds
  std::uint32_t kind_ = 0;                       // the one that is open
  std::uint32_t runes_ = 5'000, lit_ = 0, cell_ = 0, window_number_ = 10, entry_ = 0;
  std::int64_t choice_ = 0;
  std::uint64_t line_to_ = 0, page_at_ = 0, offer_at_ = 0, list_ms_ = 0;

  // The looks and the reader.
  Seen seen_;
  std::uint64_t looked_ = 0, rows_at_ = 0, asks_at_ = 0, list_gone_ = 0, list_at_ = 0;
  std::uint32_t asked_ = 0;
  bool reads_ = false, rows_told_ = false;

  // The shell.
  WindowLook window_;
  LineTaps lines_;
  HeldBack answer_hand_, goods_hand_;
  TalkOpen talk_;
  GoodsDeal deal_;
  std::optional<ChosenAnswer> answer_;
  std::optional<BuyGood> good_;
  bool off_ = false;  // what the shell has in hand was taken back
  bool talk_wanted_ = false, answer_stands_ = false, talk_stands_ = false, chat_ = false, keys_ = false;
  proto::ConvId answer_box_ = 0, talk_box_ = 0;
  std::uint64_t talk_ticket_ = 0;
  Tapped talk_next_ = Tapped::Nothing;

  // GraceUI.
  Key key_ = Key::None;
  bool key_on_goods_ = false, key_read_ = false;
  std::uint64_t reads_at_ = 0, ends_at_ = 0, ticket_ = 40, held_to_ = 0;
  Tapped how_ = Tapped::Given;

  std::optional<std::int64_t> open_;
  bool shut_shop_ = false, shut_sale_ = false, wrong_ = false;  // `wrong_`: neither is done any more
  bool broken_ = false;
  std::optional<Order> order_;
  std::vector<std::string> faults_;
  std::string trail_;
  std::map<std::string, int> counts_;
};

std::string words(const std::map<std::string, int>& counts) {
  std::string out;
  for (const auto& [k, n] : counts) out += k + " " + std::to_string(n) + ", ";
  return out;
}

}  // namespace

TEST_CASE("a deal, whole: where nobody meddles each press but the first of a start brings the piece") {
  for (const bool selling : {false, true}) {
    for (std::uint32_t seed = 1; seed <= 3; ++seed) {
      CAPTURE(selling);
      CAPTURE(seed);
      Ways ways;
      ways.look_ms = 50 + 40 * seed;
      Street s(seed, ways);
      const bool stays = seed == 2;
      for (int i = 0; i < 4; ++i) s.deal(selling, stays);
      CAPTURE(s.trail());
      CHECK(s.faults().empty());
      CHECK(s.counts()["talk opened"] == (stays ? 1 : s.counts()["pressed"]));
      CHECK(s.counts()["shown"] == 1);
      CHECK(s.counts()["bought"] == s.counts()["pressed"] - 1);
      CHECK(s.open() == (selling ? kSell : kBuy));
    }
  }
}

TEST_CASE("a deal, whole: whatever the greeting, the taps and the player's own hand do, what is told is what came") {
  std::map<std::string, int> all;
  int bad = 0;
  for (std::uint32_t seed = 1; seed <= kWalks && bad < 3; ++seed) {
    std::mt19937 of(seed * 7919);
    const auto one = [&of](std::uint32_t n) { return static_cast<std::uint32_t>(of() % n); };
    Ways ways;
    ways.greeting_ms = one(3) == 0 ? 24'000 : 3'000;
    ways.look_ms = 50 + 10 * one(12);
    ways.meddles = one(3) == 0 ? 0 : 20 + one(400);
    ways.slips = one(2) == 0 ? 0 : 20;
    ways.breaks = one(2) == 0 ? 0 : 400;
    ways.mouse = one(3) != 0;
    Street s(seed, ways);
    bool sells = one(2) == 0;
    for (int i = 0; i < 6; ++i) {
      const bool next = one(3) == 0 ? !sells : sells;
      s.deal(sells, next == sells && one(2) == 0);
      sells = next;
    }
    for (const auto& [k, n] : s.counts()) all[k] += n;
    if (s.faults().empty()) continue;
    ++bad;
    CAPTURE(seed);
    CAPTURE(s.trail());
    CHECK_MESSAGE(false, s.faults().front());
  }
  // And the walks say less than they seem to where one of these wasn't met.
  CAPTURE(words(all));
  for (const char* const end :
       {"shell bought", "shell sold", "gone", "slow", "unsure", "taken back", "in the same talk"}) {
    CAPTURE(end);
    CHECK(all[end] != 0);
  }
}
