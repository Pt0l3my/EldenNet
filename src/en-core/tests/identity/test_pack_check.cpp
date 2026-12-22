// The identity pack's check (pack_check.hpp; NPC §2.6): a row whose live name id is another's binds no one, a row not
// answered yet is silent, and a pack that misses too often silences every persona. Invented ids.
#include <doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "../snapshots.hpp"
#include "en/core/pack_check.hpp"
#include "en/core/stubs.hpp"
#include "who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

using Pack = PackCheck::State;

// The rows' answers, as the snapshot brings them.
struct Live {
  NpcNames names;
  Live() { names.set_tables(NameTables{{7}, std::uint8_t{0}}); }
  // `name_id` 0: the game has no such row.
  void answer(const std::vector<std::pair<std::uint32_t, std::uint32_t>>& rows) {
    proto::WorldSnapshot s;
    for (const auto& [param, name_id] : rows) {
      names.want_row(param);
      proto::ParamRowInfo r;
      r.id = param;
      if (name_id != 0) (void)r.fields.try_push_back(proto::ParamField{0, name_id});
      REQUIRE(s.new_params.try_push_back(r));
    }
    std::vector<proto::GameCommand> out;
    names.step(s, 0, out);
  }
};

std::vector<CheckedRow> rows_of(int n) {
  std::vector<CheckedRow> rows;
  for (int i = 0; i < n; ++i) {
    const auto k = static_cast<std::uint32_t>(i);
    rows.push_back(CheckedRow{5000 + k, 900 + k, false});
  }
  return rows;
}

proto::Chr chr(std::uint32_t param, std::uint32_t entity = 0) {
  proto::Chr c;
  c.handle = proto::ChrHandle{0x9000 + param};
  c.param = param;
  c.entity = entity;
  c.model = 21500;
  return c;
}

}  // namespace

TEST_CASE("pack check: each row by its live name id; past a fifth of five or more, the whole pack") {
  const auto rows = rows_of(10);
  Live live;
  CHECK(check_pack({}, live.names).state == Pack::Unchecked);
  PackCheck c = check_pack(rows, live.names);
  CHECK(c.state == Pack::Checking);
  CHECK(c.held.size() == 10);
  // One missing, one another's, the rest right: 2 of 10 is a fifth, and not more.
  live.answer({{5000, 0}, {5001, 7}, {5002, 902}, {5003, 903}, {5004, 904}, {5005, 905}, {5006, 906}, {5007, 907},
               {5008, 908}});
  c = check_pack(rows, live.names);
  CHECK(c.state == Pack::Checking);
  CHECK(c.held == std::vector<std::uint32_t>{5009});
  CHECK(c.refused == std::vector<std::uint32_t>{5000, 5001});
  SUBCASE("the last is right") {
    live.answer({{5009, 909}});
    c = check_pack(rows, live.names);
    CHECK(c.state == Pack::Ok);
    CHECK(c.checked == 10);
    CHECK(c.missed == 2);
  }
  SUBCASE("the last is another's too") {
    live.answer({{5009, 7}});
    c = check_pack(rows, live.names);
    CHECK(c.state == Pack::Failed);
    CHECK(c.missed == 3);
  }
}

TEST_CASE("pack check: few rows never fail the pack, a character's count for themselves, no answer says nothing") {
  Live live;
  auto rows = rows_of(4);
  live.answer({{5000, 7}, {5001, 7}, {5002, 7}, {5003, 7}});
  PackCheck c = check_pack(rows, live.names);
  CHECK(c.state == Pack::Ok);
  CHECK(c.refused.size() == 4);
  // Six characters' rows beside them, all wrong: each refused, and still no pack that failed.
  for (std::uint32_t k = 0; k < 6; ++k) rows.push_back(CheckedRow{6000 + k, 800, true});
  live.answer({{6000, 7}, {6001, 7}, {6002, 7}, {6003, 7}, {6004, 7}, {6005, 7}});
  c = check_pack(rows, live.names);
  CHECK(c.state == Pack::Ok);
  CHECK(c.checked == 4);
  CHECK(c.refused.size() == 10);
  // Never answered: nothing is refused, and nothing was checked.
  Live off;
  const auto asked = rows_of(6);
  std::vector<proto::GameCommand> out;
  for (const CheckedRow& r : asked) off.names.want_row(r.param);
  for (Mono t = 0; t < 30000; t += 1000) off.names.step(proto::WorldSnapshot{}, t, out);
  c = check_pack(asked, off.names);
  CHECK(c.state == Pack::Unchecked);
  CHECK(c.refused.empty());
  CHECK(c.held.empty());
}

namespace {
constexpr const char* kIndex = R"toml(schema = 1
[[persona]]
id = "wren"
file = "personas/wren.toml"
npc_params = [
  { param = 4100, form = "default", expect_name_id = 700, verified = true },
  { param = 4101, form = "later", expect_name_id = 701, verified = true },
  { param = 4102, form = "hostile", verified = true },
]
entity_ids = [ { id = 77001, verified = true } ]
)toml";
constexpr const char* kWren = R"toml(id = "wren"
schema = 1
drafted = "hand"
review = "ci"
display_name_fallback = "Wren"
register = "colloquial"
pronouns = "she"
deflections = ["Not today.", "Ask the wind.", "That is mine to keep."]
[[stages]]
id = "base"
when = "true"
road = "You mend nets by the ford."
at = "limgrave"
state = "awake"
)toml";
}  // namespace

TEST_CASE("pack check: the index follows it, by row, by entity and as a whole") {
  const std::vector<ContentFile> files = {over("identity/personas.toml", kIndex), over("personas/wren.toml", kWren)};
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  IdentityIndex ix = IdentityIndex::build(*pack, Realm::Game);
  REQUIRE(ix.checks() == std::vector<CheckedRow>{{4100, 700, false}, {4101, 701, false}});
  PackCheck c;
  c.state = Pack::Checking;
  c.held = {4100};
  c.refused = {4101};
  ix.apply(c);
  CHECK(ix.silenced(chr(4100)));
  CHECK_FALSE(ix.resolve(chr(4100)).has_value());
  CHECK_FALSE(ix.resolve(chr(4100, 77001)).has_value());  // held, whatever else it has
  CHECK_FALSE(ix.silenced(chr(4101)));                      // someone else's row: whoever it is may be a card's
  CHECK_FALSE(ix.resolve(chr(4101)).has_value());
  REQUIRE(ix.resolve(chr(4101, 77001)).has_value());        // its entity still names it
  CHECK(ix.resolve(chr(4101, 77001))->path == Binding::Path::Entity);
  CHECK(ix.resolve(chr(4102)).has_value());                 // a row that names no id is not checked
  c.state = Pack::Ok;
  c.held.clear();
  ix.apply(c);
  CHECK(ix.resolve(chr(4100)).has_value());
  c.state = Pack::Failed;
  ix.apply(c);
  for (const proto::Chr& who : {chr(4100), chr(4102), chr(9999, 77001)}) {
    CHECK(ix.silenced(who));
    CHECK_FALSE(ix.resolve(who).has_value());
  }
  CHECK_FALSE(ix.silenced(chr(9999)));
}

TEST_CASE("pack check: no card speaks for a persona it silences") {
  // A row in a card's range (verified here alone) that is held as a persona's: the card is not asked.
  const std::string path = "archetypes/godrick_soldier.toml";
  Identity id = loaded(shipped_with({over(path, with_replaced(shipped_text(path), "verified = false, evidence = []",
                                                              "verified = true, evidence = [\"ci: the test's own\"]"))}),
                       Realm::Eval);
  REQUIRE(std::holds_alternative<Target::Card>(id.resolve_now(chr(43110005), Sighting{}, "").target.v));
  PackCheck held;
  held.state = Pack::Checking;
  held.held = {43110006};
  id.apply(held);
  CHECK(std::holds_alternative<Target::Card>(id.resolve_now(chr(43110005), Sighting{}, "").target.v));
  const Resolved r = id.resolve_now(chr(43110006), Sighting{}, "");
  CHECK(std::holds_alternative<Target::Unresolved>(r.target.v));
  CHECK_FALSE(r.may_speak);
}

TEST_CASE("pack check: the core holds the row, then speaks, or tells once that the data are another game's") {
  stubs::StubSpeech speech;
  Core core(speech.parts());
  std::vector<ContentFile> files = content_with_overrides();  // whose one persona's row names an id here
  for (ContentFile& f : files) {
    if (f.path != "identity/personas.toml" || f.origin != ContentOrigin::Override) continue;
    f.text = with_replaced(f.text, "expect_name_id = 0", "expect_name_id = 900");
  }
  REQUIRE(core.load_content(files, Realm::Eval).empty());
  const auto checks = core.directory().index().checks();
  REQUIRE_FALSE(checks.empty());
  core.set_name_tables(NameTables{{7}, std::uint8_t{0}});
  Mono t = 0;
  std::vector<std::uint32_t> asked;
  const auto feed = [&](CoreInput in) {
    const Outputs o = core.step(std::move(in), t);
    for (const proto::GameCommand& c : o.game) {
      if (const auto* p = std::get_if<proto::GameCommand::ResolveParams>(&c.payload)) {
        asked.insert(asked.end(), p->ids.begin(), p->ids.end());
      }
    }
    return o;
  };
  feed(test::in(test::data_ready()));
  feed(CoreInput{proto::NetHealth{true}});
  CHECK(asked.empty());  // nothing before a world
  feed(test::in(test::playthrough_ready()));
  bool held = false;
  for (int i = 0; i < 40; ++i) {
    t += 100;
    proto::WorldSnapshot s = test::world(t);
    for (const std::uint32_t id : asked) {
      proto::ParamRowInfo r;
      r.id = id;
      for (const CheckedRow& k : checks) {
        if (k.param == id) (void)r.fields.try_push_back(proto::ParamField{0, k.expect_name_id});
      }
      (void)s.new_params.try_push_back(r);
    }
    asked.clear();
    feed(test::in(s));
    held = held || core.pack_check().state == Pack::Checking;
  }
  CHECK(held);
  CHECK(core.pack_check().state == Pack::Ok);
  CHECK(core.pack_check().refused.empty());
  CHECK(core.directory().index().resolve(chr(checks.front().param)).has_value());
}
