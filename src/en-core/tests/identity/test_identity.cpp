// Identity (identity.hpp; NPC §2.1, §2.3, §3.2; O45): a character binds by its NpcParam row or its entity id, never by
// name; a test_only persona never resolves in the game's realm, whatever an override gives it; the active stage. All
// data is invented.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "en/core/core.hpp"
#include "en/core/identity.hpp"
#include "../snapshots.hpp"
#include "en/core/stubs.hpp"
#include "../test_files.hpp"
#include "who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

proto::Chr chr(std::uint32_t param, std::uint32_t entity = 0) {
  proto::Chr c;
  c.handle = proto::ChrHandle{0x9000 + param};
  c.param = param;
  c.entity = entity;
  return c;
}

ContentPack pack_from(std::vector<ContentFile> files) {
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  return std::move(*pack);
}

constexpr const char* kIndex = R"toml(schema = 1
[[persona]]
id = "wren"
file = "personas/wren.toml"
npc_params = [ { param = 4100, form = "default", verified = true }, { param = 4101, form = "summon" } ]
entity_ids = [ { id = 77001, verified = false } ]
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
[[stages]]
id = "rich"
when = "runes_held >= 2"
gist = "The Tarnished has done well."
[[stages]]
id = "hidden"
when = "flag('wren.left')"
gist = "Shows something of its own: inactive while its flag is unknown."
[[stages]]
id = "quiet"
when = "flag('wren.sulks')"
chat = "refuse"
)toml";

}  // namespace

TEST_CASE("a test_only persona never resolves in the game's realm, an override's binding included") {
  const ContentPack shipped = pack_from(builtin_content());
  CHECK_FALSE(IdentityIndex::build(shipped, Realm::Game).resolve(chr(81100)).has_value());
  const ContentPack bound = pack_from(content_with_overrides());
  const IdentityIndex game = IdentityIndex::build(bound, Realm::Game);
  CHECK(game.rows() == 0);
  CHECK_FALSE(game.resolve(chr(81100)).has_value());
  const IdentityIndex eval = IdentityIndex::build(bound, Realm::Eval);
  const auto b = eval.resolve(chr(81100));
  REQUIRE(b.has_value());
  CHECK(bound.personas[b->persona].id == "lantern_keeper");
  CHECK(b->path == Binding::Path::Param);
  CHECK(b->verified);
}

TEST_CASE("every shipped character's rows resolve to them alone, in either realm; a talk code resolves nobody") {
  const ContentPack shipped = pack_from(builtin_content());
  REQUIRE(shipped.persona("boc") != nullptr);
  REQUIRE(shipped.row("boc") != nullptr);
  CHECK(shipped.row("boc")->entity_ids.empty());
  for (const Realm realm : {Realm::Game, Realm::Eval}) {
    IdentityIndex ix = IdentityIndex::build(shipped, realm);
    std::size_t rows = 0;
    for (const PersonaRow& r : shipped.rows) {
      if (r.test_only) continue;
      const std::vector<PersonaStage>& stages = shipped.persona(r.id)->stages;
      for (const NpcParamRow& n : r.npc_params) {
        CAPTURE(n.param);
        ++rows;
        // A body the persona takes on later is no one's until that stage.
        const auto from =
            std::find_if(stages.begin(), stages.end(), [&](const PersonaStage& x) { return x.id == n.from_stage; });
        const std::size_t stage = n.from_stage.empty() ? 0 : static_cast<std::size_t>(from - stages.begin());
        ix.at_stages([](std::size_t) { return std::size_t{0}; });
        CHECK(ix.resolve(chr(n.param)).has_value() == (stage == 0));
        ix.at_stages([&](std::size_t) { return stage; });
        const auto b = ix.resolve(chr(n.param));
        REQUIRE(b.has_value());
        CHECK(shipped.personas[b->persona].id == r.id);
        CHECK(b->path == Binding::Path::Param);
      }
      // A name on a health bar binds whoever holds that bar, a body in no row included (WHY§1647, WHY§1661).
      for (const BarRow& n : r.bars) {
        CAPTURE(n.name_id);
        ++rows;
        const auto b = ix.resolve_bar(chr(1), static_cast<std::int32_t>(n.name_id));
        REQUIRE(b.has_value());
        CHECK(shipped.personas[b->persona].id == r.id);
        CHECK(b->path == Binding::Path::Bar);
      }
    }
    CHECK(ix.rows() == rows);  // no row under two characters
    ix.at_stages([](std::size_t) { return std::size_t{0}; });
    const auto kale = ix.resolve(chr(32000000));
    REQUIRE(kale.has_value());
    CHECK(shipped.personas[kale->persona].id == "kale");
    CHECK_FALSE(ix.resolve(chr(223)).has_value());  // Boc's talk code is metadata, never a row (ER04 §1)
    CHECK_FALSE(ix.resolve(chr(223, 223)).has_value());
  }
}

TEST_CASE("a character binds by its row, else by a non-zero entity id; nothing else binds") {
  const ContentPack pack = pack_from({ContentFile{"identity/personas.toml", kIndex, ContentOrigin::Shipped},
                                      ContentFile{"personas/wren.toml", kWren, ContentOrigin::Shipped}});
  const IdentityIndex ix = IdentityIndex::build(pack, Realm::Game);
  const auto by_row = ix.resolve(chr(4100));
  REQUIRE(by_row);
  CHECK(by_row->form == "default");
  const auto summon = ix.resolve(chr(4101));
  REQUIRE(summon);
  CHECK(summon->form == "summon");
  CHECK_FALSE(summon->verified);
  const auto by_entity = ix.resolve(chr(5555, 77001));  // an overhaul swapped the row, kept the placement
  REQUIRE(by_entity);
  CHECK(by_entity->path == Binding::Path::Entity);
  CHECK_FALSE(ix.resolve(chr(5555)).has_value());
  CHECK_FALSE(ix.resolve(chr(0, 0)).has_value());
  // Called to a fight, a persona is its summon form, whatever its row says (built-in rule (c)).
  for (proto::Chr called : {chr(4100), chr(5555, 77001)}) {
    called.kind = kChrTypeWhiteSummonNpc;
    REQUIRE(ix.resolve(called).has_value());
    CHECK(ix.resolve(called)->form == "summon");
  }
}

// A body for some of its stages alone (NPC §2.1; WHY§1193): what is no one's yet, or no more, is silent.
TEST_CASE("a row with stages is the persona's between them, and no one's outside") {
  const std::string index = R"toml(schema = 1
[[persona]]
id = "wren"
file = "personas/wren.toml"
npc_params = [
  { param = 4100, form = "default", until_stage = "hidden" },
  { param = 4101, form = "bound", from_stage = "rich", until_stage = "hidden" },
  { param = 4102, form = "later", from_stage = "hidden" },
  { param = 4103, form = "always" },
]
entity_ids = [ { id = 77001, verified = true } ]
)toml";
  const ContentFile wren{"personas/wren.toml", kWren, ContentOrigin::Shipped};
  const ContentPack pack = pack_from({ContentFile{"identity/personas.toml", index, ContentOrigin::Shipped}, wren});
  IdentityIndex ix = IdentityIndex::build(pack, Realm::Game);
  const auto theirs = [&] {
    std::string out;
    for (std::uint32_t row = 4100; row <= 4103; ++row) {
      const bool is = ix.resolve(chr(row)).has_value();
      CHECK(ix.silenced(chr(row)) != is);
      out += is ? 'y' : 'n';
    }
    return out;
  };
  const auto at = [](std::size_t stage) { return [stage](std::size_t) { return stage; }; };
  CHECK(theirs() == "ynny");  // before any stage is known: the first
  CHECK_FALSE(ix.resolve(chr(4101, 77001)).has_value());  // its entity does not make a body to come its own
  CHECK_FALSE(ix.at_stages(at(0)));
  CHECK(ix.at_stages(at(1)));
  CHECK(theirs() == "yyny");
  CHECK_FALSE(ix.at_stages(at(1)));
  CHECK(ix.at_stages(at(2)));
  CHECK(theirs() == "nnyy");
  CHECK_FALSE(ix.at_stages(at(3)));  // past both
  CHECK(ix.at_stages(at(0)));        // another playthrough
  CHECK(theirs() == "ynny");

  // A stage the persona does not have, and a row that is its own at none.
  for (const auto& [from, to, says] : std::vector<std::array<std::string, 3>>{
           {"from_stage = \"rich\", until", "from_stage = \"gone\", until", "row 4101 names no stage of its persona: \"gone\""},
           {"from_stage = \"rich\", until", "from_stage = \"hidden\", until", "row 4101 is the persona's at no stage"}}) {
    const auto bad = load_content(std::vector<ContentFile>{
        ContentFile{"identity/personas.toml", with_replaced(index, from, to), ContentOrigin::Shipped}, wren});
    REQUIRE_FALSE(bad.has_value());
    REQUIRE(bad.error().size() == 1);
    CHECK_MESSAGE(describe(bad.error()[0]).find(says) != std::string::npos, describe(bad.error()[0]));
  }
}

// How somebody is where this body of theirs is found, for the height of the words over their head (O257).
TEST_CASE("a row's pose goes with its binding, and only the five words are one") {
  const std::string index = R"toml(schema = 1
[[persona]]
id = "wren"
file = "personas/wren.toml"
npc_params = [
  { param = 4100, form = "default" },
  { param = 4101, form = "default", pose = "ground" },
  { param = 4102, form = "default", pose = "seat" },
  { param = 4103, form = "default", pose = "kneels" },
  { param = 4104, form = "default", pose = "lies" },
  { param = 4105, form = "default", pose = "free" },
]
)toml";
  const ContentFile wren{"personas/wren.toml", kWren, ContentOrigin::Shipped};
  const ContentPack pack = pack_from({ContentFile{"identity/personas.toml", index, ContentOrigin::Shipped}, wren});
  const IdentityIndex ix = IdentityIndex::build(pack, Realm::Game);
  const Pose poses[] = {Pose::Stands, Pose::Ground, Pose::Seat, Pose::Kneels, Pose::Lies, Pose::Free};
  for (std::uint32_t i = 0; i < 6; ++i) CHECK(ix.resolve(chr(4100 + i)).value().pose == poses[i]);

  const auto bad = load_content(std::vector<ContentFile>{
      ContentFile{"identity/personas.toml", with_replaced(index, "\"seat\"", "\"sits\""), ContentOrigin::Shipped}, wren});
  REQUIRE_FALSE(bad.has_value());
  REQUIRE(bad.error().size() == 1);
  CHECK(describe(bad.error()[0]).find("pose is ground, seat, kneels, lies or free") != std::string::npos);
}

TEST_CASE("the core tells how somebody is where they are found, and whoever fights, has died or was called stands") {
  stubs::StubSpeech speech;
  Core core(speech.parts());
  const proto::Chr sits = chr(32000010);  // the pilot by his fire
  CHECK(core.pose_of(sits) == Pose::Stands);  // before any content
  REQUIRE(core.load_content(builtin_content(), Realm::Game).empty());
  CHECK(core.pose_of(sits) == Pose::Ground);
  CHECK(core.pose_of(chr(32000020)) == Pose::Stands);  // another body of his, of which nothing is told
  CHECK(core.pose_of(chr(4711)) == Pose::Stands);      // no one of ours
  proto::Chr c = sits;
  c.dead = true;
  CHECK(core.pose_of(c) == Pose::Stands);
  c = sits;
  c.noticed = true;
  CHECK(core.pose_of(c) == Pose::Stands);
  c = sits;
  c.kind = proto::kChrTypeWhiteSummonNpc;
  CHECK(core.pose_of(c) == Pose::Stands);
}

TEST_CASE("the core follows a persona's stage to its next body, and back in another playthrough") {
  stubs::StubSpeech speech;
  Core core(speech.parts());
  std::vector<ContentFile> files = content_with_overrides();
  for (ContentFile& f : files) {
    if (f.path != "identity/personas.toml" || f.origin != ContentOrigin::Override) continue;
    f.text += R"toml(
[[persona]]
id = "wren"
file = "personas/wren.toml"
npc_params = [
  { param = 4100, form = "default", until_stage = "again" },
  { param = 4101, form = "later", from_stage = "again" },
]
)toml";
  }
  std::string wren = kWren;
  wren = wren.substr(0, wren.find("[[stages]]\nid = \"rich\"")) + "[[stages]]\nid = \"again\"\nwhen = \"journey >= 2\"\n";
  files.push_back(ContentFile{"personas/wren.toml", wren, ContentOrigin::Override});
  const auto problems = core.load_content(files, Realm::Eval);
  REQUIRE_MESSAGE(problems.empty(), describe(problems.front()));
  Mono t = 0;
  std::uint32_t watched = 0;
  const auto feed = [&](CoreInput in) {
    const Outputs o = core.step(std::move(in), t);
    for (const proto::GameCommand& c : o.game) {
      if (const auto* w = std::get_if<proto::GameCommand::SetWatchFlags>(&c.payload)) watched = w->version;
    }
  };
  feed(test::in(test::data_ready()));
  feed(test::in(test::playthrough_ready()));
  const auto live = [&](std::uint8_t ng) {
    for (int i = 0; i < 3; ++i) {
      t += 100;
      proto::WorldSnapshot s = test::world(t);
      REQUIRE(s.player.has_value());
      s.player->ng_lvl = ng;
      s.flags = proto::FlagFrame{};
      s.flags->watch_version = watched;
      feed(test::in(s));
    }
    const IdentityIndex& ix = core.directory().index();
    return std::pair{ix.resolve(chr(4100)).has_value(), ix.resolve(chr(4101)).has_value()};
  };
  CHECK(live(0) == std::pair{true, false});
  CHECK(live(1) == std::pair{false, true});
  CHECK(live(0) == std::pair{true, false});
}

TEST_CASE("the active stage: the last whose when holds; an unknown when hides, never reveals") {
  const ContentPack pack = pack_from({ContentFile{"identity/personas.toml", kIndex, ContentOrigin::Shipped},
                                      ContentFile{"personas/wren.toml", kWren, ContentOrigin::Shipped}});
  Predicates predicates;
  const Directory d = Directory::build(pack, Realm::Game, predicates);
  REQUIRE(d.size() == 1);
  CHECK(d.find("wren") == 0u);
  CHECK_FALSE(d.find("nobody").has_value());
  // `quiet` only restricts, so its unknown flag leaves it active: the persona refuses (an unverified flag may hide).
  PredicateFacts poor;
  poor.runes_held = 0;
  CHECK(d.active_stage(0, predicates, poor) == 3);
  CHECK(d.persona(0).chat_at(3) == ChatMode::Refuse);
  // `hidden` shows a gist of its own, so its unknown flag leaves it inactive; `rich` holds with two runes.
  CHECK_FALSE(d.persona(0).stages[3].shows);
  CHECK(d.persona(0).stages[2].shows);
}

TEST_CASE("a stage on the great runes (runes >= n) is Unknown to v0.1's predicates; one on the runes held holds") {
  // WHY§474: `runes >= n` is MEM §6.6's everywhere, read through the catalogue, which v0.1's predicates do not read.
  std::string two(kWren);
  two.replace(two.find("[[stages]]\nid = \"hidden\""), std::string::npos,
              "[[stages]]\nid = \"great\"\nwhen = \"runes >= 2\"\ngist = \"Shows something of its own.\"\n");
  const ContentPack pack = pack_from({ContentFile{"identity/personas.toml", kIndex, ContentOrigin::Shipped},
                                      ContentFile{"personas/wren.toml", two, ContentOrigin::Shipped}});
  Predicates predicates;
  const Directory d = Directory::build(pack, Realm::Game, predicates);
  REQUIRE(d.size() == 1);
  REQUIRE(d.persona(0).stages.size() == 3);
  PredicateFacts f;
  f.runes_held = 1;
  CHECK(d.active_stage(0, predicates, f) == 0);
  f.runes_held = 2;
  CHECK(d.active_stage(0, predicates, f) == 1);  // `rich`, on the runes held
  f.runes_held = 1'000'000;
  CHECK(d.active_stage(0, predicates, f) == 1);  // `great` is Unknown and shows a gist: it never shows
}
