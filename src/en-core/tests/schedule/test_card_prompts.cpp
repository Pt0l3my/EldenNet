// The size of the common fighters' prompts (NPC §4.8's PL9, §7.4, §7.8): the frame and the card's block, a live line's
// moment and a call-out's, each at its largest, for every shipped card, variant and subject.
#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "../identity/who_rig.hpp"
#include "en/core/bark_pool.hpp"
#include "en/core/callout.hpp"
#include "en/core/live_lines.hpp"
#include "en/core/profile.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::uint32_t kCardBlock = 580;   // the frame and the card's block
constexpr std::uint32_t kCardNote = 70;     // the player's longest notes beside them, as beside a voice (O109 (b))
constexpr std::uint32_t kLiveTask = 300;    // a live line's moment and task
constexpr std::uint32_t kCalloutTask = 430;  // a call-out's

std::uint32_t tokens(const proto::Message& m) {  // NPC §7.1: ceil(bytes / 3.6 × 1.15)
  return static_cast<std::uint32_t>((m.joined().size() * 23 + 71) / 72);
}

}  // namespace

TEST_CASE("PL9: every shipped card's prompts keep to their sizes, with every subject, the longest moment and notes") {
  const std::vector<ContentFile> files = builtin_content();
  const Identity id = loaded(files);
  // A line of ours holds 120 bytes at most (seed rule 6), and the Tarnished's call 80 characters (NPC §7.4).
  LiveMoment full;
  full.time = "evening";
  full.state = "badly hurt";
  full.mates = 2;
  full.just_now = std::string(120, 'w');
  full.ring = {std::string(120, 'x'), std::string(120, 'y')};
  const std::string call(80, 'z');
  std::size_t cards = 0;
  for (const Card& c : id.cards().cards) {
    if (c.origin != ContentOrigin::Shipped || !c.may_speak()) continue;
    ++cards;
    Card noted = c;
    noted.instructions = std::string(kLayerInstructionChars, 'n');
    for (std::uint8_t v = 0; v < c.variants.size(); ++v) {
      CAPTURE(c.id);
      CAPTURE(c.variants[v].id);
      LiveMoment m = full;
      std::vector<std::string> subjects = c.subjects;
      subjects.emplace_back();  // and none
      for (const std::string& s : subjects) {
        CAPTURE(s);
        m.subject = s;
        const auto msgs = live_messages(files, c, v, m);
        REQUIRE_MESSAGE(msgs.has_value(), msgs.error());
        REQUIRE(msgs->size() == 2);
        CHECK(tokens((*msgs)[0]) <= kCardBlock);
        CHECK(tokens((*msgs)[1]) <= kLiveTask);
        // The subject, or no word of one.
        CHECK(((*msgs)[1].joined().find("Their thoughts may turn to") != std::string::npos) == !s.empty());
      }
      const auto called = callout_messages(files, c, v, call, true, full, true);
      REQUIRE_MESSAGE(called.has_value(), called.error());
      CHECK(tokens(called->back()) <= kCalloutTask);
      const auto notes = live_messages(files, noted, v, full);
      REQUIRE_MESSAGE(notes.has_value(), notes.error());
      CHECK((*notes)[0].joined().find(noted.instructions) != std::string::npos);
      CHECK(tokens((*notes)[0]) <= kCardBlock + kCardNote);
    }
  }
  CHECK(cards == 7);
}
