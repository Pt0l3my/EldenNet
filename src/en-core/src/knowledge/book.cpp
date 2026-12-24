// The encyclopedia (proposal 0015; O234): the reader of its records (units_read.hpp) and the book made of the texts that
// are open (knowledge.hpp). Which texts a condition opens is knowledge.cpp's, beside the evaluator.
#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <set>
#include <string>

#include <toml.hpp>

#include "../content/belongs_read.hpp"
#include "en/core/knowledge.hpp"
#include "en/proto/book.hpp"
#include "units_read.hpp"

namespace en::core {

namespace {

using namespace schema;

constexpr std::array<std::string_view, 3> kOpens = {"start", "part", "shut"};
constexpr std::array<std::string_view, 5> kItemLists = {"goods", "weapons", "armour", "talismans", "ashes"};

constexpr std::array<Field, 2> kItem = {required(choice("list", kItemLists)), required(integer("id", 1, 0xFFFFFFFFLL))};
constexpr Spec kItemSpec{kItem};
constexpr std::array<Field, 5> kNote = {required(text("id", 0, 32)), required(text("text", 0, kBookNoteChars)),
                                        integer("spoiler", 0, 3), list("when", 1, kCriteriaMax, 0, 400), table("item", &kItemSpec)};
constexpr Spec kNoteSpec{kNote};
constexpr std::array<Field, 3> kProfile = {required(text("id", 0, 32)), integer("spoiler", 0, 3),
                                           list("when", 1, kCriteriaMax, 0, 400)};
constexpr Spec kProfileSpec{kProfile};
constexpr std::array<Field, 10> kRecord = {
    required(text("id", 0, kBookIdChars)), required(choice("kind", kBookKinds)), required(text("title", 0, kBookTitleChars)),
    required(list("themes", 1, 3, 0, 32)), list("regions", 0, 8, 0, 32),         list("entries", 0, 16, 0, 96),
    list("see", 0, 32, 0, kBookIdChars),   required(choice("opens", kOpens)),    tables("profile", 0, 4, &kProfileSpec),
    tables("note", 0, 8, &kNoteSpec)};
constexpr Spec kRecordSpec{kRecord};
constexpr std::array<Field, 2> kBook = {required(integer("schema", 1, 1)), required(tables("record", 1, 0, &kRecordSpec))};
constexpr Spec kBookSpec{kBook};
constexpr std::array<Field, 2> kThemes = {required(integer("schema", 1, 1)), required(list("themes", 1, 32, 1, 32))};
constexpr Spec kThemesSpec{kThemes};

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return out;
}

std::size_t kind_order(std::string_view kind) {
  return static_cast<std::size_t>(std::find(std::begin(kBookKinds), std::end(kBookKinds), kind) - std::begin(kBookKinds));
}

// What the records of every file have taken so far, by the place of the record that has it.
struct Taken {
  std::map<std::string, std::size_t, std::less<>> ids, titles, used, people;
  std::map<std::string, std::size_t, std::less<>> entries;  // the library's, by id
  std::set<std::uint32_t> numbers;                          // proto::book_number's
  std::vector<std::vector<std::string>> links;              // each record's `see`, as written
};

void read_records(const ContentFile& f, std::string_view kind, std::span<const std::string> regions, Errors& errors,
                  Taken& at, KnowledgeFiles& out) {
  const std::size_t before = errors.count();
  const auto t = parse(f, kContentFileMaxBytes, errors);
  if (!t) return;
  Checker(f.path, errors).check(*t, kBookSpec, "");
  if (errors.count() != before) return;
  const toml::array& rows = *(*t)["record"].as_array();
  for (std::size_t nth = 0; nth < rows.size(); ++nth) {
    const toml::table& row = *rows.get(nth)->as_table();
    const std::size_t i = out.records.size();
    KnowledgeFiles::BookRecord r;
    r.at = "record[" + std::to_string(nth) + "]";
    r.file = f.path;
    r.line = line_of(row);
    const auto fault = [&](const std::string& key, const char* what) { errors.add(f.path, r.line, r.at + key + ": " + what); };
    r.id = row["id"].value_or(std::string());
    r.kind = row["kind"].value_or(std::string());
    r.title = row["title"].value_or(std::string());
    r.themes = strings_at(row, "themes");
    r.regions = strings_at(row, "regions");
    r.opens = row["opens"].value_or(std::string());
    if (r.kind != kind) fault(".kind", "is another file's: a record stands in its kind's own");
    const std::string prefix = r.kind + ".";
    if (r.id.rfind(prefix, 0) != 0 || !is_slug(std::string_view(r.id).substr(prefix.size()), kBookIdChars)) {
      fault(".id", "is its kind, a dot and one word of a to z, 0 to 9 and _");
    }
    if (!at.ids.emplace(r.id, i).second) {
      fault(".id", "is not unique in the book");
    } else if (!at.numbers.insert(proto::book_number(r.id)).second) {
      fault(".id", "has another record's number: choose another word");
    }
    if (r.title.empty()) fault(".title", "is empty");
    if (!at.titles.emplace(lower(r.title), i).second) fault(".title", "is another record's");
    for (std::size_t n = 0; n < r.themes.size(); ++n) {
      if (std::find(out.book_themes.begin(), out.book_themes.end(), r.themes[n]) == out.book_themes.end()) {
        fault(".themes[" + std::to_string(n) + "]", "is none of themes.toml's");
      }
      if (std::find(r.themes.begin(), r.themes.begin() + static_cast<std::ptrdiff_t>(n), r.themes[n]) !=
          r.themes.begin() + static_cast<std::ptrdiff_t>(n)) {
        fault(".themes[" + std::to_string(n) + "]", "stands twice");
      }
    }
    for (std::size_t n = 0; n < r.regions.size(); ++n) {
      if (!regions.empty() && std::find(regions.begin(), regions.end(), r.regions[n]) == regions.end()) {
        fault(".regions[" + std::to_string(n) + "]", "names no region of regions.toml");
      }
    }
    const std::vector<std::string> entries = strings_at(row, "entries");
    for (std::size_t n = 0; n < entries.size(); ++n) {
      const std::string key = ".entries[" + std::to_string(n) + "]";
      const auto e = at.entries.find(entries[n]);
      if (e == at.entries.end()) {
        fault(key, "names no entry of the library");
      } else if (!at.used.emplace(entries[n], i).second) {
        fault(key, "stands in a record already");
      } else {
        r.entries.push_back(e->second);
      }
    }
    if (const toml::array* people = row["profile"].as_array()) {
      for (std::size_t n = 0; n < people->size(); ++n) {
        const toml::table& pt = *people->get(n)->as_table();
        KnowledgeFiles::BookProfile p;
        p.id = pt["id"].value_or(std::string());
        p.spoiler = static_cast<std::uint8_t>(pt["spoiler"].value_or(std::int64_t{0}));
        p.when = read_when(pt);
        p.line = line_of(pt);
        p.at = r.at + ".profile[" + std::to_string(n) + "]";
        if (!is_slug(p.id, 32)) errors.add(f.path, p.line, p.at + ".id: is one word of a to z, 0 to 9 and _");
        if (!at.people.emplace(p.id, i).second) errors.add(f.path, p.line, p.at + ".id: stands in a record already");
        r.profiles.push_back(std::move(p));
      }
    }
    if (const toml::array* notes = row["note"].as_array()) {
      std::set<std::string> ids;
      for (std::size_t n = 0; n < notes->size(); ++n) {
        const toml::table& nt = *notes->get(n)->as_table();
        KnowledgeFiles::BookNote note;
        note.id = nt["id"].value_or(std::string());
        note.text = nt["text"].value_or(std::string());
        note.spoiler = static_cast<std::uint8_t>(nt["spoiler"].value_or(std::int64_t{0}));
        note.when = read_when(nt);
        if (const toml::table* item = nt["item"].as_table()) {
          note.item_list = (*item)["list"].value_or(std::string());
          note.item = static_cast<std::uint32_t>((*item)["id"].value_or(std::int64_t{0}));
        }
        note.line = line_of(nt);
        note.at = r.at + ".note[" + std::to_string(n) + "]";
        if (!is_slug(note.id, 32)) errors.add(f.path, note.line, note.at + ".id: is one word of a to z, 0 to 9 and _");
        if (!ids.insert(note.id).second) errors.add(f.path, note.line, note.at + ".id: is not unique in its record");
        if (note.text.empty()) errors.add(f.path, note.line, note.at + ".text: is empty");
        r.notes.push_back(std::move(note));
      }
    }
    if (entries.empty() && r.profiles.empty() && r.notes.empty()) {
      fault("", "shows nothing: neither a profile, an entry nor a note");
    }
    at.links.push_back(strings_at(row, "see"));
    out.records.push_back(std::move(r));
  }
}

}  // namespace

void read_book_files(const ContentPack& pack, std::span<const std::string> regions, Errors& errors, KnowledgeFiles& out) {
  const std::span<const ContentFile> files = pack.others;
  const std::size_t before = errors.count();
  bool any = false;
  for (const ContentFile& f : files) {
    any = any || f.path.rfind(kBookDir, 0) == 0;
    if (f.path != kBookThemesFile) continue;
    const auto t = parse(f, kContentFileMaxBytes, errors);
    if (!t) return;
    Checker(f.path, errors).check(*t, kThemesSpec, "");
    if (errors.count() != before) return;
    out.book_themes = strings_at(*t, "themes");
  }
  if (!any) return;
  if (out.book_themes.empty()) {
    errors.add(std::string(kBookThemesFile), 0, "themes: missing, and the encyclopedia's records name them");
    return;
  }
  Taken at;
  for (std::size_t i = 0; i < out.entries.size(); ++i) at.entries.emplace(out.entries[i].id, i);
  for (const ContentFile& f : files) {
    if (f.path.rfind(kBookDir, 0) != 0 || f.path == kBookThemesFile) continue;
    std::string_view kind = std::string_view(f.path).substr(kBookDir.size());
    if (kind.ends_with(".toml")) kind.remove_suffix(5);
    if (std::find(std::begin(kBookKinds), std::end(kBookKinds), kind) == std::end(kBookKinds)) {
      errors.add(f.path, 0, "is named for no kind of record");
      continue;
    }
    read_records(f, kind, regions, errors, at, out);
  }
  for (std::size_t i = 0; i < out.records.size(); ++i) {
    KnowledgeFiles::BookRecord& r = out.records[i];
    for (KnowledgeFiles::BookProfile& p : r.profiles) {
      const auto who = std::find_if(pack.personas.begin(), pack.personas.end(), [&](const Persona& x) { return x.id == p.id; });
      if (who != pack.personas.end()) p.text = who->summary_at(0);
    }
    for (std::size_t n = 0; n < at.links[i].size(); ++n) {
      const std::string key = r.at + ".see[" + std::to_string(n) + "]";
      const auto to = at.ids.find(at.links[i][n]);
      if (to == at.ids.end() || to->second == i) {
        errors.add(r.file, r.line, key + ": names no other record");
      } else if (std::find(r.see.begin(), r.see.end(), to->second) != r.see.end()) {
        errors.add(r.file, r.line, key + ": stands twice");
      } else {
        r.see.push_back(to->second);
      }
    }
  }
}

namespace {

// A text's words, from the library, with every tale told of it, a profile or the record's own note.
std::string words_at(const KnowledgeFiles& files, const Knowledge::BookText& t) {
  if (t.profile) return files.records[t.record].profiles[t.version].text;
  if (t.entry == kNoPart) return files.records[t.record].notes[t.version].text;
  const KnVersion& v = files.entries[t.entry].parts[t.part].versions[t.version];
  std::string out = v.text;
  for (const std::string& tale : v.tales) out += ' ' + tale;
  return out;
}

}  // namespace

proto::Book Knowledge::book(std::span<const std::string> open, bool whole) const {
  const std::set<std::string_view> opened(open.begin(), open.end());
  std::vector<proto::BookRecord> made(files_.records.size());
  std::set<std::string, std::less<>> shown;  // the profiles whose own words are among the lines
  for (std::size_t i = 0; i < book_texts_.size();) {
    // One unit's texts: the last of those open is what is true now.
    std::size_t end = i;
    std::optional<std::size_t> now;
    proto::BookRecord& r = made[book_texts_[i].record];
    for (; end < book_texts_.size() && book_texts_[end].unit == book_texts_[i].unit; ++end) {
      const BookText& t = book_texts_[end];
      if (!t.locked || opened.count(t.id) != 0) {
        now = end;
      } else if (whole) {
        r.later.push_back(proto::BookLine{words_at(files_, t), t.told});
      }
    }
    if (now) r.lines.push_back(proto::BookLine{words_at(files_, book_texts_[*now]), book_texts_[*now].told});
    if (now && book_texts_[*now].profile) shown.insert(book_texts_[*now].id);
    i = end;
  }
  const auto here = [&](std::size_t i) { return !made[i].lines.empty() || !made[i].later.empty(); };
  proto::Book out;
  for (std::size_t i = 0; i < made.size(); ++i) {
    if (!here(i)) continue;
    const KnowledgeFiles::BookRecord& from = files_.records[i];
    proto::BookRecord& r = made[i];
    r.id = from.id;
    r.kind = from.kind;
    r.title = from.title;
    r.themes = from.themes;
    for (const std::string& key : from.regions) {
      const auto reg = std::find_if(regions_.begin(), regions_.end(), [&](const Region& g) { return g.key == key; });
      if (reg != regions_.end() && !reg->name.empty()) r.regions.push_back(reg->name);
    }
    for (const std::size_t to : from.see) {
      if (here(to)) r.see.push_back(proto::BookLink{files_.records[to].id, files_.records[to].title});
    }
    for (const std::size_t e : from.entries) {
      if (r.person.empty()) r.person = files_.entries[e].about;
    }
    if (r.person.empty() && !from.profiles.empty()) r.person = from.profiles.front().id;
    r.person_open = !r.person.empty() && (whole || shown.count(r.id + "@" + r.person) != 0);
  }
  for (std::size_t i = 0; i < made.size(); ++i) {
    if (here(i)) out.records.push_back(std::move(made[i]));
  }
  std::stable_sort(out.records.begin(), out.records.end(), [](const proto::BookRecord& a, const proto::BookRecord& b) {
    const std::size_t x = kind_order(a.kind), y = kind_order(b.kind);
    return x != y ? x < y : lower(a.title) < lower(b.title);
  });
  return out;
}

}  // namespace en::core
