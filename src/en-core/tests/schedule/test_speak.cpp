// Speaking up's motive (speak.hpp; MEM §12.14): T14, `beckons()` equal to tests/knowledge/beckons.toml at every row,
// and fold_trusted's own cases. Invented times; the stage ids are the Lantern-Keeper's base stage and an invented one.
#include <doctest.h>

#include <string>
#include <toml.hpp>

#include "../test_files.hpp"
#include "en/core/speak.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::int64_t kS = 1000;

std::optional<std::int64_t> seconds(const toml::node_view<const toml::node>& n) {
  if (const auto v = n.value<std::int64_t>()) return *v * kS;
  return std::nullopt;
}

}  // namespace

TEST_CASE("T14: beckons() equals tests/knowledge/beckons.toml at every row") {
  auto parsed = toml::parse(test_file("tests/knowledge/beckons.toml"));
  REQUIRE(parsed);
  const toml::table& table = parsed.table();
  std::size_t rows = 0;
  for (auto&& [name, node] : table) {
    if (!node.is_table()) continue;
    CAPTURE(std::string(name.str()));
    const toml::table& row = *node.as_table();
    const std::string frame = row["frame"].value_or(std::string("start"));
    const std::string stage = row["stage"].value_or(std::string("default"));
    const std::string talked = row["talked"].value_or(std::string("unset"));
    const std::string state = row["state"].value_or(std::string("awake"));
    BeckonInput in;
    in.have_frame = frame != "none";
    if (frame == "start") {
      in.frame_pt = 2 * kS;
      in.frame_at_start = true;
    } else if (frame == "ng" || frame == "mid") {
      in.frame_pt = 3600 * kS;
      in.frame_at_start = frame == "ng";
    }
    in.base = stage == "default";
    in.stage = stage;
    const std::string beckon = row["beckon"].value_or(true) ? "a word about the lamp's oil" : "";
    in.beckon = beckon;
    if (talked == "T") in.talked = Tri::T;
    if (talked == "F") in.talked = Tri::F;
    if (talked == "U") in.talked = Tri::U;
    in.conscious = state == "awake"       ? Conscious::Awake
                   : state == "asleep"    ? Conscious::Asleep
                   : state == "senseless" ? Conscious::Senseless
                                          : Conscious::Unknown;
    in.stage_pt = seconds(row["stage_pt"]);
    in.talk_end_pt = seconds(row["talk_end_pt"]);
    in.forgot_pt = seconds(row["forgot_pt"]);
    const std::string expect = row["expect"].value_or(std::string("none"));
    const auto got = beckons(in);
    CHECK((got ? got->stage : std::string("none")) == expect);
    if (got) CHECK(got->text == beckon);
    ++rows;
  }
  CHECK(rows >= 20);
}

TEST_CASE("speak: fold_trusted is the stage's recorded start, or the base stage's journey start, unless forgotten") {
  BeckonInput in;
  in.have_frame = true;
  in.base = true;
  CHECK_FALSE(fold_trusted(in));  // no frame recorded
  in.frame_pt = 30 * kS;
  CHECK_FALSE(fold_trusted(in));  // not at the journey's start
  in.frame_at_start = true;
  CHECK(fold_trusted(in) == 30 * kS);
  in.stage_pt = 500 * kS;  // a live StageChanged back to the base stage wins
  CHECK(fold_trusted(in) == 500 * kS);
  in.forgot_pt = 490 * kS;  // forgotten within the 10 s settle window of it
  CHECK_FALSE(fold_trusted(in));
  in.forgot_pt = 489 * kS;
  CHECK(fold_trusted(in) == 500 * kS);
  in.base = false;
  in.stage_pt.reset();
  in.forgot_pt.reset();
  CHECK_FALSE(fold_trusted(in));  // a later stage needs its own StageChanged
}
