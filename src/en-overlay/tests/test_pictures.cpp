// The journey's pictures, EldenNet's side (pictures.hpp; S14.3.e; WHY§1129): which stored moments ask a capture, the
// key and the prefix, the count against the limit (the store's, the waiting and the taken since its read), freshness,
// a capture's end, and a journey's forget. Every persona and number here is invented.
#include <doctest.h>

#include <optional>
#include <string>
#include <string_view>

#include "en/overlay/pictures.hpp"
#include "graceui.h"

using en::overlay::Pictures;
namespace pr = en::proto;

namespace {

pr::StoredEvent event(pr::EventId id, std::string kind, std::string subject, std::string payload, bool seen = false,
                      std::uint16_t journey = 1, pr::Pt pt = 60000) {
  pr::StoredEvent e;
  e.id = id;
  e.journey = journey;
  e.t_play_ms = pt;
  e.kind = std::move(kind);
  e.subject = std::move(subject);
  e.payload = std::move(payload);
  e.seen = seen;
  return e;
}

pr::StoredEvent talk(pr::EventId id, std::uint16_t journey = 1, pr::Pt pt = 60000) {
  return event(id, "ConversationEnded", "persona:ferry_warden", R"({"reason":"idle","committed":3})", false, journey,
               pt);
}

}  // namespace

TEST_CASE("pictures: the moments the Journey draws ask a capture, keyed by journey and event; nothing else does") {
  Pictures p;
  p.counted(1, 0);
  const auto t = p.want(talk(41), 60000);
  REQUIRE(t);
  CHECK(t->journey == 1);
  CHECK(t->event == 41);
  CHECK(t->key == "j1.s41");
  CHECK(p.want(event(42, "FoughtBeside", "persona:ferry_warden", R"({"boss":900})"), 60000));
  CHECK(p.want(event(43, "PersonaDied", "persona:ferry_warden", R"({"by_player":false})", true), 60000));
  CHECK(p.want(event(44, "BossFightEnded", "", R"({"bars":[900],"outcome":"Victory"})", true), 60000));
  // A death or a foe felled the Tarnished did not perceive (SP7), a loss, and anything the Journey does not draw.
  CHECK_FALSE(p.want(event(45, "PersonaDied", "persona:ferry_warden", R"({"by_player":false})", false), 60000));
  CHECK_FALSE(p.want(event(46, "BossFightEnded", "", R"({"bars":[900],"outcome":"Death"})", true), 60000));
  CHECK_FALSE(p.want(event(47, "PersonaApproached", "persona:ferry_warden", "{}"), 60000));
  CHECK_FALSE(p.want(event(48, "NpcSaid", "persona:ferry_warden", "{}"), 60000));
  // A native talk is a meeting, never a step of its own: a quest step seen at it has no picture of its own (S14.3.d).
  CHECK_FALSE(p.want(event(50, "NativeTalkEnded", "persona:ferry_warden", R"({"held_ms":900,"stage":"base"})"), 60000));
  // No id yet, or no journey.
  CHECK_FALSE(p.want(talk(0), 60000));
  CHECK_FALSE(p.want(talk(49, 0), 60000));
  CHECK(Pictures::key(3, 410) == "j3.s410");
  CHECK(Pictures::prefix(3) == "j3.");
}

TEST_CASE("pictures: a sighting or a stage change asks one for the quest step that stands at it, once a session") {
  using en::overlay::StageLine;
  const en::overlay::StageLines lines = [](std::string_view persona, std::string_view stage) {
    std::optional<StageLine> l;
    if (persona != "ferry_warden") return l;
    if (stage == "behind_bars") l = StageLine{"Behind the bars", "Seen behind bars.", false, StageLine::On::Seen};
    if (stage == "burnt") l = StageLine{"The pyre", "The pyre was lit.", false, StageLine::On::Event};
    if (stage == "door") l = StageLine{"The door", "A talk at the door."};
    if (stage == "fell_only") l = StageLine{"", "", false, StageLine::On::Meeting, "Fell there."};
    return l;
  };
  Pictures p;
  p.counted(1, 0);
  const auto seen = [](pr::EventId id, const char* stage, std::uint16_t journey = 1) {
    return event(id, "PersonaSeen", "persona:ferry_warden", std::string(R"({"stage":")") + stage + R"("})", true,
                 journey);
  };
  const auto changed = [](pr::EventId id, const char* to) {
    return event(id, "StageChanged", "persona:ferry_warden", std::string(R"({"from":"base","to":")") + to + R"("})");
  };
  CHECK_FALSE(p.want(seen(51, "behind_bars"), 60000));  // without the lines, no sighting asks one
  const auto a = p.want(seen(51, "behind_bars"), 60000, lines);
  REQUIRE(a);
  CHECK(a->key == "j1.s51");
  p.tried(*a);  // whatever GraceUI answers
  CHECK_FALSE(p.want(seen(52, "behind_bars"), 60000, lines));  // tried this session
  CHECK(p.want(seen(53, "behind_bars", 2), 60000, lines) == std::nullopt);  // journey 2 unread
  p.counted(2, 0);
  CHECK(p.want(seen(53, "behind_bars", 2), 60000, lines));  // another journey's own
  const auto c = p.want(changed(54, "burnt"), 60000, lines);
  REQUIRE(c);
  p.tried(*c);
  CHECK_FALSE(p.want(changed(55, "burnt"), 60000, lines));
  // A stage whose step stands elsewhere, a stage with a fell line alone, a stage with none, and the wrong kind.
  CHECK_FALSE(p.want(seen(56, "door"), 60000, lines));
  CHECK_FALSE(p.want(changed(57, "door"), 60000, lines));
  CHECK_FALSE(p.want(seen(58, "fell_only"), 60000, lines));
  CHECK_FALSE(p.want(seen(59, "nowhere"), 60000, lines));
  CHECK_FALSE(p.want(changed(60, "behind_bars"), 60000, lines));
  CHECK_FALSE(p.want(seen(61, "burnt"), 60000, lines));
  // A journey's forget starts its tries again.
  p.forgotten(1);
  CHECK(p.want(seen(62, "behind_bars"), 60000, lines));
}

TEST_CASE("pictures: a moment older than three seconds of play, or a journey whose count is unread, asks nothing") {
  Pictures p;
  CHECK_FALSE(p.want(talk(41), 60000));  // the store's count not read yet
  CHECK_FALSE(p.held(1));
  p.counted(1, 0);
  CHECK(p.want(talk(41, 1, 60000), 63000));
  CHECK_FALSE(p.want(talk(41, 1, 60000), 63001));  // held while the file opened: a later frame would stand for it
  CHECK(p.want(talk(41, 1, 60000), 59000));        // a snapshot older than the event
  CHECK_FALSE(p.want(talk(41, 2), 60000));         // another journey, unread
}

TEST_CASE("pictures: the count is the store's with the captures waiting and taken since, and stops at the limit") {
  Pictures p;
  p.set_limit(1);
  CHECK(p.limit() == Pictures::kMinLimit);  // clamped
  p.set_limit(5000);
  CHECK(p.limit() == Pictures::kMaxLimit);
  p.set_limit(10);
  p.counted(1, 8);
  const auto a = p.want(talk(41), 60000);
  REQUIRE(a);
  p.asked(*a, 1);
  CHECK(*p.held(1) == 9);
  CHECK_FALSE(p.want(talk(41), 60000));  // asked already
  const auto b = p.want(talk(42), 60000);
  REQUIRE(b);
  p.asked(*b, 2);
  CHECK(*p.held(1) == 10);
  CHECK_FALSE(p.want(talk(43), 60000));  // at the limit: no more for this journey
  // Not taken: its count back.
  CHECK_FALSE(p.ended(2, GRACEUI_CAPTURE_OFF, 0, 0));
  CHECK(*p.held(1) == 9);
  // Taken: recorded, and counted until the store's next read has it.
  const auto taken = p.ended(1, GRACEUI_CAPTURE_OK, 512, 288);
  REQUIRE(taken);
  CHECK(taken->journey == 1);
  CHECK(taken->event == 41);
  CHECK(taken->width == 512);
  CHECK(taken->height == 288);
  CHECK(*p.held(1) == 9);
  CHECK_FALSE(p.ended(1, GRACEUI_CAPTURE_OK, 512, 288));  // told once
  p.counted(1, 9);  // the store's read, with it
  CHECK(*p.held(1) == 9);
  // A limit lowered below what the journey holds keeps what it has and takes no more.
  p.set_limit(10);
  p.counted(1, 12);
  CHECK_FALSE(p.want(talk(44), 60000));
  // Another journey has a count of its own.
  p.counted(2, 0);
  CHECK(p.want(talk(45, 2), 60000));
}

TEST_CASE("pictures: an end other than ok, a size out of bounds, or a ticket not ours records nothing") {
  Pictures p;
  p.counted(1, 0);
  for (std::uint64_t t = 1; t <= 4; ++t) p.asked(*p.want(talk(static_cast<pr::EventId>(40 + t)), 60000), t);
  CHECK_FALSE(p.ended(1, GRACEUI_CAPTURE_OVERLAID, 0, 0));
  CHECK_FALSE(p.ended(2, GRACEUI_CAPTURE_FAILED, 0, 0));
  CHECK_FALSE(p.ended(3, GRACEUI_CAPTURE_OK, 513, 288));
  CHECK_FALSE(p.ended(4, GRACEUI_CAPTURE_OK, 512, 0));
  CHECK_FALSE(p.ended(99, GRACEUI_CAPTURE_OK, 512, 288));
  CHECK(p.waiting() == 0);
  CHECK(*p.held(1) == 0);
}

TEST_CASE("pictures: a journey's forget drops its captures waiting and starts its count again; others keep theirs") {
  Pictures p;
  p.counted(1, 7);
  p.counted(2, 3);
  p.asked(*p.want(talk(41, 1), 60000), 1);
  p.asked(*p.want(talk(42, 2), 60000), 2);
  p.forgotten(1);
  CHECK(*p.held(1) == 0);
  CHECK(*p.held(2) == 4);
  CHECK_FALSE(p.ended(1, GRACEUI_CAPTURE_OK, 512, 288));  // a capture of the forgotten journey's: not recorded
  CHECK(p.ended(2, GRACEUI_CAPTURE_OK, 512, 288));
  CHECK(p.want(talk(43, 1), 60000));  // the journey goes on: its later moments are captured again
  p.reset();
  CHECK(p.waiting() == 0);
}
