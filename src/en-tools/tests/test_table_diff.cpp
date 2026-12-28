// Two tables of a build's places compared, and an old build's layout carried over to a new one (table_diff.hpp;
// proposal 0005 §8; ARCH §12.5). Every number is invented, but for the check over the shipped layout itself.
#include <doctest.h>

#include <algorithm>
#include <string>

#include "golden_run.hpp"
#include "table_diff.hpp"

using namespace en::tools;
using What = TableDiff::What;

namespace {

const std::string kHead =
    "# What the rounds gave for this build.\nschema = 2\nbuild = \"1.0.0.0-ww\"\nderived_from = \"probe\"\n"
    "probe_record = \"docs/ops/probes/a.json\"\n\n";
const std::string kPlaces =
    "# How this build's places were found.\n[provenance]\nmethod = \"own-derivation\"\nround = \"l5\"\n\n"
    "# The one whose slot was hard to find.\n[item.characters]\nid = 1001\nkind = \"static\"\nrva = 0x1000\n"
    "found_by = [\"accessor\"]\nwitnesses = [0x10, 0x20]\nchecks = [\"placement\"]\nstatus = \"lead\"\n\n"
    "[item.character]\nid = 2001\nkind = \"class\"\nvtables = [0x500, 0x540]\nstatus = \"lead\"\n\n";
const std::string kFields =
    "[task]\ngroup = { name = \"Fg_Settle\", index = 7 }\nstatus = \"lead\"\n\n"
    "# The health, seen to fall and rise.\n[class.vitals]\ncopy_size = 0x140\nstatus = \"lead\"\n[class.vitals.fields]\n"
    "hp = { off = 0x138, ty = \"i32\", status = \"confirmed\" }\n"
    "focus = { off = 0x148, ty = \"i32\", status = \"lead\" }\n\n"
    "[enum.screen]\nvalues = { 0 = \"InGame\", 1 = \"Loading\" }\n";
const std::string kOld = kHead + kPlaces + kFields;

std::string swap(std::string text, const std::string& was, const std::string& is) {
  const std::size_t at = text.find(was);
  REQUIRE(at != std::string::npos);
  return text.replace(at, was.size(), is);
}

TableDiff diff(const std::string& was, const std::string& is, bool same_build = false) {
  auto d = diff_tables(was, is, same_build);
  REQUIRE_MESSAGE(d.has_value(), (d.has_value() ? std::string() : d.error()));
  return *d;
}

const TableDiff::Row* row(const TableDiff& d, const std::string& at) {
  const auto it = std::find_if(d.rows.begin(), d.rows.end(), [&](const TableDiff::Row& r) { return r.at == at; });
  return it == d.rows.end() ? nullptr : &*it;
}

}  // namespace

TEST_CASE("table diff: a table against itself, and how a value was found is no part of it") {
  const TableDiff d = diff(kOld, kOld);
  CHECK(d.same());
  CHECK(d.rows.empty());
  CHECK(d.same_build);
  CHECK(d.places.same == 6);
  CHECK(diff(kOld, swap(kOld, "witnesses = [0x10, 0x20]", "witnesses = [0x30]")).rows.empty());
  CHECK(diff(kOld, swap(kOld, "round = \"l5\"", "round = \"l9\"")).rows.empty());
  // A regenerated table is all leads: a status is no value of its own, but what no round has read there yet is said.
  const TableDiff leads = diff(kOld, swap(kOld, "status = \"confirmed\"", "status = \"lead\""));
  CHECK(leads.same());
  CHECK(leads.unread == 2);  // hp's place and its kind
  CHECK(describe(leads).find("2 of those 4 are leads in the new table: no round has read them there yet") != std::string::npos);
  CHECK(describe(leads).find("no value differs, and 2 are still to be read") != std::string::npos);
  CHECK(describe(leads).find("the same in everything confirmed") == std::string::npos);
  CHECK(d.unread == 0);
}

TEST_CASE("table diff: a place found with fewer witnesses is said, and does not count") {
  const TableDiff d = diff(kOld, swap(kOld, "witnesses = [0x10, 0x20]", "witnesses = [0x30]"));
  CHECK(d.same());
  REQUIRE(d.fewer.size() == 1);
  CHECK(describe(d).find("found, with fewer witnesses item.characters 2 -> 1\n") != std::string::npos);
  const std::string none = swap(kOld, "witnesses = [0x10, 0x20]\n", "");
  CHECK(diff(kOld, none).fewer.size() == 1);
  CHECK(diff(none, kOld).fewer.empty());
}

TEST_CASE("table diff: a new build's places move, which is no difference, and are one within one build") {
  std::string is = swap(kOld, "rva = 0x1000", "rva = 0x1240");
  is = swap(is, "vtables = [0x500, 0x540]", "vtables = [0x4F0, 0x530]");
  CHECK_FALSE(diff(kOld, is).same());  // one build's name in both
  is = swap(is, "1.0.0.0-ww", "1.0.0.1-jp");
  const TableDiff d = diff(kOld, is);
  CHECK(d.same());
  CHECK(d.places.moved == 2);
  REQUIRE(row(d, "item.characters.rva") != nullptr);
  CHECK(row(d, "item.characters.rva")->what == What::Moved);
  CHECK(row(d, "item.characters.rva")->by == 0x240);
  CHECK(row(d, "item.character.vtables")->by == -0x10);
  const std::string said = describe(d);
  CHECK(said.find("1.0.0.0-ww against 1.0.0.1-jp\n") != std::string::npos);
  CHECK(said.find("moved item.characters.rva 0x1000 -> 0x1240 (+0x240)\n") != std::string::npos);
  CHECK(said.find("moved item.character.vtables [0x500, 0x540] -> [0x4F0, 0x530] (-0x10)\n") != std::string::npos);
  CHECK(said.find("the same in everything confirmed") != std::string::npos);
  CHECK_FALSE(diff(kOld, is, true).same());

  // Tables of methods that moved apart from one another are each found again: a move, with the least and the greatest.
  const std::string apart = swap(is, "[0x4F0, 0x530]", "[0x4F0, 0x548]");
  CHECK(diff(kOld, apart).same());
  CHECK(row(diff(kOld, apart), "item.character.vtables")->what == What::Moved);
  CHECK(describe(diff(kOld, apart)).find("moved item.character.vtables [0x500, 0x540] -> [0x4F0, 0x548] (-0x10 to +0x8)\n") !=
        std::string::npos);
  // One more or one fewer is another list.
  is = swap(is, "[0x4F0, 0x530]", "[0x4F0]");
  CHECK(row(diff(kOld, is), "item.character.vtables")->what == What::Changed);
  CHECK_FALSE(diff(kOld, is).same());
}

TEST_CASE("table diff: a confirmed value changed or lost counts, a lead is said and does not") {
  const std::string other = swap(kOld, "1.0.0.0-ww", "1.0.0.1-jp");
  TableDiff d = diff(kOld, swap(other, "off = 0x138", "off = 0x140"));
  CHECK_FALSE(d.same());
  CHECK(d.sure.changed == 1);
  CHECK(describe(d).find("changed class.vitals.fields.hp.off 0x138 -> 0x140\n") != std::string::npos);

  d = diff(kOld, swap(other, "off = 0x148", "off = 0x150"));
  CHECK(d.same());
  CHECK(d.leads.changed == 1);
  CHECK(describe(d).find("changed class.vitals.fields.focus.off 0x148 -> 0x150 (a lead)\n") != std::string::npos);

  // A table with no status of its own is in use as it stands, so it counts.
  d = diff(kOld, swap(other, "1 = \"Loading\"", "2 = \"Loading\""));
  CHECK_FALSE(d.same());
  CHECK(row(d, "enum.screen.values.1")->what == What::Lost);
  CHECK(row(d, "enum.screen.values.2")->what == What::Fresh);

  // A place no round of the new build found.
  d = diff(kOld, swap(other, "[item.characters]\nid = 1001\nkind = \"static\"\nrva = 0x1000\n", "[item.hud]\nid = 1009\nkind = \"static\"\nrva = 0x1000\n"));
  CHECK_FALSE(d.same());
  CHECK(d.places.lost == 3);
  CHECK(d.places.fresh == 3);
}

TEST_CASE("table diff: a list of rows is compared row by row, each with its own word on how sure it is") {
  const std::string rows =
      "[joints]\nrow_size = 0x30\n[[joints.body]]\nmodel = 0\nhead = 79\nneck_mm = [80, 140]\nstatus = \"confirmed\"\n"
      "[[joints.body]]\nmodel = 7\nhead = 12\nstatus = \"lead\"\n";
  const std::string old = kOld + rows;
  CHECK(diff(old, old).rows.empty());
  // The word itself is no value: a row that is a lead in the new table is said to be unread, and nothing changed.
  const std::size_t sure = old.find("status = \"confirmed\"", old.find("[joints]"));
  REQUIRE(sure != std::string::npos);
  std::string all_leads = old;
  all_leads.replace(sure, 20, "status = \"lead\"");
  const TableDiff unread = diff(old, all_leads);
  CHECK(unread.same());
  CHECK(unread.rows.empty());
  CHECK(unread.unread == 3);  // the first row's three values
  // A value of a confirmed row that changed counts, and is named by its row; one of a lead's row does not.
  const TableDiff moved = diff(old, swap(old, "head = 79", "head = 80"));
  CHECK_FALSE(moved.same());
  const TableDiff::Row* changed = row(moved, "joints.body[0].head");
  REQUIRE(changed != nullptr);
  CHECK(changed->what == What::Changed);
  CHECK(diff(old, swap(old, "head = 12", "head = 13")).same());
}

TEST_CASE("table diff: a list of tables is compared row by row, and each row says for itself how sure it is") {
  const std::string old =
      kOld + "\n[joints]\nrow_size = 0x30\n"
             "[[joints.body]]\nmodel = 0\nhead = 79\nneck_mm = [80, 140]\nstatus = \"confirmed\"\n"
             "[[joints.body]]\nmodel = 4604\nhead = 12\nneck_mm = [90, 150]\nstatus = \"lead\"\n";
  const std::string other = swap(old, "1.0.0.0-ww", "1.0.0.1-jp");
  // How sure a row is is no part of what it says.
  TableDiff d = diff(old, swap(other, "140]\nstatus = \"confirmed\"", "140]\nstatus = \"lead\""));
  CHECK(d.same());
  CHECK(d.rows.empty());
  CHECK(d.unread == 3);  // its three values, which no round of the new build has read
  // One number of a confirmed row counts, one of a lead's row is said and does not, and a row that is gone counts by
  // what it said.
  d = diff(old, swap(other, "head = 79", "head = 80"));
  CHECK_FALSE(d.same());
  CHECK(d.sure.changed == 1);
  CHECK(describe(d).find("changed joints.body[0].head 79 -> 80\n") != std::string::npos);
  d = diff(old, swap(other, "head = 12", "head = 13"));
  CHECK(d.same());
  CHECK(d.leads.changed == 1);
  CHECK(row(d, "joints.body[1].head")->what == What::Changed);
  d = diff(old, other.substr(0, other.find("\n[joints]") + 1));
  CHECK_FALSE(d.same());
  CHECK(d.sure.lost == 4);  // the row's size, which has no status of its own, and the first body's three
  CHECK(d.leads.lost == 3);
}

TEST_CASE("table diff: a read round's draft is compared by its places alone") {
  const TableDiff d = diff(kOld, swap(kPlaces, "rva = 0x1000", "rva = 0x1040"));
  CHECK(d.draft);
  CHECK(d.same());
  CHECK(d.rows.size() == 1);
  CHECK(d.sure.lost == 0);
  const std::string said = describe(d);
  CHECK(said.find("against a draft table") != std::string::npos);
  CHECK(said.find("has none of: class enum task; it is a draft") != std::string::npos);
  CHECK(said.find("every place is found") != std::string::npos);
  CHECK_FALSE(diff(kOld, swap(kPlaces, "rva = 0x1000", "rva = 0x1040"), true).same());
  CHECK(diff(kOld, kPlaces, true).same());
}

TEST_CASE("table diff: what is no table is refused, named by which and where") {
  CHECK(diff_tables("a = [", kOld, false).error().rfind("the old table, line 1", 0) == 0);
  CHECK(diff_tables(kOld, "\nb = = 1\n", false).error().rfind("the new table, line 2", 0) == 0);
  CHECK(diff_tables(kOld, kHead, false).error() == "the new table holds nothing to compare");
}

TEST_CASE("carry: the new build's places, everything else a lead, and the old build's story left behind") {
  const std::string draft = swap(swap(kPlaces, "rva = 0x1000", "rva = 0x1240"), "round = \"l5\"", "round = \"n1\"");
  const auto made = carry_layout(kOld, draft, "1.0.0.1-jp");
  REQUIRE_MESSAGE(made.has_value(), (made.has_value() ? std::string() : made.error()));
  CHECK(made->rfind("# The layout of 1.0.0.1-jp, carried over from 1.0.0.0-ww's", 0) == 0);
  CHECK(made->find("What the rounds gave for this build") == std::string::npos);
  CHECK(made->find("0x1000") == std::string::npos);
  CHECK(made->find("round = \"l5\"") == std::string::npos);
  CHECK(made->find("The health, seen to fall and rise.") != std::string::npos);  // what a field is stays true
  CHECK(made->find("confirmed") == std::string::npos);
  const TableDiff d = diff(kOld, *made);
  CHECK(d.same());
  CHECK(d.places.moved == 1);
  CHECK(d.rows.size() == 1);
  CHECK(d.absent.empty());
  CHECK(d.unread == 2);
  // What says more than is known of the new build goes, or is said to be unread (Lodestar 8).
  CHECK(made->find("probe_record = ") == std::string::npos);
  CHECK(made->find("# So are these, which have no status to say it: [enum.*].\n") != std::string::npos);
  const std::string names =
      "\n[fmg]\nindexing = \"loaded\"\nnpc_names = [4]\nplace_names = [5]\ngoods_names = [1]\nash_names = [2]\n"
      "leads = [\"ash_names\"]\nstatus = \"confirmed\"\n\n[gear]\nleft = [0]\n";
  const auto lists = carry_layout(kOld + names, draft, "1.0.0.1-jp");
  REQUIRE(lists.has_value());
  CHECK(lists->find("status = \"lead\"\nleads = [\"ash_names\", \"goods_names\"]\n\n[gear]\n") != std::string::npos);
  CHECK(lists->find("leads = [\"ash_names\"]") == std::string::npos);
  CHECK(lists->find("no status to say it: [enum.*], [gear].\n") != std::string::npos);

  // A layout from before the places, whose schema had none.
  const auto first = carry_layout(swap(kHead, "schema = 2", "schema = 1") + kFields, draft, "1.0.0.1-jp");
  REQUIRE(first.has_value());
  CHECK(first->find("\nschema = 2\n") != std::string::npos);
  CHECK(first->find("[item.characters]") != std::string::npos);

  CHECK_FALSE(carry_layout(kOld, draft, "1.0.0.0-ww").has_value());   // this build's already
  CHECK_FALSE(carry_layout(kOld, draft, "a \"b\"").has_value());      // no build's name
  CHECK_FALSE(carry_layout(kOld, kOld, "1.0.0.1-jp").has_value());    // a layout is no draft
  CHECK_FALSE(carry_layout(kPlaces, draft, "1.0.0.1-jp").has_value());  // and a draft is no layout
}

TEST_CASE("carry: the shipped layout, onto a build of the drill's own") {
  const auto shipped = read_file(EN_TOOLS_GAL "/layouts/2.7.2.0-ww.toml", 256 * 1024);
  REQUIRE(shipped.has_value());
  // The draft the old build's own round would write: its places as they stand.
  const std::size_t from = shipped->find("\n[provenance]"), to = shipped->find("\n[class.");
  REQUIRE(from != std::string::npos);
  REQUIRE(to != std::string::npos);
  REQUIRE(from < to);
  const auto made = carry_layout(*shipped, shipped->substr(from + 1, to - from), "9.9.9.9-ww");
  REQUIRE_MESSAGE(made.has_value(), (made.has_value() ? std::string() : made.error()));
  const TableDiff d = diff(*shipped, *made, true);
  CHECK(d.same());
  CHECK(d.rows.empty());
  CHECK(d.places.same >= 60);
  CHECK(d.sure.same >= 200);
  CHECK(d.unread >= 200);  // none of what the old build's rounds confirmed is confirmed here
  // Whatever the marks say, they are no value: each one turned about, those of the rows of a list too ([[joints.body]]),
  // changes nothing. A kind of table that the comparison doesn't look into shows here.
  std::string about = *shipped;
  std::size_t turned = 0;
  for (std::size_t at = about.find("status = \""); at != std::string::npos; at = about.find("status = \"", at + 1)) {
    const std::size_t word = at + 10, end = about.find('"', word);
    REQUIRE(end != std::string::npos);
    about.replace(word, end - word, about.substr(word, end - word) == "lead" ? "confirmed" : "lead");
    ++turned;
  }
  CHECK(turned >= 150);
  const TableDiff marks = diff(*shipped, about, true);
  CHECK(marks.same());
  CHECK(marks.rows.empty());
  // One confirmed place a byte off is found.
  const TableDiff off = diff(*shipped, swap(*made, "off = 0xAC0", "off = 0xAC1"), true);
  CHECK_FALSE(off.same());
  CHECK(off.sure.changed == 1);
}
