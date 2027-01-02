#pragma once
// A conversation on a simulated clock, for the conversation's tests: the stubs' speech (stubs.hpp), the shipped test
// persona bound to an invented character by the tests' overrides, and an invented second persona; a world of one
// snapshot the tests change, stepped as the core steps it (a snapshot every 250 ms, ticks between). All data is
// invented.
#include <doctest.h>

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "en/core/conversation.hpp"
#include "en/core/stubs.hpp"
#include "../test_files.hpp"
#include "fake_voice.hpp"

namespace en::core::test {

inline constexpr proto::ChrHandle kPlayer{1};
inline constexpr proto::ChrHandle kKeeper{0x500};  // the test persona, row 81100
inline constexpr proto::ChrHandle kWren{0x600};    // an invented second persona, row 4100
inline constexpr proto::ChrHandle kWolf{0x700};    // an invented hostile

inline constexpr const char* kWrenRecord = R"toml(id = "wren"
schema = 1
display_name_fallback = "Wren"
register = "colloquial"
pronouns = "she"
deflections = ["Not today.", "Ask the wind.", "That is mine to keep."]
[[stages]]
id = "base"
when = "true"
road = "You mend nets by the ford."
at = "limgrave"
state = "awake"
)toml";

inline std::vector<ContentFile> rig_content(const std::string& wren = kWrenRecord) {
  std::vector<ContentFile> files = builtin_content();
  files.push_back(ContentFile{"identity/personas.toml", R"toml(schema = 1
[[persona]]
id = "lantern_keeper"
file = "personas/lantern_keeper.toml"
npc_params = [ { param = 81100, form = "default", verified = true } ]
test_only = true
[[persona]]
id = "wren"
file = "personas/wren.toml"
npc_params = [ { param = 4100, form = "default", verified = true } ]
)toml",
                              ContentOrigin::Override});
  files.push_back(ContentFile{"personas/wren.toml", wren, ContentOrigin::Override});
  return files;
}

inline proto::Chr character(proto::ChrHandle h, std::uint32_t param, float dist, float bearing = 0.0f) {
  proto::Chr c;
  c.handle = h;
  c.param = param;
  c.dist_m = dist;
  c.bearing_deg = bearing;
  c.hp = proto::Meter{100, 100};
  c.on_screen = true;
  return c;
}

class Rig {
 public:
  explicit Rig(const std::string& wren = kWrenRecord, std::vector<ContentFile> more = {}) {
    std::vector<ContentFile> files = rig_content(wren);
    files.insert(files.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
    auto pack = load_content(files);
    REQUIRE(pack.has_value());
    cast_ = Directory::build(std::move(*pack), Realm::Eval, predicates_);
    snap.mono_ms = 0;
    for (auto& g : snap.health.groups) g.state = proto::GroupState::Ok;
    snap.life.main_player = true;
    snap.life.screen = proto::Screen::InGame;
    snap.ui.hud = proto::HudState::Default;
    snap.ui.subtitles_on = true;
    proto::Player p;
    p.handle = kPlayer;
    p.hp = proto::Meter{500, 500};
    snap.player = p;
    snap.clock = proto::Clock{18, 30};
    keeper(2.5f, 5.0f);
  }

  // The keeper at a distance and a bearing (it is put back if it was taken away).
  proto::Chr& keeper(float dist, float bearing = 5.0f) {
    for (proto::Chr& c : snap.chars) {
      if (c.handle == kKeeper) {
        c.dist_m = dist;
        c.bearing_deg = bearing;
        return c;
      }
    }
    (void)snap.chars.try_push_back(character(kKeeper, 81100, dist, bearing));
    return snap.chars[snap.chars.size() - 1];
  }
  proto::Chr* find(proto::ChrHandle h) {
    for (proto::Chr& c : snap.chars) {
      if (c.handle == h) return &c;
    }
    return nullptr;
  }
  void remove(proto::ChrHandle h) {
    decltype(snap.chars) kept;
    for (const proto::Chr& c : snap.chars) {
      if (c.handle != h) (void)kept.try_push_back(c);
    }
    snap.chars = kept;
  }
  void add(const proto::Chr& c) { (void)snap.chars.try_push_back(c); }

  ConversationWorld world(bool fresh) {
    ConversationWorld w;
    w.snapshot = &snap;
    w.fresh = fresh;
    w.in_world = in_world;
    w.loading = loading;
    w.dormant = dormant;
    w.gap_hold = gap_hold;
    w.speech = speech;
    w.combat = combat;
    w.player_died = died;
    w.cast = &cast_;
    w.predicates = &predicates_;
    w.facts = facts;
    w.hostile = [this](const proto::Chr& c) { return std::ranges::find(hostile_, c.team) != hostile_.end(); };
    w.log = &log;
    w.answer = answer;
    w.observer = observer;
    if (voice) w.voice = &voice_now;
    w.allows = allows;
    if (flags) w.flags = &*flags;
    if (knowledge) w.knowledge = &*knowledge;
    w.world_model = world_model;
    if (game_talk) w.game_talk = &*game_talk;
    if (rows) w.rows = &*rows;
    if (!overheard.empty()) w.just_now = [this](std::size_t) { return overheard; };
    w.decisions = decisions;
    w.decisions_bound_ms = decisions_bound_ms;
    if (hears) {
      w.hearing = [this](std::optional<std::size_t>) {
        std::vector<std::size_t> out;
        for (const std::string& id : *hears) {
          if (const auto i = cast_.find(id)) out.push_back(*i);
        }
        return out;
      };
    }
    return w;
  }

  // One step at the rig's time: a snapshot (fresh), or the event given.
  const ConversationOutput& step(const proto::UiEvent* ui = nullptr, const proto::LlmEvent* llm = nullptr,
                                 bool fresh = false) {
    snap.mono_ms = now;
    ConversationInput in;
    in.now = now;
    if (voice) voice_now = proto::SpeechNow{voiced, voice->states(now)};
    in.world = world(fresh);
    in.ui = ui;
    in.llm = llm;
    return took(conv.step(in));
  }
  // An error inside at this moment, or as an event is taken (ARCH R8): the core's own answer to it (core.cpp's run of
  // the conversation).
  const ConversationOutput& fault(const proto::UiEvent* ui = nullptr) {
    snap.mono_ms = now;
    ConversationInput in;
    in.now = now;
    in.world = world(false);
    in.ui = ui;
    ConversationOutput o;
    conv.let_go(in, o);
    return took(std::move(o));
  }
  const ConversationOutput& took(ConversationOutput o) {
    last = std::move(o);
    if (voice) voice->take(last.voice, now);
    if (last.held) held.push_back(std::string(last.held->what) + " " + std::string(last.held->by));
    for (const Commit& c : last.commits) {
      log.apply(c);
      commits.push_back(c);
    }
    for (const auto& r : last.requests) requests.push_back(r);
    for (const auto id : last.cancels) cancels.push_back(id);
    for (const CallNote& n : last.calls) notes.push_back(n);
    for (const proto::DecisionPick& p : last.decided) decided.push_back(p);
    if (last.ended) ended.push_back(*last.ended);
    for (const proto::Toast& t : last.ui.toasts) {
      if (std::find(toasts.begin(), toasts.end(), t.text) == toasts.end()) toasts.push_back(t.text);
    }
    if (auto_ack && last.ui.page && last.ui.page->kind == proto::PageKind::Speech && !(acked && *acked == last.ui.page->id)) {
      const proto::UiEvent shown{proto::UiEvent::PageShown{last.ui.page->id, now}};
      acked = last.ui.page->id;
      return step(&shown);
    }
    return last;
  }
  const ConversationOutput& snapshot() { return step(nullptr, nullptr, true); }
  // Time passes: a snapshot every 250 ms, a tick every 50 ms between.
  void wait(Mono ms) {
    const Mono until = now + ms;
    while (now < until) {
      now = std::min<Mono>(until, now + 50);
      if (now % 250 == 0) {
        snapshot();
      } else {
        step();
      }
    }
  }
  const ConversationOutput& ui(const proto::UiEvent& e) { return step(&e); }
  const ConversationOutput& open() { return ui(proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}); }
  const ConversationOutput& say(const std::string& text) { return ui(proto::UiEvent{proto::UiEvent::Submit{text}}); }
  // A line from a box that goes with it (chat.stay off), and the overlay's answer once the model has shut it.
  const ConversationOutput& send(const std::string& text, const std::string& to = "") {
    proto::UiEvent::Submit e{text, to};
    e.leaves = true;
    const bool was = conv.box_open();
    ui(proto::UiEvent{e});
    return was && !conv.box_open() ? close(proto::CloseReason::Shut) : last;
  }
  const ConversationOutput& close(proto::CloseReason why, const std::string& draft = "") {
    return ui(proto::UiEvent{proto::UiEvent::Close{why, draft, ""}});
  }
  const ConversationOutput& shown(proto::PageId id) { return ui(proto::UiEvent{proto::UiEvent::PageShown{id, now}}); }
  const ConversationOutput& skip(proto::PageId id) { return ui(proto::UiEvent{proto::UiEvent::Skip{id}}); }

  const ConversationOutput& llm(proto::EventKind kind, std::string text = "",
                                proto::ErrorClass error = proto::ErrorClass::None) {
    proto::LlmEvent e;
    e.kind = kind;
    e.id = requests.empty() ? 0 : requests.back().id;
    e.text = std::move(text);
    if (kind == proto::EventKind::Ended) {
      proto::ChatResult r;
      r.error = error;
      e.chat = r;
    }
    return step(nullptr, &e);
  }
  const ConversationOutput& delta(const std::string& text) { return llm(proto::EventKind::Delta, text); }
  // The newest decision call (NPC §9.2's addressee), and its end with the pick of `key`.
  [[nodiscard]] const proto::LlmRequest* decision() const {
    for (auto it = requests.rbegin(); it != requests.rend(); ++it) {
      if (it->kind() == proto::RequestKind::Decision) return &*it;
    }
    return nullptr;
  }
  const ConversationOutput& picked(const std::string& key) {
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = decision() != nullptr ? decision()->id : 0;
    proto::DecisionPick p;
    p.key = key;
    p.by = proto::DecidedBy::Model;
    e.pick = p;
    return step(nullptr, &e);
  }
  const ConversationOutput& finish(proto::ErrorClass error = proto::ErrorClass::None) {
    return llm(proto::EventKind::Ended, "", error);
  }

  // Warms the observer (3 s free of native talk, 3 s since the keeper came within reach) and opens the box.
  void open_box() {
    wait(3250);
    open();
    REQUIRE(conv.box_open());
  }

  [[nodiscard]] std::vector<Commit> of(Commit::Kind k) const {
    std::vector<Commit> out;
    for (const Commit& c : commits) {
      if (c.kind == k) out.push_back(c);
    }
    return out;
  }
  [[nodiscard]] std::optional<proto::PageView> page() const { return last.ui.page; }
  [[nodiscard]] bool toasted(const std::string& text) const {
    return std::find(toasts.begin(), toasts.end(), text) != toasts.end();
  }

  stubs::StubSpeech stub;
  Conversation conv{stub.parts()};
  MemoryLog log;
  proto::WorldSnapshot snap;
  Mono now = 0;
  bool in_world = true, loading = false, dormant = false, speech = true, combat = false, died = false;
  bool observer = false;  // S3's talk observer has passed for the build
  bool gap_hold = false;  // dormant only because the gate closed on a gap alone (S14.1.q)
  PredicateFacts facts;
  std::optional<FlagState> flags;  // the flag state, where a case reads the Tarnished's region (O219)
  std::optional<KnowledgeView> knowledge;  // the core's view of it, where a case gives each persona's stages by hand
  const Knowledge* world_model = nullptr;             // what the world holds, where a case builds it
  std::optional<GameTalk> game_talk;                  // the game's own lines ahead, of somebody
  std::vector<std::string> overheard;                 // block 9's "just now", whoever it is for
  std::optional<ConversationWorld::Answer> answer;  // target rule 0's line, while it may be answered
  std::optional<TalkRows> rows;                     // what somebody's own list holds
  std::optional<std::vector<std::string>> hears;     // who hears the Tarnished (Augur's in_hearing), by persona id
  bool decisions = false;           // the `decisions` slot usable (NPC §9.2's addressee)
  Mono decisions_bound_ms = 1500;   // its first-token bound, cloud's
  std::optional<Voice> voice;                        // a voice made up here (fake_voice.hpp); none: text alone
  std::vector<std::string> voiced = {"lantern_keeper"};  // whose it is
  proto::SpeechNow voice_now;
  std::function<bool(std::size_t, Allow)> allows;  // none: everything is allowed
  bool auto_ack = true;  // the fake surface acknowledges each speech page on the step it appears
  std::optional<proto::PageId> acked;

  ConversationOutput last;
  std::vector<Commit> commits;
  std::vector<std::string> held;  // each note on an answer held back, as "what by"
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  std::vector<CallNote> notes;                  // for the model calls' record
  std::vector<proto::DecisionPick> decided;     // each decision call's end, for its row (ARCH §11.8)
  std::vector<EndReason> ended;
  std::vector<std::string> toasts;  // every text that has been up

  [[nodiscard]] const Directory& cast() const noexcept { return cast_; }

 private:
  Predicates predicates_;
  Directory cast_;
  std::vector<std::uint8_t> hostile_{6, 7, 27, 29};
};

}  // namespace en::core::test
