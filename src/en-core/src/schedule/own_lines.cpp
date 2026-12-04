// A persona's own lines (own_lines.hpp; NPC §5.9, §7.8, §9.4, §9.9; DESIGN §8.9).
#include "en/core/own_lines.hpp"

#include <algorithm>

#include "en/core/barks.hpp"

namespace en::core {

namespace {

const char* trigger_id(OwnMotive m) noexcept { return to_string(m); }

augur::Motive augur_motive(OwnMotive m) noexcept {
  switch (m) {
    case OwnMotive::StageTalk:
      return augur::Motive::StageTalk;
    case OwnMotive::GreetPlayer:
      return augur::Motive::GreetPlayer;
    case OwnMotive::Autonomy:
      return augur::Motive::Autonomy;
  }
  return augur::Motive::Autonomy;
}

std::string trim(std::string_view s) {
  const auto b = s.find_first_not_of(" \t\r\n");
  if (b == std::string_view::npos) return {};
  const auto e = s.find_last_not_of(" \t\r\n");
  return std::string(s.substr(b, e - b + 1));
}

}  // namespace

void OwnLines::clear(Pacer& pacer) {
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
  std::vector<std::string> seeds;
  if (key && l.persona < personas.size()) {
    const nlohmann::json& rec = personas.persona(l.persona).record;
    if (const auto s = rec.find("seed"); s != rec.end() && s->is_object()) {
      if (const auto lines = s->find(*key); lines != s->end() && lines->is_array()) {
        for (const auto& x : *lines) {
          if (x.is_string() && !x.get<std::string>().empty()) seeds.push_back(x.get<std::string>());
        }
      }
    }
  }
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

void OwnLines::finish(const OwnIn& in, const Directory& personas, Pacer& pacer, Mono now, OwnOut& out) {
  Line& l = *line_;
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
  std::vector<std::string> self;
  for (const std::string& n : {l.name, p.display_name_fallback}) {
    if (!n.empty() && std::find(self.begin(), self.end(), n) == self.end()) self.push_back(n);
  }
  std::vector<Sentence> sentences;
  auto stream = in.parts->sanitizer.open(SanitizeContext{self});
  stream->feed(l.raw, sentences);
  stream->finish(sentences);
  std::vector<std::string> tics;
  std::vector<std::uint8_t> tic_max;
  for (const Tic& t : p.tics) {
    tics.push_back(t.text);
    tic_max.push_back(t.max_per_conversation);
  }
  std::vector<std::string> names = self;
  for (const std::string& a : p.address_forms) names.push_back(a);
  LintContext lc;
  lc.archaic = p.reg == Register::ArchaicRegal;
  lc.openers = p.openers;
  lc.tics = tics;
  lc.names = names;
  lc.self_names = self;
  lc.tic_max = tic_max;
  auto lint = in.parts->lint.open(lc);
  std::vector<Sentence> kept;
  for (Sentence& s : sentences) {
    const LintVerdict v = lint->check(s);
    if (v.action == LintAction::Pass) {
      kept.push_back(std::move(s));
      continue;
    }
    if (v.action == LintAction::Drop) continue;
    // A hard hit: in the first sentence the seed (no regeneration, no deflection); later, the line ends before it.
    if (kept.empty()) {
      fall_back(personas, pacer, now, "failed", out);
      return;
    }
    break;
  }
  if (kept.empty()) {
    fall_back(personas, pacer, now, "failed", out);
    return;
  }
  const std::uint32_t words = std::min<std::uint32_t>(kUnaskedWordsMax, p.reply_words_max);
  auto pager = in.parts->pager.open(PageContext{static_cast<std::uint16_t>(words)});
  for (Sentence& s : kept) {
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

bool OwnLines::request(const BarkActor& a, OwnMotive m, const BarkWorld& w, const BarkContext& ctx, const OwnIn& in,
                       const Triggers& triggers, const Directory& personas, Pacer& pacer, OwnOut& out) {
  const Trigger* t = triggers.find(trigger_id(m));
  if (t == nullptr || t->lines != LineSource::LiveThenSeed || a.persona >= personas.size()) return false;
  const Behaviour defaults;
  const Behaviour& b = ctx.behaviour != nullptr ? *ctx.behaviour : defaults;
  const float talk = b.range.talk_m;
  if (a.dist_m > (to_tarnished(m) ? talk + kPrepareAddM : talk)) return false;
  const LineAsk ask{t, 1.0f, w.epoch, to_tarnished(m)};
  if (gate(ask, a, w, ctx) != Held::None) return false;
  std::string key = trigger_id(m);
  std::string stage;
  std::string beckon;
  if (m == OwnMotive::StageTalk) {
    const auto bk = in.host.beckon ? in.host.beckon(a.persona) : std::nullopt;
    if (!bk) return false;
    stage = bk->stage;
    beckon = bk->text;
    key += ":" + stage;
  }
  const Persona& p = personas.persona(a.persona);
  const std::string pace_key = key + "|p:" + p.id;
  const PlayMs cooldown = m == OwnMotive::Autonomy ? PlayMs{b.autonomy.period_s} * 1000
                                                    : PlayMs{b.reactions.at(*t->reaction).cooldown_s} * 1000;
  if (in.host.spoke) {
    if (const auto pt = in.host.spoke(a.persona, key); pt && *pt + cooldown > w.now.play) return false;
  }
  if (!pacer.key_free(pace_key, w.now.play)) return false;
  PaceRequest r;
  r.id = kOwnLineRequests + next_++;
  r.cls = LineClass::Autonomous;
  r.priority = t->priority;
  r.event_mono = w.now.mono;
  r.deadline = w.now.mono + kOwnReadyMs;
  r.key = pace_key;
  r.generic_key = false;
  r.cooldown_ms = cooldown;
  r.speaker = a.handle.raw;
  r.epoch = w.epoch;
  const auto res = pacer.reserve(r, w.now, m == OwnMotive::Autonomy);
  if (!res) return false;
  Line l;
  l.motive = m;
  l.persona = a.persona;
  l.speaker = a.handle;
  l.name = a.name;
  l.kind_key = a.kind_key;
  l.key = key;
  l.pace_key = pace_key;
  l.stage = stage;
  l.reservation = *res;
  l.epoch = w.epoch;
  l.sent_at = w.now.mono;
  line_ = std::move(l);
  out.notes.push_back(note(BarkNote::What::Admitted, w.now.mono));
  // The subject the autonomy task offers (NPC §4.6's rotation).
  std::string subject;
  if (m == OwnMotive::Autonomy) {
    std::vector<std::string> subjects;
    if (const auto s = p.record.find("subjects"); s != p.record.end() && s->is_array()) {
      for (const auto& x : *s) {
        if (x.is_string()) subjects.push_back(x.get<std::string>());
      }
    }
    const auto i = subject_index(subjects.size(), p.id, w.journey, p.hash,
                                 static_cast<std::uint64_t>(std::max<PlayMs>(w.now.play, 0)),
                                 std::uint64_t{b.autonomy.period_s} * 1000);
    if (i) subject = subjects[*i];
  }
  const UnaskedTask task = unasked_task(m, beckon, subject, p.reply_words_max);
  std::optional<RenderedPrompt> prompt;
  if (in.speech && in.parts != nullptr && in.host.prompt) prompt = in.host.prompt(a.persona, a.handle, task);
  if (!prompt) {
    fall_back(personas, pacer, w.now.mono, "failed", out);
    return true;
  }
  line_->request = r.id;
  proto::ChatRequest chat = dialogue_request(std::move(*prompt));
  // Own-initiative dialogue (ARCH §6.8): it yields to a reply, the input epoch cancels it, and past the call bound
  // the client answers BudgetSpent, which falls back to the seed.
  chat.purpose = proto::Purpose::OwnInitiative;
  out.calls.push_back(CallNote{CallNote::What::Sent, r.id, 0, 0, chat.slot, a.name, {}});
  out.requests.push_back(proto::LlmRequest::chat(r.id, std::move(chat), w.epoch));
  return true;
}

void OwnLines::publish(const BarkWorld& w, const BarkContext& ctx) {
  Line& l = *line_;
  l.view = kOwnViewIds + ++next_view_;
  l.published_at = w.now.mono;
  l.phase = Line::Phase::Showing;
  if (to_tarnished(l.motive)) {
    proto::PageView v;
    v.id = proto::PageId{0, l.view, 0};
    v.kind = proto::PageKind::Speech;
    v.surface = proto::Surface::LowerThird;
    v.speaker = l.name;
    v.text = l.text;
    v.count = 1;
    v.last = true;
    v.hold_ms = l.hold_ms;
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
    view_ = std::move(v);
    view_until_ = w.now.mono + kOwnDrawMs + kFeedHoldMs;
  }
}

void OwnLines::shown(Mono at, OwnOut& out) {
  Line& l = *line_;
  l.phase = Line::Phase::Shown;
  l.shown_at = at;
  blocked_.erase(l.pace_key);
  out.notes.push_back(note(BarkNote::What::Shown, at));
  out.said.push_back(
      OwnSaid{l.persona, l.speaker, augur_motive(l.motive), l.key, l.text, to_tarnished(l.motive), l.seed, at});
  if (to_tarnished(l.motive)) {
    answer_ = OwnAnswer{l.persona, l.speaker, l.name, l.text, l.view, at + kAnswerMs};
    page_until_ = at + l.hold_ms;
  } else {
    if (view_) view_->shown = true;
    view_until_ = at + kFeedHoldMs;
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
  // This step's edges, by handle.
  std::set<std::uint64_t> came, ticks;
  std::set<std::size_t> staged;
  if (events != nullptr) {
    for (const augur::Event& ev : *events) {
      if (const auto* c = std::get_if<augur::CameNear>(&ev.kind)) came.insert(c->subject.handle.raw);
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
  // An unshown line yields (NPC §5.9), and a ready one lives 30 s within the ring while its motive holds.
  if (line_ && line_->phase != Line::Phase::Shown) {
    const BarkActor* sp = w.find(line_->speaker);
    const float d = sp != nullptr ? sp->dist_m : 1e9f;
    std::optional<std::string> why;
    if (w.epoch != line_->epoch) {
      why = "epoch";
    } else if (w.conversation_open) {
      why = "conversation";
    } else if (sp == nullptr || sp->dead || !sp->present) {
      why = "gone";
    } else if (w.native_talk && w.player_pos && dist3(sp->pos, *w.player_pos) <= kScriptedNearM) {
      why = "native_talk";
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
      const bool ring = to_tarnished(line_->motive) ? d <= talk + kPrepareAddM : d <= talk;
      if (now - line_->ready_at > kOwnReadyMs) {
        why = "expired";
      } else if (!ring) {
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
    const bool in_ring = a.dist_m <= talk + kPrepareAddM;
    Edge e{&a};
    e.ring = in_ring && !t.in_ring;
    t.in_ring = in_ring;
    e.came = came.count(a.handle.raw) != 0;
    if (e.came) t.came = true;
    if (a.dist_m > talk + 4.0f) t.came = false;
    e.staged = in_ring && staged.count(a.persona) != 0;
    e.tick = ticks.count(a.handle.raw) != 0;
    if (e.ring || e.came || e.staged || e.tick) edges.push_back(e);
  }
  std::erase_if(tracks_, [&](const auto& t) { return present.count(t.first) == 0; });
  // A ready line shows on CameNear, or within talk_m once CameNear has fired and not re-armed; autonomy at once.
  if (line_ && line_->phase == Line::Phase::Ready) {
    const BarkActor* sp = w.find(line_->speaker);
    const auto t = sp != nullptr ? tracks_.find(sp->handle.raw) : tracks_.end();
    bool show = false;
    if (sp != nullptr && !to_tarnished(line_->motive)) {
      show = sp->dist_m <= talk;
    } else if (sp != nullptr) {
      show = came.count(sp->handle.raw) != 0 || (t != tracks_.end() && t->second.came && sp->dist_m <= talk);
      if (!in.page_free) show = false;
    }
    if (show && triggers != nullptr) {
      const Trigger* tr = triggers->find(trigger_id(line_->motive));
      const LineAsk ask{tr, 1.0f, line_->epoch, to_tarnished(line_->motive)};
      const Held h = tr != nullptr ? gate(ask, *sp, w, ctx, GateAt::Display) : Held::Allowed;
      if (h != Held::None) {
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
    if (to_tarnished(line_->motive) ? now >= page_until_ : now >= view_until_) {
      page_.reset();
      view_.reset();
      line_.reset();
    } else if (w.conversation_open || w.epoch != line_->epoch) {
      page_.reset();  // the conversation takes the lower third; the line was committed already
      view_.reset();
      line_.reset();
    }
  }
  // New requests: one a step, the nearest persona's edge first, its motives in priority order.
  if (!line_ && triggers != nullptr && personas != nullptr && personas->size() != 0) {
    std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) {
      return a.actor->dist_m < b.actor->dist_m ||
             (a.actor->dist_m == b.actor->dist_m && a.actor->handle.raw < b.actor->handle.raw);
    });
    for (const Edge& e : edges) {
      const BarkActor& a = *e.actor;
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
      bool sent = false;
      for (const OwnMotive m : motives) {
        if (blocked_for(m)) continue;
        if (request(a, m, w, ctx, in, *triggers, *personas, pacer, out)) {
          sent = true;
          break;
        }
      }
      if (sent) break;
    }
  }
  if (page_ && (!line_ || line_->phase == Line::Phase::Showing || line_->phase == Line::Phase::Shown)) {
    out.page = page_;
  }
  if (view_) out.views.push_back(*view_);
  return out;
}

}  // namespace en::core
