#pragma once
// MEM §2.2's fact catalogue. `npc_facts` is a cache of one pure fold over what each persona perceived: `fold_fact`
// takes one stored event as one persona perceived it (its frozen row's `how`) and moves that persona's facts. The same
// function runs live, as each event is written, and in recomputation, over a journey's events after a trim (the store's
// EventsForFold; WHY§689), and a property test holds the two to the same facts.
//
// A meeting is a ConversationEnded with at least one committed line of the persona's, or a NativeTalkEnded with the
// persona; a meeting within 10 min of play of the previous one merges with it (one visit to a shop is one meeting). The
// values are text, as the store keeps them: numbers in decimal (locale-proof), play times in ms, `world_seen` and
// `world_cued` as JSON arrays sorted by item. `told_name` and `verified:<key>` are not folded: the journal holds the
// first (MEM §3.6), and the flag frame decides the second (MEM §2.5).
//
// Speaking up (v0.4 slice 4; MEM §2.2, §12.14): `spoke_pt`, a JSON object of play times by spoken key, from the
// persona's own NpcSaid with no conversation and a payload `scope` (so persona cooldowns survive a reload and follow a
// rollback; a new journey's partition starts it empty); and what `beckons` reads of the record: `stage_pt`, a JSON
// object of the latest StageChanged{P, to: S}'s play time by stage id, and `talk_ended_pt`, P's latest NativeTalkEnded.
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/store.hpp"

namespace en::core {

namespace fact {
inline constexpr std::string_view kMetCount = "met_count";
inline constexpr std::string_view kFirstMetPt = "first_met_pt";
inline constexpr std::string_view kFirstMetPlace = "first_met_place";
inline constexpr std::string_view kLastMetPt = "last_met_pt";
inline constexpr std::string_view kLastMetPlace = "last_met_place";
inline constexpr std::string_view kSeenCount = "seen_count";
inline constexpr std::string_view kTimesAttacked = "times_attacked";
inline constexpr std::string_view kLastAttackedPt = "last_attacked_pt";
inline constexpr std::string_view kFoughtBeside = "fought_beside";
inline constexpr std::string_view kFoughtLastBoss = "fought_last_boss";
inline constexpr std::string_view kSeenPlayerDie = "seen_player_die";
inline constexpr std::string_view kStageSeen = "stage_seen";
inline constexpr std::string_view kWorldSeen = "world_seen";
inline constexpr std::string_view kWorldSeenPt = "world_seen_pt";
inline constexpr std::string_view kWorldCued = "world_cued";
inline constexpr std::string_view kSpokePt = "spoke_pt";
inline constexpr std::string_view kStagePt = "stage_pt";
inline constexpr std::string_view kTalkEndedPt = "talk_ended_pt";
// How they are's Away, on Named NPCs (S14.3.a; DESIGN §6.5; PAGES §4.6.4), never rendered in a prompt: where the persona was
// last seen, at each meeting and each direct PersonaSeen (`last_seen_pos` a JSON array of three numbers, the block's
// own; `last_seen_block` its packed block id), and `away_pt`, the play time of a PersonaAway naming it, cleared by the
// next meeting or PersonaSeen.
inline constexpr std::string_view kLastSeenPos = "last_seen_pos";
inline constexpr std::string_view kLastSeenBlock = "last_seen_block";
inline constexpr std::string_view kAwayPt = "away_pt";
}  // namespace fact

inline constexpr proto::Pt kMeetingMergeMs = 600000;  // MEM §2.2: meetings within 10 min merge

// A certainty of the world model (MEM §12.2): fact above rumour above belief; 0 for a word that is none of them.
[[nodiscard]] int certainty_rank(std::string_view word) noexcept;

[[nodiscard]] const proto::FactRow* find_fact(const proto::PersonaFacts& facts, std::string_view key) noexcept;
[[nodiscard]] std::optional<std::int64_t> fact_number(const proto::PersonaFacts& facts, std::string_view key) noexcept;
// The four counts a memory criterion reads (proposal 0008 §2), in its order: met_count, times_attacked, fought_beside
// and seen_player_die. With no facts, and for a count they lack, 0: nothing remembered (O189).
[[nodiscard]] std::array<std::uint32_t, 4> recall_counts(const proto::PersonaFacts* facts) noexcept;
// A JSON array fact's pairs ([[item, word-or-number], ...]), or none.
[[nodiscard]] std::vector<std::pair<std::string, std::string>> fact_pairs(const proto::PersonaFacts& facts,
                                                                          std::string_view key);

// Folds `ev`, as the persona perceived it (`how`), into its facts, and answers the keys it changed (none: the event
// moves no fact of this persona's). `ev`'s audience is not read: the row is the caller's. A key it clears (away_pt) is
// among those changed, with no row left: the store deletes it.
std::vector<std::string> fold_fact(proto::PersonaFacts& facts, const proto::StoredEvent& ev, proto::How how);

// The persona an event moves a fact of without perceiving it: a PersonaAway names its NPC, who is not in its audience
// (MEM §2.2's away_pt). None for every other event. The live fold and the recomputation both fold it (fold_named).
[[nodiscard]] std::optional<std::string> named_persona(const proto::StoredEvent& ev);
// Folds such an event into the named persona's facts: `away_pt` set to its play time. The keys it changed.
std::vector<std::string> fold_named(proto::PersonaFacts& facts, const proto::StoredEvent& ev);

// The point PersonaAway watches for one persona (DESIGN §6.5): its last-seen point, once it has been met (met_count ≥ 1)
// and while no away_pt is set there (once per last-seen point). None otherwise, or when the point does not read.
[[nodiscard]] std::optional<std::pair<std::array<float, 3>, std::uint32_t>> away_watch(const proto::PersonaFacts& facts);

// The fold of a journey's events in id order, every audience row's persona and the persona each names (named_persona):
// the recomputation, whose result replaces the journey's facts (PutFacts). Personas in order of their ids; each one's
// facts in key order.
[[nodiscard]] std::vector<proto::PersonaFacts> fold_all(const std::vector<proto::StoredEvent>& events);

}  // namespace en::core
