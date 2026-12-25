// The call-out (NPC §9.7).
#include "en/core/callout.hpp"

#include <algorithm>
#include <cmath>
#include <variant>

#include "en/core/barks.hpp"  // idle_ctx

namespace en::core {

namespace {

using T = CalloutTimes;

bool safe(const CalloutIn& in) { return in.around != nullptr && !callout_context(*in.around); }

// A fight, which the player is told of; every other gate leaves nobody to call out to.
bool danger(Held h) noexcept { return h == Held::Boss || h == Held::Fight; }

std::string trimmed(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  const auto last = text.find_last_not_of(" \t\r\n");
  return first == std::string::npos ? std::string() : text.substr(first, last - first + 1);
}

}  // namespace

proto::Expected<std::vector<proto::Message>, std::string> callout_messages(std::span<const ContentFile> files,
                                                                          const Card& card, std::uint8_t variant,
                                                                          std::string_view line, bool hostile,
                                                                          const LiveMoment& m, bool named) {
  nlohmann::json context = card_context(card, variant);
  context["line"] = std::string(line);
  context["hostile"] = hostile;
  context["named"] = named;
  context["words_max"] = T::kWordsMax;
  context["time"] = m.time;
  context["state"] = m.state;
  context["near"] = m.mates;
  context["just_now"] = m.just_now;
  context["ring"] = m.ring;
  return framed_messages(files, kCalloutFolder, context);
}

// NPC §5.2, rule 6: the character locked on, else the best of the cone (rule 4's score), of those the gate lets speak
// or would but for a fight.
std::optional<proto::ChrHandle> Callout::choose(const CalloutIn& in) const {
  const proto::WorldSnapshot& s = *in.snapshot;
  const auto may = [&](proto::ChrHandle h) {
    const BarkActor* a = in.world->find(h);
    if (a == nullptr || !a->is_card()) return false;
    const Held held = callout_gate(*a, *in.world, *in.ctx);
    return held == Held::None || danger(held);
  };
  std::optional<proto::ChrHandle> pick;
  float score = 0;
  for (const proto::Chr& c : s.chars) {
    if (c.dead || c.off == true || !(c.dist_m <= T::kReachM)) continue;
    if (s.player->locked_on && *s.player->locked_on == c.handle) {
      if (may(c.handle)) return c.handle;
      continue;
    }
    if (!in.around->camera || !std::isfinite(c.bearing_deg)) continue;
    const float angle = std::fabs(c.bearing_deg);
    if (angle > T::kConeDeg) continue;
    const float sc = angle / T::kConeDeg + c.dist_m / T::kReachM;
    if (pick && (sc > score || (sc == score && !(c.handle < *pick)))) continue;
    if (!may(c.handle)) continue;
    pick = c.handle;
    score = sc;
  }
  return pick;
}

void Callout::observe(const CalloutIn& in) {
  const Mono now = in.world->now.mono;
  const auto best = in.world->active && in.snapshot != nullptr && in.snapshot->player && in.around != nullptr
                        ? choose(in)
                        : std::nullopt;
  if (best != best_) {
    best_ = best;
    best_since_ = now;
  }
  if (!best_ || !target_ || now - best_since_ >= T::kHintLeadMs) target_ = best_;
  const BarkActor* a = target_ ? in.world->find(*target_) : nullptr;
  if (a == nullptr) target_.reset();
  target_name_ = a != nullptr ? a->name : std::string();
  hint_ = a != nullptr && in.nobody && safe(in) && callout_gate(*a, *in.world, *in.ctx) == Held::None;
}

void Callout::keep(proto::ChrHandle speaker, std::string text, Mono now) {
  draft_.reset();
  if (!text.empty()) draft_ = Draft{speaker, std::move(text), now + T::kDraftMs};
}

void Callout::shut(Mono now) {
  if (!box_) return;
  shut_ = std::make_pair(box_->speaker, now);
  box_.reset();
}

void Callout::open(const CalloutIn& in, CalloutOut& out) {
  const BarkActor* a = target_ ? in.world->find(*target_) : nullptr;
  if (a == nullptr || box_) return;
  if (!safe(in) || callout_gate(*a, *in.world, *in.ctx) != Held::None) {
    const auto why = in.around != nullptr ? callout_context(*in.around) : std::optional<Unsafe>();
    if (!why || *why == Unsafe::Player || *why == Unsafe::Boss || *why == Unsafe::Combat || *why == Unsafe::Hostiles) {
      out.notice = CalloutOut::Notice{ToastClass::Danger, proto::ToastLevel::Info, std::string(kDangerNear)};
    }
    return;
  }
  const Mono now = in.world->now.mono;
  if (call_) {  // called again before the last was answered: that one goes
    out.cancels.push_back(call_->request);
    call_.reset();
  }
  Box b;
  b.id = kCalloutBoxes + boxes_++;
  b.speaker = a->handle;
  b.name = a->name;
  if (draft_ && draft_->speaker == a->handle && draft_->until > now) b.draft = draft_->text;
  box_ = std::move(b);
  shut_.reset();
  out.opened = true;
}

bool Callout::takes(const proto::UiEvent& e, Mono now) const {
  if (box_) {
    return std::holds_alternative<proto::UiEvent::Submit>(e.event) ||
           std::holds_alternative<proto::UiEvent::Close>(e.event) ||
           std::holds_alternative<proto::UiEvent::OpenChat>(e.event);
  }
  const auto* c = std::get_if<proto::UiEvent::Close>(&e.event);
  return c != nullptr && c->reason == proto::CloseReason::Shut && shut_ && now - shut_->second <= T::kShutMs;
}

void Callout::on_ui(const proto::UiEvent& e, const CalloutIn& in, CalloutOut& out) {
  const Mono now = in.world->now.mono;
  if (const auto* s = std::get_if<proto::UiEvent::Submit>(&e.event)) {
    if (!box_) return;
    std::string line = clean_line(s->text, proto::kCalloutMaxChars, proto::kCalloutMaxBytes);
    if (!line.empty()) send(std::move(line), in, out);
    return;
  }
  const auto* c = std::get_if<proto::UiEvent::Close>(&e.event);
  if (c == nullptr) return;
  if (!box_) {  // the overlay's answer to a box this side closed, with what was typed
    if (shut_ && !c->draft.empty()) keep(shut_->first, c->draft, now);
    shut_.reset();
    return;
  }
  const bool held = c->reason != proto::CloseReason::Refused && c->reason != proto::CloseReason::NotNow;
  if (held) keep(box_->speaker, c->draft, now);  // a box refused at its opening held no input: its draft stays
  if (!held) {
    out.notice = CalloutOut::Notice{ToastClass::Input, proto::ToastLevel::Info, input_refusal(c->reason, c->detail)};
  } else if (c->reason == proto::CloseReason::Fault) {
    out.notice = CalloutOut::Notice{ToastClass::Fault, proto::ToastLevel::Error, std::string(kBoxFault)};
  }
  box_.reset();
}

void Callout::send(std::string line, const CalloutIn& in, CalloutOut& out) {
  const BarkWorld& w = *in.world;
  const Mono now = w.now.mono;
  const BarkActor* a = w.find(box_->speaker);
  if (a == nullptr || !safe(in) || callout_gate(*a, w, *in.ctx) != Held::None) {
    keep(box_->speaker, std::move(line), now);  // the gates again (NPC §9.7): closed, with the line for the next box
    shut(now);
    out.notice = CalloutOut::Notice{ToastClass::Danger, proto::ToastLevel::Info,
                                    std::string(a != nullptr && !safe(in) ? kDangerNear : kMomentPassed)};
    return;
  }
  draft_.reset();
  shut(now);
  augur::Event ev;
  ev.id = in.next_id ? in.next_id() : augur::EventId{};
  ev.kind = augur::CalloutSent{a->ref};
  ev.event_class = augur::Class::T;
  ev.t_mono_ms = now;
  ev.t_play_ms = static_cast<augur::Mono>(std::max<PlayMs>(w.now.play, 0));
  ev.journey = w.journey;
  ev.subject = augur::ActorRef::player();
  ev.object = a->ref;
  ev.source = augur::SourceId::Subscriber;
  ev.radius = augur::Radius::Speech;
  CalledLine written{a->handle, {}, 0, ev.id, now};
  out.sent = std::move(ev);

  const LiveIn& live = *in.live;
  const Card& c = *a->card;
  if (!live.speech || live.words == nullptr || live.lexicon == nullptr || live.sanitizer == nullptr) {
    out.line = std::move(written);
    return;
  }
  LiveMoment m = live_moment(*a, w, live.heard);
  if (in.said != nullptr) m.ring = in.said->ring(a->handle, now);
  auto messages = callout_messages(live.prompts, c, a->ref.variant, line, a->hostile, m, calls_ % T::kNamedEvery == 0);
  if (!messages) {  // a defect of the pack's prompts
    out.line = std::move(written);
    return;
  }
  const std::string variant = a->ref.variant < c.variants.size() ? c.variants[a->ref.variant].id : std::string("-");
  Call call;
  call.request = kCalloutRequests + calls_++;
  call.speaker = a->handle;
  call.key = PoolKey{c.id, c.hash, variant, std::string(kAddressed), idle_ctx(w)};
  call.ring = std::move(m.ring);
  if (!m.just_now.empty()) call.ring.push_back(std::move(m.just_now));
  call.heard = line;
  call.event = written.event;
  call.event_mono = now;
  call.sent_at = now;
  call.epoch = w.epoch;
  proto::ChatRequest chat;
  chat.slot = std::string(proto::kBarkLive);
  chat.purpose = proto::Purpose::Reply;  // the Tarnished waits for it: before any line of an NPC's own
  chat.messages = std::move(*messages);
  chat.max_tokens = T::kMaxTokens;
  chat.temperature = T::kTemperature;
  out.calls.push_back(CallNote{CallNote::What::CallOut, call.request, 0, 0, chat.slot, a->name, {}});
  out.requests.push_back(proto::LlmRequest::chat(call.request, std::move(chat)));
  call_ = std::move(call);
}

// The call under way: its answer, a new input epoch, a conversation, its speaker gone, or its time.
void Callout::follow(const CalloutIn& in, CalloutOut& out) {
  if (!call_) return;
  const BarkWorld& w = *in.world;
  const LiveIn& live = *in.live;
  const Mono now = w.now.mono;
  const BarkActor* sp = w.find(call_->speaker);
  const bool ended = live.llm != nullptr && live.llm->id == call_->request && live.llm->kind == proto::EventKind::Ended;
  const bool lost = call_->epoch != w.epoch || w.conversation_open || !w.active || sp == nullptr || !sp->present ||
                    sp->dead || sp->card == nullptr || sp->card->id != call_->key.card ||
                    sp->card->hash != call_->key.card_hash;
  const bool late = !ended && now - call_->sent_at >= T::kCallMs;
  if (!lost && !ended && !late) return;
  if (!ended) out.cancels.push_back(call_->request);
  if (!lost) {
    CalledLine line{call_->speaker, {}, call_->request, call_->event, call_->event_mono};
    if (ended && live.words != nullptr && live.lexicon != nullptr && live.sanitizer != nullptr) {
      const proto::ChatResult result = live.llm->chat.value_or(proto::ChatResult{});
      const std::string said = trimmed(result.text);
      if (result.error == proto::ErrorClass::None && !said.empty() && said != ".") {
        PoolChecks checks;
        checks.card = sp->card;
        checks.words = live.words;
        checks.lexicon = live.lexicon;
        checks.sanitizer = live.sanitizer;
        checks.safety = live.safety;
        checks.player_names = live.player_names;
        // What it said a moment ago, or one near it, or the last ones called out to, is not said again.
        std::vector<std::string> said_before = std::move(call_->ring);
        said_before.insert(said_before.end(), told_.begin(), told_.end());
        checks.key_lines = said_before;
        checks.alone = true;
        checks.words_max = T::kWordsMax;
        checks.heard = call_->heard;
        PoolBatch batch = validate_pool_batch(call_->key, std::span<const std::string>(&said, 1), checks);
        if (batch.accepted.empty()) {
          out.calls.push_back(CallNote{CallNote::What::Withheld, call_->request, 0, 0, {}, {}, {}});
        } else {
          line.text = std::move(batch.accepted.front());
          if (told_.size() >= T::kToldKept) told_.erase(told_.begin());
          told_.push_back(line.text);
        }
      }
    }
    out.line = std::move(line);
  }
  call_.reset();
}

CalloutOut Callout::step(const CalloutIn& in) {
  CalloutOut out;
  out.cancels = std::exchange(cancel_, {});
  if (in.world == nullptr || in.ctx == nullptr || in.live == nullptr) return out;
  const Mono now = in.world->now.mono;
  if (shut_ && now - shut_->second > T::kShutMs) shut_.reset();
  if (draft_ && draft_->until <= now) draft_.reset();
  observe(in);
  follow(in, out);
  if (in.ui != nullptr) on_ui(*in.ui, in, out);
  if (in.call) open(in, out);
  if (box_ && !out.opened) {  // danger, or the target gone: closed, its draft kept (the overlay's close brings it)
    const BarkActor* a = in.world->find(box_->speaker);
    if (a == nullptr || a->dist_m > T::kLeaveM || !safe(in) || callout_gate(*a, *in.world, *in.ctx) != Held::None) {
      shut(now);
    }
  }
  if (out.line) quiet_until_ = now + T::kQuietMs;
  return out;
}

void Callout::show(proto::UiModel& ui) const {
  if (box_) {
    proto::ChatBox b;
    b.view = proto::BoxView::Open;
    b.conv = box_->id;
    b.partner = box_->name;
    b.draft = box_->draft;
    b.max_chars = proto::kCalloutMaxChars;
    b.max_bytes = proto::kCalloutMaxBytes;
    b.callout = true;
    ui.chat = std::move(b);
    ui.hint.reset();
    return;
  }
  if (hint_ && !call_ && !ui.hint && ui.chat.view == proto::BoxView::Closed && target_) {
    ui.hint = proto::TalkHint{proto::HintVerb::CallOut, target_name_, *target_};
  }
}

void Callout::clear() {
  best_.reset();
  target_.reset();
  target_name_.clear();
  hint_ = false;
  box_.reset();
  shut_.reset();
  draft_.reset();
  if (call_) cancel_.push_back(call_->request);
  call_.reset();
  quiet_until_.reset();
  told_.clear();
}

}  // namespace en::core
