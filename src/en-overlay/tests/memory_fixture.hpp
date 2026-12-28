#pragma once
// The memory pages' facts of the fixture states (memory.hpp): invented people, words and times. At the title nothing is
// loaded; in the world the file holds two journeys, the first (before NG+) read only and the second the current one,
// so that the spoiler goldens show both: a person met only on the first journey is absent from the second's pages.
#include <string_view>

#include "en/overlay/memory.hpp"

namespace en::overlay::test {

// The encyclopedia's book of the fixture: a lamplighter met under Characters, a line of hearsay, and what is still to
// come, which the pages of a game that runs never show here (the switch is off) and the closed game's do (it is on).
inline proto::Book book_fixture() {
  const auto record = [](std::string id, std::string title, std::vector<std::string> themes, std::vector<std::string> regions,
                         std::vector<proto::BookLine> lines, std::vector<proto::BookLine> later, std::vector<proto::BookLink> see) {
    proto::BookRecord r;
    r.kind = id.substr(0, id.find('.'));
    r.id = std::move(id);
    r.title = std::move(title);
    r.themes = std::move(themes);
    r.regions = std::move(regions);
    r.lines = std::move(lines);
    r.later = std::move(later);
    r.see = std::move(see);
    return r;
  };
  proto::Book b;
  b.records = {
      record("place.marsh_road", "The marsh road", {"travel", "danger"}, {"The low marsh"},
             {{"A causeway of old stones crosses the marsh, and the lamps along it are lit every evening.", false},
              {"Whoever strays from it after dark is not seen again.", true}},
             {{"The road has gone under, and nobody walks it.", false}},
             {{"person.lamplighter", "The lamplighter"}, {"thing.brass_tally", "The brass tally"}}),
      record("place.old_tower", "The old tower", {"power", "war"}, {"The low marsh", "The far hills"},
             {{"A round tower stands over the marsh. Its door has been shut for longer than anyone remembers.", false}}, {},
             {{"event.keepers_fall", "The fall of the tower's keeper"}, {"place.marsh_road", "The marsh road"}}),
      record("person.lamplighter", "The lamplighter", {"travel"}, {"The low marsh"},
             {{"One man tends every lamp on the marsh road, and he is never seen without his pole.", false}}, {},
             {{"place.marsh_road", "The marsh road"}}),
      record("people.ferry_folk", "The ferry folk", {"trade", "faith"}, {},
             {{"They carry travellers over the marsh for a tally, and ask no names.", false},
              {"They say that a boat of theirs has never been lost.", true}}, {},
             {{"thing.brass_tally", "The brass tally"}}),
      record("thing.brass_tally", "The brass tally", {"trade"}, {"The low marsh"},
             {{"A stamped disc of brass, worth one crossing. A bent one is worth nothing.", false}}, {},
             {{"people.ferry_folk", "The ferry folk"}, {"place.marsh_road", "The marsh road"}}),
      record("event.keepers_fall", "The fall of the tower's keeper", {"power"}, {"The far hills"}, {},
             {{"The one who kept the old tower is dead, and its door stands open.", false}},
             {{"place.old_tower", "The old tower"}})};
  b.records[2].person = "lantern_keeper";
  return b;
}

inline const MemoryFacts* memory_fixture(std::string_view state) {
  if (state != "world") return nullptr;
  static const MemoryFacts f = [] {
    MemoryFacts m;
    m.revision = 4;
    m.loaded = true;
    m.can_forget = true;
    m.current = 2;
    m.bytes = 3'412'000;
    m.backups = 3;
    m.backup_times = {LocalTime{2026, 11, 27, 14, 5}, LocalTime{2026, 11, 26, 9, 40}, LocalTime{2026, 11, 25, 21, 2}};
    // What the Tarnished perceived lately on journey 2 (S13.3.b): the lamplighter is met there, the ferry warden not.
    {
      using proto::SeenActor;
      using proto::SeenEvent;
      using proto::SeenKind;
      const SeenActor me{SeenActor::Kind::Tarnished, "", ""};
      const SeenActor keeper{SeenActor::Kind::Persona, "lantern_keeper", ""};
      const SeenActor warden{SeenActor::Kind::Persona, "ferry_warden", ""};
      const SeenActor guard{SeenActor::Kind::Other, "", "Marsh guard"};
      const auto ev = [](SeenKind k, SeenActor who, SeenActor other, std::uint64_t pt) {
        SeenEvent e;
        e.kind = k;
        e.who = std::move(who);
        e.other = std::move(other);
        e.journey = 2;
        e.t_play_ms = pt;
        return e;
      };
      m.seen.now = {ev(SeenKind::Struck, me, guard, 725000), ev(SeenKind::Engaged, warden, me, 724000),
                    ev(SeenKind::LowHp, keeper, {}, 723000), ev(SeenKind::Mounted, me, {}, 722000)};
      m.seen.recent = {ev(SeenKind::NativeTalk, keeper, {}, 720000), ev(SeenKind::PersonaSeen, warden, {}, 710000),
                       ev(SeenKind::FoughtBeside, keeper, {}, 690000), ev(SeenKind::GreatFightWon, {}, {}, 690000),
                       ev(SeenKind::PlayerDied, me, {}, 640000)};
      // Tools › Event monitor (S13.3.a): what became of each line somebody had a mind to say.
      using Fate = proto::LineFate;
      const auto fate = [](std::string trigger, SeenActor who, bool own, Fate::Result res, Fate::Source src,
                           std::string why, std::uint64_t until, std::uint32_t times, std::uint64_t pt) {
        return Fate{std::move(trigger), std::move(who), own, res, src, std::move(why), until, times, 2, pt};
      };
      m.fates = {
          fate("greet_player", keeper, true, Fate::Result::Waiting, Fate::Source::None, "", 0, 1, 726000),
          fate("struck_hard", guard, false, Fate::Result::Played, Fate::Source::Prepared, "", 0, 1, 725000),
          fate("engaged", warden, false, Fate::Result::Refused, Fate::Source::None, "pace:gap", 727200, 1, 724000),
          fate("greet_player", warden, true, Fate::Result::Played, Fate::Source::Live, "", 0, 1, 722000),
          fate("stage_talk", keeper, true, Fate::Result::Refused, Fate::Source::None, "gate:fight", 0, 1, 715000),
          fate("autonomy", keeper, true, Fate::Result::Refused, Fate::Source::None, "pace:cooldown", 900000, 3, 710000),
          fate("idle", guard, false, Fate::Result::Dropped, Fate::Source::None, "gate:fight", 0, 1, 700000),
          fate("stage_talk", keeper, true, Fate::Result::Played, Fate::Source::Written, "", 0, 1, 640000)};
    }
    // History › World (S14.3.a): two changes hold on journey 2, and the lamplighter has heard of both; the ferry's
    // warden, not met on it, has heard of one, which no page tells (SP4).
    m.world.changes = {{"The fall of the tower's keeper", "The one who kept the old tower is dead, and its door stands open."},
                       {"The marsh road under water", "The road through the marsh has gone under, and nobody walks it."}};
    m.world.heard = {{"ferry_warden", "The fall of the tower's keeper", proto::HeardAs::Fact},
                     {"lantern_keeper", "The fall of the tower's keeper", proto::HeardAs::Belief},
                     {"lantern_keeper", "The marsh road under water", proto::HeardAs::Rumour}};
    JourneyFacts first;
    first.journey = 1;
    MemberFacts keeper;
    keeper.persona = "lantern_keeper";
    keeper.name = "Oswin the Lamplighter";
    keeper.met = 4;
    keeper.seen = 2;
    keeper.first_met_pt = 600000;
    keeper.last_met_pt = 9000000;
    keeper.journal = true;
    keeper.summary = "A traveller who asks after the lamp, and listens to the answer.";
    keeper.disposition = 1;
    keeper.feeling = "Glad of the company, and sorry it ended: nobody else sat with me until the oil ran out, and they "
                     "asked about the lamp as if the answer mattered to them.";
    keeper.written_pt = 9100000;
    keeper.keepsakes = {KeepsakeFacts{"They asked whose lamp it was.", Stays::Always, Learned::Seen, "You", true, 900000, {7}, {}, "k1",
                                      "curious", {"kindness"}}};
    keeper.lived = {LivedFacts{"t1", LivedFacts::Kind::Sees, "They listen, and that is rare on this road.", 9100000},
                    LivedFacts{"t2", LivedFacts::Kind::Sees, "He never asked me for a light.", 9100000,
                               "Merrit of the Ferry", "ferry_warden"},
                    LivedFacts{"a1", LivedFacts::Kind::Wants, "To have the oil last the winter.", 9100000}};
    MemberFacts ferry;
    ferry.persona = "ferry_warden";
    ferry.name = "Merrit of the Ferry";
    ferry.met = 1;
    ferry.first_met_pt = 3000000;
    ferry.last_met_pt = 3000000;
    first.members = {ferry, keeper};
    first.conversations = {ConversationFacts{7, "lantern_keeper", "Oswin the Lamplighter", 8800000, 8900000, "travel",
                                             6, {"lantern keeper"}}};
    // The journey graph's moments (S14.3.b): a fight beside the ferry's warden against a great foe then felled, a talk
    // with the lamplighter, and a seen death of someone never met, which no page draws (SP4, SP5). The talk has its
    // picture (S14.3.e), named as its node's `image`; the fight beside has none.
    MomentFacts beside{MomentFacts::Kind::Beside, 102, 4000000, "ferry_warden", 0, 7001, false};
    MomentFacts stranger{MomentFacts::Kind::Fell, 104, 5000000, "unmet_stranger", 0, 0, false};
    MomentFacts talk{MomentFacts::Kind::Talk, 105, 8900000, "lantern_keeper", 6, 0, false, 7, true};
    first.moments = {beside, stranger, talk};
    // Its foes (S14.3.f): a great foe faced twice, its fall pictured, and another foe felled at the first try.
    FoeFacts sentinel;
    sentinel.key = "tower_sentinel";
    sentinel.great = true;
    sentinel.title = "A sentinel at the old tower";
    sentinel.faced = "It stood at the tower's door and would not let you pass.";
    sentinel.felled = "The tower's door stands open now.";
    sentinel.bars = {7001, 7002};
    sentinel.first_id = 101;
    sentinel.first_pt = 3900000;
    sentinel.faced_times = 2;
    sentinel.tries = 1;
    sentinel.felled_id = 103;
    sentinel.felled_pt = 4100000;
    sentinel.pictured = true;
    FoeFacts other;
    other.key = "b7100";
    other.bars = {7100};
    other.first_id = 106;
    other.first_pt = 9400000;
    other.faced_times = 1;
    other.felled_id = 107;
    other.felled_pt = 9500000;
    first.foes = {sentinel, other};
    first.moments_read = true;
    // What was perceived on it (History › Events), newest first: the great foe's fight and its fall, the ferry's warden
    // beside the Tarnished, the seen death of someone never met, which is not told (SP5), and a death of one's own that
    // both of the people met know of.
    using Seen = proto::SeenKind;
    using Actor = proto::SeenActor::Kind;
    const auto past = [](std::uint64_t id, Seen kind, std::uint64_t pt, proto::SeenActor who, float conf,
                         std::vector<std::string> knew, std::uint16_t journey = 1) {
      PastEvent e;
      e.id = id;
      e.event.kind = kind;
      e.event.who = std::move(who);
      e.event.journey = journey;
      e.event.t_play_ms = pt;
      e.conf = conf;
      e.knew = std::move(knew);
      return e;
    };
    first.past = {past(105, Seen::NativeTalk, 8900000, {Actor::Persona, "lantern_keeper", {}}, 1.0f,
                       {"lantern_keeper"}),
                  past(104, Seen::PersonaDied, 5000000, {Actor::Persona, "unmet_stranger", {}}, 1.0f, {}),
                  past(103, Seen::GreatFightWon, 4100000, {}, 1.0f, {"ferry_warden", "unmet_stranger"}),
                  past(102, Seen::FoughtBeside, 4000000, {Actor::Persona, "ferry_warden", {}}, 0.8f, {"ferry_warden"}),
                  past(101, Seen::GreatFightBegan, 3900000, {}, 1.0f, {"ferry_warden"}),
                  past(100, Seen::PlayerDied, 3500000, {Actor::Tarnished, {}, {}}, 1.0f,
                       {"ferry_warden", "lantern_keeper"}),
                  past(99, Seen::GraceLit, 600000, {}, 1.0f, {})};
    first.past_read = true;
    JourneyFacts second;
    second.journey = 2;
    second.current = true;
    MemberFacts keeper2 = keeper;
    keeper2.met = 1;
    keeper2.seen = 0;
    keeper2.first_met_pt = 720000;
    keeper2.last_met_pt = 720000;
    keeper2.here = true;
    keeper2.speaking = false;
    // They have talked, and what was said is told word for word still.
    keeper2.written_pt = 665000;
    keeper2.summary = "The traveller is back, and speaks of the oil.";
    keeper2.feeling.clear();
    keeper2.keepsakes = {KeepsakeFacts{"They said they would bring oil for the lamp.", Stays::Ordinary, Learned::Told, "You",
                                       false, 655000, {11}, {}, "k1", "hopeful", {"plan"},
                                       {"the Tarnished", "oil", "a promise"}}};
    keeper2.lived.clear();
    keeper2.talk = TalkFacts{11, 660000, "I will bring you oil.", 2};
    keeper2.queued = 1;
    second.members = {keeper2};
    second.conversations = {ConversationFacts{12, "lantern_keeper", "Oswin the Lamplighter", 700000, std::nullopt, "",
                                              2},
                            ConversationFacts{11, "lantern_keeper", "Oswin the Lamplighter", 650000, 660000, "closed",
                                              2}};
    // A fight beside the lamplighter on this journey, before the talk still open (S14.3.b), and the great foe faced
    // once, still standing (S14.3.f).
    second.moments = {MomentFacts{MomentFacts::Kind::Beside, 201, 690000, "lantern_keeper", 0, 0, false}};
    FoeFacts standing = sentinel;
    standing.bars = {7001};
    standing.first_id = 202;
    standing.first_pt = 695000;
    standing.faced_times = 1;
    standing.tries = 1;
    standing.felled_id.reset();
    standing.felled_pt.reset();
    standing.pictured = false;
    second.foes = {standing};
    second.moments_read = true;
    second.past = {past(204, Seen::GreatFightLeft, 698000, {}, 1.0f, {"lantern_keeper"}, 2),
                   past(202, Seen::GreatFightBegan, 695000, {}, 1.0f, {"lantern_keeper"}, 2),
                   past(201, Seen::FoughtBeside, 690000, {Actor::Persona, "lantern_keeper", {}}, 0.8f,
                        {"lantern_keeper"}, 2),
                   past(200, Seen::GraceRested, 610000, {}, 1.0f, {}, 2)};
    second.past_read = true;
    first.book = book_fixture();
    second.book = book_fixture();
    first.book->records.resize(3);  // the first journey had not come as far
    m.journeys = {first, second};
    m.transcripts[11] = {LineFacts{true, "", "I will bring you oil.", 652000},
                         LineFacts{false, "Oswin the Lamplighter", "Then the lamp has another winter.", 656000}};
    m.transcripts[12] = {LineFacts{true, "", "Is the lamp yours?", 701000},
                         LineFacts{false, "Oswin the Lamplighter", "It keeps me as I keep it.", 704000}};
    return m;
  }();
  return &f;
}

}  // namespace en::overlay::test
