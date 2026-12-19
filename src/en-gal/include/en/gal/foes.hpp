#pragma once
// The foes watch (the thirty-sixth read round, plan 19; Engine's K229 and K237, the owner's word of 2026-12-19): a
// passive round with no tasks and no time limit, which notes where the HUD's object names a character near by, for
// how long, and how the flags of the great foes' sheet move meanwhile. The boss bars have no place in any build's
// table yet: this round finds them, by the one thing a bar must hold that EldenNet already reads by confirmed rows,
// the handle of a character near the player.
// - FoesLook is what one look read (ErBackend::foes_look): the head of the HUD's object and the objects one word
//   behind it, searched for the handles, the addresses and the entity numbers of the characters near. An address
//   is compared and never kept; a handle is kept here so that the caller can tell one character from another, and
//   is never written.
// - WorldFoes is what the round keeps of the looks, in fixed rows, for its report: places (offsets of ours),
//   episodes (a place naming one character from one look to another) and changes of flags. Every list has a cap
//   and a count of what the cap dropped (K237), so that a long evening never reads as covered when it was cut.
// - The rows hold numbers of the game's as it ran (an entity id, a kind's number, health, the 32-bit words around
//   a place): they go to the round's report on the tester's PC and nowhere else (O211).
#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>

namespace en::gal {

struct FoesLook {
  static constexpr std::size_t kHeadBytes = 0x10000;  // of the HUD's object, from its start
  static constexpr std::size_t kChunk = 0x1000;       // read in copies of this size, until one is refused
  static constexpr std::size_t kChildren = 1024;      // objects one word behind the head, at most
  static constexpr std::size_t kChildBytes = 0x400;
  static constexpr std::size_t kHits = 48;
  static constexpr std::uint32_t kEntityLeast = 1'000'000;  // a smaller entity number is not searched for
  static constexpr std::size_t kWords = 32;           // 32-bit words kept around a hit: from 0x40 before it
  static constexpr std::size_t kWatched = 8;          // characters whose health the caller asks for besides

  // What a word named the character by.
  enum Kind : std::uint8_t { kHandle = 0, kAddress = 1, kEntity = 2 };

  struct Hit {
    std::int32_t behind = -1;  // the offset of the head's word the hit's object stands behind; -1: the head itself
    std::uint32_t at = 0;      // the word's offset in that object
    std::uint8_t kind = kHandle;
    std::uint64_t handle = 0;  // the character's handle: the caller's key, never written
    std::uint32_t entity = 0;
    std::uint32_t param = 0;
    bool dead = false;         // the character's dead bit, as the walk read it (a lead)
    bool hp_read = false;
    std::uint32_t hp = 0;
    std::uint32_t hp_max = 0;
    std::array<std::uint32_t, kWords> words{};
    std::uint32_t words_have = 0;  // bit i: words[i] lay inside the copy
    std::uint32_t words_out = 0;   // bit i: the text rule took words[i] out (it reads nothing)
  };
  // A character the caller asked about by its handle (an episode it holds open): near or not, and its health.
  struct Watched {
    std::uint64_t handle = 0;
    bool nearby = false;
    bool dead = false;
    bool hp_read = false;
    std::uint32_t hp = 0;
  };

  bool asked = false;            // the build's table places the HUD's static
  bool read = false;             // the head's first copy was read
  std::uint32_t head_bytes = 0;  // how much of the head was read
  std::uint32_t children = 0;    // objects behind the head's words that were read
  std::uint32_t children_more = 0;  // words of the head that looked like an object's address beyond kChildren
  std::uint32_t self_hits = 0;   // words that name the main player: counted, not kept
  std::uint32_t more = 0;        // hits beyond kHits
  // The text rule over the hits' words (the tape's own, TapeSeek::scrub): text, the main player's name and the
  // account's number are taken out before a word leaves the look. It needs the name, read for the look alone:
  // where the sheet did not give it, no hit keeps a word.
  bool words_guarded = false;       // the rule ran (true also where there was no hit)
  std::uint32_t words_text = 0;     // runs of text it took out, in this look
  std::uint32_t words_name = 0;     // stretches equal to the name
  std::uint32_t words_account = 0;  // words of the account's number
  std::array<Hit, kHits> hits{};
  std::uint32_t hit_n = 0;
  std::array<Watched, kWatched> watched{};
  std::uint32_t watched_n = 0;
};

// A flag the round watches, for the report: the game's number and what Lore's sheet takes it for (a lead).
struct FoeFlagTold {
  enum Kind : std::uint8_t { kDefeated = 0, kEncountered = 1, kGlobal = 2, kBarInUse = 3, kWorld = 4 };
  std::uint32_t id = 0;
  std::uint8_t kind = kDefeated;
};

struct WorldFoes {
  static constexpr std::size_t kPlaces = 64;
  static constexpr std::size_t kEpisodes = 2048;
  static constexpr std::size_t kPerPlace = 64;  // episodes kept for one place
  // The round's last kReserve rows are kept for the first kFirst episodes of a place, so that the places that
  // name a character at every blow cannot use up the rows before a place that seldom names one is first seen.
  static constexpr std::size_t kReserve = 256;
  static constexpr std::size_t kFirst = 8;
  static constexpr std::size_t kFlags = 256;
  static constexpr std::size_t kChanges = 2048;
  // One flag keeps this many rows of the changes at most, so that a flag that turns all evening cannot use up
  // the rows before another turns once; its changes are still counted (flag_changes).
  static constexpr std::size_t kChangesAFlag = 32;
  static constexpr std::uint8_t kNoTime = 0xFF;

  enum Outcome : std::uint8_t { kOpen = 0, kFelled = 1, kDied = 2, kLeft = 3 };

  struct Place {
    std::int32_t behind = -1;
    std::uint32_t at = 0;
    std::uint8_t kind = FoesLook::kHandle;
    std::uint32_t episodes = 0;  // kept
    std::uint32_t dropped = 0;   // not kept: the place's cap, the round's, or too many open at once
  };
  struct Episode {
    std::uint16_t place = 0;
    std::uint32_t entity = 0;
    std::uint32_t param = 0;
    std::uint64_t first_ms = 0;
    std::uint64_t last_ms = 0;  // the last look that found it
    std::uint64_t gone_ms = 0;  // the first look that did not (0 while open)
    std::uint32_t looks = 0;
    bool hp_read = false;
    std::uint32_t hp_first = 0;
    std::uint32_t hp_last = 0;   // at the last look that found it
    std::uint32_t hp_least = 0;
    std::uint32_t hp_max = 0;
    bool hp_gone_read = false;   // the character was still near at the look that found the place empty
    std::uint32_t hp_gone = 0;
    bool dead_seen = false;      // the character's dead bit stood in a look of the episode, or at its end
    bool self_hp_read = false;
    std::uint32_t self_hp_gone = 0;  // the main player's health at the look that ended it
    bool self_zero_seen = false;     // the main player's health read nothing in a look of the episode or at its end
    std::uint32_t block = 0;         // the main player's block at the first look (0: not read)
    std::uint8_t hour = kNoTime;     // the game's clock at the first look
    std::uint8_t minute = kNoTime;
    std::uint8_t hour_gone = kNoTime;
    std::uint8_t minute_gone = kNoTime;
    std::uint8_t outcome = kOpen;    // the round's own rule, never Augur's (K237)
    std::array<std::uint32_t, FoesLook::kWords> words{};  // as the first look read them
    std::uint32_t words_have = 0;   // read in every look
    std::uint32_t words_still = 0;  // and the same in every look
    std::uint32_t words_out = 0;    // taken out by the text rule in some look
  };
  struct Change {
    std::uint16_t flag = 0;  // the flag's index in the round's list
    bool set = false;
    // The flag's first answer, set, in a reading after the first that held any answer: its group did not read
    // before (a group the game has not made reads as no answer), so this is when it was first seen set.
    bool first_answer = false;
    std::uint64_t ms = 0;
    std::uint8_t hour = kNoTime;
    std::uint8_t minute = kNoTime;
  };

  bool on = false;
  std::uint64_t looks = 0;       // looks asked for
  std::uint64_t looks_read = 0;  // looks that read the head
  std::uint32_t head_most = 0;
  std::uint32_t children_most = 0;
  std::uint32_t children_more_most = 0;  // the most a look left unread behind the head
  std::uint64_t self_hits = 0;
  std::uint64_t hits_more = 0;   // hits a look could not hold
  std::uint64_t words_unguarded = 0;  // looks whose hits kept no word: the name was not there for the text rule
  std::uint64_t words_text = 0;       // what the text rule took out of the hits' words, all looks together
  std::uint64_t words_name = 0;
  std::uint64_t words_account = 0;
  std::uint64_t last_ms = 0;     // the last look's time
  // What the looks cost, by the reader thread's own clock and its reader's counts (the round's, not the tally's).
  std::uint64_t look_us = 0, look_most_us = 0;
  std::uint64_t look_bytes = 0, look_bytes_most = 0;
  std::uint64_t look_copies = 0;
  // The time between two looks: the longest, and how often it passed half a second and one second (a look is
  // due every 200 ms; nothing else in a read round tells whether the reader fell behind). A time of more than
  // kAwayMs is no lateness but a stretch out of the world (the title, a load): counted apart, not measured.
  static constexpr std::uint64_t kAwayMs = 5000;
  std::uint64_t gap_most_ms = 0, gaps_half_s = 0, gaps_one_s = 0, gaps_away = 0;
  std::array<Place, kPlaces> places{};
  std::uint32_t place_n = 0;
  std::uint64_t places_dropped = 0;  // hits at a place beyond kPlaces
  std::array<Episode, kEpisodes> episodes{};
  std::uint32_t episode_n = 0;
  std::uint64_t episodes_dropped = 0;
  // The flags, by their index in the round's list.
  std::uint32_t flags_asked = 0;
  std::uint64_t flag_reads = 0;      // readings that held an answer for at least one flag
  std::bitset<kFlags> flag_valid;    // answered at least once
  std::bitset<kFlags> flag_first;    // set at its first answer
  std::bitset<kFlags> flag_now;      // set at its last answer
  std::array<std::uint32_t, kFlags> flag_changes{};  // each flag's changes in all, kept as rows or not
  std::array<Change, kChanges> changes{};
  std::uint32_t change_n = 0;
  std::uint64_t changes_dropped = 0;
};

}  // namespace en::gal
