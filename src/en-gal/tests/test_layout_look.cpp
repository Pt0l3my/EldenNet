// A focused job's readings through the build's table (layout_look.hpp): which fields a job may name, what the reader
// answers for each on an invented world, and what the watch keeps of the answers.
#include <doctest.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "en/gal/backend.hpp"
#include "en/gal/discovery.hpp"
#include "en/gal/layout_look.hpp"
#include "rig_gal.hpp"

using namespace en::gal;
using namespace en::gal::test;
using roles::Fld;
using V = LayoutValue;

namespace {

LayoutAsk ask(const char* text) {
  const auto a = layout_ask(text);
  REQUIRE_MESSAGE(a.has_value(), text);
  return *a;
}

// The invented world with its table, bound, and a reader of it.
struct Rig {
  FakeWorld w;
  std::optional<Discovery> found;
  std::optional<ErBackend> backend;
  en::proto::GameThread gt = en::proto::GameThread::issue();
  explicit Rig(const std::vector<std::pair<std::string, std::string>>& changes = {}, const WorldOptions& world = {},
               LayoutMode mode = LayoutMode::Release)
      : w(world) {
    w.world();
    std::string layout = w.layout;
    for (const auto& [from, to] : changes) {
      const std::size_t at = layout.find(from);
      REQUIRE_MESSAGE(at != std::string::npos, from);
      layout.replace(at, from.size(), to);
    }
    auto gated = gate_image(*w.sys, w.builds);
    REQUIRE(gated.has_value());
    DiscoveryOptions options;
    options.frame = FrameProvider::OwnThread;
    options.partial = true;
    options.mode = mode;
    auto d = discover(*w.sys, *gated, w.patterns, layout, options);
    if (!d.has_value()) {
      for (const auto& e : d.error()) MESSAGE(e.where << ": " << e.problem);
    }
    REQUIRE(d.has_value());
    found.emplace(std::move(*d));
    backend.emplace(*w.sys, *found);
    (void)backend->first_tick(gt, false);
  }
  std::vector<V> look(const std::vector<LayoutAsk>& asks, const std::vector<LayoutNear>& near = {}) {
    std::vector<V> out(asks.size());
    backend->layout_look(gt, asks, near, out);
    return out;
  }
  V one(const char* text, const std::vector<LayoutNear>& near = {}) { return look({ask(text)}, near).front(); }
};

V number(std::uint64_t v) { return {V::kRead, V::kNumber, v}; }
V state(std::uint8_t s) { return {s, 0, 0}; }

}  // namespace

TEST_CASE("layout look: a job names a field by its class and its own label, an element by its place, and no text") {
  CHECK(ask("save_data.boss_fight") == LayoutAsk{Fld::BossFight, 0});
  CHECK(ask("boss_bar.handle[7]") == LayoutAsk{Fld::BarHandle, 7});
  for (const char* bad : {"", ".", "boss_fight", "save_data", "save_data.", ".boss_fight", "save_data.boss_fight[0]",
                          "boss_bar.handle", "boss_bar.handle[]", "boss_bar.handle[8]", "boss_bar.handle[-1]",
                          "boss_bar.handle[01]", "boss_bar.handle[1", "boss_bar.handle[1]x", "boss_bar.handle[1][1]",
                          "boss_bar.handle[99999999999]", "player_data.name", "motion.pos", "view.matrix", "hud.boss_bars",
                          "player_data.gear", "characters.by_distance", "event_flags.map", "fmg.group_count",
                          "param_row.data", "task_group.name", "0x40", "save_data.0x40"}) {
    CAPTURE(bad);
    CHECK_FALSE(layout_ask(bad).has_value());
  }
  // Every field of the contract that may be read has one label, which names it and nothing else; none is a text, a
  // list or a group of numbers; and what lies in the character's own sheet or save needs the owner's word.
  std::set<std::string> labels;
  for (std::size_t i = 0; i < roles::kFldCount; ++i) {
    const auto f = static_cast<Fld>(i);
    const LayoutRule rule = layout_rule(f);
    if (rule.elements == 0) continue;
    const roles::FieldSpec& spec = roles::spec(f);
    CHECK((spec.kind == roles::Kind::Int || spec.kind == roles::Kind::Ptr || spec.kind == roles::Kind::Bit ||
           spec.kind == roles::Kind::F32));
    const LayoutAsk last{f, rule.elements - 1};
    const std::string text = label(last);
    CAPTURE(text);
    CHECK(layout_ask(text) == std::optional<LayoutAsk>(last));
    CHECK(labels.insert(text).second);
    const bool own = spec.cls == roles::Cls::PlayerData || spec.cls == roles::Cls::SaveData || spec.cls == roles::Cls::ItemId ||
                     spec.cls == roles::Cls::Bag;
    CHECK(rule.needs_word == own);
  }
  CHECK(labels.size() > 50);
}

TEST_CASE("layout look: every field a job may name is read as the table places it") {
  Rig r;
  FakeWorld& w = r.w;
  const std::uint64_t save = w.instance("save_data"), sheet = w.mem.get<std::uint64_t>(save + 0x20);
  w.mem.put<std::uint8_t>(save + 0x1C, 1);
  w.mem.put<std::int32_t>(w.instance("hud") + 0xC, -7);
  CHECK(r.one("save_data.boss_fight") == number(1));
  CHECK(r.one("save_data.play_time") == number(w.mem.get<std::uint32_t>(save + 0x10)));
  CHECK(r.one("hud.banner_id") == number(static_cast<std::uint64_t>(std::int64_t{-7})));
  CHECK(r.one("settings.show_subtitles") == number(1));
  CHECK(r.one("player_data.archetype") == number(3));
  CHECK(r.one("popup.talk_id") == number(static_cast<std::uint64_t>(std::int64_t{-1})));
  CHECK(r.one("character.dead") == number(0));
  CHECK(r.one("vitals.hp").state == V::kRead);
  CHECK(r.one("reaction.recv_dmg_type") == number(0));
  CHECK(r.one("save_data.player_data") == V{V::kRead, V::kThere, 1});
  float aspect = 1.75f;
  std::uint32_t bits = 0;
  std::memcpy(&bits, &aspect, 4);
  CHECK(r.one("view.aspect") == V{V::kRead, V::kFraction, bits});
  // Elements: the gear's, by the array's place and stride, and none past its length.
  CHECK(r.one("item_id.id[0]") == number(1000000));
  CHECK(r.one("item_id.id[5]") == number(1005000));
  CHECK(r.one("item_id.id[6]") == state(V::kUnbound));
  CHECK(r.one("boss_bar.name_id[3]") == state(V::kUnbound));
  // Several at once, those of one object from one copy of it.
  const auto both = r.look({ask("save_data.death_count"), ask("save_data.boss_fight"), ask("player_data.level")});
  CHECK(both == std::vector<V>{number(3), number(1), number(12)});
  const std::uint64_t copies = r.backend->reader().copies();
  (void)r.look({ask("save_data.death_count"), ask("save_data.boss_fight"), ask("player_data.level"),
                ask("player_data.keepsake"), ask("save_data.ng_level")});
  CHECK(r.backend->reader().copies() == copies);
  (void)sheet;
}

TEST_CASE("layout look: an array far into its object is read element by element, and a snapshot reads it as a near one") {
  Rig near_ones, r({{"gear = { off = 0x48, ty = \"array\",", "gear = { off = 0x48, ty = \"array\", far = true,"},
                    {"boss_bars = { off = 0x10, ty = \"array\",", "boss_bars = { off = 0x10, ty = \"array\", far = true,"}});
  const auto placed = [&](const char* cls, const char* name) { return r.found->layout().find_class(cls)->field(name); };
  REQUIRE(placed("player_data", "gear")->is_far);
  REQUIRE(placed("hud", "boss_bars")->at() != 0x10);
  for (const char* one : {"item_id.id[0]", "item_id.id[5]", "item_id.id[6]", "boss_bar.name_id[0]", "boss_bar.handle[0]"}) {
    CAPTURE(one);
    CHECK(r.one(one) == near_ones.one(one));
  }
  CHECK(r.one("item_id.id[5]") == number(1005000));
  CHECK(r.one("boss_bar.name_id[0]") == number(9100));
  auto far = std::make_unique<en::proto::WorldSnapshot>(), close = std::make_unique<en::proto::WorldSnapshot>();
  REQUIRE(r.backend->snapshot(r.gt, *far).has_value());
  REQUIRE(near_ones.backend->snapshot(near_ones.gt, *close).has_value());
  REQUIRE(far->player.has_value());
  REQUIRE(close->player.has_value());
  CHECK(far->player->gear.left_weapon == 1001000);
  CHECK(far->player->gear.left_weapon == close->player->gear.left_weapon);
  CHECK(far->player->gear.right_weapon == close->player->gear.right_weapon);
  REQUIRE(far->boss.bars.size() == 1);
  CHECK(far->boss.bars[0].name_id == 9100);
}

TEST_CASE("layout look: a handle is told by whom it names, the main player's never, a pointer only as there") {
  Rig r;
  FakeWorld& w = r.w;
  const std::vector<LayoutNear> near{{w.npc_handles[0], 81'100}, {w.npc_handles[1], 81'200}};
  const char* hit = "character.last_hit_by";
  const std::uint64_t at = w.player + 0x28;
  w.mem.put<std::uint64_t>(at, 0);
  CHECK(r.one(hit, near) == V{V::kRead, V::kNoOne, 0});
  w.mem.put<std::uint64_t>(at, ~std::uint64_t{0});
  CHECK(r.one(hit, near) == V{V::kRead, V::kNoOne, 1});
  w.mem.put<std::uint64_t>(at, w.npc_handles[1]);
  CHECK(r.one(hit, near) == V{V::kRead, V::kNear, 81'200});
  w.mem.put<std::uint64_t>(at, w.npc_handles[2]);
  CHECK(r.one(hit, near) == V{V::kRead, V::kAnother, 0});
  w.mem.put<std::uint64_t>(at, w.player_handle);
  CHECK(r.one(hit, near) == V{V::kRead, V::kSelf, 0});
  CHECK(r.one("character.handle", near) == V{V::kRead, V::kSelf, 0});
  // The players' list: its entries by the pointer beside it, none past its count.
  CHECK(r.one("player_slot.chr[5]") == state(V::kAway));
  CHECK(r.one("player_slot.chr[0]").what == V::kThere);
  // Whatever is asked, no answer holds the main player's handle or an address of any object.
  std::vector<LayoutAsk> all;
  for (std::size_t i = 0; i < roles::kFldCount; ++i) {
    const auto f = static_cast<Fld>(i);
    for (std::uint32_t k = 0; k < std::min(layout_rule(f).elements, 8u); ++k) all.push_back({f, k});
  }
  std::uint32_t read = 0;
  for (const V& v : r.look(all, near)) {
    CHECK(v.value != w.player_handle);
    CHECK(v.value != w.player);
    for (const std::uint64_t h : w.npc_handles) CHECK(v.value != h);
    read += v.state == V::kRead ? 1 : 0;
  }
  CHECK(read > 45);
}

TEST_CASE("layout look: the window a talk opens, a list or a question, only while it is up, and its kind by its place") {
  const char* const popup = "popup = { off = 0x10, ty = \"ptr\", group = \"ui\" }";
  Rig r({{popup, std::string(popup) + ", windows = { off = 0x40, ty = \"ptr\", far = true, group = \"ui\" }"},
         {"[class.popup]", R"([class.windows]
copy_size = 0x10
status = "lead"
[class.windows.fields]
window = { off = 0x8, ty = "ptr", group = "ui" }
up = { off = 0x20, ty = "u32", far = true, group = "ui" }
choice = { off = 0x28, ty = "i32", far = true, group = "ui" }

[class.window]
copy_size = 0x8
status = "lead"
[class.window.fields]
kind = { off = 0x0, ty = "ptr", group = "ui" }
question = { off = 0x60, ty = "ptr", far = true, group = "ui" }
list = { off = 0xB0, ty = "ptr", far = true, group = "ui" }

[class.window_list]
copy_size = 0x18
status = "lead"
[class.window_list.fields]
count = { off = 0x10, ty = "u32", group = "ui" }
lit = { off = 0x14, ty = "u32", group = "ui" }

[class.window_question]
copy_size = 0x18
status = "lead"
[class.window_question.fields]
count = { off = 0x8, ty = "u32", group = "ui" }
lit = { off = 0xC, ty = "u32", group = "ui" }

[class.popup])"}},
        {}, LayoutMode::Dev);
  FakeWorld& w = r.w;
  const std::vector<LayoutAsk> asks{ask("windows.up"),        ask("windows.choice"), ask("window.kind"),
                                    ask("window_list.count"), ask("window_list.lit"), ask("window_question.count"),
                                    ask("window_question.lit")};
  // The menus' object, with room for the pointer. No talk has opened a window yet.
  const std::uint64_t windows = w.mem.alloc(0x40), menus = w.mem.alloc(0x48);
  for (std::uint64_t at = 0; at < 0x20; at += 8) {
    w.mem.put<std::uint64_t>(menus + at, w.mem.get<std::uint64_t>(w.instance("menus") + at));
  }
  w.mem.put<std::uint64_t>(w.at("st_menus"), menus);
  CHECK(r.look(asks) == std::vector<V>(asks.size(), state(V::kAway)));
  w.mem.put<std::uint64_t>(menus + 0x40, windows);
  w.mem.put<std::int32_t>(windows + 0x28, -1);
  const std::uint64_t waiting = static_cast<std::uint64_t>(std::int64_t{-1});
  CHECK(r.look(asks) == std::vector<V>{number(0), number(waiting), state(V::kAway), state(V::kAway), state(V::kAway),
                                       state(V::kAway), state(V::kAway)});
  // A list of five with its third line lit. What stands where a question's answers would is no address.
  const std::uint64_t window = w.mem.alloc(0x100), lines = w.mem.alloc(0x40);
  w.mem.put<std::uint64_t>(window, w.base + 0x1230);
  w.mem.put<std::uint64_t>(window + 0xB0, lines);
  w.mem.put<std::uint64_t>(window + 0x60, 0x0041'0052'0054'0053);
  w.mem.put<std::uint32_t>(lines + 0x10, 5);
  w.mem.put<std::uint32_t>(lines + 0x14, 2);
  w.mem.put<std::uint64_t>(windows + 0x8, window);
  w.mem.put<std::uint32_t>(windows + 0x20, 1);
  const V kind{V::kRead, V::kInImage, 0x1230};
  CHECK(r.look(asks) == std::vector<V>{number(1), number(waiting), kind, number(5), number(2), state(V::kFailed),
                                       state(V::kFailed)});
  // A question of two; and where a list's lines would stand something else does: neither of its numbers is told.
  w.mem.put<std::uint64_t>(window, w.base + 0x4560);
  w.mem.put<std::uint64_t>(window + 0x60, lines);
  w.mem.put<std::uint32_t>(lines + 0x8, 2);
  w.mem.put<std::uint32_t>(lines + 0xC, 1);
  w.mem.put<std::uint32_t>(lines + 0x10, 0x0065'0068);
  w.mem.put<std::uint32_t>(lines + 0x14, 41);
  CHECK(r.look(asks) == std::vector<V>{number(1), number(waiting), V{V::kRead, V::kInImage, 0x4560}, state(V::kFailed),
                                       state(V::kFailed), number(2), number(1)});
  // A window whose first word leads out of the image is of no kind, and no address is told in its place.
  w.mem.put<std::uint64_t>(window, lines);
  CHECK(r.one("window.kind") == state(V::kFailed));
  // The second answer is given, and the window goes: its pointer stays, and is not followed.
  w.mem.put<std::int32_t>(windows + 0x28, 2);
  w.mem.put<std::uint32_t>(windows + 0x20, 0);
  CHECK(r.look(asks) == std::vector<V>{number(0), number(2), state(V::kAway), state(V::kAway), state(V::kAway),
                                       state(V::kAway), state(V::kAway)});
  // Every other pointer is told as there, an address in the image or not.
  w.mem.put<std::uint64_t>(windows + 0x8, w.base + 0x1230);
  CHECK(r.one("windows.window") == V{V::kRead, V::kThere, 1});
}

TEST_CASE("layout look: a shop's page, its lit cell and its kinds, in a shop's window alone; and the box that asks how many") {
  const char* const popup = "popup = { off = 0x10, ty = \"ptr\", group = \"ui\" }";
  Rig r({{popup, std::string(popup) + ", windows = { off = 0x40, ty = \"ptr\", far = true, group = \"ui\" }, "
                                      "amounts = { off = 0x48, ty = \"ptr\", far = true, group = \"ui\" }"},
         {"[class.popup]", R"([enum.talk_window]
values = { 4656 = "list", 17760 = "shop" }

[class.windows]
copy_size = 0x10
status = "lead"
[class.windows.fields]
window = { off = 0x8, ty = "ptr", group = "ui" }
up = { off = 0x20, ty = "u32", far = true, group = "ui" }

[class.window]
copy_size = 0x8
status = "lead"
[class.window.fields]
kind = { off = 0x0, ty = "ptr", group = "ui", enum = "talk_window" }
kinds = { off = 0x60, ty = "ptr", far = true, group = "ui" }
goods = { off = 0xB0, ty = "ptr", far = true, group = "ui" }

[class.window_goods]
copy_size = 0x10
status = "lead"
[class.window_goods.fields]
cells = { off = 0x8, ty = "ptr", group = "ui" }

[class.goods_cells]
copy_size = 0x20
status = "lead"
[class.goods_cells.fields]
lit = { off = 0x10, ty = "i32", group = "ui" }
columns = { off = 0x14, ty = "i32", group = "ui" }
rows = { off = 0x18, ty = "i32", group = "ui" }

[class.window_kinds]
copy_size = 0x8
status = "lead"
[class.window_kinds.fields]
row = { off = 0x0, ty = "ptr", group = "ui" }

[class.kinds_row]
copy_size = 0x10
status = "lead"
[class.kinds_row.fields]
lit = { off = 0x8, ty = "i32", group = "ui" }
count = { off = 0xC, ty = "i32", group = "ui" }

[class.amount_desk]
copy_size = 0x8
status = "lead"
[class.amount_desk.fields]
box = { off = 0x30, ty = "ptr", far = true, group = "ui" }

[class.amount_box]
copy_size = 0x8
status = "lead"
[class.amount_box.fields]
amount = { off = 0x0, ty = "ptr", group = "ui" }

[class.amount]
copy_size = 0x20
status = "lead"
[class.amount.fields]
most = { off = 0x10, ty = "i32", group = "ui" }
number = { off = 0x14, ty = "i32", group = "ui" }
least = { off = 0x18, ty = "i32", group = "ui" }
step = { off = 0x1C, ty = "i32", group = "ui" }

[class.popup])"}},
        {}, LayoutMode::Dev);
  FakeWorld& w = r.w;
  const std::vector<LayoutAsk> page{ask("goods_cells.lit"), ask("goods_cells.columns"), ask("goods_cells.rows"),
                                    ask("kinds_row.lit"), ask("kinds_row.count")};
  const std::vector<LayoutAsk> box{ask("amount.number"), ask("amount.least"), ask("amount.most"), ask("amount.step")};
  const auto all = [](std::size_t n, std::uint8_t s) { return std::vector<V>(n, state(s)); };
  const std::uint64_t windows = w.mem.alloc(0x40), menus = w.mem.alloc(0x50), window = w.mem.alloc(0x100);
  for (std::uint64_t at = 0; at < 0x20; at += 8) {
    w.mem.put<std::uint64_t>(menus + at, w.mem.get<std::uint64_t>(w.instance("menus") + at));
  }
  w.mem.put<std::uint64_t>(w.at("st_menus"), menus);
  CHECK(r.look(page) == all(5, V::kAway));
  CHECK(r.look(box) == all(4, V::kAway));
  // A shop's page of five in a row, with its eighth cell lit, the second of six kinds.
  const std::uint64_t goods = w.mem.alloc(0x10), cells = w.mem.alloc(0x40), kinds = w.mem.alloc(0x10), row = w.mem.alloc(0x40);
  w.mem.put<std::uint64_t>(menus + 0x40, windows);
  w.mem.put<std::uint64_t>(windows + 0x8, window);
  w.mem.put<std::uint32_t>(windows + 0x20, 1);
  w.mem.put<std::uint64_t>(window, w.base + 17760);
  w.mem.put<std::uint64_t>(window + 0x60, kinds);
  w.mem.put<std::uint64_t>(window + 0xB0, goods);
  w.mem.put<std::uint64_t>(goods + 0x8, cells);
  w.mem.put<std::uint64_t>(kinds, row);
  w.mem.put<std::int32_t>(cells + 0x10, 7);
  w.mem.put<std::int32_t>(cells + 0x14, 5);
  w.mem.put<std::int32_t>(cells + 0x18, 4);
  w.mem.put<std::int32_t>(row + 0x8, 1);
  w.mem.put<std::int32_t>(row + 0xC, 6);
  CHECK(r.look(page) == std::vector<V>{number(7), number(5), number(4), number(1), number(6)});
  // None lit is told as it stands; a number that can be no cell isn't told.
  w.mem.put<std::int32_t>(cells + 0x10, -1);
  w.mem.put<std::int32_t>(row + 0x8, 10'000);
  CHECK(r.look(page) == std::vector<V>{number(static_cast<std::uint64_t>(std::int64_t{-1})), number(5), number(4),
                                       state(V::kFailed), number(6)});
  w.mem.put<std::int32_t>(row + 0x8, 9'999);
  CHECK(r.look(page)[3] == number(9'999));
  // The same bytes in a list's window, and in one of no kind the table knows, are nobody's.
  for (const std::uint64_t other : {std::uint64_t{4656}, std::uint64_t{4912}}) {
    w.mem.put<std::uint64_t>(window, w.base + other);
    CHECK(r.look(page) == all(5, V::kAway));
  }
  w.mem.put<std::uint64_t>(window, w.base + 17760);
  w.mem.put<std::uint32_t>(windows + 0x20, 0);
  CHECK(r.look(page) == all(5, V::kAway));
  // The box, whatever window stands under it.
  const std::uint64_t desk = w.mem.alloc(0x40), held = w.mem.alloc(0x10), amount = w.mem.alloc(0x40);
  w.mem.put<std::uint64_t>(menus + 0x48, desk);
  CHECK(r.look(box) == all(4, V::kAway));
  w.mem.put<std::uint64_t>(desk + 0x30, held);
  w.mem.put<std::uint64_t>(held, amount);
  w.mem.put<std::int32_t>(amount + 0x10, 99);
  w.mem.put<std::int32_t>(amount + 0x14, 3);
  w.mem.put<std::int32_t>(amount + 0x18, 1);
  w.mem.put<std::int32_t>(amount + 0x1C, 10);
  CHECK(r.look(box) == std::vector<V>{number(3), number(1), number(99), number(10)});
  w.mem.put<std::int32_t>(amount + 0x14, 0x0041'0052);
  CHECK(r.look(box) == std::vector<V>{state(V::kFailed), number(1), number(99), number(10)});
}

TEST_CASE("layout look: a wide number a table calls no handle is told by whom it names all the same") {
  Rig r({{"last_hit_by = { off = 0x28, ty = \"handle\"", "last_hit_by = { off = 0x28, ty = \"u64\""}});
  FakeWorld& w = r.w;
  const std::uint64_t at = w.player + 0x28;
  const char* hit = "character.last_hit_by";
  w.mem.put<std::uint64_t>(at, w.player_handle);
  CHECK(r.one(hit) == V{V::kRead, V::kSelf, 0});
  w.mem.put<std::uint64_t>(at, w.player);
  CHECK(r.one(hit) == V{V::kRead, V::kSelf, 0});
  w.mem.put<std::uint64_t>(at, w.instance("hud"));
  CHECK(r.one(hit) == V{V::kRead, V::kThere, 1});
  w.mem.put<std::uint64_t>(at, 77);
  CHECK(r.one(hit) == number(77));
}

TEST_CASE("layout look: nothing behind a word is away, another class is a failure, no place is unbound, and no name") {
  Rig r({{"last_hit_by = { off = 0x28, ty = \"handle\", group = \"combat\" }\n", ""},
         {"keepsake = { off = 0x12,", "keepsake = { off = 0x21,"},  // laid over the name by mistake
         {"len = 6, stride = 4", "len = 8, stride = 4"},
         {"gear = { off = 0x48,", "gear = { off = 0x3C,"}});
  FakeWorld& w = r.w;
  CHECK(r.one("character.last_hit_by") == state(V::kUnbound));
  // The name lies at 0x20 to 0x42 of the sheet: a field or an element that touches it is never read.
  CHECK(r.one("player_data.keepsake") == state(V::kUnbound));
  CHECK(r.one("item_id.id[0]") == state(V::kUnbound));
  CHECK(r.one("item_id.id[1]") == state(V::kUnbound));
  CHECK(r.one("item_id.id[2]").state == V::kRead);
  // An object that is gone, and what stands behind it; one that is of another class.
  const std::uint64_t hud = w.at("st_hud"), was = w.mem.get<std::uint64_t>(hud);
  w.mem.put<std::uint64_t>(hud, 0);
  CHECK(r.one("hud.hud_state") == state(V::kAway));
  CHECK(r.one("boss_bar.handle[0]") == state(V::kAway));
  w.mem.put<std::uint64_t>(hud, was);
  w.set_vtable(was, "tomb");
  CHECK(r.one("hud.hud_state") == state(V::kFailed));
  w.mem.put<std::uint64_t>(hud, 0x7000'0000'0000ull);
  CHECK(r.one("hud.hud_state") == state(V::kFailed));
  w.title();
  CHECK(r.one("character.dead") == state(V::kAway));
  CHECK(r.one("vitals.hp") == state(V::kAway));
}

TEST_CASE("layout look: the leads a frame reads only where asked are read by name, and the frame's choice stands") {
  Rig r({{"open_kinds = { off = 0x18, ty = \"u32\", group = \"ui\" } }",
          "open_kinds = { off = 0x18, ty = \"u32\", group = \"ui\" }, npc_menu = { off = 0x200, ty = \"u32\", far = true, "
          "group = \"ui\" } }"}});
  FakeWorld& w = r.w;
  const std::uint64_t old = w.instance("menus"), menus = w.mem.alloc(0x400);
  for (std::uint64_t i = 0; i < 0x20; i += 8) w.mem.put<std::uint64_t>(menus + i, w.mem.get<std::uint64_t>(old + i));
  w.mem.put<std::uint64_t>(w.at("st_menus"), menus);
  w.mem.put<std::uint32_t>(menus + 0x200, 9);
  CHECK(r.one("menus.npc_menu") == number(9));
  CHECK_FALSE(r.backend->world_alone(r.gt).menu_leads.asked);
}

TEST_CASE("layout watch: stands from look to look, by the marks passed, with a change a little late counted for both") {
  using Watch = lodestar::LayoutWatch;
  std::array<std::uint32_t, Watch::kSpans> late{};
  late[0] = 100;
  Watch watch({ask("hud.hud_state"), ask("boss_bar.handle[1]")}, late);
  REQUIRE(watch.asks().size() == 2);
  std::uint64_t now = 5'000'000;
  const auto look = [&](V a, V b) {
    REQUIRE(watch.due(now));
    const V values[] = {a, b};
    watch.look(now, values, 30);
    CHECK_FALSE(watch.due(now + Watch::kEveryUs - 1));
    now += Watch::kEveryUs;
  };
  const V none = state(V::kAway);
  look(none, none);                                    // 0 ms
  look(number(3), {V::kRead, V::kNoOne, 1});           // 50: the first, where nothing stood before: a change
  look(number(3), {V::kRead, V::kNear, 81'100});       // 100
  watch.mark();
  look(number(3), {V::kRead, V::kNear, 81'100});       // 150: the second span
  look(number(0), {V::kRead, V::kNear, 81'100});       // 200: late by 50, for both spans
  look(none, state(V::kFailed));                       // 250
  look(number(0), {V::kRead, V::kNear, 81'100});       // 300: back as it was: no change
  look(number(1), {V::kRead, V::kNear, 81'100});       // 350: past the late time, the second span's alone
  CHECK(watch.moved(0) == 0b11);
  CHECK(watch.moved(1) == 0b01);
  CHECK(watch.moved(2) == 0);
  const lodestar::LayoutFound f = watch.found();
  CHECK(f.looks == 8);
  CHECK(f.looks_by == std::vector<std::uint32_t>{3, 5});
  CHECK(f.took_us == 240);
  CHECK(f.most_us == 30);
  const auto id = [](Fld x) { return static_cast<std::uint32_t>(roles::index(x)); };
  CHECK(f.rows == std::vector<std::uint32_t>{id(Fld::HudState), 0, V::kRead, 6, 2, 0, 0, 3, 0,  //
                                             id(Fld::BarHandle), 1, V::kRead, 6, 1, 1, 0, 2, 0});
  std::vector<std::uint32_t> first;
  for (std::size_t i = 0; i + 9 <= f.stands.size(); i += 9) {
    if (f.stands[i] == 0) first.insert(first.end(), f.stands.begin() + static_cast<std::ptrdiff_t>(i) + 1, f.stands.begin() + static_cast<std::ptrdiff_t>(i) + 9);
  }
  CHECK(first == std::vector<std::uint32_t>{0, 0, 0, 1, V::kAway, 0, 0, 0,        //
                                            0, 50, 150, 3, V::kRead, 0, 3, 0,     //
                                            1, 200, 200, 1, V::kRead, 0, 0, 0,    //
                                            1, 250, 250, 1, V::kAway, 0, 0, 0,    //
                                            1, 300, 300, 1, V::kRead, 0, 0, 0,    //
                                            1, 350, 350, 1, V::kRead, 0, 1, 0});
}

TEST_CASE("layout watch: a value where nothing stood is a change; the first of all, and the same one back, are none") {
  using Watch = lodestar::LayoutWatch;
  Watch watch({ask("talk_record.speaker"), ask("player_data.archetype"), ask("hud.hud_state")});
  std::uint64_t now = 1'000'000;
  const auto look = [&](V speaker, V archetype) {
    const V values[] = {speaker, archetype, number(3)};
    watch.look(now, values, 1);
    now += Watch::kEveryUs;
  };
  const V none = state(V::kAway), one = {V::kRead, V::kNear, 81'100};
  look(none, number(5));
  watch.mark();
  look(none, number(5));  // (a step's first look counts for the step before it too)
  look(one, number(5));   // the first talk's record comes, with its speaker
  watch.mark();
  look(none, none);      // it goes, and a save is loaded again
  look(none, number(5));
  watch.mark();
  look(none, none);      // and another save
  look(none, number(3));
  CHECK(watch.moved(0) == 0b0010);
  CHECK(watch.moved(1) == 0b1000);
  CHECK(watch.moved(2) == 0);
}

TEST_CASE("layout watch: a field that never rests has its share of stands, and the rest is counted") {
  using Watch = lodestar::LayoutWatch;
  Watch watch({ask("view.fov"), ask("hud.hud_state")});
  std::uint64_t now = 1'000'000;
  for (std::uint32_t i = 0; i < 2 * Watch::kStandsEach; ++i) {
    const V values[] = {{V::kRead, V::kFraction, i}, number(3)};
    watch.look(now, values, 1);
    now += Watch::kEveryUs;
  }
  for (std::uint32_t i = 0; i < 40; ++i) watch.mark();  // more marks than spans: the last span takes the rest
  const V values[] = {{V::kRead, V::kFraction, 5}, number(3)};
  watch.look(now, values, 1);
  const lodestar::LayoutFound f = watch.found();
  CHECK(f.stands.size() == 9 * (Watch::kStandsEach + 1));
  CHECK(f.rows[8] == Watch::kStandsEach + 1);
  CHECK(f.rows[9 + 8] == 0);
  CHECK(f.looks_by.size() == Watch::kSpans);
  CHECK(f.looks_by.back() == 1);
}

TEST_CASE("layout watch: whom the characters near name as who felled them, a row a state, and one that lives again") {
  using Watch = lodestar::LayoutWatch;
  Watch other({ask("character.dead")});
  CHECK_FALSE(other.wants_felled());
  const LayoutFelled alive{71, 81'100, 9'001, false, V::kNoOne, 0}, by_me{71, 81'100, 9'001, true, V::kSelf, 0};
  other.felled(1'000, std::array{alive});
  CHECK(other.found().felled_looks == 0);

  Watch watch({ask("character.dead"), ask("character.felled_by")});
  CHECK(watch.wants_felled());
  const LayoutFelled second{72, 81'200, 0, true, V::kNear, 81'100}, nameless{0, 81'300, 0, false, V::kNoOne, 0};
  std::uint64_t now = 9'000'000;
  for (const auto& ones : {std::vector{alive, second, nameless}, std::vector{alive}, std::vector{by_me, second},
                           std::vector{by_me}, std::vector<LayoutFelled>{}, std::vector{alive}}) {
    watch.felled(now, ones);
    now += 200'000;
  }
  const lodestar::LayoutFound f = watch.found();
  CHECK(f.felled_looks == 6);
  CHECK(f.felled_more == 0);
  CHECK(f.felled == std::vector<std::uint32_t>{1, 81'100, 9'001, 0, V::kNoOne, 0, 2, 0, 200,       //
                                               2, 81'200, 0, 1, V::kNear, 81'100, 2, 0, 400,       //
                                               1, 81'100, 9'001, 1, V::kSelf, 0, 2, 400, 600,      //
                                               1, 81'100, 9'001, 0, V::kNoOne, 0, 1, 1000, 1000});
  // The rows' cap: what finds none is counted.
  std::vector<LayoutFelled> many;
  for (std::uint64_t h = 100; h < 100 + Watch::kMaxFelled; ++h) many.push_back({h, 81'100, 0, false, V::kNoOne, 0});
  watch.felled(now, many);
  CHECK(watch.found().felled.size() == 9 * Watch::kMaxFelled);
  CHECK(watch.found().felled_more == 4);
}

TEST_CASE("leads: who rests and who has noticed the player, in a snapshot once confirmed, and for a job as the table has them") {
  for (const char* status : {"confirmed", "lead"}) {
    const bool sure = std::string_view(status) == "confirmed";
    CAPTURE(status);
    const std::string of = std::string(", group = \"world\", status = \"") + status + "\" }";
    Rig r({{"grip = { off = 0x18, ty = \"ptr\", group = \"combat\" }\n",
            "grip = { off = 0x18, ty = \"ptr\", group = \"combat\" }\nanimation = { off = 0x20, ty = \"ptr\"" + of + "\n"},
           {"[class.vitals]\n", "[class.animation]\ncopy_size = 0x20\nstatus = \"confirmed\"\nfields = { number = { off = 0x10, ty = \"i32\"" + of + " }\n\n[class.vitals]\n"},
           {"max_stamina = { off = 0x14, ty = \"i32\", group = \"world\" }\n",
            "max_stamina = { off = 0x14, ty = \"i32\", group = \"world\" }\nnoticed = { off = 0x18, ty = \"i32\"" + of + "\n"}},
          {}, sure ? LayoutMode::Release : LayoutMode::Dev);
    FakeWorld& w = r.w;
    const auto part = [&](std::uint64_t chr, std::uint64_t at) {
      return w.mem.get<std::uint64_t>(w.mem.get<std::uint64_t>(chr + 0x30) + at);
    };
    const auto handle = [&](std::size_t i) { return w.mem.get<std::uint64_t>(w.npcs[i] + 0x8); };
    auto s = std::make_unique<en::proto::WorldSnapshot>();
    const auto told = [&](std::size_t i) {
      const auto c = std::find_if(s->chars.begin(), s->chars.end(), [&](const auto& x) { return x.handle.raw == handle(i); });
      REQUIRE(c != s->chars.end());
      return std::pair{c->rests, c->noticed};
    };
    using Told = std::pair<std::optional<bool>, std::optional<bool>>;
    REQUIRE(w.npcs.size() >= 4);
    REQUIRE(r.backend->snapshot(r.gt, *s).has_value());
    CHECK(told(0) == Told{});  // no animation there, and a number of noticing that says nothing
    // One rests, one gets up and has noticed the player, one is dead, and one stands.
    const std::array<std::int32_t, 4> numbers = {703, 1703, 703, 800}, seen = {1, 2, 3, 0};
    for (std::size_t i = 0; i < numbers.size(); ++i) {
      const std::uint64_t held = w.mem.alloc(0x20);
      w.mem.put<std::int32_t>(held + 0x10, numbers[i]);
      w.mem.put<std::uint64_t>(w.mem.get<std::uint64_t>(w.npcs[i] + 0x30) + 0x20, held);
      w.mem.put<std::int32_t>(part(w.npcs[i], 0x0) + 0x18, seen[i]);
    }
    REQUIRE(r.backend->snapshot(r.gt, *s).has_value());
    CHECK(told(0) == (sure ? Told{true, false} : Told{}));
    CHECK(told(1) == (sure ? Told{false, true} : Told{}));
    CHECK(told(2) == Told{});
    CHECK(told(3) == (sure ? Told{false, std::nullopt} : Told{}));
    CHECK_FALSE(s->health.groups[static_cast<std::size_t>(en::proto::Group::World)].state == en::proto::GroupState::Tripped);
    // A job reads them of each one near, lead or not, and only where it asked.
    using WA = ErBackend::WorldAlone;
    const auto near_one = [&](const WA& a, std::size_t i) {
      const auto end = a.near_ones.begin() + a.near_one_n;
      const auto one = std::find_if(a.near_ones.begin(), end, [&](const WA::NearOne& x) { return x.handle == handle(i); });
      REQUIRE(one != end);
      return *one;
    };
    const WA quiet = r.backend->world_alone(r.gt, true);
    CHECK_FALSE(near_one(quiet, 0).animation.has_value());
    CHECK_FALSE(near_one(quiet, 0).noticed.has_value());
    r.backend->set_near_leads(true);
    const WA asked = r.backend->world_alone(r.gt, true);
    CHECK(near_one(asked, 0).animation == 703);
    CHECK(near_one(asked, 1).animation == 1703);
    CHECK(near_one(asked, 1).noticed == 2);
    CHECK(near_one(asked, 3).animation == 800);
    CHECK(near_one(asked, 3).noticed == 0);
  }
  CHECK(rests_in_a_pose(700));
  CHECK(rests_in_a_pose(799));
  CHECK_FALSE(rests_in_a_pose(699));
  CHECK_FALSE(rests_in_a_pose(800));
}

TEST_CASE("leads: who is loaded and not there, in a snapshot once confirmed, and for a job as the table has it") {
  const std::string before = "on_screen = { off = 0x21, ty = \"bit\", bit = 1, group = \"world\" }\n";
  for (const char* status : {"confirmed", "lead", ""}) {
    const bool sure = std::string_view(status) == "confirmed", placed = *status != '\0';
    CAPTURE(status);
    const std::string row = "switched_on = { off = 0x21, ty = \"bit\", bit = 3, group = \"world\", status = \"" +
                            std::string(status) + "\" }\n";
    Rig r({{before, before + (placed ? row : "")}}, {}, sure ? LayoutMode::Release : LayoutMode::Dev);
    FakeWorld& w = r.w;
    REQUIRE(w.npcs.size() >= 3);
    const auto flags = [&](std::size_t i, std::uint8_t set, std::uint8_t clear) {
      const std::uint64_t at = w.npcs[i] + 0x21;
      w.mem.put<std::uint8_t>(at, static_cast<std::uint8_t>((w.mem.get<std::uint8_t>(at) | set) & ~clear));
    };
    flags(0, 0x08, 0);     // there
    flags(1, 0x02, 0x08);  // on the screen by the other bit, and not there: a helper beside his sign
    flags(2, 0x20, 0x08);  // dead by both marks: nothing is said of it
    w.mem.put<std::int32_t>(w.mem.get<std::uint64_t>(w.mem.get<std::uint64_t>(w.npcs[2] + 0x30)), 0);
    auto s = std::make_unique<en::proto::WorldSnapshot>();
    REQUIRE(r.backend->snapshot(r.gt, *s).has_value());
    const auto off = [&](std::size_t i) {
      const std::uint64_t handle = w.mem.get<std::uint64_t>(w.npcs[i] + 0x8);
      const auto c = std::find_if(s->chars.begin(), s->chars.end(),
                                  [&](const auto& x) { return x.handle.raw == handle; });
      REQUIRE(c != s->chars.end());
      return c->off;
    };
    CHECK(off(0) == (sure ? std::optional(false) : std::nullopt));
    CHECK(off(1) == (sure ? std::optional(true) : std::nullopt));
    CHECK(off(2) == std::nullopt);
    r.backend->set_near_leads(true);
    w.mem.put<float>(w.near + 0x8, -1.0f);  // the first is the one at hand, and is asked all the same
    const ErBackend::WorldAlone alone = r.backend->world_alone(r.gt, true);
    REQUIRE(alone.near_one_n >= 3);
    for (std::size_t i = 0; i < 2; ++i) {
      const auto one = std::find_if(alone.near_ones.begin(), alone.near_ones.begin() + alone.near_one_n,
                                    [&](const auto& x) { return x.at == w.npcs[i]; });
      REQUIRE(one != alone.near_ones.begin() + alone.near_one_n);
      CHECK(one->switched_on == (placed ? std::optional(i == 0) : std::nullopt));
    }
  }
}

TEST_CASE("layout watch: who rests and who has noticed the player, a row a state of each one near") {
  using Watch = lodestar::LayoutWatch;
  const LayoutNearLead asleep{71, 40'500, 9'001, false, 703, 1}, up{71, 40'500, 9'001, false, 1703, 2},
      hits{71, 40'500, 9'001, false, 3000, 2}, dead{71, 40'500, 9'001, true, std::nullopt, 0},
      other{72, 43'110, 0, false, std::nullopt, 1, true}, away{72, 43'110, 0, false, std::nullopt, 1, false},
      nameless{0, 43'110, 0, false, 700, 1};
  Watch quiet({ask("character.felled_by")});
  CHECK_FALSE(quiet.wants_leads());
  quiet.leads(1'000, std::array{asleep});
  CHECK(quiet.found().leads_looks == 0);
  for (const char* field : {"animation.number", "vitals.noticed", "character.switched_on"}) {
    CHECK(Watch({ask(field)}).wants_leads());
  }

  Watch watch({ask("animation.number"), ask("vitals.noticed")});
  CHECK_FALSE(watch.wants_felled());
  std::uint64_t now = 9'000'000;
  for (const auto& ones : {std::vector{asleep, other, nameless}, std::vector{asleep}, std::vector{up, away},
                           std::vector{hits}, std::vector{dead}}) {
    watch.leads(now, ones);
    now += 200'000;
  }
  constexpr std::uint32_t kNone = 0xFFFF'FFFF;
  CHECK(watch.found().leads_looks == 5);
  const std::vector<std::uint32_t> rows = {1, 40'500, 9'001, 0, 703,   1, kNone, 2, 0,   200,  //
                                           2, 43'110, 0,     0, kNone, 1, 1,     1, 0,   0,    //
                                           1, 40'500, 9'001, 0, 0,     2, kNone, 2, 400, 600,  // (up, and in the fight)
                                           2, 43'110, 0,     0, kNone, 1, 0,     1, 400, 400,  // (switched off)
                                           1, 40'500, 9'001, 1, kNone, 0, kNone, 1, 800, 800};
  CHECK(watch.found().leads == rows);
  std::vector<LayoutNearLead> many;
  for (std::uint64_t h = 100; h < 100 + Watch::kMaxLeads; ++h) many.push_back({h, 43'110, 0, false, 700, 1});
  watch.leads(now, many);
  CHECK(watch.found().leads.size() == 10 * Watch::kMaxLeads);
  CHECK(watch.found().leads_more == 5);
}

// ---- The two stores of tables through EldenNet's own reader (package 52) ----

namespace {

// Ticks until both proofs are answered, 60 at the most.
StoreProofs proved(Rig& r) {
  StoreProofs p{{StoreProofs::kLater, 0, 0}, {StoreProofs::kLater, 0, 0}};
  for (int i = 0; i < 60 && (p.text.state == StoreProofs::kLater || p.params.state == StoreProofs::kLater); ++i) {
    p = r.backend->stores_proof(r.gt, p);
  }
  return p;
}

// Where the invented table's rows begin (fake_world.cpp's make_params), sixteen bytes each, the name's number first.
constexpr std::uint64_t kRows = 0x28 + 3 * 0x18;

}  // namespace

TEST_CASE("stores: the reader proves the two stores alone, and finds a name by its number and by a kind's row") {
  Rig r;
  CHECK(proved(r) == StoreProofs{{StoreProofs::kPassed, 0, 0}, {StoreProofs::kPassed, 0, 0}});
  CHECK(r.backend->number_name(r.gt, 7001) == StoreName{StoreName::kFound, 7001, 5, 11});  // "Odd Lantern"
  CHECK(r.backend->number_name(r.gt, 7101) == StoreName{StoreName::kFound, 7101, 1, 13});  // the second of the names' tables
  CHECK(r.backend->number_name(r.gt, 7002).state == StoreName::kNoText);  // in a group, with no string
  CHECK(r.backend->number_name(r.gt, 8001).state == StoreName::kNoText);  // a place's name is no character's
  CHECK(r.backend->number_name(r.gt, 0).state == StoreName::kNoNumber);
  CHECK(r.backend->number_name(r.gt, -1) == StoreName{StoreName::kNoNumber, -1, 0, 0});
  r.w.mem.put<std::int32_t>(r.w.param_block + kRows + 0x10, 7101);
  r.w.mem.put<std::int32_t>(r.w.param_block + kRows + 0x20, 0);
  CHECK(r.backend->kind_name(r.gt, 4000) == StoreName{StoreName::kNoText, 9000, 0, 0});
  CHECK(r.backend->kind_name(r.gt, 4100) == StoreName{StoreName::kFound, 7101, 1, 13});
  CHECK(r.backend->kind_name(r.gt, 4200).state == StoreName::kNoNumber);
  CHECK(r.backend->kind_name(r.gt, 4300).state == StoreName::kNoRow);
}

TEST_CASE("items: a name by kind and number, a weapon's level no part of it, and the leads never in the way") {
  Rig r;
  CHECK(proved(r).text.state == StoreProofs::kPassed);
  using K = en::proto::ItemKind;
  CHECK(r.backend->item_name(r.gt, K::Goods, 300) == StoreName{StoreName::kFound, 300, 2, 11});
  CHECK(r.backend->item_name(r.gt, K::Goods, 310) == StoreName{StoreName::kFound, 310, 3, 10});  // the second table's
  CHECK(r.backend->item_name(r.gt, K::Goods, 311).state == StoreName::kNoText);                  // in a group, no string
  CHECK(r.backend->item_name(r.gt, K::Goods, 1001000).state == StoreName::kNoText);              // a weapon's number
  CHECK(r.backend->item_name(r.gt, K::Weapon, 1001000) == StoreName{StoreName::kFound, 1001000, 4, 3});
  CHECK(r.backend->item_name(r.gt, K::Weapon, 1001025) == StoreName{StoreName::kFound, 1001000, 4, 3});
  CHECK(r.backend->item_name(r.gt, K::Armour, 300).state == StoreName::kNoField);  // the layout names no such tables
  CHECK(r.backend->item_name(r.gt, K::Goods, 0).state == StoreName::kNoNumber);
  // An item's table that is not in the form is left out alone: the characters' names go on.
  Rig odd;
  const std::uint64_t tables = odd.w.mem.get<std::uint64_t>(odd.w.text_list + 0x8);
  odd.w.mem.put<std::uint32_t>(odd.w.mem.get<std::uint64_t>(tables + 8 * 3) + 0xC, 0x7FFF'FFFF);
  CHECK(proved(odd).text == StoreProofs::One{StoreProofs::kPassed, static_cast<std::uint8_t>(TextMiss::Head), 3});
  CHECK(odd.backend->number_name(odd.gt, 7001).state == StoreName::kFound);
  CHECK(odd.backend->item_name(odd.gt, K::Goods, 300).state == StoreName::kFound);
  CHECK(odd.backend->item_name(odd.gt, K::Goods, 310).state == StoreName::kNoText);
}

TEST_CASE("gear: six places by the layout's own, the weapon in hand by the slot in use, and a job's look at all of them") {
  Rig r({{"len = 6, stride = 4, group = \"player\" }",
          "len = 10, stride = 4, group = \"player\" }\nleft_slot = { off = 0x70, ty = \"u32\", group = \"player\" }\n"
          "right_slot = { off = 0x74, ty = \"u32\", group = \"player\" }\n"
          "hold = { off = 0x78, ty = \"u32\", group = \"player\", enum = \"hold\" }"},
         {"[enum.body]", "[enum.hold]\nvalues = { 1 = \"OneEach\", 2 = \"LeftInBoth\", 3 = \"RightInBoth\" }\n[enum.body]"},
         {"right = [0]\nleft = [1]\narmour = [2, 3, 4, 5]",
          "left = [0, 2]\nright = [1, 3]\nammo = [8]\narmour = [4, 5, 6, 7]\ntalismans = [9]\nbare = [77, 5700]"}});
  FakeWorld& w = r.w;
  const std::uint64_t save = w.mem.get<std::uint64_t>(w.at("st_save_data"));
  const std::uint64_t sheet = w.mem.get<std::uint64_t>(save + 0x20);
  for (std::uint32_t i = 0; i < 10; ++i) w.mem.put<std::uint32_t>(sheet + 0x48 + 4 * i, 5000 + 100 * i);
  w.mem.put<std::uint32_t>(sheet + 0x48 + 4 * 6, 0xFFFF'FFFF);  // nothing on the arms
  w.mem.put<std::uint32_t>(sheet + 0x70, 1);
  w.mem.put<std::uint32_t>(sheet + 0x74, 0);
  auto s = std::make_unique<en::proto::WorldSnapshot>();
  REQUIRE(r.backend->snapshot(r.gt, *s).has_value());
  REQUIRE(s->player.has_value());
  using H = en::proto::Hold;
  CHECK(s->player->gear == en::proto::Gear{5100, 5200, 5400, 5500, 0, 0, H::Unknown});  // (the legs' number is that of bare legs)
  // How the weapons are held, by the layout's own table; a value it does not name is not known, and no fault.
  for (const auto& [raw, hold] : {std::pair{1u, H::OneEach}, {3u, H::RightInBoth}, {2u, H::LeftInBoth}, {4u, H::Unknown}, {1u, H::OneEach}}) {
    w.mem.put<std::uint32_t>(sheet + 0x78, raw);
    REQUIRE(r.backend->snapshot(r.gt, *s).has_value());
    CHECK(s->player->gear == en::proto::Gear{5100, 5200, 5400, 5500, 0, 0, hold});
  }
  const GearSeen seen = r.backend->gear_look(r.gt);
  CHECK(seen.sheet == sheet);
  REQUIRE(seen.n == 10);
  using K = en::proto::ItemKind;
  const auto is = [&](std::size_t i, std::uint8_t place, K kind, bool held, std::uint32_t number) {
    const GearSeen::One& one = seen.ones[i];
    return one.place == place && one.kind == kind && one.held == held && one.number == number;
  };
  CHECK((is(0, 0, K::Weapon, false, 5000) && is(1, 2, K::Weapon, true, 5200)));
  CHECK((is(2, 1, K::Weapon, true, 5100) && is(3, 3, K::Weapon, false, 5300)));
  CHECK((is(4, 8, K::Weapon, false, 5800) && is(5, 4, K::Armour, false, 5400) && is(7, 6, K::Armour, false, 0)));
  CHECK((is(8, 7, K::Armour, false, 5700) && is(9, 9, K::Talisman, false, 5900)));  // the look tells a bare place's too
  // A slot past the hand's own names no weapon; and the job's list of goods, its empty entries left out.
  w.mem.put<std::uint32_t>(sheet + 0x70, 3);
  REQUIRE(r.backend->snapshot(r.gt, *s).has_value());
  CHECK(s->player->gear.left_weapon == 0);
  CHECK(s->player->gear.right_weapon == 5100);
  const std::uint64_t held = w.mem.alloc(0x100);
  w.mem.put<std::uint32_t>(held + 0x10, 0x4000'012C);
  w.mem.put<std::uint32_t>(held + 0x14, 7);
  w.mem.put<std::uint32_t>(held + 0x40, 0xFFFF'FFFF);
  w.mem.put<std::uint32_t>(held + 0x58, 0x1000'0005);
  w.mem.put<std::uint32_t>(held + 0x5C, 1);
  std::vector<GoodsSeen> goods;
  CHECK(r.backend->goods_look(r.gt, held, {0x10, 24, 5}, goods));
  CHECK(goods == std::vector<GoodsSeen>{{0, 4, 300, 7}, {3, 1, 5, 1}});
  CHECK_FALSE(r.backend->goods_look(r.gt, 0, {0x10, 24, 5}, goods));
  CHECK(goods.empty());
  // A list behind a pointer, longer than one copy; and none where the pointer is none.
  const std::uint64_t bag = w.mem.alloc(24 * 2688);
  w.mem.put<std::uint64_t>(held + 0x80, bag);
  w.mem.put<std::uint32_t>(bag + 4, 0x4000'0300);
  w.mem.put<std::uint32_t>(bag + 8, 11);
  w.mem.put<std::uint32_t>(bag + 24 * 2687 + 4, 0x4000'0301);
  w.mem.put<std::uint32_t>(bag + 24 * 2687 + 8, 6);
  CHECK(r.backend->goods_look(r.gt, held, {4, 24, 2688, 0x80}, goods));
  CHECK(goods == std::vector<GoodsSeen>{{0, 4, 0x300, 11}, {2687, 4, 0x301, 6}});
  for (const std::uint64_t no : {std::uint64_t{0}, std::uint64_t{0x400}, bag + 4}) {
    w.mem.put<std::uint64_t>(held + 0x80, no);
    CHECK_FALSE(r.backend->goods_look(r.gt, held, {4, 24, 2688, 0x80}, goods));
    CHECK(goods.empty());
  }
  // A layout that does not say which place is which gives no gear, and never a wrong one.
  Rig none({{"[gear]\nright = [0]\nleft = [1]\narmour = [2, 3, 4, 5]\n", ""}});
  REQUIRE(none.backend->snapshot(none.gt, *s).has_value());
  REQUIRE(s->player.has_value());
  CHECK(s->player->gear == en::proto::Gear{});
  CHECK(none.backend->gear_look(none.gt).n == 0);
}

TEST_CASE("bag: what the player carries is read whole by the layout, with what is worn, and never a part of it as all") {
  const std::vector<std::pair<std::string, std::string>> with{{"[class.item_id]\n", R"([class.bag]
copy_size = 0xA8
status = "confirmed"
[class.bag.fields]
worn = { off = 0x80, ty = "array", elem = "item_id", len = 4, stride = 4, group = "player" }
rooms = { off = 0x94, ty = "u32", group = "player" }
rows = { off = 0x98, ty = "ptr", group = "player" }
used = { off = 0xA0, ty = "u32", group = "player" }
[class.bag_row]
stride = 0x18
status = "confirmed"
[class.bag_row.fields]
handle = { off = 0x0, ty = "u32", group = "player" }
thing = { off = 0x4, ty = "u32", group = "player" }
many = { off = 0x8, ty = "u32", group = "player" }
[class.item_id]
)"}};
  Rig r(with);
  FakeWorld& w = r.w;
  constexpr std::uint32_t kRooms = 400, kStep = 0x18;  // three copies' worth
  const std::uint64_t save = w.mem.get<std::uint64_t>(w.at("st_save_data"));
  const std::uint64_t sheet = w.mem.alloc(0x200), rows = w.mem.alloc(std::size_t{kRooms} * kStep + 4);
  w.mem.put<std::uint64_t>(save + 0x20, sheet);
  const auto row = [&](std::uint32_t at, std::uint32_t handle, std::uint32_t thing, std::uint32_t many) {
    w.mem.put<std::uint32_t>(rows + std::uint64_t{at} * kStep, handle);
    w.mem.put<std::uint32_t>(rows + std::uint64_t{at} * kStep + 4, thing);
    w.mem.put<std::uint32_t>(rows + std::uint64_t{at} * kStep + 8, many);
  };
  row(0, 0xB000'012C, 0x4000'012C, 7);
  row(1, 0, 0xFFFF'FFFF, 0);              // a row given up again
  row(2, 0x8080'0011, 1'000'003, 1);      // two of one weapon, one with an upgrade less; the second is in a hand's slot
  row(170, 0x8080'0012, 1'000'002, 1);    // in the second copy
  row(399, 0x9080'0013, 0x1000'0384, 1);  // the last there is room for
  w.mem.put<std::uint32_t>(sheet + 0x80, 0x8080'0012);
  w.mem.put<std::uint32_t>(sheet + 0x84, 0xFFFF'FFFF);
  w.mem.put<std::uint32_t>(sheet + 0x8C, 0x8080'0099);  // the list has no such row
  w.mem.put<std::uint32_t>(sheet + 0x94, kRooms);
  w.mem.put<std::uint64_t>(sheet + 0x98, rows);
  w.mem.put<std::uint32_t>(sheet + 0xA0, 4);
  BagSeen seen;
  const std::vector<BagThing> all{{0, 0xB000'012C, 0x4000'012C, 7, false}, {2, 0x8080'0011, 1'000'003, 1, false},
                                  {170, 0x8080'0012, 1'000'002, 1, true}, {399, 0x9080'0013, 0x1000'0384, 1, false}};
  REQUIRE(r.backend->bag_look(r.gt, seen));
  CHECK((seen.things == all && seen.used == 4 && seen.whole && seen.worn_known));
  // A list with one more or one fewer than the game counts is told, and not called whole.
  for (const std::uint32_t used : {3u, 5u}) {
    w.mem.put<std::uint32_t>(sheet + 0xA0, used);
    REQUIRE(r.backend->bag_look(r.gt, seen));
    CHECK((seen.things == all && seen.used == used && !seen.whole));
  }
  w.mem.put<std::uint32_t>(sheet + 0xA0, 4);
  // Numbers that no such list has, and a list that can't be read: nothing, and what was read before is gone.
  const auto none = [&] {
    CHECK_FALSE(r.backend->bag_look(r.gt, seen));
    CHECK((seen.things.empty() && !seen.whole));
    w.mem.put<std::uint32_t>(sheet + 0x94, kRooms);
    w.mem.put<std::uint64_t>(sheet + 0x98, rows);
    w.mem.put<std::uint32_t>(sheet + 0xA0, 4);
    REQUIRE(r.backend->bag_look(r.gt, seen));
    CHECK((seen.things == all && seen.whole));
  };
  for (const std::uint32_t rooms : {0u, 3u, 600u, BagSeen::kMost + 1, 0xFFFF'FFFFu}) {  // (600: the last of them can't be read)
    INFO("rooms := ", rooms);
    w.mem.put<std::uint32_t>(sheet + 0x94, rooms);
    none();
  }
  for (const std::uint64_t at : {std::uint64_t{0}, std::uint64_t{0x400}, rows + 4, std::uint64_t{1} << 48, rows + 8}) {
    INFO("rows := ", at);  // (the last one: its end lies past what can be read)
    w.mem.put<std::uint64_t>(sheet + 0x98, at);
    none();
  }
  w.mem.put<std::uint32_t>(sheet + 0x94, 0);  // no room at all, and nothing in use
  w.mem.put<std::uint32_t>(sheet + 0xA0, 0);
  none();
  // No player in the world: the sheet is the title's own, and nobody's.
  const std::uint64_t chars = w.mem.get<std::uint64_t>(w.at("st_characters")), player = w.mem.get<std::uint64_t>(chars + 0x10);
  w.mem.put<std::uint64_t>(chars + 0x10, 0);
  CHECK_FALSE(r.backend->bag_look(r.gt, seen));
  CHECK(seen.things.empty());
  w.mem.put<std::uint64_t>(chars + 0x10, player);
  CHECK(r.backend->bag_look(r.gt, seen));
  // A layout without the handles of what is worn says so, and one without the list reads nothing.
  auto less = with;
  less[0].second.replace(less[0].second.find("worn = "), less[0].second.find("rooms = ") - less[0].second.find("worn = "), "");
  Rig bare(less);
  bare.w.mem.put<std::uint64_t>(bare.w.mem.get<std::uint64_t>(bare.w.at("st_save_data")) + 0x20, [&] {
    const std::uint64_t other = bare.w.mem.alloc(0x200), list = bare.w.mem.alloc(kStep);
    bare.w.mem.put<std::uint32_t>(list + 4, 300);
    bare.w.mem.put<std::uint32_t>(other + 0x94, 1);
    bare.w.mem.put<std::uint64_t>(other + 0x98, list);
    bare.w.mem.put<std::uint32_t>(other + 0xA0, 1);
    return other;
  }());
  REQUIRE(bare.backend->bag_look(bare.gt, seen));
  CHECK((seen.whole && !seen.worn_known && seen.things == std::vector<BagThing>{{0, 0, 300, 0, false}}));
  Rig without;
  CHECK_FALSE(without.backend->bag_look(without.gt, seen));
}

TEST_CASE("stores: a store that is not as the layout says is refused with its reason, and the other goes on") {
  {
    Rig r;
    r.w.mem.put<std::uint32_t>(r.w.text_block + 0xC, 0x7FFF'FFFF);
    CHECK(proved(r) == StoreProofs{{StoreProofs::kFailed, static_cast<std::uint8_t>(TextMiss::Head), 5}, {StoreProofs::kPassed, 0, 0}});
  }
  {
    // An expansion's table alone: left out and told, and the names of the game's own are found.
    Rig r;
    const std::uint64_t other = r.w.mem.get<std::uint64_t>(r.w.mem.get<std::uint64_t>(r.w.text_list + 0x8) + 8 * 1);
    r.w.mem.put<std::uint64_t>(other + 0x38, r.w.text_block);
    CHECK(proved(r) == StoreProofs{{StoreProofs::kPassed, static_cast<std::uint8_t>(TextMiss::Strings), 1}, {StoreProofs::kPassed, 0, 0}});
    CHECK(r.backend->number_name(r.gt, 7001).state == StoreName::kFound);
    CHECK(r.backend->number_name(r.gt, 7101).state == StoreName::kNoText);
  }
  {
    Rig r;
    r.w.mem.put<std::uint64_t>(r.w.param_block + 0x8, 0);
    CHECK(proved(r) == StoreProofs{{StoreProofs::kPassed, 0, 0}, {StoreProofs::kFailed, static_cast<std::uint8_t>(ParamMiss::Type), 0}});
    CHECK(r.backend->kind_name(r.gt, 4000).state == StoreName::kLater);  // nothing is looked up in it
  }
  {
    // A store that is not there yet is no miss: it is proved once it comes.
    Rig r;
    const std::uint64_t list = r.w.mem.get<std::uint64_t>(r.w.text_list + 0x8);
    r.w.mem.put<std::uint64_t>(r.w.text_list + 0x8, 0);
    StoreProofs p = proved(r);
    CHECK(p == StoreProofs{{StoreProofs::kLater, 0, 0}, {StoreProofs::kPassed, 0, 0}});
    r.w.mem.put<std::uint64_t>(r.w.text_list + 0x8, list);
    CHECK(r.backend->stores_proof(r.gt, p).text.state == StoreProofs::kPassed);
  }
}

TEST_CASE("stores: what the build's table does not place is told so, field by field") {
  Rig fields({{"name_id = { off = 0x0, ty = \"i32\" }, ", ""}});
  CHECK(proved(fields).params.state == StoreProofs::kPassed);
  CHECK(fields.backend->kind_name(fields.gt, 4000).state == StoreName::kNoField);
  CHECK(fields.backend->number_name(fields.gt, 7001).state == StoreName::kFound);
}

TEST_CASE("stores watch: names wait for the proofs, are answered once each, and the report's rows say all of it") {
  lodestar::StoresWatch w;
  w.want_kind(4100);
  w.want_kind(4100);
  w.want_kind(0);
  w.want_bar(7001, 4000);
  w.want_bar(7001, 4000);
  w.want_bar(7002, 4000);
  CHECK(w.due(1));
  CHECK_FALSE(w.next().has_value());
  w.ticked(1, {{StoreProofs::kPassed, 0, 0}, {StoreProofs::kLater, 0, 0}});
  CHECK_FALSE(w.due(2));
  CHECK(w.due(1 + lodestar::StoresWatch::kEveryUs));
  auto next = w.next();
  REQUIRE(next.has_value());  // a bar's number needs the text alone
  CHECK((next->bar && next->number == 7001 && next->kind == 4000));
  w.answer(next->row, {StoreName::kFound, 7001, 5, 11});
  next = w.next();
  REQUIRE(next.has_value());
  CHECK(next->number == 7002);
  w.answer(next->row, {});  // not this tick
  CHECK(w.next()->number == 7002);
  w.answer(next->row, {StoreName::kNoText, 7002, 0, 0});
  CHECK_FALSE(w.next().has_value());
  w.ticked(100'000, {{StoreProofs::kPassed, 0, 0}, {StoreProofs::kFailed, 3, 0}});
  CHECK_FALSE(w.due(1'000'000));  // nothing more can be answered
  const lodestar::StoresFound f = w.found();
  CHECK(f.ticks == 2);
  CHECK(f.proofs == std::vector<std::uint32_t>{2, 0, 0, 3, 3, 0});
  CHECK(f.names == std::vector<std::uint32_t>{1, 4100, 0, 0, 0, 0, 0,  //
                                              2, 4000, 5, 7001, 5, 11, 1,  //
                                              2, 4000, 4, 7002, 0, 0, 2});
  for (std::uint32_t i = 0; i < lodestar::StoresWatch::kMaxNames; ++i) w.want_kind(10'000 + i);
  CHECK(w.found().names_more == 3);
}

TEST_CASE("stores watch: the gear at each press and change, the goods at each press, and their names once each") {
  lodestar::StoresWatch w;
  using K = en::proto::ItemKind;
  GearSeen gear;
  w.gear(0, gear);  // no sheet: nothing is kept
  gear.sheet = 0x1000;
  gear.ones[0] = {1, K::Weapon, true, 1001003};
  gear.ones[1] = {12, K::Armour, false, 0};
  gear.n = 2;
  w.gear(0, gear);
  w.gear(0, gear);
  gear.ones[0].number = 1001004;  // another level: a change, and the same name
  w.gear(0, gear);
  w.gear(1, gear);
  const std::vector<GoodsSeen> goods{{0, 4, 300, 7}, {3, 1, 5, 1}};
  w.goods(0, goods);
  w.goods(0, goods);
  w.goods(1, goods);
  w.ticked(1, {{StoreProofs::kPassed, 0, 0}, {StoreProofs::kLater, 0, 0}});
  auto next = w.next();
  REQUIRE(next.has_value());
  CHECK((next->item && next->kind == 1 && next->number == 1001000));
  w.answer(next->row, {StoreName::kFound, 1001000, 4, 3});
  next = w.next();
  REQUIRE(next.has_value());
  CHECK((next->item && next->kind == 0 && next->number == 300));
  w.answer(next->row, {StoreName::kFound, 300, 2, 11});
  CHECK_FALSE(w.next().has_value());
  const lodestar::StoresFound f = w.found();
  CHECK(f.names == std::vector<std::uint32_t>{3, 1, 5, 1001000, 4, 3, 1, 3, 0, 5, 300, 2, 11, 1});
  CHECK(f.gear == std::vector<std::uint32_t>{0, 1, 1, 1, 1001003, 0, 12, 2, 0, 0,  //
                                             0, 1, 1, 1, 1001004, 0, 12, 2, 0, 0,  //
                                             1, 1, 1, 1, 1001004, 1, 12, 2, 0, 0});
  CHECK(f.goods == std::vector<std::uint32_t>{0, 0, 4, 300, 7});
  CHECK((f.gear_looks == 4 && f.goods_looks == 3 && f.items_more == 0));
}

TEST_CASE("place look: a round's own look tells the place, or why there is none, and its name's length alone") {
  WorldOptions o;
  o.place_rows = true;
  Rig r({}, o);
  constexpr std::uint32_t kHere = 0x3C2A2400;
  const std::array<FakeWorld::Spot, 3> points{{{1234010, kHere, {30, 0, 0}, 8001}, {1234011, kHere, {90, 0, 0}, 502}, {0, kHere, {}, 503}}};
  const std::array<FakeWorld::Spot, 2> graces{{{1234020, kHere, {5, 0, 0}, 601, 701}, {5000020, kHere, {8, 0, 0}, 602, 702}}};
  r.w.put_table(5, r.w.make_spots(points, "SPOT_ROWS_ST"));
  r.w.put_table(6, r.w.make_spots(graces, "REST_ROWS_ST"));
  CHECK(r.backend->place_look(r.gt).state == PlaceSeen::kNowhere);  // no map's number yet
  r.w.stand(kHere, {0, 0, 0});
  PlaceSeen seen;
  for (int i = 0; i < 8 && seen.state <= PlaceSeen::kLater; ++i) seen = r.backend->place_look(r.gt);
  CHECK(seen.state == PlaceSeen::kNone);
  CHECK(seen.name.number == 0);
  CHECK(seen.area == 701);
  CHECK(seen.area_decimetres == 50);
  r.w.set_flag(5000020, true);
  seen = r.backend->place_look(r.gt);
  CHECK(seen.state == PlaceSeen::kFound);
  CHECK(seen.grace);
  CHECK(seen.decimetres == 80);
  CHECK(seen.name.number == 602);
  for (int i = 0; i < 60 && seen.name.state == StoreName::kLater; ++i) seen = r.backend->place_look(r.gt);
  CHECK(seen.name.state == StoreName::kNoText);  // the invented table of places' names has no such number
  // A found point comes first, though it lies farther off; its name is in the table of places' names.
  r.w.set_flag(1234010, true);
  seen = r.backend->place_look(r.gt);
  CHECK_FALSE(seen.grace);
  CHECK(seen.decimetres == 300);
  CHECK(seen.name.state == StoreName::kFound);
  CHECK(seen.name.table == 6);
  CHECK(seen.name.units > 0);
  // A build whose table has no such rows says so.
  Rig plain;
  CHECK(plain.backend->place_look(plain.gt).state == PlaceSeen::kUnplaced);
}

TEST_CASE("stores watch: the goods whole once, then at a press what changed, and whether an item is fewer") {
  lodestar::StoresWatch w;
  std::vector<GoodsSeen> bag{{0, 4, 500, 11}, {2, 0, 1000, 1}, {3, 4, 501, 6}, {9, 4, 502, 1}};
  CHECK_FALSE(w.goods(0, bag));
  CHECK_FALSE(w.goods(1, bag));  // a press, and nothing changed
  bag[0].count = 10;
  CHECK(w.goods(1, bag));        // between two presses: said at once, kept at the next
  CHECK_FALSE(w.goods(1, bag));
  CHECK_FALSE(w.goods(2, bag));
  bag[2].count = 7;              // one more, and one of another kind gone: neither is an item fewer
  bag.erase(bag.begin() + 1);
  CHECK_FALSE(w.goods(2, bag));
  bag.pop_back();                // the last of an item
  bag.push_back({12, 4, 503, 2});
  CHECK(w.goods(3, bag));
  bag[0].number = 504;           // another item in its place, and fewer of it: no use of the first
  bag[0].count = 1;
  CHECK_FALSE(w.goods(4, bag));
  const auto f = w.found();
  CHECK(f.goods == std::vector<std::uint32_t>{0, 0, 4, 500, 11, 0, 3, 4, 501, 6, 0, 9, 4, 502, 1,  //
                                              2, 0, 4, 500, 10,                                    //
                                              3, 3, 4, 501, 7, 3, 9, 0, 0, 0, 3, 12, 4, 503, 2,    //
                                              4, 0, 4, 504, 1});
  CHECK(f.goods_entries == std::array<std::uint32_t, 3>{3, 3, 12});
  CHECK(f.goods_looks == 8);
  CHECK(f.items_more == 0);
}

TEST_CASE("place watch: a stand by each press and each change, a late name put to its own, and the room counted") {
  using Watch = lodestar::StoresWatch;
  Watch w;
  CHECK(w.place_due(1'000'000, 0));
  PlaceSeen none;
  none.state = PlaceSeen::kNone;
  none.area = 701;
  none.area_decimetres = 990;
  w.place(1'000'000, 0, none);
  CHECK_FALSE(w.place_due(1'400'000, 0));
  CHECK(w.place_due(1'400'000, 1));  // a press is looked at at once
  CHECK(w.place_due(1'500'000, 0));
  none.area_decimetres = 500;  // (a walk: the first look's distances stay)
  w.place(1'500'000, 0, none);
  PlaceSeen point = none;
  point.state = PlaceSeen::kFound;
  point.decimetres = 123;
  point.name.number = 501;
  w.place(1'600'000, 1, point);
  point.name = {StoreName::kFound, 501, 6, 14};
  point.decimetres = 60;
  w.place(2'100'000, 1, point);
  point.grace = true;
  w.place(2'200'000, 2, point);
  const auto f = w.found();
  CHECK(f.places == std::vector<std::uint32_t>{0,    500,  0, 2, 3, 0, 0,   0, 0, 0,  0,   701, 990,  //
                                               600,  1100, 1, 2, 4, 1, 501, 5, 6, 14, 123, 701, 500,  //
                                               1200, 1200, 2, 1, 4, 2, 501, 5, 6, 14, 60,  701, 500});
  CHECK(f.places_more == 0);
  for (std::uint32_t k = 0; k < Watch::kMaxPlaces; ++k) w.place(3'000'000 + k, 3 + k, point);
  CHECK(w.found().places.size() == 13 * Watch::kMaxPlaces);
  CHECK(w.found().places_more == 3);
}
