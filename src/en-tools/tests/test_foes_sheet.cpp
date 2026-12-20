// The foes watch's contact sheet (probe/foes_sheet.hpp; Engine's K289) on an invented report and invented names:
// each told row has its picture beside it by the pictures' own name rule; a name that fails the rule is counted
// and never written; no text of the report reaches the page (numbers are written anew, labels are our own or left
// out); the page has no script, no outside resource and no link but to a picture in the shots folder or to a row.
#include <doctest.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/watch.hpp"
#include "foes_sheet.hpp"

using namespace en;
using namespace en::tools;

namespace {
namespace w = proto::watch;

std::size_t count(std::string_view text, std::string_view what) {
  std::size_t n = 0;
  for (std::size_t at = text.find(what); at != std::string_view::npos; at = text.find(what, at + what.size())) ++n;
  return n;
}

// Every href and src of the page, in order.
std::vector<std::string> links(std::string_view html) {
  std::vector<std::string> found;
  for (const std::string_view key : {std::string_view("href=\""), std::string_view("src=\"")}) {
    for (std::size_t at = html.find(key); at != std::string_view::npos; at = html.find(key, at + 1)) {
      const std::size_t from = at + key.size();
      const std::size_t to = html.find('"', from);
      REQUIRE(to != std::string_view::npos);
      found.emplace_back(html.substr(from, to - from));
    }
  }
  return found;
}

// An invented run: six rows. Row 1 shares a look with row 0 and is not told; row 4 was told and has no picture.
const char* const kReport = R"({
  "report": "lodestar", "schema": 40,
  "foes": {
    "foe_moments": [
      {"at_ms": 21750, "moment": "episode_open", "place": 0, "told": true, "copy_us": 836, "encode_us": 2710,
       "block_id": 169541632, "hour": 9, "minute": 5, "self_hp": 1100,
       "near_entities": [20001, 20002], "near_kind_ids": [81100, 81200], "near_dm": [40, 705],
       "near_on_screen": 1, "near_dead": 2},
      {"at_ms": 21750, "moment": "episode_open", "place": 1, "told": false,
       "near_entities": [], "near_kind_ids": [], "near_dm": [], "near_on_screen": 0, "near_dead": 0},
      {"at_ms": 27210, "moment": "flag", "flag": 9290, "told": true, "copy_us": 823, "encode_us": 3131,
       "near_entities": [20001], "near_kind_ids": [81100], "near_dm": [12], "near_on_screen": 1, "near_dead": 0},
      {"at_ms": 29382, "moment": "after", "of_row": 2, "told": true, "copy_us": 662, "encode_us": 2400,
       "near_entities": [], "near_kind_ids": [], "near_dm": [], "near_on_screen": 0, "near_dead": 0},
      {"at_ms": 64522, "moment": "menu", "state_row": 3, "told": true,
       "near_entities": [], "near_kind_ids": [], "near_dm": [], "near_on_screen": 0, "near_dead": 0},
      {"at_ms": 111336, "moment": "steady", "told": true, "copy_us": 764, "encode_us": 2500,
       "near_entities": [], "near_kind_ids": [], "near_dm": [], "near_on_screen": 0, "near_dead": 0}
    ],
    "moments_more": 0,
    "pictures": {"pictures_by": "copy", "taken": 5, "no_rate": 0, "no_cap": 0, "no_front": 0, "no_capture": 0,
                 "no_cover": 0, "kib": 76, "no_system": 1, "timed": 4, "copy_us_mean": 771, "copy_us_most": 836,
                 "encode_us_mean": 2685, "encode_us_most": 3131}
  }
})";
}  // namespace

TEST_CASE("foes sheet: each told row has its picture beside it; other files are counted and never written") {
  const std::vector<std::string> names = {
      "notes.txt",                           // not ours
      "shot-000000000-test.jpg",             // ours, no row's: the test picture
      "shot-000021750-episode_open.jpg",     // row 0's
      "shot-000027210-flag.jpg",             // row 2's
      "shot-000029382-after.jpg",            // row 3's
      "shot-000111336-steady.jpg",           // row 5's
      "shot-000027210-flag.jpg.exe",         // not ours
      "../shot-000027210-flag.jpg",          // not ours: a separator
      "shot-000099999-<script>.jpg",         // not ours: no label of ours
      "shot-000050000-menu.jpg",             // ours, and no row has that time
  };
  const FoesSheet sheet = foes_sheet(kReport, names);
  REQUIRE(sheet.ok);
  const FoesSheetCounts& c = sheet.counts;
  CHECK(c.rows == 6);
  CHECK(c.told == 5);
  CHECK(c.linked == 4);
  CHECK(c.bare == 1);
  CHECK(c.names == 10);
  CHECK(c.refused == 4);
  CHECK(c.loose == 2);
  CHECK(c.more == 0);

  const std::string& html = sheet.html;
  // Every link is to a picture of ours in the shots folder, or to a row of this page.
  std::size_t pictures = 0, rows = 0;
  for (const std::string& link : links(html)) {
    CAPTURE(link);
    if (link.rfind("#r", 0) == 0) {
      ++rows;
      CHECK(link == "#r2");
      continue;
    }
    REQUIRE(link.rfind("shots/", 0) == 0);
    CHECK(w::is_shot_name(link.substr(6)));
    ++pictures;
  }
  CHECK(rows == 1);
  CHECK(pictures == 2 * (c.linked + c.loose));  // each picture once as a link and once as an image
  for (const char* name : {"shot-000021750-episode_open.jpg", "shot-000027210-flag.jpg", "shot-000029382-after.jpg",
                           "shot-000111336-steady.jpg", "shot-000000000-test.jpg", "shot-000050000-menu.jpg"}) {
    CAPTURE(name);
    CHECK(count(html, std::string("href=\"shots/") + name + "\"") == 1);
  }
  // What failed the rule is nowhere on the page, in any spelling.
  for (const char* gone : {"notes", ".exe", "..", "script", "&lt;", "shot-000099999"}) {
    CAPTURE(gone);
    CHECK(html.find(gone) == std::string::npos);
  }
  // No outside resource, and the page says so to the browser.
  for (const char* gone : {"http:", "https:", "//", "javascript:", "@import", "url(", "<iframe", "<form", "<link",
                           "<object", "<embed", " on"}) {
    CAPTURE(gone);
    if (std::string_view(gone) == " on") {
      CHECK(html.find(" onclick") == std::string::npos);
      CHECK(html.find(" onload") == std::string::npos);
      CHECK(html.find(" onerror") == std::string::npos);
    } else {
      CHECK(html.find(gone) == std::string::npos);
    }
  }
  CHECK(html.find("default-src 'none'; img-src file:; style-src 'unsafe-inline'") != std::string::npos);
  // The references: the row's own numbers, written anew.
  CHECK(html.find("id=\"r0\"") != std::string::npos);
  CHECK(html.find("id=\"r5\"") != std::string::npos);
  CHECK(html.find("0:21.750") != std::string::npos);
  CHECK(html.find("1:51.336") != std::string::npos);
  CHECK(html.find("<span class=\"k\">flag</span> 9290") != std::string::npos);
  CHECK(html.find("<span class=\"k\">menus&#39; state row</span> 3") != std::string::npos);
  CHECK(html.find("<span class=\"k\">block</span> 169541632") != std::string::npos);
  CHECK(html.find("<span class=\"k\">game's clock</span> 9:05") != std::string::npos);
  CHECK(html.find("<span class=\"k\">health</span> 1100") != std::string::npos);
  CHECK(html.find("<span class=\"k\">copy, microseconds</span> 836") != std::string::npos);
  CHECK(html.find("<td>2</td><td>20002</td><td>81200</td><td>70.5</td><td>no</td><td>yes</td>") != std::string::npos);
  CHECK(html.find("<td>1</td><td>20001</td><td>81100</td><td>4.0</td><td>yes</td><td>no</td>") != std::string::npos);
  CHECK(count(html, "no picture: not taken") == 1);
  CHECK(count(html, "no picture asked") == 1);
  CHECK(html.find("<span class=\"k\">none: the system page up</span> 1") != std::string::npos);
  // The same report and names give the same page, byte for byte.
  CHECK(foes_sheet(kReport, names).html == html);
}

TEST_CASE("foes sheet: no text of the report reaches the page") {
  // A report with words where numbers belong, a label that is none of ours, and markup in every string.
  const char* const report = R"({"foes": {"foe_moments": [
      {"at_ms": 5000, "moment": "<img src=x onerror=alert(1)>", "told": true, "flag": "<b>nine</b>",
       "block_id": "javascript:1", "hour": -3, "self_hp": 1.5, "near_entities": ["<i>", 7], "near_kind_ids": [1, 2],
       "near_dm": [3, "x"], "near_on_screen": "all", "near_dead": null},
      {"at_ms": "soon", "moment": "flag", "told": "yes", "of_row": "#r1\"><script>"},
      "a row that is no object", 17, null,
      {"at_ms": 6000, "moment": "holiday", "told": true}
    ], "moments_more": "<u>", "pictures": {"taken": "<script>alert(2)</script>", "kib": 4}}})";
  const std::vector<std::string> names = {"shot-000005000-moment.jpg", "shot-000006000-flag.jpg"};
  const FoesSheet sheet = foes_sheet(report, names);
  REQUIRE(sheet.ok);
  const std::string& html = sheet.html;
  for (const char* gone : {"onerror", "alert", "<b>", "nine", "javascript", "<i>", "<u>", "script", "holiday", "soon",
                           "yes\"", "all", "1.5", "-3", "#r1"}) {
    CAPTURE(gone);
    CHECK(html.find(gone) == std::string::npos);
  }
  CHECK(sheet.counts.rows == 3);     // the three that are objects
  CHECK(sheet.counts.told == 2);     // "yes" is no true
  CHECK(sheet.counts.linked == 0);   // a row whose label is none of ours has no name to look for
  CHECK(sheet.counts.bare == 2);
  CHECK(sheet.counts.loose == 2);    // both names pass the rule and are no row's
  CHECK(html.find("<span class=\"k\">KiB written</span> 4") != std::string::npos);
  CHECK(html.find("<td>2</td><td>7</td><td>2</td><td></td>") != std::string::npos);
}

TEST_CASE("foes sheet: what is no report gives no page, and the most a page takes is held") {
  const std::vector<std::string> none;
  for (const char* report : {"", "not json", "[1, 2]", "{}", R"({"foes": 3})", R"({"foes": {}})",
                             R"({"foes": {"foe_moments": {"a": 1}}})"}) {
    CAPTURE(report);
    const FoesSheet sheet = foes_sheet(report, none);
    CHECK_FALSE(sheet.ok);
    CHECK(sheet.html.empty());
    CHECK_FALSE(sheet.error.empty());
  }
  // A run with no moment and no picture still has its page.
  const FoesSheet empty = foes_sheet(R"({"foes": {"foe_moments": []}})", none);
  REQUIRE(empty.ok);
  CHECK(empty.counts.rows == 0);
  CHECK(empty.html.find("The report has no moment.") != std::string::npos);
  CHECK(links(empty.html).empty());

  // More names than a page looks at: the rest are counted and left out.
  std::vector<std::string> many;
  for (std::size_t i = 0; i < kFoesSheetNames + 5; ++i) many.push_back(w::shot_name(1000 + i, w::kMomentSteady));
  const FoesSheet full = foes_sheet(R"({"foes": {"foe_moments": []}})", many);
  REQUIRE(full.ok);
  CHECK(full.counts.names == kFoesSheetNames);
  CHECK(full.counts.more == 5);
  CHECK(full.counts.loose == kFoesSheetNames);
  CHECK(full.html.find(w::shot_name(1000 + kFoesSheetNames, w::kMomentSteady)) == std::string::npos);
}
