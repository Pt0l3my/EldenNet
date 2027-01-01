// A persona's own lines (own_lines.hpp; NPC §5.9, §7.8, §9.4, §9.9; DESIGN §8.9).
#include "en/core/own_lines.hpp"

#include <algorithm>

#include "en/core/approach.hpp"
#include "en/core/barks.hpp"
#include "en/core/companions.hpp"
#include "en/core/next_speaker.hpp"
#include "en/core/said_again.hpp"
#include "en/core/visits.hpp"  // VisitTimes

namespace en::core {

namespace {

// Between the thoughts of two companions who are both always there (O252), in play time.
constexpr PlayMs kThoughtsApartMs = 120'000;

const char* trigger_id(OwnMotive m) noexcept { return to_string(m); }

augur::Motive augur_motive(OwnMotive m) noexcept {
  switch (m) {
    case OwnMotive::StageTalk:
      return augur::Motive::StageTalk;
    case OwnMotive::GreetPlayer:
      return augur::Motive::GreetPlayer;
    case OwnMotive::Autonomy:
      return augur::Motive::Autonomy;
    case OwnMotive::Answer:
      return augur::Motive::Answer;
    case OwnMotive::GreetNpc:
      return augur::Motive::GreetNpc;
    case OwnMotive::SawKill:
      return augur::Motive::SawKill;
    case OwnMotive::SawVictory:
      return augur::Motive::SawVictory;
    case OwnMotive::NewLand:
      return augur::Motive::NewLand;
    case OwnMotive::TalkEnded:
      return augur::Motive::TalkEnded;
    case OwnMotive::Visit:
      return augur::Motive::Visit;
  }
  return augur::Motive::Autonomy;
}

// An NPC as a heard line names it (MEM §1.4): a persona by its name, a card by its label after its article; a mute
// NPC has no name.
std::string named(const BarkActor& a) {
  if (a.is_persona()) return a.name;
  if (a.is_card()) return card_named(a.name);
  return {};
}

// How far from the Tarnished an own line may be asked for: talk_m for one said to them and for an autonomy remark, hear_m
// for one between others, which they overhear.
bool in_talk(OwnMotive m, bool to_player) noexcept { return to_player || m == OwnMotive::Autonomy; }
float reach(OwnMotive m, bool to_player, const Behaviour& b) noexcept {
  return in_talk(m, to_player) ? b.range.talk_m : b.range.hear_m;
}
// ... and how far off a ready one may still be said: a step back takes it from nobody.
float kept(OwnMotive m, bool to_player, const Behaviour& b) noexcept {
  return reach(m, to_player, b) + (in_talk(m, to_player) ? kVisitAddM : 0.0f);
}

// Whether somebody may speak up to the Tarnished from where they stand: near by, or within `m` and in their view.
bool notices(const BarkActor& a, float m) noexcept {
  return a.dist_m <= m && (a.dist_m <= kNearByM || (a.on_screen && !a.bodiless()));
}

// What one with no body may speak up for (O242): its greeting where the Tarnished comes to it, the matter of its stage,
// a thought, what the Tarnished has just done, and a land new to the journey (told to the one who comes at the graces only
// once she is there: core_own.cpp's follow_kept); one who travels with them, a talk just over besides. Never an answer
// or a greeting to someone else, nor a word on a common kill. One who visits (O245), what brought it alone; one who
// takes nothing in (O252), a thought.
bool own_motive(const BarkActor& a, OwnMotive m) noexcept {
  if (a.shut_in) return m == OwnMotive::Autonomy;
  if (a.visiting || m == OwnMotive::Visit) return a.visiting && m == OwnMotive::Visit;
  const bool with = a.body == augur::Subject::Body::WithTarnished;
  switch (m) {
    case OwnMotive::NewLand:
      return a.bodiless();
    case OwnMotive::TalkEnded:
      return with;
    case OwnMotive::GreetPlayer:
      return !with;
    case OwnMotive::Answer:
    case OwnMotive::GreetNpc:
    case OwnMotive::SawKill:
      return !a.bodiless();
    default:
      return true;
  }
}

std::string trim(std::string_view s) {
  const auto b = s.find_first_not_of(" \t\r\n");
  if (b == std::string_view::npos) return {};
  const auto e = s.find_last_not_of(" \t\r\n");
  return std::string(s.substr(b, e - b + 1));
}

}  // namespace

void OwnLines::clear(Pacer& pacer) {
  if (deciding_) cancel_.push_back(deciding_->request);
  deciding_.reset();
  if (line_) {
    if (line_->request != 0) cancel_.push_back(line_->request);
    if (line_->phase != Line::Phase::Shown) pacer.ended(line_->reservation);
  }
  line_.reset();
  tracks_.clear();
  blocked_.clear();
  answer_.reset();
  page_.reset();
  view_.reset();
  after_.clear();
  aloud_.clear();  // the next step ends their voices
  heard_seen_.clear();
  deeds_seen_.clear();
  arrivals_.clear();
}

void OwnLines::forget(std::optional<std::size_t> persona, Pacer& pacer) {
  if (deciding_ && !persona) {
    cancel_.push_back(deciding_->request);
    deciding_.reset();
  }
  if (line_ && (!persona || line_->persona == *persona) && line_->phase != Line::Phase::Shown) {
    if (line_->request != 0) cancel_.push_back(line_->request);
    pacer.ended(line_->reservation);
    line_.reset();
    page_.reset();
    view_.reset();
  }
  if (answer_ && (!persona || answer_->persona == *persona)) answer_.reset();
  if (persona) {
    opened_.erase(*persona);
  } else {
    opened_.clear();
  }
}

BarkNote OwnLines::note(BarkNote::What what, Mono at, std::string why) const {
  BarkNote n;
  n.what = what;
  if (!line_) return n;
  n.id = line_->view;
  n.trigger = trigger_id(line_->motive);
  n.speaker = line_->speaker;
  n.kind_key = line_->kind_key;
  n.cls = LineClass::Autonomous;
  n.event_mono = line_->sent_at;
  n.deadline = line_->published_at != 0 ? line_->published_at + kOwnDrawMs : line_->sent_at + kOwnReadyMs;
  n.at = at;
  n.dist_m = line_->dist_m;
  n.text = line_->text;
  n.seed = line_->seed;
  n.why = std::move(why);
  return n;
}

void OwnLines::discard(Pacer& pacer, Mono now, std::string why, OwnOut& out) {
  if (!line_) return;
  if (line_->request != 0) out.cancels.push_back(line_->request);
  pacer.ended(line_->reservation);
  // An unshown discard: ring entry sends nothing more for the key until a line for it shows (NPC §5.9). Silence and
  // failures are no discard: the next edge may try again.
  if (why != "silence" && why != "failed") blocked_.insert(line_->pace_key);
  out.notes.push_back(note(BarkNote::What::Dropped, now, std::move(why)));
  line_.reset();
}

void OwnLines::fall_back(const Directory& personas, Pacer& pacer, Mono now, std::string_view why, OwnOut& out) {
  Line& l = *line_;
  l.request = 0;
  const auto key = seed_key(l.motive);
  // The stage's own lines when it has them (P21 §3), else the persona's [seed].
  std::vector<std::string> seeds;
  if (key && l.persona < personas.size()) seeds = personas.persona(l.persona).seed_at(l.stage_at, *key);
  if (seeds.empty()) {
    // Autonomy has no seed, nor a persona without one: silence, and the slot stays spent (NPC §7.8).
    pacer.ended(l.reservation);
    out.notes.push_back(note(BarkNote::What::Dropped, now, std::string(why)));
    line_.reset();
    return;
  }
  std::uint32_t& used = seeds_used_[l.persona];
  l.text = seeds[used % seeds.size()];
  ++used;
  l.seed = true;
  l.hold_ms = label_hold_ms(l.text);
  l.phase = Line::Phase::Ready;
  l.ready_at = now;
}

// An own line's words at the most.
static std::uint16_t own_words(const Persona& p, std::size_t stage) {
  return static_cast<std::uint16_t>(std::min<std::uint32_t>(kUnaskedWordsMax, p.words_at(stage)));
}

OwnReading own_reading(const Persona& p, std::size_t stage, std::string_view shown_name) {
  OwnReading r;
  for (const std::string_view n : {shown_name, std::string_view(p.name_at(stage)), std::string_view(p.display_name_fallback)}) {
    if (!n.empty() && std::find(r.self.begin(), r.self.end(), n) == r.self.end()) r.self.emplace_back(n);
  }
  r.names = r.self;
  for (const std::string& a : p.address_forms) r.names.push_back(a);
  for (const Tic& t : p.tics_at(stage)) {
    r.tics.push_back(t.text);
    r.tic_max.push_back(t.max_per_conversation);
  }
  r.words = own_words(p, stage);
  return r;
}

OwnRead read_own(std::string_view raw, const SpeechParts& parts, const Persona& p, std::size_t stage,
                 std::string_view shown_name, Safety safety, std::shared_ptr<const LightKeys> light, bool promises) {
  const OwnReading read = own_reading(p, stage, shown_name);
  std::vector<Sentence> sentences;
  auto stream = parts.sanitizer.open(SanitizeContext{read.self});
  stream->feed(raw, sentences);
  stream->finish(sentences);
  LintContext lc;
  lc.safety = safety;
  lc.archaic = p.reg_at(stage) == Register::ArchaicRegal;
  lc.openers = p.openers_at(stage);
  lc.tics = read.tics;
  lc.names = read.names;
  lc.self_names = read.self;
  lc.tic_max = read.tic_max;
  lc.light = light;
  lc.promises = promises;
  auto lint = parts.lint.open(lc);
  OwnRead out;
  for (Sentence& s : sentences) {
    const LintVerdict v = lint->check(s);
    if (v.hit == HardList::Light && light) out.light = light_catch(light_keys_in(s.text, *light));
    if (v.action == LintAction::Pass) {
      out.kept.push_back(std::move(s));
    } else if (v.action != LintAction::Drop) {
      break;  // a hard hit: what comes before it stands
    }
  }
  return out;
}

void OwnLines::finish(const OwnIn& in, const Directory& personas, Pacer& pacer, Mono now, OwnOut& out) {
  Line& l = *line_;
  const proto::RequestId request = l.request;  // its row on the Requests page, for a light catch's note
  l.request = 0;
  if (trim(l.raw) == ".") {
    pacer.ended(l.reservation);
    out.notes.push_back(note(BarkNote::What::Dropped, now, "silence"));
    line_.reset();
    return;
  }
  if (in.parts == nullptr || l.persona >= personas.size()) {
    fall_back(personas, pacer, now, "failed", out);
    return;
  }
  const Persona& p = personas.persona(l.persona);
  OwnRead read = read_own(l.raw, *in.parts, p, l.stage_at, l.name, in.safety, l.light);
  if (read.light) {  // O224: the catch on the call's row, by its keys' short ids alone; the seed, or cut before it
    const proto::LightEnd end = read.kept.empty() ? proto::LightEnd::Dropped : proto::LightEnd::Cut;
    out.calls.push_back(CallNote{CallNote::What::Light, request, 0, 0, proto::to_string(end), {}, *read.light});
  }
  if (read.kept.empty()) {
    fall_back(personas, pacer, now, "failed", out);
    return;
  }
  // What they opened with lately isn't said once more (WHY§2120): the rest of the line stands, else the seed, else
  // nothing, for nobody misses a greeting they have heard.
  if (const auto o = opened_.find(l.persona); o != opened_.end()) {
    std::vector<Turn> said;
    for (const std::string& line : o->second) said.push_back(Turn{Turn::Who::Persona, line});
    std::erase_if(read.kept, [&](const Sentence& t) { return says_again(t.text, {}, said); });
    if (read.kept.empty()) {
      fall_back(personas, pacer, now, "again", out);
      return;
    }
  }
  auto pager = in.parts->pager.open(PageContext{own_words(p, l.stage_at)});
  for (Sentence& s : read.kept) {
    if (pager->push(std::move(s)) != Take::Kept) break;
  }
  pager->end();
  const Sealing first = pager->next(now);
  if (first.kind != Sealing::Kind::Page || first.page.text.empty()) {
    fall_back(personas, pacer, now, "failed", out);
    return;
  }
  l.text = first.page.text;
  l.hold_ms = first.page.hold_ms;
  l.seed = false;
  l.phase = Line::Phase::Ready;
  l.ready_at = now;
}

std::optional<OwnLines::Prepared> OwnLines::prepare(const BarkActor& a, OwnMotive m, const BarkWorld& w,
                                                    const BarkContext& ctx, const OwnIn& in, const Triggers& triggers,
                                                    const Directory& personas, const Pacer& pacer,
                                                    const Aim* aim, std::optional<Refused>* no) const {
  const auto refuse = [&](std::string why, PlayMs until) {
    if (no != nullptr) *no = Refused{trigger_id(m), a.handle, a.ref, std::move(why), until, w.now.mono, a.on_screen};
    return std::nullopt;
  };
  const Trigger* t = triggers.find(trigger_id(m));
  if (t == nullptr || t->lines != LineSource::LiveThenSeed || a.persona >= personas.size()) return std::nullopt;
  if (!own_motive(a, m)) return std::nullopt;
  const bool answer = m == OwnMotive::Answer;
  const bool greet = m == OwnMotive::GreetNpc;
  const bool deed = on_deed(m);
  if (answer && (aim == nullptr || aim->heard == nullptr)) return std::nullopt;
  if (deed && (aim == nullptr || aim->deed == nullptr)) return std::nullopt;
  if (greet && (aim == nullptr || aim->to == nullptr || !aim->to->is_persona() || aim->to->persona >= personas.size())) {
    return std::nullopt;
  }
  const Behaviour defaults;
  const Behaviour& b = ctx.behaviour != nullptr ? *ctx.behaviour : defaults;
  if (a.bodiless() && deed && !aim->to_player) return std::nullopt;  // the Tarnished alone hears it
  if (aim != nullptr && aim->to != nullptr && aim->to->bodiless()) return std::nullopt;
  const bool to_player = answer || deed ? aim->to_player : a.bodiless() || (!greet && to_tarnished(m));
  const float far_m = reach(m, to_player, b);
  if (in_talk(m, to_player) ? !notices(a, far_m) : a.dist_m > far_m) return std::nullopt;
  if (answer && w.now.mono >= aim->heard->at + kAnswerExpiryMs) return std::nullopt;
  const Mono moment_expiry = static_cast<Mono>(t->expiry_s * 1000.0f + 0.5f);
  if ((greet || deed) && w.now.mono >= aim->at + moment_expiry) return std::nullopt;
  // An NPC addressee (NPC §9.2): present, alive, never the speaker, within the speech radius and on its side; one
  // greeted is also not read asleep. A remark on a deed may be to no one.
  if ((answer && !to_player) || greet || (deed && aim->to != nullptr)) {
    const BarkActor* to = aim->to;
    if (to == nullptr || to->handle == a.handle || !to->present || to->dead || to->side != a.side ||
        dist3(to->pos, a.pos) > kSpeechM || (greet && to->asleep.value_or(false))) {
      return std::nullopt;
    }
  }
  const LineAsk ask{t, 1.0f, w.epoch, to_player};
  if (const Held h = gate(ask, a, w, ctx); h != Held::None) return refuse(std::string("gate:") + to_string(h), 0);
  Prepared out;
  out.trigger = t;
  out.key = trigger_id(m);
  if (m == OwnMotive::StageTalk) {
    const auto bk = in.host.beckon ? in.host.beckon(a.persona) : std::nullopt;
    if (!bk) return std::nullopt;
    out.stage = bk->stage;
    out.beckon = bk->text;
    out.key += ":" + out.stage;
  }
  const Persona& p = personas.persona(a.persona);
  out.pace_key = out.key + "|p:" + p.id;
  std::string reverse;  // greet_npc: the other way round's spoken key, which the pair's cooldown also reads
  if (greet) {
    // The pair's (NPC §9.1: 300 s per pair): the pacer's key names both, the spoken key the persona greeted.
    const Persona& q = personas.persona(aim->to->persona);
    out.key += ":" + q.id;
    reverse = std::string(trigger_id(m)) + ":" + p.id;
    out.pace_key = std::string(trigger_id(m)) + "|pair:" + std::min(p.id, q.id) + "/" + std::max(p.id, q.id);
  }
  const bool thought = m == OwnMotive::Autonomy && a.body == augur::Subject::Body::WithTarnished;
  const PlayMs cooldown = thought        ? PlayMs{b.autonomy.with_you_s} * 1000
                          : !t->reaction ? PlayMs{b.autonomy.period_s} * 1000  // autonomy, and a companion's two
                                         : PlayMs{b.reactions.at(*t->reaction).cooldown_s} * 1000;
  if (thought) {
    // One who is always there: from when the two last spoke, whoever began it and whatever about.
    std::optional<PlayMs> last;
    if (in.host.talked) last = in.host.talked(a.persona);
    for (const OwnMotive x : {OwnMotive::NewLand, OwnMotive::TalkEnded, OwnMotive::SawKill, OwnMotive::SawVictory}) {
      const auto pt = in.host.spoke ? in.host.spoke(a.persona, trigger_id(x)) : std::nullopt;
      if (pt && (!last || *pt > *last)) last = pt;
    }
    if (last && *last + cooldown > w.now.play) return refuse(why_word(PaceHold::Cooldown), *last + cooldown);
    // And two who are always there don't think aloud one upon the other.
    for (const BarkActor& x : w.actors) {
      if (x.handle == a.handle || !x.is_persona() || x.body != augur::Subject::Body::WithTarnished) continue;
      const auto pt = in.host.spoke ? in.host.spoke(x.persona, trigger_id(m)) : std::nullopt;
      if (pt && *pt + kThoughtsApartMs > w.now.play) return refuse(why_word(PaceHold::Cooldown), *pt + kThoughtsApartMs);
    }
  }
  if (in.host.spoke) {
    if (const auto pt = in.host.spoke(a.persona, out.key); pt && *pt + cooldown > w.now.play) {
      return refuse(why_word(PaceHold::Cooldown), *pt + cooldown);
    }
    if (greet) {
      if (const auto pt = in.host.spoke(aim->to->persona, reverse); pt && *pt + cooldown > w.now.play) {
        return refuse(why_word(PaceHold::Cooldown), *pt + cooldown);
      }
    }
  }
  PaceRequest& r = out.pace;
  r.cls = LineClass::Autonomous;
  r.priority = t->priority;
  r.event_mono = answer ? aim->heard->at : greet || deed ? aim->at : w.now.mono;
  r.deadline = answer          ? aim->heard->at + kAnswerExpiryMs
               : greet || deed ? aim->at + moment_expiry
                               : w.now.mono + kOwnReadyMs;
  r.key = out.pace_key;
  r.generic_key = false;
  r.cooldown_ms = cooldown;
  r.speaker = a.handle.raw;
  r.epoch = w.epoch;
  // Step 3: what reserve() would refuse, the cooldown key first.
  if (const PaceWhy why = pacer.why(r, w.now); why.hold != PaceHold::None) {
    return refuse(why_word(why.hold), why.until);
  }
  return out;
}

bool OwnLines::request(const BarkActor& a, OwnMotive m, const BarkWorld& w, const BarkContext& ctx, const OwnIn& in,
                       const Triggers& triggers, const Directory& personas, Pacer& pacer, OwnOut& out,
                       const Aim* aim, std::optional<Refused>* no) {
  std::optional<Prepared> pr = prepare(a, m, w, ctx, in, triggers, personas, pacer, aim, no);
  if (!pr) return false;
  PaceRequest& r = pr->pace;
  r.id = kOwnLineRequests + next_++;
  const auto res = pacer.reserve(r, w.now, m == OwnMotive::Autonomy);
  if (!res) return false;
  const Behaviour defaults;
  const Behaviour& b = ctx.behaviour != nullptr ? *ctx.behaviour : defaults;
  const Persona& p = personas.persona(a.persona);
  const std::string key = pr->key;
  const std::string stage = pr->stage;
  const std::string beckon = pr->beckon;
  const std::string pace_key = pr->pace_key;
  Line l;
  l.motive = m;
  l.persona = a.persona;
  l.speaker = a.handle;
  l.name = a.name;
  l.kind_key = a.kind_key;
  l.key = key;
  l.pace_key = pace_key;
  l.stage = stage;
  l.stage_at = in.host.stage ? in.host.stage(a.persona) : 0;
  l.reservation = *res;
  l.epoch = w.epoch;
  l.sent_at = w.now.mono;
  l.to_player = m == OwnMotive::Answer || on_deed(m) ? aim->to_player
                                                     : a.bodiless() || (m != OwnMotive::GreetNpc && to_tarnished(m));
  if (m == OwnMotive::Answer) {
    if (!aim->to_player && aim->to != nullptr) l.to_npc = aim->to->ref;
    l.expires = aim->heard->at + kAnswerExpiryMs;
  } else if (m == OwnMotive::GreetNpc) {
    l.to_npc = aim->to->ref;
    l.expires = pr->pace.deadline;  // 8 s after the arrival (the row's expiry_s)
  } else if (on_deed(m)) {
    if (!aim->to_player && aim->to != nullptr) l.to_npc = aim->to->ref;
    l.expires = pr->pace.deadline;  // the row's expiry_s after the deed
  }
  l.dist_m = a.dist_m;
  line_ = std::move(l);
  out.notes.push_back(note(BarkNote::What::Admitted, w.now.mono));
  out.notes.back().who = a.ref;
  out.notes.back().on_screen = a.on_screen;
  // The subject the autonomy task offers (NPC §4.6's rotation).
  std::string subject;
  if (m == OwnMotive::Autonomy) {
    const std::vector<std::string> subjects = p.subjects_at(in.host.stage ? in.host.stage(a.persona) : 0);
    const auto i = subject_index(subjects.size(), p.id, w.journey, p.hash,
                                 static_cast<std::uint64_t>(std::max<PlayMs>(w.now.play, 0)),
                                 std::uint64_t{a.body == augur::Subject::Body::WithTarnished ? b.autonomy.with_you_s
                                                                                            : b.autonomy.period_s} *
                                     1000);
    if (i) subject = subjects[*i];
  }
  // The others in the task's words as the speaker calls them, never by a name it doesn't know.
  std::string to, from;
  if (aim != nullptr) {
    to = aim->to_name;
    if (in.host.called && aim->to != nullptr && aim->to->is_persona()) {
      const augur::ActorRef other{augur::ActorRef::Kind::Persona, aim->to->handle,
                                  static_cast<std::uint32_t>(aim->to->persona), 0};
      to = in.host.called(a.persona, other);
    }
    if (aim->heard != nullptr) {
      from = in.host.called ? in.host.called(a.persona, aim->heard->said().speaker) : aim->heard->speaker_name;
    }
  }
  const std::uint32_t words = p.words_at(in.host.stage ? in.host.stage(a.persona) : 0);
  UnaskedTask task =
      m == OwnMotive::Answer     ? unasked_task(m, {}, {}, words, from, to)
      : m == OwnMotive::GreetNpc ? unasked_task(m, {}, {}, words, to, to)
      : on_deed(m)               ? unasked_task(m, {}, {}, words, aim->deed->about, to)
      : a.bodiless()             ? unasked_task(m, beckon, subject, words, {}, "the Tarnished")
                                 : unasked_task(m, beckon, subject, words, {}, {}, a.dist_m > kNearByM);
  if (m == OwnMotive::Answer) task.moment = aim->heard->ev.id;
  if (on_deed(m)) task.moment = aim->deed->ev.id;
  if (on_deed(m) && aim->deed->late) {
    task.motive_line = m == OwnMotive::NewLand ? late_land_line(aim->deed->about) : late_fall_line(aim->deed->about);
  }
  if (const auto o = opened_.find(a.persona); o != opened_.end()) task.before = o->second;
  std::optional<RenderedPrompt> prompt;
  if (in.speech && in.parts != nullptr && in.host.prompt) prompt = in.host.prompt(a.persona, a.handle, task);
  if (!prompt) {
    fall_back(personas, pacer, w.now.mono, "failed", out);
    return true;
  }
  line_->request = r.id;
  if (in.light != nullptr) line_->light = light_for(*in.light, p.id, prompt->messages);
  std::vector<std::string> titles = std::move(prompt->titles);
  proto::ChatRequest chat = dialogue_request(std::move(*prompt));
  // Own-initiative dialogue (ARCH §6.8): it yields to a reply, the input epoch cancels it, and past the call bound
  // the client answers BudgetSpent, which falls back to the seed.
  chat.purpose = proto::Purpose::OwnInitiative;
  out.calls.push_back(CallNote{CallNote::What::Sent, r.id, 0, 0, chat.slot, a.name, {}, {}, std::move(titles)});
  out.requests.push_back(proto::LlmRequest::chat(r.id, std::move(chat), w.epoch));
  return true;
}

// NPC §9.8: the oldest arrival whose greeting would be admitted now goes, X greeting Y, else Y greeting X; one request
// a step. An arrival stays until a request goes for it, either persona is gone, or its 8 s pass (step()).
void OwnLines::greetings(const OwnIn& in, const BarkWorld& w, const BarkContext& ctx, const Triggers& triggers,
                         const Directory& personas, Pacer& pacer, OwnOut& out) {
  for (auto it = arrivals_.begin(); it != arrivals_.end();) {
    const BarkActor* x = w.find(it->x);
    const BarkActor* y = w.find(it->y);
    if (x == nullptr || y == nullptr) {
      it = arrivals_.erase(it);
      continue;
    }
    std::optional<Refused> first;  // X's refusal: the arrival waits while it lives
    for (const auto& [a, to] : {std::pair{x, y}, std::pair{y, x}}) {
      const Aim aim{nullptr, false, to, named(*to), it->at};
      std::optional<Refused> no;
      if (request(*a, OwnMotive::GreetNpc, w, ctx, in, triggers, personas, pacer, out, &aim, &no)) {
        arrivals_.erase(it);
        return;
      }
      if (!first) first = std::move(no);
    }
    if (first) out.refused.push_back(std::move(*first));
    ++it;
  }
}

// NPC §9.2: one option's summary at its stage and what stirs it; no other text of the stage, no name.
NextSpeaker OwnLines::speaker_of(const BarkActor& a, std::string label, const OwnIn& in,
                                 const Directory& personas) const {
  NextSpeaker sp;
  sp.label = std::move(label);
  if (a.is_card()) {
    sp.summary = card_named(a.name);  // a card, as an addressee only: its label (NPC §4.5)
    return sp;
  }
  if (!a.is_persona() || a.persona >= personas.size()) return sp;
  const Persona& p = personas.persona(a.persona);
  sp.summary = p.summary_at(in.host.stage ? in.host.stage(a.persona) : 0);
  // `stirs` is no field the dialogue prompt reads, so resolved() drops it: the record's, under the player's layer.
  const nlohmann::json* st = nullptr;
  if (p.layer) {
    if (const auto it = p.layer->fields.find("stirs"); it != p.layer->fields.end()) st = &*it;
  }
  if (st == nullptr) {
    if (const auto it = p.record.find("stirs"); it != p.record.end()) st = &*it;
  }
  if (st != nullptr && st->is_array()) {
    for (const auto& x : *st) {
      if (x.is_string()) sp.stirs.push_back(x.get<std::string>());
    }
  }
  return sp;
}

void OwnLines::ask(NextSpeakerInput ni, Deciding d, const BarkWorld& w, const OwnIn& in, OwnOut& out) {
  d.request = kOwnLineRequests + next_++;
  d.deadline = w.now.mono + std::max<Mono>(in.decisions_bound_ms, 1);
  d.epoch = w.epoch;
  d.rule = ni.rule;
  // Own-initiative work (ARCH §6.8): the input epoch it was asked in goes with it.
  out.requests.push_back(proto::LlmRequest::decision(d.request, next_speaker_call(ni, in.decision_prompts), w.epoch));
  out.calls.push_back(CallNote{CallNote::What::Decision, d.request, 0, 0, std::string(proto::kDecisions), {}, {}});
  decision_calls_.push_back(d.request);
  if (decision_calls_.size() > 16) decision_calls_.erase(decision_calls_.begin());
  deciding_ = std::move(d);
}

// NPC §9.2: the greeters, nearest first, each a pair with the Tarnished under its label (A, B, … by distance), and
// silence; the nearest is the rule, and says whether the Tarnished is at hand.
void OwnLines::decide(const std::vector<std::pair<const BarkActor*, OwnMotive>>& picks, const BarkWorld& w,
                      const OwnIn& in, const Directory& personas, OwnOut& out) {
  NextSpeakerInput ni;
  ni.moment = motive_line(OwnMotive::GreetPlayer, {}, {}, {}, !picks.empty() && picks.front().first->dist_m > kNearByM);
  Deciding d;
  d.motive = OwnMotive::GreetPlayer;
  for (std::size_t i = 0; i < picks.size() && i + 1 < kNextSpeakerMaxOptions; ++i) {
    const BarkActor& a = *picks[i].first;
    NextSpeaker sp = speaker_of(a, std::string(1, static_cast<char>('A' + i)), in, personas);
    ni.pairs.push_back(NextSpeakerPair{sp.label, sp.label, "the Tarnished"});
    d.options.push_back(Deciding::Option{sp.label, a.handle, picks[i].second, true, {}});
    ni.speakers.push_back(std::move(sp));
  }
  ni.rule = ni.pairs.front().key;
  ask(std::move(ni), std::move(d), w, in, out);
}

// NPC §9.8, §9.2 (O97): the oldest heard line not yet taken whose moment admits a line now. Its answerers: the
// addressee alone if it has one (a persona; none for the Tarnished or a card), else the personas that heard it within
// the speech radius of its speaker and on its side, nearest first. Their legal pairs, in §9.2's order: the rules' pair
// (the nearest answerer to the heard speaker), each other answerer to it, each to the Tarnished, then each to another
// NPC that heard the line, nearest addressee first; at most 11. One pair, or no decision to be had: the first goes.
void OwnLines::answers(const OwnIn& in, const BarkWorld& w, const BarkContext& ctx, const Triggers& triggers,
                       const Directory& personas, Pacer& pacer, OwnOut& out) {
  if (in.heard == nullptr || triggers.find(trigger_id(OwnMotive::Answer)) == nullptr) return;
  for (const HeardLine& hl : in.heard->lines()) {
    if (heard_seen_.count(hl.ev.id) != 0 || w.now.mono >= hl.until) continue;
    const augur::NpcSaid& s = hl.said();
    const BarkActor* sp = w.find(s.speaker.handle);
    const auto heard_by = [&](const BarkActor& a) {
      if (s.speaker.kind == augur::ActorRef::Kind::Persona && s.speaker.id == a.persona) return false;  // their own
      return a.is_persona() && a.present && !a.dead && !a.bodiless() && a.handle != s.speaker.handle &&
             augur::visible_to(hl.ev, augur::PersonaId{static_cast<std::uint32_t>(a.persona)});
    };
    std::vector<const BarkActor*> answerers;
    if (s.to) {
      if (s.to->kind != augur::ActorRef::Kind::Persona) {
        heard_seen_.insert(hl.ev.id);  // the Tarnished's to answer, or a card's (from its pools)
        continue;
      }
      if (const BarkActor* a = w.find(s.to->handle); a != nullptr && heard_by(*a)) answerers.push_back(a);
    } else if (sp != nullptr) {
      for (const BarkActor& a : w.actors) {
        if (heard_by(a) && a.side == sp->side && dist3(a.pos, sp->pos) <= kSpeechM) answerers.push_back(&a);
      }
      std::sort(answerers.begin(), answerers.end(), [&](const BarkActor* x, const BarkActor* y) {
        const float dx = dist3(x->pos, sp->pos), dy = dist3(y->pos, sp->pos);
        return dx < dy || (dx == dy && x->handle.raw < y->handle.raw);
      });
    }
    std::vector<Pair> pairs;
    std::optional<Refused> first;  // the rules' pair's refusal, or the next one's
    for (std::size_t i = 0; i < answerers.size(); ++i) {
      const BarkActor& a = *answerers[i];
      const float from = sp != nullptr ? dist3(a.pos, sp->pos) : 0.0f;
      const auto legal = [&](Aim aim, int order, float dist) {
        aim.heard = &hl;
        if (prepare(a, OwnMotive::Answer, w, ctx, in, triggers, personas, pacer, &aim, first ? nullptr : &first)) {
          pairs.push_back(Pair{&a, std::move(aim), order, dist, i});
        }
      };
      if (sp != nullptr) legal(Aim{nullptr, false, sp, hl.speaker_name}, 0, from);
      legal(Aim{nullptr, true, nullptr, "the Tarnished"}, 1, from);
      for (const BarkActor& o : w.actors) {
        if (o.handle == a.handle || o.handle == s.speaker.handle || (!o.is_persona() && !o.is_card())) continue;
        if (o.bodiless()) continue;
        if (same_person(o, a) || (sp != nullptr && same_person(o, *sp))) continue;
        if (sp != nullptr && dist3(o.pos, sp->pos) > kSpeechM) continue;
        legal(Aim{nullptr, false, &o, named(o)}, 2, dist3(o.pos, a.pos));
      }
    }
    if (pairs.empty()) {  // nothing admits a line now (the gap, say): the line waits while it lives
      if (first) out.refused.push_back(std::move(*first));
      continue;
    }
    heard_seen_.insert(hl.ev.id);
    in_order(pairs);
    if (pairs.size() == 1 || !in.speech || !in.decisions || in.parts == nullptr) {
      for (const Pair& pr : pairs) {
        if (request(*pr.a, OwnMotive::Answer, w, ctx, in, triggers, personas, pacer, out, &pr.aim)) return;
      }
      continue;
    }
    // The decision: the moment the heard line as block 9 would quote it, under labels.
    Deciding d;
    d.heard = hl;
    put(pairs, OwnMotive::Answer, sp,
        [&](const LabelOf& label) {
          const BarkActor* t = s.to ? w.find(s.to->handle) : nullptr;
          return heard_line(sp != nullptr ? label(*sp) : std::string("Someone"),
                            t != nullptr ? label(*t) : std::string(), s.text != nullptr ? *s.text : std::string());
        },
        std::move(d), w, in, personas, out);
    return;
  }
}

void OwnLines::in_order(std::vector<Pair>& pairs) {
  std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& x, const Pair& y) {
    if (x.order != y.order) return x.order < y.order;
    if (x.order == 2) return x.dist < y.dist || (x.dist == y.dist && x.rank < y.rank);
    return x.rank < y.rank;
  });
  if (pairs.size() > kNextSpeakerMaxOptions - 1) pairs.resize(kNextSpeakerMaxOptions - 1);
}

void OwnLines::put(const std::vector<Pair>& pairs, OwnMotive m, const BarkActor* heard,
                   const std::function<std::string(const LabelOf&)>& moment, Deciding d, const BarkWorld& w,
                   const OwnIn& in, const Directory& personas, OwnOut& out) {
  NextSpeakerInput ni;
  d.motive = m;
  std::map<std::uint64_t, std::string> labels;
  const auto label_of = [&](const BarkActor& x, bool speaker) {
    if (const auto it = labels.find(x.handle.raw); it != labels.end()) return it->second;
    std::string l(1, static_cast<char>('A' + labels.size()));
    labels.emplace(x.handle.raw, l);
    NextSpeaker n = speaker_of(x, l, in, personas);
    if (speaker) {
      ni.speakers.push_back(std::move(n));
    } else {
      n.stirs.clear();
      ni.others.push_back(std::move(n));
    }
    return l;
  };
  std::map<std::uint64_t, int> pairs_of;
  for (const Pair& pr : pairs) {
    label_of(*pr.a, true);
    ++pairs_of[pr.a->handle.raw];
  }
  const bool one_each = std::all_of(pairs_of.begin(), pairs_of.end(), [](const auto& x) { return x.second == 1; });
  if (heard != nullptr) label_of(*heard, false);
  for (std::size_t i = 0; i < pairs.size(); ++i) {
    const Pair& pr = pairs[i];
    const std::string who = label_of(*pr.a, true);
    const std::string to = pr.aim.to_player          ? std::string("the Tarnished")
                           : pr.aim.to != nullptr ? label_of(*pr.aim.to, false)
                                                  : std::string();  // a remark to no one
    const std::string key = one_each ? who : std::to_string(i + 1);
    ni.pairs.push_back(NextSpeakerPair{key, who, to});
    d.options.push_back(Deciding::Option{key, pr.a->handle, m, pr.aim.to_player,
                                         pr.aim.to != nullptr ? pr.aim.to->handle : proto::ChrHandle{}});
  }
  ni.moment = moment([&](const BarkActor& x) { return label_of(x, false); });
  ni.rule = ni.pairs.front().key;
  ask(std::move(ni), std::move(d), w, in, out);
}

// NPC §9.2 (O97): the personas that saw the deed, nearest it first (a kill's witnesses are kept so; a great foe's fall by
// their distance from the Tarnished), and that no fight has had in the last 30 s for a kill: one in it has the combat
// line (foe_fell). Their legal pairs: each to no one, which is the rule; each to the Tarnished; each to another persona
// that saw it. The moment is told once, and the older deeds go with it.
void OwnLines::remarks(const OwnIn& in, const BarkWorld& w, const BarkContext& ctx, const Triggers& triggers,
                       const Directory& personas, Pacer& pacer, OwnOut& out) {
  if (in.deeds == nullptr) return;
  std::vector<const Deed*> deeds;
  for (const Deed& d : in.deeds->deeds()) {
    if (deeds_seen_.count(d.ev.id) == 0) deeds.push_back(&d);
  }
  const auto won = [](const Deed& d) { return std::holds_alternative<augur::BossFightEnded>(d.ev.kind); };
  std::stable_sort(deeds.begin(), deeds.end(), [&](const Deed* x, const Deed* y) {
    if (won(*x) != won(*y)) return won(*x);
    return x->at > y->at;
  });
  for (const Deed* deed : deeds) {
    const bool land = std::holds_alternative<augur::PlaceEntered>(deed->ev.kind);
    const OwnMotive m = deed->visit                 ? OwnMotive::Visit
                        : won(*deed)                ? OwnMotive::SawVictory
                        : land                      ? OwnMotive::NewLand
                        : companions_moment(*deed) ? OwnMotive::TalkEnded
                                                    : OwnMotive::SawKill;
    const auto* kill = std::get_if<augur::KilledNear>(&deed->ev.kind);
    const auto place = [&](const BarkActor& a) {
      if (kill == nullptr) return std::size_t{0};
      const auto it = std::find(kill->witnesses.begin(), kill->witnesses.end(),
                                augur::PersonaId{static_cast<std::uint32_t>(a.persona)});
      return static_cast<std::size_t>(it - kill->witnesses.begin());
    };
    std::vector<const BarkActor*> saw;
    for (const BarkActor& a : w.actors) {
      if (!a.is_persona() || !a.present || a.dead ||
          !augur::seen_by(deed->ev, augur::PersonaId{static_cast<std::uint32_t>(a.persona)})) {
        continue;
      }
      const bool lately = a.engaged_last != 0 && w.now.mono - a.engaged_last <= kEngagedRecentMs;
      if (a.engaged || (kill != nullptr && lately)) continue;
      saw.push_back(&a);
    }
    std::sort(saw.begin(), saw.end(), [&](const BarkActor* x, const BarkActor* y) {
      const std::size_t px = place(*x), py = place(*y);
      if (px != py) return px < py;
      return x->dist_m < y->dist_m || (x->dist_m == y->dist_m && x->handle.raw < y->handle.raw);
    });
    std::vector<Pair> pairs;
    std::optional<Refused> first;
    for (std::size_t i = 0; i < saw.size(); ++i) {
      const BarkActor& a = *saw[i];
      // One person, one voice: the nearest of two bodies.
      if (std::any_of(saw.begin(), saw.begin() + static_cast<std::ptrdiff_t>(i),
                      [&](const BarkActor* o) { return same_person(*o, a); })) {
        continue;
      }
      const auto legal = [&](bool to_player, const BarkActor* to, std::string to_name, int order, float dist) {
        const Aim aim{nullptr, to_player, to, std::move(to_name), deed->at, deed};
        if (prepare(a, m, w, ctx, in, triggers, personas, pacer, &aim, first ? nullptr : &first)) {
          pairs.push_back(Pair{&a, aim, order, dist, i});
        }
      };
      legal(false, nullptr, {}, 0, 0);
      legal(true, nullptr, "the Tarnished", 1, 0);
      for (const BarkActor* o : saw) {
        if (o->handle != a.handle && !same_person(*o, a) && !a.bodiless() && !o->bodiless()) {
          legal(false, o, named(*o), 2, dist3(o->pos, a.pos));
        }
      }
    }
    // A person who saw it goes before a companion with no body (O242), who is then no option at all.
    if (std::any_of(pairs.begin(), pairs.end(), [](const Pair& p) { return !p.a->bodiless(); })) {
      std::erase_if(pairs, [](const Pair& p) { return p.a->bodiless(); });
    }
    if (pairs.empty()) {  // nothing admits a remark now (the banner, the gap, say): the deed waits while it lives
      if (first) out.refused.push_back(std::move(*first));
      continue;
    }
    for (const Deed* d : deeds) {
      if (d == deed || (!d->visit && !deed->visit)) deeds_seen_.insert(d->ev.id);  // a visit's is its own alone
    }
    in_order(pairs);
    if (pairs.size() == 1 || !in.speech || !in.decisions || in.parts == nullptr) {
      for (const Pair& pr : pairs) {
        if (request(*pr.a, m, w, ctx, in, triggers, personas, pacer, out, &pr.aim)) return;
      }
      return;
    }
    Deciding d;
    d.deed = *deed;
    std::string what = deed->line + ".";  // a fragment as block 9 has it, here a sentence of its own
    if (what[0] >= 'a' && what[0] <= 'z') what[0] = static_cast<char>(what[0] - 'a' + 'A');
    put(pairs, m, nullptr, [&](const LabelOf&) { return what; }, std::move(d), w, in, personas, out);
    return;
  }
}

// Nobody speaks on in a scene, after its place is gone, once dead, or into the game's own talk beside them.
bool OwnLines::hushed(const BarkWorld& w, proto::ChrHandle speaker, std::uint64_t epoch) {
  if (w.hud_hidden || w.epoch != epoch) return true;
  const BarkActor* sp = w.find(speaker);
  if (sp == nullptr) return false;
  return sp->dead || (w.native_talk && w.player_pos && dist3(sp->pos, *w.player_pos) <= kScriptedNearM);
}

void OwnLines::give_voice(const OwnIn& in) {
  if (!line_ || line_->phase != Line::Phase::Ready || line_->voice_asked) return;
  Line& l = *line_;
  l.voice_asked = true;
  std::string id = in.voiced ? in.voiced(l.persona) : std::string();
  if (id.empty()) return;
  l.voiced = std::make_unique<Voiced>(voices_.last(), std::move(id), companion_of(l.speaker) ? proto::ChrHandle{} : l.speaker);
  l.voiced->unasked();
  l.voiced->text(l.text, true);
}

void OwnLines::hear(const OwnIn& in, const BarkWorld& w) {
  const Mono now = w.now.mono;
  if (in.voice != nullptr) {
    if (line_ && line_->voiced) line_->voiced->told(in.voice->lines);
    for (Aloud& a : aloud_) a.voiced->told(in.voice->lines);
  }
  if (line_ && line_->voiced && line_->phase == Line::Phase::Shown && hushed(w, line_->speaker, line_->epoch)) {
    line_->voiced.reset();
  }
  const std::size_t was = aloud_.size();
  std::erase_if(aloud_, [&](Aloud& a) { return hushed(w, a.speaker, a.epoch) || a.voiced->over(a.all, a.shown_at, 0, now); });
  // The line that waited for them has a moment left of its own.
  if (was != 0 && aloud_.empty() && line_ && line_->expires != 0) line_->expires = std::max(line_->expires, now + kAfterVoiceMs);
}

void OwnLines::publish(const BarkWorld& w, const BarkContext& ctx) {
  Line& l = *line_;
  l.view = kOwnViewIds + ++next_view_;
  l.published_at = w.now.mono;
  l.phase = Line::Phase::Showing;
  if (l.to_player) {
    proto::PageView v;
    v.id = proto::PageId{0, l.view, 0};
    v.kind = proto::PageKind::Speech;
    v.surface = proto::Surface::LowerThird;
    v.speaker = l.name;
    v.text = l.text;
    v.count = 1;
    v.last = true;
    v.hold_ms = l.hold_ms;
    if (!companion_of(l.speaker)) v.body = l.speaker;  // Floating Text (O257): over no one's head without a body
    page_ = std::move(v);
    page_until_ = w.now.mono + kOwnDrawMs + l.hold_ms;
  } else {
    proto::BarkView v;
    v.id = l.view;
    v.speaker = l.speaker;
    v.name = l.name;
    v.text = l.text;
    v.surface = ctx.behaviour == nullptr || ctx.behaviour->features.labels ? proto::BarkSurface::Label
                                                                           : proto::BarkSurface::Feed;
    v.deadline_ms = w.now.mono + kOwnDrawMs;
    v.epoch = l.epoch;
    v.hold_ms = label_hold_ms(l.text);
    if (l.voiced && l.voiced->length_ms() != 0) {
      v.hold_ms = std::max(v.hold_ms, l.voiced->length_ms() + static_cast<std::uint32_t>(Voiced::kAfterMs));
    }
    view_ = std::move(v);
    view_until_ = w.now.mono + kOwnDrawMs + kFeedHoldMs;
  }
}

void OwnLines::shown(Mono at, OwnOut& out) {
  Line& l = *line_;
  l.phase = Line::Phase::Shown;
  l.shown_at = at;
  blocked_.erase(l.pace_key);
  std::vector<std::string>& opened = opened_[l.persona];
  opened.push_back(l.text);
  if (opened.size() > kOpenedKept) opened.erase(opened.begin());
  out.notes.push_back(note(BarkNote::What::Shown, at));
  out.said.push_back(
      OwnSaid{l.persona, l.speaker, augur_motive(l.motive), l.key, l.text, l.to_player, l.to_npc, l.seed, at});
  if (l.voiced) l.voiced->up(whole(l.text), at);
  if (l.to_player) {
    answer_ = OwnAnswer{l.persona, l.speaker, l.name, l.text, l.view,
                        at + (l.motive == OwnMotive::Visit ? VisitTimes::kStayMs : kAnswerMs)};
    page_until_ = at + l.hold_ms;
  } else {
    // A label line is let go once shown, its label kept to the feed's 4 s, so that an answer may follow it.
    if (view_) {
      view_->shown = true;
      const Mono until = at + std::max<Mono>(kFeedHoldMs, view_->hold_ms);
      after_.emplace_back(std::move(*view_), until);
    }
    if (l.voiced) aloud_.push_back(Aloud{std::move(l.voiced), whole(l.text), l.speaker, l.epoch, at});
    view_.reset();
    line_.reset();
  }
}

OwnOut OwnLines::step(const OwnIn& in, const BarkWorld& w, const BarkContext& ctx,
                      const std::vector<augur::Event>* events, const Triggers* triggers, const Directory* personas,
                      Pacer& pacer) {
  OwnOut out;
  out.cancels = std::move(cancel_);
  cancel_.clear();
  const Mono now = w.now.mono;
  const Behaviour defaults;
  const Behaviour& b = ctx.behaviour != nullptr ? *ctx.behaviour : defaults;
  const float talk = b.range.talk_m;
  if (answer_ && now >= answer_->until) answer_.reset();
  hear(in, w);
  // Released labels end with the feed's 4 s, a conversation or a new input epoch; taken heard lines leave with the
  // ring's.
  std::erase_if(after_, [&](const auto& v) {
    return now >= v.second || w.conversation_open || w.epoch != v.first.epoch;
  });
  if (in.heard != nullptr) {
    std::erase_if(heard_seen_, [&](const augur::EventId& id) {
      return std::none_of(in.heard->lines().begin(), in.heard->lines().end(),
                          [&](const HeardLine& l) { return l.ev.id == id; });
    });
  } else {
    heard_seen_.clear();
  }
  if (in.deeds != nullptr) {
    std::erase_if(deeds_seen_, [&](const augur::EventId& id) {
      return std::none_of(in.deeds->deeds().begin(), in.deeds->deeds().end(),
                          [&](const Deed& d) { return d.ev.id == id; });
    });
  } else {
    deeds_seen_.clear();
  }
  // greet_npc's moments live their row's expiry_s (8 s) from the arrival; none without the row.
  {
    const Trigger* gt = triggers != nullptr ? triggers->find(trigger_id(OwnMotive::GreetNpc)) : nullptr;
    const Mono life = gt != nullptr ? static_cast<Mono>(gt->expiry_s * 1000.0f + 0.5f) : 0;
    std::erase_if(arrivals_, [&](const Arrival& x) { return now >= x.at + life; });
  }
  // This step's edges, by handle.
  std::set<std::uint64_t> came, ticks;
  std::set<std::size_t> staged;
  if (events != nullptr) {
    for (const augur::Event& ev : *events) {
      if (const auto* c = std::get_if<augur::CameNear>(&ev.kind)) {
        if (c->other.kind == augur::ActorRef::Kind::Player) {
          came.insert(c->subject.handle.raw);
        } else if (c->subject.kind == augur::ActorRef::Kind::Persona && c->other.kind == augur::ActorRef::Kind::Persona) {
          arrivals_.push_back(Arrival{c->subject.handle, c->other.handle, ev.t_mono_ms});  // greet_npc's moment
        }
      }
      if (const auto* t = std::get_if<augur::AutonomyTick>(&ev.kind)) ticks.insert(t->subject.handle.raw);
      if (const auto* s = std::get_if<augur::StageChanged>(&ev.kind)) staged.insert(s->persona.index);
    }
  }
  // The surfaces' answers.
  if (line_ && line_->phase == Line::Phase::Showing && in.ui != nullptr) {
    if (const auto* p = std::get_if<proto::UiEvent::PageShown>(&in.ui->event);
        p != nullptr && p->page.conv == 0 && p->page.reply == line_->view) {
      shown(static_cast<Mono>(p->t_ms), out);
    } else if (const auto* s = std::get_if<proto::UiEvent::BarkShown>(&in.ui->event);
               s != nullptr && s->id == line_->view) {
      shown(static_cast<Mono>(s->t_ms), out);
    } else if (const auto* x = std::get_if<proto::UiEvent::BarkDropped>(&in.ui->event);
               x != nullptr && x->id == line_->view) {
      view_.reset();
      discard(pacer, now, proto::to_string(x->reason), out);
    }
  }
  // The model's answer.
  if (line_ && line_->phase == Line::Phase::Calling && in.llm != nullptr && in.llm->id == line_->request &&
      personas != nullptr) {
    switch (in.llm->kind) {
      case proto::EventKind::Delta:
        line_->raw += in.llm->text;
        break;
      case proto::EventKind::Reset:
        line_->raw.clear();
        break;
      case proto::EventKind::Ended:
        if (in.llm->error() == proto::ErrorClass::None) {
          finish(in, *personas, pacer, now, out);
        } else {
          fall_back(*personas, pacer, now, "failed", out);
        }
        break;
      default:
        break;
    }
  }
  // NPC §9.2: each next-speaker call's end, its pick taken or not (a late one was let go), for its row; and the pick,
  // or the rule once the call is late. A new input epoch or a conversation ends the moment: no line.
  if (in.llm != nullptr && in.llm->kind == proto::EventKind::Ended && in.llm->pick) {
    if (const auto it = std::find(decision_calls_.begin(), decision_calls_.end(), in.llm->id);
        it != decision_calls_.end()) {
      decision_calls_.erase(it);
      out.decided.push_back(*in.llm->pick);
    }
  }
  std::optional<std::string> picked;
  if (deciding_) {
    if (in.llm != nullptr && in.llm->id == deciding_->request && in.llm->kind == proto::EventKind::Ended) {
      picked = in.llm->pick ? in.llm->pick->key : deciding_->rule;
    } else if (w.epoch != deciding_->epoch || w.conversation_open) {
      out.cancels.push_back(deciding_->request);
      deciding_.reset();
    } else if (now >= deciding_->deadline) {
      out.cancels.push_back(deciding_->request);
      picked = deciding_->rule;
    }
  }
  // An unshown line yields (NPC §5.9), and a ready one lives 30 s within the ring while its motive holds.
  if (line_ && line_->phase != Line::Phase::Shown) {
    const BarkActor* sp = w.find(line_->speaker);
    const float d = sp != nullptr ? sp->dist_m : 1e9f;
    const bool away = sp == nullptr || !sp->present;
    if (!away) line_->dist_m = d;
    if (!away) {
      line_->away_at.reset();
    } else if (!line_->away_at) {
      line_->away_at = now;
    }
    std::optional<std::string> why;
    if (w.epoch != line_->epoch) {
      why = "epoch";
    } else if (w.conversation_open) {
      why = "conversation";
    } else if ((sp != nullptr && sp->dead) ||
               (away && (line_->phase == Line::Phase::Showing || now - *line_->away_at >= kOwnAwayMs))) {
      why = "gone";
    } else if (!away && w.native_talk && w.player_pos && dist3(sp->pos, *w.player_pos) <= kScriptedNearM) {
      why = "native_talk";
    } else if (w.hud_hidden && line_->phase == Line::Phase::Showing) {
      why = "hud";  // one not yet shown waits at its gate
    } else if (line_->expires != 0 && now >= line_->expires && aloud_.empty() && line_->phase != Line::Phase::Showing) {
      why = "expired";  // an answer, 8 s after the line it answers; a remark, its row's time after the deed
    } else if (line_->phase == Line::Phase::Calling && now - line_->sent_at >= kOwnCallMs) {
      // A timeout: the call is cancelled, and the motive falls back.
      out.cancels.push_back(line_->request);
      line_->request = 0;
      if (personas != nullptr) {
        fall_back(*personas, pacer, now, "failed", out);
      } else {
        why = "failed";
      }
    } else if (line_->phase == Line::Phase::Ready) {
      const bool ring = d <= kept(line_->motive, line_->to_player, b);
      if (now - line_->ready_at > kOwnReadyMs) {
        why = "expired";
      } else if (!away && !ring) {
        why = "ring";
      } else if (line_->motive == OwnMotive::StageTalk) {
        const auto bk = in.host.beckon ? in.host.beckon(line_->persona) : std::nullopt;
        if (!bk || bk->stage != line_->stage) why = "motive";
      }
    } else if (line_->phase == Line::Phase::Showing && now >= line_->published_at + kOwnDrawMs) {
      why = "late";
    }
    if (why) {
      if (line_ && line_->phase == Line::Phase::Showing) {
        page_.reset();
        view_.reset();
      }
      if (line_) discard(pacer, now, *why, out);
    }
  }
  // The rings, and the edges they give.
  struct Edge {
    const BarkActor* actor;
    bool ring = false, came = false, staged = false, tick = false;
  };
  std::vector<Edge> edges;
  std::set<std::uint64_t> present;
  for (const BarkActor& a : w.actors) {
    if (!a.is_persona() || !a.present) continue;
    present.insert(a.handle.raw);
    Track& t = tracks_[a.handle.raw];
    const bool sees = notices(a, talk);
    const bool in_ring = sees || (t.in_ring && a.dist_m <= talk + kVisitAddM);
    Edge e{&a};
    // One who travels with the Tarnished is always there: no ring is entered, and nobody comes near.
    const bool with = a.body == augur::Subject::Body::WithTarnished;
    e.ring = in_ring && !t.in_ring && !with;
    t.in_ring = in_ring;
    // One who came near unseen is noticed as they come into view.
    t.came = (t.came && a.dist_m <= talk + kVisitAddM) || came.count(a.handle.raw) != 0;
    e.came = t.came && sees;
    if (e.came) t.came = false;
    e.staged = in_ring && staged.count(a.persona) != 0;
    e.tick = sees && ticks.count(a.handle.raw) != 0;
    if (e.ring || e.came || e.staged || e.tick) edges.push_back(e);
  }
  std::erase_if(tracks_, [&](const auto& t) { return present.count(t.first) == 0; });
  give_voice(in);
  // A ready line is said at once from where its speaker stands; one to the Tarnished waits for the lower third.
  if (line_ && line_->phase == Line::Phase::Ready) {
    const BarkActor* sp = line_->away_at ? nullptr : w.find(line_->speaker);
    bool show = false;
    if (sp != nullptr) {
      const float m = kept(line_->motive, line_->to_player, b);
      show = in_talk(line_->motive, line_->to_player) ? notices(*sp, m) : sp->dist_m <= m;
      if (line_->to_player && (!in.page_free || page_)) show = false;
    }
    // One at a time aloud, and its own voice waited for, but no longer than the line itself is good.
    const Mono good = line_->ready_at + kOwnReadyMs;
    const Mono by = line_->expires != 0 ? std::min(line_->expires, good) : good;
    const Mono wait = now + kOwnVoiceLeftMs >= by ? 0 : kOwnVoiceMs;
    if (show && !aloud_.empty()) show = false;
    if (show && line_->voiced && !line_->voiced->ready(whole(line_->text), now, wait)) show = false;
    if (show && triggers != nullptr) {
      const Trigger* tr = triggers->find(trigger_id(line_->motive));
      const LineAsk ask{tr, 1.0f, line_->epoch, line_->to_player};
      const Held h = tr != nullptr ? gate(ask, *sp, w, ctx, GateAt::Display) : Held::Allowed;
      if (h == Held::GameFirst) {
        // The game may be about to speak for them: the line waits, for as long as it is good.
      } else if (h != Held::None) {
        discard(pacer, now, h == Held::Epoch ? std::string("epoch") : std::string("gate:") + to_string(h), out);
      } else if (!pacer.shown(line_->reservation, w.now)) {
        // The gap, checked again at display: refused, the reservation ended with no line.
        out.notes.push_back(note(BarkNote::What::Dropped, now, "gap"));
        blocked_.insert(line_->pace_key);
        line_.reset();
      } else {
        publish(w, ctx);
      }
    }
  }
  // A shown line's display ends with its hold; then the next may come.
  if (line_ && line_->phase == Line::Phase::Shown) {
    if (line_->voiced ? line_->voiced->over(whole(line_->text), line_->shown_at, line_->hold_ms, now)
                      : now >= (line_->to_player ? page_until_ : view_until_)) {
      page_.reset();
      view_.reset();
      line_.reset();
    } else if (w.conversation_open || w.hud_hidden || w.epoch != line_->epoch) {
      // The conversation takes the lower third, or a scene the picture; the line was committed already. What is being
      // said to one who now speaks to them ends with its sentence.
      if (line_->voiced && w.conversation_open && !hushed(w, line_->speaker, line_->epoch)) {
        line_->voiced->cut();
        aloud_.push_back(Aloud{std::move(line_->voiced), whole(line_->text), line_->speaker, line_->epoch, line_->shown_at});
      }
      page_.reset();
      view_.reset();
      line_.reset();
    }
  }
  // The next speaker picked (NPC §9.2): its request goes as any, its checks made again; silence, or a pick no longer
  // admitted, ends the moment with no line.
  if (picked) {
    const Deciding d = std::move(*deciding_);
    deciding_.reset();
    const Deciding::Option* o = nullptr;
    for (const Deciding::Option& x : d.options) {
      if (x.key == *picked) o = &x;
    }
    const BarkActor* a = o != nullptr ? w.find(o->speaker) : nullptr;
    bool sent = false;
    if (a != nullptr && !line_ && triggers != nullptr && personas != nullptr && personas->size() != 0) {
      if (o->motive == OwnMotive::Answer && d.heard) {
        // An answer's pick: its addressee as the pair named it, its checks made again.
        Aim aim{&*d.heard, o->to_player, o->to_player ? nullptr : w.find(o->to), "the Tarnished"};
        if (!o->to_player) {
          aim.to_name = aim.to == nullptr                       ? std::string()
                        : aim.to->handle == d.heard->said().speaker.handle ? d.heard->speaker_name
                                                                            : named(*aim.to);
        }
        if (o->to_player || aim.to != nullptr) {
          sent = request(*a, o->motive, w, ctx, in, *triggers, *personas, pacer, out, &aim);
        }
      } else if (on_deed(o->motive) && d.deed) {
        // A remark's pick: to the Tarnished, to another that saw it, if it is still there, or to no one.
        Aim aim{nullptr, o->to_player, nullptr, o->to_player ? std::string("the Tarnished") : std::string(),
                d.deed->at, &*d.deed};
        const bool other = o->to != proto::ChrHandle{};
        if (other) aim.to = w.find(o->to);
        if (aim.to != nullptr) aim.to_name = named(*aim.to);
        if (!other || aim.to != nullptr) {
          sent = request(*a, o->motive, w, ctx, in, *triggers, *personas, pacer, out, &aim);
        }
      } else {
        sent = request(*a, o->motive, w, ctx, in, *triggers, *personas, pacer, out);
      }
    }
    if (!sent) {
      BarkNote n;
      n.what = BarkNote::What::Dropped;
      n.trigger = trigger_id(d.motive);
      if (o != nullptr) n.speaker = o->speaker;
      n.cls = LineClass::Autonomous;
      n.at = now;
      n.why = *picked == kSilenceKey ? "decided:silence" : "decided:held";
      out.notes.push_back(std::move(n));
    }
  }
  // What a companion who comes at the graces kept for the next one goes before the greeting there.
  if (!line_ && !deciding_ && !picked && triggers != nullptr && personas != nullptr && in.deeds != nullptr &&
      std::any_of(in.deeds->deeds().begin(), in.deeds->deeds().end(),
                  [&](const Deed& d) { return d.late && deeds_seen_.count(d.ev.id) == 0; })) {
    remarks(in, w, ctx, *triggers, *personas, pacer, out);
  }
  // New requests: one a step, the nearest persona's edge first, its motives in priority order; two or more greeters
  // and no quest business, the next-speaker decision (NPC §9.2).
  if (!line_ && !deciding_ && !picked && triggers != nullptr && personas != nullptr && personas->size() != 0) {
    std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) {
      return a.actor->dist_m < b.actor->dist_m ||
             (a.actor->dist_m == b.actor->dist_m && a.actor->handle.raw < b.actor->handle.raw);
    });
    std::vector<std::pair<const BarkActor*, OwnMotive>> picks;  // each edge's first motive that would be admitted
    for (const Edge& e : edges) {
      const BarkActor& a = *e.actor;
      // One person, one voice: the nearest of two bodies.
      if (std::any_of(picks.begin(), picks.end(), [&](const auto& x) { return same_person(*x.first, a); })) continue;
      const Persona& p = personas->persona(std::min(a.persona, personas->size() - 1));
      const auto blocked_for = [&](OwnMotive m) {
        if (!e.ring || e.came || e.staged || e.tick) return false;  // only ring entry is held back
        std::string key = trigger_id(m);
        if (m == OwnMotive::StageTalk) {
          const auto bk = in.host.beckon ? in.host.beckon(a.persona) : std::nullopt;
          if (!bk) return true;
          key += ":" + bk->stage;
        }
        return blocked_.count(key + "|p:" + p.id) != 0;
      };
      std::vector<OwnMotive> motives;
      if (e.ring || e.came) {
        motives = {OwnMotive::StageTalk, OwnMotive::GreetPlayer};
      } else if (e.staged) {
        motives = {OwnMotive::StageTalk};
      }
      if (e.tick) {
        if (std::find(motives.begin(), motives.end(), OwnMotive::StageTalk) == motives.end()) {
          motives.push_back(OwnMotive::StageTalk);
        }
        motives.push_back(OwnMotive::Autonomy);
      }
      std::vector<Refused> refused;  // each motive refused, told only when none of them was admitted
      bool picked_one = false;
      for (const OwnMotive m : motives) {
        if (blocked_for(m)) continue;
        std::optional<Refused> no;
        if (prepare(a, m, w, ctx, in, *triggers, *personas, pacer, nullptr, &no)) {
          picks.emplace_back(&a, m);
          picked_one = true;
          break;
        }
        if (no) refused.push_back(std::move(*no));
      }
      if (!picked_one) std::move(refused.begin(), refused.end(), std::back_inserter(out.refused));
    }
    // A person who stands there goes before a companion with no body (O242).
    if (std::any_of(picks.begin(), picks.end(), [](const auto& p) { return !p.first->bodiless(); })) {
      std::erase_if(picks, [](const auto& p) { return p.first->bodiless(); });
    }
    const auto greeters = std::count_if(picks.begin(), picks.end(),
                                        [](const auto& p) { return p.second == OwnMotive::GreetPlayer; });
    const bool business = std::any_of(picks.begin(), picks.end(),
                                      [](const auto& p) { return p.second == OwnMotive::StageTalk; });
    if (greeters >= 2 && !business && in.speech && in.decisions && in.parts != nullptr) {
      std::vector<std::pair<const BarkActor*, OwnMotive>> greet;
      for (const auto& p : picks) {
        if (p.second == OwnMotive::GreetPlayer) greet.push_back(p);
      }
      decide(greet, w, in, *personas, out);
    } else {
      for (const auto& [a, m] : picks) {
        if (request(*a, m, w, ctx, in, *triggers, *personas, pacer, out)) break;
      }
    }
    // Then an answer to a heard line (NPC §9.8; `answer` is below quest business and the greeting in priority), then a
    // remark on a deed just seen, then a greeting between personas (`greet_npc`, below both).
    if (!line_ && !deciding_) answers(in, w, ctx, *triggers, *personas, pacer, out);
    if (!line_ && !deciding_) remarks(in, w, ctx, *triggers, *personas, pacer, out);
    if (!line_ && !deciding_) greetings(in, w, ctx, *triggers, *personas, pacer, out);
  }
  if (page_ && (!line_ || line_->phase == Line::Phase::Showing || line_->phase == Line::Phase::Shown)) {
    out.page = page_;
  }
  for (const auto& v : after_) out.views.push_back(v.first);
  if (view_) out.views.push_back(*view_);
  give_voice(in);  // a seed is ready in the step that asked for it
  std::vector<Voiced*> speaking{line_ ? line_->voiced.get() : nullptr};
  for (const Aloud& a : aloud_) speaking.push_back(a.voiced.get());
  voices_.orders(speaking, out.voice);
  return out;
}

}  // namespace en::core
