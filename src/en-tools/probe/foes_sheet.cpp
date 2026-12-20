// The contact sheet's page (foes_sheet.hpp; K289).
#include "foes_sheet.hpp"

#include <algorithm>
#include <cstdio>
#include <optional>
#include <set>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/proto/watch.hpp"

namespace en::tools {
namespace {
namespace w = proto::watch;
using nlohmann::json;

// The only way text reaches the page. Our labels and the names that passed the rule hold none of these five; they
// are escaped all the same.
void esc(std::string& out, std::string_view text) {
  for (const char c : text) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&#39;"; break;
      default: out += c;
    }
  }
}

void num(std::string& out, std::uint64_t n) { out += std::to_string(n); }

// A whole number that is not negative, or nothing: the report's numbers are all of that kind.
std::optional<std::uint64_t> whole(const json& v) {
  if (v.is_number_unsigned()) return v.get<std::uint64_t>();
  if (v.is_number_integer() && v.get<std::int64_t>() >= 0) return static_cast<std::uint64_t>(v.get<std::int64_t>());
  return std::nullopt;
}

std::optional<std::uint64_t> number(const json& o, const char* key) {
  if (!o.is_object()) return std::nullopt;
  const auto it = o.find(key);
  return it == o.end() ? std::nullopt : whole(*it);
}

// A row's kind by its label in the report: one of our own labels, or no kind.
std::uint32_t kind_of(const json& row) {
  const auto it = row.find("moment");
  if (it == row.end() || !it->is_string()) return w::kMomentNone;
  const std::string& label = it->get_ref<const std::string&>();
  for (std::uint32_t kind = 1; kind < w::kMomentKinds; ++kind) {
    if (label == w::moment_label(kind)) return kind;
  }
  return w::kMomentNone;
}

// 83,456 ms as "1:23.456".
void clock_of(std::string& out, std::uint64_t ms) {
  char text[48];
  std::snprintf(text, sizeof(text), "%llu:%02llu.%03llu", static_cast<unsigned long long>(ms / 60'000),
                static_cast<unsigned long long>(ms / 1000 % 60), static_cast<unsigned long long>(ms % 1000));
  out += text;
}

void picture(std::string& out, std::string_view name) {
  out += "<a class=\"pic\" href=\"";
  esc(out, kFoesSheetShots);
  out += '/';
  esc(out, name);
  out += "\"><img loading=\"lazy\" alt=\"\" src=\"";
  esc(out, kFoesSheetShots);
  out += '/';
  esc(out, name);
  out += "\"></a>";
}

void fact(std::string& out, std::string_view label, std::uint64_t n) {
  out += "<span class=\"f\"><span class=\"k\">";
  esc(out, label);
  out += "</span> ";
  num(out, n);
  out += "</span>";
}

// The six nearest, as the report has them: three arrays of the same length and two words of bits.
void nearest(std::string& out, const json& row) {
  const auto entities = row.find("near_entities"), kinds = row.find("near_kind_ids"), dist = row.find("near_dm");
  if (entities == row.end() || kinds == row.end() || dist == row.end()) return;
  if (!entities->is_array() || !kinds->is_array() || !dist->is_array()) return;
  const std::size_t n = std::min({entities->size(), kinds->size(), dist->size(), std::size_t{16}});
  if (n == 0) return;
  const std::uint64_t shown = number(row, "near_on_screen").value_or(0), dead = number(row, "near_dead").value_or(0);
  out += "<table class=\"near\"><tr><th>nearest</th><th>entity</th><th>kind id</th><th>metres</th><th>on screen</th>"
         "<th>dead</th></tr>";
  for (std::size_t k = 0; k < n; ++k) {
    const auto cell = [&](const json& a) { return whole(a[k]); };
    out += "<tr><td>";
    num(out, k + 1);
    out += "</td><td>";
    if (const auto v = cell(*entities)) num(out, *v);
    out += "</td><td>";
    if (const auto v = cell(*kinds)) num(out, *v);
    out += "</td><td>";
    if (const auto v = cell(*dist)) {
      num(out, *v / 10);
      out += '.';
      num(out, *v % 10);
    }
    out += "</td><td>";
    out += (shown >> k & 1) != 0 ? "yes" : "no";
    out += "</td><td>";
    out += (dead >> k & 1) != 0 ? "yes" : "no";
    out += "</td></tr>";
  }
  out += "</table>";
}

constexpr std::string_view kHead =
    "<!doctype html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">\n"
    "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; img-src file:; style-src "
    "'unsafe-inline'\">\n"
    "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
    "<title>EldenNet: the run's pictures</title>\n<style>\n"
    ":root{color-scheme:light dark;--bg:#f6f5f1;--card:#fff;--ink:#1d1c1a;--dim:#6a675f;--line:#d9d6cd;--tag:#ece9df}\n"
    "@media (prefers-color-scheme:dark){:root{--bg:#151514;--card:#1f1e1c;--ink:#ecebe6;--dim:#a19e95;--line:#383632;"
    "--tag:#2b2a27}}\n"
    "body{margin:0 auto;padding:20px;max-width:1180px;background:var(--bg);color:var(--ink);"
    "font:15px/1.45 system-ui,Segoe UI,sans-serif}\n"
    "h1{font-size:22px;margin:0 0 6px}h2{font-size:17px;margin:28px 0 10px}\n"
    ".note{color:var(--dim);max-width:75ch;margin:4px 0}\n"
    ".counts{display:flex;flex-wrap:wrap;gap:6px 8px;margin:14px 0}\n"
    ".f{display:inline-block;background:var(--tag);border-radius:4px;padding:1px 7px;margin:0 4px 4px 0;"
    "font-variant-numeric:tabular-nums}\n"
    ".k{color:var(--dim)}\n"
    ".row{display:grid;grid-template-columns:minmax(0,440px) minmax(0,1fr);gap:14px;background:var(--card);"
    "border:1px solid var(--line);border-radius:8px;padding:12px;margin:0 0 12px}\n"
    "@media (max-width:820px){.row{grid-template-columns:minmax(0,1fr)}}\n"
    ".pic img{display:block;width:100%;height:auto;border-radius:4px;background:var(--tag)}\n"
    ".none{display:flex;align-items:center;justify-content:center;align-self:start;min-height:72px;"
    "border:1px dashed var(--line);"
    "border-radius:4px;color:var(--dim);padding:8px;text-align:center}\n"
    ".head{font-size:16px;font-weight:600;margin:0 0 6px;font-variant-numeric:tabular-nums}\n"
    ".head .k{font-weight:400}\n"
    ".near{border-collapse:collapse;margin-top:6px;font-variant-numeric:tabular-nums}\n"
    ".near th,.near td{border-top:1px solid var(--line);padding:2px 10px 2px 0;text-align:right;font-weight:400}\n"
    ".near th{color:var(--dim);border-top:0}\n"
    ".loose{display:grid;grid-template-columns:repeat(auto-fill,minmax(240px,1fr));gap:12px}\n"
    ".loose .row{display:block;margin:0}\n"
    "a{color:inherit}\n"
    "</style></head><body>\n"
    "<h1>EldenNet: the run's pictures, each beside what it was taken for</h1>\n"
    "<p class=\"note\">This page stays on your PC: please do not pack it. It holds numbers and our own labels only. "
    "Click a picture to open it at its full size. To keep a picture out of what you send, delete its file in the "
    "shots folder; this page is written anew after each run.</p>\n";

}  // namespace

FoesSheet foes_sheet(std::string_view report, std::span<const std::string> names) {
  FoesSheet sheet;
  const json doc = json::parse(report.begin(), report.end(), nullptr, false);
  if (doc.is_discarded() || !doc.is_object()) {
    sheet.error = "the report does not read as JSON";
    return sheet;
  }
  const auto foes = doc.find("foes");
  if (foes == doc.end() || !foes->is_object()) {
    sheet.error = "the report has no foes watch";
    return sheet;
  }
  const auto moments = foes->find("foe_moments");
  if (moments == foes->end() || !moments->is_array()) {
    sheet.error = "the report has no moment rows";
    return sheet;
  }
  FoesSheetCounts& c = sheet.counts;

  // The folder's names: only those that pass the rule are kept, in order; the rest are counted and never written.
  std::set<std::string_view> kept;
  for (const std::string& name : names) {
    if (c.names >= kFoesSheetNames) {
      ++c.more;
      continue;
    }
    ++c.names;
    if (w::is_shot_name(name)) {
      kept.insert(name);
    } else {
      ++c.refused;
    }
  }
  std::set<std::string_view> used;

  std::string rows;
  std::size_t index = 0;
  for (const json& row : *moments) {
    const std::size_t at = index++;
    if (!row.is_object()) continue;
    if (c.rows >= kFoesSheetRows) {
      ++c.more;
      continue;
    }
    ++c.rows;
    const std::uint32_t kind = kind_of(row);
    const std::uint64_t ms = number(row, "at_ms").value_or(0);
    const auto told_it = row.find("told");
    const bool told = told_it != row.end() && told_it->is_boolean() && told_it->get<bool>();
    if (told) ++c.told;
    const std::string name = kind != w::kMomentNone ? w::shot_name(ms, kind) : std::string();
    const auto found = told && !name.empty() ? kept.find(name) : kept.end();

    rows += "<div class=\"row\" id=\"r";
    num(rows, at);
    rows += "\">";
    if (found != kept.end()) {
      ++c.linked;
      used.insert(*found);
      picture(rows, *found);
    } else if (told) {
      ++c.bare;
      rows += "<div class=\"none\">no picture: not taken (the counts above say why), or deleted since</div>";
    } else {
      rows += "<div class=\"none\">no picture asked: another moment of the same look had it</div>";
    }
    rows += "<div><p class=\"head\"><span class=\"k\">row</span> ";
    num(rows, at);
    rows += " <span class=\"k\">at</span> ";
    clock_of(rows, ms);
    rows += " <span class=\"k\">for</span> ";
    esc(rows, w::moment_label(kind));
    rows += "</p><div>";
    if (const auto v = number(row, "flag")) fact(rows, "flag", *v);
    if (const auto v = number(row, "state_row")) fact(rows, "menus' state row", *v);
    if (const auto v = number(row, "place")) fact(rows, "place", *v);
    if (const auto v = number(row, "of_row")) {
      rows += "<span class=\"f\"><span class=\"k\">follows</span> <a href=\"#r";
      num(rows, *v);
      rows += "\">row ";
      num(rows, *v);
      rows += "</a></span>";
    }
    fact(rows, "at ms", ms);
    if (const auto v = number(row, "block_id")) fact(rows, "block", *v);
    if (const auto hour = number(row, "hour")) {
      rows += "<span class=\"f\"><span class=\"k\">game's clock</span> ";
      num(rows, *hour);
      rows += ':';
      const std::uint64_t minute = number(row, "minute").value_or(0);
      if (minute < 10) rows += '0';
      num(rows, minute);
      rows += "</span>";
    }
    if (const auto v = number(row, "self_hp")) fact(rows, "health", *v);
    if (const auto v = number(row, "copy_us")) fact(rows, "copy, microseconds", *v);
    if (const auto v = number(row, "encode_us")) fact(rows, "encode, microseconds", *v);
    rows += "</div>";
    nearest(rows, row);
    rows += "</div></div>\n";
  }

  // The pictures that pass the rule and are no row's: the test picture at the title, and any other.
  std::string loose;
  for (const std::string_view name : kept) {
    if (used.count(name) != 0) continue;
    const auto parts = w::shot_parts(name);
    if (!parts) continue;
    ++c.loose;
    loose += "<div class=\"row\">";
    picture(loose, name);
    loose += "<p class=\"head\"><span class=\"k\">at</span> ";
    clock_of(loose, parts->ms);
    loose += " <span class=\"k\">for</span> ";
    esc(loose, w::moment_label(parts->kind));
    loose += "</p></div>\n";
  }

  std::string& out = sheet.html;
  out.reserve(kHead.size() + rows.size() + loose.size() + 4096);
  out += kHead;
  out += "<div class=\"counts\">";
  fact(out, "moment rows", c.rows);
  fact(out, "told to the launcher", c.told);
  fact(out, "with their picture", c.linked);
  fact(out, "told, no picture", c.bare);
  fact(out, "pictures of no row", c.loose);
  fact(out, "other files in the folder, left out", c.refused);
  if (c.more != 0) fact(out, "past what a page takes, left out", c.more);
  if (const auto v = number(*foes, "moments_more")) {
    if (*v != 0) fact(out, "moments the report had no room for", *v);
  }
  out += "</div>\n";
  if (const auto p = foes->find("pictures"); p != foes->end() && p->is_object()) {
    out += "<p class=\"note\">The launcher's own counts:</p><div class=\"counts\">";
    constexpr struct {
      const char* key;
      std::string_view label;
    } kCounts[] = {{"taken", "pictures taken"},
                   {"kib", "KiB written"},
                   {"no_rate", "none: too soon after the last"},
                   {"no_cap", "none: the run's allowance spent"},
                   {"no_front", "none: the game not in front"},
                   {"no_capture", "none: the copy failed"},
                   {"no_cover", "none: another window over the game"},
                   {"no_system", "none: the system page up"},
                   {"timed", "pictures timed"},
                   {"copy_us_mean", "copy, mean microseconds"},
                   {"copy_us_most", "copy, longest"},
                   {"encode_us_mean", "encode, mean microseconds"},
                   {"encode_us_most", "encode, longest"}};
    for (const auto& k : kCounts) {
      if (const auto v = number(*p, k.key)) fact(out, k.label, *v);
    }
    out += "</div>\n";
  }
  out += "<h2>The moments, in the order they came</h2>\n";
  out += rows;
  if (c.rows == 0) out += "<p class=\"note\">The report has no moment.</p>\n";
  if (!loose.empty()) {
    out += "<h2>Pictures that belong to no row</h2>\n<p class=\"note\">The test picture at the title is one of them."
           "</p>\n<div class=\"loose\">\n";
    out += loose;
    out += "</div>\n";
  }
  out += "</body></html>\n";
  sheet.ok = true;
  return sheet;
}

}  // namespace en::tools
