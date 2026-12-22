// A player's TOML file with a change made and the rest of it kept (toml_keep.hpp).
#include "en/proto/toml_keep.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <sstream>
#include <utility>
#include <vector>

#include "en/proto/toml_check.hpp"

namespace en::proto {

namespace {

// Our files' way of writing: strings in double quotes, no indentation.
constexpr toml::format_flags kFlags = toml::toml_formatter::default_flags &
                                      ~(toml::format_flags::allow_literal_strings | toml::format_flags::indentation);

std::string written(const toml::table& table) {
  std::ostringstream out;
  out << toml::toml_formatter{table, kFlags};
  std::string text = out.str();
  while (!text.empty() && text.back() == '\n') text.pop_back();
  return text;
}

// `key = value` as one line (an array of many values may take several).
std::string line_of(const toml::key& key, const toml::node& value) {
  toml::table one;
  one.insert(key.str(), value);
  if (toml::table* t = one.begin()->second.as_table()) t->is_inline(true);
  return written(one);
}

std::string value_text(const toml::node& value) {
  const std::string line = line_of(toml::key{"k"}, value);
  return line.rfind("k = ", 0) == 0 ? line.substr(4) : std::string();
}

std::string key_text(const toml::key& key) {
  const std::string line = line_of(key, toml::value<bool>{true});
  return line.substr(0, line.size() - std::string_view(" = true").size());
}

bool same(const toml::node& a, const toml::node& b) {
  return toml::node_view<const toml::node>{&a} == toml::node_view<const toml::node>{&b};
}

// An array written as [[tables]], one header each.
bool header_list(const toml::node& n) {
  const toml::array* list = n.as_array();
  if (list == nullptr || list->empty()) return false;
  return std::all_of(list->begin(), list->end(),
                     [](const toml::node& e) { return e.is_table() && !e.as_table()->is_inline(); });
}

bool header_table(const toml::node& n) { return n.is_table() && !n.as_table()->is_inline(); }

// Two entries of a list of tables are one when they have the same `id`, else when they are the same altogether.
bool same_entry(const toml::node& a, const toml::node& b) {
  const toml::table *ta = a.as_table(), *tb = b.as_table();
  if (ta != nullptr && tb != nullptr && ta->get("id") != nullptr && tb->get("id") != nullptr) {
    return same(*ta->get("id"), *tb->get("id"));
  }
  return same(a, b);
}

class Keeper {
 public:
  explicit Keeper(std::string_view before) : text_(before) {
    eol_ = text_.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    if (!text_.empty() && text_.back() != '\n') text_ += eol_;
    lines_.push_back(text_.rfind("\xEF\xBB\xBF", 0) == 0 ? 3 : 0);  // a byte-order mark is no column
    for (std::size_t i = 0; i < text_.size(); ++i) {
      if (text_[i] == '\n') lines_.push_back(i + 1);
    }
  }

  std::optional<std::string> run(const toml::table& before, const toml::table& after) {
    diff(before, after, "");
    if (!ok_) return std::nullopt;
    std::stable_sort(patches_.begin(), patches_.end(), [](const Patch& a, const Patch& b) { return a.from < b.from; });
    std::string out;
    std::size_t at = 0;
    for (const Patch& p : patches_) {
      if (p.from < at) {
        if (p.text.empty() && p.to <= at) continue;  // taken out already, with the table it stood in
        return std::nullopt;
      }
      out.append(text_, at, p.from - at);
      out += p.text;
      at = p.to;
    }
    out.append(text_, at, std::string::npos);
    return out + tail_;
  }

 private:
  struct Patch {
    std::size_t from = 0, to = 0;
    std::string text;
  };

  // toml++ counts lines from 1 and columns from 1 in characters.
  std::size_t offset(const toml::source_position& p) {
    if (p.line == 0 || p.line > lines_.size() || p.column == 0) {
      ok_ = false;
      return 0;
    }
    std::size_t at = lines_[p.line - 1];
    for (std::size_t n = 1; n < p.column && at < text_.size(); ++n) {
      ++at;
      while (at < text_.size() && (static_cast<unsigned char>(text_[at]) & 0xC0U) == 0x80U) ++at;
    }
    return at;
  }
  std::size_t line_start(std::size_t line) {
    if (line == 0 || line > lines_.size()) {
      ok_ = false;
      return 0;
    }
    return lines_[line - 1];
  }
  std::size_t after_line(std::size_t line) { return line < lines_.size() ? lines_[line] : text_.size(); }

  void put(std::size_t from, std::size_t to, std::string text) {
    if (from > to || to > text_.size()) {
      ok_ = false;
      return;
    }
    patches_.push_back(Patch{from, to, std::move(text)});
  }

  void diff(const toml::table& b, const toml::table& a, const std::string& path) {
    for (auto&& [key, had] : b) {
      const toml::node* now = a.get(key.str());
      if (now == nullptr) {
        take_out(key, had);
      } else if (same(had, *now)) {
        continue;
      } else if (header_table(had) && now->is_table()) {
        diff(*had.as_table(), *now->as_table(), joined(path, key));
      } else if (header_list(had) && now->is_array()) {
        diff_list(*had.as_array(), *now->as_array(), joined(path, key));
      } else if (header_table(had) || header_list(had)) {
        ok_ = false;  // a table that becomes a value: no change of ours
      } else {
        put(offset(had.source().begin), offset(had.source().end), value_text(*now));
      }
    }
    for (auto&& [key, now] : a) {
      if (b.get(key.str()) != nullptr) continue;
      if (now.is_table()) {
        append_table(joined(path, key), *now.as_table(), "[", "]");
      } else if (const toml::array* list = now.as_array(); list != nullptr && header_list(now)) {
        for (const toml::node& e : *list) append_table(joined(path, key), *e.as_table(), "[[", "]]");
      } else {
        add(b, key, now);
      }
    }
  }

  void diff_list(const toml::array& b, const toml::array& a, const std::string& path) {
    std::size_t j = 0;
    for (const toml::node& had : b) {
      if (j < a.size() && a[j].is_table() && same_entry(had, a[j])) {
        diff(*had.as_table(), *a[j].as_table(), path);
        ++j;
      } else {
        take_out_table(*had.as_table());
      }
    }
    for (; j < a.size(); ++j) {
      if (!a[j].is_table()) {
        ok_ = false;
        return;
      }
      append_table(path, *a[j].as_table(), "[[", "]]");
    }
  }

  // A new key goes on a line of its own after the last value of its table (written as that one is: `chat.rows = 9` at
  // the file's top is followed by `chat.<key>`), or after the table's header when it has none.
  void add(const toml::table& b, const toml::key& key, const toml::node& value) {
    std::size_t line = 0;
    std::string lead;
    for (auto&& [k, had] : b) {
      if (header_table(had) || header_list(had)) continue;
      if (had.source().end.line < line || k.source().begin.line == 0) continue;
      line = had.source().end.line;
      const std::size_t start = line_start(k.source().begin.line);
      const std::size_t name = offset(k.source().begin);
      lead = name >= start ? text_.substr(start, name - start) : std::string();
    }
    if (line == 0) line = b.source().begin.line;
    const std::size_t at = line == 0 ? lines_.front() : after_line(line);
    std::string text = line_of(key, value);
    if (eol_ != "\n") {
      for (std::size_t i = 0; (i = text.find('\n', i)) != std::string::npos; i += eol_.size()) {
        text.replace(i, 1, eol_);
      }
    }
    put(at, at, lead + text + eol_);
  }

  void take_out(const toml::key& key, const toml::node& had) {
    if (header_table(had)) {
      take_out_table(*had.as_table());
    } else if (header_list(had)) {
      for (const toml::node& e : *had.as_array()) take_out_table(*e.as_table());
    } else {
      put(line_start(key.source().begin.line), after_line(had.source().end.line), {});
    }
  }

  // A table's header line and each of its values' lines, with the blank line before the header, which was there for it.
  void take_out_table(const toml::table& t) {
    const std::size_t line = t.source().begin.line;
    std::size_t from = line_start(line);
    if (!ok_) return;
    if (line >= 2) {
      const std::size_t before = line_start(line - 1);
      if (text_.find_first_not_of(" \t\r", before) == from - 1) from = before;
    }
    put(from, after_line(line), {});
    for (auto&& [key, had] : t) take_out(key, had);
  }

  void append_table(const std::string& path, const toml::table& t, std::string_view open, std::string_view close) {
    const bool values = std::any_of(t.begin(), t.end(), [](const auto& e) {
      return !e.second.is_table() && !header_list(e.second);
    });
    if (values || t.empty() || open.size() == 2) {
      if (!text_.empty() || !tail_.empty()) tail_ += eol_;
      tail_ += std::string(open) + path + std::string(close) + eol_;
      for (auto&& [key, value] : t) {
        if (!value.is_table() && !header_list(value)) tail_ += line_of(key, value) + eol_;
      }
    }
    for (auto&& [key, value] : t) {
      if (value.is_table()) {
        append_table(joined(path, key), *value.as_table(), "[", "]");
      } else if (header_list(value)) {
        for (const toml::node& e : *value.as_array()) append_table(joined(path, key), *e.as_table(), "[[", "]]");
      }
    }
  }

  static std::string joined(const std::string& path, const toml::key& key) {
    return path.empty() ? key_text(key) : path + "." + key_text(key);
  }

  std::string text_, eol_, tail_;
  std::vector<std::size_t> lines_;  // where each line starts
  std::vector<Patch> patches_;
  bool ok_ = true;
};

std::optional<std::string> with_the_rest_kept(std::string_view before, const toml::table& after) {
  if (before.empty() || unsafe_for_toml(before, TomlText::Player)) return std::nullopt;
  const toml::parse_result had = toml::parse(before, std::string_view{"before.toml"});
  if (!had) return std::nullopt;
  std::optional<std::string> made = Keeper(before).run(had.table(), after);
  if (!made || unsafe_for_toml(*made, TomlText::Player)) return std::nullopt;
  const toml::parse_result now = toml::parse(*made, std::string_view{"after.toml"});
  if (!now || !(now.table() == after)) return std::nullopt;
  return made;
}

}  // namespace

std::string toml_whole(const toml::table& table) {
  std::ostringstream out;
  out << table << "\n";
  return out.str();
}

std::string toml_keep(std::string_view before, const toml::table& after, bool* kept) {
  std::optional<std::string> made = with_the_rest_kept(before, after);
  if (kept != nullptr) *kept = made.has_value();
  return made ? std::move(*made) : toml_whole(after);
}

}  // namespace en::proto
