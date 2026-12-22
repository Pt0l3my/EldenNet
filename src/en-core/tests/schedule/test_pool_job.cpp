// Bark pools, part (c) (pool_path.hpp's job; NPC §9.5; S13.2.a slice 9): the keys of an answered variant in
// triggers.toml's order, the calm and the cap, one job in flight, a good batch into the store and the variant read
// again, a failure tried once more with what it missed, and a second failure's key failed for an hour. Every line
// written here is invented, for the shipped road brigand card.
#include <doctest.h>

#include <algorithm>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include "../identity/who_rig.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/pool_path.hpp"
#include "en/core/speech_sanitizer.hpp"
#include "en/core/triggers.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;
namespace db = proto::db;

namespace {

const std::vector<std::string> kGood = {
    "Another fool with heavy pockets.", "Grab it, it's getting away!",   "That purse is ours, wanderer.",
    "Spread out, don't let it slip past.", "Cut it down and split the take.", "Easy pickings, this one.",
    "Mind the blade, it's quicker than it looks.", "Surround it. Nobody runs from us.",
    "Your coin or your teeth, choose."};

std::string reply_of(const std::vector<std::string>& lines) {
  nlohmann::json j = {{"lines", lines}};
  return j.dump();
}

struct Rig {
  std::vector<ContentFile> files = builtin_content();
  Identity id = loaded(files);
  Lexicon lexicon = lexicon_of(pack_of(files));
  Triggers triggers = *Triggers::from(pack_of(files).others);
  SpeechSanitizer sanitizer;
  std::vector<ContentFile> prompts;
  std::vector<Card> cards = id.cards().cards;
  std::vector<std::string> names = {"Galen Ashmark"};
  std::string idle = "-:night:-";
  std::uint32_t max_jobs = 60;
  PoolPath path;
  std::vector<proto::DbRequest> db;
  std::vector<proto::LlmRequest> llm;
  std::uint64_t now_ms = 1764201600000;

  Rig() {
    for (const ContentFile& f : files) {
      if (f.path.starts_with("prompts/pool/") || f.path.starts_with("prompts/registers/")) prompts.push_back(f);
    }
  }
  const Card& militia() const {
    const auto it = std::find_if(cards.begin(), cards.end(), [](const Card& c) { return c.id == "vulgar_militia"; });
    REQUIRE(it != cards.end());
    return *it;
  }
  std::string key(const std::string& trigger, const std::string& ctx) const {
    return "vulgar_militia@" + militia().hash + "/cutthroat/" + trigger + "/" + ctx;
  }
  PoolJobInput in(bool calm) {
    PoolJobInput i;
    i.cards = cards;
    i.triggers = &triggers;
    i.prompts = prompts;
    i.words = &id.cards().words;
    i.lexicon = &lexicon;
    i.sanitizer = &sanitizer;
    i.player_names = names;
    i.idle_ctx = idle;
    i.max_jobs = max_jobs;
    i.calm = calm;
    return i;
  }
  // Attached, the load's retirements answered, and the cutthroat variant read with `keys` and no lines.
  void ready(std::vector<db::PoolKeyState> keys = {}) {
    path.attach(true);
    path.set_cards(cards);
    path.saw(militia(), "cutthroat");
    path.pump(db);
    for (const proto::DbRequest& r : db) {
      if (std::holds_alternative<db::PoolQuery>(r.op)) {
        db::PoolRows rows;
        rows.card = "vulgar_militia";
        rows.card_hash = militia().hash;
        rows.variant = "cutthroat";
        rows.keys = keys;
        rows.now_ms = static_cast<std::int64_t>(now_ms);
        REQUIRE(path.on_result(proto::DbResult{r.seq, rows}, 0));
      } else {
        REQUIRE(path.on_result(proto::DbResult{r.seq, db::Done{}}, 0));
      }
    }
    db.clear();
  }
  void step(Mono at, bool calm = true) { path.step(at, in(calm), llm); }
  void answer(Mono at, std::string text, proto::ErrorClass error = proto::ErrorClass::None) {
    REQUIRE_FALSE(llm.empty());
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = llm.back().id;
    proto::ChatResult r;
    r.error = error;
    r.text = std::move(text);
    r.model = "invented-model";
    e.chat = r;
    path.on_llm(e, at, in(true));
    path.pump(db);
  }
  std::string user_text(std::size_t i) const {
    const auto& c = std::get<proto::ChatRequest>(llm.at(i).body);
    std::string t;
    for (const proto::Part& p : c.messages.back().parts) t += p.text;
    return t;
  }
};

}  // namespace

TEST_CASE("pool job: at a calm moment, one key at a time, in triggers.toml's order, on the bark_pool slot") {
  Rig r;
  r.step(0);
  CHECK(r.llm.empty());  // nothing answered yet: no variant has keys
  r.ready();
  r.step(1000, false);
  CHECK(r.llm.empty());  // not calm
  r.step(1000);
  REQUIRE(r.llm.size() == 1);
  CHECK(r.llm[0].id == kPoolRequests);
  const auto& c = std::get<proto::ChatRequest>(r.llm[0].body);
  CHECK(c.slot == "bark_pool");
  CHECK(c.purpose == proto::Purpose::Background);
  CHECK(c.json_schema == pool_schema());
  CHECK(r.path.running() == r.key("player_fell", "vs:tarnished"));  // the file's first pool trigger
  CHECK(r.user_text(0).find("the Tarnished has just fallen") != std::string::npos);
  CHECK(r.path.jobs() == 1);
  r.step(2000);
  CHECK(r.llm.size() == 1);  // one in flight
  // Another request's end is not the job's; the job's own end with a good batch: into the store, and read again.
  proto::LlmEvent other;
  other.kind = proto::EventKind::Ended;
  other.id = kPoolRequests + 99;
  r.path.on_llm(other, 2500, r.in(true));
  CHECK(r.path.running() == r.key("player_fell", "vs:tarnished"));
  r.answer(3000, reply_of(kGood));
  REQUIRE(r.db.size() == 2);
  const auto* put = std::get_if<db::PoolPut>(&r.db[0].op);
  REQUIRE(put != nullptr);
  CHECK(put->trigger == "player_fell");
  CHECK(put->ctx == "vs:tarnished");
  CHECK(put->lines.size() == kGood.size());
  CHECK(put->lines[0].text == kGood[0]);
  CHECK(put->lines[0].norm == normalised_line(kGood[0]));
  CHECK(put->model_fp == "invented-model");
  REQUIRE(std::holds_alternative<db::PoolQuery>(r.db[1].op));
  CHECK(r.db[0].seq >= db::kPoolSeq);
  CHECK(r.path.filled() == 1);
  CHECK(r.path.running().empty());
  // The variant's lines as the store answers them: served from the cache, and the key is not asked again.
  db::PoolRows rows;
  rows.card = "vulgar_militia";
  rows.card_hash = r.militia().hash;
  rows.variant = "cutthroat";
  for (std::size_t i = 0; i < put->lines.size(); ++i) {
    rows.lines.push_back(db::PoolLineRow{static_cast<std::int64_t>(i + 1), r.key("player_fell", "vs:tarnished"),
                                         put->lines[i].text});
  }
  rows.keys.push_back(db::PoolKeyState{r.key("player_fell", "vs:tarnished"), "ok", 1, std::nullopt, std::nullopt,
                                       std::nullopt});
  CHECK(r.path.on_result(proto::DbResult{r.db[1].seq, rows}, 3100));
  CHECK(r.path.cache().lines(r.key("player_fell", "vs:tarnished")).size() == kGood.size());
  // The next key: ally_fell, then its vs:other (its FoeKilled row can set two others against each other).
  r.step(4000);
  REQUIRE(r.llm.size() == 2);
  CHECK(r.llm[1].id == kPoolRequests + 1);
  CHECK(r.path.running() == r.key("ally_fell", "vs:tarnished"));
  r.answer(4500, reply_of(kGood));
  r.step(5000);
  CHECK(r.path.running() == r.key("ally_fell", "vs:other"));
}

TEST_CASE("pool job: a failure is tried once more 5 s on, told what it missed; a second marks the key failed an hour") {
  Rig r;
  r.ready();
  r.step(0);
  const std::string first = r.key("player_fell", "vs:tarnished");
  REQUIRE(r.path.running() == first);
  // Lines that speak of a man: too few pass, and the retry says why.
  r.answer(1000, reply_of({"Get him, lads!", "He's down, the fool.", "Finish him off.", "Ha, he dropped it.",
                           "Mind him, he's still moving.", "Strip his purse.", "Another man for the ditch.",
                           "Search him quick.", "Grab it, it's getting away!"}));
  CHECK(r.db.empty());
  CHECK(r.path.running() == first);
  r.step(5999);
  CHECK(r.llm.size() == 1);
  r.step(6000, false);
  CHECK(r.llm.size() == 1);  // the retry waits for the calm too
  r.step(6000);
  REQUIRE(r.llm.size() == 2);
  CHECK(r.user_text(1).find("Too many lines of the last batch spoke of someone as a man or a woman") !=
        std::string::npos);
  CHECK(r.user_text(0).find("Too many lines") == std::string::npos);
  CHECK(r.path.jobs() == 1);  // a retry is the same job
  r.answer(7000, "no lines here at all");
  REQUIRE(r.db.size() == 1);
  const auto* st = std::get_if<db::PoolKeyState>(&r.db[0].op);
  REQUIRE(st != nullptr);
  CHECK(st->key == first);
  CHECK(st->status == "failed");
  CHECK(st->attempts == 1);
  CHECK(st->last_error == "unreadable");
  CHECK(st->retry_after_ms == kPoolBackoffMs);
  CHECK_FALSE(st->next_try_at);
  CHECK(r.path.failed() == 1);
  CHECK(r.path.running().empty());
  // The next key goes on; the failed one is due again an hour after its failure.
  r.step(8000);
  CHECK(r.path.running() == r.key("ally_fell", "vs:tarnished"));

  // A provider's failure: retried with no reminder, and its word kept.
  Rig p;
  p.ready();
  p.step(0);
  p.answer(100, "", proto::ErrorClass::FirstTokenTimeout);
  p.step(5100);
  REQUIRE(p.llm.size() == 2);
  CHECK(p.user_text(1).find("Too many lines") == std::string::npos);
  CHECK(p.user_text(1).find("could not be read") == std::string::npos);
  p.answer(6000, "", proto::ErrorClass::Refused);
  REQUIRE(p.db.size() == 1);
  CHECK(std::get<db::PoolKeyState>(p.db[0].op).last_error == "refused");
}

TEST_CASE("pool job: a key the store holds failed waits out its time; ok and pending keys as the store says") {
  Rig r;
  r.ready({db::PoolKeyState{r.key("player_fell", "vs:tarnished"), "failed", 2,
                            static_cast<std::int64_t>(r.now_ms) + 10000, std::string("timed out"), std::nullopt},
           db::PoolKeyState{r.key("ally_fell", "vs:tarnished"), "ok", 1, std::nullopt, std::nullopt, std::nullopt},
           db::PoolKeyState{r.key("ally_fell", "vs:other"), "pending", 1, std::nullopt, std::nullopt, std::nullopt}});
  r.step(0);
  CHECK(r.path.running() == r.key("ally_fell", "vs:other"));  // the failed one waits, the ok one is done
  r.answer(500, reply_of(kGood));
  r.step(9999);
  CHECK(r.path.running() == r.key("foe_fell", "vs:tarnished"));
  r.answer(10000, reply_of(kGood));
  r.step(10000);
  CHECK(r.path.running() == r.key("player_fell", "vs:tarnished"));  // its 10 s have passed (from the read at 0)
  r.answer(10500, "nothing");
  r.step(15500);
  r.answer(16000, "nothing");
  REQUIRE_FALSE(r.db.empty());
  CHECK(std::get<db::PoolKeyState>(r.db.back().op).attempts == 3);
}

TEST_CASE("pool job: the cap a session and 0 as off; a silent card, a card without ambient lines, the idle key") {
  {
    Rig r;
    r.max_jobs = 1;
    r.ready();
    r.step(0);
    r.answer(100, reply_of(kGood));
    r.step(200);
    CHECK(r.llm.size() == 1);
    CHECK(r.path.jobs() == 1);
  }
  {
    Rig r;
    r.max_jobs = 0;
    r.ready();
    r.step(0);
    CHECK(r.llm.empty());
  }
  {
    Rig r;
    for (Card& c : r.cards) {
      if (c.id == "vulgar_militia") c.speech = CardSpeech::Silent;
    }
    r.ready();
    r.step(0);
    CHECK(r.llm.empty());
  }
  // Every combat key filled: the idle key where the Tarnished is, for a card that says ambient lines, and none without.
  for (const bool ambient : {true, false}) {
    CAPTURE(ambient);
    Rig r;
    for (Card& c : r.cards) {
      if (c.id == "vulgar_militia") c.ambient = ambient;
    }
    std::vector<db::PoolKeyState> done;
    for (const char* k : {"player_fell/vs:tarnished", "ally_fell/vs:tarnished", "ally_fell/vs:other",
                          "foe_fell/vs:tarnished", "foe_fell/vs:other", "struck_hard/vs:tarnished",
                          "struck_hard/vs:other", "low_hp/vs:tarnished", "engaged/vs:tarnished", "engaged/vs:other",
                          "foe_fled/vs:tarnished", "foe_healed/vs:tarnished"}) {
      done.push_back(db::PoolKeyState{"vulgar_militia@" + r.militia().hash + "/cutthroat/" + k, "ok", 1,
                                      std::nullopt, std::nullopt, std::nullopt});
    }
    r.ready(done);
    r.step(0);
    if (ambient) {
      CHECK(r.path.running() == r.key("idle", "-:night:-"));
      CHECK(r.user_text(0).find("The time of day: night.") != std::string::npos);
    } else {
      CHECK(r.llm.empty());
    }
  }
}

TEST_CASE("pool job: a pools file going off, or a new content load, drops the job and its late reply") {
  Rig r;
  r.ready();
  r.step(0);
  REQUIRE_FALSE(r.path.running().empty());
  r.path.set_cards(r.cards);
  CHECK(r.path.running().empty());
  r.answer(100, reply_of(kGood));
  CHECK(r.db.size() == r.cards.size());  // the new load's retirements alone: no PoolPut
  CHECK(std::none_of(r.db.begin(), r.db.end(),
                     [](const proto::DbRequest& q) { return std::holds_alternative<db::PoolPut>(q.op); }));
  Rig o;
  o.ready();
  o.step(0);
  o.path.saw(o.militia(), "veteran");
  o.path.pump(o.db);
  REQUIRE(o.db.size() == 1);
  CHECK(o.path.on_result(proto::DbResult{o.db[0].seq, db::PoolsOff{db::Fault::IoErr}}, 50));
  CHECK(o.path.running().empty());
  o.db.clear();
  o.answer(100, reply_of(kGood));
  CHECK(o.db.empty());
  o.step(200);
  CHECK(o.llm.size() == 1);
}

TEST_CASE("pool job: its notes for the Requests page, and a conversation on a local model it gives way to") {
  Rig r;
  r.ready();
  r.step(0);
  REQUIRE(r.llm.size() == 1);
  std::vector<CallNote> notes;
  r.path.notes(notes);
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].what == CallNote::What::Batch);
  CHECK(notes[0].request == r.llm[0].id);
  CHECK(notes[0].slot == "bark_pool");
  CHECK(notes[0].speaker == r.militia().label_fallback);
  CHECK_FALSE(notes[0].speaker.empty());
  CHECK(notes[0].conv == 0);
  notes.clear();
  r.path.notes(notes);
  CHECK(notes.empty());  // each note once
  // Refused lines: the row's answer withheld; the retry is a row of its own; good lines fill it.
  r.answer(1000, reply_of({"Get him, lads!", "He's down, the fool.", "Finish him off."}));
  r.step(6000);
  REQUIRE(r.llm.size() == 2);
  r.answer(6500, reply_of(kGood));
  r.path.notes(notes);
  REQUIRE(notes.size() == 3);
  CHECK(notes[0].what == CallNote::What::Withheld);
  CHECK(notes[0].request == r.llm[0].id);
  CHECK(notes[1].what == CallNote::What::Batch);
  CHECK(notes[1].request == r.llm[1].id);
  CHECK(notes[2].what == CallNote::What::Filled);
  CHECK(notes[2].request == r.llm[1].id);
  // A provider's failure is the client's to say: no note of the job's.
  notes.clear();
  r.step(7000);
  REQUIRE(r.llm.size() == 3);
  r.path.notes(notes);
  notes.clear();
  r.answer(7500, "", proto::ErrorClass::Server);
  r.path.notes(notes);
  CHECK(notes.empty());

  // Giving way: the call in flight cancelled, its job given back, its key asked again once the way is clear.
  Rig y;
  y.ready();
  y.step(0);
  REQUIRE(y.llm.size() == 1);
  const std::string key = y.path.running();
  std::vector<proto::RequestId> cancels;
  y.path.yield(cancels);
  REQUIRE(cancels.size() == 1);
  CHECK(cancels[0] == y.llm[0].id);
  CHECK(y.path.running().empty());
  CHECK(y.path.jobs() == 0);
  y.answer(500, "", proto::ErrorClass::Cancelled);  // its late end finds no job
  CHECK(y.db.empty());
  CHECK(y.path.failed() == 0);
  cancels.clear();
  y.path.yield(cancels);
  CHECK(cancels.empty());  // nothing to cancel
  y.step(1000);
  REQUIRE(y.llm.size() == 2);
  CHECK(y.path.running() == key);
  CHECK(y.path.jobs() == 1);
  // A retry waiting is dropped likewise, with nothing to cancel.
  y.answer(1500, "no lines here at all");
  y.path.yield(cancels);
  CHECK(cancels.empty());
  CHECK(y.path.running().empty());
}

TEST_CASE("pool job: Prepare lines now reads every variant that may speak and fills it at rest, outside the cap") {
  Rig r;
  r.idle = "";  // at the title: no idle key
  r.max_jobs = 1;
  CHECK_FALSE(r.path.prebake(r.cards));  // not attached: nothing asked
  CHECK_FALSE(r.path.prebaking());
  r.path.attach(true);
  r.path.set_cards(r.cards);
  r.path.pump(r.db);
  r.db.clear();  // the load's retirements
  // A card that may not speak is not asked for.
  for (Card& c : r.cards) {
    if (c.id == "demi_human") c.speech = CardSpeech::Silent;
  }
  REQUIRE(r.path.prebake(r.cards));
  CHECK(r.path.prebaking());
  r.path.pump(r.db);
  std::size_t variants = 0, calm = 0;  // `calm`: those of the kinds that speak at rest
  for (const Card& c : r.cards) {
    if (!c.may_speak()) continue;
    variants += c.variants.size();
    if (c.ambient) calm += c.variants.size();
  }
  REQUIRE(r.db.size() == variants);
  CHECK(std::all_of(r.db.begin(), r.db.end(),
                    [](const proto::DbRequest& q) { return std::holds_alternative<db::PoolQuery>(q.op); }));
  CHECK(std::none_of(r.db.begin(), r.db.end(), [](const proto::DbRequest& q) {
    return std::get<db::PoolQuery>(q.op).card == "demi_human";
  }));
  CHECK(r.path.met("vulgar_militia", r.militia().hash));
  CHECK_FALSE(r.path.met("demi_human", "any"));
  // Not at rest: nothing starts, and it waits for its reads before it can end.
  PoolJobInput away = r.in(false);
  r.path.step(0, away, r.llm);
  CHECK(r.llm.empty());
  PoolJobInput rest = r.in(false);
  rest.rest = true;
  r.path.step(0, rest, r.llm);
  CHECK(r.llm.empty());  // no variant read yet: no key known
  CHECK(r.path.prebaking());
  for (const proto::DbRequest& q : r.db) {
    const auto& ask = std::get<db::PoolQuery>(q.op);
    db::PoolRows rows;
    rows.card = ask.card;
    rows.card_hash = ask.card_hash;
    rows.variant = ask.variant;
    rows.now_ms = static_cast<std::int64_t>(r.now_ms);
    REQUIRE(r.path.on_result(proto::DbResult{q.seq, rows}, 0));
  }
  r.db.clear();
  // At rest, a batch starts though the session's cap is 1, and is counted apart from it.
  r.path.step(1000, rest, r.llm);
  REQUIRE(r.llm.size() == 1);
  CHECK(r.path.prebake_jobs() == 1);
  CHECK(r.path.jobs() == 0);
  // Given back by a conversation on a local model, as the job's own (NPC §9.5).
  std::vector<proto::RequestId> cancels;
  r.path.yield(cancels);
  CHECK(cancels.size() == 1);
  CHECK(r.path.prebake_jobs() == 0);
  // Run to its end: every key of every variant read, each batch at rest, until none is wanted.
  std::set<std::string> keys;
  Mono at = 2000;
  for (int i = 0; i < 2000 && r.path.prebaking(); ++i) {
    r.path.step(at, rest, r.llm);
    if (const std::string k = r.path.running(); !k.empty() && !r.llm.empty() && r.llm.back().id >= kPoolRequests) {
      keys.insert(k);
      r.answer(at + 1, reply_of(kGood));
    }
    r.db.clear();
    at += 6000;  // past a retry's wait
  }
  CHECK_FALSE(r.path.prebaking());
  CHECK(r.path.running().empty());
  CHECK(r.path.prebake_jobs() == keys.size());
  CHECK(r.path.jobs() == 0);
  // The speaking cards' variants at the title: every combat key of each (the militia's cutthroat has twelve), and for
  // a kind that speaks at rest its greeting to its own (NPC §9.8). No answers: this store keeps no line, and an answer
  // waits until the line it answers has lines of its own.
  CHECK(keys.size() == (variants * 12 + calm));
  // A second ask with nothing wanted ends at the next step at rest, with no call.
  const std::size_t calls = r.llm.size();
  REQUIRE(r.path.prebake(r.cards));
  r.path.pump(r.db);
  CHECK(r.db.empty());  // every variant already asked this session
  r.path.step(at, rest, r.llm);
  CHECK_FALSE(r.path.prebaking());
  CHECK(r.llm.size() == calls);
  // The pools set to 0 end it at once; so does a new content load.
  REQUIRE(r.path.prebake(r.cards));
  PoolJobInput off = rest;
  off.max_jobs = 0;
  r.path.step(at, off, r.llm);
  CHECK_FALSE(r.path.prebaking());
  REQUIRE(r.path.prebake(r.cards));
  r.path.set_cards(r.cards);
  CHECK_FALSE(r.path.prebaking());
}

TEST_CASE("pool job: the cache's counts by card, for the Prepared lines card") {
  Rig r;
  r.ready();
  db::PoolRows rows;
  rows.card = "vulgar_militia";
  rows.card_hash = r.militia().hash;
  rows.variant = "cutthroat";
  for (std::int64_t i = 0; i < 9; ++i) {
    rows.lines.push_back(db::PoolLineRow{i + 1, r.key(i < 5 ? "player_fell" : "ally_fell", "vs:tarnished"),
                                         kGood[static_cast<std::size_t>(i)]});
  }
  r.path.on_result(proto::DbResult{999, rows}, 0);  // not the path's request: not taken
  CHECK(r.path.cache().size() == 0);
  r.path.saw(r.militia(), "veteran");
  r.path.pump(r.db);
  REQUIRE(r.db.size() == 1);
  rows.variant = "veteran";
  for (db::PoolLineRow& l : rows.lines) {
    l.key = "vulgar_militia@" + r.militia().hash + "/veteran/" + l.key.substr(l.key.rfind("/cutthroat/") + 11);
  }
  REQUIRE(r.path.on_result(proto::DbResult{r.db[0].seq, rows}, 0));
  const auto [moments, lines] = r.path.cache().counts("vulgar_militia@" + r.militia().hash + "/");
  CHECK(moments == 2);
  CHECK(lines == 9);
  CHECK(r.path.cache().counts("demi_human@x/") == std::pair<std::size_t, std::size_t>{0, 0});
}

TEST_CASE("pool job: a kind's greeting for its own, and its answers once the line answered has lines of its own") {
  Rig r;
  r.max_jobs = 60;
  std::vector<db::PoolKeyState> done;  // every key before them, held as filled
  for (const Trigger& t : r.triggers.rows()) {
    if (t.lines == LineSource::LiveThenSeed) continue;
    for (const char* ctx : {"vs:tarnished", "vs:other"}) {
      done.push_back(db::PoolKeyState{r.key(t.id, ctx), "ok", 1, std::nullopt, std::nullopt, std::nullopt});
    }
  }
  done.push_back(db::PoolKeyState{r.key("idle", r.idle), "ok", 1, std::nullopt, std::nullopt, std::nullopt});
  r.ready(done);
  r.step(1000);
  REQUIRE(r.llm.size() == 1);
  CHECK(r.path.running() == r.key("greet_npc", "-:-:-"));
  CHECK(r.user_text(0).find("the speaker greets them") != std::string::npos);
  CHECK(r.user_text(0).find("The foe in this fight") == std::string::npos);
  // Its lines kept, and the mutters' of another hour: an answer to each is next, and then nothing.
  const auto kept = [&](std::vector<std::string> with_lines) {
    r.answer(r.llm.size() * 1000 + 100, reply_of(kGood));
    REQUIRE(std::holds_alternative<db::PoolQuery>(r.db.back().op));
    db::PoolRows rows;
    rows.card = "vulgar_militia";
    rows.card_hash = r.militia().hash;
    rows.variant = "cutthroat";
    rows.keys = done;
    for (const std::string& k : with_lines) {
      rows.lines.push_back(db::PoolLineRow{static_cast<std::int64_t>(rows.lines.size() + 1), k, kGood[0]});
      rows.keys.push_back(db::PoolKeyState{k, "ok", 1, std::nullopt, std::nullopt, std::nullopt});
    }
    CHECK(r.path.on_result(proto::DbResult{r.db.back().seq, rows}, 0));
  };
  const std::string greet = r.key("greet_npc", "-:-:-");
  const std::string idle = r.key("idle", "-:day:-");
  const std::string to_idle = r.key("answer:idle", "-:-:-");
  const std::string to_greet = r.key("answer:greet_npc", "-:-:-");
  kept({greet, idle});
  r.step(2000);
  CHECK(r.path.running() == to_idle);
  CHECK(r.user_text(1).find("just muttered something") != std::string::npos);
  kept({greet, idle, to_idle});
  r.step(3000);
  CHECK(r.path.running() == to_greet);
  CHECK(r.user_text(2).find("has just come near and greeted the speaker") != std::string::npos);
  kept({greet, idle, to_idle, to_greet});
  r.step(4000);
  CHECK(r.llm.size() == 3);
}
