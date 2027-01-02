// A player who buys and sells from EldenNet's own screen at random (purchase.hpp, way_in.hpp), through the whole core:
// presses "Buy" on this and that, asks for the other goods, opens the talk by the game's own key, walks out of reach,
// leaves lists and pages; while the game's list takes its time and the shell answers soon, late, never, or for another.
// Whatever comes: the shell is only asked for what was pressed, once for each press, for the price that stood there, on
// the page that the chosen entry opens, and for one thing at a time; and after an end that shuts one of the two, never
// for that again. The goods that were open are open again once the game's own talk is over, until they are put away; and
// left alone, it all comes to an end, and the next press goes as ever. A failing walk is named by its number, and is the
// same each time. All data is invented.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "../snapshots.hpp"
#include "../test_files.hpp"
#include "en/core/core.hpp"
#include "en/core/talk_rows.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr proto::ChrHandle kKeeper{0x500};
constexpr std::int64_t kBuy = 4, kSell = 6, kStrengthen = 7, kLeave = 9;  // the entries of their list

class Market {
 public:
  explicit Market(std::uint32_t seed) : rng_(seed) {
    REQUIRE(core_.load_content(content_with_overrides(), Realm::Eval).empty());
    Behaviour b;
    b.features.game_answers = b.features.buy_here = true;
    core_.set_behaviour(b);
    feed(in(data_ready()));
    feed(CoreInput{proto::NetHealth{true}});
    feed(in(playthrough_ready()));
    wait(6'000);
    wares();
  }

  void go() {
    for (int i = 0; i < 60; ++i) {
      act();
      wait(100 * (1 + pick(pick(4) == 0 ? 60 : 12)));
    }
    // Left alone it all comes to an end, and the next press goes as ever, unless something went wrong.
    offer_ = calm_ = true;
    runes_ = 5'000;
    leave();
    wait(60'000);
    if (owed_) fault("an order without an end");
    leave();
    wait(5'000);
    const int before = counts_["asked"];
    asked_entry_ = kBuy;
    event(proto::UiEvent{proto::UiEvent::Ask{kKeeper, "Buy lamps"}});
    wait(1'000);
    press_this(101);
    wait(15'000);
    if (counts_["asked"] != before + (shut_[0] ? 0 : 1)) fault("the last press came to nothing, or to too much");
  }

  [[nodiscard]] const std::vector<std::string>& faults() const { return faults_; }
  [[nodiscard]] const std::string& trail() const { return trail_; }
  [[nodiscard]] const std::map<std::string, int>& counts() const { return counts_; }

 private:
  struct Press {
    std::uint32_t ware = 0;
    std::uint32_t price = 0;
    bool selling = false;
    Mono at = 0;
  };

  std::uint32_t pick(std::uint32_t n) { return static_cast<std::uint32_t>(rng_() % n); }
  void fault(const std::string& what) { faults_.push_back(what + " at " + std::to_string(t_)); }
  void say(const std::string& what) { trail_ += std::to_string(t_) + " " + what + "; "; }

  void feed(CoreInput input) {
    const Outputs out = core_.step(std::move(input), t_);
    if (out.ui.person) open_ = out.ui.person->open;
    else open_.reset();
    // What was open as a talk of the game's began is open again after it, until it is put away.
    if (open_) {
      if (stays_ && *stays_ != *open_ && asked_entry_ != *open_) fault("other goods than before the talk");
      stays_ = open_;
    } else if (out.ui.person && stays_) {
      fault("the goods went away by themselves");
      stays_.reset();
    }
    // The reader follows whose list the core asks for, and tells it once each time.
    const bool reads = out.rows_want == kKeeper;
    if (reads && !reads_) rows_at_ = t_ + 200;
    reads_ = reads;
    box_ = out.ui.chat.view == proto::BoxView::Open;
    if (out.open_talk) {
      say("our key");
      talk_at_ = t_ + 200 + 100 * pick(25);
      by_us_ = true;
    }
    if (out.choose) chosen(*out.choose);
    if (out.buy) asked(*out.buy);
    for (const WayNote& n : out.way) {
      ++counts_["way " + std::string(to_string(n.what))];
      if (n.what != WayNote::What::Asked && n.what != WayNote::What::Opened && n.what != WayNote::What::Chosen) {
        say("way " + std::string(to_string(n.what)));
        presses_.clear();  // nothing comes of them any more
      }
    }
    for (const BuyNote& n : out.bought) {
      if (n.what != BuyNote::What::Over) continue;
      ++counts_[std::string(to_string(*n.end))];
      if (!owed_ && *n.end != BuyEnd::Gone) fault("an end with no order");
      if (*n.end == BuyEnd::Wrong || *n.end == BuyEnd::Differs) shut_[n.selling ? 1 : 0] = true;
      say("over " + std::string(to_string(*n.end)));
      dealt_ = *n.end == BuyEnd::Bought || *n.end == BuyEnd::Shown;
      if (dealt_) ++counts_["dealt"];
      owed_.reset();
      presses_.clear();  // those made while it lasted are for nothing
    }
  }

  // An entry's line is chosen for the player: the page of it comes a little later.
  void chosen(const ChosenAnswer& c) {
    if (c.id != question_ || !window_) return fault("an answer to a list that isn't up");
    entry_ = c.index < 4 ? std::array{kBuy, kSell, kStrengthen, kLeave}[c.index] : 0;
    say("chosen " + std::to_string(entry_));
    chosen_id_ = c.id;
    chosen_at_ = t_ + 300 + 100 * pick(50);
    chosen_now_ = t_;
  }

  void asked(const BuyGood& g) {
    say("asked for " + std::to_string(g.ware));
    ++counts_["asked"];
    if (owed_) fault("a second order before the first has ended");
    if (shut_[g.selling ? 1 : 0]) fault("an order after one that went wrong");
    if (chosen_now_ != t_ || entry_ != (g.selling ? kSell : kBuy)) fault("an order on another page");
    const auto it = std::ranges::find_if(
        presses_, [&](const Press& p) {  // not one that was made long ago, or refused then
          return p.ware == g.ware && p.selling == g.selling && p.price == g.price && t_ - p.at <= Purchase::kMostMs;
        });
    if (it == presses_.end()) fault("an order that nobody has just pressed for at that price");
    presses_.clear();
    owed_ = g;
    if (calm_ || pick(8) != 0) answer_at_ = t_ + 500 + 100 * pick(pick(3) == 0 ? 220 : 60);
  }

  void act() {
    if (page_ && !owed_ && pick(2) == 0) return leave();
    switch (pick(14)) {
      case 0:
      case 1:
      case 2:
      case 3: return press();
      case 4:
      case 5: return entry(pick(5) == 0 ? kStrengthen : pick(2) == 0 ? kBuy : kSell);
      case 6: offer_ = pick(4) != 0; return say(offer_ ? "offer" : "no offer");
      case 7:
        if (!native()) {
          say("their own key");
          talk_at_ = t_ + 100;
          by_us_ = false;
        }
        return;
      case 8: return leave();
      case 9: runes_ = 200 + 100 * pick(20); return say("runes " + std::to_string(runes_));
      case 10:
        if (pick(2) == 0) return wares();
        say("put away");
        stays_.reset();
        return event(proto::UiEvent{proto::UiEvent::PutAway{}});
      case 11:
        say("box");
        return event(proto::UiEvent{proto::UiEvent::OpenChat{}});
      case 12:
        if (owed_) {  // one that isn't the order's
          say("a stray end");
          BuyGood other = *owed_;  // another thing's, or an earlier order's of the same one
          if (pick(2) == 0)
            other.ware += 50;
          else
            --other.order;
          over(other, BuyEnd::Wrong);
          if (!owed_) fault("another's end was taken for the order's");
        }
        return;
      default: return say("nothing");
    }
  }

  void press() {
    if (!open_) return entry(pick(2) == 0 ? kBuy : kSell);
    static constexpr std::uint32_t kAll[] = {101, 102, 103, 104, 7, 8, 9};
    const bool selling = open_ == kSell;
    const std::uint32_t ware = pick(4) == 0 ? kAll[pick(7)] : selling ? 7 + pick(2) : 101 + pick(2);
    press_this(ware);
  }
  void press_this(std::uint32_t ware) {
    const bool selling = open_ == kSell;
    const auto& from = selling ? own_ : shop_;
    const auto it = std::ranges::find(from, ware, &WareNow::ware);
    say("press " + std::to_string(ware) + (selling ? " to sell" : ""));
    presses_.push_back(Press{ware, it == from.end() ? 0 : it->price, selling, t_});
    event(proto::UiEvent{proto::UiEvent::Buy{ware}});
  }
  void entry(std::int64_t which) {
    const char* const words = which == kBuy ? "Buy lamps" : which == kSell ? "Sell" : "Strengthen armaments";
    say(words);
    const bool ask = pick(2) == 0;
    if (!ask && !box_) {
      event(proto::UiEvent{proto::UiEvent::OpenChat{}});
      wait(300);
    }
    asked_entry_ = which;
    if (ask) event(proto::UiEvent{proto::UiEvent::Ask{kKeeper, words}});
    else event(proto::UiEvent{proto::UiEvent::Submit{words, {}, {}}});
  }
  void leave() {
    if (!native()) return;
    say("left");
    line_ = window_ = page_ = dealt_ = false;
    talk_at_ = list_at_ = chosen_at_ = 0;
    feed(CoreInput{CoreInput::Question{}});
  }

  void rows() {
    TalkRows r;
    r.body = kKeeper;
    r.rows = {{kBuy, "Buy lamps", TalkRow::Leads::Shop},
              {kSell, "Sell", TalkRow::Leads::Sell},
              {kStrengthen, "Strengthen armaments", TalkRow::Leads::Other}};
    feed(CoreInput{CoreInput::Rows{std::move(r)}});
  }
  void wares() {
    shop_ = {{101, 300}, {102, 1'200}, {103, 0}};
    own_ = {{7, 40}, {8, 25}};
    if (pick(3) == 0) shop_[0].price = 200;
    if (pick(3) == 0) own_.pop_back();
    feed(CoreInput{CoreInput::WaresNow{shop_}});
    feed(CoreInput{CoreInput::WaresNow{own_, true}});
  }

  void event(proto::UiEvent e) { feed(CoreInput{std::move(e)}); }
  void over(const BuyGood& good, BuyEnd end) { feed(CoreInput{CoreInput::BuyOver{good, end}}); }
  [[nodiscard]] bool native() const { return line_ || window_ || page_; }

  // The game and the shell, each in its time.
  void world() {
    if (rows_at_ != 0 && t_ >= rows_at_) {
      rows_at_ = 0;
      if (reads_) rows();
    }
    if (talk_at_ != 0 && t_ >= talk_at_) {
      talk_at_ = 0;
      if (by_us_ && pick(8) == 0 && !calm_) {
        say("no talk");
        feed(CoreInput{CoreInput::TalkOpened{kKeeper, pick(2) == 0 ? TalkEnd::NotOffered : TalkEnd::OtherAct}});
      } else if (!native()) {
        line_ = true;
        list_at_ = t_ + 100 * (1 + pick(25));
        if (by_us_) feed(CoreInput{CoreInput::TalkOpened{kKeeper, TalkEnd::Opened}});
      }
    }
    if (line_ && t_ >= list_at_) {
      line_ = false;
      list();
    }
    if (chosen_at_ != 0 && t_ >= chosen_at_) {
      chosen_at_ = 0;
      const bool done = window_ && (pick(8) != 0 || calm_);
      feed(CoreInput{CoreInput::Chosen{chosen_id_, done ? ChoiceEnd::Done : ChoiceEnd::ByHand}});
      if (done) {
        window_ = false;
        page_ = entry_ != kLeave;
        feed(CoreInput{CoreInput::Question{}});
      }
    }
    if (owed_ && answer_at_ != 0 && t_ >= answer_at_) {
      static constexpr BuyEnd kEnds[] = {BuyEnd::Bought, BuyEnd::Bought, BuyEnd::Bought, BuyEnd::Shown, BuyEnd::Gone,
                                         BuyEnd::Unsure, BuyEnd::Player, BuyEnd::Nothing, BuyEnd::Untold, BuyEnd::Asks};
      const BuyEnd end = calm_ ? BuyEnd::Bought : pick(24) == 0 ? BuyEnd::Wrong : kEnds[pick(10)];
      answer_at_ = 0;
      const BuyGood g = *owed_;
      over(g, end);
      if (page_ && pick(2) == 0) {
        page_ = false;
        list();
      }
    }
  }
  void list() {
    window_ = true;
    GameQuestion q;
    q.body = kKeeper;
    q.id = ++question_;
    q.list = true;
    q.answers = {{kBuy, "Buy lamps", TalkRow::Leads::Shop, true},
                 {kSell, "Sell", TalkRow::Leads::Sell, true},
                 {kStrengthen, "Strengthen armaments", TalkRow::Leads::Other, true},
                 {kLeave, "Leave", TalkRow::Leads::Leave, true}};
    q.whole = true;
    feed(CoreInput{CoreInput::Question{std::move(q)}});
  }

  void wait(Mono ms) {
    for (const Mono until = t_ + ms; t_ < until;) {
      t_ += 100;
      world();
      proto::WorldSnapshot s = test::world(t_);
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      s.player->runes_held = runes_;
      s.ui.hud = window_ || page_ ? proto::HudState::HideAll : proto::HudState::Default;
      s.ui.subtitles_on = true;
      proto::Chr c;
      c.handle = kKeeper;
      c.param = 81100;
      c.dist_m = 2.0f;
      c.bearing_deg = 3.0f;
      c.hp = proto::Meter{100, 100};
      (void)s.chars.try_push_back(c);
      if (offer_ && !native()) {
        s.ui.offer_at_hand = kKeeper;
        s.ui.offer_shown = true;
        s.ui.offer_kind = 1;
      }
      if (line_) {
        s.ui.talk_speaker = kKeeper;
        s.ui.talk_line = 41;
      }
      s.ui.talk_window = window_ || page_;
      feed(in(s));
      // Beside the game's own list they stand again once something was bought or sold there, and over nothing else.
      if (open_ && native() && !(window_ && dealt_)) fault("the goods stand over their talk");
    }
  }

  std::mt19937 rng_;
  Core core_;
  Mono t_ = 0;
  std::vector<WareNow> shop_, own_;
  std::uint32_t runes_ = 1'000;

  bool calm_ = false, offer_ = true, line_ = false, window_ = false, page_ = false, by_us_ = false;
  Mono rows_at_ = 0, talk_at_ = 0, list_at_ = 0, chosen_at_ = 0, answer_at_ = 0, chosen_now_ = -1;
  std::uint32_t question_ = 10, chosen_id_ = 0;
  std::int64_t entry_ = 0, asked_entry_ = 0;

  std::optional<std::int64_t> open_;
  std::optional<std::int64_t> stays_;  // the goods that are to be there again
  bool box_ = false, reads_ = false;
  std::vector<Press> presses_;  // that may still come to an order
  std::optional<BuyGood> owed_;
  bool shut_[2] = {false, false};
  bool dealt_ = false;  // in the talk that runs, something was bought or sold for the player

  std::vector<std::string> faults_;
  std::string trail_;
  std::map<std::string, int> counts_;
};

}  // namespace

TEST_CASE("the market: whatever the player presses, the shell is asked for that alone, once, and on its own page") {
  std::map<std::string, int> all;
  int bad = 0;
  for (std::uint32_t seed = 1; seed <= 24 && bad < 3; ++seed) {
    Market m(seed);
    m.go();
    for (const auto& [k, n] : m.counts()) all[k] += n;
    if (m.faults().empty()) continue;
    ++bad;
    CAPTURE(seed);
    CAPTURE(m.trail());
    CHECK_MESSAGE(false, m.faults().front());
  }
  std::string told;
  for (const auto& [k, n] : all) told += k + " " + std::to_string(n) + ", ";
  MESSAGE(told);
  CHECK(all["asked"] > 20);
}
