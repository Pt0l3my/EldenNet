// Lodestar's finder (lodestar.hpp; proposal 0005 §6.2, §11): on an executable file it counts the accessor's shape,
// gathers the statics its accepted sites load with the places that load them, compares the shape with the withdrawn
// pattern (cut in memory, never written), and reports the classes and the groups' table, all as numbers. Every
// witness it gives passes the resolver's own check. The programs and every name here are invented.
#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "en/gal/builds.hpp"
#include "en/gal/derive.hpp"
#include "en/gal/lodestar.hpp"
#include "en/gal/lodestar_trial.hpp"
#include "en/gal/pe.hpp"
#include "en/gal/recipes.hpp"
#include "en/gal/report.hpp"
#include "en/gal/resolve.hpp"
#include "en/proto/watch.hpp"
#include "fake_program.hpp"
#include "sample_program.hpp"

using namespace en::gal;
using namespace en::gal::test;

namespace {

constexpr std::string_view kRecipes = R"(schema = 1
[[recipe]]
id = "accessor"
kind = "accessor"
steps = ["load_slot", "test_loaded", "branch_set_short", "address_arg1", "call_relative"]
gives = { static = 0, class = 3, getter = 4 }
path_suffix = "Lone.h"
expect_matches = [1, 64]
provenance = { method = "own-derivation", evidence = "docs/ops/probes/invented.md", date = "2026-01-02" }
)";

struct Run {
  ImageInfo image;
  lodestar::Found found;
};

Run run(const Sample& sample, const char* leads_text, std::string_view recipes_text = kRecipes,
        const Builds* builds = nullptr) {
  const SpanSource source(sample.built.file);
  auto image = read_image(source, ImageLayout::File);
  REQUIRE(image.has_value());
  const auto leads = derive::parse_leads(leads_text);
  REQUIRE(leads.has_value());
  const auto recipes = parse_recipes(recipes_text, {});
  REQUIRE(recipes.has_value());
  Run r{*image, {}};
  r.found = lodestar::find(*image, source, sample.built.file.size(), *leads, *recipes, builds);
  return r;
}

}  // namespace

TEST_CASE("the finder counts the accessor's shape, and the withdrawn pattern accepts the same sites") {
  const Sample sample = build_sample();
  const Run r = run(sample, kSampleLeads);
  const lodestar::AccessorFound& a = r.found.accessor;
  CHECK(a.recipe);
  CHECK(a.hits == 8);
  CHECK(a.sites == 8);
  CHECK(a.accepted == 6);
  CHECK(a.expect == lodestar::Expect::Within);
  CHECK(a.refused[static_cast<std::size_t>(fd4::Refusal::StaticSection)] == 1);
  CHECK(a.refused[static_cast<std::size_t>(fd4::Refusal::PathText)] == 1);
  // The pattern is cut in memory, as R0 cut it, and accepts exactly the same sites.
  CHECK(a.pattern);
  CHECK(a.pattern_accepted == 6);
  CHECK(a.both == 6);
  CHECK(a.only_shape == 0);
  CHECK(a.only_pattern == 0);
  CHECK(a.pattern_statics == a.statics_found);
  CHECK(a.shared_class_objects == 0);
  CHECK(a.shared_statics == 0);
  CHECK(a.only_pattern_why.empty());
  CHECK(a.only_pattern_statics.empty());
  CHECK(lodestar::complete(r.found));
  // The variants: the pattern also hits a look-alike and refuses it; the shape never hits it.
  const Run v = run(build_variants(), kVariantLeads);
  CHECK(v.found.accessor.hits == 6);
  CHECK(v.found.accessor.accepted == 6);
  CHECK(v.found.accessor.pattern_hits == 7);
  CHECK(v.found.accessor.pattern_accepted == 6);
  CHECK(v.found.accessor.only_shape + v.found.accessor.only_pattern == 0);
  CHECK(lodestar::complete(v.found));
}

TEST_CASE("a site the pattern alone accepts is counted with why the shape leaves it out, and the static it loads") {
  // Three accessors that load a pointer, in three registers, and a fourth place with the same look that loads a
  // 32-bit value: the pattern, cut with the registers' bytes wildcarded, accepts all four; the shape only the three.
  using P = FakeProgram;
  Sample sample;
  P& p = sample.program;
  p.label("path", P::Rdata);
  p.ascii(P::Rdata, "invented\\core\\Lone.h");
  for (const char* n : {"a", "b", "c", "n"}) {
    p.align(P::Data, 8);
    p.label(std::string("st_") + n, P::Data);
    p.u64(P::Data, 0);
    p.label(std::string("cls_") + n, P::Data);
    p.zeros(P::Data, 8);
  }
  const auto fn = [&](const std::string& name, std::initializer_list<std::uint8_t> body) {
    p.align(P::Text, 16, 0xCC);
    p.label(name, P::Text);
    p.bytes(P::Text, body);
    p.label(name + "_end", P::Text);
    p.function(name, name + "_end");
  };
  fn("getter", {0x48, 0x89, 0xC8, 0xC3});
  fn("log", {0xC3});
  const auto accessor = [&](const std::string& n, std::vector<std::uint8_t> load, std::vector<std::uint8_t> test) {
    p.align(P::Text, 16, 0xCC);
    p.label("get_" + n, P::Text);
    p.bytes(P::Text, {0x48, 0x83, 0xEC, 0x28, 0x90});  // the function's own start, before the head
    p.bytes(P::Text, load);
    p.rel32(P::Text, "st_" + n);
    p.bytes(P::Text, test);
    p.bytes(P::Text, {0x75, 0x18, 0x48, 0x8D, 0x0D});  // skip the block when set; else the class object's address
    p.rel32(P::Text, "cls_" + n);
    p.bytes(P::Text, {0xE8});
    p.rel32(P::Text, "getter");
    p.bytes(P::Text, {0x48, 0x8D, 0x15});  // the path, loaded in the block the branch skips
    p.rel32(P::Text, "path");
    p.bytes(P::Text, {0xE8});
    p.rel32(P::Text, "log");
    p.bytes(P::Text, {0x48, 0x83, 0xC4, 0x28, 0xC3});
    p.label("get_" + n + "_end", P::Text);
    p.function("get_" + n, "get_" + n + "_end");
  };
  accessor("a", {0x48, 0x8B, 0x05}, {0x48, 0x85, 0xC0});
  accessor("b", {0x48, 0x8B, 0x3D}, {0x48, 0x85, 0xFF});
  accessor("c", {0x4C, 0x8B, 0x0D}, {0x4D, 0x85, 0xC9});
  accessor("n", {0x44, 0x8B, 0x05}, {0x45, 0x85, 0xC0});  // a 32-bit load and test: no pointer
  sample.built = p.build();

  const Run r = run(sample, kSampleLeadsClean);
  const lodestar::AccessorFound& a = r.found.accessor;
  CHECK(a.hits == 3);
  CHECK(a.accepted == 3);
  CHECK(a.statics_found == 3);
  REQUIRE(a.pattern);
  CHECK(a.pattern_accepted == 4);
  CHECK(a.pattern_statics == 4);
  CHECK(a.both == 3);
  CHECK(a.only_shape == 0);
  CHECK(a.only_pattern == 1);
  CHECK(a.shared_class_objects == 0);
  CHECK(a.shared_statics == 0);
  // A site the pattern alone accepts is reported with its reason, and does not count against the run.
  CHECK(lodestar::complete(r.found));
  REQUIRE(a.only_pattern_why.size() == 1);
  CHECK(a.only_pattern_why[0].step == 0);
  CHECK(a.only_pattern_why[0].differs == shape::Differs::Narrow);
  CHECK(a.only_pattern_why[0].count == 1);
  REQUIRE(a.only_pattern_statics.size() == 1);
  CHECK(a.only_pattern_statics[0].rva == p.rva("st_n"));
  CHECK(a.only_pattern_statics[0].class_object == p.rva("cls_n"));
  CHECK(a.only_pattern_statics[0].sites == 1);
  CHECK(a.only_pattern_statics[0].witnesses == std::vector<std::uint32_t>{p.rva("get_n") + 5});
  // The report carries them, and still lints clean.
  const auto text = lodestar::write_report(r.found);
  REQUIRE(text.has_value());
  const report::Vocabulary* known[] = {&lodestar::vocabulary()};
  CHECK(report::lint(*text, known).has_value());
  CHECK(text->find("\"differs\": \"narrow\"") != std::string::npos);
  CHECK(text->find("\"only_pattern_statics\"") != std::string::npos);
}

TEST_CASE("one class object for each static: a class object that goes with two statics is counted, and the run is to read") {
  // Two accessors pass the same class object with different statics: one of them took something else for the slot.
  using P = FakeProgram;
  Sample sample;
  P& p = sample.program;
  p.label("path", P::Rdata);
  p.ascii(P::Rdata, "invented\\core\\Lone.h");
  for (const char* n : {"a", "b"}) {
    p.align(P::Data, 8);
    p.label(std::string("st_") + n, P::Data);
    p.u64(P::Data, 0);
  }
  p.label("cls", P::Data);
  p.zeros(P::Data, 8);
  const auto fn = [&](const std::string& name, std::initializer_list<std::uint8_t> body) {
    p.align(P::Text, 16, 0xCC);
    p.label(name, P::Text);
    p.bytes(P::Text, body);
    p.label(name + "_end", P::Text);
    p.function(name, name + "_end");
  };
  fn("getter", {0x48, 0x89, 0xC8, 0xC3});
  fn("log", {0xC3});
  for (const char* n : {"a", "b"}) {
    p.align(P::Text, 16, 0xCC);
    p.label(std::string("get_") + n, P::Text);
    p.bytes(P::Text, {0x48, 0x83, 0xEC, 0x28, 0x90, 0x48, 0x8B, 0x05});
    p.rel32(P::Text, std::string("st_") + n);
    p.bytes(P::Text, {0x48, 0x85, 0xC0, 0x75, 0x18, 0x48, 0x8D, 0x0D});
    p.rel32(P::Text, "cls");
    p.bytes(P::Text, {0xE8});
    p.rel32(P::Text, "getter");
    p.bytes(P::Text, {0x48, 0x8D, 0x15});
    p.rel32(P::Text, "path");
    p.bytes(P::Text, {0xE8});
    p.rel32(P::Text, "log");
    p.bytes(P::Text, {0x48, 0x83, 0xC4, 0x28, 0xC3});
    p.label(std::string("get_") + n + "_end", P::Text);
    p.function(std::string("get_") + n, std::string("get_") + n + "_end");
  }
  sample.built = p.build();
  const Run r = run(sample, kSampleLeadsClean);
  const lodestar::AccessorFound& a = r.found.accessor;
  CHECK(a.accepted == 2);
  CHECK(a.statics_found == 2);
  CHECK(a.class_objects == 1);
  CHECK(a.shared_class_objects == 1);
  CHECK(a.shared_statics == 0);
  CHECK_FALSE(lodestar::complete(r.found));
  const auto text = lodestar::write_report(r.found);
  REQUIRE(text.has_value());
  CHECK(text->find("\"shared_class_objects\": 1") != std::string::npos);
}

TEST_CASE("every static the finder gives is one the resolver re-finds from its witnesses") {
  const Sample sample = build_sample();
  const Run r = run(sample, kSampleLeads);
  const lodestar::AccessorFound& a = r.found.accessor;
  REQUIRE_FALSE(a.statics.empty());
  CHECK(a.statics.size() == a.statics_found);
  CHECK(std::is_sorted(a.statics.begin(), a.statics.end(),
                       [](const auto& x, const auto& y) { return x.rva < y.rva; }));
  const SpanSource source(sample.built.file);
  std::uint64_t sites = 0;
  for (const lodestar::StaticFound& s : a.statics) {
    CAPTURE(s.rva);
    CHECK(s.sites >= 1);
    CHECK(s.witnesses.size() == std::min<std::size_t>(s.sites, lodestar::kMaxSiteWitnesses));
    sites += s.sites;
    ItemEntry item;
    item.id = 1001;
    item.kind = IdKind::Static;
    item.rva = s.rva;
    item.witnesses = s.witnesses;
    const ItemState state = check_item(r.image, source, item);
    CHECK(state.ok());
    CHECK(state.witnesses == s.witnesses.size());
  }
  CHECK(sites == a.accepted);
  CHECK(a.class_objects >= 1);
  CHECK_FALSE(a.getters.empty());
  CHECK(std::is_sorted(a.getters.begin(), a.getters.end()));
}

TEST_CASE("the finder reports the leads' classes and the groups' table, and whether the build is known") {
  const Sample sample = build_sample();
  const Run r = run(sample, kSampleLeads);
  REQUIRE_FALSE(r.found.classes.empty());
  for (const lodestar::ClassFound& c : r.found.classes) {
    CAPTURE(c.label);
    CHECK(c.status == derive::Status::Derived);
    CHECK_FALSE(c.vtables.empty());
    CHECK(std::is_sorted(c.vtables.begin(), c.vtables.end()));
    // Each table of methods is placed as the resolver wants a class's.
    ItemEntry item;
    item.id = 3001;
    item.kind = IdKind::Class;
    item.vtables = c.vtables;
    const SpanSource source(sample.built.file);
    CHECK(check_item(r.image, source, item).ok());
  }
  CHECK(r.found.table.status == derive::Status::Derived);
  CHECK(r.found.table.entries >= 2);
  CHECK(r.found.table.stride >= 8);
  // Without builds.toml, or with one that does not hold this image, the build is not known.
  CHECK_FALSE(r.found.image.known_build);
  CHECK(r.found.image.gate_problem == GateProblem::UnknownBuild);
  CHECK(r.found.image.size_of_image == r.image.size_of_image);
  CHECK(r.found.image.file_size == sample.built.file.size());
  const auto builds = parse_builds(
      "schema = 1\n[[build]]\nkey = \"9.8.7.0-ww\"\napp = \"4.5.6\"\nfile_version = \"9.8.7.0\"\n"
      "product_name = \"INVENTED GAME\"\nregion = \"ww\"\ntime_date_stamp = " +
      std::to_string(r.image.time_date_stamp) + "\nsize_of_image = " + std::to_string(r.image.size_of_image) +
      "\nlayout = \"layouts/a.toml\"\nstatus = \"supported\"\n");
  REQUIRE(builds.has_value());
  const Run known = run(sample, kSampleLeads, kRecipes, &*builds);
  if (r.image.version && r.image.version->file_version == std::array<std::uint16_t, 4>{9, 8, 7, 0}) {
    CHECK(known.found.image.known_build);
  } else {
    CHECK_FALSE(known.found.image.known_build);
  }
}

TEST_CASE("the run is to read first when the count is outside its range, or there is no recipe") {
  const Sample sample = build_sample();
  std::string few(kRecipes);
  few.replace(few.find("[1, 64]"), 7, "[1, 4]");
  const Run above = run(sample, kSampleLeads, few);
  CHECK(above.found.accessor.expect == lodestar::Expect::Above);
  CHECK_FALSE(lodestar::complete(above.found));
  std::string many(kRecipes);
  many.replace(many.find("[1, 64]"), 7, "[20, 64]");
  CHECK(run(sample, kSampleLeads, many).found.accessor.expect == lodestar::Expect::Below);
  const Run none = run(sample, kSampleLeads, "schema = 1\n");
  CHECK_FALSE(none.found.accessor.recipe);
  CHECK(none.found.accessor.hits == 0);
  CHECK_FALSE(lodestar::complete(none.found));
  // The classes and the table do not need the recipe.
  CHECK_FALSE(none.found.classes.empty());
}

TEST_CASE("a trial's steps that changed nothing are told by the press before them; a look and a learning never are") {
  lodestar::TrialsFound f;
  CHECK(f.idle() == 0);
  // what, press, begun, ended, why, refused, opened, lines, learned, after its press
  const auto add = [&](std::uint32_t what, std::uint32_t mark, std::uint32_t opened) {
    f.spans.insert(f.spans.end(), {what, mark, 1, 1, 0, 0, opened, 0, 0, 70});
  };
  add(0, 1, 0);
  add(2, 2, 0);
  add(14, 4, 0);
  add(15, 6, 1);
  add(15, 8, 0);
  CHECK(f.idle() == ((1u << 4) | (1u << 8)));
  add(12, 40, 0);  // past the word's bits
  CHECK(f.idle() == ((1u << 4) | (1u << 8)));
}

TEST_CASE("the report is numbers, words and labels: it lints clean, and its vocabulary has no key for bytes") {
  const Run r = run(build_sample(), kSampleLeads);
  const auto text = lodestar::write_report(r.found);
  if (!text.has_value()) MESSAGE(report::describe(text.error()));
  REQUIRE(text.has_value());
  const report::Vocabulary* known[] = {&lodestar::vocabulary()};
  const auto linted = report::lint(*text, known);
  if (!linted.has_value()) {
    for (const report::Problem& p : linted.error()) MESSAGE(report::describe(p));
  }
  CHECK(linted.has_value());
  CHECK(text->find("\"report\": \"lodestar\"") != std::string::npos);
  CHECK(text->find("\"schema\": 58") != std::string::npos);
  CHECK(text->size() < report::kMaxReportBytes);
  // The read round's report may be large (the owner's words, 2026-11-24 and O211): with the sheet scan's numbers at
  // their most, two objects of 2,048 each and every number as long as it can be, it is far past 256 KiB, is
  // written, and lints. (The twentieth round's two runs in the game lost their report to the smaller limit.)
  {
    lodestar::Found big = r.found;
    lodestar::SheetFound sheet;
    sheet.phase_passes.assign(lodestar::SheetScan::kPhases, 7);
    for (std::uint32_t which = 0; which < 2; ++which) {
      lodestar::SheetObject o;
      o.which = which;
      o.there = true;
      o.bytes = lodestar::SheetScan::kSpan;
      o.fields_total = 16000;
      for (std::uint32_t i = 0; i < lodestar::SheetScan::kListed; ++i) {
        o.fields.push_back(lodestar::SheetField{0xF000 + i * 4, lodestar::SheetScan::kMost,
                                                lodestar::SheetScan::kMost, 8, 63});
      }
      for (std::uint32_t i = 0; i < lodestar::SheetScan::kListedTexts; ++i) {
        o.texts.push_back(lodestar::SheetText{0xF000 + i * 64, 9});
      }
      sheet.objects.push_back(std::move(o));
    }
    big.sheet = std::move(sheet);
    const auto wide = lodestar::write_report(big);
    if (!wide.has_value()) MESSAGE(report::describe(wide.error()));
    REQUIRE(wide.has_value());
    CHECK(wide->size() > report::kMaxReportBytes);
    // Room for the rest of a round at its largest so far (the nineteenth's report was 249 KB).
    CHECK(wide->size() + (250u << 10) < lodestar::vocabulary().max_bytes);
    CHECK(report::lint(*wide, known).has_value());
    CHECK(lodestar::vocabulary().max_bytes == report::kMaxLargeReportBytes);
  }
  // The thirty-fourth round's part (schema 35): the talk as events, written only where the plan asked for it, each
  // row with its kind's own keys and no other, and the counts by span as long as the round's spans.
  {
    lodestar::Found with = r.found;
    lodestar::WorldRead world;
    world.calls_by.assign(4, 1);
    CHECK(lodestar::write_report(with).value_or(std::string("talk_events")).find("talk_events") == std::string::npos);
    with.world = world;
    CHECK(lodestar::write_report(with).value_or(std::string("talk_events")).find("talk_events") == std::string::npos);
    lodestar::WorldEvents& e = world.events;
    e.on = true;
    e.rules = 41;
    e.line_rule = true;
    e.steps = 9;
    e.rows[0] = {lodestar::WorldEvent::kTalkStarted, 1, 250, 0, 0, 0, 0, true, 0};
    e.rows[1] = {lodestar::WorldEvent::kLineStarted, 1, 250, 41001, 0xFFFF'FFFF'1040'0007ull, 11000001, 52300000, false, 0};
    e.rows[2] = {lodestar::WorldEvent::kLineEnded, 2, 40, 41001, 0xFFFF'FFFF'1040'0007ull, 11000001, 52300000, false, 0};
    e.rows[3] = {lodestar::WorldEvent::kTalkEnded, 2, 40, 0, 0, 0, 0, false, 1900};
    e.n = 4;
    e.offer_asked = 9;
    e.offer_read_by[1] = 5;
    e.offer_shown_by[1] = 5;
    e.kinds[0] = {3, 1, 5, 5};
    e.hands[0] = {0xFFFF'FFFF'1040'0007ull, 11000001, 52300000, 1, 5};
    with.world = world;
    const auto told = lodestar::write_report(with);
    if (!told.has_value()) MESSAGE(report::describe(told.error()));
    REQUIRE(told.has_value());
    const auto ok = report::lint(*told, known);
    if (!ok.has_value()) {
      for (const report::Problem& p : ok.error()) MESSAGE(report::describe(p));
    }
    CHECK(ok.has_value());
    for (const std::string_view word : {"\"talk_events\"", "\"event\": \"talk_started\"", "\"event\": \"line_started\"",
                                        "\"event\": \"line_ended\"", "\"event\": \"talk_ended\"", "\"held_ms\": 1900",
                                        "\"since_mark_ms\": 250", "\"line_number\": 41001", "\"record\": true",
                                        "\"line_rule\": true", "\"offer_kinds\"", "\"hands\"", "\"shown\": 5"}) {
      CAPTURE(word);
      CHECK(told->find(word) != std::string::npos);
    }
    // Four spans, so four counts in each list by span.
    const std::size_t at = told->find("\"offer_read_by\"");
    REQUIRE(at != std::string::npos);
    const std::size_t close = told->find(']', at);
    REQUIRE(close != std::string::npos);
    CHECK(std::count(told->begin() + static_cast<std::ptrdiff_t>(at), told->begin() + static_cast<std::ptrdiff_t>(close), ',') == 3);
    // The thirty-fifth round's part (schema 36): the menus by family, only where the plan asked for the leads: a
    // row for each value a lead took in a span, its two halves apart; and the talk's second end among the events.
    CHECK(told->find("\"menu_leads\"") == std::string::npos);
    e.rows[4] = {lodestar::WorldEvent::kTalkFree, 3, 120, 0, 0, 0, 0, false, 31000};
    e.n = 5;
    lodestar::WorldMenuLeads& m = e.menus;
    m.on = true;
    m.asked = 9;
    m.read[0] = 9;
    m.read[3] = 9;
    m.rows[0] = {0, 1, 5, 0x101, 0, 400};
    m.rows[1] = {1, 2, 4, 0x5'0000'0002ull, 100, 400};
    m.rows[2] = {2, 2, 4, 0, 100, 400};
    m.rows[3] = {3, 2, 4, 0x80004, 100, 400};
    m.n = 4;
    with.world = world;
    const auto families = lodestar::write_report(with);
    if (!families.has_value()) MESSAGE(report::describe(families.error()));
    REQUIRE(families.has_value());
    const auto clean = report::lint(*families, known);
    if (!clean.has_value()) {
      for (const report::Problem& p : clean.error()) MESSAGE(report::describe(p));
    }
    CHECK(clean.has_value());
    for (const std::string_view word : {"\"event\": \"talk_free\"", "\"held_ms\": 31000", "\"menu_leads\"",
                                        "\"leads_asked\": 9", "\"menu_lead\": \"menus.menu_up\"", "\"value\": 257",
                                        "\"menu_lead\": \"menus.npc_menu\"", "\"value_high\": 5",
                                        "\"menu_lead\": \"hud_leads.hud_state\"", "\"menu_lead\": \"menus.open_kinds\"",
                                        "\"value\": 524292", "\"first_ms\": 100", "\"last_ms\": 400"}) {
      CAPTURE(word);
      CHECK(families->find(word) != std::string::npos);
    }
  }
  // The thirty-sixth round's part (schema 37; its menus, moments and pictures schema 38): the foes watch, written only where the round kept a tally. A row
  // leaves out what was not read; the flags come by the game's numbers; and with every row filled and every number
  // as long as it can be, the report is written and lints, with room for the rest of a round.
  {
    lodestar::Found with = r.found;
    const auto none = lodestar::write_report(with);
    REQUIRE(none.has_value());
    CHECK(none->find("\"foes\"") == std::string::npos);
    auto foes = std::make_shared<en::gal::WorldFoes>();
    foes->on = true;
    foes->looks = 40;
    foes->looks_read = 38;
    foes->head_most = 0x3000;
    foes->children_most = 77;
    foes->place_n = 2;
    foes->places[0].behind = -1;
    foes->places[0].at = 0x18;
    foes->places[0].episodes = 1;
    foes->places[1].behind = 0x240;
    foes->places[1].at = 0x30;
    foes->places[1].kind = en::gal::FoesLook::kEntity;
    foes->places[1].episodes = 1;
    foes->places[1].dropped = 3;
    foes->episode_n = 2;
    en::gal::WorldFoes::Episode& felled = foes->episodes[0];
    felled.place = 0;
    felled.entity = 14000800;
    felled.param = 47100038;
    felled.first_ms = 61000;
    felled.last_ms = 93000;
    felled.gone_ms = 93200;
    felled.looks = 160;
    felled.hp_read = true;
    felled.hp_first = 2100;
    felled.hp_max = 2100;
    felled.hp_gone_read = true;
    felled.self_hp_read = true;
    felled.self_hp_gone = 412;
    felled.block = 0x0A00'0000u;
    felled.hour = 9;
    felled.minute = 30;
    felled.hour_gone = 9;
    felled.minute_gone = 31;
    felled.outcome = en::gal::WorldFoes::kFelled;
    felled.words[17] = 904700000;
    felled.words_have = 0xFFFF'FFFFu;
    felled.words_still = 0x0002'0000u;
    felled.words_out = 0x0000'0300u;
    foes->words_unguarded = 5;
    foes->dead_health = {1, 200, 30, 2};
    foes->odd_dead_n = 1;
    foes->blow_n = 1;
    foes->blows[0] = {5400, 14000800, 47100038, 900, 640};
    foes->odd_dead[0].handle = 0x1234'5678'9ABC'DEF0ull;
    foes->odd_dead[0].param = 47100038;
    foes->odd_dead[0].dead = true;
    foes->odd_dead[0].looks = 2;
    foes->odd_dead[0].dist_dm = 870;
    foes->look_us = 91;
    foes->look_most_us = 92;
    foes->look_bytes = 93;
    foes->look_bytes_most = 94;
    foes->look_copies = 95;
    foes->gap_most_ms = 96;
    foes->gaps_half_s = 97;
    foes->gaps_one_s = 98;
    foes->gaps_away = 99;
    foes->flag_changes[1] = 41;
    foes->words_text = 6;
    foes->words_name = 7;
    foes->words_account = 8;
    en::gal::WorldFoes::Episode& open = foes->episodes[1];
    open.place = 1;
    open.first_ms = 95000;
    open.last_ms = 95200;
    open.looks = 2;
    foes->flags_asked = 5;
    foes->flag_reads = 12;
    foes->flag_valid[0] = foes->flag_valid[1] = true;
    foes->flag_first[1] = true;
    foes->flag_now[0] = foes->flag_now[1] = true;
    foes->changes[0] = {0, true, false, 93400, 9, 31};
    foes->change_n = 1;
    with.foes = foes;
    with.foe_flags = {{10000800, en::gal::FoeFlagTold::kDefeated},
                      {9100, en::gal::FoeFlagTold::kGlobal},
                      {9290, en::gal::FoeFlagTold::kBarInUse},
                      {310, en::gal::FoeFlagTold::kWorld},
                      {3745, en::gal::FoeFlagTold::kJob}};
    const auto told = lodestar::write_report(with);
    if (!told.has_value()) MESSAGE(report::describe(told.error()));
    REQUIRE(told.has_value());
    const auto ok = report::lint(*told, known);
    if (!ok.has_value()) {
      for (const report::Problem& p : ok.error()) MESSAGE(report::describe(p));
    }
    CHECK(ok.has_value());
    for (const std::string_view word :
         {"\"foes\"", "\"foe_looks\": 40", "\"in_head\": true", "\"behind\": 576", "\"named_by\": \"entity_id\"",
          "\"dropped\": 3", "\"entity_id\": 14000800", "\"gone_ms\": 93200", "\"hp_first\": 2100", "\"hp_gone\": 0",
          "\"self_hp_gone\": 412", "\"block_id\": 167772160", "\"hour_gone\": 9", "\"outcome\": \"felled\"",
          "\"outcome\": \"open\"", "904700000", "\"words_still\": 131072", "\"words_out\": 768",
          "\"words_unguarded\": 5", "\"look_us\": 91", "\"look_most_us\": 92", "\"look_bytes\": 93",
          "\"look_bytes_most\": 94", "\"look_copies\": 95", "\"words_text\": 6", "\"name_hits\": 7", "\"account_hits\": 8",
          "\"flag\": 10000800",
          "\"flag_kind\": \"bar_in_use\"", "\"flag_kind\": \"world\"", "\"flag_kind\": \"job\"", "\"changes_seen\": 41",
          "\"gap_most_ms\": 96", "\"gaps_half_s\": 97", "\"gaps_one_s\": 98", "\"gaps_away\": 99",
          "\"answered\": false", "\"set_first\": true", "\"at_ms\": 93400",
          "\"at_ms\": 5400", "\"hp_before\": 900", "\"hp_after\": 640", "\"blows_more\": 0",
          "\"words_cut\": false"}) {
      CAPTURE(word);
      CHECK(told->find(word) != std::string::npos);
    }
    // The open episode read no health and no clock: none of those keys is written for it.
    const std::size_t second = told->find("\"first_ms\": 95000");
    REQUIRE(second != std::string::npos);
    const std::string_view rest = std::string_view(*told).substr(second, told->find("\"outcome\"", second) - second);
    CHECK(rest.find("hp_") == std::string_view::npos);
    CHECK(rest.find("hour") == std::string_view::npos);
    CHECK(rest.find("gone_ms") == std::string_view::npos);
    // With the words left out, the report says so and holds none.
    with.foes_words_cut = true;
    const auto cut = lodestar::write_report(with);
    REQUIRE(cut.has_value());
    CHECK(cut->find("\"words_cut\": true") != std::string::npos);
    CHECK(cut->find("near_words") == std::string::npos);
    with.foes_words_cut = false;
    // Without the menus, the moments' list is empty and there is no section for the menus or the pictures.
    CHECK(told->find("\"foe_moments\": []") != std::string::npos);
    CHECK(told->find("\"foe_menus\"") == std::string::npos);
    CHECK(told->find("\"pictures\"") == std::string::npos);
    // The menus beside the foes, the round's moments and the launcher's counts of its pictures (K264).
    {
      namespace pw = en::proto::watch;
      auto pictured = std::make_shared<en::gal::WorldFoes>(*foes);
      pictured->menus_on = true;
      pictured->menus_asked = 40;
      pictured->menus_failed = 1;
      pictured->menus_read = {39, 39, 38, 40};
      pictured->menu_rows[0] = {0, 30, 0x0100'0000u, 200, 6000};
      pictured->menu_rows[1] = {2, 9, 0x5'0000'0003ull, 200, 1800};
      pictured->menu_rows[2] = {3, 4, 0x100, 6200, 6800};
      pictured->menu_row_n = 3;
      pictured->menu_rows_more = 2;
      pictured->menu_states[0] = {0, 1, 0, 3, 30, 200, 6000, 1, 0};
      pictured->menu_states[1] = {0x100, 2, 0xFFFF'FFFFu, 0, 4, 6200, 6800, 1, 1};
      pictured->menu_state_n = 2;
      pictured->menu_states_more = 7;
      pictured->moments[0] = {5100, static_cast<std::uint8_t>(pw::kMomentFlag), true, 2};
      pictured->moments[1] = {6800, static_cast<std::uint8_t>(pw::kMomentMenu), true, 1};
      pictured->moments[2] = {7000, static_cast<std::uint8_t>(pw::kMomentHealthZero), true, 0};
      pictured->moments[3] = {7000, static_cast<std::uint8_t>(pw::kMomentEpisodeClose), false, 5};
      // The second's reference: where and when it was and who was near; the others read none.
      {
        en::gal::WorldFoes::Moment& m = pictured->moments[1];
        m.block = 0x3C2A'2400u;
        m.hour = 21;
        m.minute = 7;
        m.hp_read = true;
        m.hp = 1234;
        m.near_n = 3;
        m.nearest[0] = {11'000'701, 30'100'000, 18, true, false};
        m.nearest[1] = {0, 30'200'000, 240, false, true};
        m.nearest[2] = {11'000'703, 0, en::gal::WorldFoes::kNoDistance, true, true};
        // ... whom the places named at its look (K300, 4b) ...
        m.named_n = 2;
        m.named[0] = {3, 11'000'701};
        m.named[1] = {5, 0};
        // ... and what its picture cost the launcher (K279).
        m.pictured = true;
        m.copy_us = 31'000;
        m.encode_us = 42'000;
      }
      // K279's two kinds: two seconds on from the fourth row, and a steady one, which is about no row.
      pictured->moments[4] = {9000, static_cast<std::uint8_t>(pw::kMomentAfter), true, 3};
      pictured->moments[5] = {39'000, static_cast<std::uint8_t>(pw::kMomentSteady), true, 0};
      pictured->moments[6] = {41'000, static_cast<std::uint8_t>(pw::kMomentAfter), true,
                              en::gal::WorldFoes::kNoRow};
      // A focused job's moment at a press (K303): which press it was.
      pictured->moments[7] = {50'000, static_cast<std::uint8_t>(pw::kMomentPress), true, 2};
      pictured->moment_n = 8;
      pictured->held_over = 19;
      pictured->moments_more = 11;
      pictured->moments_by[pw::kMomentFlag] = 12;
      pictured->moments_told[pw::kMomentMenu] = 13;
      pictured->moments_held[pw::kMomentEpisode] = 14;
      pictured->pictures = {true, pw::kShotsCopy, 21, 22, 23, 24, 25, 26, 2600, 27, 20, 61'000, 82'000, 600'000,
                            800'000};
      with.foes = pictured;
      const auto shown = lodestar::write_report(with);
      if (!shown.has_value()) MESSAGE(report::describe(shown.error()));
      REQUIRE(shown.has_value());
      const auto fine = report::lint(*shown, known);
      if (!fine.has_value()) {
        for (const report::Problem& p : fine.error()) MESSAGE(report::describe(p));
      }
      CHECK(fine.has_value());
      for (const std::string_view word :
           {"\"foe_menus\"", "\"menus_asked\": 40", "\"menus_failed\": 1", "\"menu_rows_more\": 2",
            "\"menu_lead\": \"menus.menu_up\"", "\"value\": 16777216", "\"menu_lead\": \"hud_leads.hud_state\"",
            "\"value_high\": 5", "\"menu_lead\": \"menus.open_kinds\"", "\"looks_found\": 30", "\"last_ms\": 6800",
            "\"kinds_kept\": 256", "\"menu_up_byte\": 2", "\"npc_menu\": 4294967295", "\"hud_bits\": 3",
            "\"stood\": 1", "\"told_n\": 1", "\"menu_states_more\": 7",
            "\"moment\": \"flag\"", "\"flag\": 9290", "\"moment\": \"menu\"", "\"state_row\": 1",
            "\"moment\": \"health_zero\"", "\"moment\": \"episode_close\"", "\"place\": 5", "\"told\": false",
            "\"moments_more\": 11", "\"moments_by\"", "\"moments_told\"", "\"moments_held\"",
            "\"block_id\": 1009394688", "\"hour\": 21", "\"minute\": 7", "\"self_hp\": 1234",
            "\"named_places\": [3, 5]", "\"named_entities\": [11000701, 0]", "\"named_places\": []",
            "\"moment\": \"press\"", "\"press\": 2", "\"held_over\": 19",
            "\"near_entities\": [11000701, 0, 11000703]", "\"near_kind_ids\": [30100000, 30200000, 0]",
            "\"near_dm\": [18, 240, 65535]", "\"near_on_screen\": 5", "\"near_dead\": 6",
            "\"near_entities\": []", "\"near_on_screen\": 0",
            "\"pictures\"", "\"pictures_by\": \"copy\"", "\"taken\": 21", "\"no_rate\": 22", "\"no_cap\": 23",
            "\"no_front\": 24", "\"no_capture\": 25", "\"no_cover\": 26", "\"kib\": 2600",
            "\"moment\": \"after\"", "\"of_row\": 3", "\"moment\": \"steady\"", "\"copy_us\": 31000",
            "\"encode_us\": 42000", "\"no_system\": 27", "\"timed\": 20", "\"copy_us_mean\": 30000",
            "\"copy_us_most\": 61000", "\"encode_us_mean\": 40000", "\"encode_us_most\": 82000"}) {
        CAPTURE(word);
        CHECK(shown->find(word) != std::string::npos);
      }
      // The main player's health at nothing is about no row: no key names one.
      const std::size_t zero = shown->find("\"moment\": \"health_zero\"");
      REQUIRE(zero != std::string::npos);
      const std::string_view its = std::string_view(*shown).substr(zero, shown->find('}', zero) - zero);
      CHECK(its.find("\"place\"") == std::string_view::npos);
      CHECK(its.find("state_row") == std::string_view::npos);
      // ... and it read no reference: no block, no clock, no health.
      CHECK(its.find("block_id") == std::string_view::npos);
      CHECK(its.find("hour") == std::string_view::npos);
      CHECK(its.find("self_hp") == std::string_view::npos);
      // A steady moment is about no row either, and an "after" whose moment was not kept names none; one cost
      // was written, the second row's.
      const std::size_t steady = shown->find("\"moment\": \"steady\"");
      REQUIRE(steady != std::string::npos);
      const std::string_view rest = std::string_view(*shown).substr(steady);
      CHECK(rest.substr(0, rest.find('}')).find("\"place\"") == std::string_view::npos);
      CHECK(rest.find("of_row") == std::string_view::npos);
      CHECK(shown->find("\"copy_us\"") == shown->rfind("\"copy_us\""));
      with.foes = foes;
    }

    {
      // The tables' survey (K303): rows of numbers and the walker's costs; a store that was not there says so.
      lodestar::TablesFound t;
      t.passes = 2;
      t.asked = 3;
      t.pass_ms = {900, 2100};
      t.pass_copies = {41'000, 40'950};
      t.copies = 81'950;
      t.refused = 4;
      t.cuts = 5;
      t.dropped = 6;
      t.differ = 7;
      t.capped = true;
      t.ids_kept = 3'900'000;
      t.text.there = true;
      t.text.span = 0x4000;
      t.text.lists = {0, 0x10, 8, 24, 0x18, 24, 4, 0};
      t.text.counts = {0x18, 4, 24};
      t.text.shapes = {1, 4, 8, 12, 0, 0x10, 0, 0, 3};
      t.text.paths = {1, 0xFFFFFFFFu, 0xFFFFFFFFu, 4};
      t.text.stored = {1, 4, 4, 4};
      t.text.rows = {0, 3, 1, 0, 0, 2, 40, 100, 139, 38};
      t.text.rows_more = 8;
      t.text.samples.push_back({2, 0, 3, {2, 0, 0x30, 0}, {12, 9, 1}});
      t.text.tables = 4;
      t.text.nulls = 19;
      t.text.failed = 1;
      t.text.items = 9;
      t.text.strings = 5'000'000'000ull;
      t.text.present = 4'999'999'000ull;
      t.text.searches = 10;
      t.text.shape_searches = 11;
      t.text_lookups = {1, 9000, 0, 7, 2, 1};
      t.param_lookups = {81'100, 6, 0};
      t.text_wanted = 12;
      t.param_wanted = 13;
      t.names.emplace();
      t.names->tables = {18, 1, 700, 650, 1000, 99'000};
      t.names->sheets = {1, 48, 7000, 0x300, 7000, 13};
      t.names->fields = {0, 0x20, 5000, 1990, 4, 6, 400, 0, 0};
      t.names->by = {0, 0x20, 0, 1990};
      t.names->answers = {1, 81'100, 0, 0x20, 1101, 0, 12, 0, 2, 0, 0xFFFFFFFFu, 0xFFFFFFFFu, 9100, 0xFFFFFFFFu, 0xFFFF, 0};
      t.names->verdict = 1;
      t.names->sheet = 2;
      t.names->at = 0x24;
      t.names->bars_wanted = 14;
      t.names->left = 15;
      t.text_ranges = {429, 6100, 6199, 429, 6500, 6500};
      t.text_ranges_more = 16;
      with.tables = t;
      lodestar::LayoutFound layout;
      layout.looks = 710;
      layout.looks_by = {600, 110};
      layout.rows = {40, 0, 3, 700, 5, 3, 2, 4, 1};
      layout.stands = {0, 1, 250, 900, 13, 3, 0, 17, 18};
      layout.took_us = 91'000;
      layout.most_us = 420;
      with.layout = layout;
      lodestar::SmallFound small;
      small.looks = 700;
      small.absent = 2;
      small.looks_by = {600, 100};
      small.words = {0, 0xC0, 10, 1, 3, 0};
      small.events = {200, 0, 0, 0xC0, 1, 3};
      small.events_more = 9;
      with.small = small;
      const auto shown = lodestar::write_report(with);
      if (!shown.has_value()) MESSAGE(report::describe(shown.error()));
      REQUIRE(shown.has_value());
      const auto fine = report::lint(*shown, known);
      if (!fine.has_value()) {
        for (const report::Problem& p : fine.error()) MESSAGE(report::describe(p));
      }
      CHECK(fine.has_value());
      for (const std::string_view word :
           {"\"tables\"", "\"table_passes\": 2", "\"asked\": 3", "\"pass_ms\": [900, 2100]",
            "\"pass_copies\": [41000, 40950]", "\"table_copies\": 81950", "\"table_refused\": 4",
            "\"table_cuts\": 5", "\"table_dropped\": 6", "\"differ\": 7", "\"capped\": true",
            "\"ids_kept\": 3900000", "\"text_store\"", "\"there\": true", "\"span\": 16384",
            "\"table_lists\": [0, 16, 8, 24, 24, 24, 4, 0]", "\"counts\": [24, 4, 24]",
            "\"shapes\": [1, 4, 8, 12, 0, 16, 0, 0, 3]", "\"paths\": [1, 4294967295, 4294967295, 4]",
            "\"stored\": [1, 4, 4, 4]", "\"rows\": [0, 3, 1, 0, 0, 2, 40, 100, 139, 38]", "\"rows_more\": 8",
            "\"what\": 2", "\"list\": 0", "\"slot\": 3", "\"sample_words\": [2, 0, 48, 0]",
            "\"runs\": [12, 9, 1]", "\"tables_found\": 4", "\"nulls\": 19", "\"failed\": 1", "\"items\": 9",
            "\"strings\": 5000000000", "\"present\": 4999999000", "\"searches\": 10",
            "\"shape_searches\": 11", "\"param_store\"", "\"there\": false",
            "\"text_lookups\": [1, 9000, 0, 7, 2, 1]", "\"param_lookups\": [81100, 6, 0]",
            "\"text_wanted\": 12", "\"param_wanted\": 13", "\"names_search\"",
            "\"name_tables\": [18, 1, 700, 650, 1000, 99000]", "\"name_sheets\": [1, 48, 7000, 768, 7000, 13]",
            "\"name_fields\": [0, 32, 5000, 1990, 4, 6, 400, 0, 0]", "\"name_fields_by\": [0, 32, 0, 1990]",
            "\"name_answers\": [1, 81100, 0, 32, 1101, 0, 12, 0, 2, 0, 4294967295, 4294967295, 9100, 4294967295, 65535, 0]",
            "\"name_verdict\": 1", "\"name_sheet\": 2", "\"name_at\": 36", "\"name_bars_wanted\": 14", "\"names_left\": 15", "\"small_watch\"", "\"small_looks\": 700",
            "\"text_ranges\": [429, 6100, 6199, 429, 6500, 6500]", "\"text_ranges_more\": 16",
            "\"layout_reads\"", "\"layout_looks\": 710", "\"layout_looks_by\": [600, 110]",
            "\"layout_rows\": [40, 0, 3, 700, 5, 3, 2, 4, 1]",
            "\"layout_stands\": [0, 1, 250, 900, 13, 3, 0, 17, 18]", "\"layout_us\": 91000",
            "\"layout_us_most\": 420",
            "\"small_absent\": 2", "\"small_looks_by\": [600, 100]", "\"small_words\": [0, 192, 10, 1, 3, 0]",
            "\"small_events\": [200, 0, 0, 192, 1, 3]", "\"small_events_more\": 9"}) {
        CAPTURE(word);
        CHECK(shown->find(word) != std::string::npos);
      }
      with.tables.reset();
      with.small.reset();

      // The trials that change something for a moment (O268): counts alone.
      lodestar::TrialsFound trials;
      trials.looks = 1200;
      trials.stopped = true;
      trials.sheet = 2;
      trials.sound = {2, 1, 9'500, 2, 3'200};
      trials.spans = {0, 1, 1, 1, 0, 0, 1, 0, 0, 15'040};
      trials.places = {0, 1, 3, 10'001, 9'400, 9'990, 12, 9'978, 40};
      trials.lines = {2, 1, 1, 0, 2'480, 2, 2, 2, 2'500, 3'110};
      with.trials = trials;
      const auto tried = lodestar::write_report(with);
      REQUIRE(tried.has_value());
      for (const std::string_view word :
           {"\"trials\"", "\"trial_looks\": 1200", "\"trial_stopped\": true", "\"trial_sheet\": 2",
            "\"trial_sound\": [2, 1, 9500, 2, 3200]",
            "\"trial_spans\": [0, 1, 1, 1, 0, 0, 1, 0, 0, 15040]",
            "\"trial_places\": [0, 1, 3, 10001, 9400, 9990, 12, 9978, 40]",
            "\"trial_lines\": [2, 1, 1, 0, 2480, 2, 2, 2, 2500, 3110]"}) {
        CAPTURE(word);
        CHECK(tried->find(word) != std::string::npos);
      }
      with.trials.reset();
      // The points that move with a body (package 64): counts alone.
      lodestar::PointsFound points;
      points.looks = 900;
      points.subjects = 2;
      points.objects = 70'000;
      points.points = 41;
      points.changes = 5'000;
      points.breaks = 3;
      points.walked = {0, 0, 7, 60'000, 6, 12, 30, 1};
      points.left = 2;
      points.probes_most = 9;
      points.under_way = {1, 400, 9'000, 7};
      with.points = points;
      const auto moving = lodestar::write_report(with);
      REQUIRE(moving.has_value());
      for (const std::string_view word :
           {"\"point_looks\": 900", "\"point_subjects\": 2", "\"point_objects\": 70000", "\"points_held\": 41",
            "\"point_changes\": 5000", "\"point_breaks\": 3", "\"point_full\": false",
            "\"point_walks\": [0, 0, 7, 60000, 6, 12, 30, 1]", "\"point_left\": 2", "\"point_probes_most\": 9",
            "\"point_under_way\": [1, 400, 9000, 7]"}) {
        CAPTURE(word);
        CHECK(moving->find(word) != std::string::npos);
      }
      with.points.reset();
      // The numbers that turn with the view (package 70): counts alone.
      lodestar::TurnsFound turns;
      turns.looks = 1'200;
      turns.stage = 4;
      turns.again = 2;
      turns.statics = 310;
      turns.kept_bytes = 90'000'000;
      turns.deepest = true;
      turns.followed = 77;
      turns.holders = 31;
      turns.turned = 290;
      turns.walked = {190'000, 180'000, 4, 1, 60, 58, 2, 1, 900, 900, 0, 0};
      turns.by_depth = {2, 270, 4'000};
      turns.passes = {1, 180'000, 3, 5'100, 0, 0};
      turns.by_marks = turns.missed = true;
      turns.stirs = 4'321;
      with.turns = turns;
      const auto turning = lodestar::write_report(with);
      REQUIRE(turning.has_value());
      for (const std::string_view word :
           {"\"turn_looks\": 1200", "\"turn_stage\": 4", "\"turn_again\": 2", "\"turn_statics\": 310",
            "\"turn_kept_bytes\": 90000000", "\"turn_deepest\": true", "\"turn_followed\": 77", "\"turn_holders\": 31",
            "\"turn_degrees\": 290", "\"turn_full\": false", "\"turn_walks\": [190000, 180000, 4, 1, 60, 58, 2, 1, 900, 900, 0, 0]",
            "\"turn_by_depth\": [2, 270, 4000]", "\"turn_passes\": [1, 180000, 3, 5100, 0, 0]",
            "\"turn_by_marks\": true", "\"turn_missed\": true", "\"turn_stirs\": 4321"}) {
        CAPTURE(word);
        CHECK(turning->find(word) != std::string::npos);
      }
      with.turns.reset();
      // The talk's words as EldenNet's own reader proved them (package 65): counts alone.
      lodestar::WordsFound words;
      words.looks = 800;
      words.ready_looks = 12;
      words.state = 2;
      words.lines = 9;
      words.read = 7;
      words.no_text = 1;
      words.wordless = 1;
      words.units_most = 88;
      words.tables = {360, 7};
      with.words = words;
      const auto told = lodestar::write_report(with);
      REQUIRE(told.has_value());
      for (const std::string_view word :
           {"\"talk_words\"", "\"words_looks\": 800", "\"words_ready_looks\": 12", "\"words_state\": 2", "\"words_lines\": 9",
            "\"words_read\": 7", "\"words_no_text\": 1", "\"words_wordless\": 1", "\"words_unread\": 0",
            "\"words_units_most\": 88", "\"words_tables\": [360, 7]"}) {
        CAPTURE(word);
        CHECK(told->find(word) != std::string::npos);
      }
      with.words.reset();
    }

    // Every row filled, every number at its longest.
    auto full = std::make_shared<en::gal::WorldFoes>();
    full->on = true;
    full->place_n = en::gal::WorldFoes::kPlaces;
    for (auto& p : full->places) {
      p.behind = 0xFFF8;
      p.at = 0x3FC;
      p.episodes = p.dropped = 0xFFFF'FFFFu;
    }
    full->episode_n = en::gal::WorldFoes::kEpisodes;
    for (auto& e : full->episodes) {
      e.place = 63;
      e.entity = e.param = e.looks = e.hp_first = e.hp_last = e.hp_least = e.hp_max = e.hp_gone = 0xFFFF'FFFFu;
      e.self_hp_gone = e.block = e.words_have = e.words_still = e.words_out = 0xFFFF'FFFFu;
      e.first_ms = e.last_ms = e.gone_ms = 99'999'999'999ull;  // three years of milliseconds
      e.hp_read = e.hp_gone_read = e.dead_seen = e.self_hp_read = e.self_zero_seen = true;
      e.hour = e.hour_gone = 23;
      e.minute = e.minute_gone = 59;
      e.outcome = en::gal::WorldFoes::kFelled;
      e.words.fill(0xFFFF'FFFFu);
    }
    full->flags_asked = en::gal::WorldFoes::kFlags;
    full->flag_valid.set();
    full->flag_changes.fill(0xFFFF'FFFFu);
    full->gap_most_ms = full->gaps_half_s = full->gaps_one_s = full->gaps_away = 99'999'999'999ull;
    full->change_n = en::gal::WorldFoes::kChanges;
    for (auto& c : full->changes) c = {255, true, true, 99'999'999'999ull, 23, 59};
    full->menus_on = true;
    full->menus_asked = full->menus_failed = full->menu_rows_more = full->menu_states_more = 99'999'999'999ull;
    full->menus_read.fill(99'999'999'999ull);
    full->menu_row_n = en::gal::WorldFoes::kMenuRows;
    for (auto& row : full->menu_rows) row = {2, 0xFFFF'FFFFu, ~std::uint64_t{0}, 99'999'999'999ull, 99'999'999'999ull};
    full->menu_state_n = en::gal::WorldFoes::kMenuStates;
    for (auto& st : full->menu_states) {
      st = {0xFFFF'FFFFu, 0xFF, 0xFFFF'FFFFu, 3, 0xFFFF'FFFFu, 99'999'999'999ull, 99'999'999'999ull, 0xFFFF'FFFFu,
            0xFFFF'FFFFu};
    }
    full->moment_n = en::gal::WorldFoes::kMoments;
    for (auto& m : full->moments) {
      m = {99'999'999'999ull, 4, false, 63, 0xFFFF'FFFFu, 23, 59, true, 0xFFFF'FFFFu, 6};
      m.nearest.fill({0xFFFF'FFFFu, 0xFFFF'FFFFu, 0xFFFE, true, true});
      m.pictured = true;
      m.copy_us = m.encode_us = 0xFFFF'FFFFu;
    }
    full->moments_more = 99'999'999'999ull;
    full->blow_n = en::gal::WorldFoes::kBlows;
    full->blows.fill({99'999'999'999ull, 0xFFFF'FFFFu, 0xFFFF'FFFFu, 0xFFFF'FFFFu, 0xFFFF'FFFFu});
    full->blows_more = ~std::uint64_t{0};
    full->moments_by.fill(0xFFFF'FFFFu);
    full->moments_told.fill(0xFFFF'FFFFu);
    full->moments_held.fill(0xFFFF'FFFFu);
    full->pictures = {true, 2, 0xFFFF'FFFFu, 0xFFFF'FFFFu, 0xFFFF'FFFFu, 0xFFFF'FFFFu, 0xFFFF'FFFFu, 0xFFFF'FFFFu,
                      0xFFFF'FFFFu, 0xFFFF'FFFFu, 1, 0xFFFF'FFFFu, 0xFFFF'FFFFu, ~std::uint64_t{0},
                      ~std::uint64_t{0}};
    with.foes = full;
    with.foe_flags.assign(en::gal::WorldFoes::kFlags, {0xFFFF'FFFFu, en::gal::FoeFlagTold::kEncountered});
    const auto most = lodestar::write_report(with);
    if (!most.has_value()) MESSAGE(report::describe(most.error()));
    REQUIRE(most.has_value());
    MESSAGE("the foes watch at its fullest: " << most->size() << " bytes");
    CHECK(most->size() + (600u << 10) < lodestar::vocabulary().max_bytes);
    CHECK(report::lint(*most, known).has_value());
    // And every list of a job beside it, each filled to its own cap with the widest numbers: the report is written whole.
    // (Package 55's trial lost its report to one list: a field that changed at every look, past the 4096 items that an
    // array was allowed then.)
    const std::uint32_t widest = 0xFFFF'FFFFu;
    lodestar::LayoutFound reads;
    reads.stands.assign(9 * lodestar::LayoutWatch::kMaxStands, widest);
    reads.leads_looks = 1;
    reads.leads.assign(10 * lodestar::LayoutWatch::kMaxLeads, widest);
    reads.bodies_looks = 1;
    reads.bodies.assign(lodestar::LayoutWatch::kBodyColumns * lodestar::LayoutWatch::kMaxBodies, widest);
    reads.bodies_near.assign(10, widest);
    reads.bodies_sets.assign(lodestar::LayoutWatch::kMaxBodies, 0xFF);
    with.layout = reads;
    with.small.emplace().events.assign(6 * lodestar::SmallWatch::kMaxEvents, widest);
    lodestar::TablesFound& walk = with.tables.emplace();
    walk.text.rows.assign(lodestar::TablesSeek::kRowColumns * lodestar::TablesSeek::kMaxTableRows, widest);
    walk.params.rows = walk.text.rows;
    walk.text_ranges.assign(3 * lodestar::TablesSeek::kMaxRangeRows, widest);
    walk.names.emplace().answers.assign(8 * lodestar::TablesSeek::kMaxNameAnswers, widest);
    walk.item_lookups.assign(5 * lodestar::TablesSeek::kMaxItems, widest);
    lodestar::StoresFound& items = with.stores.emplace();
    items.names.assign(7 * lodestar::StoresWatch::kMaxNames, widest);
    items.places.assign(13 * lodestar::StoresWatch::kMaxPlaces, widest);
    items.gear.assign(5 * lodestar::StoresWatch::kMaxGearRows, widest);
    items.goods.assign(5 * lodestar::StoresWatch::kMaxGoodsRows, widest);
    const auto all = lodestar::write_report(with);
    if (!all.has_value()) MESSAGE(report::describe(all.error()));
    REQUIRE(all.has_value());
    MESSAGE("and every list of a job at its cap: " << all->size() << " bytes");
    CHECK(all->size() + (1u << 20) < lodestar::vocabulary().max_bytes);
    CHECK(report::lint(*all, known).has_value());
    // A list past what an array may hold refuses the report, and says which list it was.
    with.layout->stands.assign(report::kMaxArrayItems + 1, widest);
    const auto refused = lodestar::write_report(with);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().where.starts_with("layout_reads.layout_stands["));
  }
  // Schema 2's promise: no key can carry a pattern (bytes) or a fraction; what is left is whole numbers, booleans,
  // fixed words, labels, and objects and arrays of those.
  const report::Vocabulary& v = lodestar::vocabulary();
  CHECK(v.kind == "lodestar");
  CHECK(v.schema == 58);
  for (const report::Key& k : v.keys) {
    CAPTURE(k.name);
    CHECK(k.type != report::Type::Pattern);
    CHECK(k.type != report::Type::Float);
    if (k.type == report::Type::Array) {
      CHECK(k.element != report::Type::Pattern);
      CHECK(k.element != report::Type::Float);
    }
  }
  // A report with a pattern slipped in is refused by the lint: the key does not exist.
  std::string tampered = *text;
  const std::size_t at = tampered.find("\"complete\"");
  REQUIRE(at != std::string::npos);
  tampered.insert(at, "\"bytes\": \"48 8B ?? ??\", ");
  CHECK_FALSE(report::lint(tampered, known).has_value());
}

TEST_CASE("the accessor's other shapes are counted beside it: what each reaches that the accessor's own sites do not") {
  // Two plain accessors (a, b); one with an instruction between its load and its test (g); one that compares the
  // slot where it lies (c); a second use of a's manager through the gap's shape; and a gap accessor whose class
  // object is b's (it took something else for the slot).
  using P = FakeProgram;
  Sample sample;
  P& p = sample.program;
  p.label("path", P::Rdata);
  p.ascii(P::Rdata, "invented\\core\\Lone.h");
  for (const char* n : {"a", "b", "g", "c", "x"}) {
    p.align(P::Data, 8);
    p.label(std::string("st_") + n, P::Data);
    p.u64(P::Data, 0);
    p.label(std::string("cls_") + n, P::Data);
    p.zeros(P::Data, 8);
  }
  const auto fn = [&](const std::string& name, std::initializer_list<std::uint8_t> body) {
    p.align(P::Text, 16, 0xCC);
    p.label(name, P::Text);
    p.bytes(P::Text, body);
    p.label(name + "_end", P::Text);
    p.function(name, name + "_end");
  };
  fn("getter", {0x48, 0x89, 0xC8, 0xC3});
  fn("log", {0xC3});
  // `head`: the bytes up to the slot's reference; `after`: what follows it up to the branch; `tail`: how many of
  // those bytes belong to the instruction that refers to the slot (an immediate).
  const auto accessor = [&](const std::string& name, const std::string& slot, const std::string& cls,
                            std::vector<std::uint8_t> head, std::vector<std::uint8_t> after, std::uint32_t tail = 0) {
    p.align(P::Text, 16, 0xCC);
    p.label("get_" + name, P::Text);
    p.bytes(P::Text, {0x48, 0x83, 0xEC, 0x28, 0x90});
    p.bytes(P::Text, head);
    p.rel32(P::Text, "st_" + slot, tail);
    p.bytes(P::Text, after);
    p.bytes(P::Text, {0x75, 0x18, 0x48, 0x8D, 0x0D});
    p.rel32(P::Text, "cls_" + cls);
    p.bytes(P::Text, {0xE8});
    p.rel32(P::Text, "getter");
    p.bytes(P::Text, {0x48, 0x8D, 0x15});
    p.rel32(P::Text, "path");
    p.bytes(P::Text, {0xE8});
    p.rel32(P::Text, "log");
    p.bytes(P::Text, {0x48, 0x83, 0xC4, 0x28, 0xC3});
    p.label("get_" + name + "_end", P::Text);
    p.function("get_" + name, "get_" + name + "_end");
  };
  accessor("a", "a", "a", {0x48, 0x8B, 0x05}, {0x48, 0x85, 0xC0});
  accessor("b", "b", "b", {0x48, 0x8B, 0x3D}, {0x48, 0x85, 0xFF});
  accessor("g", "g", "g", {0x48, 0x8B, 0x05}, {0x48, 0x89, 0xD1, 0x48, 0x85, 0xC0});   // a move between
  accessor("g2", "g", "g", {0x48, 0x8B, 0x05}, {0x90, 0x48, 0x85, 0xC0});              // the same manager again
  accessor("a2", "a", "a", {0x48, 0x8B, 0x05}, {0x90, 0x48, 0x85, 0xC0});              // a's, through the gap
  accessor("x", "x", "b", {0x48, 0x8B, 0x05}, {0x90, 0x48, 0x85, 0xC0});               // b's class object
  accessor("c", "c", "c", {0x48, 0x83, 0x3D}, {0x00}, 1);                              // compared where it lies
  sample.built = p.build();

  const std::string recipes = std::string(kRecipes) + R"(
[[recipe]]
id = "accessor_gap"
kind = "accessor"
steps = ["load_slot", "skip_one", "test_loaded", "branch_set_short", "address_arg1", "call_relative"]
gives = { static = 0, class = 4, getter = 5 }
path_suffix = "Lone.h"
provenance = { method = "own-derivation", evidence = "docs/ops/probes/invented.md", date = "2026-01-02" }

[[recipe]]
id = "accessor_compare"
kind = "accessor"
steps = ["compare_slot", "branch_set_short", "address_arg1", "call_relative"]
gives = { static = 0, class = 2, getter = 3 }
path_suffix = "Lone.h"
expect_matches = [2, 9]
provenance = { method = "own-derivation", evidence = "docs/ops/probes/invented.md", date = "2026-01-02" }
)";
  const Run r = run(sample, kSampleLeadsClean, recipes);
  const lodestar::AccessorFound& a = r.found.accessor;
  // The accessor's own numbers are what they were without the variants.
  CHECK(a.hits == 2);
  CHECK(a.accepted == 2);
  CHECK(a.statics_found == 2);
  CHECK(lodestar::complete(r.found));
  REQUIRE(a.variants.size() == 2);
  const lodestar::VariantFound& gap = a.variants[0];
  CHECK(gap.label == "accessor_gap");
  CHECK(gap.hits == 4);
  CHECK(gap.accepted == 4);
  CHECK(gap.expect == lodestar::Expect::Within);
  CHECK(gap.statics_found == 3);  // g's, a's and x's
  CHECK(gap.known == 1);          // a's, which the accessor's own site loads too
  CHECK(gap.agreeing == 1);       // with the same class object
  CHECK(gap.shared_class_objects == 1);  // x's class object is b's
  REQUIRE(gap.statics.size() == 2);
  CHECK(gap.statics[0].rva == p.rva("st_g"));
  CHECK(gap.statics[0].class_object == p.rva("cls_g"));
  CHECK(gap.statics[0].sites == 2);
  CHECK(gap.statics[0].witnesses == std::vector<std::uint32_t>{p.rva("get_g") + 5, p.rva("get_g2") + 5});
  CHECK(gap.statics[1].rva == p.rva("st_x"));
  const lodestar::VariantFound& compare = a.variants[1];
  CHECK(compare.label == "accessor_compare");
  CHECK(compare.hits == 1);
  CHECK(compare.expect == lodestar::Expect::Below);  // fewer places than its recipe says
  CHECK(compare.known == 0);
  REQUIRE(compare.statics.size() == 1);
  CHECK(compare.statics[0].rva == p.rva("st_c"));
  CHECK(compare.statics[0].class_object == p.rva("cls_c"));
  CHECK(compare.statics[0].witnesses == std::vector<std::uint32_t>{p.rva("get_c") + 5});
  // Every static the naming looks at: the accessor's own, then the variants' new ones.
  const std::vector<lodestar::StaticFound> all = lodestar::all_statics(a);
  REQUIRE(all.size() == 5);
  CHECK(all[0].rva == p.rva("st_a"));
  CHECK(all[2].rva == p.rva("st_g"));
  CHECK(all[4].rva == p.rva("st_c"));
  // Each new static's witness refers to it: the resolver's own check passes on a load and on a compare alike.
  const SpanSource source(sample.built.file);
  for (const lodestar::StaticFound& st : {gap.statics[0], compare.statics[0]}) {
    ItemEntry e;
    e.label = "characters";
    e.id = 1002;
    e.kind = IdKind::Static;
    e.rva = st.rva;
    e.found_by = {Recipe::Accessor};
    e.witnesses = st.witnesses;
    CHECK(check_item(r.image, source, e).ok());
  }
  // The report carries the variants as counts and places, and lints clean.
  const auto text = lodestar::write_report(r.found);
  REQUIRE(text.has_value());
  const report::Vocabulary* known[] = {&lodestar::vocabulary()};
  CHECK(report::lint(*text, known).has_value());
  CHECK(text->find("\"label\": \"accessor_gap\"") != std::string::npos);
  CHECK(text->find("\"agreeing\": 1") != std::string::npos);
}
