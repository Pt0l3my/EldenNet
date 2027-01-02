#pragma once
// Whether the game's own page of goods says what EldenNet knows of them (rounds 75 and 76; proposal 0024 §6, §11):
// from the looks at a page while the player moves the light over it to one line of counts when it has gone. Each that
// was lit is held against the merchant's goods, or against the list of what the player carries: that is the proof, by
// play alone, that the page's lit thing can be believed before anything is chosen there for the player.
//
// - **A cell counts once**, however long the light stands on it, and again only where something else stands there.
// - **Ours** is a thing of the merchant's for sale now, by its kind and number, or one of the player's own, by its
//   handle too. Our list may come later than the page, or anew after a purchase: a cell that wasn't ours may become so.
// - **In order**: a merchant's good that is ours and stands at the place where our list has it. And where the page's whole
//   list is told (proto::Ui::page_things), whether it has just our things, in our order, its empty cells left out.
//
// Pure; T6's. It asks for nothing, and its line has counts alone: no number of a thing, and no name.
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "en/proto/snapshot.hpp"
#include "en/proto/wares_read.hpp"

namespace en::shell {

inline constexpr std::uint64_t kPageGoneMs = 700;  // without a page, before it has gone: a single look may miss it
inline constexpr std::size_t kPageCells = 600;     // different cells of one page; what comes after them isn't counted

class PageCheck {
 public:
  enum class Side : std::uint8_t { Unknown, Buy, Sell };
  // One of the player's own things as the page should show it, in which tab (proto::WareTab).
  struct Row {
    std::uint8_t tab = 0;
    proto::WareThing ware;
    std::uint32_t one = 0;
  };
  // What we have for that page: nothing yet, or all of it. Of a merchant's goods `one` is 0.
  struct Ours {
    bool known = false;
    std::span<const proto::OwnThing> things;
    // Where the player sells: what each tab of the page should show, in the order we give it. None: not known yet. All of a
    // merchant's goods stand on the one page, in the order of `things`.
    std::optional<std::span<const Row>> rows = {};
  };
  // For the log, when a page has gone. Of the cells that were lit: each is ours, empty, strange (something that we
  // don't have) or unheld (ours never came), and no two of these.
  struct Note {
    Side side = Side::Unknown;
    std::uint32_t looks = 0;     // at the page
    std::uint32_t untold = 0;    // of them, those that couldn't say what stands in the lit cell
    std::uint32_t cells = 0;     // the most that a page of it had
    std::uint32_t things = 0;    // as many as we have for it
    std::uint32_t counted = 0;   // pages (one for each tab shown) whose things were counted where we know how many we have
    std::uint32_t count_ours = 0;  // and of them those that had as many as we have
    std::uint32_t orders = 0;    // pages whose whole list was told where we know what should stand on them
    std::uint32_t orders_ours = 0;  // and of them those that had just that, in our order
    std::uint32_t lit = 0;       // different cells that were lit, and told
    std::uint32_t ours = 0, in_order = 0, empty = 0, strange = 0, unheld = 0;
    std::uint32_t tabs = 0;      // kinds of things that were shown
    std::uint32_t boxes = 0;     // how often a box came up over it
    std::uint64_t ms = 0;

    friend bool operator==(const Note&, const Note&) = default;
  };

  // Each wake with the newest snapshot's part, and with nothing out of the world.
  void look(const proto::Ui* ui, Side side, const Ours& ours, std::uint64_t now_ms);
  [[nodiscard]] std::optional<Note> note() { return std::exchange(note_, std::nullopt); }
  [[nodiscard]] bool up() const noexcept { return up_; }

 private:
  struct Cell {
    std::uint8_t tab = 0;
    std::uint16_t at = 0;
    proto::WareThing ware;
    std::uint32_t one = 0;
    bool empty = false, held = false, ours = false, in_order = false;

    [[nodiscard]] bool same(const Cell& c) const noexcept {
      return tab == c.tab && at == c.at && ware == c.ware && one == c.one && empty == c.empty;
    }
  };
  void judge(Cell& cell, const Ours& ours) const;
  void count(const proto::Ui& ui, const Ours& ours);
  void over();

  bool up_ = false, box_ = false;
  std::uint32_t window_ = 0;
  std::uint64_t begun_ms_ = 0, last_ms_ = 0;
  Note now_;
  std::uint32_t tabs_ = 0, counted_ = 0, count_ours_ = 0, orders_ = 0, orders_ours_ = 0;  // a bit for each tab
  std::vector<Cell> cells_;
  std::optional<Note> note_;
};

}  // namespace en::shell
