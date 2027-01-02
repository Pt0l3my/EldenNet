// The knowledge files (units.hpp; proposal 0006 §3, §4.1): the invented library and the two NPCs' files load, and
// every rule of the two formats is refused in a variant of a fixture, with the error's fixed words. Invented data.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "units_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

const std::string kBridge = "knowledge/lore/things/test_bridge.toml";
const std::string kFolk = "knowledge/lore/peoples/tollfolk.toml";
const std::string kAge = "knowledge/lore/history/test_age.toml";
const std::string kStrangers = "knowledge/lore/figures/strangers.toml";
const std::string kWarden = "knowledge/npcs/test_tollwarden.toml";
const std::string kStake = "knowledge/npcs/test_stake.toml";

// A variant of a fixture and the words its error must hold.
struct Refused {
  const char* rule;
  std::string path, from, to;
  const char* words;
};

void check_refused(const std::vector<Refused>& rows) {
  for (const Refused& r : rows) {
    CAPTURE(r.rule);
    const std::vector<std::string> errors = units_errors_with(r.path, r.from, r.to);
    CHECK_MESSAGE(any_has(errors, r.words), joined(errors));
    // An error names its file, and never a value of the file.
    for (const std::string& e : errors) CHECK(e.find("knowledge/") != std::string::npos);
  }
}

std::string repeat(const std::string& s, std::size_t n) {
  std::string out;
  for (std::size_t i = 0; i < n; ++i) out += s;
  return out;
}

}  // namespace

TEST_CASE("K1: the knowledge fixtures load: entries, parts and versions; segments, links and news") {
  const UnitsWorld w = units_world();
  const KnowledgeFiles& files = w.knowledge.knowledge_files();
  // The fixtures' entries among the shipped library's, which grows: they alone are reviewed as fixtures.
  std::vector<const LoreEntry*> fixtures;
  for (const LoreEntry& e : files.entries) {
    if (e.review == "fixture") fixtures.push_back(&e);
  }
  REQUIRE(fixtures.size() == 6);
  // The two fixtures', between the forty-three shipped files by path (P5's nine, P3's nine, P2's four, Boc's, the
  // pilot's, the Lantern-Keeper's, and Hyetta's, Thops', Rya's, Diallos', Boggart's, Gowry's, Millicent's, the jars'
  // child's and the royal house's smith's since S14.1.c's third to eighth batches, the voice's in the hunter's body
  // since the tenth, the archer's, the elder's and the old swordsman's since sheet P27, and the preceptor's, the
  // beast priest's and the lady of the manor's since the six's tracks, tracks.md §29, and the prisoner's since his
  // first meeting, Lore's e167, and the sleeping knight's, whom the roster's list named). And the pastor's, which
  // has no file: his persona's `[belongs]` derives it (proposal 0009), since C9's set listed him in the pilot's index,
  // which had left him out.
  std::vector<std::string> names;
  for (const NpcKnowledge& n : files.npcs) {
    if (!n.belongs.file.starts_with("characters/")) names.push_back(n.npc);  // the personas' alone
  }
  CHECK(names == std::vector<std::string>{"albus", "alexander", "bernahl", "blaidd", "boc", "boggart", "corhyn", "d",
                                          "devin",
                                          "diallos", "dung_eater", "edgar", "enia", "fia", "gideon_ofnir", "gostoc",
                                          "gowry", "gurranq", "hewg", "hyetta", "iji", "irina", "jar_bairn", "jerren",
                                          "kale", "kenneth_haight", "lantern_keeper", "latenna", "melina", "millicent",
                                          "miriel", "nepheli_loux", "patches", "ranni", "roderika", "rogier", "rya",
                                          "sellen",
                                          "seluvis", "shabriri", "tanith", "test_stake", "test_tollwarden", "thops",
                                          "varre", "yura"});

  // Files by path, entries in file order.
  CHECK(fixtures[0]->id == "lore.figures.strangers.waiting_stranger");
  CHECK(fixtures[0]->about == "test_stake");
  CHECK(fixtures[1]->id == "lore.history.test_age.burning");
  CHECK(fixtures[3]->id == "lore.places.snowfield.test_drift");  // O198: a place entry that reads its own region
  CHECK(fixtures[3]->when.source == std::vector<std::string>{"runes >= 2", "region('snowfield')"});
  CHECK(fixtures[5]->id == "lore.things.test_bridge.gully_ford");

  const LoreEntry* bridge = files.entry("lore.things.test_bridge.toll_bridge");
  REQUIRE(bridge != nullptr);
  CHECK(bridge->category == "things");
  CHECK(bridge->subcategory == "test_bridge");
  CHECK(bridge->slug == "toll_bridge");
  CHECK(bridge->ids == std::vector<std::int64_t>{900001});
  CHECK(bridge->drafted == "hand");
  // Its own text is its first part, `base`; then its parts in file order.
  REQUIRE(bridge->parts.size() == 3);
  CHECK(bridge->parts[0].id == "base");
  CHECK_FALSE(bridge->parts[0].versioned);
  CHECK(bridge->parts[0].versions.size() == 1);
  const KnPart* watch = bridge->part("watch");
  REQUIRE(watch != nullptr);
  CHECK(watch->versioned);
  REQUIRE(watch->versions.size() == 3);
  // A part without a `when` takes ["true"]; each level's spoiler defaults to its parent's.
  CHECK_FALSE(watch->when.given);
  CHECK(watch->when.source == std::vector<std::string>{"true"});
  CHECK(watch->spoiler == 0);
  CHECK(watch->versions[0].spoiler == 0);
  CHECK(watch->versions[1].spoiler == 1);
  CHECK(watch->versions[2].spoiler == 3);
  CHECK(watch->versions[2].when.source == std::vector<std::string>{"world('capital_ashen')"});
  const KnPart* repairs = bridge->part("repairs");
  REQUIRE(repairs != nullptr);
  CHECK(repairs->silent);
  CHECK(repairs->versions[0].spoiler == 1);

  const LoreEntry* ford = files.entry("lore.things.test_bridge.gully_ford");
  REQUIRE(ford != nullptr);
  CHECK(ford->when.source.size() == 2);
  CHECK(ford->see == std::vector<std::string>{"lore.things.test_bridge.toll_bridge#watch"});

  // An entry of parts alone has no `base`.
  const LoreEntry* wardens = files.entry("lore.peoples.tollfolk.wardens");
  REQUIRE(wardens != nullptr);
  REQUIRE(wardens->parts.size() == 2);
  CHECK(wardens->parts[0].id == "trade");
  CHECK(wardens->part("oath")->when.given);

  const NpcKnowledge* warden = files.npc("test_tollwarden");
  REQUIRE(warden != nullptr);
  REQUIRE(warden->segments.size() == 8);
  const Segment& post = warden->segments[0];
  CHECK(post.block == UnitBlock::Known);
  CHECK(post.mode == UnitMode::Always);
  CHECK(post.certainty == Certainty::Fact);
  CHECK(post.priority == 80);
  REQUIRE(post.parts.size() == 2);
  CHECK(post.parts[0].id == "base");
  CHECK(post.parts[1].id == "slack");
  CHECK(post.parts[1].spoiler == 1);
  const Segment& bridge_link = warden->segments[1];
  CHECK(bridge_link.mode == UnitMode::Topic);
  CHECK(bridge_link.priority == 50);
  CHECK(bridge_link.parts.empty());
  CHECK(bridge_link.link.size() == 2);
  const Segment& view = warden->segments[2];
  CHECK(view.over == std::vector<std::string>{"lore.things.test_bridge.toll_bridge#watch"});
  CHECK(view.certainty == Certainty::Belief);
  const Segment& keeper = warden->segments[4];
  CHECK(keeper.block == UnitBlock::Self);
  CHECK_FALSE(keeper.certainty.has_value());
  CHECK(keeper.parts.size() == 2);
  const Segment& star = warden->segments[5];
  CHECK(star.block == UnitBlock::News);
  REQUIRE(star.news.has_value());
  CHECK(star.news->item == "w:star_fallen");
  CHECK_FALSE(star.news->own);
  CHECK(star.parts.size() == 1);
  const Segment& road = warden->segments[6];
  REQUIRE(road.news.has_value());
  CHECK(road.news->item == "q:test_stake");
  CHECK(road.news->from == "castle_news");
  CHECK(road.certainty == Certainty::Rumour);
  CHECK(road.parts.empty());

  const NpcKnowledge* stake = files.npc("test_stake");
  REQUIRE(stake != nullptr);
  CHECK(stake->segments.size() == 6);
  CHECK(std::string(to_string(UnitBlock::Self)) == "self");
  CHECK(std::string(to_string(UnitMode::Always)) == "always");
}

TEST_CASE("K1: a library reference is an entry's id, or an entry's and a part's") {
  const auto entry = parse_lore_ref("lore.things.test_bridge.toll_bridge");
  REQUIRE(entry.has_value());
  CHECK(entry->entry == "lore.things.test_bridge.toll_bridge");
  CHECK(entry->part.empty());
  const auto part = parse_lore_ref("lore.things.test_bridge.toll_bridge#watch");
  REQUIRE(part.has_value());
  CHECK(part->entry == "lore.things.test_bridge.toll_bridge");
  CHECK(part->part == "watch");
  for (const char* bad : {"", "lore", "lore.places.limgrave", "kb.places.limgrave.toll_bridge", "lore.things.test_bridge.toll_bridge#",
                          "lore.things.test_bridge.toll_bridge#watch#2", "lore.things.test_bridge.toll_bridge.watch",
                          "lore.Places.limgrave.toll_bridge", "lore..limgrave.toll_bridge", "lore.things.test_bridge.toll bridge"}) {
    CAPTURE(bad);
    CHECK_FALSE(parse_lore_ref(bad).has_value());
  }
}

TEST_CASE("M1, B2: the shipped content holds the pilot's knowledge file and the grassland's first entries") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  CHECK(k->notes().empty());
  // B2 to B17: a hundred entries in sixty-four files, by path; each drafted with help, none above spoiler 1, and
  // none of them a fixture's. B2's to B5's carry the owner's review by their sheets' names (PL12): B4's six and B5's
  // five by their own, the seven whose texts N1 reworded with the map's names (O191) by N1's, and of B2's nine and
  // B3's seven the nine N1 left alone by their first sheets; B6's six by B6's. B7's six, B8's seven, B9's six and
  // B10's seven (the figures, and the battle in the east beside B4's war), B11's eight (the lands further on, two
  // of them beside B5's lake country), B12's five (the feared, and the castle within), B13's ten (things by the
  // wayside, the scarabs among them beside B7's vermin) and B14's three (the arts of battle beside B8's smithing,
  // the winds that lift a rider beside B13's wayside, the gold signs), B15's three (the teachers beside B6's
  // sorcery, the drowned village beside B2's grassland, what the fallen leave beside B13's keys), B16's seven (the
  // lake country from within: six beside B5's lake country, the academy's ways and its key, the lake's soldiers and
  // lobsters among them as parts since O198, and the old war in a file of its own) and B17's five (the rot country
  // from within, beside B5's rot country, the general's host a part of the castle's entry) carry Lore's, as the owner delegated the review of
  // descriptions on 2026-12-04 (O194), by their sheets' names.
  std::vector<std::string> ids;
  for (const LoreEntry& e : k->knowledge_files().entries) {
    ids.push_back(e.id);
    CHECK_MESSAGE(e.drafted == "assisted", e.id);
    const auto in = [&e](const char* part) { return e.id.find(part) != std::string::npos; };
    const bool b6 = in(".the_dead.") || in(".burial.") || in(".erdtree.") || in(".golden_order.") ||
                    in(".ring_and_runes.") || in(".sorcery.");
    const bool b7 = in(".roundtable.") || in(".recusants.") || in(".spirits.") || in(".shore_and_marsh.") ||
                    in(".vermin.") || in(".birds.");
    const bool b8 = in(".giants.") || in(".powers.rot.") || in(".law.") || in(".crafts.") ||
                    e.id == "lore.customs.roads.night_roads" || in(".customs.faith.") || in(".grazers.");
    const bool b9 = in(".sorcerers.") || in(".omens.") || in(".albinaurics.") || in(".customs.war.") ||
                    in(".spirit_beasts.") || in(".moon_and_stars.");
    const bool b85 = e.id == "lore.history.age_of_the_tree.godfreys_wars" || e.id == "lore.history.shattering.malenias_march" ||
                     e.id == "lore.history.shattering.sieges" || e.id == "lore.things.wayside.sword_mounds";
    const bool b10 = in(".figures.") || e.id == "lore.history.shattering.caelid_battle";
    const bool b11 = in(".raya_lucaria.") || in(".altus.") || in(".leyndell.") || in(".gelmir.") ||
                     in(".dragonbarrow.") || in(".underground.") || e.id == "lore.places.liurnia.manor" ||
                     e.id == "lore.places.liurnia.lift";
    const bool b12 = in(".clergy.") || in(".frenzy.") || in(".invaders.") || in(".places.stormveil.");
    const bool b13 = in(".wayside.") || in(".flasks.") || in(".keys_and_tokens.") || in(".powers.dragons.") ||
                     in(".crucible.") || e.id == "lore.beasts.vermin.scarabs";
    const bool b14 = in(".oaths.") || e.id == "lore.things.crafts.battle_arts" ||
                     e.id == "lore.things.wayside.updraughts";
    const bool b15 = e.id == "lore.powers.sorcery.teachers" || e.id == "lore.places.limgrave.summonwater" ||
                     e.id == "lore.things.keys_and_tokens.remembrances";
    const bool b16 = in(".age_of_the_tree.") || e.id == "lore.places.liurnia.shallows" ||
                     e.id == "lore.places.liurnia.highways" || e.id == "lore.places.liurnia.church_of_vows" ||
                     e.id == "lore.places.liurnia.albinauric_village" || e.id == "lore.places.liurnia.jarburg" ||
                     e.id == "lore.places.liurnia.academy_ways";
    const bool b17 = in(".places.caelid.") && e.id != "lore.places.caelid.rot_country";
    // B18, the middle of the journey: the first batch at levels 2 and 3, on the wiki check (owner, 2026-12-06).
    const bool b18 = e.id == "lore.places.dragonbarrow.sanctum" || e.id == "lore.places.liurnia.three_sisters" ||
                     in(".volcano_manor.") || in(".powers.death.");
    // B19, the queen's children as the middle of the journey tells them: one new entry, and parts on older ones.
    const bool b19 = e.id == "lore.figures.golden_lineage.malenia";
    // B20, the Night and what came of it: one new entry, and parts on older ones.
    const bool b20 = e.id == "lore.powers.death.sealed";
    // B21, the outer powers and their followers: two new entries, and parts on older ones.
    const bool b21 = e.id == "lore.powers.blood.mother" || e.id == "lore.powers.dragons.ancient";
    // B22 to B25 (2026-12-06): the late regions as places, the peoples told late, the orders, and the far places.
    // Seven new entries, and parts on older ones.
    const bool b22 = e.id == "lore.places.mountaintops.snows";
    const bool b23 = e.id == "lore.peoples.ancients.night_folk";
    const bool b24 = e.id == "lore.peoples.clergy.godskins";
    const bool b25 = e.id == "lore.places.mountaintops.hidden_field" || e.id == "lore.places.haligtree.tree" ||
                     e.id == "lore.places.farum_azula.city" || e.id == "lore.places.depths.roots" ||
                     e.id == "lore.places.underground.blood_palace";
    // B26: one new entry (the Three Fingers), and parts on the yellow madness and the road traders.
    const bool b26 = e.id == "lore.powers.frenzy.three_fingers";
    // B27, what the roster is asked of: six new entries, one of them of level 2, and parts on older ones.
    const bool b27 = e.id == "lore.customs.war.arenas" ||
                     e.id == "lore.peoples.nobles.hoslow" ||
                     e.id == "lore.places.altus.shaded_castle" ||
                     e.id == "lore.places.caelid.arena" ||
                     e.id == "lore.places.limgrave.fort_haight" ||
                     e.id == "lore.powers.sorcery.first_masters";
    const bool masters = e.id == "lore.powers.sorcery.first_masters";
    // B28, landmarks: five new entries, and parts on older ones.
    const bool b28 = e.id == "lore.places.gelmir.fort_laiedd" ||
                     e.id == "lore.places.gelmir.hermit_village" ||
                     e.id == "lore.places.limgrave.burnt_ruins" ||
                     e.id == "lore.places.limgrave.third_church" ||
                     e.id == "lore.places.liurnia.frenzy_tower";
    // B37, the ground they stand on: four new entries, and parts on older ones.
    const bool b37 = e.id == "lore.places.limgrave.waypoint_ruins" ||
                     e.id == "lore.places.limgrave.sentinel_road" ||
                     e.id == "lore.places.limgrave.south_gaol" || e.id == "lore.things.wayside.golems";
    // B29, the people beside them: what those who share a roof can say of one another, twenty new entries. The
    // Hold's are level 1 with parts of level 2; the manor's and the royal house's have nothing to say below level 2.
    const bool b29_hold = in(".the_hold.");
    const bool b29_deep = in(".figures.manor.") || (in(".figures.carian.") && e.id != "lore.figures.carian.rennala");
    const bool b29 = b29_hold || b29_deep;
    // B30, people met on the road, fourteen new entries: the new court's three open only with the seat taken (level 3).
    const bool b30 = in(".figures.road.") && e.id != "lore.figures.road.sellen";
    // B31, the names they say themselves: Sellen, as her academy remembers her.
    const bool b31 = e.id == "lore.figures.road.sellen";
    // B32, where the shardbearers are to be found, as the head of the Hold tells it.
    const bool b32 = e.id == "lore.figures.golden_lineage.shardbearers";
    // B38, the queen's house again: the second consort, told from the first rune on, as the Hold tells it (level 1).
    // B40, what a newcomer asks: help against poison, talismans, the lone towers, and a saint.
    const bool b40 = e.id == "lore.things.crafts.poison_cure" || e.id == "lore.things.wayside.talismans" ||
                     e.id == "lore.things.wayside.lone_towers" || e.id == "lore.customs.faith.saint_trina";
    // B41, people, powers and old days: two homelands, the pipers of the capital (level 2), and the rot while new.
    // B48, the wide world: the land by its name, and the gods that stand over it and outside it.
    // Sheet B91: rain, water and wounds, what a stranger asks about living here.
    const bool b91 = e.id == "lore.customs.daily.getting_by";
    // B139: how people live, and what they fear on the road.
    const bool b139 = e.id == "lore.customs.roads.perils";
    // B140: the soldiers in gold on the plateau's roads.
    const bool b140 = e.id == "lore.places.altus.guard";
    // B141: what a player met and can't name.
    const bool b141 = e.id == "lore.beasts.horrors.imps" || e.id == "lore.peoples.commoners.miners";
    // B144: what a stranger asks: how folk fight, light in the dark, the stakes, and why the fallen stand again.
    const bool b144 = e.id == "lore.customs.war.fighting" || e.id == "lore.peoples.soldiery.up_again" ||
                      e.id == "lore.things.wayside.lights" || e.id == "lore.things.wayside.stakes";
    const bool b50 = (in(".customs.daily.") && !b91) || in(".things.arms.") || e.id == "lore.peoples.homelands.eochaid" ||
                     e.id == "lore.peoples.ancients.clay_priests";
    const bool b49 = e.id == "lore.beasts.horrors.creeping_hands" || e.id == "lore.beasts.horrors.revenants" ||
                     e.id == "lore.peoples.sorcerers.crystal_folk";
    const bool b48 = in(".powers.gods.") || e.id == "lore.peoples.homelands.this_land";
    const bool b43 = in(".things.from_the_land.");
    // Sheet B174: what the things one gathers are good for.
    const bool b174 = in(".things.gathered.");
    // Sheet B63, the people met on the road: as a stranger has seen them, like B42's.
    static constexpr std::string_view kMet[] = {"varre", "kale", "yura", "boc", "irina", "alexander", "thops",
                                                "miriel", "boggart", "gowry", "hyetta"};
    const bool b63 = std::any_of(std::begin(kMet), std::end(kMet), [&](std::string_view who) {
      return e.id == "lore.figures.as_found." + std::string(who);
    });
    const bool b42 = in(".figures.as_found.") || e.id == "lore.figures.golden_lineage.radagon_champion" ||
                     e.id == "lore.places.haligtree.tale" ||
                     e.id == "lore.powers.sorcery.cast_out" ||
                     e.id == "lore.peoples.clergy.pale_skins" ||
                     e.id == "lore.customs.faith.pipers" ||
                     e.id == "lore.peoples.ancients.night_tale" ||
                     e.id == "lore.powers.blood.blades" ||
                     e.id == "lore.things.wayside.sky_stones";
    const bool b41 = e.id == "lore.peoples.homelands.badlands" || e.id == "lore.peoples.homelands.numen" ||
                     e.id == "lore.customs.faith.oracle_envoys" || e.id == "lore.things.crafts.rot_cure";
    // B39, what walks by night: things neither beast nor man, and a land over the sea.
    const bool b39 = in(".horrors.") || in(".homelands.") || e.id == "lore.peoples.soldiery.kaiden" ||
                     e.id == "lore.peoples.soldiery.helmed";
    const bool b38 = e.id == "lore.figures.golden_lineage.radagon";
    const bool b30_court = e.id == "lore.figures.road.nepheli_court" || e.id == "lore.figures.road.kenneth" ||
                           e.id == "lore.figures.road.gostoc";
    // The entries B18 and B19 gave a part of level 2 or 3. An entry's own level stays 1 at most: what is deeper is
    // a part.
    // Sheet B171: those who leave the place where anyone finds them, with a second wording from then on. Sheet B173:
    // its first sentence says it, for them and for the two of sheet B77.
    static constexpr std::string_view kLeft[] = {"bernahl", "kenneth", "patches", "roderika", "blaidd",
                                                 "jerren",  "rya",     "varre",   "yura",     "boc",
                                                 "alexander", "thops", "boggart", "hyetta", "nepheli", "rogier"};
    const bool b173 = in(".figures.as_found.") &&
                      std::any_of(std::begin(kLeft), std::end(kLeft),
                                  [&e](std::string_view who) { return e.id.ends_with("." + std::string(who)); });
    // Sheet B172: the dragons by name, and two people whose name is in the book.
    const bool b172 = in(".figures.dragons.") || e.id == "lore.figures.as_found.edgar" ||
                      e.id == "lore.figures.as_found.goldmask";
    // Sheet B170: things that people pick up, and the carriages.
    const bool b170 = e.id == "lore.customs.roads.carriages" || e.id == "lore.things.flasks.crystal_tears" ||
                      e.id == "lore.things.keys_and_tokens.rune_arcs" ||
                      e.id == "lore.things.keys_and_tokens.bell_bearings" || e.id == "lore.things.wayside.skulls";
    // Sheet B169: people where they are met later on their road.
    const bool b169 = in(".figures.further_on.");
    // B180: the snowfield's two places are as hidden as the snowfield is.
    const bool b180_snow = e.id == "lore.places.mountaintops.wayside_snowfield";
    const bool deep = b180_snow || b169 || b32 || b38 || e.id == "lore.figures.dragons.adula" ||
                      e.id == "lore.customs.faith.oracle_envoys" || e.id == "lore.figures.carian.rennala" ||
                      e.id == "lore.figures.redmane.radahn" || e.id == "lore.places.caelid.redmane_castle" ||
                      e.id == "lore.places.dragonbarrow.sanctum" || e.id == "lore.places.leyndell.capital" ||
                      e.id == "lore.places.limgrave.east_woods" || e.id == "lore.places.liurnia.albinauric_village" ||
                      e.id == "lore.places.roundtable.hold" || e.id == "lore.places.volcano_manor.house" ||
                      e.id == "lore.powers.erdtree.tree" || e.id == "lore.powers.fingers.two_fingers" ||
                      e.id == "lore.figures.golden_lineage.godwyn" || e.id == "lore.figures.golden_lineage.malenia" ||
                      e.id == "lore.places.gelmir.mountain" || e.id == "lore.peoples.omens.horned" ||
                      e.id == "lore.powers.death.deathroot" || e.id == "lore.powers.death.sealed" ||
                      e.id == "lore.things.wayside.walking_tombs" || e.id == "lore.peoples.invaders.bloody_fingers" ||
                      e.id == "lore.powers.blood.mother" || e.id == "lore.powers.rot.scarlet_rot" ||
                      e.id == "lore.powers.dragons.ancient" || b22 || b23 || b24 || b25 || masters || b29 || b30 ||
                      e.id == "lore.places.underground.rivers" || e.id == "lore.peoples.albinaurics.made_folk" ||
                      e.id == "lore.peoples.giants.trolls" || e.id == "lore.powers.crucible.knights" ||
                      e.id == "lore.peoples.jars.living_jars" || e.id == "lore.peoples.clergy.fire_monks" || b26 ||
                      e.id == "lore.powers.frenzy.yellow_madness" || e.id == "lore.peoples.merchants.road_traders";
    const bool n1 = in(".stormhill.") || (in(".places.limgrave.") && e.id != "lore.places.limgrave.shore");
    const bool b3 = in(".demi_humans.") || in(".jars.") || in(".fingers.") || e.id == "lore.places.limgrave.shore";
    const bool b4 = in(".weeping_peninsula.") || in(".soldiery.") || in(".commoners.") || in(".nobles.") ||
                    in(".misbegotten.") || in(".shattering.");
    const bool b5 = in(".beasts.") || in(".liurnia.") || in(".caelid.");
    // The peoples whose entries carry `inside` texts: read whole again on sheet I1 (the trolls with its addition).
    const bool i1 = in(".demi_humans.") || in(".jars.") || in(".merchants.") || in(".misbegotten.") ||
                    e.id == "lore.peoples.giants.trolls";
    // Sheet I2: the albinaurics' entry and the recusants', read whole again with their `inside` texts.
    const bool i2 = e.id == "lore.peoples.albinaurics.made_folk" || e.id == "lore.peoples.recusants.hunters_of_kin";
    // Sheet A1, the late-state audit: every entry read against each world stage; these had a line reworded.
    const bool a1 = e.id == "lore.powers.ring_and_runes.ring" || e.id == "lore.figures.golden_lineage.marika" ||
                    e.id == "lore.figures.golden_lineage.malenia" || e.id == "lore.powers.rot.scarlet_rot" ||
                    e.id == "lore.places.roundtable.hold" || e.id == "lore.powers.fingers.two_fingers" ||
                    e.id == "lore.peoples.giants.trolls" || e.id == "lore.places.stormhill.hill" ||
                    e.id == "lore.places.dragonbarrow.sanctum" || e.id == "lore.places.caelid.redmane_castle" ||
                    e.id == "lore.figures.carian.rennala" || e.id == "lore.places.limgrave.castle";
    // Sheet B75, the middle and the late hours: two entries with a line or two more, and one that closes in time.
    const bool b75 = e.id == "lore.powers.ring_and_runes.ring" || e.id == "lore.things.crafts.smithing";
    // Sheet B99: the foes that everyone meets and nobody had words for.
    const bool b99 = e.id == "lore.beasts.horrors.tree_wardens" || e.id == "lore.beasts.horrors.poison_flowers" ||
                     e.id == "lore.beasts.vermin.pests" || e.id == "lore.beasts.wolves_and_hounds.lions" ||
                     e.id == "lore.peoples.ancients.stone_lords" || e.id == "lore.peoples.soldiery.banished" ||
                     e.id == "lore.peoples.soldiery.militia" || e.id == "lore.peoples.merchants.bell_hunter";
    // Sheet B103: things that players name and nobody could, and four warriors asked after by name.
    const bool b103 = e.id == "lore.figures.carian.loretta" || e.id == "lore.figures.redmane.oneil" ||
                      e.id == "lore.figures.road.niall" ||
                      e.id == "lore.figures.the_hold.vyke" || e.id == "lore.things.crafts.wounds" ||
                      e.id == "lore.things.crafts.grease" || e.id == "lore.things.crafts.unalloyed_gold" ||
                      e.id == "lore.things.keys_and_tokens.memory_stones" ||
                      e.id == "lore.things.wayside.marker_stones";
    // Sheet B104: the everyday things that fifty more questions asked for.
    const bool b104 = e.id == "lore.figures.road.borealis" || e.id == "lore.things.crafts.thrown" ||
                      e.id == "lore.things.crafts.tailoring";
    // Sheet B154: the caves, mines and tombs that the map names, a land's in one entry each.
    const bool b154 = e.id.starts_with("lore.places.") && (e.id.ends_with(".caves") || e.id.ends_with(".tombs"));
    // Sheet B107: the ruins and towers that the map names.
    const bool b107 = e.id == "lore.places.liurnia.ruins" || e.id == "lore.places.weeping_peninsula.landmarks";
    // Sheet B164: who rules a land; sheet B165: where its traders are to be found, and B168 under the earth.
    const bool b164 = e.id.starts_with("lore.places.") && e.id.ends_with(".rule");
    const bool b168 = e.id == "lore.places.underground.traders";
    const bool b165 = !b168 && e.id.starts_with("lore.places.") && e.id.ends_with(".traders");
    // Sheet B180: huts, wells, towers and other places that the map names.
    const bool b180 = e.id.starts_with("lore.places.") && in(".wayside");
    // Sheet B183: foes that players know by name.
    const bool b183 = e.id == "lore.peoples.soldiery.hound_knights" || e.id == "lore.peoples.sorcerers.starcallers" ||
                      e.id == "lore.beasts.vermin.slugs";
    // B185: what a player asks about getting on in the land: arms, falls, and passing from one grace to another.
    const bool b185 = e.id == "lore.customs.war.arms" || e.id == "lore.customs.roads.heights" ||
                      e.id == "lore.powers.grace.passing";
    const bool b184 = e.id == "lore.peoples.ancients.beastmen" || e.id == "lore.peoples.ancients.broken_city";
    // B186: Tarnished and others of name whom the player meets as foes.
    const bool b186 = e.id.starts_with("lore.figures.by_name.");
    // B188: what to watch out for, one entry a land.
    const bool b188 = e.id.starts_with("lore.places.") && e.id.ends_with(".peril");
    const bool b190 = e.id == "lore.places.stormveil.beyond";
    const bool b202 = e.id == "lore.figures.the_hold.roderikas_gift";
    const bool b206 = e.id.starts_with("lore.customs.counsel.");
    const bool b209 = e.id == "lore.customs.trade.prices";
    const bool b213 = e.id.starts_with("lore.powers.lessons.");
    const bool b214 = e.id.starts_with("lore.things.wares.");
    const bool b215 = e.id.starts_with("lore.powers.writings.");
    const bool b216 = e.id == "lore.customs.trade.selling" || e.id == "lore.peoples.homelands.no_ship" ||
                      e.id == "lore.places.roundtable.way_out" || e.id == "lore.things.crafts.deathblight" ||
                      e.id == "lore.history.shattering.ruins";
    const bool b224 = e.id == "lore.customs.war.too_strong" || e.id == "lore.things.wayside.false_walls";
    const bool b229 = e.id == "lore.figures.carian.ranni";
    const bool b240 = e.id == "lore.figures.golden_lineage.serosh";
    const bool b236 = e.id == "lore.figures.carian.pidia" || e.id == "lore.history.age_of_the_tree.storm_king";
    const bool b207 =
        e.id == "lore.history.age_of_the_tree.before_the_war" || e.id == "lore.history.age_of_the_tree.plenty";
    const bool b204 = e.id == "lore.beasts.horrors.iron_tale";
    const bool b197 = (e.id.starts_with("lore.places.") && e.id.ends_with(".animals")) ||
                      e.id == "lore.places.gelmir.heat";
    const bool b196 = (e.id.starts_with("lore.places.") && e.id.ends_with(".talk")) ||
                      e.id == "lore.powers.erdtree.light";
    const bool b195 = e.id == "lore.customs.daily.unwelcome" || e.id == "lore.customs.daily.inns" ||
                      e.id == "lore.customs.daily.weather" ||
                      e.id == "lore.powers.grace.called_back";
    const bool b194 = e.id == "lore.customs.war.flying_foes" || e.id == "lore.customs.trade.runes_won" ||
                      e.id == "lore.places.liurnia.wading";
    const bool b193 = e.id == "lore.customs.roads.deep_water" || e.id == "lore.customs.roads.climbing" ||
                      e.id == "lore.customs.war.great_foes" || e.id == "lore.figures.carian.made_anew";
    const bool b192 = e.id == "lore.places.stormhill.way_out" || e.id == "lore.places.limgrave.way_out" ||
                      e.id == "lore.places.liurnia.way_out" || e.id == "lore.places.altus.way_out";
    const bool b191 = e.id.starts_with("lore.places.") && e.id.ends_with(".way_out");
    const char* sheet = b154  ? "B154-caves-and-tombs-by-name"
                        : b206 ? "B206-how-the-great-foes-fight"
                        : b207 ? "B207-what-a-newcomer-asks"
                        : b209 ? "B209-what-it-costs"
                        : b213 ? "B213-what-the-lessons-do"
                        : b214 ? "B214-what-the-wares-are-for"
                        : b215 ? "B215-what-the-books-hold"
                        : b216 ? "B216-what-a-newcomer-asks"
                        : b224 ? "B224-a-players-own-words"
                        : e.id == "lore.figures.carian.manor_shade" ? "B251-who-is-the-man-with"
                        : e.id == "lore.powers.ring_and_runes.mending" || e.id == "lore.customs.daily.pastimes"
                            ? "B253-what-a-stranger-asks-first"
                        : b229 ? "B229-the-names-they-say"
                        : b236 ? "B236-names-nobody-knows"
                        : b240 ? "B240-a-hundred-plain-questions"
                        : b204 ? "B204-where-to-look"
                        : b202 ? "B202-what-stands-behind-a-list"
                        : b197 ? "B197-animals-heat-and-the-queen"
                        : b196 ? "B196-any-news"
                        : b195 ? "B195-more-that-nobody-answered"
                        : b194 ? "B194-each-in-its-own-place"
                        : b193 ? "B193-questions-that-missed-their-line"
                        : b192 ? "B192-directions-that-hold-everywhere"
                        : b191 ? "B191-the-way-out-from-inside"
                        : b190 ? "B190-the-way-on"
                        : b188 ? "B188-what-to-watch-out-for"
                        : b186 ? "B186-fighters-by-name"
                        : b185 ? "B185-the-practical-questions"
                        : b184 ? "B184-the-last-foes-by-name"
                        : b183 ? "B183-by-the-names-players-know"
                        : b180 ? "B180-every-place-on-the-map"
                        : b164 ? "B164-who-rules-here"
                        : b173 ? "B173-gone-said-first"
                        : b172 ? "B172-asked-by-name"
                        : b170 ? "B170-things-picked-up"
                        : b169 ? "B169-those-who-went-on"
                        : b168 ? "B168-questions-that-found-nothing"
                        : b165 ? "B165-where-to-find-a-trader"
                        : b107 ? "B107-ruins-and-towers-by-name"
                        : b104 ? "B104-what-else-one-asks"
                        : b103 ? "B103-things-nobody-could-name"
                        : b99 ? "B99-what-else-walks-the-land"
                        : b75 ? "B75-the-middle-hours"
                        : a1  ? "A1-the-late-state-audit"
                        : i2  ? "I2-the-made-folk-and-the-hunters"
                        : i1  ? "I1-the-first-inside-texts"
                        : b43 ? "B43-what-the-land-gives"
                        : b174 ? "B174-what-it-is-good-for"
                        : e.id == "lore.powers.grace.road" ? "B73-the-first-hours"
                        : in(".rays") ? "B123-which-way-from-here"
                        : in(".dung_eater") ? "B127-the-one-in-the-locked-room"
                        : in(".half_siblings") ? "B136-the-two-who-fought"
                        : e.id == "lore.figures.golden_lineage.morgott" ? "B46-what-is-held-back"
                        : b85 ? "B85-the-old-battles"
                        : e.id == "lore.places.roundtable.company" ? "B52-the-hold-knows-its-own"
                        : b144 ? "B144-what-a-stranger-asks"
                        : b141 ? "B141-what-was-that-thing"
                        : b140 ? "B140-what-is-that-castle"
                        : b139 ? "B139-how-people-live"
                        : b91 ? "B91-getting-by"
                        : b50 ? "B50-the-wider-world"
                        : b49 ? "B49-the-later-regions"
                        : b48 ? "B48-the-wide-world"
                        : b63 ? "B63-the-people-on-the-road"
                        : b42 ? "B42-without-the-spoiler"
                        : b41 ? "B41-people-powers-and-old-days"
                        : b40 ? "B40-what-a-newcomer-asks"
                        : b39 ? "B39-what-walks-by-night"
                        : b38 ? "B38-the-queens-house-again"
                        : b37 ? "B37-the-ground-they-stand-on"
                        : b32 ? "B32-the-shardbearers"
                        : b31 ? "B31-the-names-they-say"
                        : b30 ? "B30-people-met-on-the-road"
                        : b29 ? "B29-the-people-beside-them"
                        : b28 ? "B28-landmarks"
                        : b27 ? "B27-what-the-roster-is-asked"
                        : b26 ? "B26-the-flame-and-the-caravan"
                        : b25 ? "B25-the-far-places"
                        : b24 ? "B24-the-orders"
                        : b23 ? "B23-the-peoples-told-late"
                        : b22 ? "B22-the-late-regions"
                        : b21 ? "B21-the-outer-powers"
                        : b20 ? "B20-the-night-and-after"
                        : b19 ? "B19-the-queens-children"
                        : b18 ? "B18-the-middle-of-the-journey"
                        : b17 ? "B17-the-rot-country-from-within"
                        : b16 ? "B16-the-lake-country-from-within"
                        : e.id == "lore.powers.sorcery.teachers" ? "B95-what-the-teachers-teach"
                        : e.id == "lore.peoples.sorcerers.joined" ? "B98-the-joined-sorcerers"
                        : b15 ? "B15-teachers-and-tokens"
                        : b14 ? "B14-arts-and-signs"
                        : b13 ? "B13-things-by-the-wayside"
                        : b12 ? "B12-the-feared"
                        : b11 ? "B11-the-lands-further-on"
                        : b10 ? "B10-the-queens-house"
                        : b9 ? "B9-peoples-apart"
                        : b8 ? "B8-ways-and-works"
                        : b7 ? "B7-tarnished-ground"
                        : b6 ? "B6-basics"
                        : n1 ? "N1-names"
                        : b3 ? "B3-first-meetings"
                        : b4 ? "B4-neighbours"
                        : b5 ? "B5-beyond"
                             : "B2-grassland";
    CHECK_MESSAGE(e.review == sheet, e.id);
    CHECK_MESSAGE(!e.src.empty(), e.id);
    // An entry is level 1 at most, but for the ones named here, which have nothing to say below level 2.
    const bool deep_entry = e.id == "lore.customs.faith.oracle_envoys" || e.id == "lore.powers.death.sealed" || e.id == "lore.powers.blood.mother" || b38 || b23 || b24 ||
                            masters || b29_deep || b30 ||
                            e.id == "lore.places.depths.roots";
    // The far places have nothing to say below level 3: each opens only with its place reached (O207).
    const bool late_entry = b180_snow || b169 || (b25 && e.id != "lore.places.depths.roots") || b26 || b30_court;
    CHECK_MESSAGE(e.spoiler <= (late_entry ? 3 : deep_entry ? 2 : 1), e.id);
    for (const KnPart& p : e.parts) {
      CHECK_MESSAGE(p.spoiler <= (deep ? 3 : 1), e.id);
      for (const KnVersion& v : p.versions) CHECK_MESSAGE(v.text.size() <= 300, e.id);
    }
  }
  CHECK(ids == std::vector<std::string>{
                   "lore.beasts.bears.bears", "lore.beasts.birds.birds", "lore.beasts.dragons.dragons",
                   "lore.beasts.grazers.herds", "lore.beasts.horrors.basilisks", "lore.beasts.horrors.deathbirds", "lore.beasts.horrors.iron_women", "lore.beasts.horrors.iron_tale", "lore.beasts.horrors.star_beasts", "lore.beasts.horrors.stone_gargoyles", "lore.beasts.horrors.tree_serpents", "lore.beasts.horrors.worm_faces", "lore.beasts.horrors.creeping_hands",
                   "lore.beasts.horrors.revenants", "lore.beasts.horrors.tree_wardens",
                   "lore.beasts.horrors.poison_flowers", "lore.beasts.horrors.imps", "lore.beasts.shore_and_marsh.shallows",
                   "lore.beasts.spirit_beasts.spirits", "lore.beasts.the_dead.risen", "lore.beasts.vermin.vermin",
                   "lore.beasts.vermin.scarabs", "lore.beasts.vermin.pests", "lore.beasts.vermin.slugs",
                   "lore.beasts.wolves_and_hounds.wolves", "lore.beasts.wolves_and_hounds.lions", "lore.customs.burial.rites",
                   "lore.customs.counsel.bridge_warden", "lore.customs.counsel.castle_lord",
                   "lore.customs.counsel.golden_rider", "lore.customs.counsel.gate_rider",
                   "lore.customs.counsel.risen_lion", "lore.customs.counsel.sorcerers",
                   "lore.customs.counsel.red_wolf", "lore.customs.counsel.general",
                   "lore.customs.counsel.swamp_commander", "lore.customs.counsel.night_riders",
                   "lore.customs.daily.food", "lore.customs.daily.getting_by", "lore.customs.daily.painters",
                   "lore.customs.daily.pastimes",
                   "lore.customs.daily.unwelcome", "lore.customs.daily.inns", "lore.customs.daily.weather",
                   "lore.customs.faith.churches", "lore.customs.faith.saint_trina",
                   "lore.customs.faith.oracle_envoys", "lore.customs.faith.pipers", "lore.customs.law.gaols", "lore.customs.oaths.signs",
                   "lore.customs.roads.night_roads", "lore.customs.roads.perils", "lore.customs.roads.carriages",
                   "lore.customs.roads.heights", "lore.customs.roads.deep_water", "lore.customs.roads.climbing",
                   "lore.customs.trade.runes_as_coin", "lore.customs.trade.wayside",
                   "lore.customs.trade.prices", "lore.customs.trade.runes_won", "lore.customs.trade.selling",
                   "lore.customs.war.hosts_at_war",
                   "lore.customs.war.arenas", "lore.customs.war.fighting", "lore.customs.war.arms",
                   "lore.customs.war.great_foes", "lore.customs.war.flying_foes", "lore.customs.war.too_strong",
                   "lore.figures.as_found.bernahl", "lore.figures.as_found.gostoc", "lore.figures.as_found.kenneth",
                   "lore.figures.as_found.patches", "lore.figures.as_found.roderika", "lore.figures.as_found.blaidd",
                   "lore.figures.as_found.jerren", "lore.figures.as_found.iji", "lore.figures.as_found.seluvis",
                   "lore.figures.as_found.rya", "lore.figures.as_found.tanith",
                   "lore.figures.as_found.varre", "lore.figures.as_found.kale", "lore.figures.as_found.yura",
                   "lore.figures.as_found.boc", "lore.figures.as_found.irina", "lore.figures.as_found.alexander",
                   "lore.figures.as_found.nepheli", "lore.figures.as_found.rogier", "lore.figures.as_found.thops",
                   "lore.figures.as_found.miriel", "lore.figures.as_found.boggart", "lore.figures.as_found.gowry",
                   "lore.figures.as_found.hyetta", "lore.figures.as_found.edgar", "lore.figures.as_found.goldmask",
                   "lore.figures.by_name.vargram", "lore.figures.by_name.wilhelm", "lore.figures.by_name.alberich",
                   "lore.figures.by_name.istvan", "lore.figures.by_name.anastasia", "lore.figures.by_name.godefroy",
                   "lore.figures.by_name.moongrum", "lore.figures.by_name.miriam",
                   "lore.figures.carian.rennala", "lore.figures.carian.ranni", "lore.figures.carian.iji",
                   "lore.figures.carian.blaidd", "lore.figures.carian.seluvis", "lore.figures.carian.pidia",
                   "lore.figures.carian.loretta", "lore.figures.carian.manor_shade", "lore.figures.carian.made_anew",
                   "lore.figures.dragons.ekzykes", "lore.figures.dragons.greyll",
                   "lore.figures.dragons.smarag", "lore.figures.dragons.adula", "lore.figures.dragons.makar",
                   "lore.figures.dragons.lansseax", "lore.figures.further_on.rya",
                   "lore.figures.further_on.corhyn_on_the_road", "lore.figures.further_on.corhyn_in_the_capital",
                   "lore.figures.further_on.corhyn_in_the_snow", "lore.figures.further_on.millicent_on_the_plateau",
                   "lore.figures.further_on.millicent_in_the_snow", "lore.figures.further_on.boggart",
                   "lore.figures.golden_lineage.marika",
                   "lore.figures.golden_lineage.godrick", "lore.figures.golden_lineage.godfrey",
                   "lore.figures.golden_lineage.serosh",
                   "lore.figures.golden_lineage.godwyn", "lore.figures.golden_lineage.half_siblings", "lore.figures.golden_lineage.malenia",
                   "lore.figures.golden_lineage.shardbearers", "lore.figures.golden_lineage.morgott", "lore.figures.golden_lineage.radagon", "lore.figures.golden_lineage.radagon_champion",
                   "lore.figures.manor.tanith", "lore.figures.manor.rya", "lore.figures.manor.bernahl",
                   "lore.figures.manor.patches", "lore.figures.manor.diallos",
                   "lore.figures.redmane.radahn",
                   "lore.figures.redmane.oneil",
                   "lore.figures.road.jerren", "lore.figures.road.alexander_festival",
                   "lore.figures.road.blaidd_festival", "lore.figures.road.tragoth", "lore.figures.road.therolina",
                   "lore.figures.road.lionel", "lore.figures.road.okina", "lore.figures.road.nepheli_court",
                   "lore.figures.road.kenneth", "lore.figures.road.gostoc", "lore.figures.road.jar_bairn",
                   "lore.figures.road.diallos_keeper", "lore.figures.road.alexander_jarburg",
                   "lore.figures.road.albus", "lore.figures.road.sellen",
                   "lore.figures.road.niall", "lore.figures.road.borealis",
                   "lore.figures.the_hold.hewg", "lore.figures.the_hold.enia", "lore.figures.the_hold.corhyn",
                   "lore.figures.the_hold.gideon", "lore.figures.the_hold.fia", "lore.figures.the_hold.d",
                   "lore.figures.the_hold.rogier", "lore.figures.the_hold.nepheli", "lore.figures.the_hold.diallos",
                   "lore.figures.the_hold.roderika", "lore.figures.the_hold.roderikas_gift",
                   "lore.figures.the_hold.twin_maidens",
                   "lore.figures.the_hold.ensha", "lore.figures.the_hold.dung_eater",
                   "lore.figures.the_hold.vyke",
                   "lore.history.age_of_the_tree.lake_wars", "lore.history.age_of_the_tree.godfreys_wars",
                   "lore.history.age_of_the_tree.before_the_war", "lore.history.age_of_the_tree.plenty",
                   "lore.history.age_of_the_tree.storm_king",
                   "lore.history.shattering.war", "lore.history.shattering.caelid_battle",
                   "lore.history.shattering.malenias_march", "lore.history.shattering.sieges",
                   "lore.history.shattering.ruins",
                   "lore.peoples.albinaurics.made_folk", "lore.peoples.ancients.night_folk", "lore.peoples.ancients.night_tale",
                   "lore.peoples.ancients.clay_priests", "lore.peoples.ancients.stone_lords",
                   "lore.peoples.ancients.beastmen", "lore.peoples.ancients.broken_city",
                   "lore.peoples.clergy.fire_monks", "lore.peoples.clergy.perfumers", "lore.peoples.clergy.godskins", "lore.peoples.clergy.pale_skins",
                   "lore.peoples.commoners.folk", "lore.peoples.commoners.miners", "lore.peoples.demi_humans.packs", "lore.peoples.giants.trolls",
                   "lore.peoples.homelands.land_of_reeds", "lore.peoples.homelands.badlands",
                   "lore.peoples.homelands.numen", "lore.peoples.homelands.this_land", "lore.peoples.homelands.no_ship",
                   "lore.peoples.homelands.eochaid",
                   "lore.peoples.invaders.bloody_fingers", "lore.peoples.jars.living_jars",
                   "lore.peoples.merchants.road_traders", "lore.peoples.merchants.bell_hunter",
                   "lore.peoples.misbegotten.servants", "lore.peoples.nobles.wandering",
                   "lore.peoples.nobles.hoslow",
                   "lore.peoples.omens.horned",
                   "lore.peoples.recusants.hunters_of_kin", "lore.peoples.soldiery.hosts",
                   "lore.peoples.soldiery.up_again", "lore.peoples.soldiery.kaiden", "lore.peoples.soldiery.helmed",
                   "lore.peoples.soldiery.banished", "lore.peoples.soldiery.militia",
                   "lore.peoples.soldiery.hound_knights",
                   "lore.peoples.sorcerers.academy_folk", "lore.peoples.sorcerers.crystal_folk",
                   "lore.peoples.sorcerers.joined", "lore.peoples.sorcerers.starcallers", "lore.places.altus.plateau",
                   "lore.places.altus.shaded_castle", "lore.places.altus.guard",
                   "lore.places.altus.caves", "lore.places.altus.tombs",
                   "lore.places.altus.rule",
                   "lore.places.altus.traders",
                   "lore.places.altus.wayside",
                   "lore.places.altus.peril",
                   "lore.places.altus.way_out",
                   "lore.places.altus.talk",
                   "lore.places.altus.animals",
                   "lore.places.caelid.rot_country", "lore.places.caelid.swamp", "lore.places.caelid.sellia",
                   "lore.places.caelid.highway", "lore.places.caelid.redmane_castle",
                   "lore.places.caelid.cathedral",
                   "lore.places.caelid.arena",
                   "lore.places.caelid.caves", "lore.places.caelid.tombs",
                   "lore.places.caelid.rule",
                   "lore.places.caelid.traders",
                   "lore.places.caelid.wayside",
                   "lore.places.caelid.way_out",
                   "lore.places.caelid.talk",
                   "lore.places.caelid.animals",
                   "lore.places.depths.roots",
                   "lore.places.dragonbarrow.heights", "lore.places.dragonbarrow.sanctum",
                   "lore.places.dragonbarrow.caves",
                   "lore.places.dragonbarrow.traders",
                   "lore.places.dragonbarrow.wayside",
                   "lore.places.dragonbarrow.way_out",
                   "lore.places.farum_azula.city", "lore.places.gelmir.mountain",
                   "lore.places.gelmir.fort_laiedd",
                   "lore.places.gelmir.hermit_village",
                   "lore.places.gelmir.caves",
                   "lore.places.gelmir.traders",
                   "lore.places.gelmir.wayside",
                   "lore.places.gelmir.way_out",
                   "lore.places.gelmir.talk",
                   "lore.places.gelmir.animals", "lore.places.gelmir.heat",
                   "lore.places.haligtree.tree", "lore.places.haligtree.tale",
                   "lore.places.leyndell.capital",
                   "lore.places.leyndell.wayside",
                   "lore.places.leyndell.peril",
                   "lore.places.limgrave.roads", "lore.places.limgrave.east_woods", "lore.places.limgrave.castle",
                   "lore.places.limgrave.church", "lore.places.limgrave.river", "lore.places.limgrave.shore",
                   "lore.places.limgrave.summonwater",
                   "lore.places.limgrave.fort_haight",
                   "lore.places.limgrave.burnt_ruins",
                   "lore.places.limgrave.third_church",
                   "lore.places.limgrave.sentinel_road",
                   "lore.places.limgrave.waypoint_ruins",
                   "lore.places.limgrave.south_gaol",
                   "lore.places.limgrave.caves", "lore.places.limgrave.tombs",
                   "lore.places.limgrave.traders",
                   "lore.places.limgrave.wayside",
                   "lore.places.limgrave.way_out",
                   "lore.places.limgrave.talk",
                   "lore.places.limgrave.animals",
                   "lore.places.liurnia.lake_country", "lore.places.liurnia.manor", "lore.places.liurnia.lift",
                   "lore.places.liurnia.shallows", "lore.places.liurnia.highways",
                   "lore.places.liurnia.church_of_vows", "lore.places.liurnia.albinauric_village",
                   "lore.places.liurnia.jarburg", "lore.places.liurnia.academy_ways",
                   "lore.places.liurnia.three_sisters",
                   "lore.places.liurnia.frenzy_tower", "lore.places.liurnia.ruins", "lore.places.liurnia.rays",
                   "lore.places.liurnia.caves", "lore.places.liurnia.tombs",
                   "lore.places.liurnia.rule",
                   "lore.places.liurnia.traders",
                   "lore.places.liurnia.wayside",
                   "lore.places.liurnia.way_out", "lore.places.liurnia.wading",
                   "lore.places.liurnia.talk",
                   "lore.places.liurnia.animals",
                   "lore.places.mountaintops.snows",
                   "lore.places.mountaintops.hidden_field",
                   "lore.places.mountaintops.caves", "lore.places.mountaintops.traders",
                   "lore.places.mountaintops.wayside",
                   "lore.places.mountaintops.wayside_snowfield",
                   "lore.places.mountaintops.animals",
                   "lore.places.raya_lucaria.academy",
                   "lore.places.raya_lucaria.peril",
                   "lore.places.roundtable.hold", "lore.places.roundtable.company",
                   "lore.places.roundtable.talk", "lore.places.roundtable.way_out", "lore.places.stormhill.hill",
                   "lore.places.stormhill.tower", "lore.places.stormhill.way_out",
                   "lore.places.stormveil.within", "lore.places.stormveil.peril",
                   "lore.places.stormveil.beyond",
                   "lore.places.underground.rivers",
                   "lore.places.underground.blood_palace", "lore.places.underground.traders",
                   "lore.places.volcano_manor.house",
                   "lore.places.weeping_peninsula.headland", "lore.places.weeping_peninsula.landmarks",
                   "lore.places.weeping_peninsula.caves", "lore.places.weeping_peninsula.tombs",
                   "lore.places.weeping_peninsula.rule",
                   "lore.places.weeping_peninsula.traders",
                   "lore.places.weeping_peninsula.wayside",
                   "lore.places.weeping_peninsula.talk",
                   "lore.places.weeping_peninsula.animals",
                   "lore.powers.blood.mother", "lore.powers.blood.blades",
                   "lore.powers.crucible.knights",
                   "lore.powers.death.deathroot", "lore.powers.death.sealed",
                   "lore.powers.dragons.communion", "lore.powers.dragons.ancient",
                   "lore.powers.erdtree.tree", "lore.powers.erdtree.light", "lore.powers.fingers.two_fingers",
                   "lore.powers.frenzy.yellow_madness", "lore.powers.frenzy.three_fingers",
                   "lore.powers.gods.greater_will", "lore.powers.gods.outer",
                   "lore.powers.golden_order.order",
                   "lore.powers.grace.tarnished", "lore.powers.grace.guidance", "lore.powers.grace.road",
                   "lore.powers.grace.passing", "lore.powers.grace.called_back",
                   "lore.powers.lessons.healing",
                   "lore.powers.lessons.warding",
                   "lore.powers.lessons.striking",
                   "lore.powers.lessons.against_the_dead",
                   "lore.powers.lessons.bolts",
                   "lore.powers.lessons.helps",
                   "lore.powers.lessons.night",
                   "lore.powers.lessons.blades",
                   "lore.powers.lessons.cold",
                   "lore.powers.lessons.stances",
                   "lore.powers.lessons.blows",
                   "lore.powers.lessons.pest_threads",
                   "lore.powers.moon_and_stars.stars",
                   "lore.powers.ring_and_runes.ring", "lore.powers.ring_and_runes.mending",
                   "lore.powers.rot.scarlet_rot",
                   "lore.powers.sorcery.glintstone", "lore.powers.sorcery.teachers",
                   "lore.powers.sorcery.first_masters", "lore.powers.sorcery.cast_out",
                   "lore.powers.spirits.ashes",
                   "lore.powers.writings.scrolls", "lore.powers.writings.books_of_fire",
                   "lore.powers.writings.books_of_the_fingers", "lore.powers.writings.books_of_the_capital",
                   "lore.powers.writings.hidden_books",
                   "lore.things.arms.storied", "lore.things.crafts.smithing",
                   "lore.things.crafts.battle_arts", "lore.things.crafts.poison_cure",
                   "lore.things.crafts.rot_cure",
                   "lore.things.crafts.wounds",
                   "lore.things.crafts.grease",
                   "lore.things.crafts.unalloyed_gold",
                   "lore.things.crafts.thrown", "lore.things.crafts.tailoring", "lore.things.crafts.deathblight",
                   "lore.things.flasks.tears", "lore.things.flasks.crystal_tears",
                   "lore.things.from_the_land.berries", "lore.things.from_the_land.herbs",
                   "lore.things.from_the_land.mushrooms", "lore.things.from_the_land.yellow_flowers",
                   "lore.things.from_the_land.lightning_flowers", "lore.things.from_the_land.sunflowers",
                   "lore.things.from_the_land.game", "lore.things.from_the_land.bones",
                   "lore.things.from_the_land.feathers", "lore.things.from_the_land.fireflies",
                   "lore.things.gathered.butterflies", "lore.things.gathered.blood_roses",
                   "lore.things.gathered.centipedes", "lore.things.gathered.cracked_crystal",
                   "lore.things.gathered.crystal_buds", "lore.things.gathered.dragonflies",
                   "lore.things.gathered.dragon_gravel", "lore.things.gathered.golden_dung",
                   "lore.things.gathered.grave_violets", "lore.things.gathered.hot_stones",
                   "lore.things.gathered.hunted_blood", "lore.things.gathered.light_stones",
                   "lore.things.gathered.lilies", "lore.things.gathered.poison_flowers",
                   "lore.things.gathered.red_leaves",
                   "lore.things.gathered.roe_and_eggs", "lore.things.gathered.root_resin",
                   "lore.things.gathered.smouldering_flower", "lore.things.gathered.string",
                   "lore.things.gathered.yellow_fruit",
                   "lore.things.keys_and_tokens.imp_seals",
                   "lore.things.keys_and_tokens.remembrances",
                   "lore.things.keys_and_tokens.memory_stones", "lore.things.keys_and_tokens.rune_arcs",
                   "lore.things.keys_and_tokens.bell_bearings",
                   "lore.things.wares.for_the_road", "lore.things.wares.for_makers", "lore.things.wares.arms",
                   "lore.things.wayside.map_pillars", "lore.things.wayside.pointing_statues",
                   "lore.things.wayside.waygates", "lore.things.wayside.trap_chests",
                   "lore.things.wayside.walking_tombs", "lore.things.wayside.updraughts",
                   "lore.things.wayside.golems", "lore.things.wayside.talismans", "lore.things.wayside.lone_towers", "lore.things.wayside.sky_stones",
                   "lore.things.wayside.sword_mounds",
                   "lore.things.wayside.marker_stones", "lore.things.wayside.lights",
                   "lore.things.wayside.stakes", "lore.things.wayside.skulls", "lore.things.wayside.false_walls"});
  // Forty-three files, by path: P10's two (the jar child and the young knight), P9's eight (the lake's six and the rot
  // country's two), P5's nine (Melina to Corhyn), P3's nine (the castle and the headland), P2's four (Alexander,
  // Blaidd, Patches, Varré), Boc's (P1), the pilot's and the Lantern-Keeper's (M2); and since S14.1.c's tenth batch
  // the voice's in the hunter's body, a file of its own (WHY§1234); and since S14.1.b's mid-game drafts, six from
  // their personas alone (Seluvis, Latenna, Albus, Jerren, Gurranq and Tanith; WHY§1253, WHY§1254); and the
  // prisoner's, from his first meeting (Lore's e167).
  std::vector<std::string> names;
  for (const NpcKnowledge& n : k->knowledge_files().npcs) {
    if (!n.belongs.file.starts_with("characters/")) names.push_back(n.npc);  // the personas' alone
  }
  CHECK(names == std::vector<std::string>{"albus", "alexander", "bernahl", "blaidd", "boc", "boggart", "corhyn", "d",
                                          "devin",
                                          "diallos", "dung_eater", "edgar", "enia", "fia", "gideon_ofnir", "gostoc",
                                          "gowry", "gurranq", "hewg", "hyetta", "iji", "irina", "jar_bairn", "jerren",
                                          "kale", "kenneth_haight", "lantern_keeper", "latenna", "melina", "millicent",
                                          "miriel", "nepheli_loux", "patches", "ranni", "roderika", "rogier", "rya",
                                          "sellen", "seluvis", "shabriri", "tanith", "thops", "varre", "yura"});
  const auto file = [&](std::string_view npc) -> const NpcKnowledge& {
    const auto& all = k->knowledge_files().npcs;
    const auto it = std::find_if(all.begin(), all.end(), [&](const NpcKnowledge& n) { return n.npc == npc; });
    REQUIRE_MESSAGE(it != all.end(), npc);
    return *it;
  };
  // P3's nine and P5's nine held lore derived from the persona's `[belongs]` alone (proposal 0009) until their tracks
  // came, the witch and the guide last (S14.1.c's ninth batch); no file now links its lore alone.
  // P2's four since their tracks landed (S14.1.c): the derived lore as above, and beside it their own road (block 3)
  // and their stakes and ties (block 5b), each opened by the persona's own track but a tie to a world stage held at
  // every stage (Varré's castle, which stands out to him; Gideon's three falls since Lore's W1); the file is still to be
  // read on Lore's sheet.
  // The road of the dead and the Hold's four (S14.1.c's second batch) the same way, each self line opened by its own
  // track.
  // Each read on its batch's sheet: P2's four on P11, the road of the dead on P12, the Hold's four on P13, the third
  // batch (the castle and the headland's four, and the blind traveller) on P15, and the fourth (the academy's two) on
  // P16, the fifth (the Manor's three) on P17, the sixth (the lake's cook and the rot country's two) on P23, and the
  // seventh (the smith, the reader and the jars' child) and the eighth (the royal house's smith and the hunter) on
  // P25, and the ninth (the witch and the guide) and the tenth (the voice in the hunter's body) on P26: none waits.
  // The sweep of places (tracks.md §32) changed four of them, read again on P32.
  // Sheet R2 (a line for each hole C9's first run found) gave eight of them a line each, read again on R2.
  for (const char* npc : {"alexander", "blaidd", "patches", "varre", "rogier", "d", "fia", "roderika", "nepheli_loux",
                          "gideon_ofnir", "corhyn", "gostoc", "kenneth_haight", "irina", "edgar", "hyetta", "sellen",
                          "thops", "rya", "diallos", "bernahl", "boggart", "gowry", "millicent", "hewg", "enia",
                          "jar_bairn", "iji", "yura", "melina", "ranni", "shabriri"}) {
    const NpcKnowledge& n = file(npc);
    const std::string_view v(npc);
    const bool swept = v == "d" || v == "nepheli_loux" || v == "corhyn" || v == "rya";
    const bool first = v == "alexander" || v == "blaidd" || v == "patches" || v == "varre";
    const bool dead = v == "rogier" || v == "d" || v == "fia";
    const bool hold = v == "roderika" || v == "nepheli_loux" || v == "gideon_ofnir" || v == "corhyn";
    const bool castle =
        v == "gostoc" || v == "kenneth_haight" || v == "irina" || v == "edgar" || v == "hyetta";
    const bool academy = v == "sellen" || v == "thops";
    const bool manor = v == "rya" || v == "diallos" || v == "bernahl";
    const bool rot = v == "boggart" || v == "gowry" || v == "millicent";
    const bool sixteen = v == "hewg" || v == "enia" || v == "jar_bairn" || v == "iji" || v == "yura";
    const bool holes = v == "roderika" || v == "hyetta" || v == "sellen" || v == "gowry" ||
                       v == "millicent" || v == "hewg" || v == "melina" || v == "shabriri";
    // B33 (what an offer or an errand needs) changed twelve of them, read again on that sheet.
    const bool offers = v == "gideon_ofnir" || v == "sellen" || v == "yura" || v == "boggart" || v == "rya" ||
                        v == "bernahl" || v == "hyetta" || v == "gowry" || v == "ranni" || v == "blaidd" ||
                        v == "iji" || v == "d";
    // B54 (what no one knows) gave the finger reader her line on who broke the Ring.
    // B60 (the first hours) gave three of them the line that their first meeting asks for.
    const bool hours = v == "varre" || v == "roderika" || v == "ranni";
    // B64 (the middle of the game) gave six of them the line that the player comes to them for.
    const bool middle = v == "boggart" || v == "rya" || v == "blaidd" || v == "diallos" || v == "ranni" ||
                        v == "gideon_ofnir";
    // B65 (the late game) did the same for four, two of them B64's.
    const bool late = v == "enia" || v == "rya" || v == "corhyn" || v == "ranni";
    // B73 (the first hours again) gave two of them a line, and said two more plainly.
    const bool again = v == "enia" || v == "nepheli_loux" || v == "ranni" || v == "roderika";
    // B75 (the middle and the late hours) gave one of these the name of the master he speaks of.
    const bool ash = v == "corhyn";
    // B83 (the girl in the shack) gave one of them the line on her name.
    const bool name = v == "roderika";
    // B92 (what the sellers sell) gave three of them their stock, by topic.
    const bool sells = v == "patches" || v == "gostoc" || v == "iji";
    // B93 gave two of them what a buyer asks for in vain.
    const bool lacks = v == "patches" || v == "gostoc";
    // B95 (what the teachers teach) gave eight of these their lessons, by topic; the ninth, Miriel, has a file for it alone.
    const bool teaches = v == "sellen" || v == "corhyn" || v == "rogier" || v == "bernahl" || v == "d" || v == "thops" ||
                         v == "gowry" || v == "seluvis";
    CHECK_MESSAGE(n.review == (teaches   ? "B95-what-the-teachers-teach"
                               : lacks   ? "B93-what-they-have-not-got"
                               : sells   ? "B92-what-the-sellers-sell"
                               : name    ? "B83-the-girl-in-the-shack"
                               : ash     ? "B75-the-middle-hours"
                               : again   ? "B73-the-first-hours"
                               : late    ? "B65-the-late-game"
                               : middle  ? "B64-the-middle-of-the-game"
                               : hours   ? "B60-the-first-hours"
                               : offers  ? "B33-what-they-offer-to-tell"
                               : holes   ? "R2-a-line-for-each-hole"
                               : swept   ? "P32-the-sweep-of-places"
                               : first   ? "P11-the-first-stage-tracks"
                               : dead    ? "P12-the-road-of-the-dead"
                               : hold    ? "P13-the-holds-four"
                               : castle  ? "P15-the-castle-and-the-headland"
                               : academy ? "P16-the-academys-people"
                               : manor   ? "P17-the-manors-people"
                               : rot     ? "P23-the-fifteenth-batch"
                               : sixteen ? "P25-batches-sixteen-and-seventeen"
                                         : "P26-the-witch-the-guide-and-the-voice"),
                  n.npc);
    // A step's own flag beside its `since`, where a later stage can follow without it, or a step passed: the persona's own
    // steps only.
    const std::string own_step = "('" + n.npc.substr(0, n.npc.find('_')) + ".";
    std::size_t derived = 0, own = 0;
    for (const Segment& s : n.segments) {
      if (s.derived) {
        ++derived;
        CHECK_MESSAGE(s.block == UnitBlock::Known, n.npc);
        CHECK_MESSAGE(s.mode == UnitMode::Topic, n.npc);
        continue;
      }
      ++own;
      const std::string at = n.npc + "." + s.id;
      // A seller's stock (B92) is block 7's and no step of a road: the lists by topic, what the shop has not got always (V34).
      if (sells && s.id.rfind("stock", 0) == 0) {
        CHECK_MESSAGE(s.block == UnitBlock::Known, at);
        CHECK_MESSAGE(s.mode == (s.id == "stock_lacks" ? UnitMode::Always : UnitMode::Topic), at);
        continue;
      }
      // A teacher's lessons (B95): block 7's, by topic alone. V36: a line of them in every prompt is talked of unasked.
      if (teaches && (s.id.rfind("taught", 0) == 0 || s.id.rfind("arts", 0) == 0)) {
        CHECK_MESSAGE(s.block == UnitBlock::Known, at);
        CHECK_MESSAGE(s.mode == UnitMode::Topic, at);
        continue;
      }
      // What they say of themselves when asked (B106, held to V41): block 7's, by the asking alone. Its text speaks to
      // them (KN8), and it waits on whatever step makes it true, another's among them.
      if (s.id.rfind("me_", 0) == 0) {
        CHECK_MESSAGE(s.block == UnitBlock::Known, at);
        CHECK_MESSAGE(s.mode == UnitMode::Asked, at);
        continue;
      }
      // How they first met the Tarnished (V45), and what they gave them (B217): block 7's, by topic alone, so that no
      // small talk holds it. A gift is found by its name too, in the newest line only.
      if (s.id == "met_first" || s.id == "gave") {
        CHECK_MESSAGE(s.wares.empty() == (s.id == "met_first"), at);
        CHECK_MESSAGE(s.block == UnitBlock::Known, at);
        CHECK_MESSAGE(s.mode == UnitMode::Topic, at);
        continue;
      }
      CHECK_MESSAGE(s.block != UnitBlock::Known, at);
      const bool tracked = std::all_of(s.when.source.begin(), s.when.source.end(), [&](const std::string& c) {
        return c.rfind("during('", 0) == 0 || c.rfind("since('", 0) == 0 || c.rfind("flag" + own_step, 0) == 0 ||
               c.rfind("passed" + own_step, 0) == 0;
      });
      // A tie to a world stage held at every stage (Varré's castle, Gideon's three falls, W1 §3): the world stage gates it.
      const bool world_tie = s.block == UnitBlock::News && s.news && !s.news->own && s.news->item.rfind("w:", 0) == 0 &&
                             s.when.source == std::vector<std::string>{"true"};
      CHECK_MESSAGE((tracked || world_tie), at);
    }
    CHECK_MESSAGE(derived > 0, n.npc);
    CHECK_MESSAGE(own > 0, n.npc);
  }
  // Boc's first file (P1): his craft always; his own road from his track (S14.1.c), each self line opened by one of
  // his stages; the rest is derived from his persona's `[belongs]` (proposal 0009), his kin among it from inside
  // (sheet I1), and he has no news of his own yet.
  const NpcKnowledge& boc = file("boc");
  CHECK(boc.npc == "boc");
  // P1-boc read block 7, P11 block 3 (S14.1.c), B33 its first line, and B73 added the tree he was.
  CHECK(boc.review == "B73-the-first-hours");
  REQUIRE(boc.segments.size() > 10);
  CHECK(boc.segments[0].id == "craft");
  const std::vector<std::string> road = {"robbed", "as_a_tree", "beaten", "service", "gold_needle", "as_he_is", "at_queens_door"};
  for (std::size_t i = 0; i < boc.segments.size(); ++i) {
    CHECK(boc.segments[i].block != UnitBlock::News);
    CHECK(boc.segments[i].derived == (i >= 12));  // eight of his road and craft, two of himself (B106), two of the Tarnished (B117, V45)
    if (i >= 1 && i <= 7) {
      CHECK(boc.segments[i].id == road[i - 1]);
      CHECK(boc.segments[i].block == UnitBlock::Self);
    }
  }
  CHECK(std::any_of(boc.segments.begin(), boc.segments.end(), [](const Segment& s) { return s.inside; }));
  const NpcKnowledge& kale = file("kale");
  CHECK(kale.npc == "kale");
  REQUIRE(kale.segments.size() >= 2);
  CHECK(kale.segments[0].id == "star");
  CHECK(kale.segments[0].news->item == "w:star_fallen");
  CHECK(kale.segments[1].id == "castle");
  CHECK(kale.segments[1].news->item == "w:castle_fallen");
  for (const Segment& s : kale.segments) {
    if (s.block != UnitBlock::News) continue;  // block 7's segments: M2's tests
    CHECK((s.id == "star" || s.id == "castle"));
    CHECK(s.block == UnitBlock::News);
    CHECK_FALSE(s.news->own);
    CHECK_FALSE(s.certainty.has_value());  // prominence and his line only, as the tie it was
    CHECK(s.spoiler == 1);
  }
  // His own lines, as the eval's probes read them: through the engine, whichever file holds them.
  const auto lines = k->news_lines(*k->subject("kale"));
  REQUIRE(lines.size() == 2);
  CHECK(lines[0].first == "w:star_fallen");
  CHECK(lines[1].first == "w:castle_fallen");
  // No persona file writes a tie any longer.
  for (const ContentFile& f : builtin_content()) {
    if (f.path.rfind("personas/", 0) == 0) CHECK_MESSAGE(f.text.find("[[awareness.tie]]") == std::string::npos, f.path);
  }
}

TEST_CASE("M1: the pack's hash covers the knowledge files, the library's and the NPCs' alike") {
  const std::vector<ContentFile> files = units_files();
  const auto hash_with = [&](const std::string& path, const std::string& from, const std::string& to) {
    std::vector<ContentFile> changed = files;
    bool found = false;
    for (ContentFile& f : changed) {
      if (f.path != path) continue;
      const auto at = f.text.find(from);
      REQUIRE_MESSAGE(at != std::string::npos, from);
      f.text.replace(at, from.size(), to);
      found = true;
    }
    REQUIRE_MESSAGE(found, path);
    auto pack = load_content(changed);
    REQUIRE(pack.has_value());
    return pack->hash;
  };
  auto base = load_content(files);
  REQUIRE(base.has_value());
  CHECK(hash_with("knowledge/npcs/kale.toml", "shook the land", "shook the hills") != base->hash);
  CHECK(hash_with("knowledge/npcs/test_tollwarden.toml", "two coins", "three coins") != base->hash);
  CHECK(hash_with("knowledge/lore/things/test_bridge.toml", "A stone bridge", "A timber bridge") != base->hash);
  // The same files give the same hash, and a file the pack only carries (a world file) is, as before, not in it.
  CHECK(hash_with("knowledge/npcs/kale.toml", "shook the land", "shook the land") == base->hash);
  CHECK(hash_with("world/stages.toml", "a star come down out of the sky", "a star come down from the sky") == base->hash);
}

TEST_CASE("K1: the library's schema, caps and ids are refused in fixed words") {
  check_refused({
      {"an unknown key", kBridge, "ids     = [900001]", "ids     = [900001]\ncolour  = \"grey\"", "has an unknown key"},
      {"schema 1 only", kBridge, "schema = 1", "schema = 2", "schema: must be a whole number from 1 to 1"},
      {"the id agrees with the file", kBridge, "lore.things.test_bridge.gully_ford\"", "lore.places.liurnia.gully_ford\"",
       "must be lore.<category>.<subcategory>.<slug>, as its file is named"},
      {"ids are unique", kBridge, "lore.things.test_bridge.gully_ford\"", "lore.things.test_bridge.toll_bridge\"",
       "is not unique in the library"},
      {"when is required", kAge, "when    = [\"flag('story.erdtree_burned')\", \"boss('morgott')\"]\n", "", "entry[0].when: is missing"},
      {"at most four criteria", kAge, "\"boss('morgott')\"]", "\"boss('morgott')\", \"true\", \"runes >= 1\", \"runes >= 2\"]",
       "entry[0].when"},
      {"spoiler is required", kAge, "spoiler = 2\n", "", "entry[0].spoiler: is missing"},
      {"spoiler 0 to 3", kAge, "spoiler = 2", "spoiler = 4", "entry[0].spoiler: must be a whole number from 0 to 3"},
      {"at least two topics", kAge, "[\"fire\", \"smoke\", \"burning\"]", "[\"fire\"]", "entry[0].topics"},
      {"a text of 300 characters", kAge, "Smoke stands", repeat("Smoke stands ", 24), "entry[0].text: is longer than 300 characters"},
      {"a text or parts", kAge, "text    = \"Smoke", "note    = \"Smoke", "entry[0]: needs a text or its parts"},
      {"a part's spoiler", kFolk, "spoiler = 0", "spoiler = 2", "entry[0].part[1].spoiler: at least its parent's"},
      {"a version's spoiler", kBridge, "when = [\"world('queen_fallen')\"]", "when = [\"world('queen_fallen')\"]\n    spoiler = 0",
       "entry[0].part[1].version[0].spoiler: at least its part's"},
      {"a version of one who has left, without the name", kBridge, "when = [\"world('queen_fallen')\"]",
       "when = [\"world('queen_fallen')\"]\n    left = true",
       "entry[0].part[1].version[0].left: only of a part with a `named`"},
      {"base is the entry's own text", kBridge, "id     = \"watch\"", "id     = \"base\"", "base is the name of the parent's own text"},
      {"part ids are unique", kBridge, "id      = \"repairs\"", "id      = \"watch\"", "entry[0].part[1].id: is not unique in its parent"},
      {"a text or versions, never both", kBridge, "id     = \"watch\"", "id     = \"watch\"\n  text   = \"Both.\"",
       "holds one text or its versions, never both"},
      {"a part needs a text", kFolk, "  text = \"The wardens of the bridge", "  note = \"The wardens of the bridge", "unknown key"},
      {"silent is for versions", kFolk, "topics  = [\"oath\"]", "topics  = [\"oath\"]\n  silent  = true",
       "entry[0].part[1].silent: only a part with versions can be silent"},
      {"a version needs its criteria", kBridge, "    when = [\"true\"]\n", "", "entry[0].part[0].version[0].when: is missing"},
      {"see resolves", kBridge, "see     = [\"lore.things.test_bridge.toll_bridge#watch\"]", "see     = [\"lore.things.test_bridge.toll_bridge#gate\"]",
       "entry[1].see[0]: names no entry or part of the library"},
      {"about is a figure's", kBridge, "ids     = [900001]", "about   = \"test_stake\"", "about: only a figures entry tells of a profile"},
      {"a name needs whom it is of", kAge, "spoiler = 2", "spoiler = 2\ncalled  = \"Smoke\"", "entry[0].called: needs the entry's about"},
      {"an entry's name is its own text's", kFolk, "spoiler = 0", "spoiler = 0\ncalled  = \"Tam\"",
       "entry[0].called: is the name in the entry's own text: a part has its own"},
      {"content is base or dlc", kStrangers, "content = \"base\"", "content = \"both\"", "entry[0].content"},
      {"ids are whole numbers", kBridge, "ids     = [900001]", "ids     = [\"nine\"]", "entry[0].ids"},
      {"shipped entries are reviewed", kBridge, "review  = \"fixture\"\ntext    = \"A stone", "text    = \"A stone",
       "a shipped entry records how it was drafted and its review"},
  });
}

TEST_CASE("K1: an entry holds at most eight parts, its own text among them") {
  std::string parts;
  for (int i = 0; i < 8; ++i) parts += "\n  [[entry.part]]\n  id = \"p" + std::to_string(i) + "\"\n  text = \"One more part.\"\n";
  const auto errors = units_errors_with(kAge, "text    = \"Smoke", "text    = \"Smoke");
  CHECK(errors.empty());
  const auto many = units_errors([&](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == kAge) f.text += parts;
    }
  });
  CHECK_MESSAGE(any_has(many, "entry[0]: holds more than 8 parts, its own text among them"), joined(many));
}

TEST_CASE("K1: a library file's place is its category and subcategory") {
  const std::string entry = "schema = 1\n[[entry]]\nid = \"lore.CAT.SUB.rain\"\nwhen = [\"true\"]\nspoiler = 0\n"
                            "topics = [\"rain\", \"weather\"]\ndrafted = \"hand\"\nreview = \"fixture\"\ntext = \"It rains.\"\n";
  const auto with = [&](std::string category, std::string sub) {
    std::string text = entry;
    text.replace(text.find("CAT"), 3, category);
    text.replace(text.find("SUB"), 3, sub);
    return text;
  };
  CHECK(units_errors_adding("knowledge/lore/customs/weather.toml", with("customs", "weather")).empty());
  auto errors = units_errors_adding("knowledge/lore/weather/rain.toml", with("weather", "rain"));
  CHECK_MESSAGE(any_has(errors, "is in no category of the library"), joined(errors));
  errors = units_errors_adding("knowledge/lore/places/nowhere.toml", with("places", "nowhere"));
  CHECK_MESSAGE(any_has(errors, "a place's subcategory is a region of regions.toml"), joined(errors));
  errors = units_errors_adding("knowledge/lore/customs.toml", with("customs", "weather"));
  CHECK_MESSAGE(any_has(errors, "a library file is knowledge/lore/<category>/<subcategory>.toml"), joined(errors));
  errors = units_errors_adding("knowledge/lore/customs/trade/weather.toml", with("customs", "weather"));
  CHECK_MESSAGE(any_has(errors, "a library file is knowledge/lore/<category>/<subcategory>.toml"), joined(errors));
  errors = units_errors_adding("knowledge/npcs/west/test_stake.toml", "schema = 1\nnpc = \"test_stake\"\n");
  CHECK_MESSAGE(any_has(errors, "a personal file is knowledge/npcs/<id>.toml"), joined(errors));
}

TEST_CASE("K1: a personal file's schema, caps and the rules of each block are refused in fixed words") {
  check_refused({
      {"an unknown key", kWarden, "priority  = 80", "priority  = 80\ncolour    = \"grey\"", "has an unknown key"},
      {"npc is the file's name", kWarden, "npc    = \"test_tollwarden\"", "npc    = \"test_stake\"", "npc: must be the file's name"},
      {"segment ids are unique", kWarden, "id        = \"bridge\"", "id        = \"post\"", "segment[1].id: is not unique in its file"},
      {"when is required", kWarden, "id        = \"bridge\"\nwhen      = [\"true\"]", "id        = \"bridge\"", "segment[1].when: is missing"},
      {"block is one of three", kWarden, "block = \"self\"", "block = \"lore\"", "segment[4].block"},
      {"a known segment's certainty", kWarden, "mode      = \"always\"\ncertainty = \"fact\"", "mode      = \"always\"",
       "segment[0].certainty: a known segment needs one"},
      {"priority 0 to 100", kWarden, "priority  = 80", "priority  = 101", "segment[0].priority"},
      {"a known text of 300 characters", kWarden, "The toll at the bridge", repeat("The toll at the bridge ", 14),
       "segment[0].text: is longer than 300 characters"},
      {"a known segment holds something", kWarden,
       "link      = [\"lore.things.test_bridge.toll_bridge\", \"lore.peoples.tollfolk.wardens#trade\"]", "ephemeral = false",
       "segment[1]: needs a text, its parts or a link"},
      {"a unit by topic has topics", kWarden, "topics    = [\"watch\", \"guard\"]", "topics    = [\"watch\"]",
       "segment[2].topics: a unit chosen by topic needs at least 2 topics"},
      {"a link resolves", kWarden, "\"lore.peoples.tollfolk.wardens#trade\"]", "\"lore.peoples.tollfolk.wardens#cord\"]",
       "segment[1].link[1]: names no entry or part of the library"},
      {"a link is a reference", kWarden, "\"lore.peoples.tollfolk.wardens#trade\"]", "\"wardens\"]",
       "segment[1].link[1]: names no entry or part of the library"},
      {"a stand-in resolves", kWarden, "over      = [\"lore.things.test_bridge.toll_bridge#watch\"]", "over      = [\"lore.things.test_bridge.gate\"]",
       "segment[2].over[0]: names no entry or part of the library"},
      {"a stand-in has its own text", kWarden,
       "text      = \"The castle's men will be back on the bridge before the season turns.\"",
       "link      = [\"lore.things.test_bridge.gully_ford\"]", "segment[2].over: a stand-in needs its own text"},
      {"news fields are a news segment's", kWarden, "priority  = 30", "news      = \"w:star_fallen\"", "segment[3].news: a news segment's only"},
      {"a self segment takes no certainty", kWarden, "block = \"self\"", "block = \"self\"\ncertainty = \"fact\"",
       "segment[4].certainty: a known segment's only"},
      {"a self segment links nothing", kWarden, "block = \"self\"", "block = \"self\"\nlink = [\"lore.things.test_bridge.toll_bridge\"]",
       "segment[4].link: a known segment's only"},
      {"a self text of 80 words", kWarden, "You have kept the toll", repeat("You have kept the toll ", 17),
       "segment[4].text: is longer than 80 words"},
      {"a self part's spoiler", kWarden, "id    = \"keeper\"\nblock = \"self\"", "id    = \"keeper\"\nblock = \"self\"\nspoiler = 2",
       "segment[4].part[0].spoiler: at least its parent's"},
      {"a news segment names its item", kWarden, "news    = \"w:star_fallen\"\n", "", "segment[5].news: a news segment names its item"},
      {"a news item is a world stage or a track", kWarden, "news    = \"w:star_fallen\"", "news    = \"star_fallen\"",
       "segment[5].news: must be w:<world stage> or q:<track>"},
      {"a news line of 25 words", kWarden, "A star came down", repeat("A star came ", 7) + "down",
       "segment[5].text: is longer than 25 words"},
      {"a news line of 160 characters", kWarden, "no cart crossed the bridge that day", "no cart crossed thatdaynorthenextnorthedayafterthat" + repeat("x", 80),
       "segment[5].text: is longer than 160 characters"},
      {"a news segment holds no parts", kWarden, "spoiler = 1\ntext    = \"A star",
       "spoiler = 1\n  [[segment.part]]\n  id = \"more\"\n  text = \"More.\"\n[[segment]]\nid = \"x\"\nwhen = [\"true\"]\nblock = \"self\"\ntext    = \"A star",
       "segment[5].part: a news segment holds one line and no parts"},
      {"a news segment takes no mode", kWarden, "news    = \"w:star_fallen\"", "news    = \"w:star_fallen\"\nmode    = \"always\"",
       "segment[5].mode: a known segment's only"},
      {"from is a track's", kWarden, "news    = \"w:star_fallen\"", "news    = \"w:star_fallen\"\nfrom    = \"castle_news\"",
       "segment[5].from: a track's news only"},
      {"own takes no certainty", kWarden, "news    = \"w:star_fallen\"", "news    = \"w:star_fallen\"\nby      = \"own\"\ncertainty = \"fact\"",
       "segment[5].certainty: what is its own is held as fact, and takes none"},
      {"a track's news needs a certainty", kWarden, "from      = \"castle_news\"\ncertainty = \"rumour\"", "from      = \"castle_news\"",
       "segment[6].certainty: a track's news needs one"},
      {"a track's news has no line", kWarden, "from      = \"castle_news\"", "from      = \"castle_news\"\ntext      = \"You heard.\"",
       "segment[6].text: only a world stage's news has its own line"},
      {"own is for a world stage", kWarden, "from      = \"castle_news\"", "by        = \"own\"", "segment[6].by: own is for a world stage"},
      {"basis is flag or played", kWarden, "from      = \"castle_news\"", "basis     = \"heard\"", "segment[6].basis"},
  });
}

TEST_CASE("B212: what somebody sells is found by its own name: a segment's `wares`") {
  const auto with = [](const char* segment) {
    return [segment](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kStake) f.text += segment;
      }
    };
  };
  std::vector<ContentFile> files = units_files();
  with("\n[[segment]]\nid = \"stall\"\nwhen = [\"true\"]\ncertainty = \"fact\"\ntopics = [\"trade\", \"stock\"]\n"
       "wares = [\"brass kettle\", \"kettles\"]\ntext = \"For sale is a brass kettle.\"\n")(files);
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE_MESSAGE(k.has_value(), (k ? std::string() : describe(k.error().front())));
  const NpcKnowledge* const npc = k->knowledge_files().npc("test_stake");
  REQUIRE(npc != nullptr);
  const Segment& stall = npc->segments.back();
  CHECK(stall.topics == std::vector<std::string>{"trade", "stock"});
  CHECK(stall.wares == std::vector<std::string>{"brass kettle", "kettles"});

  // Its wares find a list; they don't stand in for the words of trade that do as well.
  auto errors = units_errors(with("\n[[segment]]\nid = \"stall\"\nwhen = [\"true\"]\ncertainty = \"fact\"\n"
                                  "topics = [\"trade\"]\nwares = [\"brass kettle\"]\ntext = \"Kettles for sale.\"\n"));
  CHECK_MESSAGE(any_has(errors, "needs at least 2 topics"), joined(errors));
  errors = units_errors(with("\n[[segment]]\nid = \"stall\"\nwhen = [\"true\"]\ncertainty = \"fact\"\n"
                             "topics = [\"trade\", \"kettle\"]\nwares = [\"kettle\"]\ntext = \"Kettles for sale.\"\n"));
  CHECK_MESSAGE(any_has(errors, "is a search word of its unit already"), joined(errors));
  errors = units_errors(with("\n[[segment]]\nid = \"stall\"\nwhen = [\"true\"]\nblock = \"self\"\n"
                             "wares = [\"kettle\"]\ntext = \"You sell kettles.\"\n"));
  CHECK_MESSAGE(any_has(errors, "wares: a known segment's only"), joined(errors));
}

TEST_CASE("K1: a personal file names a persona or a character, and holds 16 KB and 48 segments at most") {
  // The toll-warden is no persona: without the characters' list its file names no one the content holds, and is left
  // unread with a note, as a persona file the index does not list is (an index laid over the shipped one does this,
  // and the player's doing never refuses a load).
  {
    const std::vector<ContentFile> files = units_files();
    auto pack = load_content(files);
    REQUIRE(pack.has_value());
    auto k = Knowledge::build(*pack);
    REQUIRE_MESSAGE(k.has_value(), (k ? std::string() : describe(k.error().front())));
    CHECK(k->knowledge_files().npc("test_tollwarden") == nullptr);
    CHECK(k->knowledge_files().npc("test_stake") != nullptr);
    REQUIRE(k->notes().size() == 1);
    CHECK(k->notes()[0].unheld);
    CHECK(describe(k->notes()[0].at) ==
          "knowledge/npcs/test_tollwarden.toml:0: npc: names no persona or character of the content: the file is left unread");
  }

  auto errors = units_errors([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == kStake) f.text += "\n# " + std::string(kNpcKnowledgeMaxBytes, 'x') + "\n";
    }
  });
  CHECK_MESSAGE(any_has(errors, "knowledge/npcs/test_stake.toml"), joined(errors));
  CHECK(errors.size() == 1);

  errors = units_errors([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path != kStake) continue;
      for (int i = 0; i < 45; ++i) {
        f.text += "\n[[segment]]\nid = \"s" + std::to_string(i) + "\"\nwhen = [\"true\"]\nblock = \"self\"\ntext = \"You wait.\"\n";
      }
    }
  });
  CHECK_MESSAGE(any_has(errors, "segment"), joined(errors));

  // A persona the player turned off leaves its knowledge file unread, as its persona file is.
  errors = units_errors([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == "identity/personas.toml" && f.origin == ContentOrigin::Override) f.text += "enabled = false\n";
      if (f.path == kStake) f.text += "\n[[segment]]\nid = \"road\"\nwhen = [\"true\"]\n";  // an error, were it read
    }
  });
  CHECK_MESSAGE(errors.empty(), joined(errors));
}

TEST_CASE("O216: the shipped great foes, Lore's forty-three, with the bars the names check gave, read on Lore's P20") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  const KnowledgeFiles& files = k->knowledge_files();
  REQUIRE(files.has_foes);
  CHECK(files.foes_drafted == "assisted");
  CHECK(files.foes_review == "P20-the-great-foes-file");
  REQUIRE(files.foes.size() == 43);
  std::size_t bosses = 0, regions = 0, personas = 0;
  std::vector<std::string> unknown;  // whose fight shows no bar
  for (const KnowledgeFiles::Foe& f : files.foes) {
    if (f.bars.empty() && f.boss.empty()) unknown.push_back(f.key);
    CHECK_MESSAGE(!f.ground.empty(), f.key);
    bosses += f.boss.empty() ? 0 : 1;
    regions += f.region.empty() ? 0 : 1;
    if (!f.persona.empty()) {
      ++personas;
      CHECK(f.key == "gideon");
      CHECK(f.persona == "gideon_ofnir");
      CHECK(f.title.empty());
      CHECK(f.faced.empty());
    } else {
      CHECK_MESSAGE(!f.title.empty(), f.key);
      CHECK_MESSAGE(!f.faced.empty(), f.key);
    }
  }
  CHECK(unknown == std::vector<std::string>{"earth_shadow"});
  CHECK(bosses == 12);
  CHECK(regions == 0);  // every fight has a number of its own (y1.56)
  CHECK(personas == 1);
  CHECK(files.foes.front().key == "bridge_omen");
  // Their bars, by the names check (WHY§1661): by the entry's own numbers, or by the boss bosses.toml gives a number.
  // A name that stands on several fights has a number for each, so no region is asked for.
  const auto key = [&](std::int32_t bar, std::string_view region) {
    const KnowledgeFiles::Foe* f = k->foe_of(std::vector<std::int32_t>{bar}, region);
    return f == nullptr ? std::string() : f->key;
  };
  CHECK(key(902130000, "") == "bridge_omen");
  CHECK(key(904710000, "") == "manor_lord");  // the serpent's bar and the man's are one fight's
  CHECK(key(904710001, "volcano_manor") == "manor_lord");
  CHECK(key(902200000, "") == "within_erdtree");
  CHECK(key(904720002, "") == "gold_warrior");  // the likeness's; the first lord's own bars are his
  CHECK(key(904720001, "") == "first_lord");
  CHECK(key(903570000, "") == "temple_one");
  CHECK(key(903575000, "") == "hooded_pair");
  CHECK(key(904950600, "") == "drowned_mariner");
  CHECK(key(904950601, "").empty());  // the lake country's, no step of the road
  CHECK(key(132400, "") == "gideon");
  CHECK(key(903320000, "") == "silver_double");
  CHECK(key(132500, "") == "root_champions");  // under another's name, and it is their fight all the same
  CHECK(key(902100301, "") == "catacomb_assassin");
  CHECK(key(904340540, "") == "cellar_keeper");
  CHECK(key(904340541, "").empty());
  CHECK(key(904100, "limgrave").empty());
}
