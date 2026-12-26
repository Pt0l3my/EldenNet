// Block 9's eyes (NPC §7.2's `observed` and `brief` modes, §7.3; DESIGN §5.5): the place, the hour, the others near
// and the Tarnished, as one who stands there sees them. Words alone, never a number; what isn't read is left out whole, and
// what one who cannot see would need eyes for is left out for them.
//
// - The Tarnished: he or she by the body the game's character has (NPC §3.4), left out where the player's own bio says
//   how anyone sees them; the armour on the body and the weapon they carry (the right hand's, else the left's) by the
//   names the game gives them, at most two; and the wounds, in DESIGN §5.5's bands. Carried, never "in hand": the
//   game's equipment says which weapon each hand has, not whether it is drawn or how it is held (Lodestar's 294).
// - The others near: at most four within kSceneM of the persona and on about the same floor, the nearest first, the
//   dead after the living; a persona by what the one who looks calls it (Core::namer), and cards of one kind counted together.
//   Whoever has no name to give (a mute) is left out, and so is a companion with no body, whom nobody else sees.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/snapshot.hpp"

namespace en::core {

// Block 9's time of day, in our own words, from the game clock: the bands are ours.
[[nodiscard]] std::string time_word(const proto::Clock& c);

// DESIGN §5.5's bands: "unhurt", "bloodied", "badly hurt", "barely standing".
[[nodiscard]] std::string_view wound_word(const proto::Meter& hp) noexcept;

// A piece's name as one would say it: without what stands in brackets at its end ("(Altered)").
[[nodiscard]] std::string_view spoken_piece(std::string_view name) noexcept;

struct TarnishedLook {
  proto::BodyType body = proto::BodyType::Unknown;  // Unknown where the player's own bio stands
  std::string_view worn;                            // the chest's armour, as the game names it
  std::string_view held;                            // the weapon they carry, likewise
  proto::Meter hp;
  bool seen = true;                                 // false for one who cannot see: he or she alone, by the voice
};
// "she, in Ferryman's Coat, carrying Reed-cutter, bloodied"; empty where all there is to say is that they are unhurt.
[[nodiscard]] std::string tarnished_look(const TarnishedLook& t);
// What was otherwise at the last meeting: "in other armour, carrying another weapon", by the names now and then. Only
// where both are known: a piece off, or a name not read yet, says nothing.
[[nodiscard]] std::string look_before(const TarnishedLook& now, std::string_view worn_then, std::string_view held_then);

// The weapon block 9 names, by its number: the right hand's, else the left's; 0: none in either.
[[nodiscard]] constexpr std::uint32_t weapon_shown(const proto::Gear& g) noexcept {
  return g.right_weapon != 0 ? g.right_weapon : g.left_weapon;
}

inline constexpr float kSceneM = 10.0f;     // of the persona: within sight in the same room
inline constexpr float kSceneFloorM = 3.0f;  // up or down: past it, another floor
inline constexpr std::size_t kSceneOthers = 4;

struct NearOne {
  std::string name;   // what the one who looks calls a persona, a card's label, or a kind's (name_kind)
  bool card = false;  // counted with the others of its label, after its article
  bool dead = false;
  bool fights = false;  // in a fight with the Tarnished
  bool foe = false;     // on a side that is against them
  bool spirit = false;  // one the Tarnished called up
  float dist_m = 0;
};
// Names one near who is no persona and no card: `brief`, speech.toml's words for the kind ("a troll", NPC §1.3), counted
// as a card's label is where it has an article; with none, one the Tarnished called up is "a summoned spirit", and any
// other stays without a name, and so unsaid (a name the game has not shown yet never goes into a prompt, NPC §1.2).
void name_kind(NearOne& n, std::string_view brief);
// "Name", "a castle soldier, hostile to the Tarnished", "three castle soldiers, fighting the Tarnished", "Name, dead".
[[nodiscard]] std::vector<std::string> near_words(std::vector<NearOne> near);

}  // namespace en::core
