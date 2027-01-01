// The checks record (checks.hpp; v0.4's plan §4.1; WHY§689): one file per game build, unknown means held, a `ci:`
// entry holding in the eval's realm alone, and its schema's errors. The records here are invented.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/core/checks.hpp"
#include "who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

proto::Expected<Checks, std::vector<ContentError>> checks(std::vector<ContentFile> files) {
  return Checks::parse(files);
}

constexpr const char* kCi = R"toml(schema = 1
build = "ci"
[s3]
observer = { verified = true, evidence = ["ci: the fake game's observer"] }
[s3.detector]
"card:vulgar_militia" = { verified = true, evidence = ["ci: a fixture"] }
"merchant" = { verified = false }
[s7]
npc_last_hit_by = { verified = true, evidence = ["2026-12-01 capture, our own record"] }
[s8]
status = { poison = { verified = true, evidence = ["ci: a fixture"] } }
sleep = { "card:godrick_soldier" = { verified = false, evidence = [] } }
[conceal]
crouching = { verified = false }
[s1]
invader = { verified = true, chr_type = [11, 12], evidence = ["ci: a fixture"] }
)toml";

}  // namespace

TEST_CASE("checks: unknown means held; a ci: entry holds in the Eval realm only") {
  const auto c = checks({over("checks/ci.toml", kCi)});
  REQUIRE(c.has_value());
  CHECK(c->size() == 1);
  CHECK(c->passed("ci", "s3.observer", Realm::Eval));
  CHECK_FALSE(c->passed("ci", "s3.observer", Realm::Game));
  CHECK(c->passed("ci", "s3.detector.card:vulgar_militia", Realm::Eval));
  CHECK_FALSE(c->passed("ci", "s3.detector.merchant", Realm::Eval));         // recorded, not verified
  CHECK_FALSE(c->passed("ci", "s3.detector.card:demi_human", Realm::Eval));  // not recorded
  CHECK(c->passed("ci", "s7.npc_last_hit_by", Realm::Game));                 // evidence of its own: both realms
  CHECK_FALSE(c->passed("ci", "s7.team_pairs", Realm::Eval));
  CHECK(c->passed("ci", "s8.status.poison", Realm::Eval));
  CHECK_FALSE(c->passed("ci", "s8.status.sleep", Realm::Eval));
  CHECK_FALSE(c->passed("ci", "s8.sleep.card:godrick_soldier", Realm::Eval));
  CHECK_FALSE(c->passed("ci", "conceal.crouching", Realm::Eval));
  CHECK(c->passed("ci", "s1.invader", Realm::Eval));
  CHECK(c->record("ci").invader_chr_types == std::vector<std::uint8_t>{11, 12});
  CHECK_FALSE(c->passed("ci", "s1.no_such_check", Realm::Eval));
  // Another build has no record: everything is unknown, and so held.
  CHECK_FALSE(c->passed("2.7.2.1-jp", "s3.observer", Realm::Eval));
  CHECK(c->record("2.7.2.1-jp").build.empty());
}

TEST_CASE("checks: the shipped record for 2.7.2.0 WW holds S3's talk observer, S1's invader and nothing else yet") {
  const Identity id = loaded(builtin_content());
  const Checks& c = id.checks();
  REQUIRE(c.size() == 1);
  CHECK(c.record("2.7.2.0-ww").build == "2.7.2.0-ww");
  CHECK(c.passed("2.7.2.0-ww", "s3.observer", Realm::Game));
  CHECK(c.passed("2.7.2.0-ww", "s1.invader", Realm::Game));
  CHECK(c.record("2.7.2.0-ww").invader_chr_types == std::vector<std::uint8_t>{20, 21});
  for (const char* check : {"s3.detector.card:godrick_soldier", "s7.npc_last_hit_by", "s7.team_pairs", "s7.turned",
                            "conceal.crouching", "conceal.invisible", "s1.spirit_summon", "s8.status.poison"}) {
    CAPTURE(check);
    CHECK_FALSE(c.passed("2.7.2.0-ww", check, Realm::Game));
    CHECK_FALSE(c.passed("2.7.2.0-ww", check, Realm::Eval));
  }
}

TEST_CASE("checks: the schema's errors, in fixed words, never a value") {
  const auto bad = [](std::string text) {
    const auto c = checks({over("checks/ci.toml", std::move(text))});
    REQUIRE_FALSE(c.has_value());
    return c.error();
  };
  CHECK(has_problem(bad("schema = 1\nbuild = \"other\"\n"),
                    "build: must be the build's key, as the file's name gives it"));
  CHECK(has_problem(bad("schema = 1\nbuild = \"ci\"\n[s3]\nobserver = { verified = true }\n"),
                    "s3.observer.verified: needs its evidence (MEM §6.3)"));
  CHECK(has_problem(bad("schema = 1\nbuild = \"ci\"\n[s8]\nstatus = { gloom = { verified = false } }\n"),
                    "s8.status: has a key that is no status of DESIGN §9.9"));
  CHECK(has_problem(bad("schema = 1\nbuild = \"ci\"\n[s7]\nlast_hit = { verified = false }\n"),
                    "s7: has an unknown key \"last_hit\""));
  CHECK(has_problem(bad("schema = 1\nbuild = \"ci\"\n[s1]\ninvader = { chr_type = [300] }\n"),
                    "s1.invader.chr_type: must be an array of whole numbers from 0 to 255"));
  CHECK(has_problem(bad("build = \"ci\"\n"), "schema: is missing"));
  const auto deep = checks({over("checks/sub/ci.toml", "schema = 1\nbuild = \"ci\"\n")});
  REQUIRE_FALSE(deep.has_value());
  CHECK(has_problem(deep.error(), "is not a checks record: checks/<build>.toml"));
}
