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
// - Since the owner's O221 (Engine's K264) the round also keeps, for the launcher's pictures of the game's window:
//   the menus' open kinds and the three kept leads of the menus by value, as the thirty-fifth round kept them; the
//   states the four took together; and its moments, each a time and our own label for what happened. A picture is
//   the launcher's, taken outside the game; the round only says when (proto::watch::add_moment).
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
  // The dead bit beside the health, of every near character whose health was read (round 41: a foe far off had the bit
  // in three looks with most of its health left, and fought on). Read a moment apart: the bit by the walk, the health
  // by this look.
  enum DeadHealth : std::uint8_t { kNoneNoBit = 0, kLeftNoBit = 1, kNoneBit = 2, kLeftBit = 3 };
  static constexpr std::size_t kOdd = 16;
  static constexpr std::uint16_t kNoDistance = 0xFFFF;
  struct Odd {
    std::uint64_t handle = 0;  // the caller's key, never written
    std::uint32_t entity = 0;
    std::uint32_t param = 0;
    bool dead = false;         // the bit stood, with health left; else no health was left, without the bit
    std::uint32_t hp = 0;
    std::uint32_t hp_max = 0;
    std::uint16_t dist_dm = kNoDistance;
  };

  bool asked = false;            // the build's table places the HUD's static
  bool read = false;             // the head's first copy was read
  std::uint32_t head_bytes = 0;  // how much of the head was read
  std::uint32_t children = 0;    // objects behind the head's words that were read
  std::uint32_t children_more = 0;  // words of the head that looked like an object's address beyond kChildren
  std::uint32_t self_hits = 0;   // words that name the main player: counted, not kept
  std::uint32_t bars = 0;        // great foes' bars that are up, by the table's place for them: their holders near or not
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
  std::array<std::uint32_t, 4> dead_health{};  // by DeadHealth: characters of this look
  std::array<Odd, kOdd> odd{};                 // those of the two that don't agree
  std::uint32_t odd_n = 0;
  // The health of each near character it was read of, by which the next look tells a blow (package 57).
  static constexpr std::size_t kVitals = 128;  // the walk's most (backend_foes.cpp holds the two together)
  struct Vital {
    std::uint64_t handle = 0;  // the caller's key, never written
    std::uint32_t entity = 0;
    std::uint32_t param = 0;
    std::uint32_t hp = 0;
  };
  std::array<Vital, kVitals> vitals{};
  std::uint32_t vital_n = 0;
};

// A flag the round watches, for the report: the game's number and what Lore's sheet takes it for (a lead).
struct FoeFlagTold {
  enum Kind : std::uint8_t { kDefeated = 0, kEncountered = 1, kGlobal = 2, kBarInUse = 3, kWorld = 4, kJob = 5 };  // kJob: a job file's [seek] flags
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
  static constexpr std::size_t kFlags = 768;
  // 2,048 until package 61. The game clears its flags at the title screen, so a change of character tells every set
  // flag twice: with some 480 flags set, six characters in one run come to about 4,800 rows.
  static constexpr std::size_t kChanges = 8192;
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

  // The menus beside the foes (K264): the three kept leads in the catalogue's order (roles::Fld::MenuUp on), then
  // the menus' open kinds, each by value with the looks it stood and the time of its first and of its last.
  static constexpr std::size_t kMenuValues = 4;
  static constexpr std::size_t kMenuOpenKinds = 3;  // the open kinds' index among them
  static constexpr std::size_t kMenuRows = 256;
  struct MenuRow {
    std::uint8_t which = 0;
    std::uint32_t looks = 0;  // 0: the row is empty
    std::uint64_t value = 0;
    std::uint64_t first_ms = 0, last_ms = 0;
  };
  // The states the four took together, as the round's moments tell them apart: the open kinds without the
  // subtitle's bit, the top byte of menu_up, npc_menu as read and the low two bits of hud_state (what the
  // thirty-fifth round saw each of them tell; leads).
  static constexpr std::size_t kMenuStates = 128;
  struct MenuState {
    std::uint32_t kinds = 0, menu_up = 0, npc_menu = 0, hud_state = 0;
    std::uint32_t looks = 0;
    std::uint64_t first_ms = 0, last_ms = 0;
    std::uint32_t stood = 0;  // times it came and stood for half a second
    std::uint32_t told = 0;   // of them, told as a moment
  };
  // A moment: something a picture of the game's window is asked for. `what`: the place's row, the flag's index in
  // the round's list or the state's row, by the kind. `told`: it was the one the look signalled (the launcher is
  // told one moment a look: the others of the same look share its picture).
  // With it, the picture's reference (the owner's word of 2026-12-19: "saved with references, so you know what
  // was taken for what reason and ... where, what NPCs nearby"): the main player's block, the game's clock and the
  // main player's health as the look's frame read them, and the nearest characters of that frame's list, nearest
  // first, each by the game's own two numbers for it, its distance in tenths of a metre and its on-screen and
  // dead bits. Never a position, a handle or an address. Values of the game as it ran: the report's alone (O211).
  // Since Engine's K279 (the owner's O222): two more kinds (two seconds on from a flag's change or an episode's
  // end, whose row names the row it follows; and half a minute with no picture), and, where the launcher took the
  // moment's picture, what the picture cost it outside the game: its copy and its encode, in microseconds.
  static constexpr std::size_t kMoments = 1024;
  static constexpr std::size_t kMomentKinds = 12;  // proto::watch::kMomentKinds
  static constexpr std::uint16_t kNoRow = 0xFFFF;
  static constexpr std::size_t kMomentNear = 6;
  static constexpr std::uint16_t kNoDistance = 0xFFFF;
  // Since Engine's K300 (4b; schema 40): whom the places name at the moment's look, each by its place's row and
  // the game's own number for the character (0: none read), kMomentNamed at most, in the order the watch holds
  // them. The nearest list of the frame misses a great foe often (the thirty-seventh round: 18 of 37 rows inside
  // its bar's stretches); the places name it by its handle, and these are numbers the watch already holds.
  static constexpr std::size_t kMomentNamed = 6;
  struct MomentNamed {
    std::uint16_t place = 0;
    std::uint32_t entity = 0;
  };
  struct MomentNear {
    std::uint32_t entity = 0;  // 0: none read
    std::uint32_t param = 0;
    std::uint16_t dist_dm = kNoDistance;
    bool on_screen = false;
    bool dead = false;
  };
  struct Moment {
    std::uint64_t ms = 0;
    std::uint8_t kind = 0;  // proto::watch::kMoment*
    bool told = false;
    std::uint16_t what = 0;
    std::uint32_t block = 0;  // 0: not read
    std::uint8_t hour = kNoTime, minute = kNoTime;
    bool hp_read = false;
    std::uint32_t hp = 0;
    std::uint8_t near_n = 0;
    bool pictured = false;  // the launcher wrote this moment's picture's cost
    std::uint32_t copy_us = 0, encode_us = 0;
    std::array<MomentNear, kMomentNear> nearest{};
    std::uint8_t named_n = 0;
    std::array<MomentNamed, kMomentNamed> named{};
  };
  // The launcher's own counts of the pictures, as the block held them when the report was written (the launcher
  // writes them, outside the game): filled by the report's writer's caller, not by the tally.
  struct Pictures {
    bool read = false;
    std::uint32_t state = 0;  // proto::watch::kShots*
    std::uint32_t taken = 0, rate = 0, cap = 0, away = 0, failed = 0, covered = 0, kib = 0;
    // K279: the moments with no picture because a look read the main menu's system page (those taken and deleted
    // again among them), and the picture path's own cost: how many were timed, and the copy's and the encode's
    // time summed and at their longest, in microseconds.
    std::uint32_t system_page = 0, timed = 0, copy_most_us = 0, encode_most_us = 0;
    std::uint64_t copy_us = 0, encode_us = 0;
  };

  // A character whose dead bit and health did not agree, by each way of it (FoesLook::Odd).
  static constexpr std::size_t kOddDead = 32;
  struct OddDead {
    std::uint64_t handle = 0;  // the tally's key, never written
    std::uint32_t entity = 0;
    std::uint32_t param = 0;
    bool dead = false;
    std::uint32_t looks = 0;
    std::uint64_t first_ms = 0, last_ms = 0;
    std::uint32_t hp_first = 0, hp_last = 0, hp_max = 0;
    std::uint16_t dist_dm = FoesLook::kNoDistance;  // the least
  };

  // A blow (package 57): a character near had less health at a look than at one before it, a second ago at most.
  // Whatever took the health, and as one row what two looks a fifth of a second apart do not tell apart.
  static constexpr std::size_t kBlows = 1024;
  struct Blow {
    std::uint64_t ms = 0;  // the look that read less
    std::uint32_t entity = 0;
    std::uint32_t param = 0;
    std::uint32_t before = 0, after = 0;
  };

  bool on = false;
  std::array<Blow, kBlows> blows{};
  std::uint32_t blow_n = 0;
  std::uint64_t blows_more = 0;
  std::array<std::uint64_t, 4> dead_health{};  // by FoesLook::DeadHealth: characters, all looks together
  std::array<OddDead, kOddDead> odd_dead{};
  std::uint32_t odd_dead_n = 0;
  std::uint64_t odd_dead_more = 0;  // looks of further ones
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
  // Since Engine's K300 (4a): looks in which a place named nobody (or another) for one look and its character
  // again at the next: the episode was held open over them, where the thirty-seventh round's watch cut it in two.
  std::uint64_t held_over = 0;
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
  // The menus and the moments (K264).
  bool menus_on = false;
  std::uint64_t menus_asked = 0, menus_failed = 0;  // looks that tried the leads, and in which an object was not reached
  std::array<std::uint64_t, kMenuValues> menus_read{};  // by value: looks that read it
  std::array<MenuRow, kMenuRows> menu_rows{};
  std::uint32_t menu_row_n = 0;
  std::uint64_t menu_rows_more = 0;  // readings that found no row
  std::array<MenuState, kMenuStates> menu_states{};
  std::uint32_t menu_state_n = 0;
  std::uint64_t menu_states_more = 0;  // looks whose state found no row
  std::array<Moment, kMoments> moments{};
  std::uint32_t moment_n = 0;
  std::uint64_t moments_more = 0;                       // moments beyond kMoments: counted by kind all the same
  std::array<std::uint32_t, kMomentKinds> moments_by{};    // every moment, by kind
  std::array<std::uint32_t, kMomentKinds> moments_told{};  // of them, signalled to the launcher
  std::array<std::uint32_t, kMomentKinds> moments_held{};  // what would have been one, but for its own allowance
  Pictures pictures;
};

}  // namespace en::gal
