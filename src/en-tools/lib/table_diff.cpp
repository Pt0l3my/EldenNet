#include "table_diff.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <map>
#include <optional>
#include <sstream>
#include <toml.hpp>
#include <utility>

#include "en/proto/toml_check.hpp"

namespace en::tools {
namespace {

struct Value {
  std::string text;
  std::optional<std::int64_t> number;   // a whole number
  std::vector<std::int64_t> numbers;    // a list of whole numbers
  bool lead = false;
};
using Values = std::map<std::string, Value>;

// How a place was found and checked, and the file's own story: no part of what a table says.
constexpr std::array<std::string_view, 5> kHow = {"status", "found_by", "witnesses", "checks", "comment"};
constexpr std::array<std::string_view, 5> kStory = {"schema", "build", "derived_from", "probe_record", "provenance"};
// Numbers written as places and sizes are in the layouts.
constexpr std::array<std::string_view, 9> kHex = {"rva",      "off",       "stride", "copy_size", "step",
                                                  "row_size", "type_mark", "vtables", "object_size"};

template <std::size_t N>
bool one_of(std::string_view key, const std::array<std::string_view, N>& list) {
  return std::find(list.begin(), list.end(), key) != list.end();
}

std::string number_text(std::int64_t v, bool hex) {
  char buf[32];
  if (hex && v >= 0) {
    std::snprintf(buf, sizeof buf, "0x%llX", static_cast<unsigned long long>(v));
  } else {
    std::snprintf(buf, sizeof buf, "%lld", static_cast<long long>(v));
  }
  return buf;
}

Value value_of(const toml::node& n, std::string_view key, bool lead) {
  Value v;
  v.lead = lead;
  const bool hex = one_of(key, kHex);
  if (const auto* i = n.as_integer()) {
    v.number = i->get();
    v.text = number_text(i->get(), hex);
    return v;
  }
  if (const auto* a = n.as_array(); a != nullptr && !a->empty() && a->is_homogeneous<std::int64_t>()) {
    for (const toml::node& x : *a) {
      v.numbers.push_back(x.as_integer()->get());
      v.text += (v.text.empty() ? "[" : ", ") + number_text(v.numbers.back(), hex);
    }
    v.text += "]";
    return v;
  }
  std::ostringstream out;
  n.visit([&](const auto& x) { out << x; });
  v.text = out.str();
  return v;
}

void walk(const toml::table& t, const std::string& at, bool lead, Values& out) {
  if (const auto status = t["status"].value<std::string_view>()) lead = *status == "lead";
  for (auto&& [k, n] : t) {
    const std::string_view key = k.str();
    if (at.empty() ? one_of(key, kStory) : one_of(key, kHow)) continue;
    const std::string here = at.empty() ? std::string(key) : at + "." + std::string(key);
    if (const toml::table* sub = n.as_table()) {
      walk(*sub, here, lead, out);
    } else {
      out.emplace(here, value_of(n, key, lead));
    }
  }
}

proto::Expected<toml::table, std::string> read(std::string_view text, const char* which) {
  if (const auto unsafe = proto::unsafe_for_toml(text, proto::TomlText::Player)) {
    return proto::Unexpected{std::string(which) + ", line " + std::to_string(unsafe->line) +
                             ": refused before it is parsed: " + unsafe->problem};
  }
  toml::parse_result parsed = toml::parse(text);
  if (!parsed) {
    return proto::Unexpected{std::string(which) + ", line " + std::to_string(parsed.error().source().begin.line) +
                             ": not valid TOML: " + std::string(parsed.error().description())};
  }
  return std::move(parsed).table();
}

bool is_place(std::string_view at) { return at.rfind("item.", 0) == 0; }

// How far a place moved: one number to another, or a list whose every number moved as far. Nothing for any other
// change, which is another value and no move.
std::optional<std::int64_t> moved_by(std::string_view at, const Value& was, const Value& is) {
  const std::string_view key = at.substr(at.rfind('.') + 1);
  if (key == "rva" && was.number && is.number) return *is.number - *was.number;
  if (key != "vtables" || was.numbers.empty() || was.numbers.size() != is.numbers.size()) return std::nullopt;
  const std::int64_t by = is.numbers.front() - was.numbers.front();
  for (std::size_t i = 0; i < was.numbers.size(); ++i) {
    if (is.numbers[i] - was.numbers[i] != by) return std::nullopt;
  }
  return by;
}

const char* word(TableDiff::What w) {
  switch (w) {
    case TableDiff::What::Moved: return "moved";
    case TableDiff::What::Changed: return "changed";
    case TableDiff::What::Lost: return "lost";
    case TableDiff::What::Fresh: return "new";
  }
  return "?";
}

std::string count_line(const char* what, const TableDiff::Count& c, bool places) {
  std::string out = "lodestar: " + std::string(what) + ": " + std::to_string(c.same) + " the same";
  if (places) out += ", " + std::to_string(c.moved) + " moved";
  return out + ", " + std::to_string(c.changed) + " changed, " + std::to_string(c.lost) + " lost, " +
         std::to_string(c.fresh) + " new\n";
}

// The lines of a text, without their ends.
std::vector<std::string_view> lines_of(std::string_view text) {
  std::vector<std::string_view> out;
  while (!text.empty()) {
    const std::size_t end = text.find('\n');
    std::string_view line = text.substr(0, end);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    out.push_back(line);
    if (end == std::string_view::npos) break;
    text.remove_prefix(end + 1);
  }
  return out;
}

bool blank_or_comment(std::string_view line) {
  const std::size_t at = line.find_first_not_of(" \t");
  return at == std::string_view::npos || line[at] == '#';
}

// The name between the brackets of a table's own line ("[class.vitals]"); empty for any other line.
std::string_view table_line(std::string_view line) {
  if (line.size() < 3 || line[0] != '[' || line[1] == '[') return {};
  const std::size_t end = line.find(']');
  return end == std::string_view::npos ? std::string_view{} : line.substr(1, end - 1);
}

// Whether any table under `t` is confirmed.
bool any_confirmed(const toml::table& t) {
  if (t["status"].value_or(std::string()) == "confirmed") return true;
  for (auto&& [k, n] : t) {
    if (const toml::table* sub = n.as_table(); sub != nullptr && any_confirmed(*sub)) return true;
  }
  return false;
}

// A line of a file's head: `key = ...`.
bool sets(std::string_view line, std::string_view key) {
  return line.substr(0, key.size()) == key && line.find_first_not_of(" \t", key.size()) == line.find('=');
}

bool from_draft(std::string_view table) { return table == "provenance" || table == "item" || is_place(table); }

}  // namespace

proto::Expected<TableDiff, std::string> diff_tables(std::string_view old_text, std::string_view new_text,
                                                    bool same_build) {
  const auto was = read(old_text, "the old table");
  if (!was) return proto::Unexpected{was.error()};
  const auto is = read(new_text, "the new table");
  if (!is) return proto::Unexpected{is.error()};
  TableDiff d;
  d.old_build = (*was)["build"].value_or(std::string());
  d.new_build = (*is)["build"].value_or(std::string());
  d.draft = d.new_build.empty();
  d.same_build = same_build || (!d.old_build.empty() && d.old_build == d.new_build);
  Values a, b;
  walk(*was, "", false, a);
  walk(*is, "", false, b);
  if (a.empty()) return proto::Unexpected{std::string("the old table holds nothing to compare")};
  if (b.empty()) return proto::Unexpected{std::string("the new table holds nothing to compare")};
  for (auto&& [k, n] : *was) {
    const std::string key(k.str());
    if (!one_of(key, kStory) && !is->contains(key)) d.absent.push_back(key);
  }
  // A draft has places alone, so only they can be compared; a layout is told of each value it lacks.
  const auto left_out = [&](const std::string& at) { return d.draft && !is_place(at); };
  const auto count = [&](const std::string& at, bool lead) -> TableDiff::Count& {
    return is_place(at) ? d.places : lead ? d.leads : d.sure;
  };
  for (const auto& [at, v] : a) {
    if (left_out(at)) continue;
    TableDiff::Count& c = count(at, v.lead);
    const auto now = b.find(at);
    if (now == b.end()) {
      ++c.lost;
      d.rows.push_back({TableDiff::What::Lost, at, v.text, {}, v.lead, 0});
    } else if (now->second.text == v.text) {
      ++c.same;
    } else if (const auto by = is_place(at) ? moved_by(at, v, now->second) : std::nullopt) {
      ++c.moved;
      d.rows.push_back({TableDiff::What::Moved, at, v.text, now->second.text, v.lead, *by});
    } else {
      ++c.changed;
      d.rows.push_back({TableDiff::What::Changed, at, v.text, now->second.text, v.lead, 0});
    }
  }
  for (const auto& [at, v] : b) {
    if (left_out(at) || a.contains(at)) continue;
    ++count(at, v.lead).fresh;
    d.rows.push_back({TableDiff::What::Fresh, at, {}, v.text, v.lead, 0});
  }
  std::stable_sort(d.rows.begin(), d.rows.end(), [](const TableDiff::Row& x, const TableDiff::Row& y) {
    return std::pair(!is_place(x.at), x.at) < std::pair(!is_place(y.at), y.at);
  });
  return d;
}

std::string describe(const TableDiff& d) {
  std::string out = "lodestar: " + (d.old_build.empty() ? std::string("a draft table") : d.old_build) + " against " +
                    (d.new_build.empty() ? std::string("a draft table") : d.new_build) +
                    (d.same_build ? ", as one build: a place that moved is a difference\n" : "\n");
  for (const TableDiff::Row& r : d.rows) {
    out += std::string(word(r.what)) + " " + r.at;
    if (!r.was.empty()) out += " " + r.was;
    if (!r.was.empty() && !r.is.empty()) out += " ->";
    if (!r.is.empty()) out += " " + r.is;
    if (r.what == TableDiff::What::Moved) {
      out += std::string(" (") + (r.by < 0 ? "-" : "+") + number_text(r.by < 0 ? -r.by : r.by, true) + ")";
    } else if (r.lead && !is_place(r.at)) {
      out += " (a lead)";
    }
    out += "\n";
  }
  if (!d.absent.empty()) {
    out += "lodestar: the new table has none of:";
    for (const std::string& a : d.absent) out += " " + a;
    out += d.draft ? "; it is a draft, so its places alone are compared\n" : "\n";
  }
  out += count_line("places", d.places, true);
  if (!d.draft) {
    out += count_line("confirmed values", d.sure, false);
    out += count_line("leads", d.leads, false);
  }
  out += d.same() ? (d.draft ? "lodestar: every place is found\n" : "lodestar: the same in everything confirmed\n")
                  : "lodestar: not the same: read the rows above\n";
  return out;
}

proto::Expected<std::string, std::string> carry_layout(std::string_view old_text, std::string_view draft,
                                                       std::string_view build) {
  const auto was = read(old_text, "the old layout");
  if (!was) return proto::Unexpected{was.error()};
  const auto places = read(draft, "the draft table");
  if (!places) return proto::Unexpected{places.error()};
  const std::string old_build = (*was)["build"].value_or(std::string());
  if (old_build.empty()) return proto::Unexpected{std::string("the old layout names no build")};
  if (!(*places)["item"].is_table() || places->contains("build")) {
    return proto::Unexpected{std::string("the draft table is not one a read round writes: [provenance] and [item.*]")};
  }
  if (build.empty() || build.size() > 40 ||
      build.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-") != std::string_view::npos) {
    return proto::Unexpected{std::string("a build is named as builds.toml names it: 2.7.2.1-jp")};
  }
  if (build == old_build) return proto::Unexpected{std::string("the old layout is this build's already")};

  std::string out = "# The layout of " + std::string(build) + ", carried over from " + old_build +
                    "'s by `eldennet-engine lodestar carry`: the places are\n"
                    "# this build's own, from its read round's draft; everything else is the old build's, and a lead "
                    "until a round of this\n# build has read it.\n";
  std::string waiting;  // comments and blank lines: they belong to what comes after them
  bool begun = false, dropped = false, head = true;
  for (const std::string_view line : lines_of(old_text)) {
    if (blank_or_comment(line)) {
      if (begun) waiting += std::string(line) + "\n";
      continue;
    }
    if (const std::string_view table = table_line(line); !table.empty()) {
      dropped = from_draft(table);
      head = false;
    }
    if (!dropped) {
      out += waiting;
      std::string kept(line);
      if (head && sets(line, "build")) kept = "build = \"" + std::string(build) + "\"";
      if (head && sets(line, "schema")) kept = "schema = 2";  // the places need it
      constexpr std::string_view kSure = "status = \"confirmed\"";
      for (std::size_t at = kept.find(kSure); at != std::string::npos; at = kept.find(kSure, at)) {
        kept.replace(at, kSure.size(), "status = \"lead\"");
      }
      out += kept + "\n";
    }
    waiting.clear();
    begun = true;
  }
  out += "\n" + std::string(draft);
  if (out.back() != '\n') out += "\n";

  // Read back: the new build's, the draft's places, and nothing confirmed.
  const auto made = read(out, "the layout made");
  if (!made) return proto::Unexpected{made.error()};
  if ((*made)["build"].value_or(std::string()) != build || any_confirmed(*made)) {
    return proto::Unexpected{std::string("the old layout writes its build or a status in a way this command does not know")};
  }
  return out;
}

}  // namespace en::tools
