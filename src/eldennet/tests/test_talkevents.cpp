// The read round's talk as events (talkevents.hpp): the reader's frames in, Augur's events and the leads' counts out.
#include <doctest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "en/augur/probe_rules.hpp"
#include "en/augur/rules.hpp"
#include "en/core/core.hpp"
#include "en/core/predicates.hpp"
#include "en/shell/talkevents.hpp"

namespace {

using en::gal::lodestar::WorldEvent;
using en::gal::lodestar::WorldEvents;
using en::shell::TalkEvents;
using WorldAlone = en::gal::ErBackend::WorldAlone;

constexpr std::uint64_t kNone = ~std::uint64_t{0};
constexpr std::uint64_t kSmith = 0xFFFF'FFFF'1040'0007ull, kOther = 0xFFFF'FFFF'1040'0009ull;

// A frame as the backend gives it: the record reached, with who speaks and the line (all ones: none), and, in a
// frame that read the characters' fields, the two characters near.
WorldAlone frame_of(std::uint64_t speaker, std::uint32_t line, bool fields) {
  WorldAlone a;
  a.player = true;
  a.talk.asked = true;
  a.talk.way = true;
  a.talk.speaker = speaker;
  a.talk.last_speaker = speaker;
  a.talk.line = line;
  a.fields = fields;
  if (fields) {
    a.near_ones[0].handle = kSmith;
    a.near_ones[0].entity = 11'000'001;
    a.near_ones[0].param = 52'300'000;
    a.near_ones[0].distance = 1.5f;
    a.near_ones[1].handle = kOther;
    a.near_ones[1].entity = 11'000'002;
    a.near_ones[1].param = 52'400'000;
    a.near_ones[1].distance = 4.0f;
    a.near_one_n = 2;
  }
  return a;
}

}  // namespace

TEST_CASE("talk events: the shipped rules stay as they are, and the line's rule is the probe's alone") {
  // The shipped set as the core loads it.
  const en::core::Predicates predicates;
  std::vector<en::augur::RuleFile> files;
  for (const en::core::BuiltinFile& f : en::core::builtin_rule_files()) {
    files.push_back(en::augur::RuleFile{std::string(f.name), std::string(f.text), false});
  }
  const auto shipped = en::augur::RuleSet::load(files, predicates);
  REQUIRE(shipped.has_value());
  REQUIRE(*shipped);
  const std::size_t line_kind = en::augur::EventKind{en::augur::NativeLineHeard{}}.index();
  for (const en::augur::Rule& r : (*shipped)->rules()) CHECK(r.kind != line_kind);

  // Without the probe's rule, the round's set is the shipped one: the same rules, the same hash (the golden files').
  const TalkEvents plain(false);
  CHECK(plain.rules() == (*shipped)->rules().size());
  CHECK(plain.rules_hash() == (*shipped)->hash());
  CHECK_FALSE(plain.line_rule());
  // With it: two rules more (a line's end and its start), another hash, and they are the ones that emit the line.
  const TalkEvents probe;
  CHECK(probe.rules() == plain.rules() + 2);
  CHECK(probe.rules_hash() != plain.rules_hash());
  CHECK(probe.line_rule());
  files.push_back(en::augur::RuleFile{std::string(en::augur::kProbeRuleFile), std::string(en::augur::kProbeRules), false});
  const auto with = en::augur::RuleSet::load(files, predicates);
  REQUIRE(with.has_value());
  CHECK((*with)->hash() == probe.rules_hash());
  CHECK((*with)->rules().back().kind == line_kind);
}

TEST_CASE("talk events: a talk of two lines gives its start, each line's start and end, and its end, by the marks") {
  TalkEvents events;
  REQUIRE(events.rules() != 0);
  WorldEvents out;
  std::uint64_t t = 1000;
  const auto step = [&](std::uint64_t speaker, std::uint32_t line, std::uint32_t span, std::uint64_t mark_ms) {
    const bool fields = (t / 100) % 2 == 0;  // every other frame, as the round's
    events.frame(frame_of(speaker, line, fields), t, span, mark_ms, out);
    t += 100;
  };
  // Before the first mark: no one speaks.
  for (int i = 0; i < 5; ++i) step(kNone, 0xFFFF'FFFFu, 0, 1000);
  CHECK(out.n == 0);
  CHECK(out.on);
  CHECK(out.line_rule);
  // After the first mark, at 1500: the smith's first line at 1700, the second at 2200, silence from 2600.
  const std::uint64_t mark1 = 1500;
  step(kNone, 0xFFFF'FFFFu, 1, mark1);   // 1500
  step(kNone, 0xFFFF'FFFFu, 1, mark1);   // 1600
  for (int i = 0; i < 5; ++i) step(kSmith, 41'001, 1, mark1);  // 1700 to 2100
  for (int i = 0; i < 4; ++i) step(kSmith, 41'002, 1, mark1);  // 2200 to 2500
  const std::uint64_t mark2 = 2550;
  // 2600 on: the lines are over, and the talk a second later (augur's kTalkHoldMs, for the gaps within one talk).
  for (int i = 0; i < 12; ++i) step(kNone, 0xFFFF'FFFFu, 2, mark2);
  CHECK(out.steps == 28);
  CHECK(out.more == 0);
  CHECK(out.others == 0);
  REQUIRE(out.n == 6);
  // The order within a step is the rules' (the talk's rule and the line's have the same priority and subject): the
  // start of the talk and of its first line share a step, and so do the last line's end and the talk's.
  const auto row_of = [&](std::uint32_t kind, std::uint32_t line) -> const WorldEvent* {
    for (std::uint32_t i = 0; i < out.n; ++i) {
      if (out.rows[i].kind == kind && out.rows[i].line == line) return &out.rows[i];
    }
    return nullptr;
  };
  const WorldEvent* started = row_of(WorldEvent::kTalkStarted, 0);
  REQUIRE(started != nullptr);
  CHECK(started->record);
  CHECK(started->span == 1);
  CHECK(started->since_mark_ms == 200);
  const WorldEvent* first = row_of(WorldEvent::kLineStarted, 41'001);
  REQUIRE(first != nullptr);
  CHECK(first->speaker == kSmith);
  CHECK(first->entity == 11'000'001);
  CHECK(first->param == 52'300'000);
  CHECK(first->since_mark_ms == 200);
  const WorldEvent* first_end = row_of(WorldEvent::kLineEnded, 41'001);
  REQUIRE(first_end != nullptr);
  CHECK(first_end->speaker == kSmith);
  CHECK(first_end->since_mark_ms == 700);
  const WorldEvent* second = row_of(WorldEvent::kLineStarted, 41'002);
  REQUIRE(second != nullptr);
  CHECK(second->since_mark_ms == 700);
  CHECK(first_end < second);  // the line before ends, then the new one starts
  const WorldEvent* second_end = row_of(WorldEvent::kLineEnded, 41'002);
  REQUIRE(second_end != nullptr);
  CHECK(second_end->span == 2);
  CHECK(second_end->since_mark_ms == 50);
  CHECK(second_end->speaker == kSmith);
  CHECK(second_end->entity == 11'000'001);
  const WorldEvent* ended = row_of(WorldEvent::kTalkEnded, 0);
  REQUIRE(ended != nullptr);
  CHECK(ended->span == 2);
  CHECK(ended->held_ms == 900);
  // The snapshot holds what the frame read and names no player.
  CHECK_FALSE(events.snapshot().player.has_value());
  CHECK_FALSE(events.snapshot().ui.talk_speaker.has_value());
  CHECK(events.snapshot().chars.size() == 2);
}

TEST_CASE("talk events: without the probe's rule the talk is told and no line is") {
  TalkEvents events(false);
  WorldEvents out;
  std::uint64_t t = 0;
  for (int i = 0; i < 14; ++i) {  // the smith speaks at 100 and 200; the talk is over a second after 300
    const std::uint64_t speaker = i == 1 || i == 2 ? kSmith : kNone;
    events.frame(frame_of(speaker, speaker == kNone ? 0xFFFF'FFFFu : 41'001u, true), t, 0, 0, out);
    t += 100;
  }
  REQUIRE(out.n == 2);
  CHECK(out.rows[0].kind == WorldEvent::kTalkStarted);
  CHECK(out.rows[1].kind == WorldEvent::kTalkEnded);
  CHECK(out.rows[1].held_ms == 200);
  CHECK_FALSE(out.line_rule);
}

TEST_CASE("talk events: the leads beside the record are counted by span, with each kind and each character at hand") {
  TalkEvents events;
  WorldEvents out;
  // Span 1: the offer on screen with the smith at hand, who speaks to no one; no talk.
  for (int i = 0; i < 4; ++i) {
    WorldAlone a = frame_of(kNone, 0xFFFF'FFFFu, i % 2 == 0);
    a.talk.fade = 0.0f;
    a.offer.asked = true;
    a.offer.kind = 3;
    a.offer.shown = 1.0f;
    a.offer.at_hand = true;
    a.offer.at_hand_handle = kSmith;
    a.offer.at_hand_spoken = kNone;
    events.frame(a, 100 * static_cast<std::uint64_t>(i), 1, 0, out);
  }
  // Span 2: the talk. The offer is off; the fade stands at one; the speaker speaks to the main player.
  for (int i = 0; i < 6; ++i) {
    WorldAlone a = frame_of(kSmith, 41'001, i % 2 == 0);
    a.talk.fade = 1.0f;
    a.talk.spoken_read = i % 2 == 0;
    a.talk.spoken_to = 0x1234;
    a.talk.spoken_self = true;
    a.offer.asked = true;
    a.offer.kind = 0;
    a.offer.shown = 0.0f;
    events.frame(a, 400 + 100 * static_cast<std::uint64_t>(i), 2, 400, out);
  }
  // Span 3: after it. The fade falls; a frame's copy is refused; the speaker's part names another.
  for (int i = 0; i < 2; ++i) {
    WorldAlone a = frame_of(kNone, 0xFFFF'FFFFu, true);
    a.talk.fade = 0.5f;
    a.talk.spoken_read = true;
    a.talk.spoken_to = kOther;
    a.offer.asked = true;
    a.offer.failed = i == 0;
    events.frame(a, 1000 + 100 * static_cast<std::uint64_t>(i), 3, 1000, out);
  }
  CHECK(out.offer_asked == 12);
  CHECK(out.offer_failed == 1);
  CHECK(out.offer_read_by[1] == 4);
  CHECK(out.offer_shown_by[1] == 4);
  CHECK(out.offer_read_by[2] == 6);
  CHECK(out.offer_shown_by[2] == 0);
  CHECK(out.offer_read_by[3] == 0);
  CHECK(out.at_hand_by[1] == 4);
  CHECK(out.at_hand_spoken_by[1] == 0);
  CHECK(out.at_hand_by[2] == 0);
  CHECK(out.fade_read_by[1] == 4);
  CHECK(out.fade_full_by[1] == 0);
  CHECK(out.fade_full_by[2] == 6);
  CHECK(out.fade_part_by[3] == 2);
  CHECK(out.spoken_read_by[2] == 3);
  CHECK(out.spoken_self_by[2] == 3);
  CHECK(out.spoken_other_by[2] == 0);
  CHECK(out.spoken_other_by[3] == 2);
  // The kinds: 3 in span 1, shown in all four; 0 in span 2, never shown.
  CHECK(out.kinds[0].value == 3);
  CHECK(out.kinds[0].span == 1);
  CHECK(out.kinds[0].frames == 4);
  CHECK(out.kinds[0].shown == 4);
  CHECK(out.kinds[1].value == 0);
  CHECK(out.kinds[1].span == 2);
  CHECK(out.kinds[1].frames == 6);
  CHECK(out.kinds[1].shown == 0);
  CHECK(out.kinds[2].frames == 0);
  CHECK(out.kinds_more == 0);
  // The character at hand: the smith, by the near list's numbers.
  CHECK(out.hands[0].handle == kSmith);
  CHECK(out.hands[0].span == 1);
  CHECK(out.hands[0].frames == 4);
  CHECK(out.hands[0].entity == 11'000'001);
  CHECK(out.hands[0].param == 52'300'000);
  CHECK(out.hands[1].frames == 0);
  CHECK(out.hands_more == 0);
  // The rows fill and then count.
  WorldEvents full;
  full.n = static_cast<std::uint32_t>(full.rows.size());
  TalkEvents again;
  again.frame(frame_of(kNone, 0xFFFF'FFFFu, true), 0, 0, 0, full);
  again.frame(frame_of(kSmith, 41'001, true), 100, 0, 0, full);
  CHECK(full.n == full.rows.size());
  CHECK(full.more == 2);
}

TEST_CASE("talk events: the talk's second end is told once, at the offer's return, only where asked") {
  const auto run = [](bool tell) {
    TalkEvents events;
    events.tell_free(tell);
    WorldEvents out;
    std::uint64_t t = 1000;
    const auto step = [&](std::uint64_t speaker, std::uint32_t line, bool offered, std::uint32_t span, std::uint64_t mark_ms) {
      WorldAlone a = frame_of(speaker, line, (t / 100) % 2 == 0);
      a.offer.asked = true;
      a.offer.kind = offered ? 3u : 0xFFFF'FFFFu;
      a.offer.shown = offered ? 1.0f : 0.0f;
      events.frame(a, t, span, mark_ms, out);
      t += 100;
    };
    // The offer stands, the smith speaks one line (the offer is gone), the record rests at 1700 with the NPC's
    // own menu up (no offer), the talk is over at 2700, and the offer comes back at 3500, in the next span.
    for (int i = 0; i < 2; ++i) step(kNone, 0xFFFF'FFFFu, true, 0, 1000);   // 1000, 1100
    for (int i = 0; i < 5; ++i) step(kSmith, 41'001, false, 0, 1000);       // 1200 to 1600
    for (int i = 0; i < 18; ++i) step(kNone, 0xFFFF'FFFFu, false, 0, 1000);  // 1700 to 3400
    for (int i = 0; i < 3; ++i) step(kNone, 0xFFFF'FFFFu, true, 1, 3450);    // 3500 on
    return out;
  };
  const WorldEvents told = run(true);
  REQUIRE(told.n == 5);
  CHECK(told.rows[0].kind == WorldEvent::kTalkStarted);
  CHECK(told.rows[1].kind == WorldEvent::kLineStarted);
  CHECK(told.rows[2].kind == WorldEvent::kLineEnded);
  CHECK(told.rows[3].kind == WorldEvent::kTalkEnded);
  CHECK(told.rows[4].kind == WorldEvent::kTalkFree);
  CHECK(told.rows[4].span == 1);
  CHECK(told.rows[4].since_mark_ms == 50);
  CHECK(told.rows[4].held_ms == 800);  // from the talk's end at 2700 to the offer's return at 3500
  // Not asked: Augur's four rows, as the thirty-fourth round's.
  const WorldEvents plain = run(false);
  REQUIRE(plain.n == 4);
  CHECK(plain.rows[3].kind == WorldEvent::kTalkEnded);
}

TEST_CASE("talk events: the offer already back in the step of the talk's end is told in that step, after the end") {
  TalkEvents events;
  events.tell_free(true);
  WorldEvents out;
  std::uint64_t t = 1000;
  const auto step = [&](std::uint64_t speaker, std::uint32_t line, bool offered) {
    WorldAlone a = frame_of(speaker, line, (t / 100) % 2 == 0);
    a.offer.asked = true;
    a.offer.kind = offered ? 3u : 0xFFFF'FFFFu;
    a.offer.shown = offered ? 1.0f : 0.0f;
    events.frame(a, t, 0, 1000, out);
    t += 100;
  };
  step(kNone, 0xFFFF'FFFFu, true);
  for (int i = 0; i < 3; ++i) step(kSmith, 41'001, false);
  for (int i = 0; i < 11; ++i) step(kNone, 0xFFFF'FFFFu, true);
  REQUIRE(out.n == 5);
  CHECK(out.rows[3].kind == WorldEvent::kTalkEnded);
  CHECK(out.rows[4].kind == WorldEvent::kTalkFree);
  CHECK(out.rows[4].held_ms == 0);
  CHECK(out.rows[4].since_mark_ms == out.rows[3].since_mark_ms);
  // A second talk before the offer came back leaves the first without a second end; the second talk has its own.
  for (int i = 0; i < 3; ++i) step(kSmith, 41'002, false);
  for (int i = 0; i < 11; ++i) step(kNone, 0xFFFF'FFFFu, false);  // over, no offer yet
  for (int i = 0; i < 3; ++i) step(kOther, 41'003, false);        // another talk
  for (int i = 0; i < 11; ++i) step(kNone, 0xFFFF'FFFFu, true);
  std::uint32_t free = 0, ends = 0;
  for (std::uint32_t i = 0; i < out.n; ++i) {
    free += out.rows[i].kind == WorldEvent::kTalkFree ? 1 : 0;
    ends += out.rows[i].kind == WorldEvent::kTalkEnded ? 1 : 0;
  }
  CHECK(ends == 3);
  CHECK(free == 2);
}

TEST_CASE("talk events: the leads for the menus are tallied by lead, span and value, with the open kinds beside") {
  using en::gal::lodestar::WorldMenuLeads;
  TalkEvents events;
  WorldEvents out;
  std::uint64_t t = 5000;
  const auto step = [&](std::uint64_t second, std::uint32_t kinds, std::uint32_t span, std::uint64_t mark_ms, bool asked = true) {
    WorldAlone a = frame_of(kNone, 0xFFFF'FFFFu, false);
    a.menu_leads.asked = asked;
    if (asked) {
      a.menu_leads.values[0] = 0x101;
      a.menu_leads.values[1] = second;
      a.open_kinds = kinds;
    }
    events.frame(a, t, span, mark_ms, out);
    t += 100;
  };
  // A frame that did not ask leaves the section off.
  step(0, 0, 0, 5000, false);
  CHECK_FALSE(out.menus.on);
  for (int i = 0; i < 4; ++i) step(0, 0, 0, 5000);                    // 5100 to 5400
  for (int i = 0; i < 3; ++i) step(0x5'0000'0002ull, 0, 1, 5450);     // 5500 to 5700, the next span
  for (int i = 0; i < 2; ++i) step(0, 0x80004, 1, 5450);              // 5800, 5900
  step(0x5'0000'0002ull, 0, 1, 5450);                                 // 6000: the value comes back
  const WorldMenuLeads& m = out.menus;
  CHECK(m.on);
  CHECK(m.asked == 10);
  CHECK(m.failed == 0);
  CHECK(m.more == 0);
  CHECK(m.read[0] == 10);
  CHECK(m.read[1] == 10);
  CHECK(m.read[2] == 0);
  CHECK(m.read[WorldMenuLeads::kLeads - 1] == 10);
  const auto row = [&](std::uint8_t lead, std::uint8_t span, std::uint64_t value) -> const WorldMenuLeads::Row* {
    for (std::uint32_t i = 0; i < m.n; ++i) {
      if (m.rows[i].lead == lead && m.rows[i].span == span && m.rows[i].value == value) return &m.rows[i];
    }
    return nullptr;
  };
  // The first lead: one value, a row a span. The second: nothing, then five in the upper half, in the second
  // span twice.
  REQUIRE(row(0, 0, 0x101) != nullptr);
  CHECK(row(0, 0, 0x101)->frames == 4);
  REQUIRE(row(0, 1, 0x101) != nullptr);
  CHECK(row(0, 1, 0x101)->frames == 6);
  const WorldMenuLeads::Row* high = row(1, 1, 0x5'0000'0002ull);
  REQUIRE(high != nullptr);
  CHECK(high->frames == 4);
  CHECK(high->first_ms == 50);
  CHECK(high->last_ms == 550);
  REQUIRE(row(1, 1, 0) != nullptr);
  CHECK(row(1, 1, 0)->frames == 2);
  CHECK(row(1, 1, 0)->first_ms == 350);
  // The open kinds, as the last lead.
  const WorldMenuLeads::Row* kinds = row(WorldMenuLeads::kLeads - 1, 1, 0x80004);
  REQUIRE(kinds != nullptr);
  CHECK(kinds->frames == 2);
  CHECK(m.n == 8);  // the first lead two, the second three, the open kinds three
}
