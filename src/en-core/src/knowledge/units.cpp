// The knowledge files' reader (units.hpp; proposal 0006 §3, §4): schemas, caps, ids and references.
#include "en/core/units.hpp"

#include <algorithm>
#include <array>
#include <set>

#include <toml.hpp>

#include "en/augur/rules.hpp"      // fnv1a64
#include "en/core/knowledge.hpp"  // Certainty
#include "en/core/serving.hpp"    // LineRng
#include "../content/belongs_read.hpp"
#include "units_read.hpp"

namespace en::core {

namespace {

using namespace schema;

constexpr std::array<std::string_view, 3> kBlockNames = {"known", "self", "news"};
constexpr std::array<std::string_view, 3> kModeNames = {"topic", "always", "asked"};
constexpr std::array<std::string_view, 3> kCertaintyNames = {"fact", "rumour", "belief"};
constexpr std::array<std::string_view, 2> kContentNames = {"base", "dlc"};
constexpr std::array<std::string_view, 2> kDraftedNames = {"hand", "assisted"};
constexpr std::array<std::string_view, 2> kBasisNames = {"flag", "played"};
constexpr std::array<std::string_view, 2> kByNames = {"tie", "own"};

constexpr std::size_t kKnownTextChars = 300;  // 0006 §3.2, §4.1; MEM §5.1
constexpr std::size_t kNewsWords = 25;        // MEM §12.2's tie line
constexpr std::size_t kNewsChars = 160;

// ---- The schemas (0006 §3.2, §4.1) ----
// A text's own cap depends on its segment's block, so the specs hold the widest and the reader the rest.

constexpr std::array<Field, 8> kVersion = {
    required(list("when", 1, kCriteriaMax, 0, 400)), integer("spoiler", 0, 3), required(text("text")),
    list("lexicon", 0, 8, 0, 32), text("inside"), list("tales", 2, 4, 0, 160),
    list("said", 1, 3, 0, kKnownTextChars), boolean("left")};
constexpr Spec kVersionSpec{kVersion};

constexpr std::array<Field, 17> kLorePart = {
    required(text("id", 0, 32)),  list("when", 1, kCriteriaMax, 0, 400), integer("spoiler", 0, 3),
    list("topics", 0, 12, 0, 32), list("lexicon", 0, 8, 0, 32),          text("text"),
    boolean("silent"),            tables("version", 1, kVersionsMax, &kVersionSpec),
    list("audience", 1, 12, 0, 96), list("subjects", 1, 12, 0, 64),      text("inside"),
    text("called", 0, 32), list("tales", 2, 4, 0, 160),                  list("said", 1, 3, 0, kKnownTextChars),
    list("near", 1, 8, 0, 32), list("looks", 2, 24, 0, 20),              text("named", 0, 32)};
constexpr Spec kLorePartSpec{kLorePart};

constexpr std::array<Field, 9> kSegmentPart = {
    required(text("id", 0, 32)),  list("when", 1, kCriteriaMax, 0, 400), integer("spoiler", 0, 3),
    list("topics", 0, 12, 0, 32), list("lexicon", 0, 8, 0, 32),          text("text"),
    boolean("silent"),            tables("version", 1, kVersionsMax, &kVersionSpec),
    list("link", 1, 16, 0, 96)};
constexpr Spec kSegmentPartSpec{kSegmentPart};

constexpr std::array<Field, 25> kEntry = {
    required(text("id", 0, 96)),
    required(list("when", 1, kCriteriaMax, 0, 400)),
    required(integer("spoiler", 0, 3)),
    required(list("topics", 2, 12, 0, 32)),
    list("lexicon", 0, 8, 0, 32),
    list("see", 0, 8, 0, 96),
    list("src", 0, 8, 0, 64),
    integers("ids", 16, 0, 0xFFFFFFFFLL),
    text("about", 0, 32),
    text("called", 0, 32),
    text("named", 0, 32),
    list("audience", 1, 12, 0, 96),
    list("subjects", 1, 12, 0, 64),
    choice("content", kContentNames),
    text("note", 0, 200),
    choice("drafted", kDraftedNames),
    text("review", 0, 64),
    text("text"),
    text("inside"),
    list("tales", 2, 4, 0, 160),
    list("said", 1, 3, 0, kKnownTextChars),
    list("near", 1, 8, 0, 32),
    list("looks", 2, 24, 0, 20),
    boolean("by_name"),
    tables("part", 1, kPartsMax, &kLorePartSpec),
};
constexpr Spec kEntrySpec{kEntry};
constexpr std::array<Field, 2> kLoreFile = {required(integer("schema", 1, 1)), required(tables("entry", 1, 0, &kEntrySpec))};
constexpr Spec kLoreFileSpec{kLoreFile};

constexpr std::array<Field, 20> kSegment = {
    required(text("id", 0, 32)),
    required(list("when", 1, kCriteriaMax, 0, 400)),
    choice("block", kBlockNames),
    choice("mode", kModeNames),
    choice("certainty", kCertaintyNames),
    integer("spoiler", 0, 3),
    list("topics", 0, 12, 0, 32),
    list("lexicon", 0, 8, 0, 32),
    integer("priority", 0, 100),
    boolean("ephemeral"),
    text("text"),
    list("link", 1, 16, 0, 96),
    text("news", 0, 48),
    text("from", 0, 32),
    choice("basis", kBasisNames),
    list("evidence", 0, 16, 0, 64),
    choice("by", kByNames),
    list("over", 1, 4, 0, 96),
    list("wares", 1, 24, 0, 32),
    tables("part", 1, kPartsMax, &kSegmentPartSpec),
};
constexpr Spec kSegmentSpec{kSegment};
// Proposal 0009 §2.1: what a character with no persona file is, for the deriver (belongs_read.hpp's kBelongsSpec).
constexpr std::array<Field, 6> kNpcFile = {required(integer("schema", 1, 1)), required(text("npc", 0, 32)),
                                           choice("drafted", kDraftedNames), text("review", 0, 64),
                                           tables("segment", 0, kSegmentsMax, &kSegmentSpec), table("belongs", &kBelongsSpec)};
constexpr Spec kNpcFileSpec{kNpcFile};

// knowledge/audience.toml (proposal 0009 §2.2): the closed list of kinds, and each region's neighbours.
constexpr std::array<Field, 2> kNear = {required(text("region", 0, 32)), required(list("to", 0, 8, 0, 32))};
constexpr Spec kNearSpec{kNear};
constexpr std::array<Field, 3> kAudienceFileFields = {required(integer("schema", 1, 1)), required(list("kinds", 1, 48, 0, 32)),
                                                      tables("near", 0, 32, &kNearSpec)};
constexpr Spec kAudienceFileSpec{kAudienceFileFields};

// knowledge/bosses.toml (proposal 0010 §2.3): the name a boss bar shows, by the game's id, and the boss it names.
constexpr std::array<Field, 2> kBar = {required(integer("name_id", 1, 2147483647)), required(text("boss", 0, 48))};
constexpr Spec kBarSpec{kBar};
constexpr std::array<Field, 2> kBossBarsFields = {required(integer("schema", 1, 1)), tables("bar", 0, 0, &kBarSpec)};
constexpr Spec kBossBarsSpec{kBossBarsFields};

// knowledge/floors.toml (O207): what a unit of spoiler 2 or 3 asks besides its place reached or its event seen.
constexpr std::array<Field, 4> kFloor = {required(integer("spoiler", 2, 3)), integer("runes", 0, 7), list("flags", 0, 4, 0, 48),
                                         boolean("event_opens")};
constexpr Spec kFloorSpec{kFloor};
// [[gate]]: the event that opens a region's part of the game (O207), or `open` for a part open from the start.
constexpr std::array<Field, 3> kGate = {required(text("region", 1, 32)), text("when", 0, 400), boolean("open")};
constexpr Spec kGateSpec{kGate};
constexpr std::array<Field, 3> kFloorsFields = {required(integer("schema", 1, 1)), tables("floor", 0, 2, &kFloorSpec),
                                                tables("gate", 0, 64, &kGateSpec)};
constexpr Spec kFloorsSpec{kFloorsFields};

// knowledge/foes.toml (O216; S14.3.f): the great foes on the journey's main road, by their bars.
constexpr std::array<std::string_view, 3> kGroundNames = {"progression", "quests", "story"};
constexpr Field kGroundField = [] {
  Field f = list("ground", 1, 3);
  f.one_of = kGroundNames;
  return f;
}();
constexpr std::array<Field, 11> kFoe = {
    required(text("key", 0, 40)), integers("bars", 8, 1, 2147483647), text("boss", 0, 48), text("region", 0, 32),
    required(kGroundField),       text("persona", 0, 64),             text("stage", 0, 48), text("title", 5),
    text("faced", 48),            text("felled", 48),                 list("lexicon", 0, 8, 0, 32)};
constexpr Spec kFoeSpec{kFoe};
constexpr std::array<Field, 4> kFoesFields = {required(integer("schema", 1, 1)), choice("drafted", kDraftedNames),
                                              text("review", 0, 64), tables("foe", 0, 0, &kFoeSpec)};
constexpr Spec kFoesSpec{kFoesFields};

std::string at_index(const std::string& table, std::size_t i) { return table + "[" + std::to_string(i) + "]"; }

// `knowledge/lore/<category>/<subcategory>.toml`, split; none for any other shape under the directory.
struct LorePath {
  std::string category, subcategory;
};
std::optional<LorePath> lore_path(std::string_view path) {
  std::string_view rest = path.substr(kLoreDir.size());
  const std::size_t slash = rest.find('/');
  if (slash == std::string_view::npos || rest.find('/', slash + 1) != std::string_view::npos) return std::nullopt;
  if (rest.size() < 6 || rest.substr(rest.size() - 5) != ".toml") return std::nullopt;
  return LorePath{std::string(rest.substr(0, slash)), std::string(rest.substr(slash + 1, rest.size() - slash - 6))};
}

std::uint8_t spoiler_at(const toml::table& t, std::uint8_t parent) {
  return static_cast<std::uint8_t>(t["spoiler"].value_or(static_cast<std::int64_t>(parent)));
}

// What a text may be, by where it stands: a library text and a `known` segment's 300 characters, a `self` segment's 80
// words, a `news` segment's 25 words and 160 characters.
struct TextCap {
  std::size_t words = 0, chars = 0;
};

struct Reader {
  const std::string& file;
  Errors& errors;

  void error(std::size_t line, const std::string& where, const char* what) { errors.add(file, line, where + ": " + what); }

  void check_text(const toml::table& t, const std::string& where, TextCap cap, const char* key = "text") {
    const toml::node* n = t.get(key);
    if (n == nullptr) return;
    const std::string s = t[key].value_or(std::string());
    if (cap.chars != 0 && chars_of(s) > cap.chars) {
      errors.add(file, line_of(*n), where + "." + key + ": is longer than " + std::to_string(cap.chars) + " characters");
    }
    if (cap.words != 0 && words_of(s) > cap.words) {
      errors.add(file, line_of(*n), where + "." + key + ": is longer than " + std::to_string(cap.words) + " words");
    }
  }

  // A text's `inside` (proposal 0009 §2.3): the library's alone, beside the text it is the inside of, under its cap.
  std::string inside_at(const toml::table& t, const std::string& where, TextCap cap, bool lore, bool has_text) {
    const toml::node* n = t.get("inside");
    if (n == nullptr) return {};
    if (!lore) {
      errors.add(file, line_of(*n), where + ".inside: only a text of the library has one");
      return {};
    }
    if (!has_text) {
      errors.add(file, line_of(*n), where + ".inside: stands beside the text it is the inside of");
      return {};
    }
    check_text(t, where, cap, "inside");
    std::string s = t["inside"].value_or(std::string());
    if (s.empty()) errors.add(file, line_of(*n), where + ".inside: is empty");
    return s;
  }

  // A text's `tales` (O246): the library's alone, beside the text they belong to, each a sentence that fits with it
  // under its cap.
  std::vector<std::string> tales_at(const toml::table& t, const std::string& where, TextCap cap, bool lore, bool has_text) {
    const toml::node* n = t.get("tales");
    if (n == nullptr) return {};
    if (!lore) {
      errors.add(file, line_of(*n), where + ".tales: only a text of the library has them");
      return {};
    }
    if (!has_text) {
      errors.add(file, line_of(*n), where + ".tales: stand beside the text they belong to");
      return {};
    }
    std::vector<std::string> list = strings_at(t, "tales");
    const std::string text = t["text"].value_or(std::string());
    for (std::size_t i = 0; i < list.size(); ++i) {
      const std::string at = where + ".tales[" + std::to_string(i) + "]";
      if (list[i].empty() || std::string_view(".!?").find(list[i].back()) == std::string_view::npos) errors.add(file, line_of(*n), at + ": is a sentence, with its stop");
      if (std::find(list.begin(), list.begin() + static_cast<std::ptrdiff_t>(i), list[i]) != list.begin() + static_cast<std::ptrdiff_t>(i)) {
        errors.add(file, line_of(*n), at + ": stands twice");
      }
      if (cap.chars != 0 && text.size() + 1 + list[i].size() > cap.chars) {
        errors.add(file, line_of(*n), at + ": is longer, with its text, than " + std::to_string(cap.chars) + " characters");
      }
    }
    return list;
  }

  // A text's other wordings (B123): the library's alone, beside the text they say again, each under its cap. A text has
  // these or `tales`, never both: a tale is written to follow one sentence.
  std::vector<std::string> said_at(const toml::table& t, const std::string& where, TextCap cap, bool lore, bool has_text) {
    const toml::node* n = t.get("said");
    if (n == nullptr) return {};
    if (!lore) {
      errors.add(file, line_of(*n), where + ".said: only a text of the library has other wordings");
      return {};
    }
    if (!has_text) {
      errors.add(file, line_of(*n), where + ".said: stands beside the text it says again");
      return {};
    }
    if (t.contains("tales")) errors.add(file, line_of(*n), where + ".said: never beside `tales`");
    std::vector<std::string> list = strings_at(t, "said");
    std::set<std::string> seen = {t["text"].value_or(std::string())};
    for (std::size_t i = 0; i < list.size(); ++i) {
      const std::string at = where + ".said[" + std::to_string(i) + "]";
      if (list[i].empty() || std::string_view(".!?").find(list[i].back()) == std::string_view::npos) {
        errors.add(file, line_of(*n), at + ": is a sentence, with its stop");
      }
      if (!seen.insert(list[i]).second) errors.add(file, line_of(*n), at + ": stands twice");
      if (cap.chars != 0 && chars_of(list[i]) > cap.chars) {
        errors.add(file, line_of(*n), at + ": is longer than " + std::to_string(cap.chars) + " characters");
      }
    }
    return list;
  }

  // An entry's or a part's `subjects` (proposal 0010 §2.1): each a key's head before an id.
  std::vector<std::string> subjects_at(const toml::table& t, const std::string& where) {
    const toml::node* n = t.get("subjects");
    if (n == nullptr) return {};
    std::vector<std::string> list = strings_at(t, "subjects");
    for (std::size_t i = 0; i < list.size(); ++i) {
      if (subject_head(list[i]).empty()) {
        errors.add(file, line_of(*n), where + ".subjects[" + std::to_string(i) + "]: is npc:, region:, boss:, w: or q: before an id");
      }
    }
    return list;
  }

  // An entry's or a part's `audience` (proposal 0009 §2.2), each selector parsed.
  std::vector<Audience> audience_at(const toml::table& t, const std::string& where) {
    std::vector<Audience> out;
    const toml::node* n = t.get("audience");
    if (n == nullptr) return out;
    const std::vector<std::string> list = strings_at(t, "audience");
    for (std::size_t i = 0; i < list.size(); ++i) {
      if (auto a = parse_audience(list[i])) {
        out.push_back(std::move(*a));
      } else {
        errors.add(file, line_of(*n), where + '.' + std::string("audience[") + std::to_string(i) +
                                          "]: is all, heard, kind:, race:, faction:, home: or tie:, with ~rumour or ~belief");
      }
    }
    return out;
  }

  // A part's table: one text or its versions, each level's spoiler at least its parent's.
  KnPart part(const toml::table& t, const std::string& where, std::uint8_t parent_spoiler, TextCap cap, bool may_link,
              bool lore = false) {
    KnPart p;
    p.id = t["id"].value_or(std::string());
    p.when = read_when(t);
    p.spoiler = spoiler_at(t, parent_spoiler);
    p.topics = strings_at(t, "topics");
    p.lexicon = strings_at(t, "lexicon");
    p.silent = t["silent"].value_or(false);
    p.link = strings_at(t, "link");
    if (!may_link) p.known_to = audience_at(t, where);
    if (!may_link) p.subjects = subjects_at(t, where);
    if (!may_link) p.at_hand = strings_at(t, "near");
    if (lore) p.looks = looks_at(t, where);
    if (lore) p.called = t["called"].value_or(std::string());
    if (lore) p.named = t["named"].value_or(std::string());
    p.line = line_of(t);
    p.at = where;
    if (!is_slug(p.id, 32)) error(p.line, where + ".id", "must be a slug of at most 32 characters");
    if (p.id == "base") error(p.line, where + ".id", "base is the name of the parent's own text");
    if (p.spoiler < parent_spoiler) error(p.line, where + ".spoiler", "at least its parent's");
    const bool has_text = t.contains("text");
    const toml::array* versions = t["version"].as_array();
    if (has_text && versions != nullptr) error(p.line, where, "holds one text or its versions, never both");
    if (!has_text && versions == nullptr && !(may_link && !p.link.empty())) {
      error(p.line, where, may_link ? "needs a text, its versions or a link" : "needs a text or its versions");
    }
    if (p.silent && versions == nullptr) error(p.line, where + ".silent", "only a part with versions can be silent");
    if (has_text) {
      check_text(t, where, cap);
      KnVersion v;
      v.when.source = {"true"};
      v.when.line = p.line;
      v.spoiler = p.spoiler;
      v.text = t["text"].value_or(std::string());
      v.line = p.line;
      v.at = where;
      p.versions.push_back(std::move(v));
    }
    const std::string inside = inside_at(t, where, cap, lore, has_text);
    if (has_text) p.versions.back().inside = inside;
    std::vector<std::string> tales = tales_at(t, where, cap, lore, has_text);
    if (has_text) p.versions.back().tales = std::move(tales);
    std::vector<std::string> said = said_at(t, where, cap, lore, has_text);
    if (has_text) p.versions.back().said = std::move(said);
    if (versions != nullptr) {
      p.versioned = true;
      for (std::size_t i = 0; i < versions->size(); ++i) {
        const toml::table& vt = *versions->get(i)->as_table();
        const std::string vat = where + "." + at_index("version", i);
        KnVersion v;
        v.when = read_when(vt);
        v.spoiler = spoiler_at(vt, p.spoiler);
        v.text = vt["text"].value_or(std::string());
        v.inside = inside_at(vt, vat, cap, lore, true);
        v.tales = tales_at(vt, vat, cap, lore, true);
        v.said = said_at(vt, vat, cap, lore, true);
        v.lexicon = strings_at(vt, "lexicon");
        v.left = vt["left"].value_or(false);
        v.line = line_of(vt);
        v.at = vat;
        if (v.spoiler < p.spoiler) error(v.line, vat + ".spoiler", "at least its part's");
        if (v.left && p.named.empty()) error(v.line, vat + ".left", "only of a part with a `named`");
        check_text(vt, vat, cap);
        p.versions.push_back(std::move(v));
      }
    }
    return p;
  }

  // The parent's own `text`, as its first part.
  KnPart base(const toml::table& t, const std::string& where, std::uint8_t spoiler, TextCap cap, bool lore = false) {
    check_text(t, where, cap);
    KnPart p;
    p.id = "base";
    p.when.source = {"true"};
    p.when.line = line_of(t);
    p.spoiler = spoiler;
    p.line = line_of(*t.get("text"));
    p.at = where;
    KnVersion v;
    v.when.source = {"true"};
    v.when.line = p.line;
    v.spoiler = spoiler;
    v.text = t["text"].value_or(std::string());
    v.inside = inside_at(t, where, cap, lore, true);
    v.tales = tales_at(t, where, cap, lore, true);
    v.said = said_at(t, where, cap, lore, true);
    v.line = p.line;
    v.at = where;
    p.versions.push_back(std::move(v));
    if (lore) p.called = t["called"].value_or(std::string());
    if (lore) p.named = t["named"].value_or(std::string());
    return p;
  }

  void parts_of(const toml::table& t, const std::string& where, std::uint8_t spoiler, TextCap cap, bool may_link,
                std::vector<KnPart>& out, bool lore = false) {
    if (t.contains("text")) {
      out.push_back(base(t, where, spoiler, cap, lore));
    } else if (lore) {
      (void)inside_at(t, where, cap, true, false);  // an entry's `inside` with no text of its own
      (void)tales_at(t, where, cap, true, false);
      (void)said_at(t, where, cap, true, false);
    }
    if (const toml::array* parts = t["part"].as_array()) {
      std::set<std::string> ids;
      for (std::size_t i = 0; i < parts->size(); ++i) {
        const std::string pat = where + "." + at_index("part", i);
        KnPart p = part(*parts->get(i)->as_table(), pat, spoiler, cap, may_link, lore);
        if (!ids.insert(p.id).second) error(p.line, pat + ".id", "is not unique in its parent");
        out.push_back(std::move(p));
      }
    }
    if (out.size() > kPartsMax) error(line_of(t), where, "holds more than 8 parts, its own text among them");
  }

  // `looks` (Lore's B142): single words in small letters, each once.
  std::vector<std::string> looks_at(const toml::table& t, const std::string& where) {
    std::vector<std::string> looks = strings_at(t, "looks");
    std::set<std::string_view> before;
    for (std::size_t i = 0; i < looks.size(); ++i) {
      const std::string& w = looks[i];
      const std::string at = where + "." + at_index("looks", i);
      const bool letters = std::all_of(w.begin(), w.end(), [](char c) { return c >= 'a' && c <= 'z'; });
      if (!letters || w.size() < 3) error(line_of(t), at, "is not one word of three small letters or more");
      if (!before.insert(w).second) error(line_of(t), at, "stands there twice");
    }
    return looks;
  }

  // `near` (Lore's B140) is for a thing that stands in a land, or for somebody found in one (B167), and says nothing
  // that a topic of its unit says already.
  void near_of(const LoreEntry& e) {
    const auto has = [](const std::vector<std::string>& in, const std::string& w) {
      return std::any_of(in.begin(), in.end(), [&](const std::string& t) { return same_topic(t, w); });
    };
    const auto check = [&](const std::vector<std::string>& near_words, const KnPart* p) {
      const std::string where = p != nullptr ? p->at : e.at;
      const std::size_t line = p != nullptr ? p->line : e.line;
      if (near_words.empty()) return;
      const auto a_land = [](const std::string& s) { return s.starts_with("region:"); };
      const bool found_there = !e.about.empty() && std::any_of(e.subjects.begin(), e.subjects.end(), a_land);
      if (e.category != "places" && !found_there) {
        error(line, where + ".near", "only a place, or a person found in a land, has words of its own land");
      }
      for (std::size_t i = 0; i < near_words.size(); ++i) {
        const std::string& w = near_words[i];
        if (has(e.topics, w) || (p != nullptr && (has(p->topics, w) || has(e.at_hand, w)))) {
          error(line, where + "." + at_index("near", i), "is a search word of its unit already");
        }
      }
    };
    check(e.at_hand, nullptr);
    for (const KnPart& p : e.parts) check(p.at_hand, &p);
  }
};

void read_lore_file(const ContentFile& f, const LorePath& at, Errors& errors, KnowledgeFiles& out) {
  const std::size_t before = errors.count();
  const auto t = parse(f, kContentFileMaxBytes, errors);
  if (!t) return;
  Checker(f.path, errors).check(*t, kLoreFileSpec, "");
  if (errors.count() != before) return;
  Reader r{f.path, errors};
  const toml::array& entries = *(*t)["entry"].as_array();
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const toml::table& et = *entries.get(i)->as_table();
    const std::string where = at_index("entry", i);
    LoreEntry e;
    e.id = et["id"].value_or(std::string());
    e.file = f.path;
    e.category = at.category;
    e.subcategory = at.subcategory;
    e.when = read_when(et);
    e.spoiler = spoiler_at(et, 0);
    e.topics = strings_at(et, "topics");
    e.lexicon = strings_at(et, "lexicon");
    e.see = strings_at(et, "see");
    e.src = strings_at(et, "src");
    if (const toml::array* ids = et["ids"].as_array()) {
      for (const toml::node& n : *ids) e.ids.push_back(n.value_or(std::int64_t{0}));
    }
    e.about = et["about"].value_or(std::string());
    e.known_to = r.audience_at(et, where);
    e.subjects = r.subjects_at(et, where);
    e.dlc = et["content"].value_or(std::string("base")) == "dlc";
    e.by_name = et["by_name"].value_or(false);
    e.drafted = et["drafted"].value_or(std::string());
    e.review = et["review"].value_or(std::string());
    e.line = line_of(et);
    e.at = where;
    e.shipped = f.origin == ContentOrigin::Shipped;
    const std::string prefix = "lore." + at.category + "." + at.subcategory + ".";
    if (e.id.rfind(prefix, 0) != 0 || !is_slug(std::string_view(e.id).substr(prefix.size()), 32)) {
      r.error(e.line, where + ".id", "must be lore.<category>.<subcategory>.<slug>, as its file is named");
    } else {
      e.slug = e.id.substr(prefix.size());
    }
    if (out.entry(e.id) != nullptr) r.error(e.line, where + ".id", "is not unique in the library");
    if (!e.about.empty() && at.category != "figures") r.error(e.line, where + ".about", "only a figures entry tells of a profile");
    if (!e.about.empty() && !is_slug(e.about, 32)) r.error(e.line, where + ".about", "must be a profile's id");
    if (f.origin == ContentOrigin::Shipped && (!et.contains("drafted") || !et.contains("review"))) {
      r.error(e.line, where, "a shipped entry records how it was drafted and its review (PL12)");
    }
    r.parts_of(et, where, e.spoiler, TextCap{0, kKnownTextChars}, false, e.parts, true);
    e.at_hand = strings_at(et, "near");
    r.near_of(e);
    if (std::vector<std::string> looks = r.looks_at(et, where); !looks.empty()) {
      if (et.contains("text")) {
        e.parts.front().looks = std::move(looks);
      } else {
        r.error(e.line, where + ".looks", "go with the entry's own text: a part has its own");
      }
    }
    if (et.contains("called") && !et.contains("text")) {
      r.error(e.line, where + ".called", "is the name in the entry's own text: a part has its own");
    }
    if (et.contains("named") && !et.contains("text")) {
      r.error(e.line, where + ".named", "goes with the entry's own text: a part has its own");
    }
    for (const KnPart& p : e.parts) {
      if (!p.called.empty() && e.about.empty()) r.error(p.line, p.at + ".called", "needs the entry's about");
      if (!p.named.empty() && e.about.empty()) r.error(p.line, p.at + ".named", "needs the entry's about");
      if (!p.named.empty() && !p.called.empty()) {
        r.error(p.line, p.at + ".named", "is for a text that gives no name: `called` says that this one does");
      }
    }
    if (e.parts.empty()) r.error(e.line, where, "needs a text or its parts");
    out.entries.push_back(std::move(e));
  }
}

// A file whose character has [belongs] links no unit by hand: its lore is derived (proposal 0009).
void no_hand_links(const NpcKnowledge& k, Errors& errors) {
  for (const Segment& s : k.segments) {
    const bool links = !s.link.empty() || std::any_of(s.parts.begin(), s.parts.end(), [](const KnPart& p) { return !p.link.empty(); });
    if (links) errors.add(k.file, s.line, s.at + ".link: a file with [belongs] links nothing by hand: its lore is derived (proposal 0009)");
  }
}

// What a character's bio says it knows (NPC §4.5), as segments of its own file, always shown: `knows` one segment open
// at every state, a part a line, and each `knows_when` a segment behind its criterion. A character has no stages, so
// no criterion of its own names one.
void bio_segments(const Persona& p, NpcKnowledge& n, Errors& errors) {
  const CharacterFields& c = *p.character;
  n.bio_file = p.file;
  const auto segment = [&](std::string id, std::string at, std::size_t line) {
    Segment s;
    s.id = std::move(id);
    s.at = std::move(at);
    s.line = line;
    s.bio = true;
    s.mode = UnitMode::Always;
    s.certainty = Certainty::Fact;
    s.lexicon = c.lexicon;
    s.when.source = {"true"};
    s.when.line = line;
    if (std::any_of(n.segments.begin(), n.segments.end(), [&](const Segment& x) { return x.id == s.id && !x.bio; })) {
      errors.add(n.file, 0, "segment.id: " + s.id + " is the profile's own (NPC §4.5)");
    }
    return s;
  };
  const auto part = [](std::string id, std::string text, std::string at, std::size_t line, std::uint8_t spoiler) {
    KnPart k;
    k.id = std::move(id);
    k.at = at;
    k.line = line;
    k.spoiler = spoiler;
    k.when.source = {"true"};
    k.when.line = line;
    KnVersion v;
    v.text = std::move(text);
    v.at = std::move(at);
    v.line = line;
    v.spoiler = spoiler;
    v.when = k.when;
    k.versions.push_back(std::move(v));
    return k;
  };
  if (!c.knows.empty()) {
    Segment s = segment(std::string(kBioKnows), "knows", 0);
    for (std::size_t i = 0; i < c.knows.size(); ++i) {
      s.parts.push_back(part(i == 0 ? "base" : "line_" + std::to_string(i), c.knows[i], at_index("knows", i), 0, 0));
    }
    n.segments.push_back(std::move(s));
  }
  for (std::size_t i = 0; i < c.knows_when.size(); ++i) {
    const KnowsWhen& k = c.knows_when[i];
    const std::string at = at_index("knows_when", i);
    Segment s = segment(std::string(kBioKnowsWhen) + std::to_string(i), at, k.line);
    s.when.source = {k.when};
    s.when.given = true;
    s.spoiler = k.spoiler;
    s.lexicon.insert(s.lexicon.end(), k.lexicon.begin(), k.lexicon.end());
    s.parts.push_back(part("base", k.text, at, k.line, k.spoiler));
    for (const std::string_view atom : {std::string_view("during("), std::string_view("since(")}) {
      if (k.when.find(atom) != std::string::npos) {
        errors.add(p.file, k.line, at + ".when: a character has no stages, so neither during() nor since()");
      }
    }
    n.segments.push_back(std::move(s));
  }
}

void read_npc_file(const ContentFile& f, const std::string& stem, Errors& errors, KnowledgeFiles& out) {
  const std::size_t before = errors.count();
  const auto t = parse(f, kNpcKnowledgeMaxBytes, errors);
  if (!t) return;
  Checker(f.path, errors).check(*t, kNpcFileSpec, "");
  if (errors.count() != before) return;
  Reader r{f.path, errors};
  NpcKnowledge k;
  k.npc = (*t)["npc"].value_or(std::string());
  k.file = f.path;
  if (k.npc != stem || !is_slug(k.npc, 32)) r.error(line_of(*t->get("npc")), "npc", "must be the file's name, a profile's id");
  k.drafted = (*t)["drafted"].value_or(std::string());
  k.review = (*t)["review"].value_or(std::string());
  if (f.origin == ContentOrigin::Shipped && (!t->contains("drafted") || !t->contains("review"))) {
    r.error(0, "npc", "a shipped knowledge file records how it was drafted and its review (PL12)");
  }
  std::set<std::string> ids;
  if (const toml::array* segments = (*t)["segment"].as_array()) {
    for (std::size_t i = 0; i < segments->size(); ++i) {
      const toml::table& st = *segments->get(i)->as_table();
      const std::string where = at_index("segment", i);
      Segment s;
      s.id = st["id"].value_or(std::string());
      s.when = read_when(st);
      s.block = enum_of<UnitBlock>(st["block"].value_or(std::string("known")), kBlockNames, UnitBlock::Known);
      s.mode = enum_of<UnitMode>(st["mode"].value_or(std::string("topic")), kModeNames, UnitMode::Topic);
      if (const auto c = st["certainty"].value<std::string>()) s.certainty = enum_of<Certainty>(*c, kCertaintyNames, Certainty::Rumour);
      s.spoiler = spoiler_at(st, 0);
      s.topics = strings_at(st, "topics");
      s.wares = strings_at(st, "wares");
      for (const std::string& ware : s.wares) {
        if (std::find(s.topics.begin(), s.topics.end(), ware) == s.topics.end()) continue;
        r.error(s.line, where + ".wares", "a word of it is a search word of its unit already");
      }
      s.lexicon = strings_at(st, "lexicon");
      s.priority = static_cast<std::uint8_t>(st["priority"].value_or(std::int64_t{50}));
      s.ephemeral = st["ephemeral"].value_or(false);
      s.link = strings_at(st, "link");
      s.over = strings_at(st, "over");
      s.line = line_of(st);
      s.at = where;
      if (!is_slug(s.id, 32)) r.error(s.line, where + ".id", "must be a slug of at most 32 characters");
      if (!ids.insert(s.id).second) r.error(s.line, where + ".id", "is not unique in its file");
      if (!s.over.empty() && (s.parts.empty() || s.parts.front().id != "base") && !st.contains("text")) {
        r.error(s.line, where + ".over", "a stand-in needs its own text");
      }
      const auto only = [&](const char* key, const char* whose) {
        if (st.contains(key)) errors.add(f.path, line_of(*st.get(key)), where + "." + key + ": " + whose);
      };
      const TextCap cap = s.block == UnitBlock::Known  ? TextCap{0, kKnownTextChars}
                          : s.block == UnitBlock::Self ? TextCap{kSelfWordsMax, 0}
                                                       : TextCap{kNewsWords, kNewsChars};
      if (s.block != UnitBlock::News) {
        for (const char* key : {"news", "from", "basis", "evidence", "by"}) only(key, "a news segment's only");
        r.parts_of(st, where, s.spoiler, cap, s.block == UnitBlock::Known, s.parts);
      }
      switch (s.block) {
        case UnitBlock::Known: {
          if (!s.certainty) r.error(s.line, where + ".certainty", "a known segment needs one");
          bool links = !s.link.empty();
          for (const KnPart& p : s.parts) links = links || !p.link.empty();
          if (s.parts.empty() && !links) r.error(s.line, where, "needs a text, its parts or a link");
          if (s.mode == UnitMode::Asked && links) r.error(s.line, where + ".link", "a unit about its speaker has its own text");
          // A unit chosen by topic needs its topics (MEM §5.1); a linked unit has the library's.
          for (const KnPart& p : s.parts) {
            const bool own_text = !p.versions.empty();
            if (own_text && s.mode == UnitMode::Topic && s.topics.size() + p.topics.size() < 2) {
              r.error(p.line, where + ".topics", "a unit chosen by topic needs at least 2 topics");
            }
          }
          break;
        }
        case UnitBlock::Self:
          for (const char* key : {"mode", "certainty", "topics", "wares", "priority", "link"}) {
            only(key, "a known segment's only");
          }
          if (s.parts.empty()) r.error(s.line, where, "needs a text or its parts");
          break;
        case UnitBlock::News: {
          for (const char* key : {"mode", "topics", "wares", "priority", "ephemeral", "link"}) {
            only(key, "a known segment's only");
          }
          only("over", "a known or a self segment's only");
          if (st.contains("part")) errors.add(f.path, line_of(*st.get("part")), where + ".part: a news segment holds one line and no parts");
          NewsRef n;
          n.item = st["news"].value_or(std::string());
          n.from = st["from"].value_or(std::string());
          n.played = st["basis"].value_or(std::string("flag")) == "played";
          n.evidence = !strings_at(st, "evidence").empty();
          n.own = st["by"].value_or(std::string("tie")) == "own";
          const bool world = n.item.rfind("w:", 0) == 0 && is_slug(std::string_view(n.item).substr(2), 32);
          const bool track = n.item.rfind("q:", 0) == 0 && is_slug(std::string_view(n.item).substr(2), 32);
          if (!st.contains("news")) {
            r.error(s.line, where + ".news", "a news segment names its item");
          } else if (!world && !track) {
            r.error(s.line, where + ".news", "must be w:<world stage> or q:<track>");
          }
          if (track && !s.certainty) r.error(s.line, where + ".certainty", "a track's news needs one");
          if (track && st.contains("text")) r.error(s.line, where + ".text", "only a world stage's news has its own line");
          if (world && !n.from.empty()) r.error(s.line, where + ".from", "a track's news only");
          if (n.own && !world) r.error(s.line, where + ".by", "own is for a world stage");
          if (n.own && s.certainty) r.error(s.line, where + ".certainty", "what is its own is held as fact, and takes none");
          if (st.contains("text")) s.parts.push_back(r.base(st, where, s.spoiler, cap));
          s.news = std::move(n);
          break;
        }
      }
      k.segments.push_back(std::move(s));
    }
  }
  // Proposal 0009 §2.1: what the character is, here for a character with no persona file (a persona's is in its
  // persona file, and read_knowledge_files gives it to this file). With it, the file's lore is derived and it links
  // none by hand.
  if (const toml::table* bt = (*t)["belongs"].as_table()) {
    k.belongs = read_belongs(*bt, f.path, errors);
    no_hand_links(k, errors);
  }
  out.npcs.push_back(std::move(k));
}

// knowledge/audience.toml: the kinds a profile and an audience may name, and which regions lie beside which.
void read_audience_file(const ContentFile& f, std::span<const std::string> regions, Errors& errors, KnowledgeFiles& out) {
  const std::size_t before = errors.count();
  const auto t = parse(f, kContentFileMaxBytes, errors);
  if (!t) return;
  Checker(f.path, errors).check(*t, kAudienceFileSpec, "");
  if (errors.count() != before) return;
  out.kinds = strings_at(*t, "kinds");
  for (std::size_t i = 0; i < out.kinds.size(); ++i) {
    const bool twice = std::find(out.kinds.begin(), out.kinds.begin() + static_cast<std::ptrdiff_t>(i), out.kinds[i]) !=
                       out.kinds.begin() + static_cast<std::ptrdiff_t>(i);
    if (!is_slug(out.kinds[i], 32) || twice) errors.add(f.path, 0, "kinds[" + std::to_string(i) + "]: a slug, named once");
  }
  const auto known = [&](const std::string& key) { return regions.empty() || std::find(regions.begin(), regions.end(), key) != regions.end(); };
  if (const toml::array* rows = (*t)["near"].as_array()) {
    for (std::size_t i = 0; i < rows->size(); ++i) {
      const toml::table& row = *rows->get(i)->as_table();
      const std::string at = at_index("near", i);
      std::string key = row["region"].value_or(std::string());
      std::vector<std::string> to = strings_at(row, "to");
      if (!known(key)) errors.add(f.path, line_of(row), at + ".region: names no region of regions.toml");
      for (const std::string& n : to) {
        if (!known(n) || n == key) errors.add(f.path, line_of(row), at + ".to: names no other region of regions.toml");
      }
      const bool twice = std::any_of(out.neighbours.begin(), out.neighbours.end(),
                                     [&](const auto& n) { return n.first == key; });
      if (twice) errors.add(f.path, line_of(row), at + ".region: is named twice");
      out.neighbours.emplace_back(std::move(key), std::move(to));
    }
  }
}

// knowledge/bosses.toml: each bar's name id once; that its boss is one of the catalogue's is Knowledge's to check.
void read_bars_file(const ContentFile& f, Errors& errors, KnowledgeFiles& out) {
  const std::size_t before = errors.count();
  const auto t = parse(f, kContentFileMaxBytes, errors);
  if (!t) return;
  Checker(f.path, errors).check(*t, kBossBarsSpec, "");
  if (errors.count() != before) return;
  const toml::array* rows = (*t)["bar"].as_array();
  if (rows == nullptr) return;
  for (std::size_t i = 0; i < rows->size(); ++i) {
    const toml::table& row = *rows->get(i)->as_table();
    const auto id = static_cast<std::int32_t>(row["name_id"].value_or(std::int64_t{0}));
    const bool twice = std::any_of(out.bars.begin(), out.bars.end(), [&](const auto& b) { return b.first == id; });
    if (twice) errors.add(f.path, line_of(row), at_index("bar", i) + ".name_id: is named twice");
    out.bars.emplace_back(id, row["boss"].value_or(std::string()));
  }
}

// knowledge/floors.toml: a level at most once, a region's gate at most once and either a when or open; that the
// flags are the catalogue's and the regions regions.toml's is Knowledge's to check.
void read_floors_file(const ContentFile& f, Errors& errors, KnowledgeFiles& out) {
  const std::size_t before = errors.count();
  const auto t = parse(f, kContentFileMaxBytes, errors);
  if (!t) return;
  Checker(f.path, errors).check(*t, kFloorsSpec, "");
  if (errors.count() != before) return;
  const toml::array* rows = (*t)["floor"].as_array();
  for (std::size_t i = 0; rows != nullptr && i < rows->size(); ++i) {
    const toml::table& row = *rows->get(i)->as_table();
    KnowledgeFiles::Floor floor;
    floor.spoiler = static_cast<std::uint8_t>(row["spoiler"].value_or(std::int64_t{2}));
    floor.runes = static_cast<std::uint32_t>(row["runes"].value_or(std::int64_t{0}));
    if (const toml::array* flags = row["flags"].as_array()) {
      for (const toml::node& n : *flags) floor.flags.push_back(n.value_or(std::string()));
    }
    floor.event_opens = row["event_opens"].value_or(false);
    floor.line = line_of(row);
    const bool twice = std::any_of(out.floors.begin(), out.floors.end(), [&](const auto& g) { return g.spoiler == floor.spoiler; });
    if (twice) errors.add(f.path, floor.line, at_index("floor", i) + ".spoiler: is named twice");
    out.floors.push_back(std::move(floor));
  }
  if (const toml::array* gates = (*t)["gate"].as_array()) {
    for (std::size_t i = 0; i < gates->size(); ++i) {
      const toml::table& row = *gates->get(i)->as_table();
      KnowledgeFiles::Gate gate;
      gate.region = row["region"].value_or(std::string());
      gate.when = row["when"].value_or(std::string());
      gate.open = row["open"].value_or(false);
      gate.line = line_of(row);
      if (gate.open == !gate.when.empty()) {
        errors.add(f.path, gate.line, at_index("gate", i) + ": gives a when or open = true, one of the two");
      }
      const bool twice = std::any_of(out.gates.begin(), out.gates.end(), [&](const auto& g) { return g.region == gate.region; });
      if (twice) errors.add(f.path, gate.line, at_index("gate", i) + ".region: is named twice");
      out.gates.push_back(std::move(gate));
    }
  }
}

// knowledge/foes.toml: each key a word and once; a persona's foe takes its title and faced line from the stage it names,
// any other gives both; two entries that share a bar's id each name a different region. That a boss is the catalogue's,
// a region regions.toml's and a stage the persona's is Knowledge's to check.
void read_foes_file(const ContentFile& f, Errors& errors, KnowledgeFiles& out) {
  const std::size_t before = errors.count();
  const auto t = parse(f, kContentFileMaxBytes, errors);
  if (!t) return;
  Checker(f.path, errors).check(*t, kFoesSpec, "");
  if (errors.count() != before) return;
  out.has_foes = true;
  out.foes_drafted = (*t)["drafted"].value_or(std::string());
  out.foes_review = (*t)["review"].value_or(std::string());
  const toml::array* rows = (*t)["foe"].as_array();
  for (std::size_t i = 0; rows != nullptr && i < rows->size(); ++i) {
    const toml::table& row = *rows->get(i)->as_table();
    const std::string at = at_index("foe", i);
    KnowledgeFiles::Foe foe;
    foe.key = row["key"].value_or(std::string());
    if (const toml::array* bars = row["bars"].as_array()) {
      for (const toml::node& n : *bars) foe.bars.push_back(static_cast<std::int32_t>(n.value_or(std::int64_t{0})));
    }
    foe.boss = row["boss"].value_or(std::string());
    foe.region = row["region"].value_or(std::string());
    if (const toml::array* g = row["ground"].as_array()) {
      for (const toml::node& n : *g) foe.ground.push_back(n.value_or(std::string()));
    }
    foe.persona = row["persona"].value_or(std::string());
    foe.stage = row["stage"].value_or(std::string());
    foe.title = row["title"].value_or(std::string());
    foe.faced = row["faced"].value_or(std::string());
    foe.felled = row["felled"].value_or(std::string());
    if (const toml::array* lx = row["lexicon"].as_array()) {
      for (const toml::node& n : *lx) foe.lexicon.push_back(n.value_or(std::string()));
    }
    foe.line = line_of(row);
    if (!is_slug(foe.key, 40)) errors.add(f.path, foe.line, at + ".key: is one word of a to z, 0 to 9 and _");
    if (std::any_of(out.foes.begin(), out.foes.end(), [&](const KnowledgeFiles::Foe& o) { return o.key == foe.key; })) {
      errors.add(f.path, foe.line, at + ".key: is named twice");
    }
    if (foe.persona.empty() != foe.stage.empty()) {
      errors.add(f.path, foe.line, at + ": gives a persona and its stage, or neither");
    }
    if (!foe.persona.empty() && (!foe.title.empty() || !foe.faced.empty())) {
      errors.add(f.path, foe.line, at + ": a persona's foe takes its title and faced line from its stage, so gives neither");
    }
    if (foe.persona.empty() && (foe.title.empty() || foe.faced.empty())) {
      errors.add(f.path, foe.line, at + ": gives a title and a faced line, or a persona and its stage");
    }
    for (std::size_t b = 0; b < foe.bars.size(); ++b) {
      if (std::find(foe.bars.begin(), foe.bars.begin() + static_cast<std::ptrdiff_t>(b), foe.bars[b]) !=
          foe.bars.begin() + static_cast<std::ptrdiff_t>(b)) {
        errors.add(f.path, foe.line, at + ".bars[" + std::to_string(b) + "]: is named twice");
      }
    }
    for (std::size_t b = 0; b < foe.lexicon.size(); ++b) {
      if (foe.lexicon[b].empty() || foe.lexicon[b].find(' ') != std::string::npos) {
        errors.add(f.path, foe.line, at + ".lexicon[" + std::to_string(b) + "]: is one word");
      }
    }
    out.foes.push_back(std::move(foe));
  }
  // Two entries that share a bar's id: each names its region, and not the same one.
  for (std::size_t i = 0; i < out.foes.size(); ++i) {
    for (std::size_t j = i + 1; j < out.foes.size(); ++j) {
      const KnowledgeFiles::Foe& a = out.foes[i];
      const KnowledgeFiles::Foe& b = out.foes[j];
      const bool shared = std::any_of(a.bars.begin(), a.bars.end(), [&](std::int32_t id) {
        return std::find(b.bars.begin(), b.bars.end(), id) != b.bars.end();
      });
      if (shared && (a.region.empty() || b.region.empty() || a.region == b.region)) {
        errors.add(f.path, b.line, at_index("foe", j) + ".region: shares a bar's id with foe[" + std::to_string(i) +
                                       "], so each names a different region");
      }
      if (!a.boss.empty() && a.boss == b.boss) {
        errors.add(f.path, b.line, at_index("foe", j) + ".boss: is foe[" + std::to_string(i) + "]'s already");
      }
    }
  }
}

// A reference resolves to an entry, or to one of its parts.
bool resolves(const KnowledgeFiles& files, std::string_view ref) {
  const auto r = parse_lore_ref(ref);
  if (!r) return false;
  const LoreEntry* e = files.entry(r->entry);
  return e != nullptr && (r->part.empty() || e->part(r->part) != nullptr);
}

}  // namespace

std::vector<std::string> unit_subjects(const LoreEntry& entry, const KnPart& part) {
  std::vector<std::string> out;
  out.push_back(entry.id);
  if (entry.category == "places") out.push_back("region:" + entry.subcategory);
  if (!entry.about.empty()) out.push_back("npc:" + entry.about);
  out.insert(out.end(), entry.subjects.begin(), entry.subjects.end());
  out.insert(out.end(), part.subjects.begin(), part.subjects.end());
  return out;
}

const char* to_string(UnitBlock v) noexcept {
  const auto i = static_cast<std::size_t>(v);
  return i < kBlockNames.size() ? kBlockNames[i].data() : "known";
}
const char* to_string(UnitMode v) noexcept {
  const auto i = static_cast<std::size_t>(v);
  return i < kModeNames.size() ? kModeNames[i].data() : "topic";
}

const KnPart* LoreEntry::part(std::string_view id) const noexcept {
  for (const KnPart& p : parts) {
    if (p.id == id) return &p;
  }
  return nullptr;
}

const LoreEntry* KnowledgeFiles::entry(std::string_view id) const noexcept {
  for (const LoreEntry& e : entries) {
    if (e.id == id) return &e;
  }
  return nullptr;
}

const NpcKnowledge* KnowledgeFiles::npc(std::string_view id) const noexcept {
  for (const NpcKnowledge& n : npcs) {
    if (n.npc == id) return &n;
  }
  return nullptr;
}

std::optional<Audience> parse_audience(std::string_view selector) {
  Audience a;
  if (const std::size_t tilde = selector.rfind('~'); tilde != std::string_view::npos) {
    const std::string_view c = selector.substr(tilde + 1);
    if (c == "rumour") a.certainty = Certainty::Rumour;
    else if (c == "belief") a.certainty = Certainty::Belief;
    else if (c != "fact") return std::nullopt;
    selector = selector.substr(0, tilde);
  }
  if (selector == "all") return a;
  if (selector == "heard") {
    if (a.certainty != Certainty::Fact) return std::nullopt;
    a.certainty = Certainty::Rumour;
    return a;
  }
  const std::size_t colon = selector.find(':');
  if (colon == std::string_view::npos) return std::nullopt;
  const std::string_view head = selector.substr(0, colon);
  std::string_view rest = selector.substr(colon + 1);
  if (head == "kind") a.who = Audience::Who::Kind;
  else if (head == "race") a.who = Audience::Who::Race;
  else if (head == "faction") a.who = Audience::Who::Faction;
  else if (head == "home") a.who = Audience::Who::Home;
  else if (head == "tie") a.who = Audience::Who::Tie;
  else return std::nullopt;
  if (a.who == Audience::Who::Tie) {
    if (const std::size_t slash = rest.find('/'); slash != std::string_view::npos) {
      a.as = std::string(rest.substr(slash + 1));
      rest = rest.substr(0, slash);
      if (!is_slug(a.as, 32)) return std::nullopt;
    }
    const auto ref = parse_lore_ref(rest);
    if (!ref || !ref->part.empty()) return std::nullopt;
  } else if (!is_slug(rest, 32)) {
    return std::nullopt;
  }
  a.word = std::string(rest);
  return a;
}

std::string_view subject_head(std::string_view key) {
  const std::size_t colon = key.find(':');
  if (colon == std::string_view::npos) return {};
  const std::string_view head = key.substr(0, colon);
  if (head != "npc" && head != "region" && head != "boss" && head != "w" && head != "q") return {};
  return is_slug(key.substr(colon + 1), 48) ? head : std::string_view();
}

std::string to_string(const Audience& a) {
  switch (a.who) {
    case Audience::Who::All: return "all";
    case Audience::Who::Kind: return "kind:" + a.word;
    case Audience::Who::Race: return "race:" + a.word;
    case Audience::Who::Faction: return "faction:" + a.word;
    case Audience::Who::Home: return "home:" + a.word;
    case Audience::Who::Tie: return "tie:" + a.word + (a.as.empty() ? std::string() : "/" + a.as);
  }
  return {};
}

std::optional<LoreRef> parse_lore_ref(std::string_view ref) {
  LoreRef out;
  const std::size_t hash = ref.find('#');
  const std::string_view entry = ref.substr(0, hash);
  if (hash != std::string_view::npos) {
    out.part = std::string(ref.substr(hash + 1));
    if (!is_slug(out.part, 32)) return std::nullopt;
  }
  // lore.<category>.<subcategory>.<slug>: four slugs, the first "lore".
  std::size_t start = 0;
  std::size_t fields = 0;
  while (start <= entry.size()) {
    const std::size_t dot = entry.find('.', start);
    const std::string_view field = entry.substr(start, dot == std::string_view::npos ? std::string_view::npos : dot - start);
    if (!is_slug(field, 32)) return std::nullopt;
    if (fields == 0 && field != "lore") return std::nullopt;
    ++fields;
    if (dot == std::string_view::npos) break;
    start = dot + 1;
  }
  if (fields != 4) return std::nullopt;
  out.entry = std::string(entry);
  return out;
}

KnowledgeFiles read_knowledge_files(const ContentPack& pack, std::span<const std::string> regions,
                                    std::span<const std::string> off, Errors& errors) {
  KnowledgeFiles out;
  std::vector<const ContentFile*> lore, npcs;
  for (const ContentFile& f : pack.others) {
    if (f.path == kAudienceFile) read_audience_file(f, regions, errors, out);
    if (f.path == kBossBarsFile) read_bars_file(f, errors, out);
    if (f.path == kFloorsFile) read_floors_file(f, errors, out);
    if (f.path == kFoesFile) read_foes_file(f, errors, out);
    if (f.path.rfind(kLoreDir, 0) == 0) lore.push_back(&f);
    if (f.path.rfind(kNpcKnowledgeDir, 0) == 0) npcs.push_back(&f);
  }
  const auto by_path = [](const ContentFile* a, const ContentFile* b) { return a->path < b->path; };
  std::sort(lore.begin(), lore.end(), by_path);
  std::sort(npcs.begin(), npcs.end(), by_path);

  for (const ContentFile* f : lore) {
    const auto at = lore_path(f->path);
    if (!at || !is_slug(at->category, 32) || !is_slug(at->subcategory, 32)) {
      errors.add(f->path, 0, "a library file is knowledge/lore/<category>/<subcategory>.toml");
      continue;
    }
    if (std::find(std::begin(kLoreCategories), std::end(kLoreCategories), at->category) == std::end(kLoreCategories)) {
      errors.add(f->path, 0, "is in no category of the library (O174)");
      continue;
    }
    if (at->category == "places" && !regions.empty() &&
        std::find(regions.begin(), regions.end(), at->subcategory) == regions.end()) {
      errors.add(f->path, 0, "a place's subcategory is a region of regions.toml");
    }
    read_lore_file(*f, *at, errors, out);
  }
  for (const ContentFile* f : npcs) {
    const std::string_view rest = std::string_view(f->path).substr(kNpcKnowledgeDir.size());
    if (rest.find('/') != std::string_view::npos || rest.size() < 6 || rest.substr(rest.size() - 5) != ".toml") {
      errors.add(f->path, 0, "a personal file is knowledge/npcs/<id>.toml");
      continue;
    }
    const std::string stem(rest.substr(0, rest.size() - 5));
    if (std::find(off.begin(), off.end(), stem) != off.end()) continue;
    read_npc_file(*f, stem, errors, out);
  }
  // Proposal 0009 §2.1: a persona's [belongs] is part of its profile, in its persona file, never in its knowledge file;
  // it is given to that file here, or to one made for it from the persona's own provenance when it has none.
  for (NpcKnowledge& n : out.npcs) {
    if (!n.belongs.given || pack.persona(n.npc) == nullptr) continue;
    errors.add(n.file, n.belongs.line, "belongs: a persona's is part of its profile, in its persona file (proposal 0009)");
    n.belongs = Belongs{};
  }
  const auto file_key = [](const NpcKnowledge& n) { return std::string(kNpcKnowledgeDir) + n.npc + ".toml"; };
  const auto file_for = [&](const Persona& p) -> NpcKnowledge& {
    auto n = std::find_if(out.npcs.begin(), out.npcs.end(), [&](const NpcKnowledge& x) { return x.npc == p.id; });
    if (n == out.npcs.end()) {
      NpcKnowledge made;
      made.npc = p.id;
      made.file = p.file;
      if (p.record.is_object()) {
        made.drafted = p.record.value("drafted", std::string());
        made.review = p.record.value("review", std::string());
      }
      const std::string key = file_key(made);
      n = out.npcs.insert(std::find_if(out.npcs.begin(), out.npcs.end(), [&](const NpcKnowledge& x) { return key < file_key(x); }),
                          std::move(made));
    }
    return *n;
  };
  for (const Persona& p : pack.personas) {
    if (std::find(off.begin(), off.end(), p.id) != off.end()) continue;
    if (p.character && !(p.character->knows.empty() && p.character->knows_when.empty())) {
      bio_segments(p, file_for(p), errors);
    }
    if (!p.belongs.given) continue;
    NpcKnowledge& n = file_for(p);
    n.belongs = p.belongs;
    no_hand_links(n, errors);
  }

  read_book_files(pack, regions, errors, out);

  // References, once every file is read: an entry or a part, never a version (a `#` names a part).
  const char* const kNames = "]: names no entry or part of the library";
  for (const LoreEntry& e : out.entries) {
    for (std::size_t i = 0; i < e.see.size(); ++i) {
      if (!resolves(out, e.see[i])) errors.add(e.file, e.line, e.at + ".see[" + std::to_string(i) + kNames);
    }
  }
  // Proposal 0009: an audience and a [belongs] name kinds of the closed list, regions of regions.toml and, for a tie,
  // an entry of the library. Races and factions are checked where the profiles' tags are known (Knowledge::build).
  const auto kind = [&](const std::string& w) { return std::find(out.kinds.begin(), out.kinds.end(), w) != out.kinds.end(); };
  const auto region = [&](const std::string& w) { return regions.empty() || std::find(regions.begin(), regions.end(), w) != regions.end(); };
  const auto selectors = [&](const std::vector<Audience>& list, const std::string& file, std::size_t line, const std::string& at) {
    for (std::size_t i = 0; i < list.size(); ++i) {
      const Audience& a = list[i];
      const std::string key = at + '.' + std::string("audience[") + std::to_string(i) + "]";
      if (a.who == Audience::Who::Kind && !kind(a.word)) errors.add(file, line, key + ": names no kind of " + std::string(kAudienceFile));
      if (a.who == Audience::Who::Home && !region(a.word)) errors.add(file, line, key + ": names no region of regions.toml");
      if (a.who == Audience::Who::Tie && out.entry(a.word) == nullptr) errors.add(file, line, key + ": names no entry of the library");
    }
  };
  for (const LoreEntry& e : out.entries) {
    selectors(e.known_to, e.file, e.line, e.at);
    for (const KnPart& p : e.parts) selectors(p.known_to, e.file, p.line, p.at);
  }
  for (const NpcKnowledge& n : out.npcs) {
    const Belongs& b = n.belongs;
    for (const std::string& w : b.ground) {
      if (!region(w)) errors.add(b.file, b.line, "belongs.ground: names no region of regions.toml");
    }
    for (const std::string& w : b.been) {
      if (!region(w)) errors.add(b.file, b.line, "belongs.been: names no region of regions.toml");
    }
    // A region known only as told (O203) is none the character knows at first hand. Where `ground` is not given
    // the ground is the persona's home, which the deriver checks (Knowledge::build).
    for (const std::string& w : b.heard) {
      if (!region(w)) errors.add(b.file, b.line, "belongs.heard: names no region of regions.toml");
      const auto in = [&](const std::vector<std::string>& list) { return std::find(list.begin(), list.end(), w) != list.end(); };
      if (in(b.ground) || in(b.been)) {
        errors.add(b.file, b.line, "belongs.heard: `" + w + "` is also its ground or been, which is known at first hand");
      }
    }
    for (const std::string& w : b.kinds) {
      if (!kind(w)) errors.add(b.file, b.line, "belongs.kinds: names no kind of " + std::string(kAudienceFile));
    }
    for (const Belonging& m : b.also) {
      if (!m.kind.empty() && !kind(m.kind)) errors.add(b.file, m.when.line, m.at + ".kind: names no kind of " + std::string(kAudienceFile));
    }
    for (const Belonging& m : b.ties) {
      const LoreEntry* e = parse_lore_ref(m.to) ? out.entry(m.to) : nullptr;
      const bool part = e != nullptr && (m.part.empty() || std::any_of(e->parts.begin(), e->parts.end(), [&](const KnPart& p) { return p.id == m.part; }));
      if (!part) errors.add(b.file, m.when.line, m.at + ".to: names no entry of the library, or no part of it");
    }
  }
  for (const NpcKnowledge& n : out.npcs) {
    for (const Segment& s : n.segments) {
      for (std::size_t i = 0; i < s.link.size(); ++i) {
        if (!resolves(out, s.link[i])) errors.add(n.file, s.line, s.at + ".link[" + std::to_string(i) + kNames);
      }
      for (const KnPart& p : s.parts) {
        for (std::size_t i = 0; i < p.link.size(); ++i) {
          if (!resolves(out, p.link[i])) errors.add(n.file, p.line, p.at + ".link[" + std::to_string(i) + kNames);
        }
      }
      for (std::size_t i = 0; i < s.over.size(); ++i) {
        if (!resolves(out, s.over[i])) errors.add(n.file, s.line, s.at + ".over[" + std::to_string(i) + kNames);
      }
    }
    for (std::size_t i = 0; i < n.belongs.without.size(); ++i) {
      if (!resolves(out, n.belongs.without[i])) errors.add(n.belongs.file, n.belongs.line, "belongs.without[" + std::to_string(i) + kNames);
    }
  }
  return out;
}

std::string told_to(const KnVersion& v, std::string_view npc, std::string_view unit) {
  if (v.tales.empty() && v.said.empty()) return v.text;
  // Through splitmix64: FNV-1a alone keeps the inputs' likeness, and split the characters into a few camps, each of one
  // mind on every line.
  LineRng rng(augur::fnv1a64(unit, augur::fnv1a64(npc)));
  if (!v.said.empty()) {
    const std::size_t drawn = rng.below(v.said.size() + 1);  // the text itself is one of them
    return drawn == 0 ? v.text : v.said[drawn - 1];
  }
  return v.text + ' ' + v.tales[rng.below(v.tales.size())];
}

}  // namespace en::core
