// A common fighter's own live line (live_lines.hpp; NPC §9.9, §7.8).
#include "en/core/live_lines.hpp"

#include <algorithm>
#include <utility>

#include "en/core/barks.hpp"    // idle_ctx
#include "en/core/unasked.hpp"  // subject_index

namespace en::core {

namespace {

constexpr std::string_view kAutonomyId = "autonomy";
constexpr std::size_t kMaxRings = 256;
constexpr float kHurt = 0.75f;
constexpr float kBadlyHurt = 0.35f;

std::string pace_key(proto::ChrHandle h) { return std::string(kAutonomyId) + "|s:" + std::to_string(h.raw); }

// An exchange under way (NPC §9.9): a line that still lives was said by it or to it.
bool in_exchange(const BarkActor& a, const Heard* heard, Mono now) {
  if (heard == nullptr) return false;
  return std::any_of(heard->lines().begin(), heard->lines().end(), [&](const HeardLine& l) {
    if (now >= l.until) return false;
    const augur::NpcSaid& s = l.said();
    return s.speaker.handle == a.handle || (s.to && s.to->handle == a.handle);
  });
}

// What one of its own said last within the speech radius, while the line lives.
std::string just_now(const BarkActor& a, const Heard* heard, const BarkWorld& w) {
  if (heard == nullptr) return {};
  for (auto it = heard->lines().rbegin(); it != heard->lines().rend(); ++it) {
    if (w.now.mono >= it->until) continue;
    const augur::NpcSaid& s = it->said();
    const BarkActor* sp = w.find(s.speaker.handle);
    if (sp == nullptr || !sp->is_card() || sp->side != a.side || s.text == nullptr) continue;
    if (dist3(sp->pos, a.pos) <= kSpeechM) return *s.text;
  }
  return {};
}

}  // namespace

proto::Expected<std::vector<proto::Message>, std::string> framed_messages(std::span<const ContentFile> files,
                                                                         std::string_view folder,
                                                                         const nlohmann::json& context) {
  // The pools' frame as this folder's first file, then its own task.
  constexpr std::string_view kFrame = "prompts/pool/01_frame.j2";
  const std::string at(folder);
  std::map<std::string, std::string> mine;
  for (const ContentFile& f : files) {
    if (f.path == kFrame) mine[at + "/01_frame.j2"] = f.text;
    if (f.path.starts_with(at + "/") || f.path.starts_with("prompts/registers/")) mine[f.path] = f.text;
  }
  if (!mine.contains(at + "/01_frame.j2") || !mine.contains(at + "/02_task.j2")) {
    return proto::Unexpected{"the pack has no " + at};
  }
  return prompt_messages(std::move(mine), folder, context);
}

LiveMoment live_moment(const BarkActor& a, const BarkWorld& w, const Heard* heard) {
  LiveMoment m;
  m.time = std::string(hour_word(w.clock));
  if (a.hp) m.state = *a.hp < kBadlyHurt ? "badly hurt" : *a.hp < kHurt ? "hurt" : "";
  m.mates = static_cast<std::size_t>(std::count_if(w.actors.begin(), w.actors.end(), [&](const BarkActor& o) {
    return o.handle != a.handle && o.present && !o.dead && o.side == a.side && dist3(o.pos, a.pos) <= kSpeechM;
  }));
  m.just_now = just_now(a, heard, w);
  return m;
}

proto::Expected<std::vector<proto::Message>, std::string> live_messages(std::span<const ContentFile> files,
                                                                       const Card& card, std::uint8_t variant,
                                                                       const LiveMoment& m) {
  nlohmann::json context = card_context(card, variant);
  context["subject"] = m.subject;
  context["time"] = m.time;
  context["state"] = m.state;
  context["near"] = m.mates;
  context["just_now"] = m.just_now;
  context["ring"] = m.ring;
  return framed_messages(files, kLiveFolder, context);
}

BarkNote LiveLines::note(BarkNote::What what, Mono at) const {
  BarkNote n;
  n.what = what;
  n.trigger = kAutonomyId;
  n.cls = LineClass::Autonomous;
  n.at = at;
  n.seed = false;
  n.live = true;
  if (run_) {
    n.id = run_->view;
    n.speaker = run_->speaker;
    n.kind_key = run_->kind_key;
    n.event_mono = run_->event_mono;
    n.deadline = run_->sent_at + kLiveCallMs;
  }
  return n;
}

void LiveLines::drop(Pacer& pacer, Mono at, std::string why, LiveOut& out) {
  BarkNote n = note(BarkNote::What::Dropped, at);
  n.why = std::move(why);
  out.notes.push_back(std::move(n));
  pacer.ended(run_->request);
  run_.reset();
}

void LiveLines::clear(Pacer& pacer) {
  if (run_) {
    cancel_.push_back(run_->request);
    pacer.ended(run_->request);
    run_.reset();
  }
  rings_.clear();
}

std::vector<std::string> LiveLines::ring(proto::ChrHandle speaker, Mono now) const {
  std::vector<std::string> out;
  if (const auto it = rings_.find(speaker.raw); it != rings_.end()) {
    for (const Said& s : it->second) {
      if (now - s.at <= kLiveRingMs) out.push_back(s.text);
    }
  }
  return out;
}

void LiveLines::said(proto::ChrHandle speaker, std::string text, Mono at) {
  if (rings_.size() >= kMaxRings && !rings_.contains(speaker.raw)) rings_.erase(rings_.begin());
  auto& ring = rings_[speaker.raw];
  ring.push_back(Said{std::move(text), at});
  while (ring.size() > kLiveRing) ring.pop_front();
}

bool LiveLines::request(const BarkActor& a, const augur::Event& ev, const Trigger& t, const LiveIn& in,
                        const BarkWorld& w, const BarkContext& ctx, Pacer& pacer, std::uint32_t& next_view,
                        LiveOut& out) {
  const Behaviour defaults;
  const Behaviour& b = ctx.behaviour != nullptr ? *ctx.behaviour : defaults;
  if (a.card == nullptr || a.dist_m > b.range.hear_m || in_exchange(a, in.heard, w.now.mono)) return false;
  const auto refuse = [&](std::string why, PlayMs until) {
    out.refused.push_back(Refused{t.id, a.handle, a.ref, std::move(why), until, w.now.mono, a.on_screen});
    return false;
  };
  if (const Held h = gate(LineAsk{&t, ev.confidence, w.epoch, false}, a, w, ctx); h != Held::None) {
    return refuse(std::string("gate:") + to_string(h), 0);
  }
  if (!in.speech || in.words == nullptr || in.lexicon == nullptr || in.sanitizer == nullptr) return false;
  const std::uint64_t period = std::uint64_t{b.autonomy.period_s} * 1000;
  PaceRequest r;
  r.id = kLiveLineRequests + next_;
  r.cls = LineClass::Autonomous;
  r.priority = t.priority;
  r.event_mono = ev.t_mono_ms;
  r.deadline = w.now.mono + kLiveCallMs;
  r.key = pace_key(a.handle);
  r.generic_key = true;
  r.cooldown_ms = static_cast<PlayMs>(period);
  r.speaker = a.handle.raw;
  r.epoch = w.epoch;
  if (const PaceWhy why = pacer.why(r, w.now); why.hold != PaceHold::None) return refuse(why_word(why.hold), why.until);

  const Card& c = *a.card;
  const std::string variant = a.ref.variant < c.variants.size() ? c.variants[a.ref.variant].id : std::string("-");
  Run run;
  run.request = r.id;
  run.speaker = a.handle;
  run.key = PoolKey{c.id, c.hash, variant, std::string(to_string(Reaction::Idle)), idle_ctx(w)};
  run.kind_key = a.kind_key;
  run.event = ev.id;
  run.event_mono = ev.t_mono_ms;
  run.sent_at = w.now.mono;
  run.epoch = w.epoch;

  LiveMoment m = live_moment(a, w, in.heard);
  if (const auto i = subject_index(c.subjects.size(), c.id + "#" + std::to_string(a.handle.raw), w.journey, c.hash,
                                   static_cast<std::uint64_t>(std::max<PlayMs>(w.now.play, 0)), period)) {
    m.subject = c.subjects[*i];
  }
  m.ring = ring(a.handle, w.now.mono);
  auto messages = live_messages(in.prompts, c, a.ref.variant, m);
  if (!messages) return false;  // a defect of the pack's prompts: no line, and nothing reserved
  if (!pacer.reserve(r, w.now, true)) return false;
  ++next_;
  run.view = next_view++;
  run_ = std::move(run);
  out.notes.push_back(note(BarkNote::What::Admitted, w.now.mono));
  out.notes.back().who = a.ref;
  out.notes.back().on_screen = a.on_screen;
  proto::ChatRequest chat;
  chat.slot = std::string(proto::kBarkLive);
  chat.purpose = proto::Purpose::OwnInitiative;
  chat.messages = std::move(*messages);
  out.calls.push_back(CallNote{CallNote::What::Sent, r.id, 0, 0, chat.slot, a.name, {}});
  out.requests.push_back(proto::LlmRequest::chat(r.id, std::move(chat), w.epoch));
  return true;
}

LiveOut LiveLines::step(const LiveIn& in, const BarkWorld& w, const BarkContext& ctx,
                        const std::vector<augur::Event>* events, const Triggers* triggers, Pacer& pacer,
                        std::uint32_t& next_view) {
  LiveOut out;
  out.cancels = std::move(cancel_);
  cancel_.clear();
  const Mono now = w.now.mono;
  const Trigger* t = triggers != nullptr ? triggers->find(kAutonomyId) : nullptr;
  // What ends a call: its own answer, a new input epoch, a conversation, its speaker gone, or its time.
  if (run_) {
    const BarkActor* sp = w.find(run_->speaker);
    const bool ended =
        in.llm != nullptr && in.llm->id == run_->request && in.llm->kind == proto::EventKind::Ended;
    std::optional<std::string> why;
    if (run_->epoch != w.epoch) {
      why = "epoch";
    } else if (w.conversation_open) {
      why = "conversation";
    } else if (sp == nullptr || !sp->present || sp->dead) {
      why = "gone";
    } else if (!ended && now - run_->sent_at >= kLiveCallMs) {
      why = "failed";
    }
    if (why) {
      if (!ended) out.cancels.push_back(run_->request);
      drop(pacer, now, std::move(*why), out);
    } else if (ended) {
      const proto::ChatResult result = in.llm->chat.value_or(proto::ChatResult{});
      const auto first = result.text.find_first_not_of(" \t\r\n");
      const auto last = result.text.find_last_not_of(" \t\r\n");
      const std::string said =
          first == std::string::npos ? std::string() : result.text.substr(first, last - first + 1);
      if (result.error != proto::ErrorClass::None) {
        drop(pacer, now, "failed", out);
      } else if (said.empty() || said == ".") {
        drop(pacer, now, "silence", out);
      } else if (sp->card == nullptr || sp->card->id != run_->key.card || sp->card->hash != run_->key.card_hash ||
                 t == nullptr) {
        drop(pacer, now, "gone", out);
      } else {
        PoolChecks checks;
        checks.card = sp->card;
        checks.words = in.words;
        checks.lexicon = in.lexicon;
        checks.sanitizer = in.sanitizer;
        checks.safety = in.safety;
        checks.player_names = in.player_names;
        std::vector<std::string> before;  // what it said itself a moment ago is not said again
        if (const auto it = rings_.find(sp->handle.raw); it != rings_.end()) {
          for (const Said& s : it->second) before.push_back(s.text);
        }
        checks.key_lines = before;
        const PoolBatch line = validate_pool_batch(run_->key, std::span<const std::string>(&said, 1), checks);
        if (line.accepted.empty()) {
          out.calls.push_back(CallNote{CallNote::What::Withheld, run_->request, 0, 0, {}, {}, {}});
          drop(pacer, now, "failed", out);
        } else if (const Held h = gate(LineAsk{t, 1.0f, run_->epoch, false}, *sp, w, ctx, GateAt::Display);
                   h != Held::None) {
          drop(pacer, now, std::string("gate:") + to_string(h), out);
        } else if (!pacer.shown(run_->request, w.now)) {
          drop(pacer, now, "gap", out);
        } else {
          out.line = LiveLine{run_->view,  run_->request, run_->speaker, line.accepted.front(),
                              run_->event, run_->event_mono};
          run_.reset();
        }
      }
    }
  }
  // A new one: the nearest card whose tick came on this step.
  if (run_ || out.line || t == nullptr || t->lines != LineSource::LiveThenSeed || events == nullptr) return out;
  std::vector<std::pair<const BarkActor*, const augur::Event*>> ticks;
  for (const augur::Event& ev : *events) {
    const auto* tick = std::get_if<augur::AutonomyTick>(&ev.kind);
    if (tick == nullptr) continue;
    const BarkActor* a = w.find(tick->subject.handle);
    if (a != nullptr && a->is_card()) ticks.emplace_back(a, &ev);
  }
  std::sort(ticks.begin(), ticks.end(), [](const auto& x, const auto& y) {
    return x.first->dist_m < y.first->dist_m ||
           (x.first->dist_m == y.first->dist_m && x.first->handle.raw < y.first->handle.raw);
  });
  for (const auto& [a, ev] : ticks) {
    if (request(*a, *ev, *t, in, w, ctx, pacer, next_view, out)) break;
  }
  return out;
}

}  // namespace en::core
