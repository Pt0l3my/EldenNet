#pragma once
// What a character is, for the deriver (proposal 0009 §2.1): `[belongs]`, part of its profile. A persona's is in its
// persona file (content.hpp's Persona::belongs); a character with no persona file (a KnowledgeSubject) keeps it in its
// knowledge file (units.hpp). Both are read by one reader, and Knowledge::build gives each character's to the deriver
// through its knowledge file (NpcKnowledge::belongs). Code only: never in Persona::resolved(), so no prompt reads it,
// and never on a page before the stage it opens at.
//
// The criteria type every level of the knowledge files shares lives here too, since a membership carries its own.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace en::core {

inline constexpr std::size_t kCriteriaMax = 4;  // a level's `when`: at most four criteria
inline constexpr std::size_t kAlsoMax = 8;      // a [belongs]'s later memberships
inline constexpr std::size_t kTieMax = 64;      // and its involvements (40 until two characters held them all)

// One level's `when`: a list of predicates (MEM §6.5), any one of which opens the level in Unlock mode.
struct Criteria {
  std::vector<std::string> source;     // as written; never rendered
  std::vector<std::size_t> programs;   // Knowledge's compiled programs, one per criterion, once it has built
  // Per criterion: the highest spoiler of the flags it reads positively (never under `!`) and of the world stages it
  // names (MEM §5.1's rule for a spoiler).
  std::vector<std::uint8_t> reads;
  bool given = false;                  // the file set it: a part without one takes ["true"]
  std::size_t line = 0;
};

// One membership or involvement of a [belongs].
struct Belonging {
  std::string race, faction, kind;  // `also`: one membership
  std::string to, as;               // `tie`: an involvement with a subject (an entry), and the role taken in it
  std::string part;                 // `tie`: the one part of the entry it is an involvement in; empty: the entry
  bool inside = false;              // `tie`: it is in the thing itself, so the outside account never reaches it
  Criteria when;                    // ["true"] where the file gives none
  // The level of what its criteria read (WHY§1091): the segment it makes takes it, so a tie opened by a stage of the
  // persona's own track meets KN5 as a segment of the knowledge file does. 0 where the file gives none.
  std::uint8_t spoiler = 0;
  std::string at;                   // "belongs.also[i]" or "belongs.tie[i]"
};

struct Belongs {
  bool given = false;               // the profile has the table: its knowledge is derived, and it links nothing by hand
  std::string file;                 // the file that gives it: the persona file, or a character's knowledge file
  std::vector<std::string> ground;  // the regions it knows as its own; where not given, its persona's home
  bool ground_given = false;        // (home is whose news it hears, which is not always the ground it knows)
  std::vector<std::string> been;    // regions known at first hand, beyond its ground
  std::vector<std::string> heard;   // regions known only as told (O203): what `been` would give, as rumour at best
  std::vector<std::string> kinds;   // callings and standing, of knowledge/audience.toml's list
  std::vector<Belonging> also, ties;
  // It stands outside the land's common talk (a spirit who knows one place and one promise): what everyone knows or has
  // heard, the audience `all`, is not its own, and it holds what its ground, kinds and involvements give it alone.
  bool apart = false;
  // Library units it is never given, whatever its paths: it would know better than the line, or who it serves would,
  // and what it knows is said nowhere. An entry names all its parts.
  std::vector<std::string> without;
  std::size_t line = 0;
};

}  // namespace en::core
