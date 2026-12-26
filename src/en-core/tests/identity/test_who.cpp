// Who may speak (who.hpp; NPC §1.3, §2.3; O45, O162): resolution's order (persona > card > fallback > nothing), the
// fallback for every hostile soldier until S1 verifies a card's range, a verified range in the eval's realm alone,
// speech.toml over what resolved, the built-in rules (a) to (f), the slots and types, and the cache. Every character
// here is invented.
#include <doctest.h>

#include <string>
#include <vector>

#include "who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::uint32_t kGodrickRow = 43110100;   // inside the castle soldiers' lead range
constexpr std::uint32_t kTestPersonaRow = 81100;  // the test persona's row in the tests' own overrides

std::string_view card_id(const Identity& id, const Resolved& r) {
  const auto* c = std::get_if<Target::Card>(&r.target.v);
  return c != nullptr ? std::string_view(id.cards().cards[c->index].id) : std::string_view();
}

}  // namespace

TEST_CASE("O162: the castle soldiers the rounds met have their card in the game's realm; the next row over has not") {
  const Identity id = loaded(builtin_content());
  for (const std::uint32_t row : {43110010u, 43112010u, 43114010u}) {
    CAPTURE(row);
    const Resolved met = id.resolve_now(npc(1, row, kHostile), {}, "2.7.2.0-ww");
    CHECK(card_id(id, met) == "godrick_soldier");
    CHECK(met.path == IdPath::CardParam);
    CHECK(met.verified);
  }
  // Rows of the range that no round has met: the last of it, and one that holds a boss's place on a map.
  CHECK(card_id(id, id.resolve_now(npc(1, 43119999, kHostile), {}, "2.7.2.0-ww")) == "nameless_soldier");
  CHECK(card_id(id, id.resolve_now(npc(1, 43113906, kHostile), {}, "2.7.2.0-ww")) == "nameless_soldier");
}

TEST_CASE("O162: until S1 has met their row, a hostile soldier is the fallback card; a friendly one is no one") {
  const Identity id = loaded(builtin_content());
  const Resolved hostile = id.resolve_now(npc(1, kGodrickRow, kHostile), {}, "2.7.2.0-ww");
  CHECK(card_id(id, hostile) == "nameless_soldier");
  CHECK(hostile.path == IdPath::Fallback);
  CHECK_FALSE(hostile.verified);
  CHECK(hostile.perceivable);
  CHECK(hostile.may_speak);
  CHECK_FALSE(hostile.may_remember);  // never a card's (DESIGN §10.2)
  CHECK(hostile.slots.type == "card:nameless_soldier");
  CHECK(hostile.slots.kind == NpcKind::Humanoid);
  const Resolved friendly = id.resolve_now(npc(2, kGodrickRow, kFriendly), {}, "2.7.2.0-ww");
  CHECK(std::holds_alternative<Target::Unresolved>(friendly.target.v));
  CHECK_FALSE(friendly.perceivable);
  CHECK_FALSE(friendly.may_speak);
  CHECK(friendly.slots.type == "unknown");
  // The game's own soldiers have a model of their own, which no list of ours names: their row is in a card's range.
  const Resolved real = id.resolve_now(npc(4, kGodrickRow, kHostile, 4311), {}, "2.7.2.0-ww");
  CHECK(card_id(id, real) == "nameless_soldier");
  CHECK(real.path == IdPath::Fallback);
  CHECK_FALSE(real.verified);
  CHECK(std::holds_alternative<Target::Unresolved>(
      id.resolve_now(npc(5, kGodrickRow, kFriendly, 4311), {}, "2.7.2.0-ww").target.v));
  // One of the eight met since is the soldiers' own card, and a row of theirs nobody has met yet is not.
  const Resolved met = id.resolve_now(npc(6, 43112010, kHostile, 4311), {}, "2.7.2.0-ww");
  CHECK(card_id(id, met) == "godrick_soldier");
  CHECK(met.path == IdPath::CardParam);
  CHECK(met.verified);
  // A hostile character of a model that is not humanoid is no one either.
  const Resolved beast = id.resolve_now(npc(3, 12345678, kHostile, 4500), {}, "2.7.2.0-ww");
  CHECK(std::holds_alternative<Target::Unresolved>(beast.target.v));
}

TEST_CASE("a card's range verified by a ci: record resolves in the eval's realm alone") {
  const Identity eval = loaded(verified_godrick(), Realm::Eval);
  const Resolved r = eval.resolve_now(npc(1, kGodrickRow, kHostile), {}, "2.7.2.0-ww");
  CHECK(card_id(eval, r) == "godrick_soldier");
  CHECK(r.path == IdPath::CardRange);
  CHECK(r.verified);
  CHECK(r.slots.type == "card:godrick_soldier");
  // Friendly too: a card is a card on any team (it never barks, every trigger needing a hostile, DESIGN §6.5).
  CHECK(card_id(eval, eval.resolve_now(npc(2, kGodrickRow, kFriendly), {}, "")) == "godrick_soldier");
  const Identity game = loaded(verified_godrick(), Realm::Game);
  CHECK(card_id(game, game.resolve_now(npc(1, kGodrickRow, kHostile), {}, "")) == "nameless_soldier");
}

TEST_CASE("resolution's order: the persona's row, then a card, then the fallback, then no one") {
  // A persona's row never lies in a card's range (a load lint, NPC §2.2), so the order shows across characters.
  const auto files = verified_godrick();
  const Identity id = loaded(files, Realm::Eval);
  const Resolved p = id.resolve_now(npc(1, kTestPersonaRow, kHostile), {}, "");
  const auto* persona = std::get_if<Target::Persona>(&p.target.v);
  REQUIRE(persona != nullptr);
  CHECK(p.path == IdPath::Param);
  CHECK(p.perceivable);
  CHECK(p.may_speak);
  CHECK(p.may_remember);
  CHECK(p.slots.profile == "persona:lantern_keeper");
  CHECK(p.slots.kind == NpcKind::Named);
  // The same row in the game's realm is no persona (test_only, NPC §2.1); hostile and humanoid, it is the fallback.
  const Identity game = loaded(files, Realm::Game);
  CHECK(card_id(game, game.resolve_now(npc(1, kTestPersonaRow, kHostile), {}, "")) == "nameless_soldier");
  // The variant is the card's pick by entity id, else by handle: one placed soldier keeps its temperament.
  const Resolved a = id.resolve_now(npc(10, kGodrickRow, kHostile, 0, 777), {}, "");
  const Resolved b = id.resolve_now(npc(11, kGodrickRow, kHostile, 0, 777), {}, "");
  CHECK(std::get<Target::Card>(a.target.v).variant == std::get<Target::Card>(b.target.v).variant);
  CHECK(std::get<Target::Card>(a.target.v).variant == pick_variant(*id.cards().find("godrick_soldier"), 777));
}

TEST_CASE("speech.toml over what resolved: a silent family mutes a card inside it, a persona speaks only by its own") {
  const std::string family =
      "[[entry]]\nmatch = { range = [43110000, 43110199] }\nperceivable = true\n"
      "may_speak = false\nbrief = \"a quiet band\"\n";
  auto files = verified_godrick({over("identity/speech.toml", shipped_text("identity/speech.toml") + family)});
  const Identity id = loaded(files, Realm::Eval);
  const Resolved r = id.resolve_now(npc(1, kGodrickRow, kHostile), {}, "");
  CHECK(card_id(id, r) == "godrick_soldier");
  CHECK_FALSE(r.may_speak);
  CHECK(r.perceivable);
  // A troll: a family entry, unresolved; perceived, mute, typed by its family.
  const Resolved troll = id.resolve_now(npc(2, 46000100, kHostile, 4600), {}, "");
  CHECK(std::holds_alternative<Target::Unresolved>(troll.target.v));
  CHECK(troll.perceivable);
  CHECK_FALSE(troll.may_speak);
  CHECK(troll.brief == "a troll");
  CHECK(troll.slots.type == "creature:troll");
  CHECK(troll.slots.kind == NpcKind::Creature);
  // A nomadic merchant, by the first and the last of their rows: nothing to say.
  for (const std::uint32_t row : {32001110u, 32003010u}) {
    const Resolved m = id.resolve_now(npc(3, row, kFriendly), {}, "");
    CHECK(m.hint == Hint::NothingToSay);
    CHECK(m.slots.type == "merchant:nomadic");
    CHECK(m.brief == "a travelling merchant");
  }
  // One who reads fingers, the same.
  for (const std::uint32_t row : {21600000u, 21601010u, 21601066u, 21601099u}) {
    const Resolved m = id.resolve_now(npc(4, row, kFriendly), {}, "");
    CHECK(m.hint == Hint::NothingToSay);
    CHECK(m.slots.type == "folk:finger_reader");
    CHECK(m.brief == "an old finger reader");
  }
}

TEST_CASE("speech.toml as shipped: every shipped persona speaks and remembers by each of its rows, whatever its kind") {
  // The troll smith stood mute inside his family's range until his own entry came: no family may silence a person whom
  // we gave a voice. A summon's row speaks in a fight alone, and still speaks.
  const Identity id = loaded(builtin_content());
  std::size_t rows = 0;
  for (const PersonaRow& p : shipped_index(builtin_content())) {
    if (p.character) continue;  // a character speaks as its own file says
    for (const NpcParamRow& row : p.npc_params) {
      CAPTURE(p.id);
      CAPTURE(row.param);
      // Asked of the table itself: a row that binds from a later step of their story on resolves to nobody here.
      const SpeechEntry* e = id.speech().find(SpeechKey{p.id, row.form, row.param, 0});
      CHECK((e == nullptr || (e->perceivable && e->may_speak && e->may_remember)));
      ++rows;
    }
  }
  CHECK(rows > 40);
  const Resolved smith = id.resolve_now(npc(1, 46040000, kFriendly, 4604), {}, "2.7.2.0-ww");
  REQUIRE(std::holds_alternative<Target::Persona>(smith.target.v));
  CHECK(smith.perceivable);
  CHECK(smith.may_speak);
  CHECK(smith.may_remember);
}

TEST_CASE("built-in rules (a) and (c): a bar holder and a persona's summon row speak combat lines only") {
  const Identity id = loaded(verified_godrick(), Realm::Eval);
  Sighting bar;
  bar.bar_holder = true;
  bar.bar_name_id = 904100;
  const Resolved boss = id.resolve_now(npc(1, kGodrickRow, kHostile), bar, "");
  CHECK(card_id(id, boss) == "godrick_soldier");
  CHECK(boss.combat_only);
  CHECK(boss.rule == Rule::BossBar);
  CHECK(boss.slots.live == NpcKind::Boss);
  // An unresolved bar holder: mute by default, typed as a boss.
  const Resolved great = id.resolve_now(npc(2, 99000000, kHostile, 4800), bar, "");
  CHECK(std::holds_alternative<Target::Unresolved>(great.target.v));
  CHECK_FALSE(great.may_speak);
  CHECK(great.slots.type == "boss");
  CHECK(great.slots.kind == NpcKind::Boss);
  // A summoned NPC that is no persona (chr_type 19): inert until a character profile binds it.
  const Resolved summon = id.resolve_now(npc(3, 12000000, kFriendly, 0, 0, kChrTypeWhiteSummonNpc), {}, "");
  CHECK_FALSE(summon.may_speak);
  CHECK(summon.rule == Rule::Summon);
  CHECK(summon.slots.type == "summon:npc");
  // The same of one whose type stays an ordinary one, by the reader's word (round 53); without it, nothing of the kind.
  proto::Chr helper = npc(4, 12000000, kFriendly, 0, 0, 5);
  CHECK(id.resolve_now(helper, {}, "").rule != Rule::Summon);
  helper.called = true;
  const Resolved by_word = id.resolve_now(helper, {}, "");
  CHECK_FALSE(by_word.may_speak);
  CHECK(by_word.rule == Rule::Summon);
  CHECK(by_word.slots.type == "summon:npc");
}

TEST_CASE("built-in rules (b) and (d): invaders and spirit summons by S1's signal alone; the mount always") {
  const std::string record =
      "schema = 1\nbuild = \"ci\"\n[s1]\n"
      "invader = { verified = true, chr_type = [21], evidence = [\"ci: a fixture\"] }\n"
      "spirit_summon = { verified = true, chr_type = [22], evidence = [\"ci: a fixture\"] }\n";
  const Identity id = loaded(verified_godrick({over("checks/ci.toml", record)}), Realm::Eval);
  // Before S1's signal holds (another build: unknown), an invader resolves as any hostile humanoid does.
  CHECK(card_id(id, id.resolve_now(npc(1, 5000, kHostile, 0, 0, 21), {}, "2.7.2.0-ww")) == "nameless_soldier");
  const Resolved inv = id.resolve_now(npc(1, 5000, kHostile, 0, 0, 21), {}, "ci");
  CHECK_FALSE(inv.may_speak);
  CHECK(inv.rule == Rule::Invader);
  CHECK(inv.slots.live == NpcKind::Invader);
  // One with a persona of their own keeps their voice for the fight, and nothing else of it.
  const Resolved known = id.resolve_now(npc(5, 81100, kHostile, 0, 0, 21), {}, "ci");
  CHECK(known.may_speak);
  CHECK(known.combat_only);
  CHECK(known.may_remember);
  CHECK(known.rule == Rule::Invader);
  const Resolved spirit = id.resolve_now(npc(2, 5001, kFriendly, 3000, 0, 22), {}, "ci");
  CHECK(spirit.perceivable);
  CHECK_FALSE(spirit.may_speak);
  CHECK_FALSE(spirit.may_remember);
  CHECK(spirit.rule == Rule::SpiritOrMount);
  CHECK(spirit.slots.type == "summon:spirit");
  const Resolved mount = id.resolve_now(npc(3, 0, kFriendly, kMountModel), {}, "");
  CHECK(mount.perceivable);
  CHECK_FALSE(mount.may_speak);
  CHECK(mount.brief == "a ghostly horse");
  CHECK(mount.slots.type == "mount");
  // Rule (f): no character profile binds a spirit summon or the mount.
  CHECK_FALSE(id.may_bind_character(npc(3, 0, kFriendly, kMountModel), ""));
  CHECK_FALSE(id.may_bind_character(npc(2, 5001, kFriendly, 3000, 0, 22), "ci"));
  CHECK(id.may_bind_character(npc(2, 5001, kFriendly, 3000, 0, 22), "2.7.2.0-ww"));
  CHECK(id.may_bind_character(npc(4, kGodrickRow, kHostile), "ci"));
}

TEST_CASE("built-in rule (e): an unresolved friendly with a runtime name has nothing to say; none has a name yet") {
  const Identity id = loaded(builtin_content());
  CHECK(id.resolve_now(npc(1, 777000, kFriendly), {}, "").hint == Hint::None);
  Sighting named;
  named.has_name = true;
  const Resolved r = id.resolve_now(npc(1, 777000, kFriendly), named, "");
  CHECK(r.hint == Hint::NothingToSay);
  CHECK(r.rule == Rule::NothingToSay);
  CHECK_FALSE(r.perceivable);
  CHECK(id.resolve_now(npc(1, 777000, kHostile, 4000), named, "").hint == Hint::None);
}

TEST_CASE("the cache: one entry a handle, valid while its key holds, 256 kept, the least recently used replaced") {
  const Identity id = loaded(builtin_content());
  IdCache cache;
  const proto::Chr soldier = npc(1, kGodrickRow, kHostile);
  const Resolved first = id.resolve(soldier, {}, "", cache);
  CHECK(cache.size() == 1);
  CHECK(id.resolve(soldier, {}, "", cache) == first);
  CHECK(cache.size() == 1);
  // The hostile bit is in the key for a humanoid model: the same handle turned friendly resolves again.
  proto::Chr turned = soldier;
  turned.team = kFriendly;
  CHECK(std::holds_alternative<Target::Unresolved>(id.resolve(turned, {}, "", cache).target.v));
  CHECK(cache.size() == 1);
  // The bar is in the key: a bar binding holds only while the bar shows.
  Sighting bar;
  bar.bar_holder = true;
  CHECK(id.resolve(soldier, bar, "", cache).combat_only);
  CHECK_FALSE(id.resolve(soldier, {}, "", cache).combat_only);
  for (std::uint64_t h = 100; h < 100 + IdCache::kCapacity + 10; ++h)
    (void)id.resolve(npc(h, 5, kFriendly), {}, "", cache);
  CHECK(cache.size() == IdCache::kCapacity);
  cache.clear();
  CHECK(cache.size() == 0);
}

// ---- Character profiles (NPC §4.5; S13.2.e) ----

namespace {

std::vector<ContentFile> with_characters(std::vector<ContentFile> more = {}) {
  std::vector<ContentFile> files = content_with_overrides();
  for (ContentFile& f : files_under("tests/scenarios/talk/roster-overrides/", ContentOrigin::Override)) files.push_back(std::move(f));
  for (ContentFile& f : more) files.push_back(std::move(f));
  return files;
}

const std::string* profile_of(const ContentPack& pack, const Resolved& r) {
  const auto* p = std::get_if<Target::Persona>(&r.target.v);
  return p != nullptr ? &pack.personas.at(p->index).id : nullptr;
}

}  // namespace

TEST_CASE("NPC §2.3 step 2: a character binds by a verified row or entity id, after the personas, in its realm alone") {
  const auto files = with_characters();
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files, Realm::Eval);

  const Resolved r = id.resolve_now(npc(1, 99000200, kFriendly), {}, {});
  REQUIRE(profile_of(pack, r) != nullptr);
  CHECK(*profile_of(pack, r) == "test_glassblower");
  CHECK(std::get<Target::Persona>(r.target.v).character);
  CHECK(r.path == IdPath::CharParam);
  CHECK(r.verified);
  CHECK(r.perceivable);
  CHECK(r.may_speak);
  CHECK(r.may_remember);
  CHECK_FALSE(r.combat_only);
  CHECK(r.slots.profile == "character:test_glassblower");
  CHECK(r.slots.kind == NpcKind::Named);

  const Resolved second = id.resolve_now(npc(2, 99000101, kHostile), {}, {});
  CHECK(*profile_of(pack, second) == "test_tollwarden");
  CHECK(std::get<Target::Persona>(second.target.v).form == "second");

  const Resolved entity = id.resolve_now(npc(3, 7, kFriendly, 0, 990002), {}, {});
  CHECK(*profile_of(pack, entity) == "test_glassblower");
  CHECK(entity.path == IdPath::CharEntity);
  // The persona's row stands before the character's entity id.
  const Resolved persona = id.resolve_now(npc(4, 81100, kFriendly, 0, 990002), {}, {});
  CHECK(*profile_of(pack, persona) == "lantern_keeper");
  CHECK(persona.path == IdPath::Param);

  // An unverified binding binds no one: the character resolves as if it had no profile.
  CHECK(profile_of(pack, id.resolve_now(npc(5, 99000201, kFriendly), {}, {})) == nullptr);
  // A test's character is never in the game's index.
  CHECK(profile_of(pack, loaded(files, Realm::Game).resolve_now(npc(1, 99000200, kFriendly), {}, {})) == nullptr);
}

TEST_CASE("a character bound by a boss bar: its holder alone, while the bar shows, with combat lines only") {
  const auto files = with_characters();
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files, Realm::Eval);
  const proto::Chr c = npc(1, 99000102, kHostile);
  Sighting bar;
  bar.bar_holder = true;
  bar.bar_name_id = 999000100;
  const Resolved r = id.resolve_now(c, bar, {});
  REQUIRE(profile_of(pack, r) != nullptr);
  CHECK(*profile_of(pack, r) == "test_tollwarden");
  CHECK(r.path == IdPath::CharBar);
  CHECK(r.combat_only);
  CHECK(r.rule == Rule::BossBar);
  CHECK(r.slots.live == NpcKind::Boss);
  // Another row under the same bar, another bar, and no bar at all.
  CHECK(profile_of(pack, id.resolve_now(npc(1, 99000103, kHostile), bar, {})) == nullptr);
  Sighting other = bar;
  other.bar_name_id = 999000102;
  CHECK(profile_of(pack, id.resolve_now(c, other, {})) == nullptr);
  other.bar_name_id = 999000101;  // the name of his fight's second part is his too (NPC §4.5's `[turn]`)
  CHECK(profile_of(pack, id.resolve_now(c, other, {})) != nullptr);
  CHECK(profile_of(pack, id.resolve_now(c, {}, {})) == nullptr);
  // The cache answers each as it stands: the bar's name id is in its key.
  IdCache cache;
  CHECK(id.resolve(c, bar, {}, cache).path == IdPath::CharBar);
  CHECK(id.resolve(c, {}, {}, cache).path != IdPath::CharBar);
}

TEST_CASE("the shipped rows of those who come when called: beside the Tarnished in a fight, whatever the live type says") {
  const auto files = shipped_with();
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files);
  std::size_t called = 0;
  for (const PersonaRow& p : pack.rows) {
    for (const NpcParamRow& row : p.npc_params) {
      if (row.form != "summon") continue;
      CAPTURE(row.param);
      ++called;
      const Resolved r = id.resolve_now(npc(1, row.param, kFriendly), {}, {});
      CHECK(r.combat_only);  // no talk and no calm line: they are on their way into a fight
      CHECK(r.rule == Rule::Summon);
      CHECK(r.may_speak);
      CHECK(r.may_remember);
    }
  }
  CHECK(called == 20);
  // The same person where they live is free to talk.
  CHECK_FALSE(id.resolve_now(npc(1, 533340000, kFriendly), {}, {}).combat_only);
}

TEST_CASE("a body the scripts bring out only at that person's death is bound to nobody, so nobody talks to it") {
  const auto files = shipped_with();
  const ContentPack pack = pack_of(files);
  const auto bound = [&](std::uint32_t param) {
    return std::any_of(pack.rows.begin(), pack.rows.end(), [&](const PersonaRow& p) {
      return std::any_of(p.npc_params.begin(), p.npc_params.end(), [&](const NpcParamRow& r) { return r.param == param; });
    });
  };
  CHECK_FALSE(bound(39509138));
  CHECK(bound(39509038));  // the living one, in the same room
  CHECK_FALSE(loaded(files).resolve_now(npc(1, 39509138, kFriendly), {}, {}).may_speak);
}

TEST_CASE("the built-in rules over a character: summoned it fights beside; the mount is never one; speech.toml waits") {
  const std::string speech = "schema = 1\n[default]\nperceivable = false\nmay_speak = false\nmay_remember = false\n"
                             "hint = \"none\"\n\n[[entry]]\nmatch = { range = [99000200, 99000299] }\n"
                             "perceivable = false\nmay_speak = false\nmay_remember = false\n";
  const auto files = with_characters({over("identity/speech.toml", speech)});
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files, Realm::Eval);
  // A silent family's entry never mutes a verified binding (NPC §1.3).
  CHECK(id.resolve_now(npc(1, 99000200, kFriendly), {}, {}).may_speak);
  CHECK_FALSE(id.resolve_now(npc(1, 99000202, kFriendly), {}, {}).may_speak);

  const Resolved summoned = id.resolve_now(npc(2, 99000200, kFriendly, 0, 0, kChrTypeWhiteSummonNpc), {}, {});
  REQUIRE(profile_of(pack, summoned) != nullptr);
  CHECK(summoned.combat_only);
  CHECK(summoned.may_speak);
  CHECK(summoned.may_remember);
  CHECK(summoned.rule == Rule::Summon);

  CHECK(profile_of(pack, id.resolve_now(npc(3, 99000200, kFriendly, kMountModel), {}, {})) == nullptr);
}

TEST_CASE("one form of a character can be silent: the boss the game never voices, and the foe it does (O217)") {
  const std::string speech = "schema = 1\n[default]\nperceivable = false\nmay_speak = false\nmay_remember = false\n"
                             "hint = \"none\"\n\n[[entry]]\n"
                             "match = { persona_row = { persona = \"test_tollwarden\", form = \"boss\" } }\n"
                             "perceivable = true\nmay_speak = false\nmay_remember = true\n";
  const auto files = with_characters({over("identity/speech.toml", speech)});
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files, Realm::Eval);
  Sighting bar;
  bar.bar_holder = true;
  bar.bar_name_id = 999000100;
  const Resolved boss = id.resolve_now(npc(1, 99000102, kHostile), bar, {});
  REQUIRE(profile_of(pack, boss) != nullptr);
  CHECK(*profile_of(pack, boss) == "test_tollwarden");  // the same man, known as himself
  CHECK(boss.perceivable);
  CHECK(boss.may_remember);
  CHECK_FALSE(boss.may_speak);
  CHECK(boss.combat_only);
  for (const std::uint32_t row : {99000100u, 99000101u}) {
    const Resolved r = id.resolve_now(npc(2, row, kHostile), {}, {});
    REQUIRE(profile_of(pack, r) != nullptr);
    CHECK(r.may_speak);
  }
}

TEST_CASE("a character's base names a card of the pack") {
  const std::string path = "characters/test_glassblower.toml";
  std::string text(test_file("tests/scenarios/talk/roster-overrides/" + path));
  const auto files = with_characters({over(path, with_replaced(text, "vulgar_militia", "no_such_card"))});
  auto last_wins = files;
  std::erase_if(last_wins, [&, seen = 0](const ContentFile& f) mutable { return f.path == path && seen++ == 0; });
  CHECK(has_problem(problems_of(last_wins, Realm::Eval), "base: names no card of the pack"));
}

TEST_CASE("NPC §4.5: a character who fights has a card of its lines, its base card's where its bio has none") {
  const auto files = with_characters();
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files, Realm::Eval);
  const auto card_of = [&](std::string_view who) {
    for (std::size_t i = 0; i < pack.personas.size(); ++i) {
      if (pack.personas[i].id == who) return id.persona_card(i);
    }
    return static_cast<const Card*>(nullptr);
  };
  const Card* w = card_of("test_tollwarden");
  REQUIRE(w != nullptr);
  CHECK(w->bark_words_max == 10);
  CHECK(w->reg == Register::Formal);
  CHECK(w->lexicon.empty());  // its label names no one
  REQUIRE(w->variants.size() == 2);
  CHECK(w->variants[0].id == "base");
  CHECK(w->variants[1].id == kTurnStage);
  REQUIRE(w->seed_of(kTurnStage, "struck_hard") != nullptr);
  CHECK((*w->seed_of(kTurnStage, "struck_hard"))[0] == "The book is shut!");
  REQUIRE(w->seed_of("base", "engaged") != nullptr);
  CHECK((*w->seed_of("base", "engaged"))[0] == "The toll is due.");
  CHECK(w->seed_of("base", "ally_fell") == nullptr);  // no base card, and no line of its own: silent
  const Card* g = card_of("test_glassblower");
  REQUIRE(g != nullptr);
  const Card* militia = id.cards().find("vulgar_militia");
  REQUIRE(militia != nullptr);
  REQUIRE(militia->seed.contains("engaged"));
  REQUIRE(g->seed_of("base", "engaged") != nullptr);
  CHECK(*g->seed_of("base", "engaged") == militia->seed.at("engaged"));

  // Its seeds are held to the cards' seed rules (PL8): three lines a key, no context word, no name.
  const std::string path = "characters/test_tollwarden.toml";
  auto wrong = with_characters();
  for (ContentFile& f : wrong) {
    if (f.path == path) f.text = with_replaced(f.text, "The toll is due.", "Pay Aldous the toll.");
  }
  CHECK_FALSE(problems_of(wrong, Realm::Eval).empty());
}
