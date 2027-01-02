// Quest and world awareness: the world files, the predicates in three values, what holds and who knows it
// (knowledge.hpp; DESIGN §10.6; MEM §6, §7, §12).
#include "en/core/knowledge.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <functional>
#include <iterator>
#include <set>
#include <tuple>
#include <utility>

#include <toml.hpp>

#include "en/prompt/messages.hpp"  // estimate_tokens
#include "en/core/here.hpp"       // wound_word
#include "en/core/npc_types.hpp"  // TagWords
#include "../content/schema.hpp"
#include "units_read.hpp"

namespace en::core {

namespace {

using namespace schema;
using Op = KnowledgeOp;

constexpr std::array<std::string_view, 3> kNg = {"reset", "keep", "unknown"};
constexpr std::array<std::string_view, 2> kKind = {"outcome", "state"};
constexpr std::array<std::string_view, 3> kReach = {"everywhere", "region", "linked"};
constexpr std::array<std::string_view, 2> kNear = {"fact", "rumour"};
constexpr std::array<std::string_view, 3> kCertaintyNames = {"fact", "rumour", "belief"};
constexpr std::array<std::string_view, 6> kPathNames = {"own", "kept", "tie", "sky", "near", "word"};
constexpr std::size_t kMadeAliasMax = 27;  // of a step made of others: "step_" and it make a latch key, 32 at most
constexpr std::string_view kHere = "here";  // a stage's `at` for the ground of the meeting (NPC §3.1; K194)

// ---- The files' schemas (MEM §6.1, §12.2; NPC §9.5) ----

constexpr std::array<Field, 5> kBlock = {required(text("alias", 0, 32)), required(integer("base", 0, 0xFFFFFFFF)),
                                         list("src", 0, 8, 0, 64), required(boolean("verified")),
                                         list("evidence", 0, 16, 0, 64)};
constexpr Spec kBlockSpec{kBlock};
constexpr std::array<Field, 17> kFlag = {
    required(text("alias", 0, 48)),
    integer("id", 0, 0xFFFFFFFF),
    text("block", 0, 32),
    integer("offset", 0, 19),
    required(choice("kind", kKind)),
    required(choice("ng", kNg)),
    list("src", 0, 8, 0, 64),
    required(boolean("verified")),
    list("evidence", 0, 16, 0, 64),
    required(integer("spoiler", 0, 3)),
    boolean("dlc"),
    boolean("core"),
    list("match", 0, 8, 1, 32),
    list("proved_by", 1, 8, 1, 48),
    list("when_set", 1, 4, 1, 48),
    list("when_clear", 1, 4, 1, 48),
    text("note", 0, 200),
};
constexpr Spec kFlagSpec{kFlag};
constexpr std::array<Field, 3> kCatalogue = {required(integer("schema", 1, 1)), tables("block", 0, 0, &kBlockSpec),
                                             tables("flag", 0, 0, &kFlagSpec)};
constexpr Spec kCatalogueSpec{kCatalogue};

// flags/bodies.toml (step_watch.hpp): the bodies a step's number puts in a place, and the numbers beside it.
constexpr std::array<Field, 7> kStepBodies = {required(text("alias", 0, 48)),
                                              required(integers("bodies", 8, 1, 0xFFFFFFFFLL)),
                                              integers("set", 8, 1, 0xFFFFFFFFLL),
                                              integers("clear", 8, 1, 0xFFFFFFFFLL),
                                              integers("other", 8, 1, 0xFFFFFFFFLL),
                                              boolean("likely"),
                                              text("note", 0, 200)};
constexpr Spec kStepBodiesSpec{kStepBodies};
constexpr std::array<Field, 2> kBodies = {required(integer("schema", 1, 1)), tables("step", 0, 0, &kStepBodiesSpec)};
constexpr Spec kBodiesSpec{kBodies};

constexpr std::array<Field, 6> kRegion = {required(text("key", 0, 32)), text("name", 0, 40), required(boolean("sky")),
                                          list("maps", 1, 16, 1, 6), integers("areas", 16, 1, 0xFFFFFFFFLL),
                                          list("beside", 1, 8, 1, 32)};
constexpr Spec kRegionSpec{kRegion};
constexpr std::array<Field, 2> kRegions = {required(integer("schema", 1, 1)), tables("region", 0, 64, &kRegionSpec)};
constexpr Spec kRegionsSpec{kRegions};

// A map as regions.toml names it: "m13", an area, or "m11_10", one block of it. Nothing for any other word, and for
// the open world's (m60, m61), whose maps hold parts of several regions.
std::optional<RegionMap> map_of(std::string_view name, std::size_t region) {
  const auto two = [&](std::size_t at) -> std::optional<std::uint8_t> {
    if (name.size() < at + 2) return std::nullopt;
    const char a = name[at], b = name[at + 1];
    if (a < '0' || a > '9' || b < '0' || b > '9') return std::nullopt;
    return static_cast<std::uint8_t>((a - '0') * 10 + (b - '0'));
  };
  const bool block = name.size() == 6 && name[3] == '_';
  if (name.empty() || name[0] != 'm' || (name.size() != 3 && !block)) return std::nullopt;
  RegionMap m;
  const auto area = two(1);
  if (!area || *area >= 60) return std::nullopt;
  m.area = *area;
  if (block && !(m.block = two(4))) return std::nullopt;
  m.region = region;
  return m;
}

// knowledge/aliases.toml (MEM §5.4): `[[alias]]` tables, each the words that stand for one topic word; and `here`, the
// phrases that ask of the place the two stand in, which name nothing; `here_words` ask it of one who goes along (at =
// "here"), unless one of the phrases of `here_not` says that they mean the person ("doing here") or somewhere else
// ("your land"). `self_words` ask after the speaker's own person in a line that says "you", once the phrases of
// `self_not` are set aside ("how long until"). `kin` asks after the speaker's own people, `back` points at what was just
// spoken of. `whole` names the kinds of place ("cave", "catacombs") whose names are read whole: the words within one
// say nothing of anything else. `every_land` holds the words for what stands in every land ("gate", "bridge"): alone,
// they find no place of another land, but in the regions of `every_land_but`. `idioms` are manners of speaking ("I
// can't bear it"), whose words, just as they stand there, find nothing. `own_life` marks a sentence in which the
// Tarnished tells of their own life ("my mother", "back home"): unless it asks something, only the names in it find
// anything. After a phrase of `own_thing` ("I had a") that holds for the next two words alone. `whole_names` are names
// made of everyday words ("great rune", "lake of rot"), read whole as the names of places are, whoever is asked.
// `[[land]]` tells of lands by their look: "the village in the snow" is none of the land at hand.
constexpr std::array<Field, 2> kAlias = {required(list("says", 1, 24, 0, 32)), required(text("topic", 0, 32))};
constexpr Spec kAliasSpec{kAlias};
constexpr std::array<Field, 3> kToldLand = {required(list("says", 1, 12, 0, 32)), required(regions("regions", 4)),
                                            regions("here", 8)};
constexpr Spec kToldLandSpec{kToldLand};
constexpr std::array<Field, 20> kAliases = {required(integer("schema", 1, 1)), list("here", 0, 64, 0, 32),
                                          list("here_words", 0, 16, 0, 32), list("here_not", 0, 64, 0, 32),
                                          list("self_words", 0, 128, 0, 32), list("self_not", 0, 128, 0, 32),
                                          list("kin", 0, 16, 0, 32), list("back", 0, 64, 0, 32),
                                          list("whole", 0, 16, 0, 32),
                                          list("every_land", 0, 64, 0, 32), list("every_land_but", 0, 8, 0, 32),
                                          list("idioms", 0, 192, 0, 32),
                                          list("own_life", 0, 96, 0, 32), list("own_thing", 0, 48, 0, 32),
                                          list("whole_names", 0, 64, 0, 32),
                                          list("names", 0, 255, 1, 24), list("ordinary", 0, 255, 0, 120),
                                          integer("described", 0, 10), tables("alias", 0, 255, &kAliasSpec),
                                          tables("land", 0, 16, &kToldLandSpec)};
constexpr Spec kAliasesSpec{kAliases};
// knowledge/words.toml: words by themselves. `everyday` ones are nobody's name, `as_typed` are never read as another.
// `[[both]]` is a topic that two words tell of together (B254), one of `says` and one of `with` near each other in any
// order ("is gold sacred", "why does everybody here worship gold"), and none of `unless` in the line ("the Golden
// Order").
constexpr std::array<Field, 4> kBoth = {required(list("says", 1, 24, 0, 32)), required(list("with", 1, 32, 0, 32)),
                                        list("unless", 0, 32, 0, 32), required(text("topic", 0, 32))};
constexpr Spec kBothSpec{kBoth};
constexpr std::array<Field, 4> kWords = {required(integer("schema", 1, 1)), list("everyday", 0, 255, 0, 120),
                                        list("as_typed", 0, 255, 0, 120), tables("both", 0, 64, &kBothSpec)};
constexpr Spec kWordsSpec{kWords};

// lexicon/public.toml (MEM §7.2): the proper nouns any authored text may use, word by word.
constexpr std::array<Field, 2> kPublicLexicon = {required(integer("format", 1, 1)), required(list("words", 0, 255, 1, 32))};
constexpr Spec kPublicLexiconSpec{kPublicLexicon};

constexpr std::array<Field, 18> kStage = {
    required(text("id", 0, 32)),
    required(text("when", 0, 400)),
    text("boss", 0, 32),
    required(choice("reach", kReach)),
    list("regions", 0, 8, 0, 32),
    choice("near", kNear),
    required(integer("rank", 0, 100)),
    required(integer("spoiler", 0, 3)),
    list("supersedes", 0, 8, 0, 64),
    list("clears", 0, 16, 0, 64),
    required(text("short", 8)),
    required(text("line", 25, 160)),
    list("topics", 0, 12, 1, 32),
    required(list("lexicon", 0, 8, 0, 32)),
    text("fallen", 12, 80),
    text("about", 0, 32),
    list("places", 0, 6, 1, 32),
    text("note", 0, 200),
};
constexpr Spec kStageSpec{kStage};
constexpr std::array<Field, 2> kStages = {required(integer("schema", 1, 1)), tables("world_stage", 0, 32, &kStageSpec)};
constexpr Spec kStagesSpec{kStages};

constexpr std::array<Field, 6> kStep = {
    required(text("id", 0, 32)),        required(text("when", 0, 400)), required(integer("spoiler", 0, 3)),
    required(text("short", 8)),         required(text("heard", 25, 160)), required(list("lexicon", 0, 8, 0, 32)),
};
constexpr Spec kStepSpec{kStep};
constexpr std::array<Field, 4> kTrack = {required(text("id", 0, 32)), text("block", 0, 32), text("note", 0, 200),
                                         required(tables("step", 1, 16, &kStepSpec))};
constexpr Spec kTrackSpec{kTrack};
constexpr std::array<Field, 2> kTracks = {required(integer("schema", 1, 1)), tables("track", 0, 3, &kTrackSpec)};
constexpr Spec kTracksSpec{kTracks};

// ---- The predicate grammar (MEM §6.5) ----

struct Token {
  enum class Kind : std::uint8_t { Name, Str, Int, LParen, RParen, Comma, Not, And, Or, Ge, End, Bad } kind = Kind::End;
  std::string text;
  std::size_t col = 0;
};

std::vector<Token> lex(std::string_view s) {
  std::vector<Token> out;
  std::size_t i = 0;
  while (i < s.size()) {
    const char c = s[i];
    if (c == ' ' || c == '\t') {
      ++i;
      continue;
    }
    Token t;
    t.col = i + 1;
    if (c >= 'a' && c <= 'z') {
      std::size_t j = i;
      while (j < s.size() && ((s[j] >= 'a' && s[j] <= 'z') || s[j] == '_')) ++j;
      t.kind = Token::Kind::Name;
      t.text = std::string(s.substr(i, j - i));
      i = j;
    } else if (c >= '0' && c <= '9') {
      std::size_t j = i;
      while (j < s.size() && s[j] >= '0' && s[j] <= '9' && j - i < 9) ++j;
      t.kind = Token::Kind::Int;
      t.text = std::string(s.substr(i, j - i));
      i = j;
    } else if (c == '\'') {
      std::size_t j = i + 1;
      while (j < s.size() && s[j] != '\'') ++j;
      if (j >= s.size()) {
        t.kind = Token::Kind::Bad;
        i = s.size();
      } else {
        t.kind = Token::Kind::Str;
        t.text = std::string(s.substr(i + 1, j - i - 1));
        i = j + 1;
      }
    } else if (c == '(' || c == ')' || c == ',') {
      t.kind = c == '(' ? Token::Kind::LParen : c == ')' ? Token::Kind::RParen : Token::Kind::Comma;
      ++i;
    } else if (c == '!') {
      t.kind = Token::Kind::Not;
      ++i;
    } else if (c == '&' && i + 1 < s.size() && s[i + 1] == '&') {
      t.kind = Token::Kind::And;
      i += 2;
    } else if (c == '|' && i + 1 < s.size() && s[i + 1] == '|') {
      t.kind = Token::Kind::Or;
      i += 2;
    } else if (c == '>' && i + 1 < s.size() && s[i + 1] == '=') {
      t.kind = Token::Kind::Ge;
      i += 2;
    } else {
      t.kind = Token::Kind::Bad;
      i = s.size();
    }
    out.push_back(std::move(t));
    if (out.back().kind == Token::Kind::Bad) break;
  }
  Token end;
  end.col = s.size() + 1;
  out.push_back(end);
  return out;
}

// Where a predicate is used: what it may name (W1: a world stage's `when` uses outcome flags and world() alone).
// The knowledge files' criteria (proposal 0006 §4.4): the library's (flag, boss, stage, world, runes, journey; its
// world() reads as knows() for the NPC that links it; region() only in a `places.<key>` entry and only for that key,
// O198), a personal file's (flag, boss, stage, knows, region, runes, journey, during, since), a `self` segment's (no
// region(): it is in the cached prefix) and a `news` segment's (no knows(): it feeds known(P) itself).
enum class Use : std::uint8_t { WorldStage, Step, PersonaStage, Tie, Library, Segment, SelfSegment, NewsSegment, Gate };

constexpr bool personal(Use u) { return u == Use::Segment || u == Use::SelfSegment || u == Use::NewsSegment; }
// What a character is told, or the encyclopedia tells the player: it outlasts a state of the game that clears, so it
// asks whether a step has been, unless a segment says that it is of the moment (MEM §5.3).
constexpr bool told(Use u) { return personal(u) || u == Use::Library; }
// W1's kind of criterion, saved in the game itself: a world stage's, and O207's gate of a region, which floors.toml
// gives (outcome flags, runes and world() only).
constexpr bool latched(Use u) { return u == Use::WorldStage || u == Use::Gate; }
constexpr const char* w1_refusal(Use u) {
  return u == Use::Gate ? "a gate's when uses outcome flags, runes and world() only (W1)"
                        : "a world stage's when uses outcome flags and world() only (W1)";
}

// An alias (MEM §6.1): ^[a-z][a-z0-9_]*(\.[a-z0-9_]+){1,3}$, checked by hand (no static object: ARCH §3.1).
bool is_alias(std::string_view s) {
  if (s.empty() || s.size() > 48 || !(s[0] >= 'a' && s[0] <= 'z')) return false;
  std::size_t dots = 0;
  bool after_dot = false;
  for (const char c : s) {
    if (c == '.') {
      if (after_dot) return false;
      ++dots;
      after_dot = true;
      continue;
    }
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    after_dot = false;
  }
  return dots >= 1 && dots <= 3 && !after_dot;
}

}  // namespace

// The compiler and the evaluator need the content's names: a friend-like helper with access through Knowledge's
// public parts and the program table it builds.
struct KnowledgeBuilder {
  Knowledge& k;
  const ContentPack& pack;
  Errors& errors;
  // Program slots: each predicate is compiled into programs_[slot]; `stage()` names a slot.
  std::map<std::pair<std::string, std::string>, std::size_t> stage_slot;  // (track or persona, step or stage) -> slot
  std::vector<std::vector<std::size_t>> deps;                             // slot -> the slots it reads
  // The persona whose knowledge file is being compiled, for during() and since(); none for a character or the library.
  const KnowledgePersona* subject = nullptr;
  // The region a library entry of `places` is filed under, while that entry is compiled (O198); empty otherwise.
  std::string_view place = {};
  // Whether the segment being compiled says that it holds only while a state lasts (`ephemeral`; MEM §5.3).
  bool ephemeral = false;

  std::size_t new_slot() {
    k.programs_.emplace_back();
    deps.emplace_back();
    return k.programs_.size() - 1;
  }

  std::optional<std::size_t> world_index(std::string_view id) const {
    for (std::size_t i = 0; i < k.stages_.size(); ++i) {
      if (k.stages_[i].id == id) return i;
    }
    return std::nullopt;
  }
  std::optional<std::size_t> region_index(std::string_view key) const {
    for (std::size_t i = 0; i < k.regions_.size(); ++i) {
      if (k.regions_[i].key == key) return i;
    }
    return std::nullopt;
  }

  // Compiles `expr` into `slot`; a problem is reported against (file, line, key) in fixed words and the column.
  void compile(std::size_t slot, std::string_view expr, Use use, const std::string& file, std::size_t line,
               const std::string& key) {
    std::vector<Token> toks = lex(expr);
    std::size_t pos = 0;
    std::size_t atoms = 0;
    int negated = 0;  // how many `!` stand over the term being read
    std::vector<Op> prog;
    std::string problem;
    std::size_t at = 0;
    const auto fail = [&](std::size_t col, const char* what) {
      if (problem.empty()) {
        problem = what;
        at = col;
      }
    };
    const auto peek = [&]() -> const Token& { return toks[std::min(pos, toks.size() - 1)]; };
    const auto take = [&]() -> const Token& { return toks[std::min(pos++, toks.size() - 1)]; };
    const auto expect = [&](Token::Kind kind, const char* what) {
      if (peek().kind != kind) {
        fail(peek().col, what);
        return false;
      }
      ++pos;
      return true;
    };
    std::function<void(int)> or_expr;
    std::function<void(int)> unary;
    const auto string_arg = [&]() -> std::optional<std::string> {
      if (!expect(Token::Kind::LParen, "a call needs (")) return std::nullopt;
      if (peek().kind != Token::Kind::Str) {
        fail(peek().col, peek().kind == Token::Kind::Int ? "a call takes a quoted name, never a number"
                                                         : "a call needs a quoted name");
        return std::nullopt;
      }
      return take().text;
    };
    const auto atom = [&](int depth) {
      const Token& t = take();
      if (t.kind == Token::Kind::LParen) {
        or_expr(depth + 1);
        expect(Token::Kind::RParen, "a ( is not closed");
        return;
      }
      if (t.kind != Token::Kind::Name) {
        fail(t.col, "a term is expected");
        return;
      }
      if (++atoms > 32) fail(t.col, "more than 32 atoms");
      if (t.text == "true" || t.text == "false") {
        prog.push_back(Op{Op::Code::Const, t.text == "true" ? 1u : 0u});
        return;
      }
      if (t.text == "runes" || t.text == "journey") {
        const bool runes = t.text == "runes";
        if (latched(use) && !runes) fail(t.col, w1_refusal(use));
        if (!expect(Token::Kind::Ge, "runes and journey take >= and a number")) return;
        if (peek().kind != Token::Kind::Int) {
          fail(peek().col, "runes and journey take >= and a number");
          return;
        }
        const long n = std::stol(take().text);
        if (runes && (n < 0 || n > 7)) fail(t.col, "runes takes 0 to 7");
        if (!runes && (n < 1 || n > 8)) fail(t.col, "journey takes 1 to 8");
        if (runes && n > 0 && !k.catalogue_.find("runes.ge" + std::to_string(n))) {
          fail(t.col, "runes needs its runes.ge alias in the catalogue");
        }
        prog.push_back(Op{runes ? Op::Code::Runes : Op::Code::Journey, static_cast<std::uint32_t>(n)});
        return;
      }
      if (t.text == "met" || t.text == "attacked" || t.text == "beside" || t.text == "saw_fall") {
        // A memory term (proposal 0008): one of four counts the engine folds, against a number. Only where 0008 §3
        // rule 3 allows it: a `known` or `self` segment of an NPC's own file.
        const std::uint32_t which = t.text == "met" ? 0u : t.text == "attacked" ? 1u : t.text == "beside" ? 2u : 3u;
        if (use != Use::Segment && use != Use::SelfSegment) {
          fail(t.col, "a memory term stands only in a known or self segment of an NPC's own file (proposal 0008)");
        }
        if (!expect(Token::Kind::Ge, "a memory term takes >= and a number")) return;
        if (peek().kind != Token::Kind::Int) {
          fail(peek().col, "a memory term takes >= and a number");
          return;
        }
        const long n = std::stol(take().text);
        if (n < 1 || n > 999) fail(t.col, "a memory term takes 1 to 999");
        prog.push_back(Op{Op::Code::Recall, (static_cast<std::uint32_t>(n) & kRecallCountMask) |
                                                (which << kRecallWhichShift) | (negated % 2 != 0 ? kRecallNegated : 0u)});
        return;
      }
      const std::string name = t.text;
      if (name == "flag" || name == "boss" || name == "passed") {
        const auto a = string_arg();
        if (!a) return;
        expect(Token::Kind::RParen, "a call is not closed");
        const std::string alias = name == "boss" ? "boss." + *a : *a;
        if (!is_alias(alias)) {
          fail(t.col, "not an alias");
          return;
        }
        if (alias.rfind("grace.", 0) == 0) fail(t.col, "grace flags never gate content");
        const auto i = k.catalogue_.find(alias);
        if (!i) {
          fail(t.col, name == "boss"     ? "boss() names no boss alias of the catalogue"
                      : name == "passed" ? "passed() names no alias of the catalogue"
                                         : "flag() names no alias of the catalogue");
          return;
        }
        if (name == "passed") {
          if (latched(use)) fail(t.col, w1_refusal(use));
          if (k.catalogue_.flags[*i].outcome) {
            fail(t.col, "passed() asks a flag of the kind state; an outcome stays set: use flag()");
          }
        } else if (told(use) && !k.catalogue_.flags[*i].outcome && negated % 2 == 0 && !ephemeral) {
          fail(t.col, use == Use::Segment || use == Use::SelfSegment
                          ? "this line vanishes when the state clears: use passed(), or set ephemeral = true"
                          : "this line vanishes when the state clears: use passed()");
        }
        prog.push_back(Op{name == "passed" ? Op::Code::Passed : Op::Code::Flag, static_cast<std::uint32_t>(*i)});
        return;
      }
      if (name == "world" || (name == "knows" && (use == Use::Segment || use == Use::SelfSegment))) {
        const auto a = string_arg();
        if (!a) return;
        expect(Token::Kind::RParen, "a call is not closed");
        if (name == "world" && personal(use)) fail(t.col, "a personal file reads knows(), never world()");
        const auto i = world_index(*a);
        if (!i) {
          fail(t.col, name == "world" ? "world() names no world stage" : "knows() names no world stage");
          return;
        }
        deps[slot].push_back(k.stage_when_[*i]);
        if (use == Use::Library || name == "knows") {
          // What an NPC has heard of is never read under `!`: not knowing is no fact of the land (W11).
          if (negated > 0) {
            fail(t.col, name == "world" ? "world() reads as knows() in the library, and never stands under ! (W11)"
                                        : "knows() never stands under ! (W11)");
          }
          prog.push_back(Op{Op::Code::Knows, static_cast<std::uint32_t>(*i)});
          return;
        }
        prog.push_back(Op{Op::Code::World, static_cast<std::uint32_t>(*i)});
        return;
      }
      if ((name == "during" || name == "since") && personal(use)) {
        const auto a = string_arg();
        if (!a) return;
        expect(Token::Kind::RParen, "a call is not closed");
        if (subject == nullptr) {
          fail(t.col, "during() and since() read a persona's own stages, and this profile has none");
          return;
        }
        std::optional<std::size_t> stage;
        for (std::size_t i = 0; i < subject->stages.size(); ++i) {
          if (subject->stages[i].id == *a) stage = i;
        }
        if (!stage) {
          fail(t.col, "during() and since() name a stage of the file's own persona");
          return;
        }
        // The stage must be one the strict rule settles (NPC §3.2): one that shows something of its own.
        if (*stage != 0 && !subject->stages[*stage].shows) {
          fail(t.col, "during() and since() name a stage that shows something of its own");
          return;
        }
        deps[slot].push_back(subject->stages[*stage].when);
        prog.push_back(Op{name == "during" ? Op::Code::During : Op::Code::Since, static_cast<std::uint32_t>(*stage)});
        return;
      }
      if (name == "region") {
        const auto a = string_arg();
        if (!a) return;
        expect(Token::Kind::RParen, "a call is not closed");
        if (latched(use)) fail(t.col, w1_refusal(use));
        if (use == Use::Library && (place.empty() || *a != place)) {
          fail(t.col, "the library reads region() only in a places entry, and only for that entry's own region");
        }
        if (use == Use::SelfSegment) fail(t.col, "a self segment is in the cached prefix, and reads no region()");
        const auto i = region_index(*a);
        if (!i) {
          fail(t.col, "region() names no region of regions.toml");
          return;
        }
        prog.push_back(Op{Op::Code::Region, static_cast<std::uint32_t>(*i)});
        return;
      }
      if (name == "reached") {
        // O207's latch: a region the Tarnished has stood in this journey. It only grows, so a self segment in the
        // cached prefix may read it (its prefix changes once per region at most), and any library entry may.
        const auto a = string_arg();
        if (!a) return;
        expect(Token::Kind::RParen, "a call is not closed");
        if (latched(use)) fail(t.col, w1_refusal(use));
        const auto i = region_index(*a);
        if (!i) {
          fail(t.col, "reached() names no region of regions.toml");
          return;
        }
        prog.push_back(Op{Op::Code::Reached, static_cast<std::uint32_t>(*i)});
        return;
      }
      if (name == "stage") {
        const auto a = string_arg();
        if (!a) return;
        if (!expect(Token::Kind::Comma, "stage() takes two quoted names")) return;
        if (peek().kind != Token::Kind::Str) {
          fail(peek().col, "stage() takes two quoted names");
          return;
        }
        const std::string b = take().text;
        expect(Token::Kind::RParen, "a call is not closed");
        if (latched(use)) fail(t.col, w1_refusal(use));
        const auto it = stage_slot.find({*a, b});
        if (it == stage_slot.end()) {
          fail(t.col, "stage() names no persona's or track's stage");
          return;
        }
        deps[slot].push_back(it->second);
        prog.push_back(Op{Op::Code::Stage, static_cast<std::uint32_t>(it->second)});
        return;
      }
      if (name == "knows") {
        fail(t.col, use == Use::Library       ? "the library knows no NPC: its world() reads as knows() for each NPC that links it"
                    : use == Use::NewsSegment ? "a news segment feeds known(P), and never reads knows()"
                                              : "knows() belongs to the KB's requires, which v0.2 does not read");
        return;
      }
      fail(t.col, "an unknown call");
    };
    unary = [&](int depth) {
      if (depth > 8) {
        fail(peek().col, "nests deeper than 8");
        return;
      }
      if (peek().kind == Token::Kind::Not) {
        const Token& t = take();
        if (latched(use)) fail(t.col, w1_refusal(use));
        ++negated;
        unary(depth + 1);
        --negated;
        prog.push_back(Op{Op::Code::Not, 0});
        return;
      }
      atom(depth);
    };
    const auto and_expr = [&](int depth) {
      unary(depth);
      while (problem.empty() && peek().kind == Token::Kind::And) {
        ++pos;
        unary(depth);
        prog.push_back(Op{Op::Code::And, 0});
      }
    };
    or_expr = [&](int depth) {
      and_expr(depth);
      while (problem.empty() && peek().kind == Token::Kind::Or) {
        ++pos;
        and_expr(depth);
        prog.push_back(Op{Op::Code::Or, 0});
      }
    };
    if (toks.size() == 1) fail(1, "is empty");
    or_expr(0);
    if (problem.empty() && peek().kind != Token::Kind::End) fail(peek().col, "a term is left over");
    if (!problem.empty()) {
      errors.add(file, line, key + ": " + problem + " (column " + std::to_string(at) + ")");
      k.programs_[slot] = {Op{Op::Code::Const, 0}};
      deps[slot].clear();
      return;
    }
    k.programs_[slot] = std::move(prog);
  }

  // A cycle among stage() and world() is an error, and a chain of stage() deeper than 4 too (MEM §6.5).
  void check_cycles(const std::vector<std::tuple<std::size_t, std::string, std::size_t, std::string>>& where) {
    std::vector<std::uint8_t> mark(k.programs_.size(), 0);  // 0 new, 1 on the path, 2 done
    std::vector<std::size_t> depth(k.programs_.size(), 0);
    std::function<bool(std::size_t)> visit = [&](std::size_t s) -> bool {
      if (mark[s] == 1) return false;
      if (mark[s] == 2) return true;
      mark[s] = 1;
      std::size_t d = 0;
      for (const std::size_t n : deps[s]) {
        if (!visit(n)) return false;
        d = std::max(d, depth[n] + 1);
      }
      depth[s] = d;
      mark[s] = 2;
      return true;
    };
    for (const auto& [slot, file, line, key] : where) {
      std::fill(mark.begin(), mark.end(), std::uint8_t{0});
      if (!visit(slot)) {
        errors.add(file, line, key + ": stage() or world() reads itself in a cycle");
        for (std::size_t s = 0; s < k.programs_.size(); ++s) deps[s].clear();  // evaluation must end
        for (auto& p : k.programs_) p = {Op{Op::Code::Const, 0}};
        return;
      }
      if (depth[slot] > 4) errors.add(file, line, key + ": stage() and world() chain deeper than 4");
    }
  }
};

namespace {

// ---- Evaluation (MEM §6.6) ----

Tri kleene_not(Tri v) { return v == Tri::T ? Tri::F : v == Tri::F ? Tri::T : Tri::U; }
Tri kleene_and(Tri a, Tri b) {
  if (a == Tri::F || b == Tri::F) return Tri::F;
  return a == Tri::T && b == Tri::T ? Tri::T : Tri::U;
}
Tri kleene_or(Tri a, Tri b) {
  if (a == Tri::T || b == Tri::T) return Tri::T;
  return a == Tri::F && b == Tri::F ? Tri::F : Tri::U;
}

}  // namespace

// The NPC a knowledge file's criteria are read for (proposal 0006 §4.4): the stage whose content its prompt shows, and
// the world stages it has heard of, each as surely as known(P) holds it.
struct NpcEval {
  bool tracked = false;          // a persona with a stage track; a character has none
  std::size_t content = 0;       // its content stage: the last stage up to the active one that shows and whose when holds
  std::size_t content_when = 0;  // that stage's program, for MEM §7.4
  std::vector<std::optional<Certainty>> knows;  // per world stage
  Recall recall;                                // what it remembers of the Tarnished (proposal 0008)
};

// A memory term for an NPC (proposal 0008). In the favouring reading the term holds where it stands plainly and
// fails where it stands under `!`, so the criterion reads as its most open; with no NPC, nothing is remembered.
Tri recall_term(std::uint32_t a, const Recall& r) {
  if (r.favour) return (a & kRecallNegated) != 0 ? Tri::F : Tri::T;
  const std::uint32_t n = a & kRecallCountMask;
  const std::uint32_t have[4] = {r.met, r.attacked, r.beside, r.saw_fall};
  return have[(a >> kRecallWhichShift) & 3u] >= n ? Tri::T : Tri::F;
}

struct KnowledgeEval {
  const std::vector<std::vector<KnowledgeOp>>& programs;
  const std::vector<std::size_t>& stage_when;
  const std::vector<WorldStage>& stages;
  const std::vector<Region>& regions;
  const Catalogue& catalogue;
  const FlagState& fs;
  std::vector<std::optional<Tri>> world;  // memo per world stage
  const NpcEval* npc = nullptr;           // for knows(), during() and since(); none: no one knows, no stage holds

  Tri flag(std::size_t i) const { return fs.flag(i); }

  // O207's latch: True once the region is reached; False for another while some region is, since then where the
  // Tarnished has gone is being read; Unknown while none is. And the region's gate, the event that opens its part of
  // the game, beside it: a gate whose flags are not all verified holds nothing yet (MEM §7.4).
  Tri stood(std::uint32_t r) const {
    if (r < fs.reached.size() && fs.reached[r] != 0) return Tri::T;
    return std::any_of(fs.reached.begin(), fs.reached.end(), [](std::uint8_t b) { return b != 0; }) ? Tri::F : Tri::U;
  }
  Tri reached(std::uint32_t r) {
    const Tri was = stood(r);
    if (was == Tri::F || r >= regions.size() || !regions[r].gate) return was;
    const std::size_t gate = *regions[r].gate;
    Tri open = run(gate);
    if (open == Tri::T && !atoms_ok(gate)) open = Tri::U;
    return kleene_and(was, open);
  }

  Tri runes(std::uint32_t n) const {
    if (n == 0) return Tri::T;
    const auto i = catalogue.find("runes.ge" + std::to_string(n));
    return i ? flag(*i) : Tri::U;
  }

  Tri world_stage(std::size_t x) {
    if (world[x]) return *world[x];
    world[x] = Tri::U;  // a cycle is refused at load; this only bounds a defect
    Tri v = run(stage_when[x]);
    if (v == Tri::T && stages[x].spoiler >= 2 && !atoms_ok(stage_when[x])) v = Tri::U;  // MEM §7.4
    world[x] = v;
    return v;
  }

  Tri run(std::size_t slot) {
    std::vector<Tri> st;
    for (const KnowledgeOp& op : programs[slot]) {
      switch (op.code) {
        case KnowledgeOp::Code::Const:
          st.push_back(op.a != 0 ? Tri::T : Tri::F);
          break;
        case KnowledgeOp::Code::Flag:
          st.push_back(flag(op.a));
          break;
        case KnowledgeOp::Code::Passed:
          st.push_back(fs.past(op.a));
          break;
        case KnowledgeOp::Code::Runes:
          st.push_back(runes(op.a));
          break;
        case KnowledgeOp::Code::Journey:
          st.push_back(fs.journey >= op.a ? Tri::T : Tri::F);
          break;
        case KnowledgeOp::Code::Region:
          st.push_back(fs.region ? (*fs.region == regions[op.a].key ? Tri::T : Tri::F) : Tri::U);
          break;
        case KnowledgeOp::Code::Reached:
          st.push_back(reached(op.a));
          break;
        case KnowledgeOp::Code::Stage:
          st.push_back(run(op.a));
          break;
        case KnowledgeOp::Code::World:
          st.push_back(world_stage(op.a));
          break;
        case KnowledgeOp::Code::Knows: {
          // It holds when the stage holds and this NPC has the news by some path of known(P); a stage that is
          // Unknown stays Unknown, and hides.
          const Tri w = world_stage(op.a);
          const bool has = npc != nullptr && op.a < npc->knows.size() && npc->knows[op.a].has_value();
          st.push_back(w != Tri::T ? w : has ? Tri::T : Tri::F);
          break;
        }
        case KnowledgeOp::Code::During:
          st.push_back(npc != nullptr && npc->tracked && npc->content == op.a ? Tri::T : Tri::F);
          break;
        case KnowledgeOp::Code::Since:
          st.push_back(npc != nullptr && npc->tracked && npc->content >= op.a ? Tri::T : Tri::F);
          break;
        case KnowledgeOp::Code::Recall:
          st.push_back(recall_term(op.a, npc != nullptr ? npc->recall : Recall{}));
          break;
        case KnowledgeOp::Code::Not:
          if (!st.empty()) st.back() = kleene_not(st.back());
          break;
        case KnowledgeOp::Code::And:
        case KnowledgeOp::Code::Or: {
          if (st.size() < 2) return Tri::U;
          const Tri b = st.back();
          st.pop_back();
          st.back() = op.code == KnowledgeOp::Code::And ? kleene_and(st.back(), b) : kleene_or(st.back(), b);
          break;
        }
      }
    }
    return st.size() == 1 ? st.back() : Tri::U;
  }

  // The encyclopedia's reading (O234; Knowledge::book_open), for a text a place or an event opens: a place holds once
  // the Tarnished has stood in it, whatever its gate, and what a character would have to have heard holds as the world
  // does. The Great Runes are not asked of the reader: they have no word in the criterion, wherever they stand in it,
  // and a criterion of nothing else has none (nullopt).
  std::optional<Tri> read(std::size_t slot) {
    std::vector<std::optional<Tri>> st;
    for (const KnowledgeOp& op : programs[slot]) {
      switch (op.code) {
        case KnowledgeOp::Code::Const:
          st.push_back(op.a != 0 ? Tri::T : Tri::F);
          break;
        case KnowledgeOp::Code::Flag:
          st.push_back(flag(op.a));
          break;
        case KnowledgeOp::Code::Passed:
          st.push_back(fs.past(op.a));
          break;
        case KnowledgeOp::Code::Runes:
          st.push_back(std::nullopt);
          break;
        case KnowledgeOp::Code::Journey:
          st.push_back(fs.journey >= op.a ? Tri::T : Tri::F);
          break;
        case KnowledgeOp::Code::Region:
        case KnowledgeOp::Code::Reached:
          st.push_back(stood(op.a));
          break;
        case KnowledgeOp::Code::Stage:
          st.push_back(read(op.a));
          break;
        case KnowledgeOp::Code::World:
        case KnowledgeOp::Code::Knows:
          st.push_back(world_stage(op.a));
          break;
        case KnowledgeOp::Code::During:
        case KnowledgeOp::Code::Since:
        case KnowledgeOp::Code::Recall:
          st.push_back(Tri::F);  // no text of the library asks one, and the reader is no character
          break;
        case KnowledgeOp::Code::Not:
          if (!st.empty() && st.back()) st.back() = kleene_not(*st.back());
          break;
        case KnowledgeOp::Code::And:
        case KnowledgeOp::Code::Or: {
          if (st.size() < 2) return Tri::U;
          const std::optional<Tri> b = st.back();
          st.pop_back();
          if (!st.back()) {
            st.back() = b;
          } else if (b) {
            st.back() = op.code == KnowledgeOp::Code::And ? kleene_and(*st.back(), *b) : kleene_or(*st.back(), *b);
          }
          break;
        }
      }
    }
    return st.size() == 1 ? st.back() : std::optional<Tri>(Tri::U);
  }

  // Every flag atom of the program, through stage() and world(), verified and valid (MEM §7.4).
  bool atoms_ok(std::size_t slot) const {
    for (const KnowledgeOp& op : programs[slot]) {
      switch (op.code) {
        case KnowledgeOp::Code::Passed:
          if (fs.past(op.a) == Tri::U) return false;
          break;
        case KnowledgeOp::Code::Flag:
          if (!fs.have_frame || op.a >= fs.verified.size() || fs.verified[op.a] == 0 || fs.valid[op.a] == 0) return false;
          break;
        case KnowledgeOp::Code::Runes:
          if (op.a > 0) {
            const auto i = catalogue.find("runes.ge" + std::to_string(op.a));
            if (!i || !fs.have_frame || fs.verified[*i] == 0 || fs.valid[*i] == 0) return false;
          }
          break;
        case KnowledgeOp::Code::Stage:
          if (!atoms_ok(op.a)) return false;
          break;
        case KnowledgeOp::Code::World:
        case KnowledgeOp::Code::Knows:
          if (!atoms_ok(stage_when[op.a])) return false;
          break;
        case KnowledgeOp::Code::During:
        case KnowledgeOp::Code::Since:
          // What settled the content stage must itself be verified.
          if (npc == nullptr || !npc->tracked || !atoms_ok(npc->content_when)) return false;
          break;
        default:
          break;
      }
    }
    return true;
  }
};

namespace {

// A persona's content stage (0006 §4.4; NPC §3.2's strict rule): the last stage up to the active one that shows
// something of its own and whose when holds. A stage that only restricts takes the one before it, the base stage
// always holds, and an unverified stage is never the content stage.
void settle_content(NpcEval& npc, const KnowledgePersona& p, std::size_t active, KnowledgeEval& e) {
  if (p.stages.empty()) return;
  npc.tracked = true;
  npc.content = 0;
  npc.content_when = p.stages[0].when;
  active = std::min(active, p.stages.size() - 1);
  for (std::size_t i = 1; i <= active; ++i) {
    if (p.stages[i].shows && e.run(p.stages[i].when) == Tri::T) {
      npc.content = i;
      npc.content_when = p.stages[i].when;
    }
  }
}

// A list of criteria of which any one holds: True, and by MEM §7.4 on its own at a spoiler of 2 or more (O173).
bool any_holds(KnowledgeEval& e, const std::vector<std::size_t>& any, const std::vector<std::uint8_t>& reads, std::uint8_t spoiler) {
  for (std::size_t i = 0; i < any.size(); ++i) {
    if (e.run(any[i]) != Tri::T) continue;
    const std::uint8_t read = i < reads.size() ? reads[i] : std::uint8_t{3};
    if (std::max(spoiler, read) < 2 || e.atoms_ok(any[i])) return true;
  }
  return false;
}

}  // namespace

const char* to_string(Tri v) noexcept { return v == Tri::T ? "T" : v == Tri::F ? "F" : "U"; }
const char* to_string(Certainty v) noexcept {
  const auto i = static_cast<std::size_t>(v);
  return i < kCertaintyNames.size() ? kCertaintyNames[i].data() : "rumour";
}
const char* to_string(Path v) noexcept {
  const auto i = static_cast<std::size_t>(v);
  return i < kPathNames.size() ? kPathNames[i].data() : "word";
}

std::optional<std::size_t> Catalogue::find(std::string_view alias) const noexcept {
  for (std::size_t i = 0; i < flags.size(); ++i) {
    if (flags[i].alias == alias) return i;
  }
  return std::nullopt;
}

const CatalogueBlock* Catalogue::block(std::string_view alias) const noexcept {
  for (const CatalogueBlock& b : blocks) {
    if (b.alias == alias) return &b;
  }
  return nullptr;
}

bool Catalogue::verified(std::size_t flag, Realm realm) const noexcept {
  if (flag >= flags.size()) return false;
  return flags[flag].verified && (!flags[flag].ci || realm == Realm::Eval);
}

// O209: no step of verification stands between the research and the game. An id from research is read as it is;
// `verified` records a check in game and gates nothing.
bool Catalogue::read(std::size_t flag, Realm realm) const noexcept {
  if (flag >= flags.size()) return false;
  const CatalogueFlag& f = flags[flag];
  if (f.made()) {  // of flags with an id each, never of made ones
    const auto known = [&](std::size_t i) { return read(i, realm); };
    return std::all_of(f.when_set.begin(), f.when_set.end(), known) &&
           std::all_of(f.when_clear.begin(), f.when_clear.end(), known);
  }
  return f.id != 0 && (!f.ci || realm == Realm::Eval);
}

Tri FlagState::flag(std::size_t i) const noexcept {
  if (!have_frame || i >= bits.size() || verified[i] == 0 || valid[i] == 0) return Tri::U;
  return bits[i] != 0 ? Tri::T : Tri::F;
}

Tri FlagState::past(std::size_t i) const noexcept {
  return i < passed.size() && passed[i] != 0 ? Tri::T : flag(i);
}

namespace {

std::string at_index(const char* table, std::size_t i) { return std::string(table) + "[" + std::to_string(i) + "]"; }

const ContentFile* other(const ContentPack& pack, std::string_view path) {
  for (const ContentFile& f : pack.others) {
    if (f.path == path) return &f;
  }
  return nullptr;
}

std::vector<std::string> json_strings(const nlohmann::json& j, const char* key) {
  std::vector<std::string> out;
  if (const auto it = j.find(key); it != j.end() && it->is_array()) {
    for (const auto& v : *it) {
      if (v.is_string()) out.push_back(v.get<std::string>());
    }
  }
  return out;
}

std::string json_string(const nlohmann::json& j, const char* key) {
  if (const auto it = j.find(key); it != j.end() && it->is_string()) return it->get<std::string>();
  return {};
}

}  // namespace

proto::Expected<Knowledge, std::vector<ContentError>> Knowledge::build(const ContentPack& pack,
                                                                       std::span<const KnowledgeSubject> characters) {
  std::vector<ContentError> problems;
  Errors errors(problems);
  Knowledge k;
  KnowledgeBuilder b{k, pack, errors, {}, {}};

  // flags/catalog.toml
  if (const ContentFile* f = other(pack, kCataloguePath)) {
    const std::size_t before = errors.count();
    if (auto t = parse(*f, kCatalogueMaxBytes, errors)) {
      Checker(f->path, errors).check(*t, kCatalogueSpec, "");
      if (errors.count() == before) {
        if (const auto* blocks = (*t)["block"].as_array()) {
          for (std::size_t i = 0; i < blocks->size(); ++i) {
            const toml::table& bt = *blocks->get(i)->as_table();
            CatalogueBlock cb;
            cb.alias = bt["alias"].value_or(std::string());
            cb.base = static_cast<std::uint32_t>(bt["base"].value_or(std::int64_t{0}));
            cb.verified = bt["verified"].value_or(false);
            if (!is_slug(cb.alias, 32)) errors.add(f->path, line_of(*blocks->get(i)), at_index("block", i) + ".alias: must be a slug");
            if (k.catalogue_.block(cb.alias) != nullptr) {
              errors.add(f->path, line_of(*blocks->get(i)), at_index("block", i) + ".alias: is not unique");
            }
            k.catalogue_.blocks.push_back(std::move(cb));
          }
        }
        if (const auto* flags = (*t)["flag"].as_array()) {
          for (std::size_t i = 0; i < flags->size(); ++i) {
            const toml::table& ft = *flags->get(i)->as_table();
            const std::size_t ln = line_of(*flags->get(i));
            const std::string at = at_index("flag", i);
            CatalogueFlag cf;
            cf.alias = ft["alias"].value_or(std::string());
            cf.block = ft["block"].value_or(std::string());
            cf.offset = static_cast<std::uint8_t>(ft["offset"].value_or(std::int64_t{0}));
            cf.outcome = ft["kind"].value_or(std::string()) == "outcome";
            cf.ng = enum_of<Ng>(ft["ng"].value_or(std::string()), kNg, Ng::Unknown);
            cf.verified = ft["verified"].value_or(false);
            cf.spoiler = static_cast<std::uint8_t>(ft["spoiler"].value_or(std::int64_t{0}));
            cf.dlc = ft["dlc"].value_or(false);
            cf.core = ft["core"].value_or(false);
            cf.match = strings_at(ft, "match");
            const std::vector<std::string> evidence = strings_at(ft, "evidence");
            cf.ci = std::any_of(evidence.begin(), evidence.end(), [](const std::string& e) { return e.rfind("ci:", 0) == 0; });
            if (!is_alias(cf.alias)) errors.add(f->path, ln, at + ".alias: must be an alias, as boss.godrick");
            if (k.catalogue_.find(cf.alias)) errors.add(f->path, ln, at + ".alias: is not unique");
            const bool has_id = ft.contains("id");
            const bool has_block = ft.contains("block") || ft.contains("offset");
            const bool has_when = ft.contains("when_set") || ft.contains("when_clear");
            if (int{has_id} + int{has_block} + int{has_when} != 1) {
              errors.add(f->path, ln, at + ": needs an id, or a block and its offset, or the flags it is made of");
            }
            if (has_when && (!ft.contains("when_set") || cf.outcome || cf.alias.size() > kMadeAliasMax)) {
              errors.add(f->path, ln, at + ".when_set: a flag made of others is of the kind state, names at least one that "
                                           "must be set, and has an alias of at most 27 characters");
            }
            if (has_block && !(ft.contains("block") && ft.contains("offset"))) {
              errors.add(f->path, ln, at + ": a block flag needs both its block and its offset");
            }
            if (has_id) {
              cf.id = static_cast<std::uint32_t>(ft["id"].value_or(std::int64_t{0}));
            } else if (const CatalogueBlock* blk = k.catalogue_.block(cf.block)) {
              cf.id = blk->base == 0 ? 0 : blk->base + cf.offset;
            } else if (!cf.block.empty()) {
              errors.add(f->path, ln, at + ".block: names no block of the catalogue");
            }
            if (cf.verified && evidence.empty()) errors.add(f->path, ln, at + ".verified: needs its evidence (MEM §6.3)");
            if (cf.verified && cf.id == 0 && !has_when) {
              errors.add(f->path, ln, at + ".verified: an unresolved alias is never verified");
            }
            k.catalogue_.flags.push_back(std::move(cf));
          }
          // The flags a step is made of, and the steps that prove an earlier one, once every row has its place.
          for (std::size_t i = 0; i < k.catalogue_.flags.size(); ++i) {
            for (const char* key : {"when_set", "when_clear"}) {
              std::vector<std::size_t>& of = std::string_view(key) == "when_set" ? k.catalogue_.flags[i].when_set
                                                                                 : k.catalogue_.flags[i].when_clear;
              for (const std::string& name : strings_at(*flags->get(i)->as_table(), key)) {
                const auto j = k.catalogue_.find(name);
                if (!j || flags->get(*j)->as_table()->contains("when_set")) {
                  errors.add(f->path, line_of(*flags->get(i)), at_index("flag", i) + "." + key +
                                                                   ": each is a flag of the catalogue with a number of its own");
                } else {
                  of.push_back(*j);
                }
              }
            }
            for (const std::string& name : strings_at(*flags->get(i)->as_table(), "proved_by")) {
              const auto j = k.catalogue_.find(name);
              if (!j || *j == i || k.catalogue_.flags[i].outcome || k.catalogue_.flags[*j].outcome) {
                errors.add(f->path, line_of(*flags->get(i)), at_index("flag", i) +
                                                                 ".proved_by: each is another flag, both of the kind state");
              } else {
                k.catalogue_.flags[i].proved_by.push_back(*j);
              }
            }
          }
        }
      }
    }
  }

  // flags/bodies.toml, each row by the catalogue's number for its step
  if (const ContentFile* f = other(pack, kBodiesPath)) {
    const std::size_t before = errors.count();
    if (auto t = parse(*f, kContentFileMaxBytes, errors)) {
      Checker(f->path, errors).check(*t, kBodiesSpec, "");
      const toml::array* const rows = errors.count() == before ? (*t)["step"].as_array() : nullptr;
      for (std::size_t i = 0; rows != nullptr && i < rows->size(); ++i) {
        const toml::table& row = *rows->get(i)->as_table();
        const std::size_t ln = line_of(*rows->get(i));
        const std::string at = at_index("step", i) + ".alias";
        const auto step = k.catalogue_.find(row["alias"].value_or(std::string_view()));
        if (!step || k.catalogue_.flags[*step].outcome) {
          errors.add(f->path, ln, at + ": names no step of the catalogue (kind = \"state\")");
          continue;
        }
        StepBodies s;
        s.number = k.catalogue_.flags[*step].id;
        if (s.number == 0) {
          errors.add(f->path, ln, at + ": has no number, so no body can bear it out");
          continue;
        }
        if (std::any_of(k.step_bodies_.begin(), k.step_bodies_.end(),
                        [&](const StepBodies& b) { return b.number == s.number; })) {
          errors.add(f->path, ln, at + ": has a row already, by its number");
        }
        const auto numbers = [&](std::string_view key) {
          std::vector<std::uint32_t> out;
          if (const auto* list = row[key].as_array()) {
            for (const toml::node& n : *list) out.push_back(static_cast<std::uint32_t>(n.value_or(std::int64_t{0})));
          }
          return out;
        };
        s.bodies = numbers("bodies"), s.set = numbers("set"), s.clear = numbers("clear"), s.other = numbers("other");
        s.likely = row["likely"].value_or(false);
        s.who = whose(k.catalogue_.flags[*step].alias);
        k.step_bodies_.push_back(std::move(s));
      }
    }
  }

  // regions.toml
  if (const ContentFile* f = other(pack, kRegionsPath)) {
    const std::size_t before = errors.count();
    if (auto t = parse(*f, kContentFileMaxBytes, errors)) {
      Checker(f->path, errors).check(*t, kRegionsSpec, "");
      if (errors.count() == before) {
        if (const auto* rs = (*t)["region"].as_array()) {
          for (std::size_t i = 0; i < rs->size(); ++i) {
            const toml::table& rt = *rs->get(i)->as_table();
            Region r;
            r.key = rt["key"].value_or(std::string());
            r.name = rt["name"].value_or(std::string());
            r.sky = rt["sky"].value_or(false);
            if (!is_region(r.key)) errors.add(f->path, line_of(*rs->get(i)), at_index("region", i) + ".key: must be a region key");
            if (b.region_index(r.key)) errors.add(f->path, line_of(*rs->get(i)), at_index("region", i) + ".key: is not unique");
            for (const std::string& name : strings_at(rt, "maps")) {
              const auto map = map_of(name, k.regions_.size());
              if (!map) {
                errors.add(f->path, line_of(*rs->get(i)), at_index("region", i) +
                                                              ".maps: each is a map of the game's below m60, as m13 or m11_10");
              } else if (std::any_of(k.region_maps_.begin(), k.region_maps_.end(), [&](const RegionMap& m) {
                           return m.area == map->area && m.block == map->block;
                         })) {
                errors.add(f->path, line_of(*rs->get(i)), at_index("region", i) + ".maps: a map belongs to one region");
              } else {
                k.region_maps_.push_back(*map);
              }
            }
            if (const auto* areas = rt["areas"].as_array()) {
              for (const toml::node& n : *areas) {
                const auto area = static_cast<std::uint32_t>(n.value_or(std::int64_t{0}));
                if (std::any_of(k.region_areas_.begin(), k.region_areas_.end(),
                                [&](const RegionArea& m) { return m.area == area; })) {
                  errors.add(f->path, line_of(*rs->get(i)), at_index("region", i) + ".areas: an area belongs to one region");
                } else {
                  k.region_areas_.push_back({area, k.regions_.size()});
                }
              }
            }
            r.beside = strings_at(rt, "beside");
            k.regions_.push_back(std::move(r));
          }
          // A border has two sides: whoever is named names back.
          for (std::size_t i = 0; i < k.regions_.size(); ++i) {
            for (const std::string& other : k.regions_[i].beside) {
              const auto it = std::find_if(k.regions_.begin(), k.regions_.end(), [&](const Region& r) { return r.key == other; });
              if (it == k.regions_.end() || other == k.regions_[i].key ||
                  std::find(it->beside.begin(), it->beside.end(), k.regions_[i].key) == it->beside.end()) {
                errors.add(f->path, line_of(*rs->get(i)),
                           at_index("region", i) + ".beside: each is another region, which names this one too");
              }
            }
          }
        }
      }
    }
  }

  if (const ContentFile* f = other(pack, kWordsPath)) {
    const std::size_t before = errors.count();
    if (auto t = parse(*f, kContentFileMaxBytes, errors)) {
      Checker(f->path, errors).check(*t, kWordsSpec, "");
      if (errors.count() == before) {
        for (const std::string& some : strings_at(*t, "everyday")) k.held_.add_text(some);
        for (const std::string& some : strings_at(*t, "as_typed")) {
          for (const std::string& w : topic_words(some)) k.slips_.add_as_typed(w);
        }
        if (const auto* as = (*t)["both"].as_array()) {
          for (std::size_t i = 0; i < as->size(); ++i) {
            const toml::table& at = *as->get(i)->as_table();
            BothWords both{{}, {}, {}, topic_words(at["topic"].value_or(std::string()))};
            bool worded = !both.topic.empty();
            for (auto [key, into] : {std::pair{"says", &both.says}, std::pair{"with", &both.with},
                                     std::pair{"unless", &both.unless}}) {
              for (const std::string& phrase : strings_at(at, key)) {
                into->push_back(topic_words(phrase));
                worded = worded && !into->back().empty();
              }
            }
            if (worded) {
              k.both_.push_back(std::move(both));
            } else {
              errors.add(f->path, line_of(*as->get(i)), at_index("both", i) + ": each of its phrases holds a word");
            }
          }
        }
      }
    }
  }

  // knowledge/aliases.toml: for matching only, so an alias may name a topic no file holds yet (MEM §5.4).
  if (const ContentFile* f = other(pack, kAliasesPath)) {
    const std::size_t before = errors.count();
    if (auto t = parse(*f, kContentFileMaxBytes, errors)) {
      Checker(f->path, errors).check(*t, kAliasesSpec, "");
      if (errors.count() == before) {
        for (auto [key, into] : {std::pair{"here", &k.here_}, std::pair{"here_words", &k.here_words_},
                                 std::pair{"here_not", &k.here_not_}, std::pair{"kin", &k.kin_},
                                 std::pair{"self_words", &k.self_words_}, std::pair{"self_not", &k.self_not_},
                                 std::pair{"back", &k.back_}, std::pair{"whole", &k.whole_},
                                 std::pair{"every_land", &k.every_land_}, std::pair{"idioms", &k.idioms_},
                                 std::pair{"own_life", &k.own_life_}, std::pair{"own_thing", &k.own_thing_},
                                 std::pair{"whole_names", &k.whole_names_}}) {
          for (const std::string& phrase : strings_at(*t, key)) {
            if (std::vector<std::string> words = topic_words(phrase); !words.empty()) into->push_back(std::move(words));
          }
        }
        // A manner of speaking stands in a line as it was typed or with its short forms written out ("you're a star").
        for (std::size_t i = 0, n = k.idioms_.size(); i < n; ++i) {
          std::string said;
          for (const std::string& w : k.idioms_[i]) said += w + " ";
          std::vector<std::string> out = written_out(said);
          if (out != k.idioms_[i]) k.idioms_.push_back(std::move(out));
        }
        // The longest first: "cost me an arm and a leg" before "an arm and a leg".
        std::stable_sort(k.idioms_.begin(), k.idioms_.end(),
                         [](const auto& a, const auto& b) { return a.size() > b.size(); });
        k.every_land_but_ = strings_at(*t, "every_land_but");
        k.described_ = static_cast<std::size_t>((*t)["described"].value_or(std::int64_t{0}));
        for (const std::string& name : strings_at(*t, "names")) {
          for (const std::string& w : topic_words(name)) {
            k.spelling_.add_name(w);
            k.held_.add_listed(w);
          }
        }
        for (const std::string& some : strings_at(*t, "ordinary")) {
          for (const std::string& w : topic_words(some)) k.spelling_.add_known(w);
        }
        if (const auto* lands = (*t)["land"].as_array()) {
          for (std::size_t i = 0; i < lands->size(); ++i) {
            const toml::table& at = *lands->get(i)->as_table();
            ToldLand land{{}, strings_at(at, "regions"), strings_at(at, "here")};
            for (const std::string& w : strings_at(at, "says")) land.says.push_back(topic_words(w));
            k.told_lands_.push_back(std::move(land));
          }
        }
        if (const auto* as = (*t)["alias"].as_array()) {
          for (std::size_t i = 0; i < as->size(); ++i) {
            const toml::table& at = *as->get(i)->as_table();
            TopicAlias a{strings_at(at, "says"), at["topic"].value_or(std::string()), line_of(*as->get(i))};
            const bool worded = !topic_words(a.topic).empty() &&
                                std::none_of(a.says.begin(), a.says.end(),
                                             [](const std::string& w) { return topic_words(w).empty(); });
            if (!worded) {
              errors.add(f->path, line_of(*as->get(i)), at_index("alias", i) + ": each of says and the topic holds a word");
              continue;
            }
            // Split once here: the selection matches every alias on each turn (TopicAlias).
            a.topic_words = topic_words(a.topic);
            for (const std::string& w : a.says) a.says_words.push_back(topic_words(w));
            k.aliases_.push_back(std::move(a));
          }
        }
      }
    }
  }

  // lexicon/public.toml: what the lints of authored text allow beside a text's own lexicon.
  if (const ContentFile* f = other(pack, kPublicLexiconPath)) {
    const std::size_t before = errors.count();
    if (auto t = parse(*f, kContentFileMaxBytes, errors)) {
      Checker(f->path, errors).check(*t, kPublicLexiconSpec, "");
      if (errors.count() == before) k.public_lexicon_ = strings_at(*t, "words");
    }
  }

  // Ids are unique across world stages, tracks and personas (MEM §12.2), so world() and stage() never collide.
  std::set<std::string> ids;
  for (const Persona& p : pack.personas) ids.insert(p.id);
  // Each persona's names (its display_name_fallback and its stages' own; O196): words KN8 knows, as lexicon/public.toml's.
  for (const Persona& p : pack.personas) {
    for (std::string& n : p.names()) k.persona_names_.push_back(std::move(n));
  }

  // world/stages.toml: read first, compiled once every slot exists.
  struct Pending {
    std::size_t slot;
    std::string when;
    Use use;
    std::string file;
    std::size_t line;
    std::string key;
  };
  std::vector<Pending> pending;
  if (const ContentFile* f = other(pack, kWorldStagesPath)) {
    const std::size_t before = errors.count();
    if (auto t = parse(*f, kContentFileMaxBytes, errors)) {
      Checker(f->path, errors).check(*t, kStagesSpec, "");
      if (errors.count() == before) {
        if (const auto* ss = (*t)["world_stage"].as_array()) {
          for (std::size_t i = 0; i < ss->size(); ++i) {
            const toml::table& st = *ss->get(i)->as_table();
            const std::size_t ln = line_of(*ss->get(i));
            const std::string at = at_index("world_stage", i);
            WorldStage w;
            w.id = st["id"].value_or(std::string());
            w.when = st["when"].value_or(std::string());
            w.boss = st["boss"].value_or(std::string());
            w.reach = enum_of<Reach>(st["reach"].value_or(std::string()), kReach, Reach::Linked);
            w.regions = strings_at(st, "regions");
            w.near_certainty = st["near"].value_or(std::string("rumour")) == "fact" ? Certainty::Fact : Certainty::Rumour;
            w.rank = static_cast<std::uint8_t>(st["rank"].value_or(std::int64_t{0}));
            w.spoiler = static_cast<std::uint8_t>(st["spoiler"].value_or(std::int64_t{0}));
            w.supersedes = strings_at(st, "supersedes");
            w.short_text = st["short"].value_or(std::string());
            w.line = st["line"].value_or(std::string());
            w.topics = strings_at(st, "topics");
            w.fallen = st["fallen"].value_or(std::string());
            w.about = st["about"].value_or(std::string());
            w.source_line = ln;
            if (!is_slug(w.id, 32)) errors.add(f->path, ln, at + ".id: must be a slug of at most 32 characters");
            if (!ids.insert(w.id).second) errors.add(f->path, ln, at + ".id: is not unique among world stages, tracks and personas");
            if (w.reach == Reach::Region && w.regions.empty()) errors.add(f->path, ln, at + ".regions: reach = region needs them");
            for (const std::string& r : w.regions) {
              if (!b.region_index(r)) errors.add(f->path, ln, at + ".regions: names no region of regions.toml");
            }
            if (!w.boss.empty() && !k.catalogue_.find("boss." + w.boss)) {
              errors.add(f->path, ln, at + ".boss: names no boss alias of the catalogue");
            }
            if (!w.fallen.empty() && w.boss.empty()) errors.add(f->path, ln, at + ".fallen: needs the stage's boss");
            if (!w.about.empty() && !is_slug(w.about, 32)) {
              errors.add(f->path, ln, at + ".about: must be a profile's id");
            }
            // `places`, the eval's pre-screen's alone (NPC §12.5): each a topic of the stage or a word of its short.
            for (const std::string& place : strings_at(st, "places")) {
              const bool topic = std::find(w.topics.begin(), w.topics.end(), place) != w.topics.end();
              const bool in_short = (" " + w.short_text + " ").find(" " + place + " ") != std::string::npos;
              if (!topic && !in_short) errors.add(f->path, ln, at + ".places: each a topic or a word of the short");
            }
            k.stage_when_.push_back(b.new_slot());
            pending.push_back(Pending{k.stage_when_.back(), w.when, Use::WorldStage, f->path, ln, at + ".when"});
            k.stages_.push_back(std::move(w));
          }
          for (std::size_t i = 0; i < k.stages_.size(); ++i) {
            for (const std::string& sup : k.stages_[i].supersedes) {
              if (sup.rfind("w:", 0) != 0 || !b.world_index(std::string_view(sup).substr(2))) {
                errors.add(f->path, k.stages_[i].source_line, at_index("world_stage", i) + ".supersedes: names no world stage");
              }
            }
          }
        }
      }
    }
  }

  // world/tracks.toml
  if (const ContentFile* f = other(pack, kTracksPath)) {
    const std::size_t before = errors.count();
    if (auto t = parse(*f, kContentFileMaxBytes, errors)) {
      Checker(f->path, errors).check(*t, kTracksSpec, "");
      if (errors.count() == before) {
        if (const auto* ts = (*t)["track"].as_array()) {
          for (std::size_t i = 0; i < ts->size(); ++i) {
            const toml::table& tt = *ts->get(i)->as_table();
            const std::size_t ln = line_of(*ts->get(i));
            const std::string at = at_index("track", i);
            Track tr;
            tr.id = tt["id"].value_or(std::string());
            tr.block = tt["block"].value_or(std::string());
            if (!is_slug(tr.id, 32)) errors.add(f->path, ln, at + ".id: must be a slug of at most 32 characters");
            if (!ids.insert(tr.id).second) errors.add(f->path, ln, at + ".id: is not unique among world stages, tracks and personas");
            if (!tr.block.empty() && k.catalogue_.block(tr.block) == nullptr) {
              errors.add(f->path, ln, at + ".block: names no block of the catalogue");
            }
            std::vector<std::size_t> slots;
            std::set<std::string> step_ids;
            const toml::array& steps = *tt["step"].as_array();
            for (std::size_t j = 0; j < steps.size(); ++j) {
              const toml::table& sp = *steps.get(j)->as_table();
              const std::size_t sl = line_of(*steps.get(j));
              TrackStep step;
              step.id = sp["id"].value_or(std::string());
              step.when = sp["when"].value_or(std::string());
              step.spoiler = static_cast<std::uint8_t>(sp["spoiler"].value_or(std::int64_t{0}));
              step.short_text = sp["short"].value_or(std::string());
              step.heard = sp["heard"].value_or(std::string());
              const std::string sat = at + "." + at_index("step", j);
              if (!is_slug(step.id, 32) || !step_ids.insert(step.id).second) {
                errors.add(f->path, sl, sat + ".id: must be a slug, unique in its track");
              }
              slots.push_back(b.new_slot());
              b.stage_slot[{tr.id, step.id}] = slots.back();
              pending.push_back(Pending{slots.back(), step.when, Use::Step, f->path, sl, sat + ".when"});
              tr.steps.push_back(std::move(step));
            }
            k.step_when_.push_back(std::move(slots));
            k.tracks_.push_back(std::move(tr));
          }
        }
      }
    }
  }

  // Each row's flag block agrees with the catalogue's block of that alias, the source of truth (MEM §6.1).
  for (const PersonaRow& row : pack.rows) {
    if (!row.enabled || !row.flag_block) continue;
    const CatalogueBlock* blk = k.catalogue_.block(row.flag_block->alias);
    if (blk == nullptr || blk->base != row.flag_block->base) {
      errors.add(std::string(kPersonaIndexPath), row.line, "persona.flag_block: must agree with the catalogue's block");
    }
  }
  // The personas' stages and awareness, from their records (content.cpp checked their schema).
  for (const Persona& p : pack.personas) {
    KnowledgePersona info;
    info.id = p.id;
    info.called = called_by(p.names());
    const nlohmann::json& rec = p.record;
    if (const auto own = rec.find("private"); own != rec.end() && own->is_object()) {
      if (const auto ties = own->find("ties"); ties != own->end() && ties->is_array()) {
        for (const nlohmann::json& tie : *ties) {
          if (tie.is_string()) info.others.push_back(tie.get<std::string>());
        }
      }
    }
    const auto rs = rec.find("stages");
    std::string at, named, hears = "all", road, where, state;
    std::vector<std::pair<std::string, std::string>> where_in;
    if (rs != rec.end() && rs->is_array()) {
      for (std::size_t i = 0; i < rs->size(); ++i) {
        const nlohmann::json& st = (*rs)[i];
        KnowledgePersona::StageInfo si;
        si.id = json_string(st, "id");
        if (st.contains("at")) at = json_string(st, "at");
        if (st.contains("at") && at != kHere) named = at;
        if (st.contains("hears")) hears = json_string(st, "hears");
        if (st.contains("road")) road = json_string(st, "road");
        if (st.contains("where")) {
          where = json_string(st, "where");
          where_in.clear();
        }
        if (const auto in = st.find("where_in"); in != st.end()) {
          for (const nlohmann::json& w : *in) where_in.emplace_back(json_string(w, "region"), json_string(w, "where"));
        }
        si.at = at;
        si.named = named;
        si.hears = hears;
        si.road = road;
        si.where = where;
        si.where_in = where_in;
        if (st.contains("state")) state = json_string(st, "state");
        si.dead = state == "senseless";
        si.heard = json_string(st, "heard");
        si.shows = i < p.stages.size() && p.stages[i].shows;
        const std::size_t ln = i < p.stages.size() ? p.stages[i].line : 0;
        const std::string sat = "stages[" + std::to_string(i) + "]";
        if (!k.regions_.empty() && st.contains("at") && at != kHere && !b.region_index(at)) {
          errors.add(p.file, ln, sat + ".at: names no region of regions.toml");
        }
        if (const auto in = st.find("where_in"); in != st.end() && !k.regions_.empty()) {
          for (const nlohmann::json& w : *in) {
            if (!b.region_index(json_string(w, "region"))) {
              errors.add(p.file, ln, sat + ".where_in: names no region of regions.toml");
            }
          }
        }
        if (st.contains("awaits")) {
          const std::string x = json_string(st, "awaits");
          if (x.rfind("w:", 0) != 0 || !b.world_index(std::string_view(x).substr(2))) {
            errors.add(p.file, ln, sat + ".awaits: names no world stage");
          }
        }
        si.when = b.new_slot();
        b.stage_slot[{p.id, si.id}] = si.when;
        pending.push_back(Pending{si.when, json_string(st, "when"), Use::PersonaStage, p.file, ln, sat + ".when"});
        info.stages.push_back(std::move(si));
      }
    }
    if (const auto aw = rec.find("awareness"); aw != rec.end() && aw->is_object()) {
      info.home = json_strings(*aw, "home");
      for (const std::string& h : info.home) {
        if (!k.regions_.empty() && !b.region_index(h)) errors.add(p.file, 0, "awareness.home: names no region of regions.toml");
      }
    }
    if (p.presence && !k.regions_.empty()) {
      for (const std::string& r : p.presence->not_in) {
        if (!b.region_index(r)) errors.add(p.file, p.presence->line, "presence.not_in: names no region of regions.toml");
      }
    }
    if (p.presence && p.presence->visits) {
      const Visits& v = *p.presence->visits;
      for (const std::string& r : v.not_in) {
        if (!k.regions_.empty() && !b.region_index(r)) {
          errors.add(p.file, v.line, "presence.visits.not_in: names no region of regions.toml");
        }
      }
      for (std::size_t i = 0; i < v.moments.size(); ++i) {
        const VisitMoment& m = v.moments[i];
        const std::string mat = "presence.visits.moment[" + std::to_string(i) + "].is";
        if (m.on == VisitMoment::On::World && !b.world_index(m.is)) {
          errors.add(p.file, m.line, mat + ": names no world stage");
        }
        if (m.on == VisitMoment::On::Land && !m.is.empty() && !k.regions_.empty() && !b.region_index(m.is)) {
          errors.add(p.file, m.line, mat + ": names no region of regions.toml");
        }
      }
    }
    k.personas_.push_back(std::move(info));
  }
  // The knowledge files (units.hpp): the library and each NPC's own file.
  {
    std::vector<std::string> region_keys;
    for (const Region& r : k.regions_) region_keys.push_back(r.key);
    const auto profile = [&](std::string_view id) {
      const bool persona = std::any_of(k.personas_.begin(), k.personas_.end(), [&](const KnowledgePersona& p) { return p.id == id; });
      return persona || std::any_of(characters.begin(), characters.end(), [&](const KnowledgeSubject& c) { return c.id == id; });
    };
    // A persona the player turned off keeps its file unread, as its persona file is.
    std::vector<std::string> off;
    for (const PersonaRow& r : pack.rows) {
      if (!profile(r.id)) off.push_back(r.id);
    }
    k.files_ = read_knowledge_files(pack, region_keys, off, errors);
    // A character: one stage of the caller's naming, where it stands, hearing everything.
    for (const KnowledgeSubject& c : characters) {
      if (std::any_of(k.personas_.begin(), k.personas_.end(), [&](const KnowledgePersona& p) { return p.id == c.id; })) continue;
      KnowledgePersona info;
      info.id = c.id;
      info.home = c.home;
      KnowledgePersona::StageInfo si;
      si.at = c.at;
      si.hears = "all";
      si.when = b.new_slot();
      k.programs_[si.when] = {KnowledgeOp{KnowledgeOp::Code::Const, 1}};
      info.stages.push_back(std::move(si));
      k.characters_.push_back(std::move(info));
    }
    // A file for an NPC the index does not hold is left unread, as its persona file is (an index laid over the shipped
    // one, or a slip in an id: a note the lint warns of, never a refusal).
    for (const NpcKnowledge& n : k.files_.npcs) {
      if (!profile(n.npc)) {
        k.notes_.push_back(Note{ContentError{n.file, 0, "npc: names no persona or character of the content: the file is left unread"}, true});
      }
    }
    std::erase_if(k.files_.npcs, [&](const NpcKnowledge& n) { return !profile(n.npc); });
    // `about`, an entry's and a world stage's: a profile of the content, one the player turned off included.
    const auto nobody = [&](const std::string& id) {
      return !id.empty() && !profile(id) &&
             std::none_of(pack.rows.begin(), pack.rows.end(), [&](const PersonaRow& r) { return r.id == id; });
    };
    constexpr std::string_view kNobody = ".about: names no persona or character of the content";
    for (const LoreEntry& e : k.files_.entries) {
      if (nobody(e.about)) k.notes_.push_back(Note{ContentError{e.file, e.line, e.at + std::string(kNobody)}, true});
    }
    for (std::size_t i = 0; i < k.stages_.size(); ++i) {
      const WorldStage& w = k.stages_[i];
      if (!nobody(w.about)) continue;
      k.notes_.push_back(Note{ContentError{std::string(kWorldStagesPath), w.source_line,
                                           at_index("world_stage", i) + std::string(kNobody)}, true});
    }
    // Proposal 0010 §2.1: a subject key names a profile, a region, a boss of the catalogue, a world stage or a track.
    {
      const auto subjects = [&](const std::vector<std::string>& list, const std::string& file, std::size_t line, const std::string& at) {
        for (std::size_t i = 0; i < list.size(); ++i) {
          const std::string_view head = subject_head(list[i]);
          if (head.empty()) continue;  // the reader has said so
          const std::string_view id = std::string_view(list[i]).substr(head.size() + 1);
          const std::string key = at + ".subjects[" + std::to_string(i) + "]";
          const bool row = std::any_of(pack.rows.begin(), pack.rows.end(), [&](const PersonaRow& r) { return r.id == id; });
          if (head == "npc" && !row && !profile(id)) {
            k.notes_.push_back(Note{ContentError{file, line, key + ": names no persona or character of the content"}, true});
          } else if (head == "region" && !k.regions_.empty() && !b.region_index(id)) {
            errors.add(file, line, key + ": names no region of regions.toml");
          } else if (head == "boss" && !k.catalogue_.find("boss." + std::string(id))) {
            errors.add(file, line, key + ": names no boss alias of the catalogue");
          } else if (head == "w" && !b.world_index(id)) {
            errors.add(file, line, key + ": names no world stage");
          } else if (head == "q" && std::none_of(k.tracks_.begin(), k.tracks_.end(), [&](const Track& t) { return t.id == id; })) {
            errors.add(file, line, key + ": names no track");
          }
        }
      };
      for (const LoreEntry& e : k.files_.entries) {
        subjects(e.subjects, e.file, e.line, e.at);
        for (const KnPart& part : e.parts) subjects(part.subjects, e.file, part.line, part.at);
      }
      // knowledge/bosses.toml: each bar names a boss of the catalogue.
      for (std::size_t i = 0; i < k.files_.bars.size(); ++i) {
        if (!k.catalogue_.find("boss." + k.files_.bars[i].second)) {
          errors.add(std::string(kBossBarsFile), 0,
                     "bar[" + std::to_string(i) + "].boss: names no boss alias of the catalogue");
        }
      }
      // knowledge/floors.toml: each floor's flags are aliases of the catalogue, and none a grace flag.
      for (std::size_t i = 0; i < k.files_.floors.size(); ++i) {
        const auto& floor = k.files_.floors[i];
        for (const std::string& alias : floor.flags) {
          if (!k.catalogue_.find(alias) || alias.rfind("grace.", 0) == 0) {
            errors.add(std::string(kFloorsFile), floor.line, "floor[" + std::to_string(i) + "].flags: names no alias of the catalogue");
          }
        }
        if (floor.runes > 0 && !k.catalogue_.find("runes.ge" + std::to_string(floor.runes))) {
          errors.add(std::string(kFloorsFile), floor.line, "floor[" + std::to_string(i) + "].runes: needs its runes.ge alias in the catalogue");
        }
      }
      // knowledge/foes.toml (O216): a boss of the catalogue, a region of regions.toml, and a persona's stage that has
      // its Journey title and line.
      for (std::size_t i = 0; i < k.files_.foes.size(); ++i) {
        const KnowledgeFiles::Foe& foe = k.files_.foes[i];
        const std::string at = "foe[" + std::to_string(i) + "]";
        const std::string file(kFoesFile);
        if (!foe.boss.empty() && !k.catalogue_.find("boss." + foe.boss)) {
          errors.add(file, foe.line, at + ".boss: names no boss alias of the catalogue");
        }
        if (!foe.region.empty() && !k.regions_.empty() && !b.region_index(foe.region)) {
          errors.add(file, foe.line, at + ".region: names no region of regions.toml");
        }
        if (foe.persona.empty()) continue;
        const auto p = std::find_if(pack.personas.begin(), pack.personas.end(), [&](const Persona& x) { return x.id == foe.persona; });
        if (p == pack.personas.end()) {
          k.notes_.push_back(Note{ContentError{file, foe.line, at + ".persona: names no persona of the content"}, true});
          continue;
        }
        const auto s = std::find_if(p->stages.begin(), p->stages.end(), [&](const PersonaStage& x) { return x.id == foe.stage; });
        if (s == p->stages.end()) {
          errors.add(file, foe.line, at + ".stage: names no stage of " + foe.persona);
        } else if (s->journey.empty() || s->journey_title.empty()) {
          errors.add(file, foe.line, at + ".stage: has no Journey title and line to stand as faced");
        }
      }
      // Its gates (O207): each names a region of regions.toml, and its when is compiled as a world stage's is.
      for (std::size_t i = 0; i < k.files_.gates.size(); ++i) {
        const KnowledgeFiles::Gate& gate = k.files_.gates[i];
        const std::string at = "gate[" + std::to_string(i) + "]";
        const auto r = std::find_if(k.regions_.begin(), k.regions_.end(), [&](const Region& x) { return x.key == gate.region; });
        if (r == k.regions_.end()) {
          errors.add(std::string(kFloorsFile), gate.line, at + ".region: names no region of regions.toml");
          continue;
        }
        r->gated = true;
        if (gate.when.empty()) continue;
        r->gate = b.new_slot();
        pending.push_back(Pending{*r->gate, gate.when, Use::Gate, std::string(kFloorsFile), gate.line, at + ".when"});
      }
    }
    // The races and factions an audience or a [belongs] names are words of identity/types.toml's [tags], as a
    // persona's tags are (O193): one reading of them for both (TagWords).
    {
      const auto types = std::find_if(pack.others.begin(), pack.others.end(), [](const ContentFile& f) { return f.path == kTypesPath; });
      std::optional<TagWords> words;
      if (types != pack.others.end()) {
        if (auto read = TagWords::parse(*types)) words = std::move(*read);  // its own errors are Identity's to report
      }
      const auto word = [&](std::string_view key, const std::string& w, const std::string& file, std::size_t line, const std::string& at) {
        if (types == pack.others.end()) {
          errors.add(file, line, at + ": " + std::string(kTypesPath) + " is missing, so no " + std::string(key) + " can be named");
        } else if (words && !words->has(key, w)) {
          errors.add(file, line, at + ": is no " + std::string(key) + " of " + std::string(kTypesPath) + "'s [tags]");
        }
      };
      const auto selectors = [&](const std::vector<Audience>& list, const std::string& file, std::size_t line, const std::string& at) {
        for (std::size_t i = 0; i < list.size(); ++i) {
          const std::string key = at + '.' + std::string("audience[") + std::to_string(i) + "]";
          if (list[i].who == Audience::Who::Race) word("race", list[i].word, file, line, key);
          if (list[i].who == Audience::Who::Faction) word("faction", list[i].word, file, line, key);
        }
      };
      for (const LoreEntry& e : k.files_.entries) {
        selectors(e.known_to, e.file, e.line, e.at);
        for (const KnPart& part : e.parts) selectors(part.known_to, e.file, part.line, part.at);
      }
      for (const NpcKnowledge& n : k.files_.npcs) {
        for (const Belonging& m : n.belongs.also) {
          if (!m.race.empty()) word("race", m.race, n.belongs.file, m.when.line, m.at + ".race");
          if (!m.faction.empty()) word("faction", m.faction, n.belongs.file, m.when.line, m.at + ".faction");
        }
      }
    }
    // Proposal 0009 §2.3, the deriver: a character whose file has [belongs] is given every unit of the library whose
    // audience it meets, by the best path, as segments made here. They are compiled, resolved, linted and shown in
    // the golden as a file's own are; nothing is opened by it, since each unit keeps its own criteria.
    for (NpcKnowledge& n : k.files_.npcs) {
      if (!n.belongs.given) continue;
      const Belongs& be = n.belongs;
      std::vector<std::string> home;
      for (const KnowledgePersona& p : k.personas_) {
        if (p.id == n.npc) home = p.home;
      }
      for (const KnowledgePersona& p : k.characters_) {
        if (p.id == n.npc) home = p.home;
      }
      struct Member {
        Audience::Who who;
        std::string word, as;
        const Belonging* opens;  // its criteria, or none: always
        const Belonging* tie = nullptr;  // the involvement itself
      };
      std::vector<Member> members;
      for (const Persona& p : pack.personas) {
        if (p.id != n.npc) continue;
        if (const auto it = p.tags.find("race"); it != p.tags.end()) members.push_back({Audience::Who::Race, it->second, {}, nullptr});
        if (const auto it = p.tags.find("faction"); it != p.tags.end()) members.push_back({Audience::Who::Faction, it->second, {}, nullptr});
      }
      for (const std::string& w : be.kinds) members.push_back({Audience::Who::Kind, w, {}, nullptr});
      const auto gate = [](const Belonging& m) { return m.when.given ? &m : nullptr; };
      for (const Belonging& m : be.also) {
        if (!m.race.empty()) members.push_back({Audience::Who::Race, m.race, {}, gate(m)});
        if (!m.faction.empty()) members.push_back({Audience::Who::Faction, m.faction, {}, gate(m)});
        if (!m.kind.empty()) members.push_back({Audience::Who::Kind, m.kind, {}, gate(m)});
      }
      for (const Belonging& m : be.ties) members.push_back({Audience::Who::Tie, m.to, m.as, gate(m), &m});
      const auto has = [](const std::vector<std::string>& list, std::string_view w) { return std::find(list.begin(), list.end(), w) != list.end(); };
      const std::vector<std::string>& ground = be.ground_given ? be.ground : home;  // the regions it knows as its own
      for (const std::string& w : be.heard) {
        if (!be.ground_given && has(home, w)) {
          errors.add(be.file, be.line, "belongs.heard: `" + w + "` is its persona's home, which is its ground: give `ground` too");
        }
      }
      const bool wanders_far = has(be.kinds, "far");
      const auto beside = [&](std::string_view region) {
        for (const auto& [key, to] : k.files_.neighbours) {
          if (key == region && std::any_of(to.begin(), to.end(), [&](const std::string& r) { return has(ground, r); })) return true;
          if (has(ground, key) && has(to, region)) return true;
        }
        return false;
      };
      // The paths, the nearest first (§2.3): a tie, a faction, a people, its ground, been, a kind, heard (O203), a
      // neighbour, all, far.
      enum Rank : int { kTie, kFaction, kRace, kGround, kBeen, kKind, kHeard, kNear, kAll, kFar };
      // What a country known only as told gives is what `been` would give, as rumour at best.
      const auto told = [](Certainty c) { return std::max(c, Certainty::Rumour); };
      struct Got {
        Certainty certainty;
        int rank;
        const Belonging* opens;  // the membership whose criteria open it, or none: always
        std::string by;
      };
      struct Group {
        Certainty certainty;
        const Belonging* opens;
        std::vector<std::string> refs;
      };
      std::vector<Group> groups;
      std::vector<bool> kept(be.without.size(), false);  // which of its `without` keep a line from it
      const auto withheld = [&](const LoreEntry& e, const KnPart& part) {
        bool out = false;
        for (std::size_t i = 0; i < be.without.size(); ++i) {
          const auto ref = parse_lore_ref(be.without[i]);
          if (!ref || ref->entry != e.id || (!ref->part.empty() && ref->part != part.id)) continue;
          out = kept[i] = true;
        }
        return out;
      };
      for (std::size_t ei = 0; ei < k.files_.entries.size(); ++ei) {
        const LoreEntry& e = k.files_.entries[ei];
        if (e.about == n.npc) continue;  // its bio is its own account
        for (std::size_t pi = 0; pi < e.parts.size(); ++pi) {
          const KnPart& part = e.parts[pi];
          // The best path for each way in: the always-open one, and one for each membership with criteria of its own
          // (the surer first, then the nearer).
          std::vector<Got> got;
          const auto offer = [&](Certainty c, int rank, const Belonging* opens, std::string by) {
            const auto key = [](const Got& g) { return std::tuple(static_cast<int>(g.certainty), g.rank); };
            Got g{c, rank, opens, std::move(by)};
            const auto same = std::find_if(got.begin(), got.end(), [&](const Got& x) { return x.opens == opens; });
            if (same == got.end()) got.push_back(std::move(g));
            else if (key(g) < key(*same)) *same = std::move(g);
          };
          const bool place = e.category == "places";
          const std::vector<Audience>& audience = part.known_to.empty() ? e.known_to : part.known_to;
          // The place rule is a place's audience where it names none: its own ground and those who have been there as
          // fact; those who know the country only as told, and its neighbours, as rumour. An audience of its own, the
          // entry's or the part's, stands in its place.
          if (place && audience.empty()) {
            if (has(ground, e.subcategory)) offer(Certainty::Fact, kGround, nullptr, "ground");
            else if (has(be.been, e.subcategory)) offer(Certainty::Fact, kBeen, nullptr, "been");
            else if (has(be.heard, e.subcategory)) offer(Certainty::Rumour, kHeard, nullptr, "heard");
            else if (beside(e.subcategory)) offer(Certainty::Rumour, kNear, nullptr, "near");
          }
          // An involvement in a thing gives the thing itself, as fact, behind the involvement's own criteria; a part
          // with an audience of its own says which involvement in the whole it takes, and one in that part itself
          // takes it whatever its audience.
          const auto in_it = [&](const Member& m) {
            return m.who == Audience::Who::Tie && m.word == e.id && (m.tie->part.empty() || m.tie->part == part.id);
          };
          for (const Member& m : members) {
            if (in_it(m) && (part.known_to.empty() || !m.tie->part.empty())) offer(Certainty::Fact, kTie, m.opens, "tie");
          }
          for (const Audience& a : audience) {
            switch (a.who) {
              case Audience::Who::All:
                if (!be.apart) offer(a.certainty, kAll, nullptr, to_string(a));
                break;
              case Audience::Who::Home:
                if (has(ground, a.word)) offer(a.certainty, kGround, nullptr, to_string(a));
                else if (has(be.been, a.word)) offer(a.certainty, kBeen, nullptr, to_string(a));
                else if (has(be.heard, a.word)) offer(told(a.certainty), kHeard, nullptr, "heard, " + to_string(a));
                break;
              default:
                for (const Member& m : members) {
                  if (m.who != a.who || m.word != a.word || (!a.as.empty() && m.as != a.as)) continue;
                  if (m.tie != nullptr && !m.tie->part.empty()) continue;  // an involvement in one part is none in the whole
                  const int rank = a.who == Audience::Who::Tie ? kTie : a.who == Audience::Who::Faction ? kFaction :
                                   a.who == Audience::Who::Race ? kRace : kKind;
                  offer(a.certainty, rank, m.opens, to_string(a));
                }
            }
          }
          // An involvement from inside (a hidden loyalty, tracks rule 6; or a thing that tells of the character's own
          // kind): the thing reaches the character by that involvement alone, so the account others give of it, even
          // the road's rumour, is never theirs. What it gives when it opens is the text's `inside` where it has one
          // (proposal 0009 §2.3; open_units), else the text as it stands.
          const bool held_back = std::any_of(members.begin(), members.end(), [&](const Member& m) { return in_it(m) && m.tie->inside; });
          if (held_back) {
            std::erase_if(got, [&](const Got& g) {
              return std::none_of(members.begin(), members.end(), [&](const Member& m) { return in_it(m) && m.tie->inside && m.opens == g.opens; });
            });
          }
          const auto always = [&] { return std::find_if(got.begin(), got.end(), [](const Got& x) { return x.opens == nullptr; }); };
          const bool level0 = std::max(e.spoiler, part.spoiler) == 0;
          // What only a faction or a bond holds stays among them: it is no talk of the road.
          const bool among_them = !audience.empty() && std::all_of(audience.begin(), audience.end(), [](const Audience& a) {
            return a.who == Audience::Who::Faction || a.who == Audience::Who::Tie;
          });
          if (!held_back && always() == got.end() && wanders_far && level0 && !among_them && (place || !audience.empty())) {
            offer(Certainty::Rumour, kFar, nullptr, "far");
          }
          if (!got.empty() && withheld(e, part)) continue;
          // The always-open path gives the unit; a membership's path gives it once more only where it is surer, so a
          // rumour of the road becomes a fact when the bond that tells it opens (the surer open copy is the one shown).
          const auto open = always();
          const bool floored = open != got.end();
          const Certainty floor = floored ? open->certainty : Certainty::Fact;
          for (const Got& g : got) {
            if (g.opens != nullptr && floored && g.certainty >= floor) continue;
            auto group = std::find_if(groups.begin(), groups.end(), [&](const Group& x) { return x.certainty == g.certainty && x.opens == g.opens; });
            if (group == groups.end()) group = groups.insert(groups.end(), Group{g.certainty, g.opens, {}});
            group->refs.push_back(e.id + "#" + part.id);
            n.paths.push_back(DerivedPath{ei, pi, g.certainty, g.by, g.opens != nullptr ? g.opens->at : std::string()});
          }
        }
      }
      for (std::size_t i = 0; i < kept.size(); ++i) {
        if (kept[i]) continue;
        k.notes_.push_back(Note{ContentError{be.file, be.line, "belongs.without[" + std::to_string(i) + "]: names a line the character is not given"}, true});
      }
      for (std::size_t gi = 0; gi < groups.size(); ++gi) {
        Group& g = groups[gi];
        Segment seg;
        seg.id = "derived." + std::to_string(gi);
        seg.derived = true;
        seg.inside = g.opens != nullptr && g.opens->inside;
        seg.certainty = g.certainty;
        seg.line = be.line;
        seg.at = g.opens != nullptr ? g.opens->at : std::string("belongs");
        if (g.opens != nullptr) {
          seg.when = g.opens->when;
          seg.spoiler = g.opens->spoiler;  // the level of what opens it (WHY§1091)
        } else {
          seg.when.source = {"true"};
          seg.when.line = be.line;
        }
        seg.link = std::move(g.refs);
        n.segments.push_back(std::move(seg));
      }
    }
  }
  for (const Pending& pd : pending) b.compile(pd.slot, pd.when, pd.use, pd.file, pd.line, pd.key);
  std::vector<std::tuple<std::size_t, std::string, std::size_t, std::string>> where;
  for (const Pending& pd : pending) where.emplace_back(pd.slot, pd.file, pd.line, pd.key);
  // The knowledge files' criteria (0006 §4.4): each of a level's list compiled on its own, by its file's kind.
  std::vector<Criteria*> compiled;
  const auto criteria = [&](Criteria& c, Use use, const std::string& file, const std::string& at) {
    for (std::size_t i = 0; i < c.source.size(); ++i) {
      const std::size_t slot = b.new_slot();
      const std::string key = at + ".when[" + std::to_string(i) + "]";
      b.compile(slot, c.source[i], use, file, c.line, key);
      c.programs.push_back(slot);
      where.emplace_back(slot, file, c.line, key);
    }
    compiled.push_back(&c);
  };
  const auto parts = [&](std::vector<KnPart>& ps, Use use, const std::string& file) {
    for (KnPart& part : ps) {
      criteria(part.when, use, file, part.at);
      for (KnVersion& v : part.versions) criteria(v.when, use, file, v.at);
    }
  };
  for (LoreEntry& e : k.files_.entries) {
    b.place = e.category == "places" ? std::string_view(e.subcategory) : std::string_view();
    criteria(e.when, Use::Library, e.file, e.at);
    parts(e.parts, Use::Library, e.file);
  }
  b.place = {};
  // The encyclopedia's own notes, for the reader alone: what the library's texts may ask.
  for (KnowledgeFiles::BookRecord& r : k.files_.records) {
    for (KnowledgeFiles::BookProfile& p : r.profiles) criteria(p.when, Use::Library, r.file, p.at);
    for (KnowledgeFiles::BookNote& note : r.notes) criteria(note.when, Use::Library, r.file, note.at);
  }
  for (NpcKnowledge& n : k.files_.npcs) {
    const auto own = std::find_if(k.personas_.begin(), k.personas_.end(), [&](const KnowledgePersona& p) { return p.id == n.npc; });
    b.subject = own != k.personas_.end() ? &*own : nullptr;
    for (Segment& seg : n.segments) {
      const Use use = seg.block == UnitBlock::Self ? Use::SelfSegment : seg.block == UnitBlock::News ? Use::NewsSegment : Use::Segment;
      // A derived segment's criteria are its membership's, in the file that gives the [belongs].
      const std::string& file = n.file_of(seg);
      b.ephemeral = seg.ephemeral;
      criteria(seg.when, use, file, seg.at);
      parts(seg.parts, use, file);
    }
  }
  b.ephemeral = false;
  b.subject = nullptr;
  // Each NPC's links, resolved to the library's units (0006 §4.3): an entry gives every part, a part itself alone.
  for (NpcKnowledge& n : k.files_.npcs) {
    const auto resolve = [&](std::string_view ref) {
      std::vector<std::pair<std::size_t, std::size_t>> units;
      const auto r = parse_lore_ref(ref);
      if (!r) return units;
      for (std::size_t ei = 0; ei < k.files_.entries.size(); ++ei) {
        const LoreEntry& e = k.files_.entries[ei];
        if (e.id != r->entry) continue;
        for (std::size_t pi = 0; pi < e.parts.size(); ++pi) {
          if (r->part.empty() || e.parts[pi].id == r->part) units.emplace_back(ei, pi);
        }
      }
      return units;
    };
    const auto link = [&](const std::vector<std::string>& refs, std::size_t segment, std::size_t part, const std::string& at,
                          std::size_t line) {
      for (std::size_t i = 0; i < refs.size(); ++i) {
        const std::string key = at + ".link[" + std::to_string(i) + "]";
        for (const auto& [ei, pi] : resolve(refs[i])) {
          const bool twice = std::any_of(n.linked.begin(), n.linked.end(), [&, e = ei, p = pi](const LinkedUnit& u) {
            return u.entry == e && u.lore_part == p;
          });
          if (twice && !n.segments[segment].derived) {  // the deriver may give a unit twice: a surer copy behind a bond
            errors.add(n.file, line, key + ": links a unit of the library this file already links");
            break;
          }
          if (k.files_.entries[ei].about == n.npc) {
            errors.add(n.file, line, key + ": an NPC never links the entry that tells of it (its bio is its own account)");
            break;
          }
          n.linked.push_back(LinkedUnit{segment, part, ei, pi});
        }
      }
    };
    for (std::size_t si = 0; si < n.segments.size(); ++si) {
      Segment& seg = n.segments[si];
      link(seg.link, si, kNoPart, seg.at, seg.line);
      for (std::size_t pi = 0; pi < seg.parts.size(); ++pi) link(seg.parts[pi].link, si, pi, seg.parts[pi].at, seg.parts[pi].line);
      for (const std::string& ref : seg.over) {
        for (const auto& unit : resolve(ref)) seg.hides.push_back(unit);
      }
    }
    if (n.belongs.given && n.linked.size() > kDerivedUnitsMax) {
      errors.add(n.file, 0, "is given more than " + std::to_string(kDerivedUnitsMax) + " units of the library by its [belongs]");
    }
    if (!n.belongs.given && n.linked.size() > kLinkedUnitsMax) {
      errors.add(n.file, 0, "links more than " + std::to_string(kLinkedUnitsMax) + " units of the library");
    }
  }
  if (errors.count() == 0) b.check_cycles(where);
  // What each criterion reads: the highest spoiler of the flags that stand positively in it (never under `!`) and of
  // the world stages it names, through stage() (MEM §5.1).
  if (errors.count() == 0) {
    using Read = std::pair<std::uint8_t, std::uint8_t>;  // positively, and under `!`
    std::function<Read(std::size_t, int)> read = [&](std::size_t slot, int depth) -> Read {
      std::vector<Read> st;
      for (const KnowledgeOp& op : k.programs_[slot]) {
        switch (op.code) {
          case KnowledgeOp::Code::Flag:
          case KnowledgeOp::Code::Passed:
            st.emplace_back(k.catalogue_.flags[op.a].spoiler, 0);
            break;
          case KnowledgeOp::Code::Runes: {
            const auto i = op.a > 0 ? k.catalogue_.find("runes.ge" + std::to_string(op.a)) : std::nullopt;
            st.emplace_back(i ? k.catalogue_.flags[*i].spoiler : std::uint8_t{0}, 0);
            break;
          }
          case KnowledgeOp::Code::World:
          case KnowledgeOp::Code::Knows:
            st.emplace_back(k.stages_[op.a].spoiler, 0);
            break;
          case KnowledgeOp::Code::Stage:
            st.push_back(depth < 8 ? read(op.a, depth + 1) : Read{3, 3});
            break;
          case KnowledgeOp::Code::Not:
            if (!st.empty()) std::swap(st.back().first, st.back().second);
            break;
          case KnowledgeOp::Code::And:
          case KnowledgeOp::Code::Or: {
            if (st.size() < 2) return Read{3, 3};
            const Read b = st.back();
            st.pop_back();
            st.back() = Read{std::max(st.back().first, b.first), std::max(st.back().second, b.second)};
            break;
          }
          default:
            st.emplace_back(0, 0);
            break;
        }
      }
      return st.size() == 1 ? st.back() : Read{3, 3};
    };
    const auto reads = [&](std::size_t slot, int depth) { return read(slot, depth).first; };
    for (Criteria* c : compiled) {
      for (const std::size_t slot : c->programs) c->reads.push_back(reads(slot, 0));
    }
  }
  // The news segments (0006 §4.1), as known(P)'s inputs: by = "tie" what an [[awareness.tie]] gives, by = "own" what
  // a stage's `knows` gives. The persona file's own fields are still read until step 2 ends, and one item given both
  // ways is refused.
  for (const NpcKnowledge& n : k.files_.npcs) {
    KnowledgePersona* who = nullptr;
    for (KnowledgePersona& p : k.personas_) {
      if (p.id == n.npc) who = &p;
    }
    for (KnowledgePersona& c : k.characters_) {
      if (c.id == n.npc) who = &c;
    }
    if (who == nullptr) continue;  // refused above
    std::set<std::string> items;
    for (const Segment& seg : n.segments) {
      if (!seg.news) continue;
      const NewsRef& news = *seg.news;
      const std::string& item = news.item;
      if (item.size() < 3) continue;  // the reader refused it
      if (!items.insert(item).second) errors.add(n.file, seg.line, seg.at + ".news: another news segment of this file names the same item");
      const std::string name = item.substr(2);
      std::uint8_t item_spoiler = 0;
      if (item[0] == 'w') {
        const auto x = b.world_index(name);
        if (!x) {
          errors.add(n.file, seg.line, seg.at + ".news: names no world stage");
          continue;
        }
        item_spoiler = k.stages_[*x].spoiler;
        if (seg.spoiler < item_spoiler) errors.add(n.file, seg.line, seg.at + ".spoiler: at least its item's");
      } else {
        const bool track = std::any_of(k.tracks_.begin(), k.tracks_.end(), [&](const Track& t) { return t.id == name; });
        const bool persona = std::any_of(k.personas_.begin(), k.personas_.end(), [&](const KnowledgePersona& p) { return p.id == name; });
        // A persona the player turned off: its track is silent, and the tie with it.
        const bool off = !persona && std::any_of(pack.rows.begin(), pack.rows.end(), [&](const PersonaRow& r) { return r.id == name; });
        if (off) {
          k.notes_.push_back(Note{ContentError{n.file, seg.line, seg.at + ".news: its persona is turned off: the tie is inert"}, false});
          continue;
        }
        if (name == n.npc) {
          errors.add(n.file, seg.line, seg.at + ".news: never the NPC's own track (W8)");
        } else if (!track && !persona) {
          errors.add(n.file, seg.line, seg.at + ".news: names no track");
        } else if (!news.from.empty() && !b.stage_slot.contains({name, news.from})) {
          errors.add(n.file, seg.line, seg.at + ".from: names no step of its track");
        }
      }
      const std::string line = seg.parts.empty() ? std::string() : seg.parts.front().versions.front().text;
      if (news.own) {
        who->owns.push_back(KnowledgePersona::OwnInfo{item, seg.id, seg.when.programs, seg.when.reads, seg.spoiler, line});
      } else {
        KnowledgePersona::TieInfo ti;
        ti.tie.item = item;
        ti.tie.certainty = seg.certainty;
        ti.tie.from = news.from;
        ti.tie.line = line;
        ti.tie.spoiler = seg.spoiler;
        ti.tie.played = news.played;
        ti.tie.evidence = news.evidence;
        ti.segment = seg.id;
        ti.any = seg.when.programs;
        ti.reads = seg.when.reads;
        who->ties.push_back(std::move(ti));
      }
    }
  }
  errors.finish();
  if (!problems.empty()) return proto::Unexpected{std::move(problems)};
  k.list_book();
  k.index_texts();
  k.index_names();
  k.index_words(pack);
  return k;
}

FlagState Knowledge::unread() const {
  FlagState fs;
  const std::size_t n = catalogue_.flags.size();
  fs.bits.assign(n, 0);
  fs.valid.assign(n, 0);
  fs.verified.assign(n, 0);
  fs.reached.assign(regions_.size(), 0);
  fs.passed.assign(n, 0);
  return fs;
}

std::string passed_key(const CatalogueFlag& f) {
  if (!f.made()) return "f" + std::to_string(f.id);
  std::string key = "step_" + f.alias;
  std::replace(key.begin(), key.end(), '.', '_');
  return key;
}

void Knowledge::prove_steps(FlagState& fs) const {
  for (bool more = true; more;) {  // each round marks at least one more, so it ends
    more = false;
    for (std::size_t i = 0; i < catalogue_.flags.size(); ++i) {
      const std::vector<std::size_t>& by = catalogue_.flags[i].proved_by;
      if (fs.passed[i] == 0 && std::any_of(by.begin(), by.end(), [&](std::size_t j) { return fs.passed[j] != 0; })) {
        fs.passed[i] = 1;
        more = true;
      }
    }
  }
}

void Knowledge::make_steps(FlagState& fs) const {
  const std::vector<CatalogueFlag>& flags = catalogue_.flags;
  const auto all = [&](const std::vector<std::size_t>& of, Tri want) {
    return std::all_of(of.begin(), of.end(), [&](std::size_t j) { return fs.flag(j) == want; });
  };
  const auto any = [&](const std::vector<std::size_t>& of, Tri want) {
    return std::any_of(of.begin(), of.end(), [&](std::size_t j) { return fs.flag(j) == want; });
  };
  const auto tell = [&](std::size_t i, Tri v) {
    fs.bits[i] = v == Tri::T ? 1 : 0;
    fs.valid[i] = v != Tri::U ? 1 : 0;
    if (v == Tri::T) fs.passed[i] = 1;
  };
  std::vector<std::size_t> late;  // all of when_set set, and one of when_clear too: which came first is the question
  for (std::size_t i = 0; i < flags.size(); ++i) {
    if (!flags[i].made() || fs.verified[i] == 0) continue;
    if (any(flags[i].when_set, Tri::F)) {
      tell(i, Tri::F);
    } else if (all(flags[i].when_set, Tri::T) && all(flags[i].when_clear, Tri::F)) {
      tell(i, Tri::T);
    } else {
      tell(i, Tri::U);
      if (all(flags[i].when_set, Tri::T) && any(flags[i].when_clear, Tri::T)) late.push_back(i);
    }
  }
  for (const std::size_t i : late) {
    const bool ruled_out = std::any_of(flags.begin(), flags.end(), [&](const CatalogueFlag& other) {
      const auto j = static_cast<std::size_t>(&other - flags.data());
      return j != i && fs.passed[j] != 0 && std::any_of(flags[i].when_set.begin(), flags[i].when_set.end(), [&](std::size_t s) {
        return std::find(other.when_clear.begin(), other.when_clear.end(), s) != other.when_clear.end();
      });
    });
    if (fs.passed[i] != 0 || ruled_out) tell(i, Tri::F);  // seen and since overlaid, or never come: not now, either way
  }
}

std::vector<std::string> Knowledge::steps_set(const FlagState& fs) const {
  std::vector<std::string> out;
  for (std::size_t i = 0; i < catalogue_.flags.size(); ++i) {
    const CatalogueFlag& f = catalogue_.flags[i];
    if (!f.outcome && (f.id != 0 || f.made()) && fs.flag(i) == Tri::T) out.push_back(passed_key(f));
  }
  return out;
}

std::optional<bool> Knowledge::number_set(std::uint32_t number, const FlagState& fs) const {
  for (std::size_t i = 0; number != 0 && i < catalogue_.flags.size(); ++i) {
    if (catalogue_.flags[i].id != number) continue;
    const Tri is = fs.flag(i);
    if (is != Tri::U) return is == Tri::T;
  }
  return std::nullopt;
}

std::vector<std::uint32_t> Knowledge::steps_beside(std::uint32_t number, const FlagState& fs) const {
  const auto it = std::find_if(catalogue_.flags.begin(), catalogue_.flags.end(),
                               [&](const CatalogueFlag& f) { return !f.outcome && f.id == number; });
  std::vector<std::uint32_t> out;
  for (std::size_t i = 0; it != catalogue_.flags.end() && i < catalogue_.flags.size(); ++i) {
    const CatalogueFlag& f = catalogue_.flags[i];
    if (f.outcome || f.id == 0 || f.id == number || whose(f.alias) != whose(it->alias) || fs.flag(i) != Tri::T) continue;
    if (std::find(out.begin(), out.end(), f.id) == out.end() && out.size() < StepSeen::kMost) out.push_back(f.id);
  }
  return out;
}

proto::Expected<FlagState, std::string> Knowledge::fixture(std::string_view text) const {
  if (const auto unsafe = proto::unsafe_for_toml(text, proto::TomlText::Player)) {
    return proto::Unexpected{"line " + std::to_string(unsafe->line) + ": refused before it is parsed"};
  }
  toml::parse_result parsed = toml::parse(text);
  if (!parsed) return proto::Unexpected{std::string("the fixture state is not valid TOML")};
  const toml::table& t = parsed.table();
  for (auto&& [key, v] : t) {
    const std::string_view kk = key.str();
    if (kk != "schema" && kk != "state" && kk != "journey" && kk != "region" && kk != "reached" && kk != "flags" &&
        kk != "blocks" && kk != "tracks" && kk != "unproved" && kk != "passed") {
      return proto::Unexpected{"an unknown key " + std::string(kk)};
    }
  }
  if (t["schema"].value_or(std::int64_t{0}) != 1) return proto::Unexpected{std::string("schema must be 1")};
  FlagState fs = unread();
  fs.have_frame = true;
  std::fill(fs.valid.begin(), fs.valid.end(), std::uint8_t{1});
  std::fill(fs.verified.begin(), fs.verified.end(), std::uint8_t{1});
  std::vector<std::uint8_t> named(catalogue_.flags.size(), 0);  // the aliases the state itself says something of
  fs.journey = static_cast<std::uint8_t>(std::clamp<std::int64_t>(t["journey"].value_or(std::int64_t{1}), 1, 8));
  // Where the Tarnished stands (O198): a region key of regions.toml. A state without one reads region() as Unknown.
  if (t.contains("region")) {
    const auto key = t["region"].value<std::string>();
    const bool known = key && std::any_of(regions_.begin(), regions_.end(), [&](const Region& r) { return r.key == *key; });
    if (!known) return proto::Unexpected{std::string("region: names no region of regions.toml")};
    fs.region = *key;
  }
  // The regions stood in this journey (O207): `reached`, and the one stood in now. A state without either reads
  // reached() as Unknown.
  const auto reach = [&](std::string_view key) {
    for (std::size_t r = 0; r < regions_.size(); ++r) {
      if (regions_[r].key == key) {
        fs.reached[r] = 1;
        return true;
      }
    }
    return false;
  };
  if (t.contains("reached")) {
    const toml::array* rs = t["reached"].as_array();
    if (rs == nullptr) return proto::Unexpected{std::string("reached: is not a list of region keys")};
    for (const toml::node& r : *rs) {
      const auto key = r.value<std::string>();
      if (!key || !reach(*key)) return proto::Unexpected{std::string("reached: names no region of regions.toml")};
    }
  }
  if (fs.region) reach(*fs.region);
  if (const toml::table* flags = t["flags"].as_table()) {
    for (auto&& [alias, v] : *flags) {
      const auto i = catalogue_.find(alias.str());
      if (!i) return proto::Unexpected{"flags: an alias the catalogue lacks: " + std::string(alias.str())};
      if (!v.is_boolean()) return proto::Unexpected{"flags: a value that is not true or false"};
      fs.bits[*i] = v.value_or(false) ? 1 : 0;
      named[*i] = 1;
    }
  }
  // Aliases no frame reads, as in the game where a flag has no number or no proof yet: Unknown, whatever its bit.
  if (t.contains("unproved")) {
    const toml::array* as = t["unproved"].as_array();
    if (as == nullptr) return proto::Unexpected{std::string("unproved: is not a list of aliases")};
    for (const toml::node& a : *as) {
      const auto i = catalogue_.find(a.value_or(std::string_view()));
      if (!i) return proto::Unexpected{std::string("unproved: an alias the catalogue lacks")};
      fs.valid[*i] = fs.verified[*i] = 0;
    }
  }
  if (const toml::table* blocks = t["blocks"].as_table()) {
    for (auto&& [name, v] : *blocks) {
      const toml::table* bt = v.as_table();
      if (bt == nullptr) return proto::Unexpected{std::string("blocks: an entry that is not a table")};
      if (catalogue_.block(name.str()) == nullptr) continue;  // a persona of a later version
      for (const char* which : {"set", "clear"}) {
        if (const toml::array* offs = (*bt)[which].as_array()) {
          for (const toml::node& o : *offs) {
            const std::int64_t off = o.value_or(std::int64_t{-1});
            for (std::size_t i = 0; i < catalogue_.flags.size(); ++i) {
              if (catalogue_.flags[i].block == name.str() && catalogue_.flags[i].offset == off) {
                fs.bits[i] = std::string_view(which) == "set" ? 1 : 0;
                named[i] = 1;
              }
            }
          }
        }
      }
    }
  }
  if (const toml::table* tracks = t["tracks"].as_table()) {
    for (auto&& [name, v] : *tracks) {
      const auto tr = std::find_if(tracks_.begin(), tracks_.end(), [&](const Track& x) { return x.id == name.str(); });
      if (tr == tracks_.end()) return proto::Unexpected{"tracks: a track world/tracks.toml lacks: " + std::string(name.str())};
      const std::size_t ti = static_cast<std::size_t>(tr - tracks_.begin());
      if (const toml::array* steps = v.as_array()) {
        for (const toml::node& s : *steps) {
          const std::string sid = s.value_or(std::string());
          const auto st = std::find_if(tr->steps.begin(), tr->steps.end(), [&](const TrackStep& x) { return x.id == sid; });
          if (st == tr->steps.end()) return proto::Unexpected{"tracks: a step its track lacks: " + sid};
          // The step's flags are set: every alias its `when` names.
          for (const KnowledgeOp& op : programs_[step_when_[ti][static_cast<std::size_t>(st - tr->steps.begin())]]) {
            if (op.code == KnowledgeOp::Code::Flag || op.code == KnowledgeOp::Code::Passed) fs.bits[op.a] = named[op.a] = 1;
          }
        }
      }
    }
  }
  // The steps seen earlier in the journey, and those set now.
  if (t.contains("passed")) {
    const toml::array* as = t["passed"].as_array();
    if (as == nullptr) return proto::Unexpected{std::string("passed: is not a list of aliases")};
    for (const toml::node& a : *as) {
      const auto i = catalogue_.find(a.value_or(std::string_view()));
      if (!i || catalogue_.flags[*i].outcome) {
        return proto::Unexpected{std::string("passed: names no flag of the kind state")};
      }
      fs.passed[*i] = fs.verified[*i];
      named[*i] = 1;
    }
  }
  // No frame reads a flag without a number: Unknown, as in the game, where the state says nothing of it (WHY§1697). A
  // step made of others has none, and is read by theirs.
  for (std::size_t i = 0; i < catalogue_.flags.size(); ++i) {
    const CatalogueFlag& f = catalogue_.flags[i];
    if (f.id == 0 && !f.made() && named[i] == 0) fs.valid[i] = fs.verified[i] = 0;
  }
  // A step made of others follows them, unless the state says it outright.
  std::vector<std::size_t> said;
  for (std::size_t i = 0; i < catalogue_.flags.size(); ++i) {
    const CatalogueFlag& f = catalogue_.flags[i];
    if (!f.outcome && fs.bits[i] != 0) fs.passed[i] = fs.verified[i];
    if (f.made() && fs.verified[i] != 0 && t["flags"].as_table() != nullptr && t["flags"].as_table()->contains(f.alias)) {
      said.push_back(i);
      fs.verified[i] = 0;
    }
  }
  make_steps(fs);
  for (const std::size_t i : said) fs.verified[i] = 1;
  prove_steps(fs);
  return fs;
}

WatchList Knowledge::watch(Realm realm, std::uint32_t version) const {
  WatchList w;
  w.version = version;
  std::vector<std::pair<std::uint32_t, std::size_t>> by_id;
  for (std::size_t i = 0; i < catalogue_.flags.size(); ++i) {
    // A step made of others is read by those, whose ids are here.
    if (catalogue_.read(i, realm) && !catalogue_.flags[i].made()) by_id.emplace_back(catalogue_.flags[i].id, i);
  }
  std::sort(by_id.begin(), by_id.end());
  for (const auto& [id, i] : by_id) {
    if (w.ids.size() >= proto::kMaxWatchFlags) break;
    if (!w.ids.empty() && w.ids.back() == id) continue;  // two aliases of one id: the first is read
    w.ids.push_back(id);
    w.flags.push_back(i);
  }
  return w;
}

std::string_view Knowledge::region_at(proto::BlockId block) const noexcept {
  const RegionMap* found = nullptr;
  for (const RegionMap& m : region_maps_) {
    if (m.area != block.area() || (m.block && *m.block != block.block())) continue;
    if (found == nullptr || m.block) found = &m;
  }
  return found != nullptr ? std::string_view(regions_[found->region].key) : std::string_view();
}

std::string_view Knowledge::region_of_area(std::uint32_t area) const noexcept {
  const auto it = std::find_if(region_areas_.begin(), region_areas_.end(), [&](const RegionArea& a) { return a.area == area; });
  return it != region_areas_.end() ? std::string_view(regions_[it->region].key) : std::string_view();
}

FlagState Knowledge::from_frame(const WatchList& watch, const proto::FlagFrame& frame, Realm realm,
                                std::uint8_t journey, std::string_view region, std::span<const std::string> reached,
                                bool near_grace) const {
  FlagState fs = unread();
  fs.journey = std::clamp<std::uint8_t>(journey, 1, 8);
  // Where the Tarnished stands (O198), whatever the frame: a key regions.toml lacks is no place, and reads Unknown.
  // Where they have stood this journey (O207): the latch, and where they stand.
  for (std::size_t r = 0; r < regions_.size(); ++r) {
    if (!region.empty() && regions_[r].key == region) {
      fs.region = std::string(region);
      if (near_grace) fs.beside = regions_[r].beside;
      fs.reached[r] = 1;
    }
    if (std::find(reached.begin(), reached.end(), regions_[r].key) != reached.end()) fs.reached[r] = 1;
  }
  if (frame.watch_version != watch.version || watch.ids.empty()) return fs;
  fs.have_frame = true;
  // Every alias the realm reads takes its id's bit, two aliases of one id alike (the list holds each id once).
  for (std::size_t i = 0; i < catalogue_.flags.size(); ++i) {
    if (!catalogue_.read(i, realm)) continue;
    fs.verified[i] = 1;
    const bool seen = !catalogue_.flags[i].outcome &&
                      std::find(reached.begin(), reached.end(), passed_key(catalogue_.flags[i])) != reached.end();
    if (seen) fs.passed[i] = 1;
    const std::uint32_t id = catalogue_.flags[i].id;
    const auto at = std::lower_bound(watch.ids.begin(), watch.ids.end(), id);
    if (at == watch.ids.end() || *at != id) continue;
    const auto b = static_cast<std::size_t>(at - watch.ids.begin());
    if (b >= proto::kMaxWatchFlags) continue;
    fs.bits[i] = frame.bits[b] ? 1 : 0;
    fs.valid[i] = frame.valid[b] ? 1 : 0;
    if (!catalogue_.flags[i].outcome && fs.bits[i] != 0 && fs.valid[i] != 0) fs.passed[i] = 1;
  }
  make_steps(fs);
  prove_steps(fs);
  return fs;
}

WorldView Knowledge::derive(const FlagState& fs) const {
  WorldView v;
  v.have_frame = fs.have_frame;
  KnowledgeEval e{programs_, stage_when_, stages_, regions_, catalogue_, fs, std::vector<std::optional<Tri>>(stages_.size())};
  for (std::size_t x = 0; x < stages_.size(); ++x) v.stages.push_back(e.world_stage(x));
  for (std::size_t t = 0; t < tracks_.size(); ++t) {
    std::optional<std::size_t> active;
    for (std::size_t s = 0; s < tracks_[t].steps.size(); ++s) {
      if (e.run(step_when_[t][s]) == Tri::T) active = s;  // a step whose when is Unknown is inactive (MEM §12.3)
    }
    v.tracks.push_back(active);
  }
  for (std::size_t p = 0; p < personas_.size(); ++p) v.personas.push_back(active_stage(p, fs));
  return v;
}

std::vector<Knowledge::LandTurn> Knowledge::land_turns(const FlagState& fs) const {
  std::vector<std::optional<Tri>> read(stages_.size());
  KnowledgeEval e{programs_, stage_when_, stages_, regions_, catalogue_, fs, std::move(read)};
  std::vector<LandTurn> out;
  for (std::size_t x = 0; x < stages_.size(); ++x) {
    if (stages_[x].reach == Reach::Linked) continue;
    out.push_back({stages_[x].id, stages_[x].short_text, fs.have_frame && e.world_stage(x) == Tri::T});
  }
  return out;
}

std::size_t Knowledge::active_stage(std::size_t persona, const FlagState& fs) const {
  if (persona >= personas_.size()) return 0;
  const KnowledgePersona& p = personas_[persona];
  KnowledgeEval e{programs_, stage_when_, stages_, regions_, catalogue_, fs, std::vector<std::optional<Tri>>(stages_.size())};
  std::size_t active = 0;
  for (std::size_t i = 1; i < p.stages.size(); ++i) {
    const Tri v = e.run(p.stages[i].when);
    if (v == Tri::T || (v == Tri::U && !p.stages[i].shows)) active = i;  // Unknown hides, never reveals (NPC §3.2)
  }
  return active;
}

Tri Knowledge::eval(std::string_view expr, const FlagState& fs, const WorldView& view) const {
  std::vector<ContentError> problems;
  Errors errors(problems);
  Knowledge copy = *this;
  ContentPack none;
  KnowledgeBuilder b{copy, none, errors, {}, {}};
  b.deps.resize(copy.programs_.size());
  for (std::size_t p = 0; p < copy.personas_.size(); ++p) {
    for (const auto& s : copy.personas_[p].stages) b.stage_slot[{copy.personas_[p].id, s.id}] = s.when;
  }
  for (std::size_t t = 0; t < copy.tracks_.size(); ++t) {
    for (std::size_t s = 0; s < copy.tracks_[t].steps.size(); ++s) b.stage_slot[{copy.tracks_[t].id, copy.tracks_[t].steps[s].id}] = copy.step_when_[t][s];
  }
  const std::size_t slot = b.new_slot();
  b.compile(slot, expr, Use::Tie, "", 0, "expr");
  if (!problems.empty()) return Tri::U;
  KnowledgeEval e{copy.programs_, copy.stage_when_, copy.stages_, copy.regions_, copy.catalogue_, fs,
                  std::vector<std::optional<Tri>>(copy.stages_.size())};
  for (std::size_t x = 0; x < copy.stages_.size() && x < view.stages.size(); ++x) e.world[x] = view.stages[x];  // the view's
  return e.run(slot);
}

namespace {

// A stage's ground, the regions its `at` stands for (NPC §3.1): a region of regions.toml; "here", the ground of the
// meeting, which is the Tarnished's region, or while that is unknown the persona's home, or for one with no home the
// last region an earlier stage gives (K194); or none.
std::vector<std::string> ground_of(const KnowledgePersona& p, const KnowledgePersona::StageInfo& s, const FlagState& fs) {
  if (s.at != kHere) return s.at.empty() ? std::vector<std::string>{} : std::vector<std::string>{s.at};
  if (fs.region) return {*fs.region};
  if (!p.home.empty()) return p.home;
  return s.named.empty() ? std::vector<std::string>{} : std::vector<std::string>{s.named};
}

}  // namespace

std::optional<std::size_t> Knowledge::step_of(std::string_view track, std::string_view step) const {
  for (const Track& t : tracks_) {
    if (t.id != track) continue;
    for (std::size_t i = 0; i < t.steps.size(); ++i) {
      if (t.steps[i].id == step) return i;
    }
  }
  for (const KnowledgePersona& p : personas_) {
    if (p.id != track) continue;
    for (std::size_t i = 0; i < p.stages.size(); ++i) {
      if (p.stages[i].id == step) return i;
    }
  }
  return std::nullopt;
}

std::vector<Known> Knowledge::known(std::size_t persona, const FlagState& fs, const WorldView& view,
                                    std::span<const Seen> seen) const {
  std::vector<Known> out;
  for (KnownLine& l : known_lines(persona, fs, view, seen)) out.push_back(std::move(l.known));
  return out;
}

std::vector<KnownLine> Knowledge::known_lines(std::size_t persona, const FlagState& fs, const WorldView& view,
                                              std::span<const Seen> seen) const {
  std::vector<KnownLine> out;
  const KnowledgePersona* who = subject_at(persona);  // a persona, or a character past them
  if (who == nullptr || (persona < personas_.size() && persona >= view.personas.size())) return out;
  const KnowledgePersona& p = *who;
  if (p.stages.empty()) return out;
  const std::size_t at_stage = persona < personas_.size() ? view.personas[persona] : 0;
  const KnowledgePersona::StageInfo& s = p.stages[std::min(at_stage, p.stages.size() - 1)];
  KnowledgeEval e{programs_, stage_when_, stages_, regions_, catalogue_, fs, std::vector<std::optional<Tri>>(stages_.size())};
  for (std::size_t x = 0; x < stages_.size() && x < view.stages.size(); ++x) e.world[x] = view.stages[x];
  // A news segment's criteria may read during() and since(): the persona's own content stage (never knows()).
  NpcEval me;
  if (persona < personas_.size()) settle_content(me, p, at_stage, e);
  e.npc = &me;

  const auto region_sky = [&](const std::string& key) {
    for (const Region& r : regions_) {
      if (r.key == key) return r.sky;
    }
    return false;
  };
  // An active tie: its when holds, it passes MEM §7.4 at spoiler ≥ 2, and a played tie cites its evidence (W8).
  const auto active = [&](const KnowledgePersona::TieInfo& t, std::uint8_t item_spoiler) {
    if (!t.any.empty() && !any_holds(e, t.any, t.reads, std::max(t.tie.spoiler, item_spoiler))) return false;
    return !t.tie.played || t.tie.evidence;
  };

  struct Item {
    std::string id;
    std::uint8_t spoiler;
    const WorldStage* world;  // null for a track step
    std::string track;
    std::size_t step;
    std::string heard;  // a track step's line for others
  };
  std::vector<Item> items;
  for (std::size_t x = 0; x < stages_.size(); ++x) {
    if (x < view.stages.size() && view.stages[x] == Tri::T) items.push_back(Item{"w:" + stages_[x].id, stages_[x].spoiler, &stages_[x], "", 0, ""});
  }
  for (std::size_t t = 0; t < tracks_.size() && t < view.tracks.size(); ++t) {
    if (const auto a = view.tracks[t]) {
      items.push_back(Item{"q:" + tracks_[t].id + "." + tracks_[t].steps[*a].id, tracks_[t].steps[*a].spoiler, nullptr,
                           tracks_[t].id, *a, tracks_[t].steps[*a].heard});
    }
  }
  // Persona tracks that another persona ties (q:<persona>.<stage>): the active stage holds.
  for (std::size_t q = 0; q < personas_.size() && q < view.personas.size(); ++q) {
    if (q == persona) continue;
    const bool tied = std::any_of(p.ties.begin(), p.ties.end(), [&](const auto& t) { return t.tie.item == "q:" + personas_[q].id; });
    if (!tied || personas_[q].stages.empty()) continue;
    const std::size_t a = std::min(view.personas[q], personas_[q].stages.size() - 1);
    items.push_back(Item{"q:" + personas_[q].id + "." + personas_[q].stages[a].id, 0, nullptr, personas_[q].id, a,
                         personas_[q].stages[a].heard});
  }

  const std::string& H = s.hears;
  const std::vector<std::string> ground = ground_of(p, s, fs);
  std::set<std::string> hearing(p.home.begin(), p.home.end());
  hearing.insert(ground.begin(), ground.end());
  const bool sky = std::any_of(ground.begin(), ground.end(), region_sky);
  for (const Item& it : items) {
    std::vector<std::pair<Certainty, Path>> paths;
    bool own = false;
    std::vector<std::string> segments;
    std::string own_line;
    for (const auto& o : p.owns) {
      if (o.item != it.id || !any_holds(e, o.any, o.reads, std::max(o.spoiler, it.spoiler))) continue;
      paths.emplace_back(Certainty::Fact, Path::Own);  // its own, held as fact whatever it hears (0006 §4.1)
      own = true;
      segments.push_back(o.segment);
      if (own_line.empty()) own_line = o.line;
    }
    for (const Seen& w : seen) {
      if (w.item == it.id) paths.emplace_back(w.certainty, Path::Kept);
    }
    bool tied = false;
    std::string tie_line;
    for (const auto& t : p.ties) {
      bool cover = t.tie.item == it.id;
      if (!cover && !it.track.empty() && t.tie.item == "q:" + it.track) {
        cover = true;
        if (!t.tie.from.empty()) {
          const auto from = step_of(it.track, t.tie.from);
          cover = from && it.step >= *from;
        }
      }
      if (!cover || !active(t, it.spoiler)) continue;
      tied = true;  // an active tie, with or without a certainty: prominence, and its own line (MEM §12.6)
      if (!t.segment.empty()) segments.push_back(t.segment);
      if (tie_line.empty()) tie_line = t.tie.line;
      if (!t.tie.certainty) continue;
      own = true;  // own affairs: a tie with a certainty covers it (MEM §12.5)
      if (H == "all") paths.emplace_back(*t.tie.certainty, Path::Tie);
    }
    // The land's news of someone never comes to that one (`about`): they were there.
    if (it.world != nullptr && (it.world->about.empty() || it.world->about != p.id)) {
      const WorldStage& w = *it.world;
      if (w.reach == Reach::Everywhere) {
        if ((H == "all" || H == "sky") && sky) {
          paths.emplace_back(Certainty::Fact, Path::Sky);
        } else if (H == "all" && w.spoiler <= 1) {
          paths.emplace_back(Certainty::Rumour, Path::Word);  // no sky over it: word of the road
        }
      } else if (w.reach == Reach::Region && H == "all") {
        const bool close_by = std::any_of(w.regions.begin(), w.regions.end(), [&](const std::string& r) { return hearing.contains(r); });
        if (close_by) {
          paths.emplace_back(w.near_certainty, Path::Near);
        } else if (w.spoiler <= 1) {
          paths.emplace_back(Certainty::Rumour, Path::Word);  // spoiler ≥ 2 never spreads loose
        }
      }
    }
    if (paths.empty()) continue;  // absence is silence
    const auto best = *std::min_element(paths.begin(), paths.end());
    KnownLine l;
    l.known = Known{it.id, best.first, best.second, own};
    l.tied = tied;
    l.rank = it.world != nullptr ? it.world->rank : 0;  // a track step has no rank (MEM §12.6)
    l.line = !tie_line.empty() ? tie_line : !own_line.empty() ? own_line : it.world != nullptr ? it.world->line : it.heard;
    l.supersedes = it.world != nullptr ? it.world->supersedes : std::vector<std::string>{};
    l.segments = std::move(segments);
    out.push_back(std::move(l));
    if (out.size() >= kKnownMax) break;
  }
  return out;
}

namespace {

// Block 5b as the template sets it out (prompts/dialogue/05b_standing.j2), for its estimate while lines are chosen.
std::string standing_text(const std::string& road, const Standing& tied, const Standing& land) {
  std::string t = "As things stand now:\n";
  if (!road.empty()) t += "Your own road: " + road + "\n";
  const auto part = [&](const char* label, const std::vector<std::string>& lines) {
    if (lines.empty()) return;
    t += label;
    for (std::size_t i = 0; i < lines.size(); ++i) t += (i == 0 ? "" : " ") + lines[i];
    t += "\n";
  };
  part("Tied to your road, you know: ", tied.known);
  part("Tied to your road, you have heard: ", tied.heard);
  part("Tied to your road, you believe: ", tied.believed);
  part("In the land, you know: ", land.known);
  part("In the land, you have heard: ", land.heard);
  part("In the land, you believe: ", land.believed);
  return t;
}

void put(Standing& s, Certainty c, const std::string& line) {
  (c == Certainty::Fact ? s.known : c == Certainty::Rumour ? s.heard : s.believed).push_back(line);
}

}  // namespace

Grounding Knowledge::ground(std::size_t persona, const FlagState& fs, const WorldView& view,
                            std::span<const Seen> seen) const {
  Grounding g;
  if (persona >= personas_.size() || persona >= view.personas.size() || personas_[persona].stages.empty()) return g;
  const KnowledgePersona& p = personas_[persona];
  g.stage = std::min(view.personas[persona], p.stages.size() - 1);
  KnowledgeEval e{programs_, stage_when_, stages_, regions_, catalogue_, fs, std::vector<std::optional<Tri>>(stages_.size())};
  for (std::size_t i = g.stage + 1; i < p.stages.size(); ++i) {
    if (e.run(p.stages[i].when) == Tri::U) g.unread.push_back(i);
  }
  std::vector<KnownLine> lines = known_lines(persona, fs, view, seen);
  for (const KnownLine& l : lines) g.known.push_back(l.known);
  // The known set, less what a known item supersedes; then own affairs, tied, rank (higher first), id (MEM §12.6).
  std::set<std::string> superseded;
  for (const KnownLine& l : lines) superseded.insert(l.supersedes.begin(), l.supersedes.end());
  std::erase_if(lines, [&](const KnownLine& l) { return superseded.contains(l.known.item); });
  std::stable_sort(lines.begin(), lines.end(), [](const KnownLine& a, const KnownLine& b) {
    if (a.known.own_affairs != b.known.own_affairs) return a.known.own_affairs;
    if (a.tied != b.tied) return a.tied;
    if (a.rank != b.rank) return a.rank > b.rank;
    return a.known.item < b.known.item;
  });
  // At most four lines while the block stays within its 200 tokens; the rest are offered to block 7 (v0.3).
  const std::string& road = p.stages[g.stage].road;
  std::size_t taken = 0;
  for (; taken < lines.size() && taken < kStandingLinesMax; ++taken) {
    Standing tied = g.tied, land = g.land;
    put(lines[taken].known.own_affairs ? tied : land, lines[taken].known.certainty, lines[taken].line);
    if (prompt::estimate_tokens(standing_text(road, tied, land)) > kStandingTokensMax) break;
    g.tied = std::move(tied);
    g.land = std::move(land);
    g.shown.push_back(lines[taken].known.item);
  }
  for (std::size_t i = taken; i < lines.size(); ++i) g.offered.push_back(lines[i].known.item);
  return g;
}

KnowledgeView Knowledge::view(const FlagState& fs) const {
  KnowledgeView v;
  v.world = derive(fs);
  for (std::size_t p = 0; p < personas_.size(); ++p) v.personas.push_back(ground(p, fs, v.world));
  return v;
}

proto::WorldNews Knowledge::world_news(const FlagState& fs, const WorldView& view, std::span<const std::string> people,
                                       const std::function<std::vector<Seen>(std::string_view)>& seen) const {
  proto::WorldNews out;
  std::vector<std::size_t> hold;
  for (std::size_t i = 0; i < stages_.size() && i < view.stages.size(); ++i) {
    if (view.stages[i] == Tri::T) hold.push_back(i);
  }
  std::stable_sort(hold.begin(), hold.end(),
                   [&](std::size_t a, std::size_t b) { return stages_[a].rank > stages_[b].rank; });
  const auto title = [&](std::size_t i) {
    std::string t = stages_[i].short_text;
    if (!t.empty() && t[0] >= 'a' && t[0] <= 'z') t[0] = static_cast<char>(t[0] - 'a' + 'A');
    return t;
  };
  // Whether one of `among` (stages that hold) makes stage `i`'s line redundant.
  const auto covered = [&](std::size_t i, const std::vector<std::size_t>& among) {
    const std::string item = "w:" + stages_[i].id;
    return std::any_of(among.begin(), among.end(), [&](std::size_t o) {
      const std::vector<std::string>& s = stages_[o].supersedes;
      return o != i && std::find(s.begin(), s.end(), item) != s.end();
    });
  };
  for (const std::size_t i : hold) {
    if (!covered(i, hold)) out.changes.push_back(proto::WorldChange{title(i), stages_[i].line});
  }
  std::vector<std::vector<std::pair<std::size_t, Certainty>>> knows(people.size());
  for (std::size_t p = 0; p < people.size(); ++p) {
    const auto who = subject(people[p]);
    if (!who) continue;
    std::vector<std::size_t> theirs;
    for (const Known& k : known(*who, fs, view, seen(people[p]))) {
      const auto at = std::find_if(hold.begin(), hold.end(),
                                   [&](std::size_t i) { return k.item == "w:" + stages_[i].id; });
      if (at == hold.end()) continue;
      knows[p].emplace_back(*at, k.certainty);
      theirs.push_back(*at);
    }
    std::erase_if(knows[p], [&](const auto& k) { return covered(k.first, theirs); });
  }
  for (const std::size_t i : hold) {
    for (std::size_t p = 0; p < people.size(); ++p) {
      const auto k = std::find_if(knows[p].begin(), knows[p].end(), [&](const auto& x) { return x.first == i; });
      if (k == knows[p].end()) continue;
      const proto::HeardAs as = k->second == Certainty::Fact     ? proto::HeardAs::Fact
                                : k->second == Certainty::Belief ? proto::HeardAs::Belief
                                                                 : proto::HeardAs::Rumour;
      out.heard.push_back(proto::WorldHeard{people[p], title(i), as});
    }
  }
  return out;
}

// ---- The knowledge files' criteria, for an NPC at a state (proposal 0006 §4.4) ----

std::optional<std::size_t> Knowledge::subject(std::string_view id) const noexcept {
  for (std::size_t i = 0; i < personas_.size(); ++i) {
    if (personas_[i].id == id) return i;
  }
  for (std::size_t i = 0; i < characters_.size(); ++i) {
    if (characters_[i].id == id) return personas_.size() + i;
  }
  return std::nullopt;
}

std::vector<std::pair<std::string, std::string>> Knowledge::news_lines(std::size_t subject) const {
  std::vector<std::pair<std::string, std::string>> out;
  const KnowledgePersona* who = subject_at(subject);
  if (who == nullptr) return out;
  for (const KnowledgePersona::TieInfo& t : who->ties) {
    if (!t.tie.line.empty()) out.emplace_back(t.tie.item, t.tie.line);
  }
  for (const KnowledgePersona::OwnInfo& o : who->owns) {
    if (!o.line.empty()) out.emplace_back(o.item, o.line);
  }
  return out;
}

std::string_view Knowledge::subject_id(std::size_t subject) const noexcept {
  const KnowledgePersona* who = subject_at(subject);
  return who != nullptr ? std::string_view(who->id) : std::string_view();
}

std::vector<std::size_t> Knowledge::flags_read(const Criteria& c, std::size_t i) const {
  std::set<std::size_t> out;
  std::function<void(std::size_t, int)> walk = [&](std::size_t slot, int depth) {
    if (slot >= programs_.size() || depth > 8) return;
    for (const KnowledgeOp& op : programs_[slot]) {
      switch (op.code) {
        case KnowledgeOp::Code::Flag:
        case KnowledgeOp::Code::Passed:
          out.insert(op.a);
          break;
        case KnowledgeOp::Code::Runes:
          if (const auto f = op.a > 0 ? catalogue_.find("runes.ge" + std::to_string(op.a)) : std::nullopt) out.insert(*f);
          break;
        case KnowledgeOp::Code::Stage:
          walk(op.a, depth + 1);
          break;
        case KnowledgeOp::Code::World:
        case KnowledgeOp::Code::Knows:
          walk(stage_when_[op.a], depth + 1);
          break;
        case KnowledgeOp::Code::Reached:  // its region's gate (O207)
          if (op.a < regions_.size() && regions_[op.a].gate) walk(*regions_[op.a].gate, depth + 1);
          break;
        default:
          break;
      }
    }
  };
  if (i < c.programs.size()) walk(c.programs[i], 0);
  return std::vector<std::size_t>(out.begin(), out.end());
}

namespace {

// The flags a program names itself, sorted; with `negated`, only those under an odd number of `!`. Postfix, as the
// evaluator runs it: each operand carries its flags and whether each stands negated.
std::vector<std::size_t> named_in(const std::vector<KnowledgeOp>& prog, bool negated = false) {
  std::vector<std::vector<std::pair<std::size_t, bool>>> st;
  std::set<std::size_t> out;
  for (const KnowledgeOp& op : prog) {
    switch (op.code) {
      case KnowledgeOp::Code::Flag:
      case KnowledgeOp::Code::Passed:
        st.push_back({{op.a, false}});
        break;
      case KnowledgeOp::Code::Not:
        if (!st.empty()) {
          for (auto& f : st.back()) f.second = !f.second;
        }
        break;
      case KnowledgeOp::Code::And:
      case KnowledgeOp::Code::Or:
        if (st.size() >= 2) {
          auto b = std::move(st.back());
          st.pop_back();
          st.back().insert(st.back().end(), b.begin(), b.end());
        }
        break;
      default:
        st.emplace_back();
        break;
    }
  }
  for (const auto& operand : st) {
    for (const auto& [f, under_not] : operand) {
      if (!negated || under_not) out.insert(f);
    }
  }
  return std::vector<std::size_t>(out.begin(), out.end());
}

}  // namespace

std::vector<std::size_t> Knowledge::flags_named(const Criteria& c, std::size_t i) const {
  if (i >= c.programs.size() || c.programs[i] >= programs_.size()) return {};
  return named_in(programs_[c.programs[i]]);
}

std::vector<std::size_t> Knowledge::flags_negated(const Criteria& c, std::size_t i) const {
  if (i >= c.programs.size() || c.programs[i] >= programs_.size()) return {};
  return named_in(programs_[c.programs[i]], true);
}

std::vector<Knowledge::StageFlags> Knowledge::stage_flags(std::size_t subject) const {
  std::vector<StageFlags> out;
  if (subject >= personas_.size()) return out;
  for (const KnowledgePersona::StageInfo& s : personas_[subject].stages) {
    out.push_back(StageFlags{s.id, s.when < programs_.size() ? named_in(programs_[s.when]) : std::vector<std::size_t>{},
                             s.when});
  }
  return out;
}

std::vector<std::size_t> Knowledge::stages_read(const Criteria& c, std::size_t i) const {
  std::set<std::size_t> out;
  if (i < c.programs.size() && c.programs[i] < programs_.size()) {
    for (const KnowledgeOp& op : programs_[c.programs[i]]) {
      if (op.code == KnowledgeOp::Code::World || op.code == KnowledgeOp::Code::Knows) out.insert(op.a);
    }
  }
  return std::vector<std::size_t>(out.begin(), out.end());
}

std::vector<std::string> Knowledge::ungated(const Criteria& c, std::size_t i) const {
  std::vector<std::string> out;
  if (i >= c.programs.size() || c.programs[i] >= programs_.size()) return out;
  for (const KnowledgeOp& op : programs_[c.programs[i]]) {
    if (op.code != KnowledgeOp::Code::Reached || op.a >= regions_.size() || regions_[op.a].gated) continue;
    if (std::find(out.begin(), out.end(), regions_[op.a].key) == out.end()) out.push_back(regions_[op.a].key);
  }
  return out;
}

Knowledge::Asks Knowledge::asks(const Criteria& c, std::size_t i) const {
  // Postfix, as the evaluator runs it: each term what it asks for certain; `&&` both sides', `||` what both ask, `!`
  // nothing. A world stage, a stage and a since() each are an event seen, and a world stage or a stage asks what its
  // own `when` asks besides (W1: a world stage's reads outcome flags and world() alone).
  std::function<Asks(std::size_t, int)> walk = [&](std::size_t slot, int depth) -> Asks {
    if (slot >= programs_.size() || depth > 8) return {};
    std::vector<Asks> st;
    for (const KnowledgeOp& op : programs_[slot]) {
      Asks a;
      switch (op.code) {
        case KnowledgeOp::Code::Flag:
        case KnowledgeOp::Code::Passed: {
          const CatalogueFlag& f = catalogue_.flags[op.a];
          a.flags.push_back(op.a);
          if (f.alias.rfind("runes.ge", 0) == 0) {
            a.runes = static_cast<std::uint32_t>(std::atoi(f.alias.c_str() + 8));
          } else {
            a.event = true;  // a step of someone's own story too: it has happened (O235)
          }
          break;
        }
        case KnowledgeOp::Code::Runes:
          a.runes = op.a;
          break;
        case KnowledgeOp::Code::Reached:
          a.place = true;  // and its gate with it; region() is no place reached here, since it asks no gate
          break;
        case KnowledgeOp::Code::Stage:
          a = walk(op.a, depth + 1);
          a.event = true;
          break;
        case KnowledgeOp::Code::World:
        case KnowledgeOp::Code::Knows:
          a = walk(stage_when_[op.a], depth + 1);
          a.event = true;
          break;
        case KnowledgeOp::Code::During:
        case KnowledgeOp::Code::Since:
          a.event = true;
          break;
        case KnowledgeOp::Code::Not:
          if (!st.empty()) st.back() = Asks{};
          continue;
        case KnowledgeOp::Code::And:
        case KnowledgeOp::Code::Or: {
          if (st.size() < 2) return {};
          Asks b = std::move(st.back());
          st.pop_back();
          Asks& l = st.back();
          std::vector<std::size_t> flags;
          if (op.code == KnowledgeOp::Code::And) {
            l.runes = std::max(l.runes, b.runes);
            std::set_union(l.flags.begin(), l.flags.end(), b.flags.begin(), b.flags.end(), std::back_inserter(flags));
            l.place = l.place || b.place;
            l.event = l.event || b.event;
          } else {
            l.runes = std::min(l.runes, b.runes);
            std::set_intersection(l.flags.begin(), l.flags.end(), b.flags.begin(), b.flags.end(),
                                  std::back_inserter(flags));
            l.place = l.place && b.place;
            l.event = l.event && b.event;
          }
          l.flags = std::move(flags);
          continue;
        }
        default:  // a constant, journey and a memory term ask nothing of the land
          break;
      }
      st.push_back(std::move(a));
    }
    return st.size() == 1 ? std::move(st.back()) : Asks{};
  };
  if (i >= c.programs.size()) return {};
  return walk(c.programs[i], 0);
}

Knowledge::Shut Knowledge::shut_for_good(const Criteria& c, std::uint8_t spoiler, std::size_t subject) const {
  // What a term can come to be in some playthrough. A step with no number is neither True nor False, or False where the
  // question is what would hold if it were read as not yet come; passed() can still be True where a later step proves it.
  struct Term {
    bool t = true, f = true;
    bool staged = false;                       // it asks during() or since()
    std::vector<std::size_t> plain, negated;   // the steps with no number, and those under an odd number of `!`
    std::vector<std::size_t> unread;           // those of them that nothing proves either
  };
  constexpr std::size_t kNoStage = static_cast<std::size_t>(-1);
  const auto unread = [&](std::size_t i) { return catalogue_.flags[i].id == 0; };
  // `stage`: the content stage the during() and since() terms are read at.
  std::function<Term(std::size_t, bool, std::size_t, int)> walk = [&](std::size_t slot, bool as_not_yet, std::size_t stage,
                                                                       int depth) -> Term {
    if (slot >= programs_.size() || depth > 8) return {};
    std::vector<Term> st;
    for (const KnowledgeOp& op : programs_[slot]) {
      Term x;  // a place, the runes, the journey and a memory: either
      switch (op.code) {
        case KnowledgeOp::Code::Const:
          x.t = op.a != 0;
          x.f = !x.t;
          break;
        case KnowledgeOp::Code::Flag:
        case KnowledgeOp::Code::Passed: {
          if (!unread(op.a)) break;
          const auto& by = catalogue_.flags[op.a].proved_by;
          x.t = op.code == KnowledgeOp::Code::Passed && !std::all_of(by.begin(), by.end(), unread);
          x.f = as_not_yet;
          x.plain.push_back(op.a);
          if (!x.t) x.unread.push_back(op.a);
          break;
        }
        case KnowledgeOp::Code::During:
        case KnowledgeOp::Code::Since:
          x.t = stage != kNoStage && (op.code == KnowledgeOp::Code::During ? stage == op.a : stage >= op.a);
          x.f = !x.t;
          x.staged = true;
          break;
        case KnowledgeOp::Code::Stage:
          x = walk(op.a, as_not_yet, stage, depth + 1);
          break;
        case KnowledgeOp::Code::World:
        case KnowledgeOp::Code::Knows:
          x = walk(stage_when_[op.a], as_not_yet, stage, depth + 1);
          if (stages_[op.a].spoiler >= 2 && !as_not_yet && !x.unread.empty()) x.t = false;  // MEM §7.4
          break;
        case KnowledgeOp::Code::Not:
          if (st.empty()) return {};
          std::swap(st.back().t, st.back().f);
          std::swap(st.back().plain, st.back().negated);
          continue;
        case KnowledgeOp::Code::And:
        case KnowledgeOp::Code::Or: {
          if (st.size() < 2) return {};
          const Term b = std::move(st.back());
          st.pop_back();
          Term& a = st.back();
          const bool both = op.code == KnowledgeOp::Code::And;
          a.t = both ? a.t && b.t : a.t || b.t;
          a.f = both ? a.f || b.f : a.f && b.f;
          a.staged = a.staged || b.staged;
          a.plain.insert(a.plain.end(), b.plain.begin(), b.plain.end());
          a.negated.insert(a.negated.end(), b.negated.begin(), b.negated.end());
          a.unread.insert(a.unread.end(), b.unread.begin(), b.unread.end());
          continue;
        }
        default:
          break;
      }
      st.push_back(std::move(x));
    }
    return st.size() == 1 ? std::move(st.back()) : Term{};
  };
  // The stages its content can stand on, each with the steps its own `when` names and nothing reads, where it can hold
  // for all that. One that waits for its own step stands with none: a line that opens there waits with it.
  std::vector<std::pair<std::size_t, std::vector<std::size_t>>> stands;
  if (subject < personas_.size()) {
    const auto& stages = personas_[subject].stages;
    for (std::size_t i = 0; i < stages.size(); ++i) {
      Term when = walk(stages[i].when, false, kNoStage, 0);
      if (stages[i].shows || i == 0) stands.emplace_back(i, when.t ? std::move(when.unread) : std::vector<std::size_t>{});
    }
  }
  if (stands.empty()) stands.emplace_back(kNoStage, std::vector<std::size_t>{});
  Shut out;
  for (std::size_t i = 0; i < c.programs.size(); ++i) {
    const bool all_read = std::max(spoiler, i < c.reads.size() ? c.reads[i] : std::uint8_t{3}) >= 2;
    for (const auto& [stage, of_stage] : stands) {
      const Term now = walk(c.programs[i], false, stage, 0);
      const bool stage_lacks = now.staged && !of_stage.empty();
      if (now.t && (!all_read || (now.unread.empty() && !stage_lacks))) return {};
      const Term then = walk(c.programs[i], true, stage, 0);
      if (!then.t) continue;
      if (!now.t) {
        out.not_yet.insert(out.not_yet.end(), then.negated.begin(), then.negated.end());
      } else {
        out.named.insert(out.named.end(), now.unread.begin(), now.unread.end());
        if (stage_lacks) out.named.insert(out.named.end(), of_stage.begin(), of_stage.end());
      }
    }
  }
  for (std::vector<std::size_t>* v : {&out.not_yet, &out.named}) {
    std::sort(v->begin(), v->end());
    v->erase(std::unique(v->begin(), v->end()), v->end());
  }
  return out;
}

bool Knowledge::reads_region(const Criteria& c, std::size_t i) const {
  if (i >= c.programs.size() || c.programs[i] >= programs_.size()) return false;
  const auto& prog = programs_[c.programs[i]];
  return std::any_of(prog.begin(), prog.end(), [](const KnowledgeOp& op) { return op.code == KnowledgeOp::Code::Region; });
}

const KnowledgePersona* Knowledge::subject_at(std::size_t subject) const noexcept {
  if (subject < personas_.size()) return &personas_[subject];
  if (subject - personas_.size() < characters_.size()) return &characters_[subject - personas_.size()];
  return nullptr;
}

// One NPC at one state: its content stage and what it has heard of, and the evaluator that reads them.
struct KnowledgeUnits {
  const Knowledge& k;
  NpcEval npc;
  KnowledgeEval e;
  std::vector<KnownLine> lines;  // known(P), with the news segments that give each item

  KnowledgeUnits(const Knowledge& knowledge, std::size_t subject, const FlagState& fs, const WorldView& view,
                 std::span<const Seen> seen, const Recall& recall = {})
      : k(knowledge),
        e{k.programs_, k.stage_when_, k.stages_, k.regions_, k.catalogue_, fs, std::vector<std::optional<Tri>>(k.stages_.size())} {
    for (std::size_t x = 0; x < k.stages_.size() && x < view.stages.size(); ++x) e.world[x] = view.stages[x];
    npc.knows.assign(k.stages_.size(), std::nullopt);
    npc.recall = recall;
    if (subject < k.personas_.size() && subject < view.personas.size()) {
      settle_content(npc, k.personas_[subject], view.personas[subject], e);
    }
    if (subject == Knowledge::kLand) {
      // The land's own view: every piece of news that holds, as fact.
      for (std::size_t x = 0; x < k.stages_.size(); ++x) {
        if (e.world_stage(x) == Tri::T) npc.knows[x] = Certainty::Fact;
      }
    } else {
      lines = k.known_lines(subject, fs, view, seen);
    }
    for (const KnownLine& l : lines) {
      if (l.known.item.rfind("w:", 0) != 0) continue;
      for (std::size_t x = 0; x < k.stages_.size(); ++x) {
        if (k.stages_[x].id == std::string_view(l.known.item).substr(2)) npc.knows[x] = l.known.certainty;
      }
    }
    e.npc = &npc;
  }
  KnowledgeUnits(const KnowledgeUnits&) = delete;
  KnowledgeUnits& operator=(const KnowledgeUnits&) = delete;

  CriteriaView level(const Criteria& c, std::uint8_t spoiler) {
    CriteriaView out;
    for (std::size_t i = 0; i < c.programs.size(); ++i) {
      const std::size_t slot = c.programs[i];
      const Tri v = e.run(slot);
      const std::uint8_t reads = i < c.reads.size() ? c.reads[i] : std::uint8_t{3};
      // O173: at a spoiler of 2 or more each criterion passes MEM §7.4 on its own.
      const bool holds = v == Tri::T && (std::max(spoiler, reads) < 2 || e.atoms_ok(slot));
      out.each.push_back(v);
      out.holds.push_back(holds);
      if (!holds) continue;
      // No surer than the weakest of the news it reads.
      std::optional<Certainty> cap;
      for (const KnowledgeOp& op : k.programs_[slot]) {
        if (op.code != KnowledgeOp::Code::Knows || !npc.knows[op.a]) continue;
        cap = cap ? std::max(*cap, *npc.knows[op.a]) : *npc.knows[op.a];
      }
      if (!out.open) {
        out.cap = cap;
      } else if (!cap) {
        out.cap = std::nullopt;
      } else if (out.cap) {
        out.cap = std::min(*out.cap, *cap);
      }
      out.open = true;
    }
    return out;
  }
};

// ---- The encyclopedia (proposal 0015 §4; O234) ----

void Knowledge::list_book() {
  // What a program names where it stands positively, never under `!`: an event of the story, a place.
  struct Names {
    bool event = false, place = false;
  };
  const auto names = [&](std::size_t slot) {
    std::vector<std::pair<Names, Names>> st;  // positively, and under `!`
    for (const KnowledgeOp& op : programs_[slot]) {
      switch (op.code) {
        case KnowledgeOp::Code::Not:
          if (!st.empty()) std::swap(st.back().first, st.back().second);
          break;
        case KnowledgeOp::Code::And:
        case KnowledgeOp::Code::Or: {
          if (st.size() < 2) return Names{true, false};
          const auto top = st.back();
          st.pop_back();
          st.back().first = Names{st.back().first.event || top.first.event, st.back().first.place || top.first.place};
          st.back().second = Names{st.back().second.event || top.second.event, st.back().second.place || top.second.place};
          break;
        }
        case KnowledgeOp::Code::Flag:
        case KnowledgeOp::Code::Passed:
        case KnowledgeOp::Code::World:
        case KnowledgeOp::Code::Knows:
        case KnowledgeOp::Code::Stage:
          st.push_back({Names{true, false}, Names{}});
          break;
        case KnowledgeOp::Code::Reached:
        case KnowledgeOp::Code::Region:
          st.push_back({Names{false, true}, Names{}});
          break;
        default:
          st.push_back({Names{}, Names{}});
          break;
      }
    }
    return st.size() == 1 ? st.back().first : Names{true, false};
  };
  const auto chain = [&](std::initializer_list<const Criteria*> levels) {
    Names out;
    for (const Criteria* c : levels) {
      for (const std::size_t slot : c->programs) {
        const Names n = names(slot);
        out.event = out.event || n.event;
        out.place = out.place || n.place;
      }
    }
    return out;
  };
  const auto lock = [](BookText& t, std::uint8_t spoiler, const Names& n) {
    t.locked = spoiler >= 2 || n.event;
    t.by_event = t.locked && n.event;
    t.opener = !t.locked || n.event || n.place;
  };
  std::size_t unit = 0;
  book_of_.assign(files_.entries.size(), kNoPart);
  for (std::size_t r = 0; r < files_.records.size(); ++r) {
    const KnowledgeFiles::BookRecord& record = files_.records[r];
    // The look-up's name for it: the title without its article, and of a place's "X, what it is" the name alone.
    std::string_view name = record.title;
    if (record.kind == "place") name = name.substr(0, name.find(','));
    std::vector<std::string> words = topic_words(name);
    if (words.size() > 1 && words.front() == "the") words.erase(words.begin());
    book_names_.push_back(std::move(words));
    for (const std::size_t e : record.entries) book_of_[e] = r;
    for (std::size_t n = 0; n < record.profiles.size(); ++n) {
      const KnowledgeFiles::BookProfile& p = record.profiles[n];
      if (p.text.empty()) continue;  // no such profile here: KN15's, and nothing to show
      BookText t;
      t.id = record.id + "@" + p.id;
      t.record = r;
      t.unit = unit++;
      t.version = n;
      t.profile = true;
      lock(t, p.spoiler, chain({&p.when}));
      book_texts_.push_back(std::move(t));
    }
    for (const std::size_t ei : record.entries) {
      const LoreEntry& e = files_.entries[ei];
      for (std::size_t p = 0; p < e.parts.size(); ++p) {
        const KnPart& part = e.parts[p];
        const std::vector<Audience>& known = part.known_to.empty() ? e.known_to : part.known_to;
        const bool told = !known.empty() && std::none_of(known.begin(), known.end(), [](const Audience& a) {
          return a.certainty == Certainty::Fact;
        });
        for (std::size_t v = 0; v < part.versions.size(); ++v) {
          if (part.versions[v].text.empty()) continue;
          BookText t;
          t.id = e.id + (part.id == "base" ? std::string() : "#" + part.id) + (part.versioned ? "~" + std::to_string(v) : std::string());
          t.record = r;
          t.unit = unit;
          t.entry = ei;
          t.part = p;
          t.version = v;
          t.told = told;
          lock(t, part.versions[v].spoiler, chain({&e.when, &part.when, &part.versions[v].when}));
          book_texts_.push_back(std::move(t));
        }
        ++unit;
      }
    }
    for (std::size_t n = 0; n < record.notes.size(); ++n) {
      BookText t;
      t.id = record.id + "#" + record.notes[n].id;
      t.record = r;
      t.unit = unit++;
      t.version = n;
      lock(t, record.notes[n].spoiler, chain({&record.notes[n].when}));
      book_texts_.push_back(std::move(t));
    }
  }
}

std::vector<std::string> Knowledge::book_open(const FlagState& fs, const WorldView& view) const {
  std::vector<std::string> out;
  KnowledgeEval e{programs_, stage_when_, stages_, regions_, catalogue_, fs, std::vector<std::optional<Tri>>(stages_.size())};
  for (std::size_t x = 0; x < stages_.size() && x < view.stages.size(); ++x) e.world[x] = view.stages[x];
  // Any criterion of a level, as everywhere; one that has no word counts only where no other has one.
  const auto holds = [&](const Criteria& c) {
    bool said = c.programs.empty();
    for (const std::size_t slot : c.programs) {
      const std::optional<Tri> v = e.read(slot);
      if (v == Tri::T) return true;
      said = said || v.has_value();
    }
    return !said;
  };
  for (const BookText& t : book_texts_) {
    if (!t.locked || !t.opener) continue;  // locked, and nothing opens it: it stays so
    bool open = false;
    if (t.profile) {
      open = holds(files_.records[t.record].profiles[t.version].when);
    } else if (t.entry == kNoPart) {
      open = holds(files_.records[t.record].notes[t.version].when);
    } else {
      const LoreEntry& entry = files_.entries[t.entry];
      const KnPart& part = entry.parts[t.part];
      open = holds(entry.when) && holds(part.when) && holds(part.versions[t.version].when);
    }
    if (open) out.push_back(t.id);
  }
  return out;
}

CriteriaView Knowledge::criteria(const Criteria& c, std::size_t subject, const FlagState& fs, const WorldView& view,
                                 std::uint8_t spoiler, std::span<const Seen> seen, const Recall& recall) const {
  KnowledgeUnits u(*this, subject, fs, view, seen, recall);
  return u.level(c, spoiler);
}

bool Knowledge::unconditional(const Criteria& c, std::size_t i) const {
  if (i >= c.programs.size() || c.programs[i] >= programs_.size()) return false;
  // The program over what no playthrough decides: a constant, and a memory term in the unit's favour; every other
  // term is Unknown.
  std::vector<Tri> st;
  for (const KnowledgeOp& op : programs_[c.programs[i]]) {
    switch (op.code) {
      case KnowledgeOp::Code::Const:
        st.push_back(op.a != 0 ? Tri::T : Tri::F);
        break;
      case KnowledgeOp::Code::Recall:
        st.push_back(recall_term(op.a, kRecallFavour));
        break;
      case KnowledgeOp::Code::Not:
        if (!st.empty()) st.back() = kleene_not(st.back());
        break;
      case KnowledgeOp::Code::And:
      case KnowledgeOp::Code::Or: {
        if (st.size() < 2) return false;
        const Tri b = st.back();
        st.pop_back();
        st.back() = op.code == KnowledgeOp::Code::And ? kleene_and(st.back(), b) : kleene_or(st.back(), b);
        break;
      }
      default:
        st.push_back(Tri::U);
        break;
    }
  }
  return st.size() == 1 && st.back() == Tri::T;
}

namespace {

// One level of a unit's chain: its criteria, its declared spoiler, and whether it is the library's (whose world()
// read as knows(), and so cap how surely the unit is held).
struct ChainLevel {
  const Criteria* when;
  std::uint8_t spoiler;
  bool library;
};

void append(std::vector<std::string>& to, const std::vector<std::string>& from) {
  for (const std::string& s : from) {
    if (std::find(to.begin(), to.end(), s) == to.end()) to.push_back(s);
  }
}

}  // namespace

std::vector<OpenUnit> Knowledge::open_units(std::size_t subject, const FlagState& fs, const WorldView& view,
                                            std::span<const Seen> seen, const Recall& recall, Units which) const {
  std::vector<OpenUnit> out;
  const KnowledgePersona* who = subject_at(subject);
  const NpcKnowledge* file = who != nullptr ? files_.npc(who->id) : nullptr;
  if (file == nullptr) return out;
  KnowledgeUnits u(*this, subject, fs, view, seen, recall);

  // The version of `part` that holds under the levels above it: the last in file order whose whole chain holds at
  // its own effective spoiler (O172). None: the part is silent.
  struct Pick {
    std::size_t version;
    std::uint8_t spoiler;
    std::optional<Certainty> cap;  // the weakest the library's levels allow; none: no cap
  };
  const auto pick = [&](const std::vector<ChainLevel>& above, const KnPart& part, bool library) -> std::optional<Pick> {
    for (std::size_t v = part.versions.size(); v-- > 0;) {
      std::vector<ChainLevel> chain = above;
      chain.push_back(ChainLevel{&part.when, part.spoiler, library});
      chain.push_back(ChainLevel{&part.versions[v].when, part.versions[v].spoiler, library});
      std::uint8_t spoiler = 0;
      for (const ChainLevel& l : chain) spoiler = std::max(spoiler, l.spoiler);
      std::optional<Certainty> cap;
      bool open = true;
      for (const ChainLevel& l : chain) {
        const CriteriaView level = u.level(*l.when, spoiler);
        if (!level.open) {
          open = false;
          break;
        }
        if (l.library && level.cap) cap = cap ? std::max(*cap, *level.cap) : *level.cap;
      }
      if (open) return Pick{v, spoiler, cap};
    }
    return std::nullopt;
  };

  std::vector<std::pair<std::size_t, std::size_t>> keys;    // per unit of `out`: (entry, part) for a linked one
  std::vector<std::pair<std::size_t, std::size_t>> hidden;  // what open stand-ins hide
  const std::pair<std::size_t, std::size_t> own_key{kNoPart, kNoPart};
  for (std::size_t si = 0; si < file->segments.size(); ++si) {
    const Segment& seg = file->segments[si];
    if (seg.block == UnitBlock::News) {
      // known(P)'s, and block 5b's: open while the segment gives the NPC an item it knows, as surely as it holds it.
      for (const KnownLine& l : u.lines) {
        if (std::find(l.segments.begin(), l.segments.end(), seg.id) == l.segments.end()) continue;
        OpenUnit o;
        o.id = seg.id;
        o.via = seg.id;
        o.block = UnitBlock::News;
        o.certainty = l.known.certainty;
        o.spoiler = seg.spoiler;
        o.text = l.line;
        o.lexicon = seg.lexicon;
        out.push_back(std::move(o));
        keys.push_back(own_key);
        break;
      }
      continue;
    }
    const ChainLevel top{&seg.when, seg.spoiler, false};
    const auto unit = [&](const Pick& p, const KnPart& part) {
      OpenUnit o;
      o.via = seg.id;
      o.block = seg.block;
      o.mode = seg.mode;
      o.priority = seg.priority;
      o.spoiler = p.spoiler;
      o.version = part.versioned ? static_cast<int>(p.version) : -1;
      o.text = part.versions[p.version].text;
      o.bio = seg.bio;
      if (seg.block == UnitBlock::Known && seg.certainty) {
        o.certainty = p.cap ? std::max(*seg.certainty, *p.cap) : *seg.certainty;  // no surer than the news it rests on
      }
      return o;
    };
    // Its own text and parts.
    for (const KnPart& part : seg.parts) {
      if (part.versions.empty()) continue;  // a part that only links
      const auto p = pick({top}, part, false);
      if (!p) continue;
      OpenUnit o = unit(*p, part);
      o.id = part.id == "base" ? seg.id : seg.id + "#" + part.id;
      append(o.topics, seg.topics);
      append(o.topics, part.topics);
      o.wares = seg.wares;
      append(o.lexicon, seg.lexicon);
      append(o.lexicon, part.lexicon);
      append(o.lexicon, part.versions[p->version].lexicon);
      if (part.id == "base") hidden.insert(hidden.end(), seg.hides.begin(), seg.hides.end());  // the stand-in is open
      // A stand-in is about what it stands for (proposal 0010 §2.1), so the situation picks it as it would them.
      if (part.id == "base") {
        for (const auto& [entry_at, lore_part] : seg.hides) {
          for (std::string& key : unit_subjects(files_.entries[entry_at], files_.entries[entry_at].parts[lore_part])) {
            const bool held = std::find(o.subjects.begin(), o.subjects.end(), key) != o.subjects.end();
            if (!held) o.subjects.push_back(std::move(key));
          }
          const LoreEntry& entry = files_.entries[entry_at];
          if (const std::string& called = entry.parts[lore_part].called; !called.empty()) {
            o.names.push_back(Call{entry.about, called});
          }
        }
      }
      out.push_back(std::move(o));
      keys.push_back(own_key);
    }
    // What it links: the library's criteria and its own both hold (0006 §4.3).
    const bool counted = seg.block == UnitBlock::Self || (seg.block == UnitBlock::Known && seg.mode == UnitMode::Always);
    for (const LinkedUnit& l : file->linked) {
      if (l.segment != si || (which == Units::SelfAndAlways && !counted)) continue;
      const LoreEntry& entry = files_.entries[l.entry];
      const KnPart& part = entry.parts[l.lore_part];
      std::vector<ChainLevel> above = {top};
      if (l.part != kNoPart) above.push_back(ChainLevel{&seg.parts[l.part].when, seg.parts[l.part].spoiler, false});
      above.push_back(ChainLevel{&entry.when, entry.spoiler, true});
      const auto p = pick(above, part, true);
      if (!p) continue;
      OpenUnit o = unit(*p, part);
      o.id = part.id == "base" ? entry.id : entry.id + "#" + part.id;
      o.library = true;
      // By an involvement from inside, the text as it is told to one who is in the thing (proposal 0009 §2.3).
      if (seg.inside && !part.versions[p->version].inside.empty()) {
        o.text = part.versions[p->version].inside;
        o.inside = true;
      } else {
        o.text = told_to(part.versions[p->version], file->npc, o.id);
      }
      o.subjects = unit_subjects(entry, part);
      if (!part.called.empty()) o.names.push_back(Call{entry.about, part.called});
      o.named = part.named;
      o.left = part.versions[p->version].left;
      for (const std::string& ref : entry.see) {
        if (const auto r = parse_lore_ref(ref)) o.related.push_back(r->entry);
      }
      append(o.topics, entry.topics);
      append(o.topics, part.topics);
      append(o.at_hand, entry.at_hand);
      append(o.at_hand, part.at_hand);
      append(o.lexicon, entry.lexicon);
      append(o.lexicon, part.lexicon);
      append(o.lexicon, part.versions[p->version].lexicon);
      out.push_back(std::move(o));
      keys.emplace_back(l.entry, l.lore_part);
    }
  }
  // A stand-in's own text shows in the library unit's place (O180). Of a derived unit open twice, by the road and by
  // a bond, the surer copy shows (proposal 0009 §2.3), the first where they are as sure.
  const auto surer_copy = [&](std::size_t i) {
    if (!file->belongs.given || keys[i] == own_key) return false;
    for (std::size_t j = 0; j < out.size(); ++j) {
      if (j == i || keys[j] != keys[i]) continue;
      if (out[j].certainty < out[i].certainty || (out[j].certainty == out[i].certainty && j < i)) return true;
    }
    return false;
  };
  std::vector<OpenUnit> kept;
  for (std::size_t i = 0; i < out.size(); ++i) {
    if (keys[i] != own_key && std::find(hidden.begin(), hidden.end(), keys[i]) != hidden.end()) continue;
    if (surer_copy(i)) continue;
    kept.push_back(std::move(out[i]));
  }
  return kept;
}

std::vector<Call> Knowledge::names_known(std::size_t subject, const FlagState& fs, const WorldView& view) const {
  std::vector<Call> out;
  for (const OpenUnit& u : open_units(subject, fs, view)) {
    for (const Call& c : u.names) {
      const auto at = std::find_if(out.begin(), out.end(), [&](const Call& o) { return o.who == c.who; });
      if (at == out.end()) {
        out.push_back(c);
      } else {
        at->name = c.name;
      }
    }
  }
  return out;
}

std::string you_now(const proto::Meter& hp, bool fighting, bool self_awareness) {
  if (!self_awareness) return {};
  const std::string_view wounds = wound_word(hp);
  const bool hurt = wounds != "unhurt";
  if (!hurt && !fighting) return {};  // a calm prompt pays nothing (NPC §7.3)
  std::string out(wounds);
  if (fighting) out += ", in the thick of a fight";
  return out;  // the statuses' words join after S8 (DESIGN §9.9)
}



// ---- News since the last meeting (MEM §12.6, §12.13) ----

const char* to_string(CueWhy v) noexcept {
  switch (v) {
    case CueWhy::Own:
      return "own";
    case CueWhy::Told:
      return "told";
    case CueWhy::LocalHere:
      return "local_here";
    case CueWhy::LocalHome:
      return "local_home";
  }
  return "own";
}

namespace {

const WorldStage* stage_of_item(std::span<const WorldStage> stages, std::string_view item) {
  if (item.substr(0, 2) != "w:") return nullptr;
  for (const WorldStage& w : stages) {
    if (w.id == item.substr(2)) return &w;
  }
  return nullptr;
}

std::size_t since_tokens(std::string_view text) noexcept {
  return static_cast<std::size_t>(std::ceil(static_cast<double>(text.size()) / 3.6 * 1.15));
}

}  // namespace

std::string Knowledge::short_of(std::string_view item) const {
  if (const WorldStage* w = stage_of_item(stages_, item)) return w->short_text;
  if (item.substr(0, 2) == "q:") {
    const std::string_view rest = item.substr(2);
    const std::size_t dot = rest.find('.');
    if (dot != std::string_view::npos) {
      if (const auto s = step_of(rest.substr(0, dot), rest.substr(dot + 1))) {
        for (const Track& t : tracks_) {
          if (t.id == rest.substr(0, dot)) return t.steps[*s].short_text;
        }
      }
    }
  }
  return {};
}

std::vector<std::string> Knowledge::since_items(std::size_t persona, const FlagState& fs, const WorldView& view,
                                                const NewsRecord& news) const {
  std::vector<std::string> out;
  if (!fs.have_frame || !news.seen_pt || persona >= personas_.size()) return out;
  std::vector<KnownLine> lines = known_lines(persona, fs, view, news.seen);
  std::stable_sort(lines.begin(), lines.end(), [](const KnownLine& a, const KnownLine& b) {
    if (a.known.own_affairs != b.known.own_affairs) return a.known.own_affairs;
    if (a.tied != b.tied) return a.tied;
    if (a.rank != b.rank) return a.rank > b.rank;
    return a.known.item < b.known.item;
  });
  for (const KnownLine& l : lines) {
    const bool held =
        std::any_of(news.seen.begin(), news.seen.end(), [&](const Seen& s) { return s.item == l.known.item; });
    if (!held && l.known.path != Path::Kept) out.push_back(l.known.item);
  }
  return out;
}

std::string Knowledge::since_line(std::size_t persona, const FlagState& fs, const WorldView& view,
                                  const NewsRecord& news) const {
  const std::vector<std::string> items = since_items(persona, fs, view, news);
  std::vector<std::string> shorts;
  for (const std::string& i : items) {
    if (std::string s = short_of(i); !s.empty()) shorts.push_back(std::move(s));
  }
  if (shorts.empty()) return {};
  constexpr std::string_view kHead = "Since you last spoke with the Tarnished, you have learned of ";
  const auto line = [&](std::size_t n) {
    std::string out = std::string(kHead) + shorts[0];
    if (n == 2) out += " and " + shorts[1];
    if (shorts.size() > n) out += ", and other news besides";
    return out + ".";
  };
  if (shorts.size() >= 2 && since_tokens(line(2)) <= 55) return line(2);
  return line(1);
}

std::optional<Cue> Knowledge::cue(std::size_t persona, const FlagState& fs, const WorldView& view,
                                  const NewsRecord& news) const {
  if (!news.on || !fs.have_frame || !news.seen_pt || persona >= personas_.size()) return std::nullopt;
  std::vector<KnownLine> lines = known_lines(persona, fs, view, news.seen);
  std::stable_sort(lines.begin(), lines.end(), [](const KnownLine& a, const KnownLine& b) {
    if (a.known.own_affairs != b.known.own_affairs) return a.known.own_affairs;
    if (a.tied != b.tied) return a.tied;
    if (a.rank != b.rank) return a.rank > b.rank;
    return a.known.item < b.known.item;
  });
  // K: minus superseded items and items whose cooldown is running.
  std::vector<const KnownLine*> k;
  for (const KnownLine& l : lines) {
    const bool superseded = std::any_of(lines.begin(), lines.end(), [&](const KnownLine& o) {
      return std::find(o.supersedes.begin(), o.supersedes.end(), l.known.item) != o.supersedes.end();
    });
    const bool cooling = std::any_of(news.cued.begin(), news.cued.end(), [&](const auto& c) {
      return c.first == l.known.item && news.pt_now >= c.second && news.pt_now - c.second < news.cooldown_ms;
    });
    if (!superseded && !cooling) k.push_back(&l);
  }
  const auto is_new = [&](const KnownLine* l) {
    return std::none_of(news.seen.begin(), news.seen.end(), [&](const Seen& s) { return s.item == l->known.item; });
  };
  for (const KnownLine* l : k) {  // 1. own stake
    if (is_new(l) && l->known.own_affairs) return Cue{l->known.item, CueWhy::Own};
  }
  if (news.temperament != "close") {  // 2. the Tarnished's part
    for (const KnownLine* l : k) {
      const WorldStage* w = stage_of_item(stages_, l->known.item);
      if (w != nullptr && !w->boss.empty() &&
          std::find(news.told_bosses.begin(), news.told_bosses.end(), w->boss) != news.told_bosses.end()) {
        return Cue{l->known.item, CueWhy::Told};
      }
    }
  }
  if (news.temperament == "eager" && news.pt_now - *news.seen_pt <= 6 * 3600000) {  // 3. local talk
    const std::size_t stage = view.personas.size() > persona ? view.personas[persona] : 0;
    const KnowledgePersona& p = personas_[persona];
    const std::vector<std::string> ground = stage < p.stages.size() ? ground_of(p, p.stages[stage], fs) : std::vector<std::string>{};
    for (const KnownLine* l : k) {
      if (!is_new(l) || l->known.path != Path::Near) continue;
      const WorldStage* w = stage_of_item(stages_, l->known.item);
      const bool here = w != nullptr && std::any_of(w->regions.begin(), w->regions.end(), [&](const std::string& r) {
        return std::find(ground.begin(), ground.end(), r) != ground.end();
      });
      return Cue{l->known.item, here ? CueWhy::LocalHere : CueWhy::LocalHome};
    }
  }
  return std::nullopt;
}

}  // namespace en::core
