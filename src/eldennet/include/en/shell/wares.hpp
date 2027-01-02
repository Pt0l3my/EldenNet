#pragma once
// A merchant's goods, to look at (O285; proposal 0024 §6): from the two numbers a shop is opened with to the body of
// GraceUI's grid (its proposal 0024: a list with "layout": "grid") and the sheet of pictures behind it.
//
// - **A shop is wanted, then shown.** From open() on its goods are read, over the ring to the game's thread
//   (en/proto/wares_read.hpp), so that they are at hand when the player asks for them. Their words and their pictures
//   are read only while it is shown, the open tab's first.
// - **Read once in a start of the game** (the owner, 2027-01-02): a thing's words and its picture stay in memory when
//   the shop closes, within a bound, so that they stand there at once the next time, in whatever shop it is.
// - **What the game's own page has now.** A good stands there only while all that the game asks for it is known and holds.
//   One that is sold out keeps its place, with a 0, as it does there (seen in play, 2027-01-01), and can't be bought. As
//   long as the shop is shown it is looked at again every kWaresLookMs.
// - **By kinds**: "All goods" and a tab for each kind that the merchant has something of, fewer kinds than the
//   game's own windows have (the owner, 2027-01-01); the goods kind after kind as the inventory's own tabs follow each
//   other, whatever tab of ours they are under, and within one by the game's own number where a count in play says that
//   it can be sorted by (wares_order.hpp), else in the table's own order.
// - **A picture is asked of the devkit's reader** (a process of its own), once for each number and kWaresAtOnce ahead.
//   Its cell stays its own while the shop is open; the sheet is given when something new is on it, the first at once
//   and each later one after a longer while than the one before, and a row names its cell from then on: until then the
//   grid shows the good's name.
// - **It only shows.** Nothing here buys, and nothing is asked of the game but to be read.
//
// Pure; T6's. Names, words and pictures are the game's: in memory alone, and never in a log, which has counts.
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "en/proto/wares_read.hpp"

namespace en::shell {

inline constexpr std::uint64_t kWaresLookMs = 3'000;
inline constexpr std::uint64_t kWaresLateMs = 15'000;   // for an answer of the game's thread: given up, and asked again
inline constexpr std::uint64_t kWaresBodyMs = 250;      // from one body to the next, but for the first and a tab's
inline constexpr std::uint64_t kWaresWordsMs = 1'000;   // likewise where nothing is new in it but the goods' words
// From the first sheet of a tab to its next, and twice as long from each to the one after, up to the last; or as soon
// as no picture is under way.
inline constexpr std::uint64_t kWaresSheetMs = 500, kWaresSheetMostMs = 4'000;
inline constexpr std::uint32_t kWaresCell = 128;        // a cell's side in pixels
inline constexpr std::size_t kWaresNote = 400;          // characters of a good's words, likewise
inline constexpr std::size_t kWaresBytes = 65'536;      // of a body
// Goods that are shown again within this open on the same kind as before: something was bought or sold, and the player
// goes on with more of it.
inline constexpr std::uint64_t kWaresBackMs = 120'000;
inline constexpr std::size_t kWaresRows = 200;          // and its rows
inline constexpr std::size_t kWaresTabs = 24;           // and its tabs
inline constexpr std::uint32_t kWaresAcross = 16;       // cells of a sheet side by side, at most: 2,048 pixels
inline constexpr std::size_t kWaresCells = std::size_t{kWaresAcross} * kWaresAcross;
inline constexpr std::size_t kWaresAtOnce = 12;         // pictures asked for and not yet answered
inline constexpr std::size_t kWaresSeen = 20;           // goods at a tab's top, LIKELY seen before any other
// What stays in memory until the game ends: bytes of pictures, of which those longest not wanted go first, and things
// whose words are known, which all go when there would be more, but for those on the screen.
inline constexpr std::size_t kWaresKept = std::size_t{32} << 20;
inline constexpr std::size_t kWaresWords = 2'048;

// The reader's answer to a picture's question (dk::messages::SmallDrawn's).
struct WarePicture {
  std::uint32_t width = 0, height = 0;  // kWaresCell at most, each
  std::string rgba;                     // width times height of them; empty: there is nothing on it
};

// Equal cells of kWaresCell, numbered from 0 at the top left, row by row.
struct WareSheet {
  std::uint32_t width = 0, height = 0;
  std::vector<std::uint8_t> rgba;
};

// The words cut at a sentence's end, or else at a word's, so that no more than `most` characters are left.
[[nodiscard]] std::string cut_words(std::string_view words, std::size_t most);
// How many of `amount` are sold, by the flags from the one that counts. LIKELY a number in as many of them as `amount`
// needs, the first its lowest bit: not proved before a shop with something bought is held against the game's window.
[[nodiscard]] std::uint32_t ware_sold(std::uint8_t flags, std::uint32_t amount) noexcept;

class Wares {
 public:
  struct Good {
    std::uint32_t row = 0;  // of the shops' table; its id in the grid is "g" and this
    std::optional<proto::ItemKind> thing;
    std::optional<proto::WareTab> tab;
    std::uint32_t number = 0;
    std::string name;
    std::int32_t price = 0;
    bool runes = true;                 // else it is paid with something that EldenNet has no name for yet
    std::optional<std::uint32_t> left;  // none: it never runs out
    std::uint32_t set = 1;             // how many come at once
    std::optional<std::uint32_t> icon;
    std::optional<std::uint32_t> order;  // the game's number that LIKELY puts it among others of its kind, the lower first
    // Of the player's own goods (own_goods.hpp), whose `row` is the handle that their list has for the thing, `number` its
    // own, and whose price is what it sells for.
    std::uint32_t at = 0;              // its place in the list that they were read from
    std::uint32_t many = 0;            // how many the player has; 0: a merchant's good
    std::uint32_t level = 0;           // how often it was made stronger
    std::optional<bool> worn = false;  // none: it may be
    bool twin = false;                 // another of the player's things has the same number

    // It stands there still, as on the game's own page, and can't be bought any more.
    [[nodiscard]] bool sold_out() const noexcept { return left == 0u; }
    friend bool operator==(const Good&, const Good&) = default;
  };

  struct PictureAsk {
    std::uint32_t ref = 0;
    std::uint32_t icon = 0;
    friend bool operator==(const PictureAsk&, const PictureAsk&) = default;
  };

  // For the log: numbers and fixed words. "goods": the shop is read, or has changed; "unread": it can't be; "shown":
  // what there was to see when it closed.
  struct Note {
    std::string_view what;
    std::uint32_t asked = 0;            // rows between the shop's two numbers, which aren't told
    std::uint32_t rows = 0;             // of them, those that the table has
    std::uint32_t held = 0;             // on the screen
    std::uint32_t sold_out = 0;         // of them, those with none left
    std::uint32_t unsure = 0;           // left out, for something of them is not known
    std::uint32_t nameless = 0;         // likewise, with no name
    std::uint32_t strange = 0;          // paid with something else than runes
    std::uint32_t icons = 0;            // different pictures among those held
    // What shows whether the table's places are the right ones: of the rows, those that ask for a flag, those that run
    // out, and those of either sort where the flag that counts them is there without a number or the other way about.
    std::uint32_t flagged = 0, finite = 0, odd = 0;
    std::uint32_t bare = 0;             // of the odd ones, those that run out with no flag to count them
    // Likewise for what a thing sells for: the rows whose thing has a sum, and of those paid for in runes the ones where it is
    // more than the thing costs, which would give runes without end.
    std::uint32_t sells = 0, dear = 0;
    std::uint32_t things[6]{};          // of each kind (proto::ItemKind), and of none that is known
    std::uint32_t words = 0, pictures = 0, blank = 0;  // of "shown": come so far; and numbers that no picture has
    std::uint32_t turns = 0;            // likewise: how often the player went to another tab
    std::uint32_t ms = 0;               // since it was asked for; of "shown", for how long it was
    bool own = false;                   // the player's own goods, `asked` how many they have
    bool more = false;                  // the shop has more than are told
  };

  // Another shop than the one before lets go of all of that one's. `title` stands over the goods: whose they are.
  void open(std::uint32_t first, std::uint32_t last, std::string title, std::uint64_t now_ms);
  // The player's own goods instead of a shop's. They are read elsewhere (own_goods.hpp) and told here as they come in:
  // `carried` is how many things the player has, and `whole` whether all that is to be known of them is.
  void open_own(std::string title, std::uint64_t now_ms);
  void own(std::vector<Good> goods, std::size_t carried, bool whole, std::uint64_t now_ms);
  void own_unread(std::uint64_t now_ms);  // the list of them can't be read: what was known before stands
  void show(bool shown, std::uint64_t now_ms);
  void close(std::uint64_t now_ms);
  [[nodiscard]] bool is_open() const noexcept { return open_; }
  [[nodiscard]] bool is_own() const noexcept { return own_; }
  [[nodiscard]] bool known() const noexcept { return known_; }
  [[nodiscard]] bool shown() const noexcept { return shown_; }

  // One question at a time for the game's thread, and some for the reader, in the order that they are wanted; each
  // given out once.
  [[nodiscard]] std::optional<proto::WaresAsk> ask() { return std::exchange(ask_, std::nullopt); }
  void told(const proto::WaresTold& told, std::uint64_t now_ms);
  [[nodiscard]] std::optional<PictureAsk> picture();
  // None: the game has no picture of that number, or it couldn't be read. It isn't asked for again while this is shown.
  // Each that was given out is answered once, shown or not.
  void drawn(std::uint32_t ref, std::optional<WarePicture> picture, std::uint64_t now_ms);
  // Something is under way for the screen, and the next tick is wanted soon.
  [[nodiscard]] bool soon() const noexcept { return shown_ && (!drawing_.empty() || sheet_new_); }

  // The kinds of things whose goods can be put in order by their number (wares_order.hpp); the others' stay in the shop's
  // order. Goods that are shown stay where they are until they are put away.
  using Kinds = std::array<bool, proto::kItemKinds>;
  void ordered(const Kinds& kinds);
  static void put_in_order(std::vector<Good>& goods, const Kinds& ordered);
  void held(std::optional<std::uint32_t> runes);  // what the player has
  void turn(std::string_view tab);                // the player turned to it (GRACEUI_LIST_TAB)
  void tick(std::uint64_t now_ms);

  // While it is shown, once each time it is new: the sheet first, then the body that names its cells. An empty sheet
  // takes the one before away.
  [[nodiscard]] std::optional<WareSheet> sheet() { return std::exchange(sheet_, std::nullopt); }
  [[nodiscard]] std::optional<std::string> body() { return std::exchange(body_, std::nullopt); }
  // The good of a row that the player chose.
  [[nodiscard]] const Good* chosen(std::string_view id) const;
  void pressed(std::uint32_t row) noexcept { pressed_ = row; }  // "Buy" or "Sell" on it
  [[nodiscard]] const std::vector<Good>& goods() const noexcept { return goods_; }
  [[nodiscard]] std::vector<Note> notes() { return std::exchange(notes_, {}); }

  static constexpr std::string_view kAll = "all";  // the first tab; of more goods than one list holds there is none

 private:
  enum class Asked : std::uint8_t { Nothing, Goods, Words };
  struct Words {
    std::string brief, full;
  };
  using Thing = std::pair<proto::ItemKind, std::uint32_t>;
  struct Cell {
    std::uint32_t icon = 0;
    bool on_sheet = false;
  };
  struct Picture {
    WarePicture of;              // empty: there is none, or it couldn't be read
    std::uint32_t wanted = 0;    // when it was last, as round_ counts
  };
  // A tab and the goods under it.
  struct Page {
    std::string id, label;
    std::vector<const Good*> goods;
  };
  void look(std::uint64_t now_ms);
  void taken(const proto::WaresTold& told, std::uint64_t now_ms);  // the end of the goods
  void next_words(std::uint64_t now_ms);
  void next_pictures();
  void place_cells();
  void keep(std::uint32_t icon, WarePicture picture);
  // What has come of a number: a picture, an empty one, or null.
  [[nodiscard]] const WarePicture* picture_of(std::uint32_t icon) const;
  [[nodiscard]] bool asked_for(std::uint32_t icon) const;
  void make_sheet();
  void make_body();
  void forget_shown();
  // The tabs as they are now, one at least. A merchant's open one is always among them.
  [[nodiscard]] std::vector<Page> pages() const;
  void stay_on_a_tab();  // of the player's own goods: where the open one is gone, and while nobody has turned yet
  // The goods in the order that their words and pictures are wanted: the open tab's first, and then the others'. Of the
  // player's own the signs of the other tabs come behind those of the open one that are to be seen first.
  [[nodiscard]] std::vector<const Good*> by_turn() const;
  [[nodiscard]] const Words* words_of(const Good& good) const;
  [[nodiscard]] Note note(std::string_view what) const;
  std::uint32_t next_ref() noexcept { return ++ref_ == 0 ? ++ref_ : ref_; }

  bool open_ = false, shown_ = false;
  bool own_ = false, whole_ = false;  // the player's own, and all that is to be known of them is
  std::size_t carried_ = 0;
  std::uint32_t first_ = 0, last_ = 0;
  std::string title_;
  std::uint64_t opened_ms_ = 0, shown_ms_ = 0, now_ms_ = 0;
  std::optional<std::uint32_t> runes_;
  std::string tab_{kAll};
  std::uint32_t turns_ = 0;       // of the tab, since it is shown
  // The kind that was open as the goods went, and the one that they come back on until the player turns to another. And
  // the good that was pressed: once they are back it is marked, so that GraceUI's light waits there.
  struct Left {
    bool own = false;
    std::uint32_t first = 0;
    std::string tab;
    std::optional<std::uint32_t> row;
    std::uint64_t ms = 0;
  };
  std::optional<Left> left_;
  std::string back_;  // empty: none
  std::optional<std::uint32_t> pressed_, marked_;

  std::uint32_t ref_ = 0;
  Asked asked_ = Asked::Nothing;
  std::uint32_t asked_ref_ = 0;
  std::uint64_t asked_ms_ = 0;
  std::optional<proto::WaresAsk> ask_;
  Kinds ordered_{};
  std::vector<Good> coming_;      // of the reading at hand
  Note counts_;                   // likewise
  bool known_ = false, unread_ = false;
  std::uint64_t looked_ms_ = 0;
  std::vector<Good> goods_;       // for sale, in the shop's order
  std::map<Thing, Words> words_;  // read since the game began
  std::vector<std::pair<Thing, Words>> reading_;  // whose words are being read, and what has come of them

  std::vector<Cell> cells_;
  std::uint32_t across_ = 0;      // of the sheet
  std::unordered_map<std::uint32_t, Picture> pictures_;  // by their numbers, since the game began
  std::size_t picture_bytes_ = 0;  // of those
  std::uint32_t round_ = 0;       // how often the cells were placed
  std::vector<PictureAsk> drawing_;  // asked for and not answered, in order; those from given_ on not given out yet
  std::size_t given_ = 0;
  bool wanting_ = false;          // there may be goods whose picture nobody has asked for
  bool sheet_new_ = false, sheet_given_ = false;
  std::uint64_t sheet_ms_ = 0, sheet_wait_ms_ = kWaresSheetMs;
  std::optional<WareSheet> sheet_;
  bool body_new_ = false, body_now_ = false, body_words_ = false;  // _words_: nothing but those
  std::uint64_t body_ms_ = 0;
  std::string last_body_;
  std::optional<std::string> body_;
  std::vector<Note> notes_;
};

}  // namespace en::shell
