// The core's side of a persona's own lines (own_lines.hpp, speak.hpp; MEM §12.14; NPC §5.9, §7.8; v0.4 slice 4): the
// host that answers quest business, the spoken keys and the prompt; this session's record of what the motive reads
// while the store is not open; and the NpcSaid (P, no conversation) a shown line becomes.
#include <algorithm>
#include <limits>

#include <nlohmann/json.hpp>

#include "en/augur/audience.hpp"  // audience_size
#include "en/core/core.hpp"
#include "en/core/facts.hpp"
#include "en/core/here.hpp"
#include "en/core/lived.hpp"
#include "en/core/speak.hpp"

namespace en::core {

namespace {

// A fact held as a JSON object of play times by key (spoke_pt, stage_pt): one key's time.
std::optional<std::int64_t> pt_in(const proto::PersonaFacts& f, std::string_view fact, std::string_view key) {
  const proto::FactRow* r = find_fact(f, fact);
  if (r == nullptr) return std::nullopt;
  const nlohmann::json j = nlohmann::json::parse(r->value, nullptr, false);
  if (!j.is_object()) return std::nullopt;
  const auto it = j.find(std::string(key));
  if (it == j.end() || !it->is_number_integer()) return std::nullopt;
  return it->get<std::int64_t>();
}

// A flag of the persona's block that may mean it sleeps or lies senseless (`[awareness] sleep_leads`: "+17"; W13): until
// S6 settles what it means, the flag itself decides: read clear, it doesn't say so, and they may speak; set, or not to be
// read, it holds them.
bool may_sleep(const Persona& p, const std::vector<CatalogueFlag>& flags, const FlagState& now) {
  const auto a = p.record.find("awareness");
  if (a == p.record.end() || !a->is_object()) return false;
  const auto leads = a->find("sleep_leads");
  if (leads == a->end() || !leads->is_array()) return false;
  return std::any_of(leads->begin(), leads->end(), [&](const nlohmann::json& lead) {
    const std::string text = lead.is_string() ? lead.get<std::string>() : std::string();
    const auto f = std::find_if(flags.begin(), flags.end(), [&](const CatalogueFlag& c) {
      return c.block == p.id && text == "+" + std::to_string(c.offset);
    });
    if (f == flags.end() || !now.have_frame) return true;
    const auto i = static_cast<std::size_t>(f - flags.begin());
    return i >= now.valid.size() || now.verified[i] == 0 || now.valid[i] == 0 || now.bits[i] != 0;
  });
}

}  // namespace

std::size_t Core::persona_stage(std::size_t persona) const {
  if (persona < turned_.size() && turned_[persona]) return directory_.persona(persona).stages.size() - 1;
  if (persona < known_.personas.size()) return known_.personas[persona].stage;
  if (persona >= directory_.size()) return 0;
  return directory_.active_stage(persona, predicates_, view_.facts);
}

// What holds a persona's own lines at its active stage (bark_world.hpp's StageHold; NPC §5.8, §9.4; DESIGN §8.9).
StageHold Core::stage_hold(std::size_t persona) const {
  if (!content_loaded_ || persona >= directory_.size()) return StageHold::State;
  const Persona& p = directory_.persona(persona);
  const std::size_t stage = persona_stage(persona);
  // No step of the journey read: which stage it stands at isn't known, and the first may be long past.
  const auto on_a_step = [](const PersonaStage& x) { return x.when != "true"; };
  if (!flags_.have_frame && std::any_of(p.stages.begin(), p.stages.end(), on_a_step)) return StageHold::Unread;
  if (p.state_at(stage) != Conscious::Awake) return StageHold::State;
  if (p.chat_at(stage) != ChatMode::Allowed) return StageHold::Chat;
  // O219: not its own lines either, nor where a later stage that can't be read may have it here: what it says unasked is
  // of the stage it is known to be at.
  // A companion with no body stands where its own rule says, and only there.
  const bool by_rule = std::any_of(with_.begin(), with_.end(), [&](augur::PersonaId w) { return w.index == persona; });
  if (!by_rule && flags_.region && p.away_at(stage, *flags_.region, flags_.beside)) return StageHold::Away;
  return may_sleep(p, knowledge_.catalogue().flags, flags_) ? StageHold::SleepLead : StageHold::None;
}

std::optional<Beckon> Core::beckon_of(std::size_t persona) const {
  if (!content_loaded_ || persona >= directory_.size()) return std::nullopt;
  const Persona& p = directory_.persona(persona);
  const std::size_t stage = persona_stage(persona);
  const auto stages = p.record.find("stages");
  if (stage >= p.stages.size() || stages == p.record.end() || !stages->is_array() || stage >= stages->size()) {
    return std::nullopt;
  }
  const nlohmann::json& st = (*stages)[stage];
  BeckonInput in;
  in.have_frame = known_.world.have_frame;
  in.base = stage == 0;
  in.stage = p.stages[stage].id;
  std::string beckon;
  if (const auto b = st.find("beckon"); b != st.end() && b->is_string()) beckon = b->get<std::string>();
  in.beckon = beckon;
  if (const auto t = st.find("talked"); t != st.end() && t->is_string()) {
    in.talked = knowledge_.eval(t->get<std::string>(), flags_, known_.world);  // the stage machine as it is
  }
  in.conscious = p.state_at(stage);  // S8's live reading joins when it passes
  // What was recorded: the store's facts while its file is open (they survive a reload and follow a rollback), else
  // this session's own record.
  if (store_.mode() == StorePath::Mode::Open) {
    if (const auto f = store_.facts().find(p.id); f != store_.facts().end()) {
      in.stage_pt = pt_in(f->second, fact::kStagePt, p.stages[stage].id);
      in.talk_end_pt = fact_number(f->second, fact::kTalkEndedPt);
    }
  } else if (const auto s = speak_seen_.find(p.id); s != speak_seen_.end()) {
    if (const auto t = s->second.stage_pt.find(p.stages[stage].id); t != s->second.stage_pt.end()) {
      in.stage_pt = t->second;
    }
    in.talk_end_pt = s->second.talk_end_pt;
  }
  // The first frame and Forget's time likewise: the file's while it is open (P1; WHY§847), else this session's. A
  // Forget of the whole journey (an empty persona) counts for every persona.
  if (store_.mode() == StorePath::Mode::Open) {
    if (const auto& f = store_.first_frame()) {
      in.frame_pt = f->pt;
      in.frame_at_start = f->at_start;
    }
    in.forgot_pt = store_.forgot_at(p.id);
  } else {
    if (journey_frame_) {
      in.frame_pt = journey_frame_->pt;
      in.frame_at_start = journey_frame_->at_start;
    }
    for (const std::string_view key : {std::string_view(p.id), std::string_view{}}) {
      if (const auto f = forgot_.find(key); f != forgot_.end() && (!in.forgot_pt || f->second > *in.forgot_pt)) {
        in.forgot_pt = f->second;
      }
    }
  }
  return beckons(in);
}

bool Core::wronged(std::size_t persona) const {
  if (store_.mode() != StorePath::Mode::Open || persona >= directory_.size()) return false;
  const Persona& p = directory_.persona(persona);
  const auto f = store_.facts().find(p.id);
  if (f == store_.facts().end()) return false;
  const auto struck = fact_number(f->second, fact::kLastAttackedPt);
  const auto met = fact_number(f->second, fact::kLastMetPt);
  const auto began = stage_since(persona);
  return struck && (!met || *met < *struck) && (!began || *began < *struck);
}

std::optional<PlayMs> Core::spoke_of(std::size_t persona, std::string_view key) const {
  if (!content_loaded_ || persona >= directory_.size()) return std::nullopt;
  const std::string& id = directory_.persona(persona).id;
  if (store_.mode() == StorePath::Mode::Open) {
    const auto f = store_.facts().find(id);
    if (f == store_.facts().end()) return std::nullopt;
    return pt_in(f->second, fact::kSpokePt, key);
  }
  const auto s = speak_seen_.find(id);
  if (s == speak_seen_.end()) return std::nullopt;
  const auto k = s->second.spoke.find(std::string(key));
  if (k == s->second.spoke.end()) return std::nullopt;
  return k->second;
}

std::optional<PlayMs> Core::talked_of(std::size_t persona) const {
  if (!content_loaded_ || persona >= directory_.size() || store_.mode() != StorePath::Mode::Open) return std::nullopt;
  const auto f = store_.facts().find(directory_.persona(persona).id);
  return f != store_.facts().end() ? fact_number(f->second, fact::kLastMetPt) : std::nullopt;
}

std::optional<PlayMs> Core::stage_since(std::size_t persona) const {
  if (!content_loaded_ || persona >= directory_.size()) return std::nullopt;
  const Persona& p = directory_.persona(persona);
  const std::string& stage = p.stages[persona_stage(persona)].id;
  if (store_.mode() == StorePath::Mode::Open) {
    const auto f = store_.facts().find(p.id);
    return f != store_.facts().end() ? pt_in(f->second, fact::kStagePt, stage) : std::nullopt;
  }
  const auto s = speak_seen_.find(p.id);
  if (s == speak_seen_.end()) return std::nullopt;
  const auto t = s->second.stage_pt.find(stage);
  return t != s->second.stage_pt.end() ? std::optional<PlayMs>(t->second) : std::nullopt;
}

// The persona's own prompt (NPC §7.8): blocks 1 to 5b as a reply's, block 6 (a) the last talk's lines, as a new talk's
// first reply has them, block 7 at its stage (no since-line or cue: a greeting's news cue waits), block 8 from the
// store, block 9's scene and "just now" lines, then the task. Block 6 (c), the persona's own recent lines, waits
// for the memory job's "said unasked" notes.
std::optional<RenderedPrompt> Core::own_prompt(std::size_t persona, proto::ChrHandle as, const UnaskedTask& task) const {
  return own_prompt(persona, as, task, nullptr);
}

// A line of the game's own talk in the persona's own words (proposal 0018 §4): what an own line's prompt holds but for
// the knowledge lines, which would only pull the persona off what it is to say.
std::optional<RenderedPrompt> Core::taken_prompt(std::size_t persona, proto::ChrHandle as,
                                                 const TakenTask& task) const {
  return own_prompt(persona, as, UnaskedTask{}, &task);
}

// Whom EldenNet speaks for in the game's own talk: a persona who stands there, may speak and is no foe.
std::optional<TakenPerson> Core::taken_person(proto::ChrHandle who) const {
  if (!last_ || !content_loaded_ || !identity_.loaded()) return std::nullopt;
  const auto c = std::ranges::find(last_->chars, who, &proto::Chr::handle);
  if (c == last_->chars.end() || c->dead || augur_.world().hostile(*c)) return std::nullopt;
  const Resolved r = identity_.resolve_now(*c, {}, view_.build);
  const auto* p = std::get_if<Target::Persona>(&r.target.v);
  if (p == nullptr || p->index >= directory_.size() || !r.may_speak || !lets(p->index, Allow::Dialogue)) {
    return std::nullopt;
  }
  TakenPerson t;
  t.persona = p->index;
  t.who = &directory_.persona(p->index);
  t.stage = persona_stage(p->index);
  if (t.who->chat_at(t.stage) == ChatMode::Mute) return std::nullopt;
  t.name = shown_name(p->index);
  t.words = static_cast<std::uint16_t>(t.who->reply_words(behaviour_.replies.words_max));
  t.voice = voice_of(p->index);
  return t;
}

// With whom a talk of the game's runs now: for their list and for a question of theirs that waits (O285, O286).
void Core::follow_game_talk(Mono at) {
  const auto ours = [this](proto::ChrHandle h) { return taken_person(h).has_value(); };
  const TalkWatch::Now t = rows_watch_.look(*last_, at, ours);
  game_talk_with_ = t.talking ? t.with : proto::ChrHandle{};
}

// A window of the game's that waits for the Tarnished, answered by what they say (game_question.hpp; O286). First of
// all that speaks unasked: they are waited for.
void Core::run_question(Mono at, const proto::UiEvent* box_ui, const proto::UiEvent* page_ui,
                        const proto::LlmEvent* llm, Outputs& out) {
  const bool may = behaviour_.features.game_answers && state_.phase == Phase::InWorld && state_.level >= Level::L3 &&
                   !state_.ai_paused && !conversation_.danger();
  WayIn::In way;
  way.now = at;
  way.may = may;
  way.with = game_talk_with_;
  way.native = game_talk_with_.raw != 0 || augur_.world().world().native_talk_since.has_value() ||
               (last_ && last_->ui.talk_window == true);
  way.offered = last_ && way_.body() && last_->ui.offer_at_hand == *way_.body();
  WayIn::Out led = way_.step(way);
  out.open_talk = std::move(led.open);
  QuestionIn in;
  in.now = at;
  in.allowed =
      may && conversation_.state() == proto::ConvState::Closed && !conversation_.box_open() && !callout_.busy();
  in.wanted = question_.body() ? way_.entry(*question_.body()) : std::nullopt;
  in.calls = out.ai_allowed;
  in.page_free = !out.ui.page.has_value();
  in.llm = llm;
  in.page_ui = page_ui;
  in.ui = box_ui;
  in.clock = last_ ? last_->clock : std::nullopt;
  in.decisions = net_.decisions && net_.decisions_first_token_ms > 0;
  in.decisions_bound_ms = net_.decisions_first_token_ms;
  in.decision_prompts = decision_prompts_;
  in.parts = content_loaded_ ? &conversation_.parts() : nullptr;
  in.safety = behaviour_.safety;
  in.light = behaviour_.features.light_check && content_loaded_ ? light_.get() : nullptr;
  in.voice = &voice_;
  in.person = [this](proto::ChrHandle h) { return taken_person(h); };
  in.prompt = [this](std::size_t persona, proto::ChrHandle as, const QuestionTask& t) {
    return own_prompt(persona, as, UnaskedTask{}, nullptr, &t);
  };
  QuestionOut q = question_.step(in);
  if (q.opened) conversation_.box_elsewhere();
  question_.show(out.ui);
  if (const auto who = question_.persona()) show_portrait(*who, out);
  if (q.notice) conversation_.notice(ToastClass::Status, proto::ToastLevel::Info, std::move(*q.notice), at);
  for (proto::LlmRequest& r : q.requests) out.requests.push_back(std::move(r));
  for (CallNote& n : q.calls) out.calls.push_back(std::move(n));
  for (const proto::RequestId id : q.cancels) out.cancels.push_back(id);
  for (proto::SpeechOrder& o : q.voice) out.voice.push_back(std::move(o));
  if (q.page) out.ui.page = std::move(q.page);
  out.choose = q.choose;
  out.question = std::move(q.notes);
  if (q.wanted) {
    way_.met(*q.wanted, at);
    WayIn::Out met = way_.step(way);
    led.notes.insert(led.notes.end(), met.notes.begin(), met.notes.end());
    if (met.notice) led.notice = std::move(met.notice);
  }
  if (led.notice) conversation_.notice(ToastClass::Status, proto::ToastLevel::Info, std::move(*led.notice), at);
  for (const WayNote& n : led.notes) {
    if (n.what != WayNote::What::Asked && n.what != WayNote::What::Opened) {
      purchase_.led(n.what == WayNote::What::Chosen);
      sale_.led(n.what == WayNote::What::Chosen);
    }
  }
  out.way = std::move(led.notes);
  for (Purchase* p : {&purchase_, &sale_}) {
    Purchase::Out done = p->step(at);
    if (done.buy) out.buy = done.buy;
    out.bought.insert(out.bought.end(), done.notes.begin(), done.notes.end());
    if (done.notice) conversation_.notice(ToastClass::Status, proto::ToastLevel::Info, std::move(*done.notice), at);
  }
  if (!q.decided.empty() && last_ && last_->player) {  // ARCH §11.8: each decision call's one row
    const proto::Pt pt = static_cast<proto::Pt>(last_->player->play_time_ms);
    for (const proto::DecisionPick& p : q.decided) store_.decision(p, pt);
  }
  for (TakenSaid& s : q.said) {
    OwnSaid o;
    o.persona = s.persona;
    o.speaker = s.speaker;
    o.motive = augur::Motive::StageTalk;
    o.key = "game_question";
    o.text = std::move(s.text);
    o.to_tarnished = true;
    o.at = s.at;
    own_said(o, out);
  }
}

// The game's own talk in the person's own words (taken_lines.hpp), while a call may go, nothing threatens and no talk
// of ours is open.
void Core::run_taken(Mono at, const proto::UiEvent* ui, const proto::LlmEvent* llm, Outputs& out) {
  TakenIn in;
  in.now = at;
  in.epoch = conversation_.epoch();
  in.snapshot = last_.get();
  in.llm = llm;
  in.ui = ui;
  in.way = behaviour_.talk_way();
  in.allowed = state_.phase == Phase::InWorld && state_.level >= Level::L3 && out.ai_allowed && !state_.ai_paused &&
               !conversation_.danger() && conversation_.state() == proto::ConvState::Closed &&
               !conversation_.box_open() && !callout_.busy() && !scene_.on();
  in.page_free = !out.ui.page.has_value();
  in.parts = content_loaded_ ? &conversation_.parts() : nullptr;
  in.safety = behaviour_.safety;
  in.light = behaviour_.features.light_check && content_loaded_ ? light_.get() : nullptr;
  in.voice = &voice_;
  in.hush = &hush_;
  in.told = game_talk_.told;
  in.person = [this](proto::ChrHandle h) { return taken_person(h); };
  in.prompt = [this](std::size_t persona, proto::ChrHandle as, const TakenTask& t) {
    return taken_prompt(persona, as, t);
  };
  TakenOut t = taken_.step(in);
  for (proto::LlmRequest& r : t.requests) out.requests.push_back(std::move(r));
  for (CallNote& n : t.calls) out.calls.push_back(std::move(n));
  for (const proto::RequestId id : t.cancels) out.cancels.push_back(id);
  for (proto::SpeechOrder& o : t.voice) out.voice.push_back(std::move(o));
  if (t.page) out.ui.page = std::move(t.page);
  game_talk_.told.insert(game_talk_.told.end(), t.told.begin(), t.told.end());
  out.told_lines.insert(out.told_lines.end(), t.told.begin(), t.told.end());
  out.talk_want = std::move(t.want);
  out.hide_lines = std::move(t.hide);
  out.taken = std::move(t.notes);
  for (TakenSaid& s : t.said) {
    OwnSaid o;
    o.persona = s.persona;
    o.speaker = s.speaker;
    o.motive = augur::Motive::StageTalk;
    o.key = "game_talk";
    o.text = std::move(s.text);
    o.to_tarnished = true;
    o.at = s.at;
    own_said(o, out);
  }
}

std::optional<RenderedPrompt> Core::own_prompt(std::size_t persona, proto::ChrHandle as, const UnaskedTask& task,
                                               const TakenTask* taken, const QuestionTask* question) const {
  if (!content_loaded_ || persona >= directory_.size()) return std::nullopt;
  const Persona& p = directory_.persona(persona);
  const nlohmann::json record =
      p.resolved(persona_stage(persona), true, flags_.region ? std::string_view(*flags_.region) : std::string_view());
  DialogueContext ctx;
  ctx.persona = p.id;
  ctx.record = &record;
  ctx.name = record_name(persona);
  ctx.scene = here(persona);
  if (task.motive == to_string(OwnMotive::Visit) && p.presence && p.presence->visits) {
    ctx.visiting = p.presence->visits->where;
  } else if (companion_of(as) && p.presence) {
    ctx.visiting = p.presence->where;
  }
  // What the persona heard said and saw happen lately (MEM §1.4): first what the line is about, an answer's heard line
  // or a remark's deed (NPC §9.8).
  ctx.scene.just_now = just_now(persona, heard_at_, task.moment ? &*task.moment : nullptr);
  // What the Tarnished could ask of them now (O285): one who speaks first may begin with it.
  if (behaviour_.features.offers && rows_ && rows_->body == as && question == nullptr) {  // its task tells them all
    for (const TalkRow& row : rows_->rows) ctx.scene.offers.push_back(row.words);
  }
  std::optional<TarnishedBlock> tarnished;
  const bool sees = p.sees() && !p.shut_in(persona_stage(persona));
  const std::string looks = sees ? directory_.pack().tarnished_seen : std::string();
  if (!looks.empty()) tarnished.emplace().looks = looks;  // without the store: the player's own words of them alone
  std::vector<Turn> earlier;
  if (store_.mode() == StorePath::Mode::Off) {
    for (const LoggedEvent& e : log_.last_lines(p.id, std::numeric_limits<proto::ConvId>::max(), 6)) {
      earlier.push_back(Turn{e.kind == Commit::Kind::PlayerSaid ? Turn::Who::Tarnished : Turn::Who::Persona, e.text});
    }
    if (earlier.empty()) {
      BlockNow first;
      first.looks = looks;
      first.past_first_stage = persona_stage(persona) != 0;
      tarnished = tarnished_block(nullptr, nullptr, first, {});  // never spoken with, said outright
    }
  }
  if (store_.mode() == StorePath::Mode::Open) {
    const auto f = store_.facts().find(p.id);
    const MemoryBundle* bundle = store_.bundle(p.id);
    if (bundle != nullptr) {
      const proto::Pt pt = last_ && last_->player ? static_cast<proto::Pt>(last_->player->play_time_ms) : 0;
      for (const proto::StoredEvent& e : fresh_tail(*bundle, pt)) {
        if (e.text) earlier.push_back(Turn{e.kind == "PlayerSaid" ? Turn::Who::Tarnished : Turn::Who::Persona, *e.text});
      }
    }
    if (const proto::FactRow* met = f != store_.facts().end() ? find_fact(f->second, fact::kStageSeen) : nullptr) {
      const std::size_t stage = persona_stage(persona);
      ctx.earlier_moved_on = !earlier.empty() && stage < p.stages.size() && met->value != p.stages[stage].id;
    }
    BlockNow at;
    at.pt = last_ && last_->player ? static_cast<proto::Pt>(last_->player->play_time_ms) : 0;
    at.looks = looks;
    at.past_first_stage = persona_stage(persona) != 0;
    at.proved = [this, persona](std::string_view key) { return claim_holds(persona, key); };
    std::vector<std::string> lived;
    if (bundle != nullptr && bundle->lived) {
      if (const auto l = lived_of(*bundle->lived)) lived = lived_lines(*l);
    }
    tarnished = tarnished_block(f != store_.facts().end() ? &f->second : nullptr,
                                bundle != nullptr && bundle->journal ? &*bundle->journal : nullptr, at,
                                std::move(lived));
    // A proved slew:<boss> claim's fallen, the world stage's own words (MEM §12.7), as the conversation gives them.
    for (TarnishedBlock::Line& l : tarnished->proved) {
      if (l.check_key.rfind("slew:", 0) != 0) continue;
      for (const WorldStage& w : knowledge_.stages()) {
        if (w.boss == std::string_view(l.check_key).substr(5)) l.fallen = w.fallen;
      }
    }
  }
  ctx.tarnished = tarnished ? &*tarnished : nullptr;
  ctx.earlier = earlier;
  if (persona < known_.personas.size()) {
    ctx.tied = known_.personas[persona].tied;
    ctx.land = known_.personas[persona].land;
  }
  // Block 7's knowledge lines and block 3's later truths, as a reply's (MEM §5.4; proposal 0006 §5), with no talk: the
  // `always` lines alone, no line by topic and no offer, and what the store holds the persona to have been told.
  // An own line is no conversation: what the persona remembers is read as the store holds it now (proposal 0008).
  std::vector<Seen> seen;
  Recall recall;
  if (store_.mode() == StorePath::Mode::Open) {
    if (const auto f = store_.facts().find(p.id); f != store_.facts().end()) {
      const auto counts = recall_counts(&f->second);
      recall = Recall{counts[0], counts[1], counts[2], counts[3], false};
      for (const auto& [item, word] : fact_pairs(f->second, fact::kWorldSeen)) {
        const Certainty c = word == "fact" ? Certainty::Fact : word == "belief" ? Certainty::Belief : Certainty::Rumour;
        seen.push_back(Seen{item, c});
      }
    }
  }
  // The situation as a spoken turn's (proposal 0010 §2.2 point 4): the place, the named ones near and what the persona
  // perceived lately; v1's own lines (stage talk, a greeting, autonomy) have no prompting event.
  const TurnSituation situation = situation_of(last_.get(), directory_, persona, &recent_, clock_);
  if (const MemoryBundle* b = store_.mode() == StorePath::Mode::Open ? store_.bundle(p.id) : nullptr;
      b != nullptr && b->journal && tarnished) {
    // What the line is about brings back (O283), as a reply's own line does.
    TalkMoment moment;
    if (question != nullptr) {
      moment.line = question->said.empty() ? question->asks : question->said;
      moment.before = question->said.empty() ? std::string() : question->asks;
    } else if (taken != nullptr) {
      moment.line = taken->words;
      moment.before = taken->answered;
    } else {
      moment.line = task.moment && !ctx.scene.just_now.empty() ? ctx.scene.just_now.front() : task.about;
    }
    moment.people = situation.nearby;
    if (last_ && last_->place) moment.place = last_->place->place_id;
    (void)remind(*tarnished, b->memories, moment, meaning_ ? &*meaning_ : nullptr, behaviour_.memory.lines,
                 [this, persona](std::string_view key) { return claim_holds(persona, key); });
    // What it remembers of those near (MEM §4.3).
    std::vector<std::string> towards;
    if (const auto l = b->lived ? lived_of(*b->lived) : std::nullopt) {
      towards = lived_towards(*l, situation.nearby, names_for(persona));
    }
    add_others(*tarnished, *b->journal, situation.nearby, towards, b->memories);
  }
  if (const MemoryBundle* b = store_.mode() == StorePath::Mode::Open ? store_.bundle(p.id) : nullptr; b && tarnished) {
    std::vector<std::string> titles;  // what they have talked through: nothing to begin a talk with again
    for (auto id = b->settled.rbegin(); id != b->settled.rend(); ++id) titles.push_back(knowledge_.record_title(*id));
    add_settled(*tarnished, titles);
  }
  TurnTalk talk;
  talk.situation = &situation;
  talk.lines = behaviour_.knowledge.lines;
  // Asked to remark on a new land, they are told what they know of it: with its name alone a model makes the rest up.
  talk.of_ground = task.motive == to_string(OwnMotive::NewLand);
  // Asked something else while their question stands, they take it up: with what they know of it, as in a reply.
  std::vector<std::string> said, leave;
  std::vector<Turn> since;
  if (question != nullptr && !question->said.empty()) {
    said = {question->said};
    leave = {shown_name(persona)};
    talk.player = said;
    talk.npc_last = question->asks;
    talk.leave = leave;
  }
  if (question != nullptr) {
    for (const QuestionSaid& x : question->talk) {
      since.push_back(Turn{x.tarnished ? Turn::Who::Tarnished : Turn::Who::Persona, x.text});
    }
    ctx.history = since;
  }
  const std::vector<KnowledgeLine> known_lines = knowledge_.knowledge_lines(persona, flags_, known_.world, talk, seen,
                                                                            recall);
  std::vector<KnowledgeText> known_texts;
  for (const KnowledgeLine& l : known_lines) {
    known_texts.push_back(KnowledgeText{to_string(l.certainty), l.text, l.topic});
  }
  const std::vector<std::string> self = knowledge_.self_lines(persona, flags_, known_.world, seen, recall);
  if (taken == nullptr) ctx.knowledge = known_texts;
  ctx.self_lines = self;
  if (taken == nullptr && question == nullptr) ctx.unasked = &task;
  ctx.taken = taken;
  ctx.question = question;
  auto r = conversation_.parts().prompt.render(ctx);
  if (!r) return std::nullopt;
  return std::move(*r);
}

OwnHost Core::own_host() const {
  OwnHost h;
  h.beckon = [this](std::size_t persona) { return beckon_of(persona); };
  h.stage = [this](std::size_t persona) { return persona_stage(persona); };
  h.spoke = [this](std::size_t persona, std::string_view key) { return spoke_of(persona, key); };
  h.talked = [this](std::size_t persona) { return talked_of(persona); };
  h.prompt = [this](std::size_t persona, proto::ChrHandle as, const UnaskedTask& task) {
    return own_prompt(persona, as, task);
  };
  h.called = [this](std::size_t persona, const augur::ActorRef& who) { return namer(persona)(who); };
  return h;
}

// This session's record of the motive's inputs (speak.hpp), for when the store is not open: each persona's stage
// changes and native talks seen live, and the journey's own change.
void Core::speak_record(const std::vector<augur::Event>& events) {
  for (const augur::Event& ev : events) {
    if (const auto* s = std::get_if<augur::StageChanged>(&ev.kind);
        s != nullptr && s->persona.index < directory_.size()) {
      const Persona& p = directory_.persona(s->persona.index);
      if (s->to < p.stages.size()) {
        speak_seen_[p.id].stage_pt[p.stages[s->to].id] = static_cast<proto::Pt>(ev.t_play_ms);
      }
    } else if (const auto* t = std::get_if<augur::NativeTalkEnded>(&ev.kind);
               t != nullptr && t->persona && t->persona->index < directory_.size()) {
      speak_seen_[directory_.persona(t->persona->index).id].talk_end_pt = static_cast<proto::Pt>(ev.t_play_ms);
    } else if (std::holds_alternative<augur::JourneyChanged>(ev.kind)) {
      // A new journey (NG+): spoke_pt and the rest start empty, and its first frame is the journey's start.
      speak_seen_.clear();
      journey_frame_ = JourneyFrame{static_cast<proto::Pt>(ev.t_play_ms), true};
      store_.note_first_frame(static_cast<std::uint16_t>(ev.journey + 1),
                              proto::FirstFrame{static_cast<proto::Pt>(ev.t_play_ms), true}, true);
    }
  }
}

// A persona's line shown (an own line, or a bark of its seeds): the NpcSaid of its speaker (P, no conversation; to the
// Tarnished when addressed), stored with its spoken key (spoke_pt), and kept in this session's record.
void Core::own_said(const OwnSaid& s, Outputs& out) {
  const Mono at = s.at;
  if (!content_loaded_ || s.persona >= directory_.size()) return;
  const Persona& p = directory_.persona(s.persona);
  const proto::Player* pl = last_ && last_->player ? &*last_->player : nullptr;
  augur::ActorRef who{augur::ActorRef::Kind::Persona, s.speaker, static_cast<std::uint32_t>(s.persona), 0};
  for (const augur::Tracker& t : augur_.world().trackers()) {
    if (t.present && t.handle == s.speaker) who = augur::ActorRef::of(t.subject, t.handle);
  }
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
  ev.source = augur::SourceId::Subscriber;
  augur::NpcSaid e;
  e.speaker = who;
  if (s.to_tarnished) e.to = augur::ActorRef::player();
  if (s.to_npc) e.to = *s.to_npc;  // an answer to another NPC (NPC §9.8)
  e.text = std::make_shared<const std::string>(s.text);
  e.pages = 1;
  e.motive = s.motive;
  ev.kind = std::move(e);
  ev.event_class = augur::Class::P;
  ev.subject = who;
  if (s.to_tarnished) ev.object = augur::ActorRef::player();
  if (s.to_npc) ev.object = *s.to_npc;
  ev.radius = augur::Radius::Speech;
  ev.ttl_ms = static_cast<std::uint32_t>(triggers_.limits().heard_ttl_s * 1000.0f + 0.5f);  // heard, as a bark's
  ev.key = std::make_shared<const std::string>("said:" + p.id);
  augur_.resolve_audience(ev, view_);
  Commit c;
  c.kind = Commit::Kind::NpcSaid;
  c.persona = p.id;
  c.text = s.text;
  c.scope = s.key;
  c.at = at;
  const proto::Pt pt = pl != nullptr ? static_cast<proto::Pt>(pl->play_time_ms) : 0;
  store_.commit(c, &ev, directory_, content_loaded_ ? &known_ : nullptr, pt, last_ ? last_->clock : std::nullopt);
  speak_seen_[p.id].spoke[s.key] = pt;
  if (s.motive == augur::Motive::Visit) visits_.said(s.persona, s.text, last_ ? last_->clock : std::nullopt, at);
  augur::EventBatch batch;
  batch.push_back(std::move(ev));
  bus_.run(std::move(batch), at, augur_, view_, out.events);
}

// A speaker or an addressee as a heard line names it (MEM §1.4): a persona by its name, a card by its label after its
// article, the Tarnished as such; a mute actor by nothing, and its line is not kept.
std::string Core::actor_named(const augur::ActorRef& r) const {
  switch (r.kind) {
    case augur::ActorRef::Kind::Player:
      return "the Tarnished";
    case augur::ActorRef::Kind::Persona:
      return content_loaded_ && r.id < directory_.size() ? record_name(r.id) : std::string();
    case augur::ActorRef::Kind::Card:
      return r.id < identity_.cards().cards.size() ? card_named(identity_.cards().cards[r.id].label_fallback)
                                                   : std::string();
    case augur::ActorRef::Kind::Mute:
      break;
  }
  return {};
}

Life Core::life_of(const augur::ActorRef& r) const {
  if (!identity_.loaded()) return Life::Unsaid;
  const NpcType* type = nullptr;
  if (r.kind == augur::ActorRef::Kind::Card) {
    const auto& cards = identity_.cards().cards;
    if (r.id < cards.size()) type = identity_.types().card_type(cards[r.id].id);
  } else if (r.kind == augur::ActorRef::Kind::Mute) {
    for (const augur::Tracker& t : augur_.world().trackers()) {
      if (t.handle == r.handle) type = identity_.types().match(t.chr.param, t.chr.model, {});
    }
  }
  return type != nullptr ? type->life : Life::Unsaid;
}

std::function<std::string(std::size_t)> Core::words_for(std::size_t persona) const {
  std::vector<Call> known;
  if (content_loaded_ && persona < directory_.size()) {
    known = directory_.persona(persona).calls;  // its own word for someone comes first
    for (Call& c : knowledge_.names_known(persona, flags_, known_.world)) known.push_back(std::move(c));
  }
  return [this, known = std::move(known)](std::size_t at) {
    if (!content_loaded_ || at >= directory_.size()) return std::string();
    const Persona& other = directory_.persona(at);
    for (const Call& c : known) {
      if (c.who == other.id) return c.name;
    }
    return other.seen_as_at(persona_stage(at));
  };
}

ActorNamer Core::namer(std::size_t persona) const {
  return [this, word = words_for(persona)](const augur::ActorRef& r) {
    std::string said = r.kind == augur::ActorRef::Kind::Persona ? word(r.id) : std::string();
    return said.empty() ? actor_named(r) : said;
  };
}

std::function<std::string(std::string_view)> Core::names_for(std::size_t persona) const {
  return [this, word = words_for(persona)](std::string_view id) {
    const auto at = directory_.find(id);
    std::string said = at ? word(*at) : std::string();
    return said.empty() ? content_name(id) : said;
  };
}

std::optional<HeardLine> Core::overhear(proto::ChrHandle speaker, std::string_view text,
                                        const std::optional<augur::ActorRef>& to) {
  HeardLine l;
  for (const augur::Tracker& t : augur_.world().trackers()) {
    if (!t.present || t.handle != speaker) continue;
    augur::NpcSaid said;
    said.speaker = augur::ActorRef::of(t.subject, t.handle);
    said.to = to;
    said.text = std::make_shared<const std::string>(text);
    said.pages = 1;
    l.speaker_name = actor_named(said.speaker);
    if (to) l.to_name = actor_named(*to);
    l.ev.id = augur_.next_id();
    l.ev.t_mono_ms = heard_at_;
    l.ev.source = augur::SourceId::Subscriber;
    l.ev.subject = said.speaker;
    l.ev.object = to;
    l.ev.event_class = augur::Class::P;
    l.ev.radius = augur::Radius::Speech;
    l.ev.kind = std::move(said);
  }
  if (l.speaker_name.empty()) return std::nullopt;
  augur_.resolve_audience(l.ev, view_);
  if (augur::audience_size(l.ev) == 0) return std::nullopt;
  l.at = heard_at_;
  l.until = heard_at_ + static_cast<Mono>(triggers_.limits().heard_ttl_s * 1000.0f + 0.5f);
  heard_.add(l);
  return l;
}

// Block 9's place, hour, others near and the Tarnished, as the persona sees them (here.hpp). The place is the region's
// name, as the Encyclopedia has it; the others are Augur's, by the names its events give them, and whoever has none by
// speech.toml's words for the kind, where it lets them be perceived.
Scene Core::here(std::size_t persona) const {
  Scene s;
  if (!last_ || persona >= directory_.size()) return s;
  if (directory_.persona(persona).shut_in(persona_stage(persona))) return s;  // it knows neither place nor hour (O252)
  if (flags_.region) {
    for (const Region& r : knowledge_.regions()) {
      if (r.key == *flags_.region) s.place = r.name;
    }
  }
  if (last_->clock) s.time_word = time_word(*last_->clock);
  const Persona& p = directory_.persona(persona);
  if (last_->player) {
    const proto::Player& pl = *last_->player;
    TarnishedLook look;
    if (directory_.pack().tarnished_seen.empty()) look.body = pl.body;  // else the player's own words say it (block 8)
    // By the game's own names, in letters a reply can be drawn in (names.hpp): a line may say them again.
    const auto named = [&](proto::ItemKind kind, std::uint32_t number) {
      const std::string_view name = items_.of(kind, number);
      return NpcNames::drawable(name) ? name : std::string_view();
    };
    look.worn = named(proto::ItemKind::Armour, pl.gear.chest);
    look.held = named(proto::ItemKind::Weapon, weapon_shown(pl.gear));
    look.hp = pl.hp;
    look.seen = p.sees();
    s.tarnished = tarnished_look(look);
    if (const MemoryBundle* b = store_.bundle(p.id); b != nullptr && b->gear.any()) {
      s.before = look_before(look, named(proto::ItemKind::Armour, b->gear.worn),
                             named(proto::ItemKind::Weapon, b->gear.held));
    }
  }
  if (!p.sees()) return s;
  const augur::Tracker* self = nullptr;
  for (const augur::Tracker& t : augur_.world().trackers()) {
    if (t.present && t.subject.kind == augur::Subject::Kind::Persona && t.subject.persona.index == persona) self = &t;
  }
  if (self == nullptr) return s;
  std::vector<NearOne> near;
  const ActorNamer named_by = namer(persona);
  for (const augur::Tracker& t : augur_.world().trackers()) {
    if (!t.present || t.handle == self->handle || t.subject.bodiless()) continue;
    const auto off = [&](std::size_t axis) { return t.chr.pos[axis] - self->chr.pos[axis]; };
    const float m = std::hypot(off(0), off(2));
    if (!(m <= kSceneM) || !(std::abs(off(1)) <= kSceneFloorM)) continue;  // a position that isn't a number is no place
    // The mount is loaded near the Tarnished whether it was called or not (WHY§1095): there while the game draws it.
    if (t.chr.model == kMountModel && !t.chr.on_screen) continue;
    Sighting seen;
    for (const proto::BossBar& b : last_->boss.bars) {
      if (b.handle == t.handle) {
        seen.bar_holder = true;
        seen.bar_name_id = b.name_id;
      }
    }
    const Resolved r = identity_.resolve_now(t.chr, seen, view_.build);
    if (identity_.loaded() && !r.perceivable) continue;
    const augur::ActorRef who = augur::ActorRef::of(t.subject, t.handle);
    NearOne n;
    n.card = who.kind == augur::ActorRef::Kind::Card;
    if (n.card && who.id < identity_.cards().cards.size()) n.name = identity_.cards().cards[who.id].label_fallback;
    if (who.kind == augur::ActorRef::Kind::Persona) n.name = named_by(who);
    n.dead = t.chr.dead || (t.chr.hp.max != 0 && t.chr.hp.cur == 0);
    n.fights = t.eng.on && !t.eng.foe;
    n.foe = augur_.world().hostile(t.chr);
    n.spirit = identity_.spirit_summon(t.chr, view_.build);
    if (who.kind == augur::ActorRef::Kind::Mute) name_kind(n, r.brief);
    n.dist_m = m;
    near.push_back(std::move(n));
  }
  s.nearby = near_words(std::move(near));
  return s;
}

std::vector<std::string> Core::just_now(std::size_t persona, Mono at, const augur::EventId* moment) const {
  const augur::PersonaId p{static_cast<std::uint32_t>(persona)};
  const ActorNamer name = namer(persona);
  const Persona* one = content_loaded_ ? &directory_.persona(persona) : nullptr;
  return just_now_lines(heard_.lately(p, at, name),
                        seen_lately(p, at, augur_.kstore(), deeds_, name, one == nullptr || one->sees(),
                                    one != nullptr && one->tells_dead()),
                        moment);
}

namespace {
// The end of a line said, at most `words` words of it, on one line: what was said last is what a remark can be about.
std::string end_of(std::string_view text, std::size_t words) {
  std::vector<std::string_view> all;
  for (std::size_t i = 0; i < text.size();) {
    const std::size_t from = text.find_first_not_of(" \n\t", i);
    if (from == std::string_view::npos) break;
    const std::size_t to = std::min(text.find_first_of(" \n\t", from), text.size());
    all.push_back(text.substr(from, to - from));
    i = to;
  }
  const std::size_t first = all.size() > words ? all.size() - words : 0;
  std::string out = first > 0 ? "... " : "";
  for (std::size_t i = first; i < all.size(); ++i) out += (i > first ? " " : "") + std::string(all[i]);
  // Its own full stop goes, as a heard line's does (heard.cpp): the sentence it is quoted in has one after it.
  if (out.size() > 1 && out.ends_with('.') && !out.ends_with("..")) out.pop_back();
  return out;
}
constexpr std::size_t kLastLines = 2, kLastWords = 40;  // of a talk just over: its last lines, and words of each

// A talk just over, as its moment says it: `last` in order, each line with whether the Tarnished said it.
std::string talk_line(const std::string& name, std::span<const std::pair<bool, std::string>> last) {
  std::string said;
  for (const auto& [tarnished, text] : last.last(std::min(last.size(), kLastLines))) {
    said += (said.empty() ? " " : ", ") + (tarnished ? std::string("the Tarnished") : name) + ": \"" +
            end_of(text, kLastWords) + "\"";
  }
  return said.empty() ? std::string() : "the Tarnished's talk with " + name + " just ended; the last of it:" + said;
}
}  // namespace

// The two moments of a companion who travels with the Tarnished with no body (O242): a land new to this journey, and a
// talk of ours with someone else just over, with its last lines, so that a remark has something to be about (Lore's
// condition: told of a talk it does not hold, a model makes one up; so the game's own talks, whose lines are not kept,
// are no moment). Kept beside the deeds, for that companion alone, and never an event of their own: what happened is in
// the record already.
void Core::note_moments(Mono at, const Outputs& out) {
  const std::string land = std::exchange(new_land_, {});
  std::vector<augur::PersonaId> theirs;
  for (const augur::PersonaId w : taking_in_) {
    if (w.index >= directory_.size() || !directory_.persona(w.index).presence) continue;
    if (directory_.persona(w.index).presence->by != Presence::By::Tarnished) continue;
    if (visits_.visiting(w.index)) continue;  // come for a matter of her own: her visit's line is her only one unasked
    if (last_ && std::none_of(last_->chars.begin(), last_->chars.end(), [&](const proto::Chr& c) {
          return c.handle == companion_handle(w.index);
        })) {
      continue;  // there with a body of her own
    }
    if (view_.persona_may_perceive(w)) theirs.push_back(w);
  }
  if (theirs.empty()) return;
  const auto keep = [&](augur::Event ev, std::string line, std::string about) {
    augur::tell_alone(ev, theirs);
    ev.confidence = 1.0f;
    deeds_.add(Deed{std::move(ev), std::move(line), at, std::move(about)});
  };
  if (!land.empty()) {
    for (const Region& r : knowledge_.regions()) {
      if (r.key != land || r.name.empty()) continue;
      augur::Event ev;
      ev.id = augur_.next_id();
      ev.t_mono_ms = at;
      ev.kind = augur::PlaceEntered{last_ && last_->place ? last_->place->place_id.value_or(0) : 0, {}};
      ev.event_class = augur::Class::P;
      ev.source = augur::SourceId::Subscriber;
      keep(std::move(ev), "you just came with the Tarnished into " + r.name + ", a land new to this journey", r.name);
    }
  }
  for (const augur::Event& ev : out.events) {
    const auto* c = std::get_if<augur::ConversationEnded>(&ev.kind);
    if (c == nullptr || c->player_lines == 0 || c->committed <= c->player_lines) continue;  // nobody answered
    const augur::PersonaId who = c->persona;
    if (who.index >= directory_.size()) continue;
    if (std::any_of(with_.begin(), with_.end(), [&](augur::PersonaId w) { return w == who; })) continue;
    const std::string name =
        namer(theirs.front().index)(augur::ActorRef{augur::ActorRef::Kind::Persona, {}, who.index, 0});
    std::vector<std::pair<bool, std::string>> last;
    for (const LoggedEvent& l : log_.last_lines(directory_.persona(who.index).id, c->conv + 1, kLastLines)) {
      if (l.conv == c->conv) last.emplace_back(l.kind == Commit::Kind::PlayerSaid, l.text);
    }
    if (std::string line = talk_line(name, last); !line.empty()) keep(ev, std::move(line), name);
  }
}

// The other companion, who comes at a lit grace alone (O242): she takes in what the Tarnished does on the way, and is
// there to say so only at the next grace, when the moment itself is long over. So the last great foe's fall and the last
// new land are kept for her, each told as a moment of its own as she comes; until a line of hers has told it, it is told
// again at the next grace, for kKeptMs of play. Before the step's own lines, or her greeting would go first.
void Core::follow_kept(const proto::WorldSnapshot& s) {
  const auto play = static_cast<PlayMs>(s.player->play_time_ms);
  for (const augur::PersonaId w : with_) {
    if (w.index >= directory_.size() || !directory_.persona(w.index).presence) continue;
    if (directory_.persona(w.index).presence->by != Presence::By::Grace) continue;
    auto it = std::find_if(kept_.begin(), kept_.end(), [&](const Kept& k) { return k.persona == w.index; });
    if (it == kept_.end()) it = kept_.insert(kept_.end(), Kept{w.index, false, std::nullopt, {}, 0, 0});
    Kept& k = *it;
    const bool here = std::any_of(s.chars.begin(), s.chars.end(),
                                  [&](const proto::Chr& c) { return c.handle == companion_handle(w.index); });
    const bool came = here && (!k.here || !new_land_.empty());
    k.here = here;
    if (!new_land_.empty()) {
      k.land = new_land_;
      k.land_pt = play;
    }
    if (!came) continue;
    const auto over = [&](PlayMs since, OwnMotive told) {
      const auto pt = spoke_of(w.index, to_string(told));
      return play > since + kKeptMs || play < since || (pt && *pt >= since);
    };
    if (k.fall && over(k.fall_pt, OwnMotive::SawVictory)) k.fall.reset();
    if (!k.land.empty() && over(k.land_pt, OwnMotive::NewLand)) k.land.clear();
    if (!view_.persona_may_perceive(w)) continue;
    const auto tell = [&](Deed d) {
      d.ev.id = augur_.next_id();
      d.ev.t_mono_ms = s.mono_ms;
      augur::tell_alone(d.ev, std::span(&w, 1));
      d.at = s.mono_ms;
      d.late = true;
      deeds_.add(std::move(d));
    };
    if (k.fall) {
      Deed d = *k.fall;
      deeds_.let_go(d.ev.id, w);
      d.line = late_line(d.line);
      tell(std::move(d));
    }
    for (const Region& r : knowledge_.regions()) {
      if (k.land.empty() || r.key != k.land || r.name.empty()) continue;
      Deed d;
      d.ev.kind = augur::PlaceEntered{s.place ? s.place->place_id.value_or(0) : 0, {}};
      d.ev.event_class = augur::Class::P;
      d.ev.source = augur::SourceId::Subscriber;
      d.ev.confidence = 1.0f;
      d.line = "since you last stood beside them, the Tarnished has come into " + r.name + ", a land new to this journey";
      d.about = r.name;
      tell(std::move(d));
    }
  }
}

std::optional<augur::EventId> Core::talk_ended(std::size_t witness, const std::string& with,
                                               std::span<const std::pair<bool, std::string>> last) {
  std::string line = talk_line(with, last);
  if (line.empty()) return std::nullopt;
  const augur::PersonaId to{static_cast<std::uint32_t>(witness)};
  augur::Event ev;
  ev.id = augur_.next_id();
  ev.t_mono_ms = heard_at_;
  ev.kind = augur::ConversationEnded{};
  ev.event_class = augur::Class::P;
  ev.source = augur::SourceId::Subscriber;
  ev.confidence = 1.0f;
  augur::tell_alone(ev, std::span(&to, 1));
  const augur::EventId id = ev.id;
  deeds_.add(Deed{std::move(ev), std::move(line), heard_at_, with});
  return id;
}

// The step's NpcSaid events (a bark's, an own line's, a reply's first page), each kept heard_ttl_s for the next steps:
// block 9's "just now" lines and the `answer` motive read them (heard.hpp). Its deeds too, for `saw_kill` and
// `saw_victory` (witnessed.hpp): a kill in a great foe's fight is part of that fight, whose end is the deed.
void Core::hear(Mono at, const Outputs& out) {
  heard_.expire(at);
  deeds_.expire(at);
  heard_at_ = at;
  const bool boss = last_ && (last_->boss.active || !last_->boss.bars.empty());
  for (const augur::Event& ev : out.events) {
    if (const auto who = fallen_one(ev)) deeds_.fell(who->handle, life_of(*who), at);
    const auto* end = std::get_if<augur::BossFightEnded>(&ev.kind);
    const bool won = end != nullptr && end->outcome == augur::BossOutcome::Victory;
    const bool kill = std::holds_alternative<augur::KilledNear>(ev.kind) && !ev.merged && !boss;
    if (!won && !kill) continue;
    if (won) visits_.moment({VisitMoment::On::Foe, {}, {}, at});
    std::string bar;
    if (won) {
      for (const augur::BossRef& r : end->bars) {
        if (bar.empty() && r.name_id > 0) bar = names_.of_id(static_cast<std::uint32_t>(r.name_id));
      }
    }
    std::string line = seen_line(ev, [this](const augur::ActorRef& a) { return actor_named(a); }, 1, bar);
    Deed deed{ev, std::move(line), at, std::move(bar)};
    // A companion who comes at the graces alone, and is at none now, tells of a great foe's fall at the next one.
    for (Kept& k : kept_) {
      if (!won || k.here || !augur::seen_by(ev, augur::PersonaId{static_cast<std::uint32_t>(k.persona)})) continue;
      k.fall = deed;
      k.fall_pt = last_ && last_->player ? static_cast<PlayMs>(last_->player->play_time_ms) : 0;
    }
    deeds_.add(std::move(deed));
  }
  note_moments(at, out);
  const Mono ttl = static_cast<Mono>(triggers_.limits().heard_ttl_s * 1000.0f + 0.5f);
  for (const augur::Event& ev : out.events) {
    const auto* s = std::get_if<augur::NpcSaid>(&ev.kind);
    if (s == nullptr) continue;
    HeardLine l;
    l.ev = ev;
    l.speaker_name = actor_named(s->speaker);
    if (s->to) l.to_name = actor_named(*s->to);
    l.at = at;
    l.until = at + ttl;
    heard_.add(std::move(l));
  }
}

}  // namespace en::core
