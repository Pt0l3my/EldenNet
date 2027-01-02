#pragma once
// FakeWorld: an invented game, mapped into a FakeSys process, for the in-game part's tests (part 4). Its image is a
// FakeProgram (fake_program.hpp) with FD4-style accessors for eleven singletons of invented names, their runtime class
// objects naming them at +0x10, a registration function of its own argument order, four functions reading AOB
// statics, and MSVC RTTI for every class (a character base with a player, an NPC and a beast, a prop that is no
// character, and a tombstone); its heap holds every object those statics reach, laid out by an invented layout (its
// gal/ texts are below). Nothing in it is any game's: every name, offset and value is made up here.
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "fake_program.hpp"
#include "fake_sys.hpp"

namespace en::gal::test {

struct WorldOptions {
  bool name_layout = true;  // builds.toml's dlrf_name_layout: names read from the class objects, else by the getter
  std::uint32_t actors = 6;
  bool params = true;  // the param store holds tables
  bool texts = true;   // the text store holds tables
  bool far_roster = false;  // the roster is a large object with its fields 0x10000 bytes in (the layout's far fields)
  bool clock_bits = false;  // the clock is one 64-bit word: the hour 5 bits from bit 34, the minute 6 from bit 39
  bool strikers = true;     // the layout has a place for last_hit_by
  bool joints = false;      // and one for the way to a body's joints, all of it leads
  bool role = true, my_world = true, lobby = true;  // and for the three that say whether play is solo (O230)
  bool place_id = true;     // and for the area's own number of the place's name
  bool place_rows = false;  // and for the two tables of places, which the param store then holds beside the other
  std::uint32_t place_points = 3, place_graces = 2;  // and how many rows its layout gives each of their tables
  bool talk_voices = false;  // with talk_words: the sheet's row has its other three numbers too
  bool talk_words = false;  // and for the talk's sheet of six rows (entry 7) and its texts (tables 9 and 8, answers 10)
  bool wares = false;       // and for the shops' table (entry 4), two kinds of things (1 and 2) and their words (11 to 14)
  bool own = false;         // with wares: and for the list of what the player carries (its head in their sheet, at 0x60)
  bool gear = true;         // and for the places of the gear
  std::uint32_t ware_rows = 9;   // and the rows its layout gives the shops' table
  std::uint32_t param_rows = 3;  // the rows of the one it holds, and the layout's word of them
  std::uint32_t text_groups = 1;  // the groups of text table 5 (two ids each, from 7001 on, ten apart)
};

enum class Move : std::uint8_t { Poison, Free, Keep };

class FakeWorld {
 public:
  explicit FakeWorld(const WorldOptions& options = {});

  FakeMemory mem;
  FakeProgram program;
  BuiltImage built;
  std::uint64_t base = 0;
  std::unique_ptr<FakeSys> sys;
  // gal/'s files for this world.
  std::string builds;
  std::string patterns;
  std::string layout;

  // ---- Its code and data, by label ----
  [[nodiscard]] std::uint64_t at(const std::string& label) const { return base + program.rva(label); }
  [[nodiscard]] std::uint64_t vtable(const std::string& cls) const { return at("vt_" + cls + "_0"); }
  // The live instance behind an item's static ("characters", "save_data", ...).
  [[nodiscard]] std::uint64_t instance(const std::string& item) const {
    const auto kept = hidden_.find(item);
    return kept != hidden_.end() ? kept->second : mem.get<std::uint64_t>(at("st_" + item));
  }
  // Statics that hold nothing yet, as the game's do in its first seconds and, for some, at the title: the objects
  // stay, and show() puts them back (all of them without a name).
  void hide(std::initializer_list<const char*> items);
  void show(std::initializer_list<const char*> items = {});

  // ---- The world's state ----
  void title();
  void loading();
  void world();
  void advance_play(std::uint32_t ms);
  // Every singleton, the AOB statics' objects and the main player move to new places; the old ones become a
  // tombstone, are released, or stay.
  void move_all(Move mode);
  // An object's vtable replaced by another class's (`cls`: "tomb", "prop", "chr", ...).
  void set_vtable(std::uint64_t object, const std::string& cls) { mem.put<std::uint64_t>(object, vtable(cls)); }
  void set_lobby(std::int32_t raw);
  void set_hour(std::uint8_t hour);
  void set_flag(std::uint32_t id, bool on);

  // So many others in all, each a body of its own; `near` has room for 48.
  void crowd(std::size_t people);

  std::uint64_t player = 0;
  std::vector<std::uint64_t> npcs;
  std::vector<std::uint64_t> npc_handles;
  std::uint64_t player_handle = 0;
  std::uint64_t sheet = 0;     // the player's, and with `own` the head of their list in it
  static constexpr std::uint32_t kOwnList = 0x60, kOwnLen = 0x68, kOwnUsed = 0x6C;
  std::uint64_t near = 0;      // the near list's array
  std::uint64_t view = 0;      // the camera's view: its transform, its field of view at 0x40
  // Another copy of the param table's block, its header, references and rows all as they should be.
  std::uint64_t make_params(std::uint32_t rows);
  // A table of places' block, and its place in the store's list: entry 5 the points, entry 6 the graces.
  struct Spot {
    std::uint32_t flag = 0;
    std::uint32_t map = 0;  // as the character has it
    std::array<float, 3> pos{};
    std::int32_t name = 0;
    std::int32_t area = 0;  // a grace's
  };
  std::uint64_t make_spots(std::span<const Spot> rows, std::string_view name);
  void put_table(std::uint32_t entry, std::uint64_t block);
  // The talk's sheet: rows by their ids, each with the number of its words.
  std::uint64_t make_talk(std::span<const std::pair<std::uint32_t, std::int32_t>> rows, std::string_view name);
  // Any table: its rows by their ids, each with its bytes, all of one size.
  using RawRow = std::pair<std::uint32_t, std::vector<std::byte>>;
  std::uint64_t make_rows(std::span<const RawRow> rows, std::string_view name);
  // A text table of one group from `first` on, an entry a text: an empty one has none.
  std::uint64_t put_texts(std::uint32_t table, std::uint32_t first, std::span<const std::u16string> texts);
  // Where the player stands in the map, with [place_rows].
  void stand(std::uint32_t map, const std::array<float, 3>& pos);

  std::uint64_t vault = 0, param_holder = 0, param_block = 0;  // the param store, the second word on, the one block
  std::uint64_t text_list = 0, text_block = 0;  // what the text store's word leads to; and text table 5
  std::uint64_t holder = 0;    // the flag blocks' holder (mode 1)
  std::uint64_t free_block = 0;  // a block reached by address (mode 2)

 private:
  void build_image(const WorldOptions& options);
  void build_heap(const WorldOptions& options);
  std::uint64_t make_character(const std::string& cls, std::uint32_t index, std::int32_t max_hp, std::int32_t hp,
                               float x, float z);
  void rebuild_near();
  std::uint64_t relocate(std::uint64_t old, std::size_t size, Move mode);
  std::map<std::string, std::uint64_t> hidden_;  // hide(): each hidden static's object
  std::uint32_t generation_ = 1;
  bool clock_bits_ = false;
  std::uint64_t rf_ = 0;  // where the roster's fields begin in its object
};

}  // namespace en::gal::test
