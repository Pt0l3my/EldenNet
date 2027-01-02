// en-core: the lifecycle, the gate's effects, the ladder (core.hpp; ARCH §5, §6.8, §9), Augur on every step, and the
// first conversation wired in after it (WHY§364).
#include "en/core/core.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <iterator>
#include <new>
#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <variant>

#include "en/augur/audience.hpp"  // tell_alone
#include "en/core/answer_meant.hpp"
#include "en/core/choice.hpp"
#include "en/core/content_parts.hpp"
#include "en/core/facts.hpp"
#include "en/core/goods_asked.hpp"
#include "en/core/here.hpp"
#include "en/core/memory_hygiene.hpp"
#include "en/core/profile.hpp"
#include "en/core/speech_content.hpp"
#include "en/core/speech_lint.hpp"
#include "en/core/speech_pager.hpp"
#include "en/core/speech_sanitizer.hpp"

namespace en::core {

namespace {

constexpr std::array<proto::Group, 3> kStructural = {proto::Group::Session, proto::Group::World, proto::Group::Player};

bool structural_ok(const proto::ReadHealth& h) noexcept {
  for (const proto::Group g : kStructural) {
    if (h.of(g).state != proto::GroupState::Ok) return false;
  }
  return true;
}

bool structural_phase_b(const proto::ReadHealth& h) noexcept {
  for (const proto::Group g : kStructural) {
    if (h.of(g).state != proto::GroupState::Ok || !h.of(g).phase_b) return false;
  }
  return true;
}

// The groups that a conversation needs (its world's caps_conversation).
bool talk_groups_ok(const proto::ReadHealth& h) noexcept {
  for (const proto::Group g : {proto::Group::Flags, proto::Group::Ui, proto::Group::Place, proto::Group::Params}) {
    if (h.of(g).state != proto::GroupState::Ok) return false;
  }
  return structural_ok(h);
}

proto::Capabilities caps_of(const proto::ReadHealth& h) noexcept {
  proto::Capabilities c;
  for (std::size_t i = 0; i < proto::kGroupCount; ++i) {
    const auto g = static_cast<proto::Group>(i);
    if (h.of(g).state == proto::GroupState::Ok) c.groups = c.groups | proto::bit_of(g);
  }
  return c;
}

template <class... F>
struct Overloaded : F... {
  using F::operator()...;
};
template <class... F>
Overloaded(F...) -> Overloaded<F...>;

// A persona as Augur tracks it, when present (its position is its speech's origin); else by its index alone.
augur::ActorRef persona_ref(const augur::Augur& a, std::size_t idx) {
  for (const augur::Tracker& t : a.world().trackers()) {
    if (t.present && t.subject.kind == augur::Subject::Kind::Persona && t.subject.persona.index == idx) {
      return augur::ActorRef::of(t.subject, t.handle);
    }
  }
  return augur::ActorRef{augur::ActorRef::Kind::Persona, {}, static_cast<std::uint32_t>(idx), 0};
}

}  // namespace

const char* to_string(Phase p) noexcept {
  switch (p) {
    case Phase::Gate:
      return "gate";
    case Phase::Banner:
      return "banner";
    case Phase::Ready:
      return "ready";
    case Phase::Title:
      return "title";
    case Phase::Playthrough:
      return "playthrough";
    case Phase::InWorld:
      return "in_world";
    case Phase::Loading:
      return "loading";
  }
  return "unknown";
}

const char* to_string(Level l) noexcept {
  switch (l) {
    case Level::Starting:
      return "starting";
    case Level::L1:
      return "L1";
    case Level::L2:
      return "L2";
    case Level::L3:
      return "L3";
    case Level::L4:
      return "L4";
  }
  return "unknown";
}

const char* to_string(BannerReason r) noexcept {
  switch (r) {
    case BannerReason::UnknownBuild:
      return "unknown_build";
    case BannerReason::AntiCheat:
      return "anticheat";
    case BannerReason::NotStarted:
      return "not_started";
    case BannerReason::DiscoveryFailed:
      return "discovery_failed";
    case BannerReason::RegisterFaulted:
      return "register_faulted";
    case BannerReason::Inert:
      return "inert";
    case BannerReason::SessionFailed:
      return "session_failed";
    case BannerReason::TaskTripped:
      return "task_tripped";
    case BannerReason::SpikeRun:
      return "spike_run";
    case BannerReason::CoreFault:
      return "core_fault";
  }
  return "unknown";
}

const char* to_string(Part p) noexcept {
  switch (p) {
    case Part::Conversation:
      return "conversation";
    case Part::Remarks:
      return "remarks";
    case Part::Memories:
      return "memories";
    case Part::Lines:
      return "lines";
  }
  return "unknown";
}

std::string fault_word() {
  try {
    throw;
  } catch (const nlohmann::json::exception& e) {
    return "json." + std::to_string(e.id);
  } catch (const std::bad_alloc&) {
    return "bad_alloc";
  } catch (const std::out_of_range&) {
    return "out_of_range";
  } catch (const std::invalid_argument&) {
    return "invalid_argument";
  } catch (const std::length_error&) {
    return "length_error";
  } catch (const std::bad_optional_access&) {
    return "bad_optional";
  } catch (const std::bad_variant_access&) {
    return "bad_variant";
  } catch (const std::bad_function_call&) {
    return "bad_function";
  } catch (const std::logic_error&) {
    return "logic_error";
  } catch (const std::runtime_error&) {
    return "runtime_error";
  } catch (const std::exception&) {
    return "exception";
  } catch (...) {
    return "unknown";
  }
}

const char* to_string(Change::What w) noexcept {
  switch (w) {
    case Change::What::Phase:
      return "phase";
    case Change::What::GateOpened:
      return "gate_opened";
    case Change::What::GateClosed:
      return "gate_closed";
    case Change::What::Level:
      return "level";
    case Change::What::Banner:
      return "banner";
    case Change::What::Badge:
      return "badge";
  }
  return "unknown";
}

std::string banner_text(BannerReason r, std::string_view build, std::string_view reason) {
  std::string out;
  // The game's file names no version: no number to say.
  const std::string game = build.empty() || build == "unknown" ? std::string("this game build")
                                                               : "game build " + std::string(build);
  switch (r) {
    case BannerReason::UnknownBuild:
      return "EldenNet inactive: " + game + " not supported yet";
    // A build in EldenNet's table that it cannot read: what failed, in plain words (O114). Its own files for the build
    // missing or damaged, or its reading of the build not complete yet.
    case BannerReason::DiscoveryFailed:
      if (own_files_reason(reason)) {
        return "EldenNet inactive: its files for " + game + " are incomplete. Reinstall EldenNet, or look for an update.";
      }
      [[fallthrough]];
    case BannerReason::RegisterFaulted:
    case BannerReason::Inert:
      return "EldenNet inactive: it cannot read " + game + " yet. Look for an update of EldenNet.";
    case BannerReason::NotStarted:
      return "EldenNet inactive: the game did not finish starting";
    case BannerReason::AntiCheat:
      return "EldenNet inactive: Easy Anti-Cheat is running. EldenNet only runs offline; start the game with the "
             "EldenNet launcher.";
    case BannerReason::SessionFailed:
      out = "EldenNet inactive: it could not confirm this is an offline solo session (game build ";
      out += build;
      out += ").";
      return out;
    case BannerReason::TaskTripped:
      return "EldenNet stopped reading the game after an error. Your game is not affected.";
    case BannerReason::SpikeRun:
      return "EldenNet test run: it makes no call into the game";
    case BannerReason::CoreFault:
      return "EldenNet stopped after an internal error. Your game is not affected.";
  }
  return out;
}

// ---- Augur's side (ARCH §8; part 11) ----

augur::Subject AugurView::classify(const proto::Chr& chr) const {
  // The Tarnished; then who.hpp's resolution: a persona by its binding (NpcParam row, then entity id), at its active
  // stage; a card with its variant; every other character Mute. Before a load (no identity) personas alone resolve.
  augur::Subject s;
  if (player && chr.handle == *player) {
    s.kind = augur::Subject::Kind::Player;
    return s;
  }
  if (directory == nullptr) return s;
  std::optional<std::size_t> persona;
  bool may_speak = true;
  bool called = false;
  if (identity != nullptr && identity->loaded() && cache != nullptr) {
    Sighting seen;
    for (const proto::BossBar& b : boss.bars) {
      if (b.handle == chr.handle) {
        seen.bar_holder = true;
        seen.bar_name_id = b.name_id;
      }
    }
    const Resolved r = identity->resolve(chr, seen, build, *cache);
    if (const auto* c = std::get_if<Target::Card>(&r.target.v)) {
      s.kind = augur::Subject::Kind::Card;
      s.card.index = static_cast<std::uint32_t>(c->index);
      s.variant = c->variant;
      return s;
    }
    if (const auto* p = std::get_if<Target::Persona>(&r.target.v)) persona = p->index;
    may_speak = r.may_speak && !r.combat_only;
    called = r.rule == Rule::Summon && !identity->hostile(chr.team);
  } else if (const auto bound = directory->index().resolve(chr)) {
    persona = bound->persona;
  }
  if (!persona || *persona >= directory->size()) return s;
  const Persona& p = directory->persona(*persona);
  const std::size_t stage = active_stage(*persona);
  s.kind = augur::Subject::Kind::Persona;
  s.persona.index = static_cast<std::uint32_t>(*persona);
  if (companion_of(chr.handle) && p.presence) {
    s.body = p.presence->by == Presence::By::Grace ? augur::Subject::Body::AtGrace : augur::Subject::Body::WithTarnished;
    s.shut_in = p.shut_in(stage);
  }
  s.stage_muted = p.chat_at(stage) == ChatMode::Mute;
  s.chat = p.chat_at(stage) == ChatMode::Allowed && may_speak;
  s.called = called;
  return s;
}

bool AugurView::eval(augur::PredicateId pred, const augur::EvalScope&) const { return predicates_.eval(pred, facts); }

// MEM §1.2's candidates, but alive (Augur reads the dead bit): a persona of the loaded content, conscious at its active
// stage (asleep or senseless leave audiences; unknown holds back only own-initiative lines) and not at a mute stage,
// that speech.toml lets be perceived and remember (its `persona` entry, if it has one; NPC §1.3). A card is never a
// PersonaId, so never an audience's.
bool AugurView::persona_may_perceive(augur::PersonaId id) const {
  if (directory == nullptr || id.index >= directory->size()) return false;
  const Persona& p = directory->persona(id.index);
  const std::size_t stage = active_stage(id.index);
  const Conscious c = p.state_at(stage);
  if (c == Conscious::Asleep || c == Conscious::Senseless || p.chat_at(stage) == ChatMode::Mute) return false;
  if (identity != nullptr && identity->loaded()) {
    if (const SpeechEntry* e = identity->speech().find(SpeechKey{p.id, {}, 0, 0}); e != nullptr) {
      return e->perceivable && e->may_remember;
    }
  }
  return true;
}

std::size_t AugurView::active_stage(std::size_t persona) const noexcept {
  return known != nullptr && persona < known->personas.size() ? known->personas[persona].stage : 0;
}

std::uint64_t AugurView::rng(augur::EventId ev, std::uint32_t salt) const {
  std::uint64_t z = seed_root ^ (ev.step * 0x9E3779B97F4A7C15ull) ^ (std::uint64_t{ev.index} << 32) ^ salt;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

augur::WorldFacts world_facts() {
  augur::WorldFacts f;
  // teams.toml's hostile set (DESIGN §5.3). 6 and 7 the game's own foes, 27 and 29 to verify (S7); 48 the soldiers at
  // the camps and on the roads, who struck the Tarnished from it in play (the forty-eighth and forty-ninth rounds).
  f.hostile_teams = {6, 7, 27, 29, 48};
  f.victory_banners = {1, 2, 3, 4, 22};   // a boss fight's Victory (DESIGN §6.5; to verify, S2 and S7)
  f.crit_player_throw = 3;                // CritLanded: the Tarnished's throw 3 while the victim's is 4 (§6.5)
  f.crit_victim_throw = 4;
  f.open_world_areas = {60, 61};          // the open world (ARCH §8.8)
  return f;
}

// The built-in speech parts (WHY§364): part A's sanitizer and pager, and its lint and prompt over the loaded content's
// lexicon and templates (speech_content.hpp). The conversation holds the parts by reference for the core's life, so the
// lint and the prompt stand for whichever content is loaded now: a load swaps what they forward to (a reply's lint
// keeps the lexicon it opened with). Before any load no persona exists, so neither is reached; if one were, it fails
// closed: every render refuses and every sentence stops.
struct BuiltinSpeech {
  class LoadedLint final : public Lint {
   public:
    [[nodiscard]] std::unique_ptr<ReplyLint> open(const LintContext& context) const override {
      if (current) return current->open(context);
      return std::make_unique<Closed>();
    }
    std::shared_ptr<const SpeechLint> current;

   private:
    class Closed final : public ReplyLint {
     public:
      LintVerdict check(Sentence&) override { return LintVerdict{LintAction::Stop, HardList::Banned, {}}; }
      [[nodiscard]] LintTally tally() const override { return {}; }
    };
  };
  class LoadedPrompt final : public PromptRenderer {
   public:
    [[nodiscard]] proto::Expected<RenderedPrompt, PromptError> render(const DialogueContext& context) const override {
      if (current) return current->render(context);
      return proto::Unexpected{PromptError{PromptRefusal::Template, "no content is loaded"}};
    }
    std::shared_ptr<const DialoguePrompt> current;
  };

  SpeechSanitizer sanitizer;
  LoadedLint lint;
  SpeechPager pager;
  LoadedPrompt prompt;

  [[nodiscard]] SpeechParts parts() const { return SpeechParts{sanitizer, lint, pager, prompt}; }
};

Core::Core() : augur_(world_facts()), builtin_(std::make_unique<BuiltinSpeech>()), conversation_(builtin_->parts()) {
  init();
}

Core::Core(SpeechParts speech) : augur_(world_facts()), conversation_(speech) { init(); }

void Core::init() {
  std::vector<augur::RuleFile> files;
  for (const BuiltinFile& f : builtin_rule_files()) files.push_back(augur::RuleFile{std::string(f.name), std::string(f.text)});
  rule_errors_ = load_rules(files);
  view_.directory = &directory_;  // empty until a load: every character is Mute until then
  view_.known = &known_;
  view_.identity = &identity_;
  view_.cache = &id_cache_;
  barks_.set_content(&triggers_, &directory_);
  barks_.set_pools(&pools_.cache());
  // O17: a line kept from a batch made at `faithful` is no line of `gentle`'s, so each is asked as it is about to show.
  barks_.set_refused([this](std::string_view line) {
    return behaviour_.safety == Safety::Gentle && pool_lint_ &&
           hard_hit(pool_lint_->lexicon(), line, Safety::Gentle) == HardList::Safety;
  });
}

void Core::set_game_build(std::string key) {
  if (key == view_.build) return;
  view_.build = std::move(key);
  id_cache_.clear();  // the checks record may say otherwise now
}

Core::~Core() = default;

std::vector<ContentFile> builtin_content() {
  std::vector<ContentFile> files;
  for (const BuiltinFile& f : builtin_content_files()) {
    files.push_back(ContentFile{std::string(f.name), std::string(f.text), ContentOrigin::Shipped});
  }
  return files;
}

proto::Expected<ContentParts, std::vector<ContentError>> make_content(std::span<const ContentFile> files, Realm realm) {
  ContentParts parts;
  parts.realm = realm;
  auto pack = load_content(files);
  if (!pack) return proto::Unexpected{std::move(pack.error())};
  // Every check past the pack's own runs whatever the ones before it found, so that one load names every error: a
  // person who mends a pack by its list is not shown a second list behind the first.
  std::vector<ContentError> errors;
  const auto also = [&errors](std::vector<ContentError>& more) {
    errors.insert(errors.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
  };
  // The pack's prompts and lexicon, and block 2's content lint: any error refuses the pack (WHY§388). The pack is
  // checked whole whichever speech parts the core was given.
  SpeechContent speech = load_speech(*pack, errors);
  // The player's layers (profile.hpp): their wording and block 4 checked with the pack's speech parts, then each that
  // holds no error merged into its persona. A layer's errors refuse that layer alone.
  parts.layer_findings = pack->layer_findings;
  if (speech.prompt && speech.lint) {
    apply_layers(*pack, *speech.prompt, speech.lint->lexicon(), parts.layer_findings);
  }
  // Quest and world awareness: the world files and every predicate compiled (knowledge.hpp); errors refuse the pack.
  auto knowledge = Knowledge::build(*pack);
  if (!knowledge) also(knowledge.error());
  // Who may speak (who.hpp): the speech table, the cards and their seed lints, the types and the checks records; errors
  // refuse the pack.
  std::vector<ContentError> identity_warnings;
  if (speech.lint) {  // with no lexicon there is nothing to hold a seed to, and its own error is in the list
    auto identity =
        Identity::build(*pack, speech.lint->lexicon(), realm, world_facts().hostile_teams, 0, identity_warnings);
    if (identity) {
      parts.identity = std::move(*identity);
      parts.identity.layer_cards(pack->layers, speech.lint->lexicon(), parts.layer_findings);
    } else {
      also(identity.error());
    }
  }
  // The own-initiative triggers (triggers.hpp), checked against Augur's registry; errors refuse the pack.
  auto triggers = Triggers::from(pack->others);
  if (!triggers) also(triggers.error());
  if (!errors.empty()) return proto::Unexpected{std::move(errors)};
  parts.warnings = pack->warnings;
  parts.warnings.insert(parts.warnings.end(), speech.warnings.begin(), speech.warnings.end());
  parts.warnings.insert(parts.warnings.end(), identity_warnings.begin(), identity_warnings.end());
  for (const LayerFinding& f : parts.layer_findings) parts.warnings.push_back(to_content_error(f));
  // Knowledge's notes: ties left inert by a persona the player turned off.
  for (const Knowledge::Note& n : knowledge->notes()) {
    if (!n.unheld) parts.warnings.push_back(n.at);
  }
  parts.pack = std::move(*pack);
  parts.speech = std::move(speech);
  parts.knowledge = std::move(*knowledge);
  parts.triggers = std::move(*triggers);
  return parts;
}

std::vector<ContentError> Core::load_content(std::span<const ContentFile> files, Realm realm) {
  auto parts = make_content(files, realm);
  if (!parts) return std::move(parts.error());  // the old content stays
  take_content(std::move(*parts));
  return {};
}

void Core::take_content(ContentParts parts) {
  content_warnings_ = std::move(parts.warnings);
  layer_findings_ = std::move(parts.layer_findings);
  pool_lint_ = parts.speech.lint;
  light_ = parts.speech.light;
  if (builtin_) {
    builtin_->lint.current = std::move(parts.speech.lint);
    builtin_->prompt.current = std::move(parts.speech.prompt);
  }
  memory_prompts_.clear();
  decision_prompts_.clear();
  pool_prompts_.clear();
  for (const ContentFile& f : parts.pack.others) {
    if (f.path.rfind("prompts/memory/", 0) == 0 || f.path.rfind("prompts/lived/", 0) == 0) {
      memory_prompts_.push_back(f);
    }
    if (f.path.rfind("prompts/decisions/", 0) == 0) decision_prompts_.push_back(f);
    if (f.path.rfind("prompts/pool/", 0) == 0 || f.path.rfind("prompts/live/", 0) == 0 ||
        f.path.rfind("prompts/callout/", 0) == 0 ||
        f.path.rfind("prompts/registers/", 0) == 0) {
      pool_prompts_.push_back(f);
    }
  }
  directory_ = Directory::build(std::move(parts.pack), parts.realm, predicates_);
  identity_ = std::move(parts.identity);
  identity_.set_gen(++content_gen_);
  shown_by_.assign(directory_.size(), ShownBy{});
  turned_.assign(directory_.size(), false);
  pack_ = PackCheck{};
  pack_done_ = false;
  id_cache_.clear();
  triggers_ = std::move(parts.triggers);
  // The pools' cards: the content load's, then its personas' who fight (part e). The cache empties, and each card's
  // lines of an older hash retire (a persona's when it or the player's layer changed).
  pool_cards_.assign(identity_.cards().cards.begin(), identity_.cards().cards.end());
  pool_cards_.insert(pool_cards_.end(), identity_.persona_cards().begin(), identity_.persona_cards().end());
  pools_.set_cards(pool_cards_);
  barks_.clear();
  barks_.forget_openings();
  taken_.clear();  // it holds the old load's personas
  question_.clear();
  way_.clear();
  purchase_.lose_way();
  sale_.lose_way();
  turning_ = {};
  told_us_.reset();
  callout_.clear();
  heard_.clear();
  deeds_.clear();
  kept_.clear();
  visits_.clear();
  world_was_.clear();
  knowledge_ = std::move(parts.knowledge);
  realm_ = parts.realm;
  watch_ = knowledge_.watch(realm_, ++watch_version_);
  watch_pending_ = !watch_.ids.empty();
  forget_flags();
  content_loaded_ = true;
}

std::optional<std::string> Core::set_behaviour(const Behaviour& b) {
  if (auto bad = check_behaviour(b)) return bad;
  behaviour_ = b;
  return std::nullopt;
}

void Core::forget_flags() {
  flags_ = knowledge_.unread();
  known_ = knowledge_.view(flags_);
  ++world_rev_;
  flags_read_ = false;
  stage_moves_.clear();
  journey_frame_.reset();  // the next first frame says where the journey stood (speak.hpp)
}

// The region the Tarnished stands in, from the map they are on (regions.toml's `maps`), else from the area's number at
// the nearest site of grace (its `areas`), where the snapshot names none (a scenario may). Where neither tells, the
// place is left without one, so that the last region doesn't stay on: unknown refuses nobody (O219), a wrong one would.
// With no map read, as in a load, nothing is noted.
namespace {

// Whether the Tarnished stands on a map: nothing in a load, whatever else the snapshot then says of the place.
bool on_a_map(const proto::WorldSnapshot& s) {
  return s.player && s.player->block.packed != 0 && s.player->block.packed != 0xFFFFFFFF;
}

}  // namespace

// A filmed scene of the game's hides the HUD for everything the core does, whatever the game says of it (scene.hpp).
void Core::scene_in(proto::WorldSnapshot& s, Outputs& out) {
  const bool was = scene_.on();
  if (!s.life.main_player || state_.phase != Phase::InWorld) {
    scene_.clear();
  } else if (scene_.look(s) && s.ui.hud == proto::HudState::Default) {
    s.ui.hud = proto::HudState::HideAll;
  }
  if (scene_.on() != was) out.filmed = scene_.on();
}

// A record that says "no line of the game's own" (`scripted = "none"`) is held against the game's own talk record: a
// body it names is held from then on, for as long as the game runs, and the log says so once.
void Core::silence_in(const proto::WorldSnapshot& s, Outputs& out) {
  if (!s.ui.talk_speaker || !identity_.loaded()) return;
  const auto by = std::ranges::find(s.chars, *s.ui.talk_speaker, &proto::Chr::handle);
  if (by == s.chars.end() || spoke_.contains(by->param)) return;
  const TypeTable& types = identity_.types();
  bool silent = types.boss_scripted(by->param) == Scripted::None || types.named_scripted(by->param) == Scripted::None;
  if (!silent) {
    const Resolved r = identity_.resolve_now(*by, {}, view_.build);
    const auto* c = std::get_if<Target::Card>(&r.target.v);
    silent = c != nullptr && c->index < identity_.cards().cards.size() &&
             types.card_scripted(by->param, identity_.cards().cards[c->index].scripted) == Scripted::None;
  }
  if (!silent) return;
  spoke_.insert(by->param);
  out.spoke = by->param;
}

// Those called to a fight come and go: told once each, with their rows and the ids of ours.
void Core::called_in(const proto::WorldSnapshot& s, Outputs& out) {
  if (!s.life.main_player || state_.phase != Phase::InWorld) {
    called_.clear();
    return;
  }
  const Mono now = s.mono_ms;
  for (const proto::Chr& c : s.chars) {
    if (!proto::is_called(c)) continue;
    const auto it = std::ranges::find(called_, c.handle.raw, [](const auto& k) { return k.first.handle; });
    if (it != called_.end()) {
      it->second = now;
      continue;
    }
    CalledNote n{true, {}, c.param, c.kind, c.followed, c.handle.raw};
    if (const auto bound = content_loaded_ ? directory_.index().resolve(c) : std::nullopt;
        bound && bound->persona < directory_.size()) {
      const Persona& p = directory_.persona(bound->persona);
      n.who = p.character && p.character->own ? std::string("own") : p.id;
    }
    out.called.push_back(n);
    called_.emplace_back(std::move(n), now);
  }
  std::erase_if(called_, [&](auto& k) {
    if (now - k.second < kCalledGoneMs) return false;
    k.first.here = false;
    out.called.push_back(std::move(k.first));
    return true;
  });
}

void Core::place_in(proto::WorldSnapshot& s) const {
  if (!on_a_map(s)) return;
  if (!s.place) s.place.emplace();
  const std::uint8_t area = s.player->block.area();
  s.place->legacy = area < 30;
  s.place->overworld = area == 60 || area == 61;
  if (!s.place->region.empty()) return;
  std::string_view region = knowledge_.region_at(s.player->block);
  if (region.empty() && s.place->area_id) region = knowledge_.region_of_area(*s.place->area_id);
  (void)s.place->region.try_assign(region);
}

// MEM §6.6: the flag state from the newest processed frame of the current watch list; the view only when it changes.
void Core::on_flags(const proto::WorldSnapshot& s) {
  // O207's latch, whether or not flags are read yet: in the world, the region of regions.toml the Tarnished stands in
  // is noted with the playthrough, once per journey.
  if (state_.phase == Phase::InWorld && s.place && s.player) {
    const std::string_view here = s.place->region.view();
    const auto regions = knowledge_.regions();
    if (std::any_of(regions.begin(), regions.end(), [&](const Region& r) { return !here.empty() && r.key == here; })) {
      // A land new to this journey (`new_land`; O242), but for the first one read in it, where the Tarnished may have
      // stood long before EldenNet did.
      const auto known = [&](std::string_view key) {
        return std::any_of(regions.begin(), regions.end(), [&](const Region& r) { return r.key == key; });
      };
      const std::vector<std::string>& before = store_.reached();
      const bool same = store_.reached_journey() == static_cast<std::uint16_t>(s.player->ng_lvl + 1);
      if (same && !std::binary_search(before.begin(), before.end(), here) &&
          std::any_of(before.begin(), before.end(), known)) {
        new_land_ = std::string(here);
      }
      store_.note_reached(static_cast<std::uint16_t>(s.player->ng_lvl + 1), here,
                          static_cast<proto::Pt>(s.player->play_time_ms));
    }
  }
  if (!s.flags || watch_.ids.empty() || s.flags->watch_version != watch_.version) return;
  const std::uint8_t journey = s.player ? static_cast<std::uint8_t>(s.player->ng_lvl + 1) : flags_.journey;
  // Where the Tarnished stands (O198): the snapshot's region key; the last one stays while a snapshot has no place, or
  // one that no map and no region goes with, as in a load.
  const bool told = s.place && (on_a_map(s) || !s.place->region.empty());
  std::string_view region = told ? s.place->region.view() : std::string_view();
  if (!told && flags_.region) region = *flags_.region;
  // Told by the nearest site of grace alone, a neighbour's ground may be meant.
  const bool near_grace =
      told && s.player ? !region.empty() && s.place->area_id && knowledge_.region_at(s.player->block).empty() &&
                             knowledge_.region_of_area(*s.place->area_id) == region
                       : !flags_.beside.empty();
  FlagState next = knowledge_.from_frame(watch_, *s.flags, realm_, journey, region, store_.reached(), near_grace);
  note_moves(s, next);
  // The steps of the characters' roads, kept as the regions are: the game takes each back at the next (passed()).
  if (state_.phase == Phase::InWorld && s.player) {
    for (const std::string& step : knowledge_.steps_set(next)) {
      store_.note_reached(static_cast<std::uint16_t>(s.player->ng_lvl + 1), step,
                          static_cast<proto::Pt>(s.player->play_time_ms));
    }
  }
  if (next == flags_) return;
  flags_ = std::move(next);
  KnowledgeView view = knowledge_.view(flags_);
  // The knowledge subscriber (MEM §1.1): a persona whose active stage moved in play gives a StageChanged. The first
  // frame of a playthrough only says where things stand.
  if (flags_read_) {
    for (std::size_t i = 0; i < view.personas.size() && i < known_.personas.size(); ++i) {
      if (view.personas[i].stage != known_.personas[i].stage) {
        stage_moves_.push_back({static_cast<std::uint32_t>(i), static_cast<std::uint32_t>(known_.personas[i].stage),
                                static_cast<std::uint32_t>(view.personas[i].stage)});
      }
    }
  }
  // The journey's first flag frame (speak.hpp): at its start when under 60 s of play (or the NG+ transition, which
  // speak_record notes), so the base stage's record covers every talk since.
  if (!flags_read_ && !journey_frame_ && s.player) {
    const auto pt = static_cast<proto::Pt>(s.player->play_time_ms);
    journey_frame_ = JourneyFrame{pt, pt < kJourneyStartMs};
    store_.note_first_frame(journey, proto::FirstFrame{pt, pt < kJourneyStartMs}, false);  // the file's own stands
  }
  flags_read_ = true;
  known_ = std::move(view);
  ++world_rev_;
  // What the journey has opened of the encyclopedia (O234), kept with it.
  if (state_.phase == Phase::InWorld && s.player && flags_.have_frame) {
    store_.note_book(journey, knowledge_.book_open(flags_, known_.world), static_cast<proto::Pt>(s.player->play_time_ms));
  }
}

std::vector<augur::RuleError> Core::load_rules(std::span<const augur::RuleFile> files) {
  auto loaded = augur::RuleSet::load(files, predicates_);
  if (!loaded) return loaded.error();  // the old set stays (ARCH §8.5)
  augur_.set_rules(*loaded);
  return {};
}

void Core::run_augur(const proto::WorldSnapshot* s, const proto::Lifecycle* l, Mono now, Outputs& out) {
  // The Lifecycle source's facts: what the slice changed on this step, and the read groups that tripped (from C2's
  // message or a snapshot's health; once per group for the session).
  std::vector<augur::LifeFact> facts;
  const auto trip = [&](proto::Group g) {
    const auto bit = static_cast<std::uint16_t>(1u << static_cast<unsigned>(g));
    if ((groups_tripped_ & bit) != 0) return;
    groups_tripped_ = static_cast<std::uint16_t>(groups_tripped_ | bit);
    facts.push_back(augur::LifeFact{augur::FactKind::GroupTripped, static_cast<std::uint8_t>(g), {}});
  };
  if (l != nullptr) {
    if (const auto* t = std::get_if<proto::Lifecycle::GroupTripped>(&l->payload)) trip(t->group);
  }
  if (s != nullptr) {
    for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
      if (s->health.groups[g].state == proto::GroupState::Tripped) trip(static_cast<proto::Group>(g));
    }
  }
  for (const Change& c : out.changes) {
    switch (c.what) {
      case Change::What::Phase: {
        const auto from = static_cast<Phase>(c.from);
        const auto to = static_cast<Phase>(c.to);
        if (from == Phase::Loading && (to == Phase::InWorld || to == Phase::Playthrough)) {
          facts.push_back(augur::LifeFact{augur::FactKind::LoadingEnded, 0, {}});
        }
        if (to == Phase::Ready) facts.push_back(augur::LifeFact{augur::FactKind::DataReady, 0, {}});
        if (to == Phase::Playthrough) {
          const std::uint8_t slot = current_ ? current_->slot : 0;
          facts.push_back(augur::LifeFact{augur::FactKind::PlaythroughReady, 0, {slot, state_.playthroughs}});
        }
        if (to == Phase::Loading) facts.push_back(augur::LifeFact{augur::FactKind::LoadingStarted, 0, {}});
        if (to == Phase::Title) facts.push_back(augur::LifeFact{augur::FactKind::TitleReached, 0, {}});
        if (to == Phase::Loading || to == Phase::Title) {
          id_cache_.clear();  // handles are not kept across (NPC §2.3)
          barks_.clear();     // nor lines, rings, keys and squads (NPC §9.5)
          if (to == Phase::Title) barks_.forget_openings();
          taken_.clear();     // nor a talk of the game's
          question_.clear();
          way_.clear();
          purchase_.clear();
          sale_.clear();
          turning_ = {};
          told_us_.reset();
          rows_watch_.clear();
          game_talk_with_ = {};
          callout_.clear();
          heard_.clear();     // nor what was heard
          deeds_.clear();     // or seen
          visits_.leave();    // and one who visited is gone
          if (to == Phase::Title) kept_.clear();  // what waits for the next grace outlives a load alone
        }
        break;
      }
      case Change::What::GateOpened:
        facts.push_back(augur::LifeFact{augur::FactKind::GateChanged, 1, {}});
        break;
      case Change::What::GateClosed:
        facts.push_back(augur::LifeFact{augur::FactKind::GateChanged, 0, {}});
        break;
      case Change::What::Level:
        facts.push_back(augur::LifeFact{augur::FactKind::LadderChanged, c.to, {}});  // Starting, L1, L2: the same order
        break;
      case Change::What::Banner:
      case Change::What::Badge:
        break;
    }
  }
  if (s != nullptr) {
    if (s->player) {
      view_.player = s->player->handle;
      view_.facts.runes_held = s->player->runes_held;
      view_.facts.journey = s->player->ng_lvl;
    } else {
      view_.player.reset();
    }
    view_.boss = s->boss;
  }
  augur::EventBatch batch;
  augur_.set_tuning(augur::Tuning{behaviour_.range.talk_m, behaviour_.autonomy.period_s, behaviour_.range.hear_m});
  refresh_away();
  augur_.step(augur::AugurInput{s, facts}, now, view_, batch);
  for (const auto& [persona, from, to] : stage_moves_) {
    augur::Event ev;
    ev.id = augur_.next_id();
    ev.kind = augur::StageChanged{augur::PersonaId{persona}, static_cast<augur::StageId>(from),
                                  static_cast<augur::StageId>(to)};
    ev.event_class = augur::Class::P;
    ev.t_mono_ms = now;
    if (last_ && last_->player) {
      ev.t_play_ms = last_->player->play_time_ms;
      ev.journey = last_->player->ng_lvl;
    } else if (s != nullptr && s->player) {
      ev.t_play_ms = s->player->play_time_ms;
      ev.journey = s->player->ng_lvl;
    }
    ev.source = augur::SourceId::Subscriber;
    ev.subject = augur::ActorRef{augur::ActorRef::Kind::Persona, {}, persona, 0};
    ev.radius = augur::Radius::Subject;
    augur_.resolve_audience(ev, view_);
    batch.push_back(std::move(ev));
  }
  stage_moves_.clear();
  const std::size_t from = out.events.size();
  bus_.run(std::move(batch), now, augur_, view_, out.events);
  // What each persona perceived lately (proposal 0010 §2.2 point 4), from this step's events; nothing outlives a world.
  if (content_loaded_) {
    for (std::size_t i = from; i < out.events.size(); ++i) {
      recent_.note(out.events[i], directory_);
      seen_log_.note(out.events[i], directory_, identity_.cards().cards);
    }
  }
  if (state_.phase != Phase::InWorld && state_.phase != Phase::Loading) {
    recent_.clear();
    seen_log_.clear();
    fates_.clear();
  }
}

// The whole of a step off game: nothing of the schedule, the conversation, the barks, the memory job or the pools runs.
void Core::step_off_game(CoreInput& input, Mono now, Outputs& out) {
  if (auto* r = std::get_if<proto::DbResult>(&input.payload)) {
    (void)store_.on_result(*r);  // its notices are the game's toasts; the pages say how the file stands
  } else if (const auto* a = std::get_if<CoreInput::Account>(&input.payload)) {
    store_.attach(a->steamid64, a->why);
    no_account_ = a->steamid64 == 0;
  } else if (const auto* b = std::get_if<CoreInput::Browse>(&input.payload)) {
    store_.browse(b->slot, b->fp8, now);
  } else if (const auto* h = std::get_if<proto::NetHealth>(&input.payload)) {
    net_ = *h;
  } else if (const auto* p = std::get_if<CoreInput::Pause>(&input.payload)) {
    state_.ai_paused = p->on;
  }
  store_.tick(now);
  store_.pump(now, out.db);
  out.state = state_;
}

// ---- An exception stays in its part (ARCH R8) ----

template <class F>
bool Core::contain(Part p, Mono at, Outputs& out, F&& f) {
  const auto i = static_cast<std::size_t>(p);
  // Off: not run again. The conversation runs once more with chat off, for its toasts, hints and what is around.
  if (faults_[i] >= (p == Part::Conversation ? 3 : 2)) return false;
  try {
    if (std::exchange(breaks_[i], false)) throw std::logic_error("asked for by a test");
    std::forward<F>(f)();
    return true;
  } catch (...) {
    note_fault(p, at, out);
  }
  return false;
}

// Inside the handler. The player hears of the first only where something of theirs ended, and of the second always, but
// for the pools', which nobody sees: the seed lines serve.
void Core::note_fault(Part p, Mono at, Outputs& out) {
  const auto i = static_cast<std::size_t>(p);
  ++faults_[i];
  out.faults.push_back(Outputs::Fault{p, off(p), fault_word()});
  std::string_view words;
  const bool shown = conversation_.partner() || conversation_.box_open();
  if (faults_[i] == 1 && p == Part::Conversation && shown) words = kBoxFault;
  if (faults_[i] == 2 && p == Part::Conversation) words = kTalkOff;
  if (faults_[i] == 2 && p == Part::Remarks) words = kRemarksOff;
  if (faults_[i] == 2 && p == Part::Memories) words = kMemoriesOff;
  const ToastClass cls = off(p) ? ToastClass::Off : ToastClass::Fault;
  if (!words.empty()) conversation_.notice(cls, proto::ToastLevel::Error, std::string(words), at);
}

std::vector<MemoryTrouble> Core::part_troubles() const {
  constexpr std::string_view kAgain =
      "Restart the game to try again. If it happens again, keep the log for a bug report.";
  std::vector<MemoryTrouble> out;
  if (off(Part::Conversation)) out.push_back(MemoryTrouble{std::string(kTalkOff), std::string(kAgain), true});
  if (off(Part::Remarks)) out.push_back(MemoryTrouble{std::string(kRemarksOff), std::string(kAgain), true});
  if (off(Part::Memories)) out.push_back(MemoryTrouble{std::string(kMemoriesOff), std::string(kAgain), true});
  return out;
}

// The play time now; while a loading screen hides the player, as it stood when they were last there. A record dated 0
// would read as one from the journey's first moment.
static proto::Pt play_at(const proto::WorldSnapshot* s, const augur::PlayerTrack& seen) {
  if (s != nullptr && s->player) return static_cast<proto::Pt>(s->player->play_time_ms);
  return seen.ever ? static_cast<proto::Pt>(seen.p.play_time_ms) : 0;
}

Outputs Core::step(CoreInput input, Mono now) {
  Outputs out;
  if (std::holds_alternative<CoreInput::OffGame>(input.payload) && state_.phase == Phase::Gate &&
      state_.snapshots == 0) {
    state_.off_game = true;
  }
  if (state_.off_game) {
    step_off_game(input, now, out);
    return out;
  }
  tracked_none_sent_ = false;
  const Phase was = state_.phase;
  Mono at = now;
  const proto::WorldSnapshot* snapshot = nullptr;
  const proto::Lifecycle* lifecycle = nullptr;
  const proto::UiEvent* ui = nullptr;
  const proto::UiEvent* bark_ui = nullptr;  // the bark scheduler's own: BarkShown and BarkDropped
  const proto::UiEvent* own_ui = nullptr;   // an own line's page shown (no conversation)
  const proto::UiEvent* callout_ui = nullptr;  // the call-out's box's (callout.hpp)
  const proto::UiEvent* question_ui = nullptr;  // the box's over the game's own question (game_question.hpp)
  const proto::LlmEvent* llm = nullptr;
  const proto::LlmEvent* own_llm = nullptr;  // an own line's call
  std::visit(Overloaded{
                 [&](std::unique_ptr<proto::WorldSnapshot>& s) {
                   if (s) {
                     at = s->mono_ms;
                     snapshot = s.get();
                     place_in(*s);
                     scene_in(*s, out);
                     silence_in(*s, out);
                     called_in(*s, out);
                     // P6 of proposal 0018: with its lines hidden, the game shows no subtitle for a talk of its own.
                     if (taken_.covers()) s->ui.subtitle = true;
                     if (!s->life.main_player || state_.phase == Phase::Loading) there_.clear();
                     there_.mark(*s);
                     on_snapshot(*s, out);
                     if (state_.phase == Phase::InWorld || state_.phase == Phase::Loading) on_flags(*s);
                     follow_companions(*s);
                   }
                 },
                 [&](proto::Lifecycle& l) {
                   lifecycle = &l;
                   on_lifecycle(l, now, out);
                 },
                 [&](BootBanner& b) { on_banner(b, now, out); },
                 [&](CoreInput::Tick&) { on_silence(now, out); },
                 [&](proto::UiEvent& e) {
                   // The rollback choice's panel (MEM §9.1, O144): its answer and its close are the core's alone.
                   if (const auto* c = std::get_if<proto::UiEvent::Choose>(&e.event)) {
                     if (choice_up_ && c->panel == choice_id_ && store_.mode() == StorePath::Mode::Choice) {
                       choice_up_ = false;
                       store_.resolve(static_cast<proto::db::Choice>(c->answer));
                     }
                   } else if (const auto* x = std::get_if<proto::UiEvent::ChoiceClosed>(&e.event)) {
                     if (choice_up_ && x->panel == choice_id_) {
                       choice_up_ = false;
                       choice_closed_at_ = now;  // asked again at the next safe moment
                     }
                   } else if (std::holds_alternative<proto::UiEvent::PutAway>(e.event)) {
                     goods_.reset();
                     goods_after_.reset();
                   } else if (way_asked(e, std::max(now, clock_))) {
                     // The game's own page of it opens: nobody answers, and nothing is put in anybody's record.
                   } else if (std::holds_alternative<proto::UiEvent::BarkShown>(e.event) ||
                              std::holds_alternative<proto::UiEvent::BarkDropped>(e.event)) {
                     bark_ui = &e;
                   } else if (const auto* p = std::get_if<proto::UiEvent::PageShown>(&e.event);
                              p != nullptr && p->page.conv == 0) {
                     own_ui = &e;  // an own line's page: no conversation's
                   } else if (question_.takes(e, std::max(now, clock_))) {
                     question_ui = &e;
                   } else if (callout_.takes(e, std::max(now, clock_))) {
                     callout_ui = &e;
                   } else {
                     if (std::holds_alternative<proto::UiEvent::OpenChat>(e.event) &&
                         store_.mode() == StorePath::Mode::Choice) {
                       choice_wanted_ = true;  // the talk key while it waits: the panel again, once it is safe
                     }
                     ui = &e;
                   }
                 },
                 [&](proto::LlmEvent& e) {
                   if (e.id >= kPoolRequests) {
                     // The bark pools' job (pool_path.hpp).
                     if (!contain(Part::Lines, now, out, [&] { pools_.on_llm(e, now, pool_input(false)); })) {
                       pools_.yield(out.cancels);
                     }
                   } else if (e.id >= kMemoryRequests) {
                     // The memory job's: never the conversation's.
                     if (!contain(Part::Memories, now, out, [&] { on_memory_event(e, now, out); })) {
                       let_go_memories(now, out);
                     }
                   } else if (e.id >= kOwnLineRequests) {
                     own_llm = &e;  // an own line's (own_lines.hpp)
                   } else {
                     llm = &e;
                   }
                 },
                 [&](proto::NetHealth& h) { net_ = h; },
                 [&](CoreInput::Pause& p) { state_.ai_paused = p.on; },
                 [&](proto::DbResult& r) { on_store(r, now, out); },
                 [&](CoreInput::Account& a) {
                   store_.attach(a.steamid64, a.why);
                   pools_.attach(a.pools);
                   no_account_ = a.steamid64 == 0;
                 },
                 [&](CoreInput::MemoryChoice& c) { store_.resolve(c.choice); },
                 [&](CoreInput::Forget& f) {
                   if (!can_forget(f.journey)) {
                     out.forgot.push_back(Outputs::Forgot{f.ask, f.journey, f.persona, Outputs::Forgot::End::Refused});
                   } else if (rests_on(f.persona)) {
                     after_talk_.emplace_back(std::move(f));
                   } else {
                     forget_now(f, out);
                   }
                 },
                 [&](CoreInput::ChangeMemory& c) {
                   if (c.text) c.text = memory_words(*c.text);
                   if (!can_forget(c.journey) || c.persona.empty() || !proto::db::is_item(c.item) ||
                       (c.weight && c.text) ||
                       (c.text && (c.text->empty() || c.text->size() > proto::db::item_words_max(c.item)))) {
                     out.forgot.push_back(
                         Outputs::Forgot{c.ask, c.journey, c.persona, Outputs::Forgot::End::Refused, c.item});
                   } else if (!c.weight && rests_on(c.persona)) {
                     after_talk_.emplace_back(std::move(c));
                   } else {
                     change_now(c, out);
                   }
                 },
                 [&](CoreInput::Picture& p) { (void)store_.picture(p.journey, p.event, p.width, p.height); },
                 [&](CoreInput::PortraitTaken& p) {
                   if (p.persona.empty() || p.persona.size() > kPortraitIdMax || store_.journey() != p.journey) return;
                   const proto::Pt pt = play_at(last_.get(), augur_.world().player());
                   store_.note_reached(p.journey, std::string(proto::db::kPortraitNote) + p.persona, pt);
                 },
                 [&](CoreInput::OffGame&) {},  // a game was heard of: too late
                 [&](CoreInput::Browse&) {},   // off game alone
                 [&](proto::SpeechNow& v) { voice_ = std::move(v); },
                 [&](CoreInput::GameLines& g) {
                   if (g.choices == 0) {
                     game_talk_.body = g.body;
                     game_talk_.ahead = g.ahead;
                   }
                   taken_.known({g.body, g.talk, TalkAhead{g.choices, std::move(g.ahead), std::move(g.answers), g.ends}});
                 },
                 [&](HushNow& h) { hush_ = std::move(h); },
                 [&](CoreInput::Rows& r) {
                   rows_ = std::move(r.rows);
                   rows_->rows = offered(std::move(rows_->rows));
                 },
                 [&](CoreInput::Question& q) {
                   question_.known(q.body.raw != 0 ? std::optional(std::move(q)) : std::nullopt);
                 },
                 [&](CoreInput::Chosen& c) { question_.chosen(c.id, c.end); },
                 [&](CoreInput::TalkOpened& o) { way_.opened(o.body, o.end); },
                 [&](CoreInput::WaresNow& w) { (w.own ? sale_ : purchase_).wares(std::move(w.wares)); },
                 [&](CoreInput::BuyOver& b) {
                   Purchase& deal = b.good.selling ? sale_ : purchase_;
                   const bool waited = deal.busy();
                   deal.over(b.good, b.end, std::max(now, clock_));
                   // The player who took the shop into their own hands is left in it.
                   if (waited && !deal.busy()) dealt_ = b.end == BuyEnd::Bought || b.end == BuyEnd::Shown;
                 },
                 [&](CoreInput::Break& b) {
                   if (!b.part) throw std::logic_error("asked for by a test");
                   breaks_[static_cast<std::size_t>(*b.part)] = true;
                 },
                 [&](CoreInput::Prebake&) {
                   // The space refused it unless the pools may run; the core holds it to the same: pools on, no
                   // Pause AI. The cards are this content load's.
                   if (state_.ai_paused || !content_loaded_) return;
                   (void)pools_.prebake(pool_cards_);
                 },
                 [&](CoreInput::StoreBacklog& b) {
                   if (b.behind && !backlog_.behind) {
                     conversation_.notice(ToastClass::Degraded, proto::ToastLevel::Warning, std::string(kMemoryBehind),
                                          now);
                   }
                   backlog_ = b;
                 },
             },
             input.payload);
  // A snapshot is a little older than its step, by whose time what happens in it is noted, and what the player did just
  // before it may be newer: the talk and the lines go by the newest of them, which never goes back. A moment ahead of
  // their time would read as an age gone by.
  at = clock_ = std::max({at, now, clock_});
  store_.set_enabled(behaviour_.features.memory);
  store_.tick(now);
  if (watch_pending_) {  // the watch list of the last load (MEM §6.2): sent once, shared, never copied
    out.game.push_back(proto::GameCommand{proto::GameCommand::SetWatchFlags{
        watch_.version, std::make_shared<const std::vector<std::uint32_t>>(watch_.ids)}});
    watch_pending_ = false;
  }
  settle(at, out);
  climb(at, out);
  out.ai_allowed = state_.gate_open && state_.level >= Level::L2;
  out.state = state_;
  if (snapshot != nullptr) follow_turns(*snapshot);
  follow_bodies();
  run_augur(snapshot, lifecycle, now, out);
  if (snapshot != nullptr) {
    auto& held = std::get<std::unique_ptr<proto::WorldSnapshot>>(input.payload);
    last_ = std::move(held);  // the newest, which the conversation reads until the next one
    follow_game_talk(at);
    run_names(*last_, now, out);
  }
  run_conversation(at, snapshot != nullptr, ui, llm, out);
  if (was == Phase::InWorld && state_.phase == Phase::Title) {
    // Out of the world with no loading screen between: a talk ended just above, and its end is in the file, with the
    // stage it was held at, before the file closes and the flags are forgotten. The game shows one, so a talk ends a
    // step or more before (ARCH §9).
    store_.close();
    store_.pump(at, out.db);
    forget_flags();
  }
  speak_record(out.events);
  if (std::any_of(out.events.begin(), out.events.end(),
                  [](const augur::Event& e) { return std::holds_alternative<augur::JourneyChanged>(e.kind); })) {
    drop_memory_run({}, out);
  }
  // Before the barks, for a page of its own keeps theirs waiting; let go with them when either fails.
  const bool remarks = contain(Part::Remarks, at, out, [&] {
    run_question(at, question_ui, own_ui, own_llm, out);
    run_taken(at, own_ui, own_llm, out);
    run_barks(at, bark_ui, own_ui, callout_ui, own_llm, out);
  });
  if (!remarks) {
    question_.clear();
    out.choose.reset();
    way_.clear();
    out.open_talk.reset();
    out.buy_off = purchase_.busy() || sale_.busy();
    purchase_.clear();
    sale_.clear();
    out.buy.reset();
    taken_.clear();
    out.hide_lines.clear();
    barks_.clear();
    callout_.clear();
    visits_.leave();
    out.ui.barks.clear();
  }
  run_turning(at, snapshot != nullptr, out);  // after whoever may speak on this step
  hear(at, out);
  track_barks(out);
  if (!contain(Part::Memories, at, out, [&] { run_memory(at, out); })) let_go_memories(at, out);
  if (!contain(Part::Lines, at, out, [&] { run_pools(at, out); })) {
    pools_.yield(out.cancels);
    pool_state_ = proto::PoolState::Unavailable;
  }
  return out;
}

// ---- The names the game shows (names.hpp; NPC §2.7) ----

void Core::run_names(const proto::WorldSnapshot& s, Mono now, Outputs& out) {
  if (state_.phase != Phase::InWorld || !content_loaded_) return;
  for (const proto::Chr& c : s.chars) {
    if (companion_of(c.handle)) continue;  // no row and no bar of the game's: by an earlier sighting (run_met)
    if (names_.heights() && c.dist_m <= NpcNames::kHeightNearM) names_.want_row(c.param);
    if (const auto b = directory_.index().resolve(c); b && b->persona < shown_by_.size()) {
      shown_by_[b->persona].row = c.param;
      names_.want(c.param);
    }
    for (const proto::BossBar& bar : s.boss.bars) {  // a great foe is named by its bar, as the game shows it
      if (bar.handle != c.handle || bar.name_id <= 0) continue;
      const auto b = directory_.index().resolve_bar(c, bar.name_id);
      if (!b || b->persona >= shown_by_.size()) continue;
      shown_by_[b->persona].bar = static_cast<std::uint32_t>(bar.name_id);
      names_.want_id(shown_by_[b->persona].bar);
    }
  }
  if (!pack_done_) {
    for (const CheckedRow& r : directory_.index().checks()) names_.want_row(r.param);
    for (const PersonaRow& row : directory_.pack().rows) {  // the player's own, whom a page names (shown_name)
      for (const SeenRecord& r : row.seen) {
        if (r.bar != 0) names_.want_id(r.bar);
        if (r.param != 0) names_.want(r.param);
      }
    }
  }
  run_met(s, now);
  watch_steps(s, now, out);
  names_.step(s, now, out.game);
  // What block 9 says of the Tarnished's gear (here.hpp): the armour on the body, and the weapon in hand.
  if (s.player) {
    items_.want(proto::ItemKind::Armour, s.player->gear.chest);
    items_.want(proto::ItemKind::Weapon, weapon_shown(s.player->gear));
  }
  // ...and of what they had on them when they last spoke with those whose memory is loaded.
  for (const auto& [persona, b] : store_.bundles()) {
    if (b.gear.worn != 0) items_.want(proto::ItemKind::Armour, b.gear.worn);
    if (b.gear.held != 0) items_.want(proto::ItemKind::Weapon, b.gear.held);
  }
  items_.step(s, now, out.game);
  if (!pack_done_) check_identity(now);
}

// Which steps rose, each the first time in its journey, and whose moved in play, for the watch over the steps' numbers
// (step_watch.hpp). A step may rise as the game loads: it is told at the first frame in the world after.
void Core::note_moves(const proto::WorldSnapshot& s, const FlagState& next) {
  constexpr std::string_view kGreatFoe = "boss.";  // the catalogue's group of the great foes' falls
  const std::vector<CatalogueFlag>& all = knowledge_.catalogue().flags;
  const bool in_play = state_.phase == Phase::InWorld && s.life.screen == proto::Screen::InGame && s.player;
  if (!in_play) steps_.loading();
  const bool same = flags_read_ && flags_.journey == next.journey;
  if (!same) was_clear_.assign(all.size(), 0);
  const std::vector<std::string>& kept = store_.reached();
  for (std::size_t i = 0; i < all.size(); ++i) {
    if (all[i].id == 0) continue;
    const Tri is = next.flag(i), was = same ? flags_.flag(i) : Tri::U;
    if (all[i].outcome) {
      // A great foe's own flag, set as it falls: how a fight was won where its body is lost to sight at the last blow.
      if (in_play && is == Tri::T && was == Tri::F && all[i].alias.starts_with(kGreatFoe)) augur_.note_great_fall();
      continue;
    }
    if (in_play && is != Tri::U && was != Tri::U && is != was) steps_.moved(whose(all[i].alias));
    if (is == Tri::T && in_play && was_clear_[i] != 0 &&
        !std::binary_search(kept.begin(), kept.end(), passed_key(all[i]))) {
      StepSeen rose;
      rose.what = StepSeen::What::Rose;
      rose.number = all[i].id;
      rose.journey = next.journey;
      rose.also = knowledge_.steps_beside(all[i].id, next);
      rose.at = s.mono_ms;
      rose_.push_back(std::move(rose));
    }
    if (is == Tri::F) was_clear_[i] = 1;
  }
}

// The steps' numbers borne out by whom the Tarnished meets, and those that rose (step_watch.hpp; S14.1.a).
void Core::watch_steps(const proto::WorldSnapshot& s, Mono now, Outputs& out) {
  for (StepSeen& rose : rose_) out.steps.push_back(std::move(rose));
  rose_.clear();
  if (!s.player || !flags_read_) return;
  const auto read = [this](std::uint32_t number) { return knowledge_.number_set(number, flags_); };
  const std::size_t before = out.steps.size();
  for (const proto::Chr& c : s.chars) {
    // Only who is known to be there (there.hpp): a body loaded and switched off stands where another step put it.
    if (c.dead || c.off.value_or(true) || companion_of(c.handle)) continue;
    steps_.stands(knowledge_.step_bodies(), c.handle, c.entity, flags_.journey, now, read, out.steps);
  }
  steps_.swept(now);
  for (std::size_t i = before; i < out.steps.size(); ++i) {
    out.steps[i].also = knowledge_.steps_beside(out.steps[i].number, flags_);
  }
}

// Whom the Tarnished meets (met.hpp; S15.1.c): each kept with the journey the first time, and their names asked for.
void Core::run_met(const proto::WorldSnapshot& s, Mono now) {
  mute_near_ = false;
  if (!s.player || !identity_.loaded()) return;
  const auto journey = static_cast<std::uint16_t>(s.player->ng_lvl + 1);
  const auto pt = static_cast<proto::Pt>(s.player->play_time_ms);
  const auto keep = [&](const proto::Chr& c, std::uint32_t bar, bool foe) {
    store_.note_sighting(
        journey, proto::SightingRow{c.param, c.entity, names_.name_id_of(c.param).value_or(0), bar, pt, foe});
  };
  for (const augur::Tracker& tr : augur_.world().trackers()) {
    const proto::Chr& c = tr.chr;
    if (!tr.present || c.dead || tr.subject.bodiless()) continue;
    Sighting seen;
    for (const proto::BossBar& b : s.boss.bars) {
      if (b.handle == c.handle) {
        seen.bar_holder = true;
        seen.bar_name_id = b.name_id;
      }
    }
    seen.has_name = !names_.of_row(c.param).empty();
    const Resolved r = identity_.resolve(c, seen, view_.build, id_cache_);
    if (r.rule == Rule::SpiritOrMount) continue;
    if (seen.bar_holder) {
      if (seen.bar_name_id <= 0) continue;
      names_.want(c.param);
      // Its row's own name id goes with it, so the row waits for the answer, where one can come.
      if (names_.readable() && names_.known(c.param) == NpcNames::Known::Waiting) continue;
      keep(c, static_cast<std::uint32_t>(seen.bar_name_id), true);
      continue;
    }
    const bool invader = r.slots.live == NpcKind::Invader;
    if (invader ? !augur::WorldModel::combatant(tr)
                : augur_.world().hostile(c) || !(c.dist_m <= MeetWatch::kReachM)) {
      continue;
    }
    mute_near_ = mute_near_ || (r.hint == Hint::NothingToSay && c.on_screen);
    names_.want(c.param);
    const bool here = invader || meet_.stayed(c.handle, now);
    if (here && !names_.of_row(c.param).empty()) keep(c, 0, invader);
  }
  meet_.swept(now);
  // The names of those met in earlier sessions, once for each: a page shows them by the game's own.
  const std::vector<proto::SightingRow>& all = store_.sightings();
  if (all.size() == met_named_) return;
  for (const proto::SightingRow& m : all) {
    if (m.bar != 0) names_.want_id(m.bar);
    if (m.param != 0) names_.want(m.param);
    // A companion with no body is named as she was where she was met with one, until she is seen so again.
    proto::Chr c;
    c.param = m.param;
    c.entity = m.entity;
    if (const auto b = directory_.index().resolve(c); b && b->persona < shown_by_.size() &&
                                                      directory_.persona(b->persona).presence &&
                                                      shown_by_[b->persona].row == 0) {
      shown_by_[b->persona].row = m.param;
    }
  }
  met_named_ = all.size();
}

std::vector<MetPerson> Core::met() const {
  std::vector<MetPerson> out;
  for (const proto::SightingRow& m : store_.sightings()) {
    std::string_view name = names_.of_id(m.bar);
    if (name.empty()) name = names_.of_row(m.param);
    if (name.empty()) continue;
    proto::Chr c;
    c.param = m.param;
    c.entity = m.entity;
    auto b = directory_.index().resolve(c);
    if (!b && m.bar != 0) b = directory_.index().resolve_bar(c, static_cast<std::int32_t>(m.bar));
    out.push_back(MetPerson{m, std::string(name), b ? std::optional<std::size_t>(b->persona) : std::nullopt});
  }
  return out;
}

void Core::set_name_tables(NameTables t) {
  items_.set_tables(t);
  names_.set_tables(std::move(t));
  pack_done_ = false;
}

// NPC §2.6: before the step's resolutions, so that a row not answered yet never speaks through someone else.
void Core::check_identity(Mono now) {
  if (!names_.readable()) return;  // the layout may come later (set_name_tables)
  PackCheck check = check_pack(directory_.index().checks(), names_);
  pack_done_ = check.state != PackCheck::State::Checking;
  if (check == pack_) return;
  pack_ = std::move(check);
  directory_.apply(pack_);
  identity_.apply(pack_);
  id_cache_.clear();
  if (pack_.state == PackCheck::State::Failed) {
    conversation_.notice(ToastClass::Degraded, proto::ToastLevel::Warning, std::string(kPackFailed), now);
  }
}

// Who has turned in the fight (NPC §4.5's `[turn]`): for as long as their bar shows the second part's name, so a new try
// begins at its first part again. A state of the fight, never a step of their story: no StageChanged tells it.
void Core::follow_turns(const proto::WorldSnapshot& s) {
  std::fill(turned_.begin(), turned_.end(), false);
  for (const proto::BossBar& bar : s.boss.bars) {
    if (bar.name_id <= 0) continue;
    for (const proto::Chr& c : s.chars) {
      if (c.handle != bar.handle) continue;
      const auto b = directory_.index().resolve_bar(c, bar.name_id);
      if (b && b->persona < turned_.size() &&
          directory_.persona(b->persona).turn_bar == static_cast<std::uint32_t>(bar.name_id)) {
        turned_[b->persona] = true;
      }
    }
  }
}

void Core::follow_companions(proto::WorldSnapshot& s) {
  with_.clear();
  taking_in_.clear();
  if (content_loaded_ && state_.phase == Phase::InWorld && s.player) {
    // Where the Tarnished stands; in a load the last region told, as the flags read it.
    std::string_view region = s.place ? s.place->region.view() : std::string_view();
    if (region.empty() && flags_.region) region = *flags_.region;
    with_ = core::travelling(directory_, [this](std::size_t p) { return persona_stage(p); }, region, behaviour_.features);
    follow_visits(s, region);
    if (const auto& v = visits_.here()) with_.push_back(augur::PersonaId{static_cast<std::uint32_t>(v->persona)});
    place_companions(s, directory_, with_);
    for (const augur::PersonaId w : with_) {
      if (directory_.persona(w.index).presence->witnesses) taking_in_.push_back(w);
    }
    view_.with = taking_in_;
    follow_kept(s);
  } else {
    visits_.leave();
    for (Kept& k : kept_) k.here = false;
  }
  view_.with = taking_in_;
}

void Core::follow_visits(const proto::WorldSnapshot& s, std::string_view region) {
  const Mono at = s.mono_ms;
  // A stage of the world that has just been reached: read not reached on this journey, and reached now.
  world_was_.resize(knowledge_.stages().size(), Tri::U);
  for (std::size_t i = 0; i < world_was_.size() && i < known_.world.stages.size(); ++i) {
    const Tri is = known_.world.stages[i];
    if (is == Tri::U) continue;
    if (is == Tri::T && world_was_[i] == Tri::F) {
      visits_.moment({VisitMoment::On::World, knowledge_.stages()[i].id, {}, at});
    }
    world_was_[i] = is;
  }
  if (!new_land_.empty()) {
    for (const Region& r : knowledge_.regions()) {
      if (r.key == new_land_ && !r.name.empty()) visits_.moment({VisitMoment::On::Land, r.key, r.name, at});
    }
  }
  VisitRun::In in;
  in.now = at;
  in.play = static_cast<PlayMs>(s.player->play_time_ms);
  in.cast = &directory_;
  in.stage_of = [this](std::size_t p) { return persona_stage(p); };
  in.unread = [this](std::size_t p) {
    return p < known_.personas.size() ? std::span<const std::size_t>(known_.personas[p].unread)
                                      : std::span<const std::size_t>();
  };
  in.region = region;
  in.on = behaviour_.features.speak_up && behaviour_.autonomy.enabled;
  in.let = [this](const Presence& p) { return companion_on(p, behaviour_.features); };
  in.period_ms = PlayMs{behaviour_.autonomy.period_s} * 1000;
  const bool talk = conversation_.state() != proto::ConvState::Closed;
  if (talk) {
    const auto who = conversation_.partner();
    in.talking = who ? directory_.find(*who) : std::nullopt;
    if (!in.talking) in.talking = directory_.size();  // someone the content has no more
  }
  in.other = callout_.busy() || question_.busy() || augur_.world().world().native_talk_since.has_value();
  in.fight = conversation_.danger();
  // She comes only where a line of hers could be said now: a model to say it, and the game as in play.
  const auto quiet = conversation_.barks_quiet_until();
  in.calm = state_.level >= Level::L3 && state_.gate_open && !state_.ai_paused && !state_.dormant && !talk && !in.other &&
            !in.fight && conversation_.calm() && s.ui.hud == proto::HudState::Default && !s.ui.banner &&
            (!quiet || at >= *quiet) && store_.mode() != StorePath::Mode::Choice;
  in.last = [this](std::size_t persona) -> std::optional<PlayMs> {
    std::optional<PlayMs> last = spoke_of(persona, to_string(OwnMotive::Visit));
    const auto met = talked_of(persona);
    return met && (!last || *met > *last) ? met : last;
  };
  in.bodied = [this, &s](std::size_t persona) {
    return std::any_of(s.chars.begin(), s.chars.end(), [&](const proto::Chr& c) {
      const auto b = directory_.index().resolve(c);
      return b && b->persona == persona;
    });
  };
  in.wronged = [this](std::size_t persona) { return wronged(persona); };
  visits_.step(in);
  if (const auto& v = visits_.here(); v && !v->told) {
    const augur::PersonaId who{static_cast<std::uint32_t>(v->persona)};
    augur::Event ev;
    ev.id = augur_.next_id();
    ev.t_mono_ms = at;
    ev.kind = augur::CameNear{augur::ActorRef{augur::ActorRef::Kind::Persona, companion_handle(v->persona), who.index, 0},
                              augur::ActorRef::player()};
    ev.event_class = augur::Class::P;
    ev.source = augur::SourceId::Subscriber;
    ev.confidence = 1.0f;
    augur::tell_alone(ev, std::span(&who, 1));
    Deed d{std::move(ev), {}, at, v->words};
    d.visit = true;
    deeds_.add(std::move(d));
    visits_.told();
  }
}

// A persona's body for some of its stages alone (NPC §2.1; WHY§1193): before anything of the step asks who someone is.
void Core::follow_bodies() {
  if (!content_loaded_) return;
  const auto stage = [this](std::size_t persona) { return persona_stage(persona); };
  const bool directory = directory_.at_stages(stage), identity = identity_.at_stages(stage);
  if (directory || identity) id_cache_.clear();
}

std::string Core::shown_name(std::size_t persona) const {
  if (persona >= directory_.size()) return {};
  const ShownBy by = persona < shown_by_.size() ? shown_by_[persona] : ShownBy{};
  std::string_view name = names_.of_id(by.bar);
  if (name.empty()) name = names_.of_row(by.row);
  if (name.empty()) {  // the player's own: by whom they wrote it for, seen in this session or not
    if (const PersonaRow* row = directory_.pack().row(directory_.persona(persona).id); row != nullptr && row->own) {
      for (const SeenRecord& r : row->seen) {
        if (name.empty()) name = names_.of_id(r.bar);
        if (name.empty()) name = names_.of_row(r.param);
      }
    }
  }
  // A name in letters EldenNet cannot draw, from an install in another script: the record's own, in English (O26).
  // One the game never names where they speak, a companion with no body, by the name their stage gives them.
  return name.empty() || !NpcNames::drawable(name) ? record_name(persona) : std::string(name);
}

std::vector<std::string> Core::other_names(std::size_t persona, std::string_view shown) const {
  std::vector<std::string> out;
  if (persona >= directory_.size()) return out;
  const auto lower = [](std::string_view of) {
    std::string s(of);
    for (char& c : s) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    return s;
  };
  const std::string on_screen = lower(shown);
  // What the shown name or another of these holds already finds nothing more.
  const auto add = [&](std::string name) {
    const std::string l = lower(name);
    if (l.empty() || on_screen.find(l) != std::string::npos) return;
    for (const std::string& o : out) {
      if (lower(o).find(l) != std::string::npos) return;
    }
    out.push_back(std::move(name));
  };
  const Persona& p = directory_.persona(persona);
  add(shown_name(persona));
  // The player's own have the game's name alone: their profile's is a stock phrase, and their id a number.
  if (const PersonaRow* const row = directory_.pack().row(p.id); row != nullptr && row->own) return out;
  for (std::string& n : p.names()) add(std::move(n));
  std::string words = p.id;
  std::replace(words.begin(), words.end(), '_', ' ');
  add(std::move(words));
  return out;
}

// ---- Own-initiative lines (barks.hpp; v0.4 slice 2) ----

BarkWorld Core::bark_world(Mono at) const {
  BarkWorld w;
  const proto::WorldSnapshot* s = last_.get();
  const PlayMs play = s != nullptr && s->player ? static_cast<PlayMs>(s->player->play_time_ms) : 0;
  w.now = PaceClock{at, play};
  w.epoch = conversation_.epoch();
  w.conversation_open = conversation_.state() != proto::ConvState::Closed;
  w.quiet_until = conversation_.barks_quiet_until();
  w.active = state_.phase == Phase::InWorld && !state_.dormant && s != nullptr && s->player.has_value();
  if (s == nullptr || !s->player || !identity_.loaded()) return w;
  w.hud_default = s->ui.hud == proto::HudState::Default;
  w.hud_hidden = s->ui.hud == proto::HudState::HideAll;
  w.banner = s->ui.banner;
  w.player_pos = s->player->pos;
  w.player_dead = s->player->dead;
  w.boss_active = s->boss.active;
  for (const proto::BossBar& b : s->boss.bars) w.bar_holders.push_back(b.handle);
  const augur::WorldModel& wm = augur_.world();
  w.native_talk = wm.world().native_talk_since.has_value();
  w.native_speaker = s->ui.talk_speaker;
  w.journey = s->player->ng_lvl;
  w.player_engaged = fighting();
  if (s->place) w.region = s->place->region;
  w.clock = s->clock;
  const TypeTable& types = identity_.types();
  for (const augur::Tracker& tr : wm.trackers()) {
    if (!tr.present) continue;
    BarkActor a;
    a.handle = tr.handle;
    a.ref = augur::ActorRef::of(tr.subject, tr.handle);
    a.pos = tr.chr.pos;
    a.dist_m = std::isfinite(tr.chr.dist_m) ? tr.chr.dist_m : 1e9f;
    a.dead = tr.chr.dead;
    a.asleep = tr.chr.asleep;
    if (tr.chr.hp.max != 0) {
      a.hp = std::min(1.0f, static_cast<float>(tr.chr.hp.cur) / static_cast<float>(tr.chr.hp.max));
    }
    a.on_screen = tr.chr.on_screen;
    a.body = tr.subject.body;
    if (a.bodiless() && a.is_persona() && tr.subject.persona.index < directory_.size()) {
      const std::size_t who = tr.subject.persona.index;
      a.shut_in = directory_.persona(who).shut_in(persona_stage(who));
    }
    a.hostile = wm.hostile(tr.chr);
    a.sideless = wm.sideless(tr.chr);
    a.side = augur::WorldModel::side_of(tr);
    a.engaged = augur::WorldModel::combatant(tr);
    a.squad = tr.eng.squad;
    Sighting seen;
    for (const proto::BossBar& b : s->boss.bars) {
      if (b.handle == tr.handle) {
        seen.bar_holder = true;
        seen.bar_name_id = b.name_id;
      }
    }
    const Resolved r = identity_.resolve_now(tr.chr, seen, view_.build);
    a.combat_only = r.combat_only;
    a.slots = r.slots;
    if (seen.bar_holder && !std::holds_alternative<Target::Persona>(r.target.v)) {
      // A bar holder that is no persona is its boss's kind, whatever card it fell back to, and has no voice: no
      // character profile binds it (NPC §4.5, §9.11).
      a.kind_key = "boss:" + std::to_string(types.boss_family(tr.chr.param));
      a.scripted = types.boss_scripted(tr.chr.param);
    } else if (const auto* p = std::get_if<Target::Persona>(&r.target.v);
               p != nullptr && p->index < directory_.size()) {
      a.voice = r.may_speak && !tr.subject.stage_muted;
      a.persona = p->index;
      a.name = shown_name(p->index);
      a.kind_key = r.slots.profile;
      a.stage_hold = stage_hold(p->index);
      a.stage = persona_stage(p->index);
      // One with no body has no line of the game's own to be said over: what the game says for it is a talk, and a talk
      // holds every line while it lasts.
      a.approach = a.bodiless() ? Approach::None : directory_.persona(p->index).approach_at(a.stage);
      a.visiting = a.bodiless() && visits_.visiting(p->index);
      a.character = p->character;
      if (const auto& own = directory_.persona(p->index).character) a.ambient = own->ambient;
      if (!a.character && seen.bar_holder) {
        a.scripted = types.boss_scripted(tr.chr.param);
      } else if (!a.character && r.rule == Rule::Summon) {
        // One of ours called to a fight: its body there may be recorded as having no line of the game's own, while the
        // person elsewhere has many.
        a.scripted = types.named_scripted(tr.chr.param);
      }
      if (a.character) {
        // A character's lines wait for S3's record of its kind (NPC §4.5, §9.11): its boss's while it holds a bar, else
        // its own; unrecorded, they are held, and it may be voicing scripted lines near another speaker.
        a.scripted = seen.bar_holder ? types.boss_scripted(tr.chr.param) : types.named_scripted(tr.chr.param);
        a.voicer = a.scripted == Scripted::None ? Voicer::None : Voicer::Named;
      }
    } else if (const auto* c = std::get_if<Target::Card>(&r.target.v);
               c != nullptr && c->index < identity_.cards().cards.size()) {
      a.card = &identity_.cards().cards[c->index];
      a.voice = r.may_speak;
      // The feed's name for a card (NPC §10.3, §10.4): its label_fallback, our own words, until the runtime NpcName
      // reaches the core (S2's text in game).
      a.name = a.card->label_fallback;
      a.kind_key = "card:" + a.card->id;
      a.scripted = types.card_scripted(tr.chr.param, a.card->scripted);
      a.voicer = a.scripted == Scripted::None ? Voicer::None : Voicer::Card;
    } else if (r.slots.live == NpcKind::Invader || r.slots.kind == NpcKind::Invader) {
      a.kind_key = "invader";
      a.voicer = Voicer::Invader;
    } else if (proto::is_called(tr.chr) && r.rule == Rule::Summon) {
      a.kind_key = "summon:npc";
      a.voicer = Voicer::SummonNpc;
    } else if (r.slots.kind == NpcKind::Merchant) {
      a.kind_key = "merchant";
      a.voicer = Voicer::Merchant;
    } else if (r.slots.kind == NpcKind::Named) {
      a.kind_key = "named:" + std::to_string(types.named_family(tr.chr.param));
      a.scripted = types.named_scripted(tr.chr.param);
      a.voicer = Voicer::Named;
    } else {
      a.kind_key = r.slots.type;
    }
    // Recorded as having no line of the game's own, and heard with one: the record is wrong for this body's row.
    if (a.scripted == Scripted::None && spoke_.contains(tr.chr.param)) {
      a.scripted = Scripted::Unknown;
      a.voicer = a.card != nullptr ? Voicer::Card : Voicer::Named;
    }
    w.actors.push_back(std::move(a));
  }
  return w;
}

// DESIGN §7.6: what the player lets a persona do.
bool Core::lets(std::size_t persona, Allow key) const {
  if (persona >= directory_.size()) return true;
  const Persona& p = directory_.persona(persona);
  const AllowSlots who = !p.character       ? persona_slots(p.id)
                         : p.character->own ? own_slots(p.id)
                                            : character_slots(p.id);
  return allowed(identity_.types(), behaviour_.allow, who, key, std::nullopt);
}

std::string Core::voice_of(std::size_t persona) const {
  if (persona >= directory_.size() || !identity_.loaded() || !lets(persona, Allow::Tts)) return {};
  const std::string& id = directory_.persona(persona).id;
  return std::find(voice_.voiced.begin(), voice_.voiced.end(), id) != voice_.voiced.end() ? id : std::string();
}

void Core::run_barks(Mono at, const proto::UiEvent* ui, const proto::UiEvent* own_ui, const proto::UiEvent* callout_ui,
                     const proto::LlmEvent* own_llm, Outputs& out) {
  BarksIn in;
  in.events = &out.events;
  in.ui = ui;
  in.world = bark_world(at);
  pool_idle_ctx_ = idle_ctx(in.world);
  // The own lines' (own_lines.hpp): a call only where the conversation could make one (C4: L3 or above, AI allowed,
  // not paused), and the lower third only while the conversation shows no page.
  in.own.ui = own_ui;
  in.own.llm = own_llm;
  in.own.speech = state_.level >= Level::L3 && out.ai_allowed && !state_.ai_paused;
  in.own.page_free = !out.ui.page.has_value();
  in.own.parts = content_loaded_ ? &conversation_.parts() : nullptr;
  in.own.host = own_host();
  // NPC §9.2: the next speaker among greeters, decided on the `decisions` slot while it is usable.
  in.own.decisions = net_.decisions && net_.decisions_first_token_ms > 0;
  in.own.decisions_bound_ms = net_.decisions_first_token_ms;
  in.own.decision_prompts = decision_prompts_;
  in.own.heard = &heard_;  // NPC §9.8: the lines of earlier steps, each an `answer`'s moment
  in.own.deeds = &deeds_;  // NPC §9.2: the kills and victories of earlier steps, each a remark's moment
  in.own.safety = behaviour_.safety;
  in.own.light = behaviour_.features.light_check && content_loaded_ ? light_.get() : nullptr;  // O224
  in.own.voice = &voice_;  // O260
  in.own.voiced = [this](std::size_t persona) { return voice_of(persona); };
  // NPC §9.9: a common fighter's own live line, from the pools' files and held to their rules.
  const PoolJobInput pool = pool_input(false);
  in.live.speech = in.own.speech;
  in.live.prompts = pool.prompts;
  in.live.words = pool.words;
  in.live.lexicon = pool.lexicon;
  in.live.sanitizer = pool.sanitizer;
  in.live.player_names = pool.player_names;
  in.live.safety = pool.safety;
  in.live.llm = own_llm;
  in.live.heard = &heard_;
  // NPC §9.5 (O262): a fighter's line as its moment comes, common or named, in place of lines written ahead.
  in.live.fight = in.live.speech && behaviour_.features.fight_lines;
  in.live.persona_card = [this](std::size_t persona) { return identity_.persona_card(persona); };
  in.live.light = pool.light;
  BarkContext ctx;
  ctx.behaviour = &behaviour_;
  ctx.types = identity_.loaded() ? &identity_.types() : nullptr;
  ctx.checks = &identity_.checks().record(view_.build);
  ctx.realm = realm_;
  ctx.limits = triggers_.limits();
  // NPC §9.5: a card variant in the world has its generated lines read once a session, for the steps after this one.
  for (const BarkActor& a : in.world.actors) {
    // A persona who fights has its stage then read (part e), so its pools serve that stage: by the stage's id, as a
    // stage that bars its combat keys is no variant of its card (K278).
    if (a.is_persona() && a.persona < directory_.size()) {
      const auto& stages = directory_.persona(a.persona).stages;
      if (const Card* pc = identity_.persona_card(a.persona); pc != nullptr && !stages.empty()) {
        pools_.saw(*pc, stages[std::min(persona_stage(a.persona), stages.size() - 1)].id);
      }
      continue;
    }
    if (a.card == nullptr) continue;
    const auto& vs = a.card->variants;
    pools_.saw(*a.card, a.ref.variant < vs.size() ? std::string_view(vs[a.ref.variant].id) : std::string_view("-"));
  }
  pools_.pump(out.db);
  run_callout(callout_ui, in, ctx, out);
  BarksOut b = barks_.step(std::move(in), ctx);
  out.ui.barks = std::move(b.views);
  // The own line's call and display, and every persona's line shown as its own NpcSaid (P).
  for (proto::LlmRequest& r : b.own.requests) out.requests.push_back(std::move(r));
  for (CallNote& n : b.own.calls) out.calls.push_back(std::move(n));
  for (const proto::RequestId id : b.own.cancels) out.cancels.push_back(id);
  for (proto::SpeechOrder& o : b.own.voice) out.voice.push_back(std::move(o));
  for (proto::LlmRequest& r : b.requests) out.requests.push_back(std::move(r));
  for (CallNote& n : b.calls) out.calls.push_back(std::move(n));
  for (const proto::RequestId id : b.cancels) out.cancels.push_back(id);
  if (b.own.page && !out.ui.page) out.ui.page = std::move(b.own.page);
  show_visit(out);
  show_own_portrait(out);
  for (proto::BarkView& v : b.own.views) out.ui.barks.push_back(std::move(v));
  for (const OwnSaid& s : b.own.said) {
    own_said(s, out);
    if (s.to_tarnished || !s.to_npc) told_us_.emplace(s.speaker, at);  // a thought said aloud beside them, too
  }
  // ARCH §11.8: each next-speaker call's one row, at the play time it ended.
  if (!b.own.decided.empty()) {
    const proto::Pt pt = play_at(last_.get(), augur_.world().player());
    for (const proto::DecisionPick& p : b.own.decided) store_.decision(p, pt);
  }
  for (augur::Event& e : b.said) {
    e.id = augur_.next_id();
    append_said(std::move(e), out);
  }
  // The event monitor's Decisions, before the notes move on.
  FateAt when;
  if (last_ && last_->player) {
    when.journey = static_cast<std::uint16_t>(last_->player->ng_lvl + 1);  // the store's number, from 1
    when.play = static_cast<PlayMs>(last_->player->play_time_ms);
  }
  when.cast = &directory_;
  when.cards = identity_.cards().cards;
  for (const BarkNote& n : b.notes) fates_.note(n, false, when);
  for (const BarkNote& n : b.own.notes) fates_.note(n, true, when);
  for (const Refused& r : b.refused) fates_.refused(r, false, when);
  for (const Refused& r : b.own.refused) fates_.refused(r, true, when);
  out.barks = std::move(b.notes);
  for (BarkNote& n : b.own.notes) out.barks.push_back(std::move(n));
}

void Core::show_portrait(std::size_t persona, Outputs& out) const {
  if (persona >= directory_.size() || !directory_.persona(persona).portrait ||
      !portrait_kept(directory_.persona(persona).id)) {
    return;
  }
  out.ui.chat.portrait = directory_.persona(persona).id;
  out.ui.chat.portrait_journey = store_.journey();
}

void Core::show_own_portrait(Outputs& out) const {
  const auto who = barks_.own().page_of();
  if (!who || !out.ui.page || out.ui.page->id.conv != 0 || out.ui.page->body.raw != 0) return;
  if (out.ui.chat.view != proto::BoxView::Closed || !out.ui.chat.partner.empty()) return;  // a talk's, or a visit's
  show_portrait(*who, out);
  if (!out.ui.chat.portrait.empty()) out.ui.chat.partner = out.ui.page->speaker;
}

void Core::show_visit(Outputs& out) const {
  const auto& v = visits_.here();
  if (!v || out.ui.chat.view != proto::BoxView::Closed) return;
  const bool up = out.ui.page && out.ui.page->id.conv == 0 && barks_.own().page_of() == v->persona;
  if (!up && !v->said) return;  // nobody can tell yet that she is there
  proto::ChatBox& box = out.ui.chat;
  box.view = proto::BoxView::Strip;
  box.partner = shown_name(v->persona);
  if (up) {
    out.ui.page->surface = proto::Surface::HistoryStrip;  // her line is the strip's own until its page ends
  } else {
    proto::HistoryLine l{proto::HistoryLine::Who::Npc, box.partner, v->line};
    l.to = proto::HistoryLine::Who::Tarnished;
    l.time = v->clock;
    box.history.push_back(std::move(l));
  }
  show_portrait(v->persona, out);
}

// A line's event where the Tarnished stands, with those who heard it.
void Core::append_said(augur::Event e, Outputs& out) {
  if (last_ && last_->player) e.place.block = last_->player->block;
  if (last_ && last_->place) {
    e.place.place_id = last_->place->place_id;
    e.place.region = last_->place->region;
  }
  augur_.resolve_audience(e, view_);
  out.events.push_back(std::move(e));
}

// The call-out (NPC §9.7), before the scheduler: its box is an input epoch and, with the reply awaited, holds the lines
// NPCs start as a conversation does; its reply is the scheduler's to show.
void Core::run_callout(const proto::UiEvent* ui, BarksIn& in, const BarkContext& ctx, Outputs& out) {
  CalloutIn ci;
  ci.snapshot = last_.get();
  ci.around = &conversation_.surroundings();
  ci.world = &in.world;
  ci.ctx = &ctx;
  ci.live = &in.live;
  ci.said = &barks_.live();
  ci.ui = ui;
  ci.nobody = key_left_.nobody;
  ci.call = key_left_.call;
  ci.next_id = [this] { return augur_.next_id(); };
  CalloutOut co = callout_.step(ci);
  if (co.opened) {
    conversation_.box_elsewhere();
    in.world.epoch = conversation_.epoch();
  }
  in.world.conversation_open = in.world.conversation_open || callout_.busy() || question_.busy();
  in.world.quiet_until = std::max(in.world.quiet_until, callout_.quiet_until());  // none is before every time
  callout_.show(out.ui);
  if (co.notice) conversation_.notice(co.notice->cls, co.notice->level, std::move(co.notice->text), in.world.now.mono);
  for (proto::LlmRequest& r : co.requests) out.requests.push_back(std::move(r));
  for (CallNote& n : co.calls) out.calls.push_back(std::move(n));
  for (const proto::RequestId id : co.cancels) out.cancels.push_back(id);
  if (co.sent) append_said(std::move(*co.sent), out);
  in.called = std::move(co.line);
}

// ARCH §6.8: L2, then L4 with a healthy dialogue model and every group up, L3 with one optional group tripped, and
// back to L2 when the model is not healthy or AI is paused. L1 stays for the session (set_level).
void Core::climb(Mono at, Outputs& out) {
  if (state_.level < Level::L2) return;
  // A part of the core's own off after faults counts as a read group's trip does (ARCH §10.3); the pools' alone is no
  // part a player meets.
  const bool in_part = optional_tripped_ || off(Part::Conversation) || off(Part::Remarks) || off(Part::Memories);
  const Level to = !net_.dialogue || state_.ai_paused ? Level::L2 : (in_part ? Level::L3 : Level::L4);
  set_level(to, at, out);
}

// Augur's engagements as they stand, and never a count of Engaged against Disengaged: a foe who falls, turns friend or
// is gone from the world ends its engagement with no Disengaged (world.cpp). A lock-on alone counts, a fight to come
// (NPC §5.2 rule 6).
bool Core::fighting() const noexcept {
  return state_.phase == Phase::InWorld &&
         std::ranges::any_of(augur_.world().trackers(), [](const augur::Tracker& t) { return t.eng.on; });
}

void Core::run_conversation(Mono at, bool fresh, const proto::UiEvent* ui, const proto::LlmEvent* llm, Outputs& out) {
  const bool died = std::ranges::any_of(
      out.events, [](const augur::Event& e) { return std::holds_alternative<augur::PlayerDied>(e.kind); });
  ConversationInput in;
  in.now = at;
  in.ui = ui;
  in.llm = llm;
  ConversationWorld& w = in.world;
  w.snapshot = last_.get();
  w.fresh = fresh;
  w.in_world = state_.phase == Phase::InWorld;
  w.loading = state_.phase == Phase::Loading;
  w.dormant = state_.dormant;
  w.gap_hold = state_.dormant && w.in_world && gate_.gap_alone();
  w.speech = state_.level >= Level::L3 && out.ai_allowed;
  w.combat = fighting();
  w.player_died = died;
  w.cast = content_loaded_ ? &directory_ : nullptr;
  w.predicates = &predicates_;
  w.facts = view_.facts;
  w.hostile = [this](const proto::Chr& c) { return augur_.world().hostile(c); };
  w.log = &log_;
  w.knowledge = content_loaded_ ? &known_ : nullptr;
  w.chat = behaviour_.features.chat;
  w.callout = callout_.target();
  w.self_awareness = behaviour_.features.self_awareness;
  w.safety = behaviour_.safety;
  if (content_loaded_ && identity_.loaded()) {  // DESIGN §7.6: what the player lets each persona do
    w.allows = [this](std::size_t persona, Allow key) { return lets(persona, key); };
  }
  w.light = behaviour_.features.light_check && content_loaded_ ? light_.get() : nullptr;  // O224
  w.news = behaviour_.reactions.at(Reaction::News).on;  // O30
  w.news_cooldown_ms = std::int64_t{behaviour_.reactions.at(Reaction::News).cooldown_s} * 1000;
  if (store_.mode() == StorePath::Mode::Choice) w.chat_held = kChoicePending;
  w.mute_near = w.in_world && mute_near_;
  w.pages_held = backlog_.pages_held;
  w.observer = identity_.loaded() && identity_.checks().passed(view_.build, "s3.observer", realm_);
  if (store_.mode() == StorePath::Mode::Open) w.store = &store_;
  w.memory_off = store_.mode() == StorePath::Mode::Off;
  if (!game_talk_.ahead.empty()) w.game_talk = &game_talk_;
  if (behaviour_.features.offers && rows_ && !rows_->rows.empty()) w.rows = &*rows_;
  w.voice = &voice_;
  if (content_loaded_) {
    w.world_model = &knowledge_;
    if (current_) w.player_name = std::string(current_->name.view());
    w.flags = &flags_;
    // A turn's keys, stored with its reply for the memory job (O202; proposal 0010 §2.3: the knowledge model's).
    w.turn_keys = [this](std::size_t persona, const FlagState& fs, const WorldView& view, const TurnTalk& talk,
                         std::span<const Seen> seen, const Recall& recall, std::vector<std::string>* spoken) {
      return knowledge_.turn_keys(persona, fs, view, talk, seen, recall, spoken);
    };
  }
  w.shown_name = [this](std::size_t persona) { return shown_name(persona); };
  w.since = [this](std::size_t persona) { return ConversationWorld::Since{talked_of(persona), stage_since(persona)}; };
  w.memory_changed = !after_talk_.empty();
  // While a box of ours holds the keys, no key of the game's begins one but the way in's.
  if (const auto whom = way_.asked(); whom && (way_.told() || game_talk_with_ == *whom)) {
    w.begun = whom;
  } else if (game_talk_with_.raw != 0 && !conversation_.box_open()) {
    w.begun = game_talk_with_;
  }
  w.recent = &recent_;
  w.knowledge_lines = behaviour_.knowledge.lines;
  w.memory_lines = behaviour_.memory.lines;
  w.reply_words = behaviour_.replies.words_max;
  w.meaning = meaning_ ? &*meaning_ : nullptr;
  // Proposal 0012 §3.2: the chat box's names in hearing, a line's speech audience as Augur would resolve it now.
  w.hearing = [this](std::optional<std::size_t> partner) {
    std::vector<std::size_t> out;
    const auto to = partner ? std::optional<augur::ActorRef>(persona_ref(augur_, *partner)) : std::nullopt;
    for (const augur::PersonaId p : augur_.in_hearing(to, view_)) out.push_back(p.index);
    return out;
  };
  // Block 9's "just now" lines (MEM §1.4): what the persona heard said and saw happen lately.
  w.just_now = [this, at](std::size_t persona) { return just_now(persona, at); };
  w.here = [this](std::size_t persona) { return here(persona); };
  w.names_for = [this](std::size_t persona) { return names_for(persona); };
  // NPC §9.2: the player's addressee, decided on the `decisions` slot while it is usable.
  w.decisions = net_.decisions && net_.decisions_first_token_ms > 0;
  w.decisions_bound_ms = net_.decisions_first_token_ms;
  w.decision_prompts = decision_prompts_;
  if (const auto& v = visits_.here()) {
    w.visitor = ConversationWorld::Visitor{v->persona, directory_.persona(v->persona).presence->visits->where};
  }
  // Target rule 0 (NPC §5.9): an own line the Tarnished may answer, within its 10 s, or while a visitor stays.
  if (const auto& a = barks_.own().answer(); a && at < a->until) {
    w.answer = ConversationWorld::Answer{a->speaker, a->text, a->view};
  }
  if (off(Part::Conversation)) {  // no hint, no box, and the talk key says why
    if (w.chat) w.chat_gone = kTalkOff;
    w.chat = false;
  }
  ConversationOutput co;
  if (!contain(Part::Conversation, at, out, [&] { co = conversation_.step(in); })) {
    co = ConversationOutput{};
    conversation_.let_go(in, co);
  }
  key_left_ = {co.nobody, co.call};
  if (conversation_.state() != proto::ConvState::Closed) barks_.own().answered();  // the window closes
  for (const Commit& c : co.commits) log_.apply(c);  // in the same step (NPC §8.7 item 5), and to the store below
  store_.write(out.events, directory_, content_loaded_ ? &known_ : nullptr, at);
  speech_events(co.commits, at, out);
  // ARCH §11.8: each decision call's one row, at the play time it ended.
  game_talk_.told.insert(game_talk_.told.end(), co.told.begin(), co.told.end());
  out.told_lines.insert(out.told_lines.end(), co.told.begin(), co.told.end());
  out.reminded.insert(out.reminded.end(), std::make_move_iterator(co.reminded.begin()),
                      std::make_move_iterator(co.reminded.end()));
  out.again.insert(out.again.end(), co.again.begin(), co.again.end());
  out.voice.insert(out.voice.end(), std::make_move_iterator(co.voice.begin()), std::make_move_iterator(co.voice.end()));
  if (!co.decided.empty()) {
    const proto::Pt pt = play_at(last_.get(), augur_.world().player());
    for (const proto::DecisionPick& p : co.decided) store_.decision(p, pt);
  }
  changes_after_talk(out);  // the talk they waited for has just ended, its last lines written above
  store_.pump(at, out.db);
  out.ui = std::move(co.ui);
  if (const auto* shown = ui != nullptr ? std::get_if<proto::UiEvent::PageShown>(&ui->event) : nullptr;
      shown != nullptr && out.ui.page && out.ui.page->id == shown->page && conversation_.body().raw != 0) {
    told_us_.emplace(conversation_.body(), at);
  }
  want_rows(out);
  ask_goods(ui);
  person_menu(out);
  if (const auto who = conversation_.bodiless()) show_portrait(*who, out);
  choice_model(at, out);
  // The conversation's requests after any the step made already (the memory job's, made on a store answer).
  out.requests.insert(out.requests.end(), std::make_move_iterator(co.requests.begin()),
                      std::make_move_iterator(co.requests.end()));
  out.calls.insert(out.calls.end(), std::make_move_iterator(co.calls.begin()),  // after the memory job's, if any
                   std::make_move_iterator(co.calls.end()));
  out.cancels.insert(out.cancels.end(), co.cancels.begin(), co.cancels.end());  // after a memory call let go, if any
  out.commits = std::move(co.commits);
  out.ended = co.ended;
  out.answer_held = co.held;
  out.key = std::move(co.key);
  // C4: nothing goes out while gated, nor while AI is paused (D15); the conversation sends none then (below L3), and
  // a request dropped here takes its note with it.
  if (!out.ai_allowed || state_.ai_paused) {
    out.requests.clear();
    std::erase_if(out.calls, [](const CallNote& n) {
      return n.what == CallNote::What::Sent || n.what == CallNote::What::Decision;
    });
  }
}

// Whose own list is wanted now (O285): the one's with whom a talk of the game's runs, the partner's while a talk of
// ours is open, the one's whose goods are open while they are near, else that of the one the talk key would open on.
// What is known of anybody else's is let go: it may have changed by the time they are asked again.
void Core::want_rows(Outputs& out) {
  const Features& f = behaviour_.features;
  const bool here = content_loaded_ && state_.phase == Phase::InWorld;
  if (here && (f.offers || f.game_answers) && game_talk_with_.raw != 0) {
    out.rows_want = game_talk_with_;  // the game's own talk: its list and its questions, whoever began it
  } else if (here && f.offers) {
    if (const proto::ChrHandle body = conversation_.body(); body.raw != 0) {
      out.rows_want = body;
    } else if ((goods_ || goods_after_) && rows_ && last_ &&
               std::any_of(last_->chars.begin(), last_->chars.end(), [&](const proto::Chr& c) {
                 return c.handle == rows_->body && c.dist_m <= ConversationTimes::kWalkAwayM;
               })) {
      out.rows_want = rows_->body;  // the camera may be turned from them, and the key would open on nobody
    } else if (out.ui.hint && out.ui.hint->verb != proto::HintVerb::CallOut) {
      out.rows_want = out.ui.hint->target;
    }
  }
  if (rows_ && rows_->body != out.rows_want.value_or(proto::ChrHandle{})) rows_.reset();
}

namespace {
// The words of a line sent, or of an entry pressed on the screen beside somebody.
const std::string* words_said(const proto::UiEvent& e) noexcept {
  if (const auto* line = std::get_if<proto::UiEvent::Submit>(&e.event)) return &line->text;
  if (const auto* ask = std::get_if<proto::UiEvent::Ask>(&e.event)) return &ask->words;
  return nullptr;
}
}  // namespace

// The Tarnished asked for goods, by the words of an entry that opens them, as the box's button says them, or in words of
// their own (O285): they show once the line is the talk's. One that asks for something else leaves what is open as it
// is: the player puts it away.
void Core::ask_goods(const proto::UiEvent* ui) {
  const std::string* said = ui != nullptr ? words_said(*ui) : nullptr;
  if (said == nullptr || !rows_ || conversation_.body() != rows_->body) return;
  // "Kalé, sell" asks for what "sell" does.
  const auto who = knowledge_.subject(conversation_.partner().value_or(std::string()));
  const std::string plain = who ? knowledge_.said_to(*who, *said) : *said;
  if (const TalkRow* row = goods_row(*said, rows_->rows, plain)) goods_ = row->entry;
}

// Whether the player asked for a page of the game's own (way_in.hpp): "Buy" on the goods that are open, or "Sell" on
// the player's own, which may be done there in one go (purchase.hpp), or an entry of theirs that leads to another of
// the game's menus, by its button or in its own words. An entry that leads to lines or to goods is the talk's, as ever,
// and so is all of it while nothing may be chosen for the player.
bool Core::way_asked(const proto::UiEvent& e, Mono now) {
  const auto* const buy = std::get_if<proto::UiEvent::Buy>(&e.event);
  const std::string* said = words_said(e);
  if (buy == nullptr && said == nullptr) return false;
  // What is pressed beside somebody, an entry or a good of theirs, needs no talk of ours with them.
  const auto* ask = std::get_if<proto::UiEvent::Ask>(&e.event);
  const proto::ChrHandle with = ask != nullptr                      ? ask->body
                                : buy != nullptr && rows_ && goods_ ? rows_->body
                                                                    : conversation_.body();
  if (!behaviour_.features.game_answers || !rows_ || rows_->body.raw == 0 || with != rows_->body) {
    return buy != nullptr;  // a press that comes too late is nobody's
  }
  const TalkRow* row = nullptr;
  if (buy != nullptr) {
    const auto at = std::ranges::find_if(rows_->rows, [&](const TalkRow& r) { return goods_ && r.entry == *goods_; });
    if (at != rows_->rows.end()) row = &*at;
  } else {
    std::vector<std::string> words;
    for (const TalkRow& r : rows_->rows) words.push_back(r.words);
    const auto at = words_meant(*said, words, beside_);
    if (at && rows_->rows[*at].leads == TalkRow::Leads::Other) row = &rows_->rows[*at];
  }
  if (row == nullptr) return buy != nullptr;
  // One way at a time. A purchase belongs to its own: at the end of another it would be made on another page.
  if (way_.elsewhere(rows_->body, row->entry)) return true;
  const bool sell = row->leads == TalkRow::Leads::Sell;
  if (buy == nullptr) {  // the wish takes the place of one that still waits for the offer
    purchase_.led(false);
    sale_.led(false);
  } else if ((sell || row->leads == TalkRow::Leads::Shop) && behaviour_.features.buy_here) {
    const std::uint32_t runes = last_ && last_->player ? last_->player->runes_held : 0;
    // One thing at a time, whichever of the two it is.
    if ((sell ? purchase_ : sale_).busy() || !(sell ? sale_ : purchase_).want(rows_->body, buy->ware, runes, now)) {
      return true;
    }
  }
  way_.want(WayIn::Wish{rows_->body, row->entry, beside_, row->words}, now);
  return true;
}

// What the one at hand can be asked, for the screen beside them (proposal 0024 §4). None while a talk of the game's own
// is up, or a list or a question of its own by itself, whose window has the same: the two are never there together. A
// companion with no body has no place for one. Goods that were open are open again once that talk is over, as after
// something was bought there: it is the player who puts them away (the owner, 2027-01-02). And after something was
// bought or sold for the player in that very talk they stand beside the game's own list too, once its page is shut, so
// that the next "Buy" needs no new talk; not while one is on its way, when the list has to take the choice.
void Core::person_menu(Outputs& out) {
  std::optional<std::int64_t> open = std::exchange(goods_, std::nullopt);  // held again below, or gone
  if (const auto before = std::exchange(goods_after_, std::nullopt); !open) open = before;
  if (!rows_ || rows_->rows.empty() || !last_ || companion_of(rows_->body)) return;
  const bool theirs = augur_.world().world().native_talk_since || last_->ui.talk_window == true;
  if (theirs) {
    goods_after_ = open;
    if (!open || !dealt_ || !question_.list_of(rows_->body) || way_.body() || purchase_.busy() || sale_.busy()) return;
  } else {
    dealt_ = false;
  }
  proto::PersonMenu m;
  m.body = rows_->body;
  m.talking = conversation_.body() == m.body;
  const bool hinted = out.ui.hint && out.ui.hint->target == m.body;
  // Goods that are open are the last menu's, and so is the name.
  m.name = m.talking ? out.ui.chat.partner : hinted ? out.ui.hint->name : open ? beside_ : std::string();
  if (m.name.empty()) return;
  beside_ = m.name;
  m.at_hand = last_->ui.offer_at_hand == m.body;
  m.way_in = behaviour_.features.game_answers;
  m.leads = way_.body() == m.body;
  // The game's own list hides its bars and is no page.
  m.covered = (!theirs && last_->ui.hud != proto::HudState::Default) || last_->ui.menu_page == true;
  m.fight = conversation_.danger();
  m.turns = behaviour_.features.turns &&
            std::any_of(last_->chars.begin(), last_->chars.end(),
                        [&](const proto::Chr& c) { return c.handle == m.body && pose_of(c) == Pose::Free; });
  for (const TalkRow& row : rows_->rows) {
    m.entries.push_back(row.words);
    const bool own = row.leads == TalkRow::Leads::Sell;
    // They stay as the talk ends: the chat box has nothing to do with this screen (the owner, 2027-01-02). A fight puts
    // them away, or their screen would take the player's keys once it is over.
    if (!open || m.fight || row.entry != *open || !(own || row.leads == TalkRow::Leads::Shop)) continue;
    goods_ = m.open = open;
    m.selling = own;
  }
  m.buys = m.way_in && behaviour_.features.buy_here && !(m.selling ? sale_ : purchase_).shut();
  out.ui.person = std::move(m);
}

// PersonaAway's points (DESIGN §6.5): each met persona's last-seen point that has not fired yet, from the open file's
// facts, by its index in the loaded content; none while the file is not open. Worked out again only when the facts,
// the file's mode or the content changed.
void Core::refresh_away() {
  const bool open = store_.mode() == StorePath::Mode::Open;
  const auto key = std::tuple{store_.facts_rev(), open, directory_.pack().hash, directory_.size()};
  if (away_key_ && *away_key_ == key) return;
  away_key_ = key;
  away_.clear();
  if (open) {
    for (const auto& [id, f] : store_.facts()) {
      const auto at = away_watch(f);
      const auto index = at ? directory_.find(id) : std::nullopt;
      if (!index) continue;
      away_.push_back(augur::AwayPoint{augur::PersonaId{static_cast<std::uint32_t>(*index)},
                                       augur::Spot{at->first, proto::BlockId{at->second}}});
    }
  }
  view_.away = away_;
}

std::vector<std::pair<std::string, bool>> Core::present() const {
  std::vector<std::pair<std::string, bool>> out;
  if (!last_ || !content_loaded_ || state_.phase != Phase::InWorld) return out;
  for (const proto::Chr& c : last_->chars) {
    if (companion_of(c.handle)) continue;  // no one is seen there
    const auto bound = directory_.index().resolve(c);
    if (!bound || bound->persona >= directory_.size()) continue;
    const std::string& id = directory_.persona(bound->persona).id;
    const auto same = [&](const auto& p) { return p.first == id; };
    if (std::none_of(out.begin(), out.end(), same)) out.emplace_back(id, c.dead);
  }
  return out;
}

Pose Core::pose_of(const proto::Chr& c) const {
  if (!content_loaded_ || c.dead || c.noticed.value_or(false)) return Pose::Stands;
  const auto bound = directory_.index().resolve(c);
  return bound && bound->form != "summon" ? bound->pose : Pose::Stands;
}

void Core::run_turning(Mono at, bool fresh, Outputs& out) {
  Turning::In in;
  if (fresh && last_) in.fresh = last_.get();
  const proto::ConvState talk = conversation_.state();
  if (talk != proto::ConvState::Closed && talk != proto::ConvState::Ending && conversation_.body().raw != 0) {
    in.partner = conversation_.body();
  }
  if (told_us_) {
    const proto::ChrHandle who = told_us_->first;
    const bool said = (out.ui.page && out.ui.page->kind == proto::PageKind::Speech) ||
                      std::any_of(out.ui.barks.begin(), out.ui.barks.end(),
                                  [&](const proto::BarkView& v) { return v.speaker == who; });
    if (said) told_us_->second = at;
    if (at >= told_us_->second + kTurnSaidMs) told_us_.reset();
  }
  if (!in.partner && told_us_)
    in.partner = told_us_->first;  // who spoke up by themselves, or has just had the last word
  in.spoke = told_us_ && in.partner == told_us_->first;
  in.calm = !conversation_.danger() && !scene_.on();
  in.may = behaviour_.features.turns && content_loaded_ && state_.phase == Phase::InWorld && game_talk_with_.raw == 0;
  // A line of the game's own from the one who is turned, whoever began it: its talk may turn them itself.
  if (last_ && last_->ui.talk_speaker) {
    const proto::ChrHandle says = *last_->ui.talk_speaker;
    in.may = in.may && turning_.body() != says && in.partner != says;
  }
  if (in.partner && last_ && last_->player && !last_->player->riding) {
    for (const proto::Chr& c : last_->chars) {
      if (c.handle == *in.partner) in.free = pose_of(c) == Pose::Free;
    }
  }
  out.turn = turning_.step(in);
}

std::optional<float> Core::height_of(const proto::Chr& c) const noexcept {
  constexpr std::uint32_t kCommonBody = 0;  // c0000, the Tarnished's own and most people's; also one that can't be read
  return c.model == kCommonBody ? std::nullopt : names_.height_of(c.param);
}

std::vector<proto::LineFate> Core::fates() const {
  return state_.phase == Phase::InWorld ? fates_.view() : std::vector<proto::LineFate>{};
}

proto::Book Core::book(std::uint16_t journey, bool whole) const {
  if (!content_loaded_ || store_.mode() != StorePath::Mode::Open) return {};
  return knowledge_.book(store_.book_open(journey), whole);
}

proto::WorldNews Core::world_news(std::span<const std::string> people) const {
  if (!content_loaded_ || state_.phase != Phase::InWorld) return {};
  const bool open = store_.mode() == StorePath::Mode::Open;
  return knowledge_.world_news(flags_, known_.world, people, [&](std::string_view id) {
    std::vector<Seen> seen;  // what they were told at an earlier meeting (MEM §12.7's Kept path)
    if (!open) return seen;
    const auto f = store_.facts().find(std::string(id));
    if (f == store_.facts().end()) return seen;
    for (const auto& [item, word] : fact_pairs(f->second, fact::kWorldSeen)) {
      seen.push_back(Seen{item, word == "fact" ? Certainty::Fact : word == "belief" ? Certainty::Belief
                                                                                    : Certainty::Rumour});
    }
    return seen;
  });
}

proto::SeenEvents Core::seen(Mono now) const {
  if (!content_loaded_ || state_.phase != Phase::InWorld) return {};
  return seen_log_.view(augur_.kstore(), now, directory_, identity_.cards().cards);
}

std::optional<Core::Framing> Core::framing(std::string_view persona) const {
  if (!last_ || !content_loaded_ || state_.phase != Phase::InWorld || !last_->camera || persona.empty()) {
    return std::nullopt;
  }
  for (const proto::Chr& c : last_->chars) {
    if (companion_of(c.handle)) continue;
    const auto bound = directory_.index().resolve(c);
    if (!bound || bound->persona >= directory_.size() || directory_.persona(bound->persona).id != persona) continue;
    if (!std::isfinite(c.pos[0]) || !std::isfinite(c.pos[1]) || !std::isfinite(c.pos[2])) return std::nullopt;
    return Framing{c.pos, *last_->camera};
  }
  return std::nullopt;
}

bool Core::portrait_kept(const std::string& persona) const {
  const std::vector<std::string>& taken = store_.reached();
  return store_.mode() == StorePath::Mode::Open &&
         std::binary_search(taken.begin(), taken.end(), std::string(proto::db::kPortraitNote) + persona);
}

std::optional<Core::PortraitDue> Core::portrait_due() const {
  if (!last_ || !last_->player || !last_->camera || !content_loaded_ || state_.phase != Phase::InWorld ||
      store_.mode() != StorePath::Mode::Open || store_.reading() || !conversation_.calm()) {
    return std::nullopt;
  }
  const auto journey = static_cast<std::uint16_t>(last_->player->ng_lvl + 1);
  if (store_.journey() != journey) return std::nullopt;
  for (std::size_t i = 0; i < directory_.size(); ++i) {
    const Persona& p = directory_.persona(i);
    if (!p.portrait || portrait_kept(p.id)) continue;
    const std::size_t stage = persona_stage(i);
    if (p.state_at(stage) != Conscious::Awake) continue;
    if (std::find(p.portrait->stages.begin(), p.portrait->stages.end(), p.stages[stage].id) == p.portrait->stages.end()) {
      continue;
    }
    std::optional<Framing> at = framing(p.id);
    if (!at) continue;
    return PortraitDue{p.id, journey, *at, last_->player->pos, p.portrait->low_m, p.portrait->high_m};
  }
  return std::nullopt;
}

bool Core::can_forget(std::uint16_t journey) const noexcept {
  return store_.mode() == StorePath::Mode::Open && !store_.reading() && store_.journey() == journey;
}

bool Core::rests_on(const std::string& persona) const {
  return conversation_.state() != proto::ConvState::Closed &&
         (persona.empty() || !conversation_.partner() || *conversation_.partner() == persona);
}

void Core::forget_now(const CoreInput::Forget& f, Outputs& out) {
  const proto::Pt pt = play_at(last_.get(), augur_.world().player());
  if (!store_.forget(f.journey, f.persona, pt, f.ask)) {
    out.forgot.push_back(Outputs::Forgot{f.ask, f.journey, f.persona, Outputs::Forgot::End::Refused});
    return;
  }
  let_go(f.persona, out);
  ++forgets_;
  forgot_[f.persona] = pt;  // the motive's record starts again from here (speak.hpp)
  game_talk_.told.clear();  // what the file no longer knows, this session doesn't either
}

void Core::change_now(const CoreInput::ChangeMemory& c, Outputs& out) {
  begin_memory_again(c.persona, out);
  // What was made with the old words, or holds them, goes as with a Forget: a line of theirs not yet shown, and this
  // session's own copy of their talk, which a prompt takes where the file's isn't there.
  if (!c.weight) {
    log_.forget(c.persona);
    if (const auto who = directory_.find(c.persona)) barks_.forget(who);
  }
  if (!store_.change(c.journey, c.persona, c.item, c.text, c.ask, c.weight)) {
    out.forgot.push_back(Outputs::Forgot{c.ask, c.journey, c.persona, Outputs::Forgot::End::Refused, c.item});
  }
}

void Core::changes_after_talk(Outputs& out) {
  for (const auto& what : std::exchange(after_talk_, {})) {
    if (const auto* f = std::get_if<CoreInput::Forget>(&what)) {
      forget_now(*f, out);
    } else {
      change_now(std::get<CoreInput::ChangeMemory>(what), out);
    }
  }
}

void Core::drop_memory_run(std::string_view persona, Outputs& out) {
  const auto gone = [&](const std::string& p) { return persona.empty() || p == persona; };
  std::erase_if(lived_due_, [&](const auto& kv) { return gone(kv.first); });
  std::erase_if(lived_next_, [&](const auto& kv) { return gone(kv.first); });
  std::erase_if(lived_attempts_, [&](const auto& kv) { return gone(kv.first); });
  if (!memory_run_ || !gone(memory_run_->job.persona)) return;
  if (memory_run_->request) out.cancels.push_back(*memory_run_->request);
  memory_run_.reset();
  store_.drop_inputs();
}

void Core::begin_memory_again(const std::string& persona, Outputs& out) {
  if (!memory_run_ || memory_run_->job.persona != persona) return;
  if (memory_run_->request) out.cancels.push_back(*memory_run_->request);
  const bool lived = memory_run_->lived;
  proto::MemoryJob job = std::move(memory_run_->job);
  memory_run_.reset();
  store_.drop_inputs();
  if (lived) return;  // it is due still (lived_due_)
  job.state = proto::JobState::Queued;
  store_.save_job(job);
}

void Core::let_go(const std::string& persona, Outputs& out) {
  drop_memory_run(persona, out);
  conversation_.forget(persona);
  log_.forget(persona);
  const std::optional<std::size_t> index = persona.empty() ? std::nullopt : directory_.find(persona);
  if (!persona.empty() && !index) return;  // the content has them no more: no line of theirs, and nothing seen
  barks_.forget(index);
  if (index) {
    const augur::PersonaId id{static_cast<std::uint32_t>(*index)};
    augur_.forget(id);
    deeds_.forget(id);
    recent_.forget(*index);
    if (visits_.visiting(*index)) visits_.leave();
    std::erase_if(kept_, [&](const Kept& k) { return k.persona == *index; });
  } else {
    visits_.leave();
    kept_.clear();
    augur_.forget(std::nullopt);
    deeds_.clear();
    recent_.clear();
  }
}

// The rollback choice's panel (MEM §9.1, O144; WHY§690): in the model while the choice waits and the moment is calm (a
// world, no danger, no menu), with a new id each time it is asked; taken down when the moment stops being calm, and,
// closed without an answer, asked again kChoiceAgainMs later at the next calm moment, or at the talk key.
void Core::choice_model(Mono now, Outputs& out) {
  if (store_.mode() != StorePath::Mode::Choice || !store_.choice()) {
    choice_up_ = false;
    choice_wanted_ = false;
    choice_closed_at_.reset();
    return;
  }
  const bool calm = conversation_.calm();
  if (choice_up_ && !calm) {
    choice_up_ = false;
    choice_closed_at_ = now;
  }
  if (!choice_up_ && calm &&
      (!choice_closed_at_ || choice_wanted_ || now - *choice_closed_at_ >= kChoiceAgainMs)) {
    choice_up_ = true;
    choice_wanted_ = false;
    ++choice_id_;
  }
  if (!choice_up_) return;
  const NameOf name_of = [this](std::string_view persona) -> std::optional<std::string> {
    if (!content_loaded_) return std::nullopt;
    const std::optional<std::size_t> i = directory_.find(persona);
    if (!i) return std::nullopt;
    return shown_name(*i);
  };
  out.ui.choice = choice_panel(*store_.choice(), choice_id_, name_of);
}

namespace {

// The file's lines as the chat box's history shows them (proposal 0012 §3.3): each persona by the name the box gives
// it, the time as the line's `tod` kept it; a line naming a persona the content no longer has is left out.
std::vector<PastLine> earlier_lines(const std::vector<proto::StoredEvent>& rows, const Directory& cast,
                                    const std::function<std::string(std::size_t)>& shown) {
  using Who = proto::HistoryLine::Who;
  const auto name = [&](std::string_view ref) -> std::optional<std::string> {
    constexpr std::string_view kPersona = "persona:";
    if (!ref.starts_with(kPersona)) return std::nullopt;
    const auto idx = cast.find(ref.substr(kPersona.size()));
    if (!idx) return std::nullopt;
    return shown(*idx);
  };
  std::vector<PastLine> out;
  out.reserve(rows.size());
  for (const proto::StoredEvent& e : rows) {
    if (!e.text) continue;
    proto::HistoryLine l;
    if (e.kind == "PlayerSaid" && e.subject == "player") {
      const auto to = name(e.object);
      if (!to) continue;
      l.who = Who::Tarnished;
      l.to = Who::Npc;
      l.listener = *to;
    } else if (e.kind == "NpcSaid") {
      const auto from = name(e.subject);
      if (!from) continue;
      l.who = Who::Npc;
      l.speaker = *from;
      if (e.object == "player") l.to = Who::Tarnished;
    } else {
      continue;
    }
    l.text = *e.text;
    l.time = tod_clock(e.tod);
    l.earlier = true;
    const std::string_view with = e.kind == "NpcSaid" ? e.subject : e.object;  // "persona:<id>", as name() read it
    out.emplace_back(std::move(l), std::string(with.substr(with.find(':') + 1)));
  }
  return out;
}

augur::EndReason augur_reason(EndReason r) noexcept {
  switch (r) {
    case EndReason::Travel:
      return augur::EndReason::Travel;
    case EndReason::Death:
      return augur::EndReason::Death;
    case EndReason::Dormant:
      return augur::EndReason::Dormant;
    case EndReason::Idle:
      return augur::EndReason::Timeout;
    default:
      return augur::EndReason::Player;
  }
}

}  // namespace

// MEM §1.1, §1.2: each commit's event, its audience resolved and frozen by Augur as it stands (speech 16 m from the
// speaker: direct for the one spoken to, overheard by others; a conversation's end the persona only), and dispatched
// after Augur's own. A later page grows its NpcSaid, whose audience was frozen with its first.
void Core::speech_events(const std::vector<Commit>& commits, Mono at, Outputs& out) {
  if (commits.empty()) return;
  augur::EventBatch batch;
  // A loading screen that cuts a talk short hides the player: the talk ends where, and when, they last stood.
  const augur::PlayerTrack& seen = augur_.world().player();
  const proto::Player* pl = last_ && last_->player ? &*last_->player : seen.ever ? &seen.p : nullptr;
  const KnowledgeView* known = content_loaded_ ? &known_ : nullptr;
  const proto::Pt pt_now = play_at(last_.get(), seen);
  for (const Commit& c : commits) {
    if (c.kind == Commit::Kind::NpcPage || c.kind == Commit::Kind::CutOff) {
      store_.commit(c, nullptr, directory_, known, pt_now);
      continue;
    }
    const auto idx = directory_.find(c.persona);
    if (!idx) continue;
    const augur::ActorRef partner = persona_ref(augur_, *idx);
    augur::Event ev;
    ev.id = augur_.next_id();
    ev.t_mono_ms = at;
    ev.t_play_ms = pl != nullptr ? pl->play_time_ms : 0;
    ev.journey = pl != nullptr ? pl->ng_lvl : 0;
    if (pl != nullptr) ev.place.block = pl->block;
    if (last_ && last_->place) {
      ev.place.place_id = last_->place->place_id;
      ev.place.region = last_->place->region;
    }
    ev.source = augur::SourceId::Pipeline;
    const augur::PersonaId persona{static_cast<std::uint32_t>(*idx)};
    const auto conv = static_cast<augur::ConvId>(c.conv);
    switch (c.kind) {
      case Commit::Kind::Started:
        ev.kind = augur::ConversationStarted{
            persona, conv,
            c.opened_by ? augur::Opener{augur::Opener::Kind::Npc, *c.opened_by} : augur::Opener{}};
        ev.event_class = augur::Class::T;
        ev.subject = partner;
        ev.radius = augur::Radius::None;
        break;
      case Commit::Kind::PlayerSaid:
        ev.kind = augur::PlayerSaid{partner, std::make_shared<const std::string>(c.text), conv,
                                    augur::InputSource::Typed};
        ev.event_class = augur::Class::P;
        ev.subject = augur::ActorRef::player();
        ev.object = partner;
        ev.radius = augur::Radius::Speech;
        break;
      case Commit::Kind::NpcSaid: {
        augur::NpcSaid e;
        e.speaker = partner;
        e.to = augur::ActorRef::player();
        e.text = std::make_shared<const std::string>(c.text);
        e.conv = conv;
        e.pages = 1;
        ev.kind = std::move(e);
        ev.event_class = augur::Class::P;
        ev.subject = partner;
        ev.object = augur::ActorRef::player();
        ev.radius = augur::Radius::Speech;
        break;
      }
      case Commit::Kind::Ended:
        ev.kind = augur::ConversationEnded{persona, conv, augur_reason(c.reason), c.player_lines, c.committed, {}};
        ev.event_class = augur::Class::P;
        ev.subject = partner;
        ev.radius = augur::Radius::Subject;
        break;
      case Commit::Kind::NpcPage:
      case Commit::Kind::CutOff:
        continue;
    }
    augur_.resolve_audience(ev, view_);
    store_.commit(c, c.kind == Commit::Kind::Started ? nullptr : &ev, directory_, known, pt_now,
                  last_ ? last_->clock : std::nullopt);
    batch.push_back(std::move(ev));
  }
  if (!batch.empty()) bus_.run(std::move(batch), at, augur_, view_, out.events);
}

// C8's answers (store_path.hpp): the world goes on once the open answered, whichever way, and the store's toasts.
void Core::on_store(const proto::DbResult& r, Mono now, Outputs& out) {
  if (pools_.on_result(r, now)) return;  // the pools' own sequence numbers (pool_path.hpp)
  StorePath::Effect e = store_.on_result(r);
  if (e.ready && state_.phase == Phase::Playthrough) enter(Phase::InWorld, now, out);
  for (StoreNotice& n : e.notices) conversation_.notice(n.cls, n.level, std::move(n.text), now);
  if (e.forgot && !e.forgot->item.empty()) {
    ++memory_changes_;
    out.forgot.push_back(Outputs::Forgot{e.forgot->ask, e.forgot->journey, std::move(e.forgot->persona),
                                         e.forgot->done   ? Outputs::Forgot::End::Done
                                         : e.forgot->gone ? Outputs::Forgot::End::Gone
                                                          : Outputs::Forgot::End::Failed,
                                         std::move(e.forgot->item)});
  } else if (e.forgot) {
    if (!e.forgot->done) {
      forgot_.erase(e.forgot->persona);
      ++forgets_;  // the pages read it all again: it is still there
    }
    out.forgot.push_back(Outputs::Forgot{e.forgot->ask, e.forgot->journey, std::move(e.forgot->persona),
                                         e.forgot->done ? Outputs::Forgot::End::Done : Outputs::Forgot::End::Failed});
  }
  if (e.recent_lines && content_loaded_) {
    conversation_.seed_history(
        earlier_lines(*e.recent_lines, directory_, [this](std::size_t persona) { return shown_name(persona); }));
  }
  if (e.job_input || e.lived_input) {
    const bool ran = contain(Part::Memories, now, out, [&] {
      if (e.job_input) on_job_input(*e.job_input, now, out);
      if (e.lived_input) on_lived_input(*e.lived_input, e.lived_persona, now, out);
    });
    if (!ran) let_go_memories(now, out);
  }
  if (store_.mode() != StorePath::Mode::Open) memory_run_.reset();  // memory off, or a choice: the job waits
}

// ---- The memory job (memory_job.hpp; MEM §3.2, §3.6, §3.7) ----

// The memory being written is let go after an exception (R8), its call cancelled. Its job is put off, or parked at its
// sixth attempt, as after a failure of its answer: the next start tries it again.
void Core::let_go_memories(Mono at, Outputs& out) {
  if (!memory_run_) return;
  const MemoryRun run = std::move(*memory_run_);
  memory_run_.reset();
  if (run.request) out.cancels.push_back(*run.request);
  store_.drop_inputs();
  if (run.lived) {
    lived_due_.erase(run.job.persona);
    return;
  }
  proto::MemoryJob job = run.job;
  ++job.attempts;
  job.state = job.attempts >= 6 ? proto::JobState::Parked : proto::JobState::Deferred;
  job.last_error = "internal";
  store_.save_job(job);
  store_.pump(at, out.db);
}

std::string Core::content_name(std::string_view persona) const {
  const auto i = directory_.find(persona);
  return i ? record_name(*i) : std::string();
}

const std::string& Core::record_name(std::size_t persona) const {
  return directory_.persona(persona).name_at(persona_stage(persona));
}

// MEM §2.5: slew:<boss> holds when the boss's flag holds and the persona knows the world stage of that boss; the
// Great Runes are not read in v0.3, so great_runes>=n never holds yet.
bool Core::claim_holds(std::size_t persona, std::string_view key) const {
  if (key.rfind("slew:", 0) != 0 || persona >= known_.personas.size()) return false;
  const std::string boss(key.substr(5));
  if (knowledge_.eval("boss('" + boss + "')", flags_, known_.world) != Tri::T) return false;
  for (const Known& k : known_.personas[persona].known) {
    for (const WorldStage& w : knowledge_.stages()) {
      if (k.item == "w:" + w.id && w.boss == boss) return true;
    }
  }
  return false;
}

// MEM §3.2: one job at a time, oldest first, on 10 s of calm in a world whose gate is open, with no fight, no rollback
// choice and memory on. The core knows no provider's kind yet, so a cloud's rules hold: a job in flight when the calm
// ends is let finish.
void Core::run_memory(Mono at, Outputs& out) {
  const bool calm = state_.phase == Phase::InWorld && out.ai_allowed && !state_.ai_paused &&
                    store_.mode() == StorePath::Mode::Open && !fighting() &&
                    !(last_ && !last_->boss.bars.empty());
  if (!calm) {
    calm_since_.reset();
  } else if (!calm_since_) {
    calm_since_ = at;
  }
  // A blow is no fight while nobody is hostile, and no calm either: what follows it belongs to the same memory.
  if (const std::optional<augur::Mono>& blow = augur_.world().last_combat_signal(); calm_since_ && blow) {
    calm_since_ = std::max(*calm_since_, *blow);
  }
  // A lived record that waits to be asked for once more gives way to a talk's own memory: it is due still, and its quiet
  // moment comes again.
  if (memory_run_ && memory_run_->lived && memory_run_->retry_at && calm_since_ && at >= *calm_since_ + 10000 &&
      !store_.runnable().empty()) {
    memory_run_.reset();
  }
  if (memory_run_) {
    if (memory_run_->retry_at && at >= *memory_run_->retry_at && calm) send_memory(at, out);
    return;
  }
  if (!calm_since_ || at < *calm_since_ + 10000) return;
  const std::vector<proto::MemoryJob> ready = store_.runnable();
  if (ready.empty()) {
    // MEM §13.2: the lived layer at quiet moments only: no journal job waits, 30 s of calm, no conversation with the
    // NPC open, and at most one update per NPC per 2 h of play.
    if (at < *calm_since_ + 30000) return;
    const std::optional<std::string> partner = conversation_.partner();
    for (const auto& [persona, due] : lived_due_) {
      if (!due.due() || (partner && *partner == persona) || !lived_may(persona)) continue;
      MemoryRun run;
      run.lived = true;
      run.job.persona = persona;
      run.job.kind = proto::JobKind::Lived;
      memory_run_ = std::move(run);
      store_.want_lived_input(persona);
      store_.pump(at, out.db);
      return;
    }
    return;
  }
  MemoryRun run;
  run.job = ready.front();
  run.job.state = proto::JobState::Running;
  store_.save_job(run.job);
  store_.want_job_input(run.job.id);
  memory_run_ = std::move(run);
  store_.pump(at, out.db);
}

bool Core::left_its_place(std::size_t persona) const noexcept {
  if (persona >= known_.personas.size() || !flags_.region) return false;
  const Grounding& g = known_.personas[persona];
  return directory_.persona(persona).may_have_left(g.stage, *flags_.region, g.unread, flags_.beside);
}

bool Core::lived_may(const std::string& persona) const noexcept {
  const auto next = lived_next_.find(persona);
  const proto::Pt pt = play_at(last_.get(), augur_.world().player());
  return next == lived_next_.end() || pt >= next->second;
}

bool Core::lived_waiting() const noexcept {
  return std::ranges::any_of(lived_due_, [this](const auto& d) { return d.second.due() && lived_may(d.first); });
}

void Core::on_job_input(const proto::db::JobInputResult& r, Mono at, Outputs& out) {
  if (!memory_run_ || r.job.id != memory_run_->job.id) return;
  const auto idx = directory_.find(r.job.persona);
  InputCtx ctx;
  if (idx) {
    ctx.persona = &directory_.persona(*idx);
    ctx.stage = *idx < known_.personas.size() ? known_.personas[*idx].stage : 0;
    ctx.left_its_place = left_its_place(*idx);
  }
  if (const auto f = store_.facts().find(r.job.persona); f != store_.facts().end()) ctx.facts = &f->second;
  for (const auto& [item, certainty] : store_.job_news(r.job.persona)) {
    const std::string sh = knowledge_.short_of(item);
    const char* word = certainty == "fact" ? "knew" : certainty == "belief" ? "believed" : "heard";
    if (!sh.empty()) ctx.new_world.push_back(std::string("(") + word + ") " + sh);
  }
  ctx.knowledge = &knowledge_;
  // The evidence's keys (O202): an event's from who is in it, where it was and a fight's bars; a shown line's by its
  // ref. The persona whose memory it is is no key of its own.
  ctx.event_keys = [this, self = r.job.persona](const proto::StoredEvent& e) {
    return knowledge_.event_keys(self, e.subject, e.object, e.region, stored_bars(e.payload));
  };
  ctx.context_keys = [this](std::string_view persona, std::string_view ref) {
    return knowledge_.context_keys(persona, ref);
  };
  ctx.now = play_at(last_.get(), augur_.world().player());
  // The others by what the keeper calls them, or what it sees of them (Lore's e461).
  if (const auto keeper = directory_.find(r.job.persona)) ctx.name_of = names_for(*keeper);
  ctx.meaning = meaning_ ? &*meaning_ : nullptr;
  memory_run_->input = assemble_input(r, ctx);
  if (ByHand hand = store_.by_hand(r.job.persona); !hand.stays.empty()) memory_run_->input->by_hand = std::move(hand);
  send_memory(at, out);
}

// NPC §9.5: the bark pools' job at a calm moment, 60 s without a combat signal and no boss bars, the AI allowed and not
// paused. Unlike the memory job's calm it needs no journey: the pools are every journey's.
void Core::run_pools(Mono at, Outputs& out) {
  // NPC §9.5: never while a conversation is open on a local model, which serves the reply alone; a batch running
  // then gives way. So does it for a line somebody means to say of their own accord, and for a call-out's answer: a
  // greeting that waits behind a batch comes when the Tarnished has walked past (WHY§1841).
  const bool local_talk = net_.dialogue_local && (conversation_.state() != proto::ConvState::Closed ||
                                                  barks_.own().busy() || callout_.busy() || question_.busy());
  if (local_talk) pools_.yield(out.cancels);
  const bool allowed = out.ai_allowed && !state_.ai_paused;
  const bool fight = fighting() || (last_ && !last_->boss.bars.empty());
  const bool calm = state_.phase == Phase::InWorld && allowed && !fight && !local_talk;
  if (!calm) {
    pool_calm_since_.reset();
  } else if (!pool_calm_since_) {
    pool_calm_since_ = at;
  }
  // "Write lines now"'s rest (PAGES §4.6.2: at rest or at the title only): the title screen, or the calm in the world
  // without its minute's hold.
  const bool rest = allowed && !local_talk && (state_.phase == Phase::Title || calm);
  PoolJobInput in = pool_input(pool_calm_since_ && at >= *pool_calm_since_ + kPoolCalmMs);
  in.rest = rest;
  pools_.step(at, in, out.requests);
  pools_.pump(out.db);
  pools_.notes(out.calls);  // after the conversation's, which the step set first
  // The Combat lines card's state, the first that holds (proto::PoolState's order).
  using S = proto::PoolState;
  const std::uint32_t max_jobs = behaviour_.pools.max_jobs_per_session;
  if (!pools_.attached()) {
    pool_state_ = pools_.off() ? S::Unavailable : S::Closed;
  } else if (pools_.off()) {
    pool_state_ = S::Unavailable;
  } else if (max_jobs == 0 && !pools_.prebaking()) {
    pool_state_ = S::Off;
  } else if (!pools_.running().empty()) {
    pool_state_ = S::Preparing;
  } else if (state_.ai_paused) {
    pool_state_ = S::Paused;
  } else if (!out.ai_allowed) {
    pool_state_ = S::Held;
  } else if (local_talk) {
    pool_state_ = S::Talk;
  } else if (state_.phase == Phase::InWorld && fight) {
    pool_state_ = S::Fight;
  } else if (pools_.prebaking()) {
    pool_state_ = S::Prebake;
  } else if (!pools_.wanted(at, in)) {
    pool_state_ = S::Ready;
  } else if (pools_.jobs() >= max_jobs) {
    pool_state_ = S::Spent;
  } else if (state_.phase != Phase::InWorld) {
    pool_state_ = S::Away;
  } else {
    pool_state_ = S::Calming;
  }
}

proto::PoolsView Core::pools_view() const {
  proto::PoolsView v;
  v.state = pool_state_;
  v.prebake = pools_.prebaking();
  v.jobs = pools_.jobs();
  v.prebake_jobs = pools_.prebake_jobs();
  v.max_jobs = behaviour_.pools.max_jobs_per_session;
  v.filled = pools_.filled();
  v.failed = pools_.failed();
  if (!content_loaded_) return v;
  const std::string running = pools_.running();
  const auto add = [&](const Card& c, std::string label) {
    const std::string prefix = c.id + "@" + c.hash + "/";
    if (!running.empty() && running.starts_with(prefix)) v.preparing = label;
    proto::PoolCardRow row;
    row.label = std::move(label);
    row.met = pools_.met(c.id, c.hash);
    std::tie(row.moments, row.lines) = pools_.cache().counts(prefix);
    v.cards.push_back(std::move(row));
  };
  for (const Card& c : identity_.cards().cards) {
    if (c.may_speak()) add(c, c.label_fallback);
  }
  // Then each named character who fights, by the name their lines wear, once read this session and met on this journey:
  // whom the Tarnished has not met is told by no name here (PAGES SP4), nor by the sentence.
  for (std::size_t i = 0; i < directory_.size(); ++i) {
    const Card* c = identity_.persona_card(i);
    if (c == nullptr || !pools_.met(c->id, c->hash)) continue;
    const auto f = store_.facts().find(directory_.persona(i).id);
    if (f != store_.facts().end() && find_fact(f->second, fact::kFirstMetPt) != nullptr) add(*c, shown_name(i));
  }
  return v;
}

PoolJobInput Core::pool_input(bool calm) {
  PoolJobInput in;
  if (!content_loaded_ || !pool_lint_) return in;
  in.cards = pool_cards_;
  in.personas = &directory_;
  in.triggers = &triggers_;
  in.prompts = pool_prompts_;
  in.words = &identity_.cards().words;
  in.lexicon = &pool_lint_->lexicon();
  in.sanitizer = &conversation_.parts().sanitizer;
  pool_names_.clear();
  if (current_ && !current_->name.view().empty()) pool_names_.emplace_back(current_->name.view());
  in.player_names = pool_names_;
  in.idle_ctx = pool_idle_ctx_;
  in.max_jobs = behaviour_.pools.max_jobs_per_session;
  in.calm = calm;
  in.light = behaviour_.features.light_check ? light_.get() : nullptr;  // O224
  in.safety = behaviour_.safety;
  return in;
}

// The keys a memory or lived job's reply is checked against (O224): the persona's, less those its prompt holds a form
// of outside the Tarnished's talk lines; none while features.light_check is off.
std::shared_ptr<const LightKeys> Core::memory_light(std::string_view persona,
                                                    std::span<const proto::Message> messages) const {
  if (!behaviour_.features.light_check || !light_) return nullptr;
  return light_for(*light_, persona, messages);
}

void Core::send_memory(Mono at, Outputs& out) {
  MemoryRun& run = *memory_run_;
  run.retry_at.reset();
  if (run.lived) {
    if (!run.lived_input) return;
    auto messages = lived_messages(memory_prompts_, *run.lived_input, retry_reminder(run.failure));
    if (!messages) {
      lived_due_.erase(run.job.persona);
      memory_run_.reset();
      return;
    }
    run.light = memory_light(run.job.persona, *messages);
    proto::ChatRequest c;
    c.slot = std::string(proto::kMemory);
    c.purpose = proto::Purpose::Background;
    c.messages = std::move(*messages);
    c.json_schema = lived_schema();
    run.request = next_memory_id_++;
    out.requests.push_back(proto::LlmRequest::chat(*run.request, std::move(c)));
    return;
  }
  if (!run.input) return;
  auto messages = memory_messages(memory_prompts_, *run.input, retry_reminder(run.failure));
  if (!messages) {  // the pack's prompts are broken: a defect, the job waits for the next session
    run.job.state = proto::JobState::Deferred;
    run.job.last_error = "prompt";
    store_.save_job(run.job);
    memory_run_.reset();
    return;
  }
  run.light = memory_light(run.job.persona, *messages);
  proto::ChatRequest c;
  c.slot = std::string(proto::kMemory);
  c.purpose = proto::Purpose::Background;
  c.messages = std::move(*messages);
  c.json_schema = memory_schema();
  run.request = next_memory_id_++;
  out.requests.push_back(proto::LlmRequest::chat(*run.request, std::move(c)));
  (void)at;
}

// What no text of a model's may bring into a memory (MEM §3.6 step 3, §13.5 step 1): a banned or safety word, and the
// catalogue's aliases.
void Core::memory_hygiene(std::function<bool(std::string_view)>& banned, std::vector<std::string>& aliases) const {
  if (builtin_ && builtin_->lint.current) {
    const SpeechLint* lint = builtin_->lint.current.get();
    banned = [lint](std::string_view s) { return holds_banned_word(lint->lexicon(), s); };
  }
  for (const CatalogueFlag& f : knowledge_.catalogue().flags) aliases.push_back(f.alias);
}

void Core::on_memory_event(const proto::LlmEvent& e, Mono at, Outputs& out) {
  if (!memory_run_ || !memory_run_->request || e.id != *memory_run_->request || e.kind != proto::EventKind::Ended) {
    return;
  }
  MemoryRun& run = *memory_run_;
  run.request.reset();
  const proto::ChatResult result = e.chat.value_or(proto::ChatResult{});
  if (run.lived) {
    on_lived_reply(result, e.id, at, out);
    return;
  }
  const auto idx = directory_.find(run.job.persona);
  ValidateCtx vctx;
  vctx.character = current_ ? std::string(current_->name.view()) : std::string();
  memory_hygiene(vctx.banned, vctx.aliases);
  vctx.proved = [this, idx](std::string_view key) { return idx && claim_holds(*idx, key); };
  vctx.now = play_at(last_.get(), augur_.world().player());
  vctx.light = run.light.get();
  proto::Expected<Validated, JobFailure> v = proto::Unexpected{failure_of(result.error)};
  if (result.error == proto::ErrorClass::None && run.input) {
    v = validate_reply(result.text, result.finish_reason, *run.input, vctx);
  }
  if (v) {
    for (std::string& ids : v->light) {  // O224: each catch on the memory call's row, by its keys' short ids alone
      out.calls.push_back(
          CallNote{CallNote::What::Light, e.id, 0, 0, proto::to_string(proto::LightEnd::Dropped), {}, std::move(ids)});
    }
    proto::JournalVersion jv;
    jv.journey = store_.journey();
    jv.persona = run.job.persona;
    jv.version = v->journal.version;
    jv.as_of_pt = v->journal.as_of_pt;
    jv.from_event_id = run.input->journal ? run.input->journal->upto_event : 0;
    jv.upto_event_id = v->journal.upto_event;
    jv.conv_id = run.input->conv;
    jv.summary = v->journal.summary;
    jv.keepsakes = keepsakes_json(v->journal.keepsakes);
    jv.next_keepsake = v->next_keepsake;
    jv.disposition = v->journal.disposition;
    jv.told_name = v->journal.told_name;
    jv.told_name_verified = v->journal.told_name_verified;
    jv.told_name_heard = v->journal.told_name_heard;
    if (!v->journal.feeling.empty()) jv.feeling = v->journal.feeling;
    jv.model_fp = result.model.empty() ? std::string("-") : result.model;
    jv.prompt_hash = "memory-v1";
    jv.persona_hash = idx && !directory_.persona(*idx).hash.empty() ? directory_.persona(*idx).hash : std::string("-");
    jv.job_id = run.job.id;
    count_journal_change(lived_due_[run.job.persona], run.input->journal, v->journal);  // MEM §13.2's due count
    store_.commit_journal(proto::db::CommitJournal{std::move(jv), run.job.id, std::move(v->verified),
                                                   keepsakes_json(v->beyond), std::move(v->over)});
    memory_run_.reset();
    store_.pump(at, out.db);
    return;
  }
  // MEM §3.7: two retries in a run, at +5 s and +30 s, each with its reminder; then deferred, parked after 6 attempts.
  run.failure = v.error();
  ++run.job.attempts;
  if (run.tries < 2) {
    run.retry_at = at + (run.tries == 0 ? 5000 : 30000);
    ++run.tries;
    return;
  }
  run.job.state = run.job.attempts >= 6 ? proto::JobState::Parked : proto::JobState::Deferred;
  run.job.last_error = to_string(run.failure);
  store_.save_job(run.job);
  memory_run_.reset();
  store_.pump(at, out.db);
}

void Core::enter(Phase to, Mono at, Outputs& out) {
  if (state_.phase == to) return;
  const Phase from = state_.phase;
  out.changes.push_back(
      Change{Change::What::Phase, static_cast<std::uint8_t>(from), static_cast<std::uint8_t>(to), at});
  state_.phase = to;
  // Leaving a world: nothing stays tracked (§9: InWorld → Loading, → Title).
  if (from == Phase::InWorld) track_none(out);
  // The playthrough's frame is gone with it. Straight out of the world a talk may still be open: step() ends it first, by
  // the stages it was held at, and forgets then.
  if (to == Phase::Title && from != Phase::InWorld) forget_flags();
}

void Core::set_level(Level to, Mono at, Outputs& out) {
  if (state_.level == to || state_.level == Level::L1) return;  // L1 is for the session
  out.changes.push_back(
      Change{Change::What::Level, static_cast<std::uint8_t>(state_.level), static_cast<std::uint8_t>(to), at});
  state_.level = to;
}

void Core::raise_banner(BannerReason r, Mono at, Outputs& out) {
  if (!state_.banner) {
    state_.banner = r;
    out.changes.push_back(Change{Change::What::Banner, 0, static_cast<std::uint8_t>(r), at});
  }
  set_level(Level::L1, at, out);
}

void Core::track_none(Outputs& out) {
  if (tracked_none_sent_) return;
  tracked_none_sent_ = true;
  tracked_ = proto::GameCommand::SetTracked{};
  out.game.push_back(proto::GameCommand{proto::GameCommand::SetTracked{}});
}

// The render feed's heads (ARCH §7.4): the one whose list stands beside them, and with Floating Text on (O257) whom the Tarnished talks with, from the talk's
// opening, so that their head is known before their first page; the page's speaker; and the speakers of the lines in the
// model a label may show (surface Label); each once, at most eight, the oldest line's first; a SetTracked whenever they
// change, and SetTracked{} once none is left. With it off, no page has a body and nobody is read each frame.
void Core::track_barks(Outputs& out) {
  proto::GameCommand::SetTracked want;
  if (out.ui.page && (!behaviour_.features.labels || companion_of(out.ui.page->body))) out.ui.page->body = {};
  const auto add = [&](proto::ChrHandle h) {
    if (h.raw == 0 || std::find(want.handles.begin(), want.handles.end(), h) != want.handles.end()) return;
    (void)want.handles.try_push_back(h);
  };
  if (behaviour_.features.labels && state_.phase == Phase::InWorld) add(conversation_.body());
  if (out.ui.person) {  // the screen beside them stands by the feed, labels or none, and behind the Tarnished
    add(out.ui.person->body);
    want.figure = true;
  }
  if (out.ui.page && out.ui.page->surface == proto::Surface::LowerThird) add(out.ui.page->body);
  for (const proto::BarkView& v : out.ui.barks) {
    if (v.surface != proto::BarkSurface::Label) continue;
    if (std::find(want.handles.begin(), want.handles.end(), v.speaker) != want.handles.end()) continue;
    if (!want.handles.try_push_back(v.speaker)) break;
  }
  if (want == tracked_) return;
  tracked_ = want;
  if (want.handles.size() == 0) tracked_none_sent_ = true;
  out.game.push_back(proto::GameCommand{std::move(want)});
}

void Core::on_lifecycle(const proto::Lifecycle& l, Mono now, Outputs& out) {
  if (const auto* ready = std::get_if<proto::Lifecycle::DataReady>(&l.payload)) {
    caps_ = ready->caps;
    if (state_.phase == Phase::Gate) enter(Phase::Ready, now, out);
    if (state_.level == Level::Starting) set_level(Level::L2, now, out);
  } else if (const auto* p = std::get_if<proto::Lifecycle::PlaythroughReady>(&l.payload)) {
    pending_ = PlaythroughId{p->slot, p->name, p->archetype, p->keepsake};
    // Whom the playthrough under way has already: told again as each world begins.
    const bool under_way = state_.phase == Phase::InWorld || state_.phase == Phase::Playthrough;
    if (under_way && current_ == pending_) pending_.reset();
  } else if (const auto* t = std::get_if<proto::Lifecycle::GroupTripped>(&l.payload)) {
    if (!proto::structural(t->group)) {
      optional_tripped_ = true;  // an optional group: L3 at most
      return;
    }
    if (t->group == proto::Group::Session) {
      if (gate_.session_failed_now()) {
        out.changes.push_back(
            Change{Change::What::GateClosed, static_cast<std::uint8_t>(Unclean::SessionFailed), 0, now});
        track_none(out);
      }
      state_.gate_open = false;
      state_.gate_why = Unclean::SessionFailed;
      raise_banner(BannerReason::SessionFailed, now, out);
    } else {
      raise_banner(BannerReason::TaskTripped, now, out);
    }
  }
}

void Core::on_banner(const BootBanner& b, Mono now, Outputs& out) {
  banner_detail_ = b.detail;
  enter(Phase::Banner, now, out);
  raise_banner(b.reason, now, out);
}

bool Core::ready_for_playthrough(const proto::WorldSnapshot& s) const noexcept {
  return s.life.main_player && s.life.screen == proto::Screen::InGame && s.player.has_value() &&
         structural_phase_b(s.health) && s.player->save_slot <= 9 && pending_.has_value() && !pending_->name.empty() &&
         pending_->slot == s.player->save_slot && play_rising_;
}

void Core::start_playthrough(const proto::WorldSnapshot& s, Outputs& out) {
  current_ = pending_;
  pending_.reset();
  ++state_.playthroughs;
  forget_flags();  // MEM §6.6: every alias Unknown until this playthrough's first frame
  std::fill(shown_by_.begin(), shown_by_.end(), ShownBy{});  // another life's sightings name no one in this one (SP3)
  meet_.clear();
  steps_.clear();
  rose_.clear();
  was_clear_.clear();
  visits_.clear();
  world_was_.clear();
  met_named_ = 0;
  game_talk_ = {};
  rows_.reset();
  taken_.clear();
  conversation_.start_playthrough();
  // Another life goes by its own play time, and nothing recorded by the last one's is of it.
  barks_.start_playthrough();
  if (record_of_ != current_) {
    log_.forget({});
    speak_seen_.clear();
    forgot_.clear();
    drop_memory_run({}, out);
    record_of_ = current_;
  }
  enter(Phase::Playthrough, s.mono_ms, out);
  // ARCH §9: the key, then Open; the world waits for the answer. Without a store (none attached, or memory off) there
  // is no file to open, and the world follows at once.
  if (store_.available() && current_) {
    const std::uint8_t gift = current_->keepsake;
    store_.open(playthrough_key(store_.account(), current_->slot, current_->name.view(), current_->archetype, gift),
                static_cast<proto::Pt>(s.player->play_time_ms), static_cast<std::uint16_t>(s.player->ng_lvl + 1),
                s.mono_ms);
    return;
  }
  store_.close();
  if (no_account_ && !no_account_told_ && behaviour_.features.memory) {
    no_account_told_ = true;
    conversation_.notice(ToastClass::Degraded, proto::ToastLevel::Warning, std::string(kNoAccount), s.mono_ms);
  }
  enter(Phase::InWorld, s.mono_ms, out);
}

std::vector<MemoryTrouble> Core::memory_troubles() const {
  std::vector<MemoryTrouble> out = store_.troubles();
  const Phase now = state_.phase;
  if (now != Phase::Playthrough && now != Phase::InWorld && now != Phase::Loading) return out;
  if (!behaviour_.features.memory) return out;
  if (no_account_ && !store_.available()) {
    out.push_back(MemoryTrouble{std::string(kNoAccount),
                                "Conversations still work, but nothing said is kept. EldenNet keeps memories by the "
                                "game's own save folder: once the game has saved, start it again.",
                                true});
  }
  if (now != Phase::Playthrough && store_.available() && store_.mode() == StorePath::Mode::Off) {
    out.push_back(MemoryTrouble{std::string(kMemoryNextLoad),
                                "This character was loaded before its memory could be. Conversations still work, but "
                                "nothing said until then is kept.",
                                true});
  }
  if (backlog_.behind) {
    out.push_back(MemoryTrouble{std::string(kMemoryBehind), "The PC is very busy; it passes on its own.", false});
  }
  return out;
}

void Core::on_gate(bool changed, Mono at, Outputs& out) {
  if (changed) {
    if (gate_.open()) {
      out.changes.push_back(Change{Change::What::GateOpened, 0, 0, at});
    } else {
      out.changes.push_back(Change{Change::What::GateClosed, static_cast<std::uint8_t>(gate_.why()), 0, at});
      track_none(out);  // §5.2: the render feed stops
    }
  }
  state_.gate_open = gate_.open();
  state_.gate_why = gate_.why();
}

void Core::on_silence(Mono now, Outputs& out) { on_gate(gate_.silence(now), now, out); }

void Core::on_snapshot(const proto::WorldSnapshot& s, Outputs& out) {
  ++state_.snapshots;
  const Mono at = s.mono_ms;
  on_silence(at, out);
  on_gate(gate_.step(s), at, out);

  // What C2 would have said, rebuilt from the snapshot when its message was lost: a structural trip, a later
  // anti-cheat hit (§5.3: the gate stays false for the rest of the session, with the banner).
  if (s.health.of(proto::Group::Session).state == proto::GroupState::Tripped) {
    raise_banner(BannerReason::SessionFailed, at, out);
  } else if (s.health.of(proto::Group::World).state == proto::GroupState::Tripped ||
             s.health.of(proto::Group::Player).state == proto::GroupState::Tripped) {
    raise_banner(BannerReason::TaskTripped, at, out);
  }
  if (s.session.anticheat) raise_banner(BannerReason::AntiCheat, at, out);
  for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
    if (!proto::structural(static_cast<proto::Group>(g)) && s.health.groups[g].state == proto::GroupState::Tripped) {
      optional_tripped_ = true;
    }
  }

  // The playthrough's own clocks: play time rising over two snapshots, and the load counter held over two.
  if (s.player) {
    play_rising_ = prev_play_ms_ && *prev_play_ms_ > 0 && s.player->play_time_ms > *prev_play_ms_;
    prev_play_ms_ = s.player->play_time_ms;
  } else {
    play_rising_ = false;
    prev_play_ms_.reset();
  }
  const bool in_world_now = s.life.main_player && s.life.screen == proto::Screen::InGame;
  const bool counter_changed = s.life.load_counter && prev_counter_ && *s.life.load_counter != *prev_counter_;
  if (in_world_now) {
    stable_ = static_cast<std::uint8_t>(
        (prev_in_world_ && s.life.load_counter == prev_counter_) ? (stable_ < 2 ? stable_ + 1 : 2) : 1);
  } else {
    stable_ = 0;
  }
  prev_counter_ = s.life.load_counter;
  prev_in_world_ = in_world_now;
  // A world shown, by the screen or by the player's body in it, that EldenNet can't talk in yet.
  const bool shown = s.life.screen == proto::Screen::InGame ||
                     (s.life.main_player && s.life.screen == proto::Screen::Unknown);
  // Neither read whole nor open: a gate that readings lost keep shut is a wait like any other (Quarry's find), but one
  // that others, a co-op mod or the anti-cheat shut has its own word.
  const auto held_up = [&] {
    if (gate_.open()) return false;
    const Unclean why = gate_.why();
    return why == Unclean::None || why == Unclean::Gap || why == Unclean::Unread || why == Unclean::Loading;
  };
  if (!shown || (state_.phase == Phase::InWorld && talk_groups_ok(s.health) && !held_up())) {
    shown_since_.reset();
  } else if (!shown_since_) {
    shown_since_ = at;
  }
  state_.waits_long = shown_since_ && at >= *shown_since_ && at - *shown_since_ >= kWaitsLongMs;
  caps_ = caps_of(s.health);  // a group passes its test when the game has made its objects, some only for a loaded save

  const bool at_title = !s.life.main_player && s.life.screen == proto::Screen::Title;
  switch (state_.phase) {
    case Phase::Banner:
      return;
    case Phase::Gate:
      // DataReady lost (C2 overflowed): the task ticks and phase A passed if the structural groups are Ok.
      if (!structural_ok(s.health)) return;
      enter(Phase::Ready, at, out);
      if (state_.level == Level::Starting) set_level(Level::L2, at, out);
      [[fallthrough]];
    case Phase::Ready:
      if (s.life.main_player) {
        if (ready_for_playthrough(s)) start_playthrough(s, out);  // a very late load (§3.3)
      } else if (at_title) {
        enter(Phase::Title, at, out);
      } else if (s.life.screen == proto::Screen::Loading) {
        enter(Phase::Loading, at, out);  // loaded during a loading screen (§3.3)
      }
      return;
    case Phase::Title:
      if (s.life.main_player && ready_for_playthrough(s)) start_playthrough(s, out);
      return;
    case Phase::Playthrough:
      if (!store_.waiting_open()) enter(Phase::InWorld, at, out);  // the store's open answered, or there is none
      return;
    case Phase::InWorld:
      if (at_title) {
        enter(Phase::Title, at, out);
        current_.reset();  // step() closes the playthrough's file, once the talk this cut short has ended in it
      } else if (!s.life.main_player || counter_changed ||
                 (s.life.screen != proto::Screen::InGame && s.life.screen != proto::Screen::Unknown) ||
                 (pending_ && current_ && *pending_ != *current_)) {
        // The last of them: the reader named another character than it had at first. A screen that can't be read, or
        // that the layout has no word for, is no leaving while the player's body is there and nothing has loaded.
        enter(Phase::Loading, at, out);
      }
      return;
    case Phase::Loading:
      if (at_title) {
        enter(Phase::Title, at, out);
        current_.reset();
        store_.close();  // ARCH §9: flush and close the playthrough's file
        return;
      }
      if (!in_world_now || stable_ < 2) return;
      if (!current_ || (pending_ && *pending_ != *current_)) {
        if (ready_for_playthrough(s)) start_playthrough(s, out);  // another character, or the first one
        return;
      }
      if (pending_ ||
          (s.player && s.player->save_slot == current_->slot && s.player->archetype == current_->archetype)) {
        pending_.reset();
        enter(Phase::InWorld, at, out);
      }
      return;
  }
}

void Core::settle(Mono at, Outputs& out) {
  const bool in_world = state_.phase == Phase::InWorld;
  // The badge: the gate closed in a world for a reason of the session (another player, another world, a lobby), up
  // until the gate opens again; a loading screen alone never raises it (impl).
  if (state_.gate_open) {
    paused_multiplayer_ = false;
  } else if (in_world && state_.gate_why == Unclean::NotSolo) {
    paused_multiplayer_ = true;
  } else if (state_.phase == Phase::Title) {
    paused_multiplayer_ = false;
  }
  const bool badge = in_world && !state_.gate_open && paused_multiplayer_ && state_.level != Level::L1;
  if (badge != state_.badge) {
    out.changes.push_back(Change{Change::What::Badge, state_.badge ? std::uint8_t{1} : std::uint8_t{0},
                                 badge ? std::uint8_t{1} : std::uint8_t{0}, at});
    state_.badge = badge;
  }
  state_.dormant = !(in_world && state_.gate_open);
}

}  // namespace en::core

namespace en::core {

// MEM §13.3: what the NPC's own prompt shows it now: its first-meeting self and road, the lived record, the journal,
// the facts and the feeling in words, and the people (the Tarnished as P1; other NPCs come with their keepsakes, O45).
void Core::on_lived_input(const proto::db::LivedInputResult& r, const std::string& persona, Mono at, Outputs& out) {
  if (!memory_run_ || !memory_run_->lived || memory_run_->job.persona != persona) return;
  const auto idx = directory_.find(persona);
  std::optional<Journal> journal = r.journal ? journal_of(*r.journal) : std::nullopt;
  if (!idx || !journal) {  // nothing to build on yet
    lived_due_.erase(persona);
    memory_run_.reset();
    return;
  }
  const Persona& p = directory_.persona(*idx);
  const std::size_t stage = *idx < known_.personas.size() ? known_.personas[*idx].stage : 0;
  const nlohmann::json rec = p.resolved(stage);
  LivedJobInput in;
  in.persona = persona;
  in.name = p.name_at(stage);
  if (const auto pub = rec.find("public"); pub != rec.end() && pub->is_object()) {
    in.self_text = pub->value("summary", std::string());
  }
  if (const auto priv = rec.find("private"); priv != rec.end() && priv->is_object()) {
    const std::string personality = priv->value("personality", std::string());
    if (!personality.empty()) in.self_text += (in.self_text.empty() ? "" : " ") + personality;
    if (const auto seeks = priv->find("seeks"); seeks != priv->end() && seeks->is_array()) {
      for (const auto& s : *seeks) {
        if (s.is_string()) in.seeks.push_back(s.get<std::string>());
      }
    }
  }
  if (const auto st = rec.find("stage"); st != rec.end() && st->is_object() && !left_its_place(*idx)) {
    in.road = st->value("road", std::string());
  }
  if (r.lived) in.lived = lived_of(*r.lived);
  in.journal = *journal;
  if (const MemoryBundle* bundle = store_.bundle(persona); bundle != nullptr) {
    for (const proto::StoredEvent& e : bundle->prev_tail) {
      if (e.text && !e.text->empty()) in.talk.push_back({e.kind == "PlayerSaid", *e.text});
    }
  }
  proto::PersonaFacts facts;
  facts.persona = persona;
  facts.facts = r.facts;
  BlockNow now;
  now.pt = play_at(last_.get(), augur_.world().player());
  now.past_first_stage = persona_stage(*idx) != 0;
  const TarnishedBlock words = tarnished_block(&facts, &in.journal, now);
  in.facts = words.facts;
  in.feeling_words = words.disposition;
  in.people = lived_people(in.journal, names_for(*idx));
  const std::size_t i = *idx;
  in.proved = [this, i](std::string_view key) { return claim_holds(i, key); };
  memory_run_->lived_input = std::move(in);
  send_memory(at, out);
}

void Core::on_lived_reply(const proto::ChatResult& result, proto::RequestId request, Mono at, Outputs& out) {
  MemoryRun& run = *memory_run_;
  const std::string persona = run.job.persona;
  const proto::Pt pt = play_at(last_.get(), augur_.world().player());
  LivedCheck check;
  check.disposition = run.lived_input ? run.lived_input->journal.disposition : 0;
  check.now = pt;
  check.light = run.light.get();
  memory_hygiene(check.banned, check.aliases);
  proto::Expected<Lived, JobFailure> l = proto::Unexpected{failure_of(result.error)};
  if (result.error == proto::ErrorClass::None && run.lived_input) {
    l = validate_lived(result.text, result.finish_reason, *run.lived_input, check);
  }
  if (l) {
    for (std::string& ids : check.caught) {  // O224: each catch on the lived call's row, by its keys' short ids alone
      out.calls.push_back(CallNote{CallNote::What::Light, request, 0, 0, proto::to_string(proto::LightEnd::Dropped),
                                   {}, std::move(ids)});
    }
    proto::LivedVersion v = lived_version(*l, store_.journey(), persona);
    v.model_fp = result.model.empty() ? std::string("-") : result.model;
    v.prompt_hash = "lived-v1";
    v.persona_hash = "-";
    store_.commit_lived(proto::db::CommitLived{std::move(v), std::nullopt});
    lived_due_.erase(persona);
    lived_attempts_.erase(persona);
    lived_next_[persona] = pt + kLivedEveryMs;
    memory_run_.reset();
    store_.pump(at, out.db);
    return;
  }
  // The slot's 2 retries, then the next quiet moment; parked after 4 attempts until the journal changes again.
  run.failure = l.error();
  if (run.tries < 2) {
    run.retry_at = at + (run.tries == 0 ? 5000 : 30000);
    ++run.tries;
    return;
  }
  if (++lived_attempts_[persona] >= 4) {
    lived_due_.erase(persona);
    lived_attempts_.erase(persona);
  }
  lived_next_[persona] = pt + 600000;
  memory_run_.reset();
}

}  // namespace en::core
