// MEM §2.2's fold (facts.hpp): each fact's rule, meetings merged within 10 min, world_seen keeping the higher
// certainty, speaking up's record (spoke_pt, stage_pt, talk_ended_pt), the last-seen point and away_pt, and the
// property that the live fold and the recomputation agree (seeded random events). Invented rows.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "en/core/facts.hpp"

using namespace en;
using namespace en::core;
using proto::How;

namespace {

constexpr proto::Pt kMin = 60000;

proto::StoredEvent event(std::int64_t id, std::string kind, proto::Pt t, std::string subject = "persona:kale",
                         std::string payload = "{}") {
  proto::StoredEvent e;
  e.id = id;
  e.kind = std::move(kind);
  e.t_play_ms = t;
  e.subject = std::move(subject);
  e.payload = std::move(payload);
  e.place_id = 1001;
  return e;
}

proto::StoredEvent ended(std::int64_t id, proto::Pt t, int player, int committed, std::string known = "null") {
  return event(id, "ConversationEnded", t, "persona:kale",
               R"({"reason":"closed","player_lines":)" + std::to_string(player) + R"(,"committed":)" +
                   std::to_string(committed) + R"(,"known":)" + known + R"(,"stage":"base"})");
}

std::string value(const proto::PersonaFacts& f, std::string_view key) {
  const proto::FactRow* r = find_fact(f, key);
  return r != nullptr ? r->value : std::string("<none>");
}

}  // namespace

TEST_CASE("facts: a meeting needs a line of the persona's; meetings within 10 min merge") {
  proto::PersonaFacts f;
  f.persona = "kale";
  CHECK(fold_fact(f, ended(1, 10 * kMin, 2, 2), How::Direct).empty());  // the Tarnished's lines alone
  CHECK(value(f, fact::kMetCount) == "<none>");
  CHECK_FALSE(fold_fact(f, ended(2, 11 * kMin, 1, 2), How::Direct).empty());
  CHECK(value(f, fact::kMetCount) == "1");
  CHECK(value(f, fact::kFirstMetPt) == std::to_string(11 * kMin));
  CHECK(value(f, fact::kFirstMetPlace) == "1001");
  CHECK(value(f, fact::kStageSeen) == "base");
  (void)fold_fact(f, ended(3, 20 * kMin, 1, 3), How::Direct);  // 9 min later: the same visit
  CHECK(value(f, fact::kMetCount) == "1");
  CHECK(value(f, fact::kLastMetPt) == std::to_string(20 * kMin));
  (void)fold_fact(f, ended(4, 31 * kMin, 1, 2), How::Direct);  // 11 min after the last: a new one
  CHECK(value(f, fact::kMetCount) == "2");
  CHECK(value(f, fact::kFirstMetPt) == std::to_string(11 * kMin));
  // A native talk with the persona is a meeting too; overheard, an end is nobody's meeting.
  (void)fold_fact(f, event(5, "NativeTalkEnded", 60 * kMin, "persona:kale", R"({"held_ms":900})"), How::Direct);
  CHECK(value(f, fact::kMetCount) == "3");
  CHECK(fold_fact(f, ended(6, 90 * kMin, 1, 2), How::Overheard).empty());
}

TEST_CASE("facts: seen, attacked, fought beside, the Tarnished's falls, and another persona's events") {
  proto::PersonaFacts f;
  f.persona = "kale";
  (void)fold_fact(f, event(1, "PersonaSeen", kMin), How::Direct);
  (void)fold_fact(f, event(2, "PersonaSeen", 2 * kMin), How::Direct);
  CHECK(value(f, fact::kSeenCount) == "2");
  proto::StoredEvent hit = event(3, "PersonaAttacked", 3 * kMin, "persona:kale", R"({"via":"HpDrop"})");
  hit.object = "player";
  (void)fold_fact(f, hit, How::Direct);
  CHECK(value(f, fact::kTimesAttacked) == "1");
  CHECK(value(f, fact::kLastAttackedPt) == std::to_string(3 * kMin));
  CHECK(fold_fact(f, hit, How::Witnessed).empty());  // a witness was not struck
  (void)fold_fact(f, event(4, "FoughtBeside", 4 * kMin, "persona:kale", R"({"boss":904})"), How::Direct);
  CHECK(value(f, fact::kFoughtBeside) == "1");
  CHECK(value(f, fact::kFoughtLastBoss) == "904");
  (void)fold_fact(f, event(5, "PlayerDied", 5 * kMin, "player", R"({"killer":null,"in_boss":false})"), How::Witnessed);
  CHECK(value(f, fact::kSeenPlayerDie) == "1");
  // Another persona's seeing is not this one's.
  CHECK(fold_fact(f, event(6, "PersonaSeen", 6 * kMin, "persona:wren"), How::Direct).empty());
  // Each fact's row names the event that last moved it.
  CHECK(find_fact(f, fact::kSeenPlayerDie)->src_event == 5);
}

TEST_CASE("facts: world_seen is the union of the meetings' known, keeping the higher certainty; null changes nothing") {
  proto::PersonaFacts f;
  f.persona = "kale";
  (void)fold_fact(f, ended(1, 10 * kMin, 1, 2, R"([["star_fell","rumour"],["howl","belief"]])"), How::Direct);
  CHECK(value(f, fact::kWorldSeen) == R"([["howl","belief"],["star_fell","rumour"]])");
  CHECK(value(f, fact::kWorldSeenPt) == std::to_string(10 * kMin));
  (void)fold_fact(f, ended(2, 40 * kMin, 1, 2, R"([["star_fell","fact"],["howl","rumour"]])"), How::Direct);
  CHECK(value(f, fact::kWorldSeen) == R"([["howl","rumour"],["star_fell","fact"]])");
  (void)fold_fact(f, ended(3, 80 * kMin, 1, 2, R"([["star_fell","belief"]])"), How::Direct);  // never lower
  CHECK(value(f, fact::kWorldSeen) == R"([["howl","rumour"],["star_fell","fact"]])");
  CHECK(value(f, fact::kWorldSeenPt) == std::to_string(80 * kMin));
  (void)fold_fact(f, ended(4, 120 * kMin, 1, 2), How::Direct);  // known null: a meeting, nothing seen
  CHECK(value(f, fact::kWorldSeenPt) == std::to_string(80 * kMin));
  CHECK(value(f, fact::kMetCount) == "4");
}

TEST_CASE("facts: a cue moves world_cued for its item") {
  proto::PersonaFacts f;
  f.persona = "kale";
  (void)fold_fact(f, event(1, "NpcSaid", 5 * kMin, "persona:kale", R"({"cue":"star_fell"})"), How::Direct);
  (void)fold_fact(f, event(2, "NpcSaid", 7 * kMin, "persona:kale", R"({"cue":null})"), How::Direct);
  CHECK(value(f, fact::kWorldCued) == R"([["star_fell",300000]])");
  (void)fold_fact(f, event(3, "NpcSaid", 9 * kMin, "persona:kale", R"({"cue":"star_fell"})"), How::Direct);
  CHECK(fact_pairs(f, fact::kWorldCued).front().second == std::to_string(9 * kMin));
}

TEST_CASE("facts: speaking up's record: spoke_pt by spoken key, stage_pt by stage, talk_ended_pt (v0.4 slice 4)") {
  proto::PersonaFacts f;
  f.persona = "kale";
  // An own line (no conversation) records its spoken key's time; a reply in a conversation records none.
  (void)fold_fact(f, event(1, "NpcSaid", 5 * kMin, "persona:kale", R"({"scope":"greet_player"})"), How::Direct);
  proto::StoredEvent reply = event(2, "NpcSaid", 6 * kMin, "persona:kale", R"({"scope":"autonomy"})");
  reply.conv_id = 7;
  (void)fold_fact(f, reply, How::Direct);
  CHECK(value(f, fact::kSpokePt) == R"({"greet_player":300000})");
  (void)fold_fact(f, event(3, "NpcSaid", 8 * kMin, "persona:kale", R"({"scope":"stage_talk:base"})"), How::Direct);
  (void)fold_fact(f, event(4, "NpcSaid", 9 * kMin, "persona:kale", R"({"scope":"greet_player"})"), How::Direct);
  CHECK(value(f, fact::kSpokePt) == R"({"greet_player":540000,"stage_talk:base":480000})");
  // An own line nobody answered is no meeting (NPC §5.9): only a conversation or a native talk is.
  CHECK(value(f, fact::kMetCount) == "<none>");
  // Another persona's own line, overheard, is not this persona's.
  CHECK(fold_fact(f, event(5, "NpcSaid", 10 * kMin, "persona:wren", R"({"scope":"autonomy"})"), How::Overheard)
            .empty());
  // StageChanged: the latest time per stage; NativeTalkEnded: the latest, besides the meeting.
  const auto staged = [&](std::uint32_t id, std::int64_t pt, const char* payload) {
    (void)fold_fact(f, event(id, "StageChanged", pt, "persona:kale", payload), How::Direct);
  };
  staged(6, 11 * kMin, R"({"from":"base","to":"howl"})");
  staged(7, 12 * kMin, R"({"from":"howl","to":"base"})");
  staged(8, 13 * kMin, R"({"from":"base","to":"howl"})");
  CHECK(value(f, fact::kStagePt) == R"({"base":720000,"howl":780000})");
  (void)fold_fact(f, event(9, "NativeTalkEnded", 14 * kMin, "persona:kale", R"({"held_ms":900})"), How::Direct);
  CHECK(fact_number(f, fact::kTalkEndedPt) == 14 * kMin);
}

TEST_CASE("facts: the last-seen point at each meeting and direct PersonaSeen; away_pt set by PersonaAway, then cleared") {
  proto::PersonaFacts f;
  f.persona = "alder";
  // Seen before any meeting: the point is kept, but nothing is watched until they have been met.
  (void)fold_fact(f, event(1, "PersonaSeen", kMin, "persona:alder", R"({"at":[1.5,2.25,-3.0],"at_block":7})"),
                  How::Direct);
  CHECK(value(f, fact::kLastSeenPos) == "[1.5,2.25,-3.0]");
  CHECK(value(f, fact::kLastSeenBlock) == "7");
  CHECK_FALSE(away_watch(f).has_value());
  // A meeting moves it, and the watch starts there; an overheard end moves nothing.
  const auto met = [](std::int64_t id, proto::Pt t, const char* at) {
    return event(id, "ConversationEnded", t, "persona:alder",
                 std::string(R"({"reason":"closed","player_lines":1,"committed":2,"known":null,"stage":"base",)") +
                     at + "}");
  };
  (void)fold_fact(f, met(2, 2 * kMin, R"("at":[4,0,0],"at_block":9)"), How::Direct);
  CHECK(value(f, fact::kMetCount) == "1");
  CHECK(value(f, fact::kLastSeenPos) == "[4,0,0]");
  CHECK(fold_fact(f, met(3, 30 * kMin, R"("at":[8,0,0],"at_block":11)"), How::Overheard).empty());
  const auto watch = away_watch(f);
  REQUIRE(watch.has_value());
  CHECK(watch->first == std::array<float, 3>{4, 0, 0});
  CHECK(watch->second == 9u);
  // PersonaAway names them without perceiving: set by the named fold alone, once; the watch stops at that point.
  const proto::StoredEvent away = event(4, "PersonaAway", 40 * kMin, "persona:alder");
  CHECK(named_persona(away) == std::optional<std::string>("alder"));
  CHECK_FALSE(named_persona(event(5, "PersonaSeen", 40 * kMin, "persona:alder")).has_value());
  CHECK(fold_fact(f, away, How::Direct).empty());
  CHECK(fold_named(f, away) == std::vector<std::string>{std::string(fact::kAwayPt)});
  CHECK(value(f, fact::kAwayPt) == std::to_string(40 * kMin));
  CHECK_FALSE(away_watch(f).has_value());
  proto::PersonaFacts other;
  other.persona = "wren";
  CHECK(fold_named(other, away).empty());  // it names one persona only
  // Seen again, even with no point given: away_pt is cleared (a change with no row: the store deletes it).
  const auto cleared = fold_fact(f, event(6, "PersonaSeen", 50 * kMin, "persona:alder"), How::Direct);
  CHECK(std::find(cleared.begin(), cleared.end(), std::string(fact::kAwayPt)) != cleared.end());
  CHECK(value(f, fact::kAwayPt) == "<none>");
  CHECK(value(f, fact::kLastSeenPos) == "[4,0,0]");  // no point given: the last one stays
  (void)fold_named(f, event(7, "PersonaAway", 60 * kMin, "persona:alder"));
  (void)fold_fact(f, met(8, 70 * kMin, R"("at":[2,1,0],"at_block":9)"), How::Direct);  // a meeting clears it too
  CHECK(value(f, fact::kAwayPt) == "<none>");
  CHECK(away_watch(f)->first == std::array<float, 3>{2, 1, 0});
  // The recomputation folds the named persona too; a rollback that trims the PersonaAway trims away_pt with it.
  std::vector<proto::StoredEvent> log = {met(2, 2 * kMin, R"("at":[4,0,0],"at_block":9)"), away};
  log[0].audience = {proto::AudienceRow{"alder", How::Direct}};
  const auto all = fold_all(log);
  REQUIRE(all.size() == 1);
  CHECK(value(all[0], fact::kAwayPt) == std::to_string(40 * kMin));
  log.pop_back();
  CHECK(value(fold_all(log)[0], fact::kAwayPt) == "<none>");
}

TEST_CASE("facts: the live fold and the recomputation agree (seeded random events, every kind and how)") {
  for (std::uint32_t seed = 1; seed <= 20; ++seed) {
    std::mt19937 rng(seed);
    const std::vector<std::string> personas = {"kale", "wren", "lantern_keeper"};
    const std::vector<std::string> kinds = {"ConversationEnded", "NativeTalkEnded", "PersonaSeen",
                                            "PersonaAttacked",   "FoughtBeside",    "PlayerDied",
                                            "NpcSaid",           "PlaceEntered",    "StageChanged",
                                            "PersonaAway"};
    const std::vector<How> hows = {How::Direct, How::Overheard, How::Witnessed};
    std::vector<proto::StoredEvent> events;
    std::map<std::string, proto::PersonaFacts> live;
    proto::Pt t = 0;
    for (std::int64_t id = (std::int64_t{1} << 33) + 1; events.size() < 200; ++id) {
      t += static_cast<proto::Pt>(rng() % (15 * kMin));
      const std::string& who = personas[rng() % personas.size()];
      const std::string& kind = kinds[rng() % kinds.size()];
      std::string payload = "{}";
      if (kind == "ConversationEnded") {
        payload = R"({"reason":"closed","player_lines":1,"committed":)" + std::to_string(1 + rng() % 3) +
                  R"(,"known":[["item)" + std::to_string(rng() % 4) + R"(",")" + (rng() % 2 ? "fact" : "rumour") +
                  R"("]],"stage":"s)" + std::to_string(rng() % 3) + "\"}";
      } else if (kind == "FoughtBeside") {
        payload = R"({"boss":)" + std::to_string(rng() % 5) + "}";
      } else if (kind == "NpcSaid") {
        const std::uint32_t r = rng() % 3;
        payload = r == 0 ? R"({"cue":"item1"})" : r == 1 ? R"({"cue":null})" : R"({"scope":"greet_player"})";
      } else if (kind == "StageChanged") {
        payload = R"({"from":"s0","to":"s)" + std::to_string(rng() % 3) + "\"}";
      }
      if ((kind == "ConversationEnded" || kind == "NativeTalkEnded" || kind == "PersonaSeen") && rng() % 4 != 0) {
        payload.pop_back();  // where they stood: the last-seen point
        payload += std::string(payload.size() > 1 ? "," : "") + R"("at":[)" + std::to_string(rng() % 50) + ",0," +
                   std::to_string(rng() % 7) + R"(],"at_block":)" + std::to_string(rng() % 3) + "}";
      }
      proto::StoredEvent e = event(id, kind, t, kind == "PlayerDied" ? "player" : "persona:" + who, payload);
      if (kind == "PersonaAttacked") e.object = "player";
      if (const auto named = named_persona(e)) {  // no audience: the one it names is not there
        proto::PersonaFacts& f = live[*named];
        f.persona = *named;
        (void)fold_named(f, e);
        events.push_back(std::move(e));
        continue;
      }
      for (const std::string& p : personas) {
        if (rng() % 3 == 0) continue;
        const How how = hows[rng() % hows.size()];
        e.audience.push_back(proto::AudienceRow{p, how});
        proto::PersonaFacts& f = live[p];
        f.persona = p;
        (void)fold_fact(f, e, how);
      }
      events.push_back(std::move(e));
    }
    std::vector<proto::StoredEvent> shuffled = events;  // the recomputation folds in id order, whatever it is given
    std::shuffle(shuffled.begin(), shuffled.end(), rng);
    const std::vector<proto::PersonaFacts> again = fold_all(shuffled);
    std::size_t with_facts = 0;
    for (const auto& [p, f] : live) {
      if (f.facts.empty()) continue;
      ++with_facts;
      const auto it =
          std::find_if(again.begin(), again.end(), [&](const proto::PersonaFacts& g) { return g.persona == p; });
      REQUIRE(it != again.end());
      CHECK(*it == f);
    }
    CHECK(again.size() == with_facts);
  }
}
