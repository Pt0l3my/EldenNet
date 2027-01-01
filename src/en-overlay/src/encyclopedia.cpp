// SPDX-License-Identifier: MIT
#include "en/overlay/encyclopedia.hpp"

#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <utility>

#include "en/overlay/characters.hpp"

namespace en::overlay {

namespace {

using json = nlohmann::json;

struct KindWords {
  std::string_view kind, words;
};
constexpr std::array<KindWords, 9> kKinds = {{{"place", "Places"},
                                              {"person", "People"},
                                              {"people", "Peoples and orders"},
                                              {"beast", "Beasts"},
                                              {"power", "Powers and faiths"},
                                              {"custom", "Customs"},
                                              {"thing", "Things"},
                                              {"material", "Materials"},
                                              {"event", "Events"}}};

// The page the Characters list is on, and the two prefixes of a shipped profile's row there (characters.hpp).
constexpr std::string_view kPeoplePage = "characters.named";
constexpr std::array<std::string_view, 2> kProfileRows = {"persona.", "character."};

// A name's words, in small letters: "Jar-Bairn" and "Jar Bairn" are one name.
std::vector<std::string> name_words(std::string_view name) {
  std::vector<std::string> out(1);
  for (const char c : name) {
    const bool capital = c >= 'A' && c <= 'Z';
    if (capital || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || static_cast<unsigned char>(c) >= 0x80) {
      out.back() += capital ? static_cast<char>(c - 'A' + 'a') : c;
    } else if (!out.back().empty()) {
      out.emplace_back();
    }
  }
  if (out.back().empty()) out.pop_back();
  return out;
}

std::string upper_first(std::string_view word) {
  std::string out(word);
  if (!out.empty() && out[0] >= 'a' && out[0] <= 'z') out[0] = static_cast<char>(out[0] - 'a' + 'A');
  return out;
}

std::string number_of(std::string_view id) { return std::to_string(proto::book_number(id)); }
std::string key_of(std::uint16_t journey, std::string_view id) { return std::to_string(journey) + "." + number_of(id); }

// Whether a record is in the book as the switch stands.
bool shown(const proto::BookRecord& r, bool whole) { return !r.lines.empty() || (whole && !r.later.empty()); }

}  // namespace

bool says_name(std::string_view name, std::string_view title) {
  const std::vector<std::string> said = name_words(name), asked = name_words(title);
  return !asked.empty() && std::all_of(asked.begin(), asked.end(), [&](const std::string& w) {
    return std::find(said.begin(), said.end(), w) != said.end();
  });
}

namespace {

json paragraph(std::string text) { return json{{"paragraph", json::array({json{{"text", std::move(text)}}})}}; }
json heading(std::string_view words) { return json{{"heading", words}, {"level", 2}}; }

json words_of(const std::vector<std::string>& in) {
  json out = json::array();
  for (const std::string& w : in) out.push_back(upper_first(w));
  return out;
}

// A record's themes and regions in one line, as its row in the list and the foot of its text give them.
std::string marks_of(const proto::BookRecord& r) {
  std::string out;
  for (const std::string& t : r.themes) out += (out.empty() ? "" : ", ") + upper_first(t);
  for (std::size_t i = 0; i < r.regions.size(); ++i) {
    out += (i != 0 ? ", " : out.empty() ? "" : " \xC2\xB7 ") + r.regions[i];
  }
  return out;
}

}  // namespace

namespace {

bool mark(char c) noexcept {  // any ASCII sign but a letter or a digit
  return static_cast<unsigned char>(c) < 0x80 && !(c >= '0' && c <= '9') && !(c >= 'A' && c <= 'Z') && !(c >= 'a' && c <= 'z');
}

// Each word of a text once, at its first place, without the signs around it: "Jar-Bairn" and "Kal\xC3\xA9's" stay whole.
std::string once_each(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  std::set<std::string> said;
  for (std::size_t at = 0; at < text.size();) {
    const std::size_t space = std::min(text.find(' ', at), text.size());
    std::string_view w = text.substr(at, space - at);
    at = space + 1;
    while (!w.empty() && mark(w.front())) w.remove_prefix(1);
    while (!w.empty() && mark(w.back())) w.remove_suffix(1);
    std::string small(w);
    for (char& c : small) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    if (w.empty() || !said.insert(std::move(small)).second) continue;
    if (!out.empty()) out += ' ';
    out += w;
  }
  return out;
}

// The list cut to what a frame holds (kBookListBytes), by the texts that its rows bring for the search.
json fitted(json body) {
  const auto size = [&] { return body.dump(-1, ' ', false, json::error_handler_t::replace).size(); };
  for (std::size_t most = 4096; most >= 16 && size() > kBookListBytes; most /= 2) {
    for (json& row : body["rows"]) {
      std::string& words = row["words"].get_ref<std::string&>();
      if (words.size() <= most) continue;
      const std::size_t end = words.rfind(' ', most);  // never inside a letter of more than one byte
      words.resize(end == words.npos ? 0 : end);
    }
  }
  return body;
}

}  // namespace

std::string_view book_kind_words(std::string_view kind) noexcept {
  for (const KindWords& k : kKinds) {
    if (k.kind == kind) return k.words;
  }
  return {};
}

json book_list_body(const proto::Book& book, std::uint16_t journey, bool whole, bool by_word) {
  json rows = json::array();
  bool later = false;
  for (const proto::BookRecord& r : book.records) {
    if (!shown(r, whole)) continue;
    std::string words;
    for (const proto::BookLine& l : r.lines) {
      if (!words.empty()) words += ' ';
      words += l.text;
    }
    if (by_word) words = once_each(words);
    json row{{"id", key_of(journey, r.id)}, {"title", r.title},     {"kind", book_kind_words(r.kind)},
             {"about", marks_of(r)},        {"themes", words_of(r.themes)}, {"regions", r.regions},
             {"words", std::move(words)}};
    if (r.lines.empty()) {
      row["later"] = "Later";
      later = true;
    }
    rows.push_back(std::move(row));
  }
  // A row's second line is what the record is about: its kind stands over it already, as its heading. The tag is there
  // only with the whole book, on a record all of which is still to come.
  json title{{"id", "title"}, {"label", "Name"}};
  if (later) title["tag"] = "later";
  json columns = json::array({std::move(title), json{{"id", "about"}, {"label", "Themes and regions"}, {"drawer", true}}});
  if (later) columns.push_back(json{{"id", "later"}, {"label", "Later in the story"}, {"drawer", true}});
  return fitted(json{{"columns", std::move(columns)}, {"rows", std::move(rows)}});
}

json book_record_body(const proto::Book& book, std::uint16_t journey, std::string_view number, bool whole,
                      const CharacterFacts* characters) {
  const auto at = std::find_if(book.records.begin(), book.records.end(),
                               [&](const proto::BookRecord& r) { return number_of(r.id) == number; });
  if (at == book.records.end() || !shown(*at, whole)) return json::object();
  json blocks = json::array();
  if (whole) {
    blocks.push_back(json{{"note", json::array({json{{"text", "The whole book is open: it may tell of what your journey "
                                                                "has not come to yet."}}})}});
  }
  for (const proto::BookLine& l : at->lines) {
    if (!l.told) blocks.push_back(paragraph(l.text));
  }
  // Hearsay in words, under a heading of its own: the library holds it as rumour or belief alone.
  if (std::any_of(at->lines.begin(), at->lines.end(), [](const proto::BookLine& l) { return l.told; })) {
    blocks.push_back(heading("What people say"));
    for (const proto::BookLine& l : at->lines) {
      if (l.told) blocks.push_back(paragraph(l.text));
    }
  }
  if (whole && !at->later.empty()) {
    blocks.push_back(heading("Later in the story"));
    for (const proto::BookLine& l : at->later) blocks.push_back(paragraph(l.told ? "People say: " + l.text : l.text));
  }
  if (std::string about = marks_of(*at); !about.empty()) {
    blocks.push_back(json{{"note", json::array({json{{"text", std::move(about)}}})}});
  }
  json links = json::array();
  const auto link = [&](std::string_view text, std::string doc, std::string_view page) {
    json span{{"text", text}, {"doc", std::move(doc)}};
    if (!page.empty()) span["page"] = page;
    links.push_back(json::array({std::move(span)}));
  };
  // The one the record tells of, where the Characters list shows them (G5, G8). That list names people as a first
  // meeting does, often by their look alone; to lead there from their name would say whose look it is (SP5). So only
  // where their own words are open here, or where the list says the same name.
  if (!at->person.empty() && characters != nullptr) {
    for (const ProfileRow& p : characters->rows) {
      const bool theirs = std::any_of(kProfileRows.begin(), kProfileRows.end(), [&](std::string_view prefix) {
        return p.key == std::string(prefix) + at->person;
      });
      if (theirs && (at->person_open || says_name(p.name, at->title))) link(p.name + ", under Characters", p.key, kPeoplePage);
    }
  }
  for (const proto::BookLink& s : at->see) {
    const auto to = std::find_if(book.records.begin(), book.records.end(),
                                 [&](const proto::BookRecord& r) { return r.id == s.id; });
    if (to != book.records.end() && shown(*to, whole)) link(s.title, key_of(journey, s.id), {});
  }
  if (!links.empty()) {
    blocks.push_back(heading("See also"));
    blocks.push_back(json{{"list", std::move(links)}, {"ordered", false}});
  }
  return json{{"title", at->title}, {"blocks", std::move(blocks)}};
}

}  // namespace en::overlay
