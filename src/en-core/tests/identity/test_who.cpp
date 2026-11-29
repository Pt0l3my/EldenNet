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

TEST_CASE("O162: before S1, every hostile soldier is the fallback card; a friendly one is no one") {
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
  // A nomadic merchant: nothing to say.
  const Resolved m = id.resolve_now(npc(3, 528010042, kFriendly), {}, "");
  CHECK(m.hint == Hint::NothingToSay);
  CHECK(m.slots.type == "merchant:nomadic");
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
