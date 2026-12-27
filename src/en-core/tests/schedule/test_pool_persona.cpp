// Bark pools, part (e) (cards.hpp's persona cards, bark_pool.hpp, pool_path.hpp; NPC §9.5, §9.11; S13.2.a slice 9):
// a persona who fights seeds the eight combat keys, all of them or none; its card for the pools (its stages as
// variants, its own name as its lexicon, its hash covering the player's layer); its keys parse; its batch is held to
// the cards' rules; its prompt is the persona's block at the key's stage; and the job fills its combat keys, `vs:other`
// first for a persona who can be summoned. A stage may carry a combat set of its own or bar the keys (Lore's S1,
// K278). The shipped wolf-headed warrior's file serves, its combat lines taken out and others written here with a
// companion layer: every line in this file is invented, but for the shipped ones the last cases quote.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <variant>
#include <vector>

#include "../identity/who_rig.hpp"
#include "en/core/bark_pool.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/identity.hpp"
#include "en/core/pool_path.hpp"
#include "en/core/predicates.hpp"
#include "en/core/speech_sanitizer.hpp"
#include "en/core/triggers.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;
namespace db = proto::db;

namespace {

constexpr std::string_view kPath = "personas/blaidd.toml";

// Eight combat keys, three invented lines each.
constexpr std::string_view kCombat = R"(
engaged     = ["Here it comes. Stand fast.", "Teeth bared. Let it try.", "Steady now, it charges."]
struck_hard = ["Hah! That one stung.", "A heavy hand, that.", "I felt that one."]
low_hp      = ["Not yet. Not like this.", "Still standing. Barely.", "Blood in my mouth. No matter."]
ally_fell   = ["One of ours is down!", "They fell. Make it pay.", "No! Fight on for them."]
foe_fell    = ["One less to face.", "Down it goes.", "That one stays down."]
status_self = ["Something foul is in me.", "My limbs grow heavy.", "This sickness gnaws."]
status_warn = ["Watch yourself, you're ailing!", "Get that seen to, quick!", "You're sick. Pull back."]
answer      = ["Aye, I hear you.", "Right with you.", "Understood. Press on."]
)";

constexpr std::string_view kCompanion = R"([companion]
skills = "A great sword swung in wide arcs, and a hunter's patience."
beside = "Calls out where a foe is closing, and says little else."

)";

// The shipped file without its combat lines: no combat key in its [seed], no stage set, no stage barred, and no
// companion layer.
std::string unfighting(std::string text) {
  std::string out;
  bool skip = false;
  for (std::size_t at = 0; at < text.size();) {
    const std::size_t eol = std::min(text.find('\n', at), text.size());
    const std::string_view line(text.data() + at, eol - at);
    if (line.starts_with("[")) {
      skip = line.starts_with("[companion]") ||
             (line.starts_with("[stages.seed]") && line.find("combat") != std::string_view::npos);
    }
    const bool combat = std::any_of(kPersonaCombatKeys.begin(), kPersonaCombatKeys.end(), [&](std::string_view k) {
      return line.starts_with(k) && line.substr(k.size()).find_first_not_of(' ') != std::string_view::npos &&
             line.substr(k.size())[line.substr(k.size()).find_first_not_of(' ')] == '=';
    });
    if (!skip && !combat && !line.starts_with("fights = ") && !line.starts_with("# The combat keys")) {
      out.append(line).append("\n");
    }
    at = eol + 1;
  }
  return out;
}

// A stage's table lines (`fields`, after its id) and its own [stages.seed] (`seed`, before the next stage).
std::string with_stage(std::string text, std::string_view stage, std::string_view fields, std::string_view seed = {}) {
  const std::size_t id = text.find("id = \"" + std::string(stage) + "\"");
  REQUIRE(id != std::string::npos);
  std::size_t next = text.find("[[stages]]", id);
  if (next == std::string::npos) next = text.size();
  if (!seed.empty()) text.insert(next, "[stages.seed]\n" + std::string(seed) + "\n");
  text.insert(text.find('\n', id) + 1, fields);
  return text;
}

// The file without its combat lines, `seed` lines after its [seed] header, and `before_seed` just before that header.
std::string blaidd_with(std::string_view seed, std::string_view before_seed = {}) {
  std::string text = unfighting(shipped_text(kPath));
  const std::size_t at = text.find("[seed]");
  REQUIRE(at != std::string::npos);
  const std::size_t eol = text.find('\n', at);
  REQUIRE(eol != std::string::npos);
  text.insert(eol + 1, seed);
  text.insert(at, before_seed);
  return text;
}

std::vector<ContentFile> fighting(std::string_view before_seed = {}) {
  return shipped_with({over(std::string(kPath), blaidd_with(kCombat, before_seed))});
}

std::size_t persona_index(const ContentPack& pack, std::string_view id) {
  for (std::size_t i = 0; i < pack.personas.size(); ++i) {
    if (pack.personas[i].id == id) return i;
  }
  FAIL("no persona " << id);
  return 0;
}

const Card& card_named(const std::vector<Card>& cards, std::string_view id) {
  for (const Card& c : cards) {
    if (c.id == id) return c;
  }
  FAIL("no card " << id);
  return cards.front();
}

std::string reply_of(const std::vector<std::string>& lines) {
  const nlohmann::json j = {{"lines", lines}};
  return j.dump();
}

// The cards of the personas who fight, by id; a character who fights has one of its own beside them.
std::vector<std::string> fighting_personas(const std::vector<ContentFile>& files, const Identity& id) {
  const ContentPack pack = pack_of(files);
  std::vector<std::string> out;
  for (const Card& c : id.persona_cards()) {
    const PersonaRow* row = pack.row(c.id.substr(c.id.find(':') + 1));
    REQUIRE(row != nullptr);
    if (!row->character) out.push_back(c.id);
  }
  std::sort(out.begin(), out.end());
  return out;
}

}  // namespace

TEST_CASE("pool persona: a persona who fights seeds all eight combat keys or none, each line held to the seed rules") {
  // The shipped personas: the four who fight (Lore's S1), the sleeping knight,
  // and the thirteen who answer a call (Lore's B88), every line clean.
  const Identity shipped = loaded(builtin_content());
  CHECK(fighting_personas(builtin_content(), shipped).size() == 18);
  // All eight: one card, its seeds clean (the others keep theirs).
  const Identity id = loaded(fighting());
  REQUIRE(fighting_personas(fighting(), id).size() == 18);
  // Seven of eight: the content load refuses the file.
  std::string seven(kCombat);
  seven.erase(seven.find("answer"));
  auto partial = load_content(shipped_with({over(std::string(kPath), blaidd_with(seven))}));
  REQUIRE_FALSE(partial.has_value());
  CHECK(has_problem(partial.error(), "a persona who fights seeds all eight combat keys"));
  // A line breaking the seed rules: an earlier meeting, the Tarnished in a combat seed, a name not its own.
  std::string bad(kCombat);
  bad.replace(bad.find("Here it comes. Stand fast."), 26, "Back again, Tarnished?");
  bad.replace(bad.find("Down it goes."), 13, "Tell Ranni it fell.");
  const auto refused = identity_of(shipped_with({over(std::string(kPath), blaidd_with(bad))}));
  REQUIRE_FALSE(refused.has_value());
  CHECK(has_problem(refused.error(), "seed.engaged[0]: implies an earlier meeting"));
  CHECK(has_problem(refused.error(), "seed.engaged[0]: names the Tarnished"));
  CHECK(has_problem(refused.error(), "seed.foe_fell[1]"));
  // Unless the [seed] lets it call on that name; which is the persona's own to say, and only where it fights.
  std::string calls(kCombat);
  calls.replace(calls.find("Down it goes."), 13, "Tell Ranni it fell.");
  calls += "lexicon = [\"Ranni\"]\n";
  CHECK(identity_of(shipped_with({over(std::string(kPath), blaidd_with(calls))})).has_value());
  auto peaceful = load_content(shipped_with({over(std::string(kPath), blaidd_with("lexicon = [\"Ranni\"]\n"))}));
  REQUIRE_FALSE(peaceful.has_value());
  CHECK(has_problem(peaceful.error(), "seed.lexicon: only a persona who fights"));
  // Nor does one who never fights say that it asks nothing once struck first; and it is a yes or a no.
  const auto silent = std::string(kCombat) + "asks_when_struck = false\n";
  CHECK(load_content(shipped_with({over(std::string(kPath), blaidd_with(silent))})).has_value());
  peaceful = load_content(shipped_with({over(std::string(kPath), blaidd_with("asks_when_struck = false\n"))}));
  REQUIRE_FALSE(peaceful.has_value());
  CHECK(has_problem(peaceful.error(), "seed.asks_when_struck: only a persona who fights"));
}

TEST_CASE("pool persona: its card: its stages as variants, its own name, its seeds, no ambient lines, its hash") {
  const std::vector<ContentFile> files = fighting();
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files);
  const std::size_t i = persona_index(pack, "blaidd");
  const Persona& p = pack.personas[i];
  CHECK(persona_fights(p));
  const Card* c = id.persona_card(i);
  REQUIRE(c != nullptr);
  CHECK(id.persona_card(persona_index(pack, "gideon_ofnir")) == nullptr);  // one who never fights
  CHECK(c->id == "persona:blaidd");
  CHECK(persona_of(*c) == "blaidd");
  CHECK(persona_of(*id.cards().find("vulgar_militia")).empty());
  CHECK(c->label_fallback == "Blaidd");
  CHECK(c->lexicon == std::vector<std::string>{"Blaidd"});
  CHECK(c->bark_words_max == kPersonaBarkWordsMax);
  CHECK_FALSE(c->ambient);
  CHECK(c->may_speak());
  REQUIRE(c->variants.size() == p.stages.size());
  for (std::size_t s = 0; s < p.stages.size(); ++s) CHECK(c->variants[s].id == p.stages[s].id);
  CHECK(c->seed.size() == kPersonaCombatKeys.size());
  CHECK(c->seed.at("engaged")[0] == "Here it comes. Stand fast.");
  CHECK_FALSE(c->seed.contains("greet"));  // its greetings are its own lines', never a bark key's
  // The pool hash: the file's alone, then both once the player's layer is merged.
  CHECK(c->hash == p.hash);
  CHECK(persona_pool_hash(p) == p.hash);
  Persona layered = p;
  layered.layer = PersonaLayer{.file = "layers/persona-blaidd.toml",
                               .persona = "blaidd",
                               .rev = 1,
                               .base_hash = p.hash,
                               .fields = nlohmann::json{{"instructions", "Speak slowly and with weight."}}};
  const std::string h = persona_pool_hash(layered);
  CHECK(h.size() == 8);
  CHECK(h != p.hash);
  layered.layer->fields["instructions"] = "Speak quickly.";
  CHECK(persona_pool_hash(layered) != h);
  // A title joins the lexicon without its article.
  Persona titled = p;
  titled.title = "the Grey Hound";
  REQUIRE(persona_bark_card(titled));
  CHECK(persona_bark_card(titled)->lexicon == std::vector<std::string>{"Blaidd", "Grey Hound"});
  // So do the names its [seed] lets it call on in a fight.
  Persona calls = p;
  calls.record["seed"]["lexicon"] = nlohmann::json::array({"Weir Mother", "Long Tide"});
  CHECK(persona_bark_card(calls)->lexicon == std::vector<std::string>{"Blaidd", "Weir Mother", "Long Tide"});
  CHECK(persona_bark_card(calls)->asks_when_struck);
  calls.record["seed"]["asks_when_struck"] = false;
  CHECK_FALSE(persona_bark_card(calls)->asks_when_struck);
}

TEST_CASE("pool persona: its key prints and parses back; a character's key still does not") {
  const PoolKey k{"persona:blaidd", "0123abcd4567ef89", "mistwood", "struck_hard", "vs:other"};
  CHECK(k.text() == "persona:blaidd@0123abcd4567ef89/mistwood/struck_hard/vs:other");
  REQUIRE(PoolKey::parse(k.text()) == k);
  CHECK(k.vs_other());
  for (const char* bad : {"persona:@1/-/engaged/vs:other", "character:x@1/-/engaged/vs:other"}) {
    CAPTURE(bad);
    CHECK_FALSE(PoolKey::parse(bad));
  }
}

TEST_CASE("pool persona: a batch is held to the cards' rules, its own name the only proper noun") {
  const std::vector<ContentFile> files = fighting();
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files);
  const Lexicon lexicon = lexicon_of(pack);
  const SpeechSanitizer sanitizer;
  const Card& c = *id.persona_card(persona_index(pack, "blaidd"));
  PoolChecks checks;
  checks.card = &c;
  checks.words = &id.cards().words;
  checks.lexicon = &lexicon;
  checks.sanitizer = &sanitizer;
  const PoolKey key{c.id, c.hash, "mistwood", "engaged", "vs:other"};
  const std::vector<std::string> lines = {
      "Stand with Blaidd, quick.", "Make way for Ranni.", "Watch its left side.",   "Close in, close in.",
      "Mind the claws.",          "Low and fast now.",      "It tires. Keep at it.", "Hold your ground.",
      "Strike when it turns.",    "Again, as before."};
  const PoolBatch b = validate_pool_batch(key, lines, checks);
  CHECK(b.ok());
  const auto why = [&](std::size_t i) -> std::optional<PoolRejection> {
    for (const PoolRejection& r : b.rejected) {
      if (r.index == i) return r;
    }
    return std::nullopt;
  };
  CHECK_FALSE(why(0));  // its own name
  REQUIRE(why(1));
  CHECK(why(1)->rule == BarkRule::ProperNoun);
  REQUIRE(why(9));
  CHECK(why(9)->rule == BarkRule::Amnesia);
  CHECK(b.accepted.size() == 8);
}

TEST_CASE("pool persona: the prompt is the persona's block at the key's stage, its companion layer in vs:other") {
  const std::vector<ContentFile> files = fighting(kCompanion);
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files);
  const std::size_t i = persona_index(pack, "blaidd");
  const Card& c = *id.persona_card(i);
  PoolPromptInput in;
  in.card = &c;
  in.persona = &pack.personas[i];
  in.variant = 1;  // after_darriwil
  in.key = PoolKey{c.id, c.hash, c.variants[1].id, "engaged", "vs:tarnished"};
  const auto text = [&](const PoolPromptInput& pin, std::size_t m) {
    const auto msgs = pool_messages(files, pin);
    REQUIRE(msgs.has_value());
    REQUIRE(msgs->size() == 2);
    std::string t;
    for (const proto::Part& p : (*msgs)[m].parts) t += p.text;
    return t;
  };
  const std::string sys = text(in, 0);
  CHECK(sys.starts_with("Who speaks: Blaidd"));  // the one it is for, before anything else (the owner, 2026-12-25)
  CHECK(sys.find("for them, one character in") != std::string::npos);
  CHECK(sys.find("What they do: a warrior who keeps his own counsel") != std::string::npos);
  CHECK(sys.find("Where their road stands now: The man you hunted is dead") != std::string::npos);
  CHECK(sys.find("The only proper names they may use: Blaidd.") != std::string::npos);
  CHECK(sys.find("nameless") == std::string::npos);
  CHECK(sys.find("meets every foe for the first time") == std::string::npos);  // no card's clause
  CHECK(text(in, 1).find("How the speaker fights") == std::string::npos);    // vs:tarnished: no companion layer
  // Its base stage's road at variant 0.
  in.variant = 0;
  CHECK(text(in, 0).find("Where their road stands now: You wait in the misty woods") != std::string::npos);
  // vs:other: the companion layer joins the moment.
  in.key.ctx = "vs:other";
  const std::string user = text(in, 1);
  CHECK(user.find("How the speaker fights: A great sword swung in wide arcs") != std::string::npos);
  CHECK(user.find("What the speaker says and notices beside the Tarnished: Calls out where a foe") !=
        std::string::npos);
  // A card's prompt has no persona block.
  PoolPromptInput card_in;
  card_in.card = id.cards().find("vulgar_militia");
  card_in.key = PoolKey{"vulgar_militia", card_in.card->hash, "cutthroat", "engaged", "vs:other"};
  const std::string card_sys = text(card_in, 0);
  CHECK(card_sys.find("nameless") != std::string::npos);
  CHECK(card_sys.find("Who speaks: Blaidd") == std::string::npos);
  CHECK(text(card_in, 1).find("How the speaker fights") == std::string::npos);
}

TEST_CASE("pool persona: a batch is given the road of its own stage, also after a stage that bars the keys (K278)") {
  const std::vector<ContentFile> files = builtin_content();
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files);
  const Triggers triggers = *Triggers::from(pack.others);
  const auto system_text = [&](const PoolPromptInput& in) {
    const auto messages = pool_messages(pack.others, in);
    REQUIRE(messages.has_value());
    std::string text;
    for (const proto::Part& part : messages->front().parts) text += part.text;
    return text;
  };
  std::size_t after_a_bar = 0;
  for (const std::string& card : fighting_personas(files, id)) {
    CAPTURE(card);
    const std::size_t i = persona_index(pack, card.substr(card.find(':') + 1));
    const Persona& p = pack.personas[i];
    const Card& c = *id.persona_card(i);
    std::string road;  // inherited from the last stage that has one (NPC §3.2)
    std::size_t variant = 0;
    for (std::size_t s = 0; s < p.stages.size(); ++s) {
      const auto& stage = p.record.at("stages").at(s);
      if (stage.contains("road")) road = stage.at("road").get<std::string>();
      if (!p.stages[s].fights) continue;
      CAPTURE(p.stages[s].id);
      REQUIRE(variant < c.variants.size());
      PoolPromptInput in;
      in.card = &c;
      in.variant = static_cast<std::uint8_t>(variant);
      in.persona = &p;
      in.key = pool_keys(c, p.stages[s].id, triggers, "", &p).front();
      REQUIRE_FALSE(road.empty());
      CHECK(system_text(in).find("Where their road stands now: " + road + "\n") != std::string::npos);
      if (variant != s) ++after_a_bar;
      ++variant;
    }
  }
  CHECK(after_a_bar > 0);  // the case would say nothing without one
  // A variant of no stage: who they are, and no stage's road, the first one's neither.
  const std::size_t b = persona_index(pack, "blaidd");
  Card stray = *id.persona_card(b);
  stray.variants.front().id = "no_such_stage";
  PoolPromptInput in;
  in.card = &stray;
  in.persona = &pack.personas[b];
  in.key = pool_keys(stray, "no_such_stage", triggers, "", &pack.personas[b]).front();
  const std::string text = system_text(in);
  CHECK(text.find("Who speaks: Blaidd") != std::string::npos);
  CHECK(text.find("Where their road stands now") == std::string::npos);
}

TEST_CASE("pool persona: Write lines now reads no persona's stage") {
  const std::vector<ContentFile> files = fighting();
  const Identity id = loaded(files);
  std::vector<Card> cards = id.cards().cards;
  cards.insert(cards.end(), id.persona_cards().begin(), id.persona_cards().end());
  PoolPath path;
  path.attach(true);
  path.set_cards(cards);
  std::vector<proto::DbRequest> db;
  path.pump(db);
  // Every card's older lines retire at load, the persona's among them.
  CHECK(std::any_of(db.begin(), db.end(), [&](const proto::DbRequest& r) {
    const auto* x = std::get_if<db::PoolRetire>(&r.op);
    return x != nullptr && x->card == "persona:blaidd" && x->card_hash == card_named(cards, "persona:blaidd").hash;
  }));
  for (const proto::DbRequest& r : db) REQUIRE(path.on_result(proto::DbResult{r.seq, db::Done{}}, 0));
  db.clear();
  REQUIRE(path.prebake(cards));
  path.pump(db);
  CHECK(std::any_of(db.begin(), db.end(), [](const proto::DbRequest& r) {
    const auto* q = std::get_if<db::PoolQuery>(&r.op);
    return q != nullptr && q->card == "vulgar_militia";
  }));
  CHECK(std::none_of(db.begin(), db.end(), [](const proto::DbRequest& r) {
    const auto* q = std::get_if<db::PoolQuery>(&r.op);
    return q != nullptr && q->card.starts_with("persona:");
  }));
  CHECK_FALSE(path.met("persona:blaidd", card_named(cards, "persona:blaidd").hash));
}

TEST_CASE("pool persona: the job fills its combat keys at its stage, vs:other first when it can be summoned") {
  const std::vector<std::string> good = {
      "Keep moving, don't let it pin you.", "Stay low and strike at its flank.", "Hold steady, this fight goes on.",
      "Watch its reach, it hits hard.",     "Back to back, we see this through.", "Give it nowhere to turn.",
      "Eyes up, it still stands.",          "Grit your teeth and fight on.",      "Make every blow count."};
  for (const bool summoned : {false, true}) {
    CAPTURE(summoned);
    const std::vector<ContentFile> files = fighting(summoned ? kCompanion : std::string_view());
    const ContentPack pack = pack_of(files);
    const Identity id = loaded(files);
    const Predicates predicates;
    const Directory dir = Directory::build(pack, Realm::Game, predicates);
    const Lexicon lexicon = lexicon_of(pack);
    const Triggers triggers = *Triggers::from(pack.others);
    const SpeechSanitizer sanitizer;
    std::vector<ContentFile> prompts;
    for (const ContentFile& f : files) {
      if (f.path.starts_with("prompts/pool/") || f.path.starts_with("prompts/registers/")) prompts.push_back(f);
    }
    std::vector<Card> cards = id.cards().cards;
    cards.insert(cards.end(), id.persona_cards().begin(), id.persona_cards().end());
    const Card& c = card_named(cards, "persona:blaidd");
    PoolPath path;
    std::vector<proto::DbRequest> db;
    std::vector<proto::LlmRequest> llm;
    path.attach(true);
    path.set_cards(cards);
    // Met at the stage it is at: that stage's keys, read and found empty.
    path.saw(c, "after_darriwil");
    path.pump(db);
    for (const proto::DbRequest& r : db) {
      if (const auto* q = std::get_if<db::PoolQuery>(&r.op)) {
        CHECK(q->card == c.id);
        CHECK(q->variant == "after_darriwil");
        db::PoolRows rows;
        rows.card = q->card;
        rows.card_hash = q->card_hash;
        rows.variant = q->variant;
        rows.now_ms = 1764201600000;
        REQUIRE(path.on_result(proto::DbResult{r.seq, rows}, 0));
      } else {
        REQUIRE(path.on_result(proto::DbResult{r.seq, db::Done{}}, 0));
      }
    }
    db.clear();
    PoolJobInput in;
    in.cards = cards;
    in.personas = &dir;
    in.triggers = &triggers;
    in.prompts = prompts;
    in.words = &id.cards().words;
    in.lexicon = &lexicon;
    in.sanitizer = &sanitizer;
    in.idle_ctx = "-:night:-";
    in.max_jobs = 60;
    in.calm = true;
    std::vector<std::string> keys;
    for (Mono at = 1000; keys.size() < 8; at += 1000) {
      path.step(at, in, llm);
      const std::string running = path.running();
      if (running.empty()) break;
      keys.push_back(running);
      if (keys.size() == 1) {
        // Its call carries the persona's block.
        const auto& req = std::get<proto::ChatRequest>(llm.back().body);
        std::string sys;
        for (const proto::Part& p : req.messages.front().parts) sys += p.text;
        CHECK(sys.find("Who speaks: Blaidd") != std::string::npos);
      }
      proto::LlmEvent e;
      e.kind = proto::EventKind::Ended;
      e.id = llm.back().id;
      proto::ChatResult res;
      res.text = reply_of(good);
      res.model = "invented-model";
      e.chat = res;
      path.on_llm(e, at + 500, in);
      path.pump(db);
      REQUIRE_FALSE(db.empty());
      const auto* put = std::get_if<db::PoolPut>(&db.front().op);
      REQUIRE(put != nullptr);
      CHECK(put->card == c.id);
      db.clear();
    }
    const std::string at = "persona:blaidd@" + c.hash + "/after_darriwil/";
    const std::string first = summoned ? "vs:other" : "vs:tarnished", second = summoned ? "vs:tarnished" : "vs:other";
    REQUIRE(keys.size() >= 4);
    CHECK(keys[0] == at + "ally_fell/" + first);
    CHECK(keys[1] == at + "ally_fell/" + second);
    CHECK(keys[2] == at + "foe_fell/" + first);
    CHECK(keys[3] == at + "foe_fell/" + second);
    // Its combat keys and the keys no one seeds, never a card's own: no player_fell, no idle.
    for (const std::string& k : keys) {
      CAPTURE(k);
      CHECK(k.starts_with(at));
      CHECK(k.find("/player_fell/") == std::string::npos);
      CHECK(k.find("/idle/") == std::string::npos);
      CHECK(k.find("-:night:-") == std::string::npos);
    }
  }
}

TEST_CASE("pool persona: those who fight (Lore's S1): a stage's own set served there, a barred stage no variant") {
  const std::vector<ContentFile> files = builtin_content();
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files);  // every line of theirs held to the seed rules, each stage's set too
  const std::vector<std::string> fighters = fighting_personas(files, id);
  CHECK(fighters == std::vector<std::string>{"persona:alexander", "persona:bernahl", "persona:blaidd",
                                             "persona:boggart", "persona:d", "persona:devin", "persona:dung_eater",
                                             "persona:edgar", "persona:jerren", "persona:melina",
                                             "persona:millicent", "persona:nepheli_loux", "persona:patches",
                                             "persona:rogier", "persona:sellen", "persona:shabriri", "persona:varre",
                                             "persona:yura"});
  const auto variant_ids = [](const Card& c) {
    std::vector<std::string> out;
    for (const CardVariant& v : c.variants) out.push_back(v.id);
    return out;
  };
  // Each stage that bars the combat keys is no variant; every other stage is one.
  const std::vector<std::pair<std::string_view, std::vector<std::string>>> barred = {
      {"blaidd", {"imprisoned", "let_out"}}, {"alexander", {"stuck", "stuck_again"}}, {"patches", {"wounded"}},
      {"varre", {"maze_beaten"}}, {"d", {"dead"}},
      {"nepheli_loux", {"hold_after_castle", "heartsick", "restored"}},
      {"rogier", {"hold", "mark_sought", "named", "counsel", "sleeping", "asleep"}},
      {"sellen", {"true_body", "stone_given", "ruined", "dead"}},
      {"millicent", {"in_the_church", "after_sisters"}}, {"boggart", {"dying"}}, {"yura", {"dying"}},
      {"dung_eater", {"in_the_hold", "key_given", "dead"}},
      {"melina", {"at_grace", "accord", "hold_shown", "plateau_told", "door_refused", "own_choice", "at_forge",
                  "forsaken", "burnt"}},
      {"bernahl", {"dead"}}, {"edgar", {"dead"}}, {"jerren", {}}, {"shabriri", {}}};
  for (const auto& [who, stages] : barred) {
    CAPTURE(who);
    const std::size_t i = persona_index(pack, who);
    const Persona& p = pack.personas[i];
    const Card& c = *id.persona_card(i);
    std::vector<std::string> want;
    for (const PersonaStage& s : p.stages) {
      const bool bars = std::find(stages.begin(), stages.end(), s.id) != stages.end();
      CHECK(s.fights == !bars);
      if (!bars) want.push_back(s.id);
    }
    CHECK(variant_ids(c) == want);
    CHECK(c.seed.size() == kPersonaCombatKeys.size());
    if (who != "blaidd") CHECK(c.variant_seed.empty());
  }
  // The maddened stage's own set: served at it, the persona's own everywhere else.
  const std::size_t b = persona_index(pack, "blaidd");
  const Persona& p = pack.personas[b];
  const Card& c = *id.persona_card(b);
  REQUIRE(c.variant_seed.size() == 1);
  REQUIRE(c.variant_seed.contains("mad"));
  CHECK(c.variant_seed.at("mad").size() == kPersonaCombatKeys.size());
  REQUIRE(c.seed_of("mad", "engaged") != nullptr);
  CHECK((*c.seed_of("mad", "engaged"))[0] == "No further. Not one step.");
  CHECK(c.seed_of("sworn", "engaged") == &c.seed.at("engaged"));
  CHECK(c.seed_of("mad", "greet") == nullptr);
  std::size_t mad = 0;
  while (p.stages[mad].id != "mad") ++mad;
  CHECK(p.seed_at(mad, "low_hp")[0] == "Legs, hold. Hold!");
  CHECK(p.seed_at(mad - 1, "low_hp") == p.seed_at(0, "low_hp"));
  // The pools read a stage that bars the keys not at all, and the maddened stage as any other.
  const std::vector<Card> cards(id.persona_cards().begin(), id.persona_cards().end());
  PoolPath path;
  path.attach(true);
  path.set_cards(cards);
  std::vector<proto::DbRequest> db;
  path.pump(db);
  for (const proto::DbRequest& r : db) REQUIRE(path.on_result(proto::DbResult{r.seq, db::Done{}}, 0));
  db.clear();
  path.saw(c, "imprisoned");
  path.pump(db);
  CHECK(db.empty());
  path.saw(c, "mad");
  path.pump(db);
  REQUIRE(db.size() == 1);
  const auto* q = std::get_if<db::PoolQuery>(&db[0].op);
  REQUIRE(q != nullptr);
  CHECK(q->variant == "mad");
}

TEST_CASE("pool persona: who answers a call meets other foes first (Lore's B88); the white mask never does") {
  const std::vector<ContentFile> files = builtin_content();
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files);
  const Triggers triggers = *Triggers::from(pack.others);
  const std::vector<std::pair<std::string_view, bool>> called = {
      {"alexander", true}, {"bernahl", true},   {"blaidd", true},    {"boggart", true},      {"d", true},
      {"devin", true},     {"dung_eater", true}, {"edgar", true},    {"jerren", true},       {"melina", true},
      {"millicent", true}, {"nepheli_loux", true}, {"patches", true}, {"rogier", true},      {"sellen", true},
      {"shabriri", true},  {"varre", false},    {"yura", true}};
  REQUIRE(called.size() == fighting_personas(files, id).size());
  for (const auto& [who, answers] : called) {
    CAPTURE(who);
    const std::size_t i = persona_index(pack, who);
    const Persona& p = pack.personas[i];
    CHECK(p.record.contains("companion") == answers);
    const Card& c = *id.persona_card(i);
    REQUIRE_FALSE(c.variants.empty());
    const std::vector<PoolKey> keys = pool_keys(c, c.variants.front().id, triggers, "", &p);
    REQUIRE_FALSE(keys.empty());
    CHECK(keys.front().ctx == (answers ? "vs:other" : "vs:tarnished"));
  }
}

TEST_CASE("pool persona: a stage's combat set is all eight keys or none, only where the persona fights, never barred") {
  const auto problems = [](const std::string& text) {
    auto r = load_content(shipped_with({over(std::string(kPath), text)}));
    REQUIRE_FALSE(r.has_value());
    return r.error();
  };
  const std::string fights = blaidd_with(kCombat);
  const std::string calm = unfighting(shipped_text(kPath));
  std::string seven(kCombat);
  seven.erase(seven.find("answer"));
  // Seven keys at a stage.
  CHECK(has_problem(problems(with_stage(fights, "sworn", "", seven)), "stages[2].seed: a stage's combat keys are all eight"));
  // A stage's set where the persona has none of its own.
  CHECK(has_problem(problems(with_stage(calm, "sworn", "", kCombat)), "combat keys at a stage need the persona's own"));
  // `fights`: false or "written", only where the persona fights; false never beside a set of the stage's own.
  CHECK(has_problem(problems(with_stage(fights, "sworn", "fights = true\n")), "fights: only false or \"written\""));
  CHECK(has_problem(problems(with_stage(fights, "sworn", "fights = \"some\"\n")), "fights: must be one of written"));
  CHECK(has_problem(problems(with_stage(calm, "sworn", "fights = \"written\"\n")), "fights: only a persona who fights"));
  CHECK(has_problem(problems("fights = \"written\"\n" + calm), "fights: only a persona who fights"));
  CHECK(has_problem(problems("fights = false\n" + fights), "fights: must be a string"));
  CHECK(has_problem(problems(with_stage(calm, "sworn", "fights = false\n")), "fights: only a persona who fights"));
  CHECK(has_problem(problems(with_stage(fights, "sworn", "fights = false\n", kCombat)),
                    "fights: a stage that bars the combat keys carries none of its own"));
  // A stage's set is held to the seed rules under its own name.
  std::string bad(kCombat);
  bad.replace(bad.find("Here it comes. Stand fast."), 26, "Back again, are you?");
  const auto refused = identity_of(shipped_with({over(std::string(kPath), with_stage(fights, "sworn", "", bad))}));
  REQUIRE_FALSE(refused.has_value());
  CHECK(has_problem(refused.error(), "stages.sworn.seed.engaged[0]: implies an earlier meeting"));
  // Clean, it loads, and the later stages keep it until one sets its own.
  const std::vector<ContentFile> files = shipped_with({over(std::string(kPath), with_stage(fights, "sworn", "", kCombat))});
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files);
  const Card& c = *id.persona_card(persona_index(pack, "blaidd"));
  CHECK(c.variant_seed.empty());  // the same lines as the persona's own
}

TEST_CASE("pool persona: with its written lines alone, at a stage or for good, nothing is read or made ready for it") {
  const auto card_with = [](const std::string& text) {
    const std::vector<ContentFile> files = shipped_with({over(std::string(kPath), text)});
    const ContentPack pack = pack_of(files);
    return *loaded(files).persona_card(persona_index(pack, "blaidd"));
  };
  const auto written = [](const Card& c) {
    std::vector<std::string> out;
    for (const CardVariant& v : c.variants) {
      if (v.written) out.push_back(v.id);
    }
    return out;
  };
  const std::string fights = blaidd_with(kCombat);
  const Card none = card_with(fights);
  CHECK(written(none).empty());
  // Its own set beside it is allowed: those are the written lines there.
  const Card one = card_with(with_stage(fights, "sworn", "fights = \"written\"\n", kCombat));
  CHECK(written(one) == std::vector<std::string>{"sworn"});
  CHECK(one.variants.size() == none.variants.size());
  const Card all = card_with("fights = \"written\"\n" + fights);
  CHECK(written(all).size() == none.variants.size());

  PoolPath path;
  path.attach(true);
  path.set_cards(std::vector<Card>{one});
  path.saw(one, "sworn");
  CHECK(path.asked() == 0);
  path.saw(one, one.variants.front().id);
  CHECK(path.asked() == 1);
}

TEST_CASE("pool character: its prompt is its bio's block, never its later truths, and it gloats where its bio seeds it") {
  // NPC §4.5: an invented boss, whose bio is a persona's record of one stage; here it gloats over the Tarnished's fall.
  constexpr std::string_view kWarden = "characters/test_tollwarden.toml";
  const auto files_with = [&](std::string_view gloat) {
    std::vector<ContentFile> files = builtin_content();
    for (ContentFile& f : files_under("tests/scenarios/talk/roster-overrides/", ContentOrigin::Override)) {
      if (f.path == kWarden) f.text += gloat;  // [seed] is the file's last table
      files.push_back(std::move(f));
    }
    return files;
  };
  const std::vector<ContentFile> files =
      files_with("player_fell = [\"Paid, and closed.\", \"The bridge is quit of you.\", \"Your debt ends here.\"]\n");
  const ContentPack pack = pack_of(files);
  const Identity id = loaded(files);
  const std::size_t i = persona_index(pack, "test_tollwarden");
  REQUIRE(id.persona_card(i) != nullptr);
  const Card& c = *id.persona_card(i);
  CHECK(c.seed.contains("player_fell"));
  PoolPromptInput pin;
  pin.card = &c;
  pin.persona = &pack.personas[i];
  pin.key = PoolKey{c.id, c.hash, c.variants[0].id, "player_fell", "vs:tarnished"};
  const auto msgs = pool_messages(files, pin);
  REQUIRE(msgs.has_value());
  REQUIRE(msgs->size() == 2);
  std::string sys, user;
  for (const proto::Part& p : (*msgs)[0].parts) sys += p.text;
  for (const proto::Part& p : (*msgs)[1].parts) user += p.text;
  CHECK(sys.find("Who speaks: an armoured toll-keeper") != std::string::npos);
  CHECK(sys.find("Who they are: The keeper of an old toll bridge") != std::string::npos);
  CHECK(sys.find("Their ground: the bridge and its gatehouse") != std::string::npos);
  CHECK(sys.find("What they know: Every traveller who has crossed has paid the toll.") != std::string::npos);
  CHECK(sys.find("Whom they serve") == std::string::npos);  // its bio names no one
  CHECK(sys.find("They use no proper names at all.") != std::string::npos);
  CHECK(sys.find("castle on the cliffs") == std::string::npos);  // a later truth: the store serves every playthrough
  CHECK(user.find("the Tarnished has just fallen to the speaker's side") != std::string::npos);

  // The job's keys: the gloat among them only when the bio seeds one, and never a card's calm moments.
  const std::vector<std::string> good = {"Settle what is owed.",   "The count goes on.",      "Another mark in the book.",
                                         "No one crosses unpaid.", "I keep the tally still.", "Your credit runs out.",
                                         "This is still due.",     "The sum is not met.",     "Add that to the rest."};
  for (const bool gloats : {true, false}) {
    CAPTURE(gloats);
    const std::vector<ContentFile> mine = gloats ? files : files_with("");
    const ContentPack p = pack_of(mine);
    const Identity who = loaded(mine);
    const Predicates predicates;
    const Directory dir = Directory::build(p, Realm::Game, predicates);
    const Lexicon lexicon = lexicon_of(p);
    const Triggers triggers = *Triggers::from(p.others);
    const SpeechSanitizer sanitizer;
    std::vector<ContentFile> prompts;
    for (const ContentFile& f : mine) {
      if (f.path.starts_with("prompts/pool/") || f.path.starts_with("prompts/registers/")) prompts.push_back(f);
    }
    std::vector<Card> cards(who.persona_cards().begin(), who.persona_cards().end());
    const Card& card = card_named(cards, "persona:test_tollwarden");
    PoolPath path;
    std::vector<proto::DbRequest> db;
    std::vector<proto::LlmRequest> llm;
    path.attach(true);
    path.set_cards(cards);
    path.saw(card, "base");
    path.pump(db);
    for (const proto::DbRequest& r : db) {
      if (const auto* q = std::get_if<db::PoolQuery>(&r.op)) {
        db::PoolRows rows;
        rows.card = q->card;
        rows.card_hash = q->card_hash;
        rows.variant = q->variant;
        rows.now_ms = 1764201600000;
        REQUIRE(path.on_result(proto::DbResult{r.seq, rows}, 0));
      } else {
        REQUIRE(path.on_result(proto::DbResult{r.seq, db::Done{}}, 0));
      }
    }
    db.clear();
    PoolJobInput in;
    in.cards = cards;
    in.personas = &dir;
    in.triggers = &triggers;
    in.prompts = prompts;
    in.words = &who.cards().words;
    in.lexicon = &lexicon;
    in.sanitizer = &sanitizer;
    in.idle_ctx = "-:night:-";
    in.max_jobs = 60;
    in.calm = true;
    std::vector<std::string> keys;
    for (Mono at = 1000; keys.size() < 40; at += 1000) {
      path.step(at, in, llm);
      if (path.running().empty()) break;
      keys.push_back(path.running());
      proto::LlmEvent e;
      e.kind = proto::EventKind::Ended;
      e.id = llm.back().id;
      proto::ChatResult res;
      res.text = reply_of(good);
      res.model = "invented-model";
      e.chat = res;
      path.on_llm(e, at + 500, in);
      path.pump(db);
      for (const proto::DbRequest& r : db) (void)path.on_result(proto::DbResult{r.seq, db::Done{}}, at + 600);
      db.clear();
    }
    CHECK(keys.size() < 40);
    const auto held = [&](std::string_view trigger) {
      return std::count_if(keys.begin(), keys.end(), [&](const std::string& k) {
        return k.starts_with("persona:test_tollwarden@" + card.hash + "/base/" + std::string(trigger) + "/");
      });
    };
    CHECK(held("engaged") >= 1);
    CHECK(held("foe_healed") >= 1);  // a key no one seeds
    CHECK(held("player_fell") == (gloats ? 1 : 0));
    CHECK(held("idle") == 0);
    CHECK(held("greet_npc") == 0);
  }
}
