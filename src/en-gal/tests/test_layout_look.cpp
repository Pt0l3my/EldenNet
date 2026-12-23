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
  explicit Rig(const std::vector<std::pair<std::string, std::string>>& changes = {}, const WorldOptions& world = {}) : w(world) {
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
    const bool own = spec.cls == roles::Cls::PlayerData || spec.cls == roles::Cls::SaveData || spec.cls == roles::Cls::ItemId;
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
