// The knowledge files' reader (units.hpp; proposal 0006 §3, §4): schemas, caps, ids and references.
#include "en/core/units.hpp"

#include <algorithm>
#include <array>
#include <set>

#include <toml.hpp>

#include "en/core/knowledge.hpp"  // Certainty
#include "units_read.hpp"

namespace en::core {

namespace {

using namespace schema;

constexpr std::array<std::string_view, 3> kBlockNames = {"known", "self", "news"};
constexpr std::array<std::string_view, 2> kModeNames = {"topic", "always"};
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

constexpr std::array<Field, 4> kVersion = {
    required(list("when", 1, kCriteriaMax, 0, 400)), integer("spoiler", 0, 3), required(text("text")),
    list("lexicon", 0, 8, 0, 32)};
constexpr Spec kVersionSpec{kVersion};

constexpr std::array<Field, 8> kLorePart = {
    required(text("id", 0, 32)),  list("when", 1, kCriteriaMax, 0, 400), integer("spoiler", 0, 3),
    list("topics", 0, 12, 0, 32), list("lexicon", 0, 8, 0, 32),          text("text"),
    boolean("silent"),            tables("version", 1, kVersionsMax, &kVersionSpec)};
constexpr Spec kLorePartSpec{kLorePart};

constexpr std::array<Field, 9> kSegmentPart = {
    required(text("id", 0, 32)),  list("when", 1, kCriteriaMax, 0, 400), integer("spoiler", 0, 3),
    list("topics", 0, 12, 0, 32), list("lexicon", 0, 8, 0, 32),          text("text"),
    boolean("silent"),            tables("version", 1, kVersionsMax, &kVersionSpec),
    list("link", 1, 16, 0, 96)};
constexpr Spec kSegmentPartSpec{kSegmentPart};

constexpr std::array<Field, 15> kEntry = {
    required(text("id", 0, 96)),
    required(list("when", 1, kCriteriaMax, 0, 400)),
    required(integer("spoiler", 0, 3)),
    required(list("topics", 2, 12, 0, 32)),
    list("lexicon", 0, 8, 0, 32),
    list("see", 0, 8, 0, 96),
    list("src", 0, 8, 0, 64),
    integers("ids", 16, 0, 0xFFFFFFFFLL),
    text("about", 0, 32),
    choice("content", kContentNames),
    text("note", 0, 200),
    choice("drafted", kDraftedNames),
    text("review", 0, 64),
    text("text"),
    tables("part", 1, kPartsMax, &kLorePartSpec),
};
constexpr Spec kEntrySpec{kEntry};
constexpr std::array<Field, 2> kLoreFile = {required(integer("schema", 1, 1)), required(tables("entry", 1, 0, &kEntrySpec))};
constexpr Spec kLoreFileSpec{kLoreFile};

constexpr std::array<Field, 19> kSegment = {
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
    text("over", 0, 96),
    tables("part", 1, kPartsMax, &kSegmentPartSpec),
};
constexpr Spec kSegmentSpec{kSegment};
constexpr std::array<Field, 5> kNpcFile = {required(integer("schema", 1, 1)), required(text("npc", 0, 32)),
                                           choice("drafted", kDraftedNames), text("review", 0, 64),
                                           tables("segment", 0, kSegmentsMax, &kSegmentSpec)};
constexpr Spec kNpcFileSpec{kNpcFile};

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

Criteria read_when(const toml::table& t) {
  Criteria c;
  if (const toml::node* n = t.get("when")) {
    c.given = true;
    c.line = line_of(*n);
    c.source = strings_at(t, "when");
  } else {
    c.source = {"true"};
    c.line = line_of(t);
  }
  return c;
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

  void check_text(const toml::table& t, const std::string& where, TextCap cap) {
    const toml::node* n = t.get("text");
    if (n == nullptr) return;
    const std::string s = t["text"].value_or(std::string());
    if (cap.chars != 0 && chars_of(s) > cap.chars) {
      errors.add(file, line_of(*n), where + ".text: is longer than " + std::to_string(cap.chars) + " characters");
    }
    if (cap.words != 0 && words_of(s) > cap.words) {
      errors.add(file, line_of(*n), where + ".text: is longer than " + std::to_string(cap.words) + " words");
    }
  }

  // A part's table: one text or its versions, each level's spoiler at least its parent's.
  KnPart part(const toml::table& t, const std::string& where, std::uint8_t parent_spoiler, TextCap cap, bool may_link) {
    KnPart p;
    p.id = t["id"].value_or(std::string());
    p.when = read_when(t);
    p.spoiler = spoiler_at(t, parent_spoiler);
    p.topics = strings_at(t, "topics");
    p.lexicon = strings_at(t, "lexicon");
    p.silent = t["silent"].value_or(false);
    p.link = strings_at(t, "link");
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
    if (versions != nullptr) {
      p.versioned = true;
      for (std::size_t i = 0; i < versions->size(); ++i) {
        const toml::table& vt = *versions->get(i)->as_table();
        const std::string vat = where + "." + at_index("version", i);
        KnVersion v;
        v.when = read_when(vt);
        v.spoiler = spoiler_at(vt, p.spoiler);
        v.text = vt["text"].value_or(std::string());
        v.lexicon = strings_at(vt, "lexicon");
        v.line = line_of(vt);
        v.at = vat;
        if (v.spoiler < p.spoiler) error(v.line, vat + ".spoiler", "at least its part's");
        check_text(vt, vat, cap);
        p.versions.push_back(std::move(v));
      }
    }
    return p;
  }

  // The parent's own `text`, as its first part.
  KnPart base(const toml::table& t, const std::string& where, std::uint8_t spoiler, TextCap cap) {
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
    v.line = p.line;
    v.at = where;
    p.versions.push_back(std::move(v));
    return p;
  }

  void parts_of(const toml::table& t, const std::string& where, std::uint8_t spoiler, TextCap cap, bool may_link,
                std::vector<KnPart>& out) {
    if (t.contains("text")) out.push_back(base(t, where, spoiler, cap));
    if (const toml::array* parts = t["part"].as_array()) {
      std::set<std::string> ids;
      for (std::size_t i = 0; i < parts->size(); ++i) {
        const std::string pat = where + "." + at_index("part", i);
        KnPart p = part(*parts->get(i)->as_table(), pat, spoiler, cap, may_link);
        if (!ids.insert(p.id).second) error(p.line, pat + ".id", "is not unique in its parent");
        out.push_back(std::move(p));
      }
    }
    if (out.size() > kPartsMax) error(line_of(t), where, "holds more than 8 parts, its own text among them");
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
    e.dlc = et["content"].value_or(std::string("base")) == "dlc";
    e.drafted = et["drafted"].value_or(std::string());
    e.review = et["review"].value_or(std::string());
    e.line = line_of(et);
    e.at = where;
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
    r.parts_of(et, where, e.spoiler, TextCap{0, kKnownTextChars}, false, e.parts);
    if (e.parts.empty()) r.error(e.line, where, "needs a text or its parts");
    out.entries.push_back(std::move(e));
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
      s.lexicon = strings_at(st, "lexicon");
      s.priority = static_cast<std::uint8_t>(st["priority"].value_or(std::int64_t{50}));
      s.ephemeral = st["ephemeral"].value_or(false);
      s.link = strings_at(st, "link");
      s.over = st["over"].value_or(std::string());
      s.line = line_of(st);
      s.at = where;
      if (!is_slug(s.id, 32)) r.error(s.line, where + ".id", "must be a slug of at most 32 characters");
      if (!ids.insert(s.id).second) r.error(s.line, where + ".id", "is not unique in its file");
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
          // A unit chosen by topic needs its topics (MEM §5.1); a linked unit has the library's.
          for (const KnPart& p : s.parts) {
            const bool own_text = !p.versions.empty();
            if (own_text && s.mode == UnitMode::Topic && s.topics.size() + p.topics.size() < 2) {
              r.error(p.line, where + ".topics", "a unit chosen by topic needs at least 2 topics");
            }
          }
          if (!s.over.empty()) {
            const bool has_base = !s.parts.empty() && s.parts.front().id == "base";
            if (!has_base) r.error(s.line, where + ".over", "a stand-in needs its own text");
          }
          break;
        }
        case UnitBlock::Self:
          for (const char* key : {"mode", "certainty", "topics", "priority", "link", "over"}) only(key, "a known segment's only");
          if (s.parts.empty()) r.error(s.line, where, "needs a text or its parts");
          break;
        case UnitBlock::News: {
          for (const char* key : {"mode", "topics", "priority", "ephemeral", "link", "over"}) only(key, "a known segment's only");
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
  out.npcs.push_back(std::move(k));
}

// A reference resolves to an entry, or to one of its parts.
bool resolves(const KnowledgeFiles& files, std::string_view ref) {
  const auto r = parse_lore_ref(ref);
  if (!r) return false;
  const LoreEntry* e = files.entry(r->entry);
  return e != nullptr && (r->part.empty() || e->part(r->part) != nullptr);
}

}  // namespace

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

  // References, once every file is read: an entry or a part, never a version (a `#` names a part).
  const char* const kNames = "]: names no entry or part of the library";
  for (const LoreEntry& e : out.entries) {
    for (std::size_t i = 0; i < e.see.size(); ++i) {
      if (!resolves(out, e.see[i])) errors.add(e.file, e.line, e.at + ".see[" + std::to_string(i) + kNames);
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
      if (!s.over.empty() && !resolves(out, s.over)) errors.add(n.file, s.line, s.at + ".over: names no entry or part of the library");
    }
  }
  return out;
}

}  // namespace en::core
