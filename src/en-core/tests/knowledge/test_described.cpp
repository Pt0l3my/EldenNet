// Who and what a question describes and doesn't name ("Who's the old one-legged commander at Castle Sol?"), over the
// shipped library: the fifty questions of trial V70, drawn by lot from those of two readers who had the names alone, and
// the line that answers each. What a word is worth falls as the library grows, for more lines hold it, and the bars it is
// held against stay (kLooksSum): five of the fifty were lost so between 278 entries and 462, with no test to say it. A
// line lost here means that a bar wants looking at, or that the line wants a word more.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/conversation.hpp"  // clean_line
#include "en/core/knowledge.hpp"
#include "../test_files.hpp"

using namespace en;
using namespace en::core;

namespace {

struct Described {
  std::string_view npc, asked;
  std::string_view line, or_line;  // what answers it: how the id begins, after "lore."
  bool found;                      // and whether it does today; one that begins to is a gain, to be written here
};
constexpr auto kFifty = std::to_array<Described>({
    {"kale", "Who are the tall pale guys with black fire?",
     "peoples.clergy.godskins", "peoples.clergy.pale_skins", true},
    {"kale", "The hooded sellers with donkeys, what's their deal?", "peoples.merchants.road_traders", "", true},
    {"kale", "The big grey brute pulling a carriage, what is it?",
     "peoples.giants.trolls", "customs.roads.carriages", true},
    {"kale", "Who are all these ragged people shuffling around aimlessly?", "peoples.commoners.folk", "", true},
    {"kale", "Who's the knight with the gold and silver twin armour?", "figures.the_hold.d", "", false},
    {"kale", "Who was that bald guy who tricked me with a chest?", "figures.as_found.patches", "", true},
    {"kale", "The big brute with the iron bucket head and flail?", "peoples.soldiery.helmed", "", true},
    {"kale", "What's the big tree guardian swinging a giant staff?", "powers.erdtree.tree#keepers", "", true},
    {"kale", "Who's the old woman in the chair beside the two giant fingers?", "figures.the_hold.enia", "", false},
    {"kale", "The shiny glass-like guys that barely take damage, what are they?",
     "peoples.sorcerers.crystal_folk", "", true},
    {"gostoc", "Who's the old one-legged commander at Castle Sol?", "figures.road.niall", "", true},
    {"gostoc", "What's the giant ball of faces shooting magic?", "peoples.sorcerers.joined", "", true},
    {"gostoc", "The woman who wanted a letter taken to her father, who?", "figures.as_found.irina", "", true},
    {"gostoc", "Who's the woman with the golden arm and leg?", "figures.golden_lineage.malenia", "", true},
    {"gostoc", "Those dead warriors that keep reviving with a blue glow, what?", "beasts.the_dead.risen", "", true},
    {"gostoc", "The little demi-human who wants to sew my clothes, who's he?", "figures.as_found.boc", "", true},
    {"gostoc", "That big yellow horse rider with the halberd that flattened me, what?",
     "places.limgrave.sentinel_road#rider", "", true},
    {"gostoc", "Who's the loud noble shouting from on top of the ruins?", "figures.as_found.kenneth", "", true},
    {"gostoc", "What are those little stone goblins with masks in catacombs?",
     "beasts.horrors.imps", "customs.burial.rites#catacombs", true},
    {"gostoc", "Why is that big vase trying to punch me?", "peoples.jars.living_jars", "", true},
    {"thops", "The scrawny ape-like folk in the caves, what are they?", "peoples.demi_humans.packs", "", true},
    {"thops", "What are those frail pale old people crawling around?", "peoples.albinaurics.made_folk", "", true},
    {"thops", "The masked brute with two jagged choppers in the village?", "peoples.omens.horned#hunters", "", true},
    {"thops", "The dark rock-skinned giant with a sword in the tunnel?", "peoples.ancients.stone_lords", "", true},
    {"thops", "That alien scorpion bison thing from the crater, what is it?", "beasts.horrors.star_beasts", "", true},
    {"thops", "The nasty finger spider things in the manor, what are they?", "beasts.horrors.creeping_hands", "", true},
    {"thops", "The huge stone church thing with bells that stomps, what is it?",
     "things.wayside.walking_tombs", "", false},
    {"thops", "The weird sage who wants me to find a needle, who?", "figures.as_found.gowry", "", true},
    {"thops", "Who are those frail old lords wandering in fancy robes?", "peoples.nobles.wandering", "", false},
    {"thops", "That enormous shelled pincer thing by the lake, what is it?", "beasts.shore_and_marsh", "", true},
    {"gideon_ofnir", "That multi-limbed monster with swords that killed me in the chapel, what?",
     "places.stormveil", "", true},
    {"gideon_ofnir", "The guy wanting a second academy key to study, who's that?", "figures.as_found.thops", "", true},
    {"gideon_ofnir", "Those big blooming plant things with the gas, what are they?",
     "beasts.horrors.poison_flowers", "", true},
    {"gideon_ofnir", "That cheerful jar warrior with the loud voice, who is he?",
     "figures.as_found.alexander", "", true},
    {"gideon_ofnir", "That giant writhing root lizard full of glowing pus, what?",
     "beasts.horrors.tree_serpents", "", true},
    {"gideon_ofnir", "What's that hooded thing with roots wriggling out its face?",
     "beasts.horrors.worm_faces", "", true},
    {"gideon_ofnir", "Those robed ladies who puff sparks and poison dust, what are they?",
     "peoples.clergy.perfumers", "", true},
    {"gideon_ofnir", "That ghostly horse rider with a big halberd at Caria?", "figures.carian.loretta", "", true},
    {"gideon_ofnir", "Who are those tough armoured knights with halberds and teleporting?",
     "peoples.soldiery.banished", "", true},
    {"gideon_ofnir", "The zombie-looking corpses that lurch at me, what are they?", "beasts.the_dead.risen", "", true},
    {"corhyn", "That horrible man who curses corpses with seeds, who is he?", "figures.the_hold.dung_eater", "", true},
    {"corhyn", "That skeleton-looking man who suddenly attacked me at the hold, who?",
     "figures.the_hold.ensha", "", false},
    {"corhyn", "What are the masked fancy guys with bleeding twisted swords?",
     "peoples.invaders.bloody_fingers", "", true},
    {"corhyn", "Those sellsword guys with curved blades and fur, who?", "peoples.soldiery.kaiden", "", true},
    {"corhyn", "What are the robed guys with flails and flame spewing?", "peoples.clergy.fire_monks", "", true},
    {"corhyn", "That friendly mage whose legs got overgrown with thorns, who was he?",
     "figures.the_hold.rogier", "", true},
    {"corhyn", "What's that screaming many-armed thing that teleports around?", "beasts.horrors.revenants", "", true},
    {"corhyn", "That warrior lady sitting in the Roundtable basement looking upset, who?",
     "figures.the_hold.nepheli", "figures.as_found.nepheli", true},
    {"corhyn", "The know-it-all leader in the Roundtable library, who's that?", "figures.the_hold.gideon", "", true},
    {"corhyn", "The jerky mannequin things that attack with many arms, what are they?",
     "peoples.sorcerers.academy_folk", "", true},
});

}  // namespace

TEST_CASE("the fifty of V70: whoever or whatever is described, its line is found as the library grows") {
  const auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  const auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  for (const std::string_view state : {"capital_reached", "late_on"}) {
    CAPTURE(state);
    const auto flags = k->fixture(test::test_file("tests/fixtures/flagstates/" + std::string(state) + ".toml"));
    REQUIRE(flags.has_value());
    const WorldView view = k->derive(*flags);
    for (const Described& d : kFifty) {
      CAPTURE(d.npc);
      CAPTURE(d.asked);
      const auto who = k->subject(d.npc);
      REQUIRE(who.has_value());
      const std::vector<std::string> player = {clean_line(d.asked)};
      const std::vector<std::string> leave = {pack->personas.at(*who).names().front()};
      const std::vector<std::string> offered = k->ground(*who, *flags, view).offered;
      TurnSituation situation;
      if (flags->region) situation.region = *flags->region;
      TurnTalk talk;
      talk.player = player;
      talk.leave = leave;
      talk.offered = offered;
      talk.situation = &situation;
      const auto lines = k->knowledge_lines(*who, *flags, view, talk);
      const bool found = std::ranges::any_of(lines, [&](const auto& l) {
        const auto is = [&](std::string_view id) { return !id.empty() && l.id.starts_with("lore." + std::string(id)); };
        return l.topic && (is(d.line) || is(d.or_line));
      });
      CHECK(found == d.found);
    }
  }
}
