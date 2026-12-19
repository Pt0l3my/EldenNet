#include "en/shell/talkevents.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <variant>
#include <vector>

#include "en/augur/probe_rules.hpp"
#include "en/core/core.hpp"

namespace en::shell {
namespace {

using gal::lodestar::WorldEvent;
using gal::lodestar::WorldEvents;
using gal::lodestar::WorldMenuLeads;
using WorldAlone = gal::ErBackend::WorldAlone;

// Every character is a mute one: the round has no content loaded, and tells who spoke by the game's own numbers.
class MuteCtx final : public augur::AugurCtx {
 public:
  explicit MuteCtx(const core::Predicates& predicates) : predicates_(predicates) {}
  [[nodiscard]] augur::Subject classify(const proto::Chr&) const override { return augur::Subject{}; }
  [[nodiscard]] bool eval(augur::PredicateId pred, const augur::EvalScope&) const override {
    return predicates_.eval(pred, core::PredicateFacts{});
  }
  [[nodiscard]] bool persona_may_perceive(augur::PersonaId) const override { return false; }
  [[nodiscard]] std::uint64_t rng(augur::EventId, std::uint32_t) const override { return 0; }

 private:
  const core::Predicates& predicates_;
};

[[nodiscard]] bool names_someone(std::uint64_t handle) noexcept {
  return handle != 0 && handle != ~std::uint64_t{0};
}

}  // namespace

struct TalkEvents::Impl {
  core::Predicates predicates;
  MuteCtx ctx{predicates};
  augur::Augur augur{core::world_facts()};
  proto::WorldSnapshot snap;
  augur::EventBatch batch;
  std::uint32_t rules = 0;
  bool line_rule = false;
  std::uint64_t hash = 0;
  // The talk's second end (the thirty-fifth round): asked for; a talk has ended and the offer has not been on
  // screen since; and when that talk ended, by the reader's clock.
  bool tell_free = false, await_free = false;
  std::uint64_t ended_ms = 0;

  // The near list's numbers of a handle, from the last frame that read the characters' fields.
  void numbers_of(std::uint64_t handle, std::uint32_t& entity, std::uint32_t& param) const noexcept {
    for (const proto::Chr& c : snap.chars) {
      if (c.handle.raw != handle) continue;
      entity = c.entity;
      param = c.param;
      return;
    }
  }

  void keep(WorldEvents& out, WorldEvent row) const noexcept {
    if (out.n >= out.rows.size()) {
      ++out.more;
      return;
    }
    if (row.speaker != 0) numbers_of(row.speaker, row.entity, row.param);
    out.rows[out.n++] = row;
  }
};

TalkEvents::TalkEvents(bool with_line_rule) : impl_(std::make_unique<Impl>()) {
  std::vector<augur::RuleFile> files;
  for (const core::BuiltinFile& f : core::builtin_rule_files()) {
    files.push_back(augur::RuleFile{std::string(f.name), std::string(f.text), false});
  }
  if (with_line_rule) {
    files.push_back(augur::RuleFile{std::string(augur::kProbeRuleFile), std::string(augur::kProbeRules), false});
  }
  auto loaded = augur::RuleSet::load(files, impl_->predicates);
  if (!loaded || !*loaded) return;
  impl_->rules = static_cast<std::uint32_t>((*loaded)->rules().size());
  impl_->line_rule = with_line_rule;
  impl_->hash = (*loaded)->hash();
  impl_->augur.set_rules(*loaded);
  impl_->batch.reserve(16);
}

TalkEvents::~TalkEvents() = default;

std::uint32_t TalkEvents::rules() const noexcept { return impl_->rules; }
bool TalkEvents::line_rule() const noexcept { return impl_->line_rule; }
std::uint64_t TalkEvents::rules_hash() const noexcept { return impl_->hash; }
void TalkEvents::tell_free(bool on) noexcept { impl_->tell_free = on; }
const proto::WorldSnapshot& TalkEvents::snapshot() const noexcept { return impl_->snap; }

void TalkEvents::frame(const WorldAlone& a, std::uint64_t now_ms, std::uint32_t span, std::uint64_t mark_ms,
                       WorldEvents& out) {
  Impl& m = *impl_;
  out.on = true;
  out.rules = m.rules;
  out.line_rule = m.line_rule;
  const std::size_t at = std::min<std::size_t>(span, WorldEvents::kSpans - 1);

  // ---- The leads beside the talk record, as the frame read them ----
  if (a.talk.fade) {
    ++out.fade_read_by[at];
    if (*a.talk.fade >= 1.0f) {
      ++out.fade_full_by[at];
    } else if (*a.talk.fade > 0.0f) {
      ++out.fade_part_by[at];
    }
  }
  if (a.talk.spoken_read) {
    ++out.spoken_read_by[at];
    if (a.talk.spoken_self) {
      ++out.spoken_self_by[at];
    } else if (a.talk.spoken_to && names_someone(*a.talk.spoken_to)) {
      ++out.spoken_other_by[at];
    }
  }
  // ---- The leads for the menus by family (the thirty-fifth round), and the menus' open kinds beside them ----
  if (a.menu_leads.asked) {
    static_assert(WorldMenuLeads::kLeads == gal::roles::kMenuLeadCount + 1);
    WorldMenuLeads& menus = out.menus;
    menus.on = true;
    ++menus.asked;
    menus.failed += a.menu_leads.failed ? 1 : 0;
    const std::uint64_t since64 = now_ms >= mark_ms ? now_ms - mark_ms : 0;
    const auto since = static_cast<std::uint32_t>(std::min<std::uint64_t>(since64, 0xFFFF'FFFFu));
    const auto tally = [&](std::size_t lead, std::uint64_t value) {
      ++menus.read[lead];
      WorldMenuLeads::Row* row = nullptr;
      for (std::uint32_t i = 0; i < menus.n; ++i) {
        WorldMenuLeads::Row& r = menus.rows[i];
        if (r.lead == lead && r.span == at && r.value == value) {
          row = &r;
          break;
        }
      }
      if (row == nullptr) {
        if (menus.n >= menus.rows.size()) {
          ++menus.more;
          return;
        }
        row = &menus.rows[menus.n++];
        row->lead = static_cast<std::uint8_t>(lead);
        row->span = static_cast<std::uint8_t>(at);
        row->value = value;
        row->first_ms = since;
      }
      ++row->frames;
      row->last_ms = since;
    };
    for (std::size_t i = 0; i < a.menu_leads.values.size(); ++i) {
      if (a.menu_leads.values[i]) tally(i, *a.menu_leads.values[i]);
    }
    if (a.open_kinds) tally(WorldMenuLeads::kLeads - 1, *a.open_kinds);
  }
  if (a.offer.asked) {
    ++out.offer_asked;
    out.offer_failed += a.offer.failed ? 1 : 0;
    const bool shown = a.offer.shown && std::isfinite(*a.offer.shown) && *a.offer.shown > 0.0f;
    if (a.offer.kind && a.offer.shown) {
      ++out.offer_read_by[at];
      out.offer_shown_by[at] += shown ? 1 : 0;
      WorldEvents::Kind* row = nullptr;
      for (WorldEvents::Kind& k : out.kinds) {
        if (k.frames == 0 || (k.value == *a.offer.kind && k.span == at)) {
          row = &k;
          break;
        }
      }
      if (row == nullptr) {
        ++out.kinds_more;
      } else {
        row->value = *a.offer.kind;
        row->span = static_cast<std::uint32_t>(at);
        ++row->frames;
        row->shown += shown ? 1 : 0;
      }
    }
    if (a.offer.at_hand) {
      ++out.at_hand_by[at];
      if (a.offer.at_hand_spoken && names_someone(*a.offer.at_hand_spoken)) ++out.at_hand_spoken_by[at];
    }
  }

  // ---- The snapshot of this frame ----
  ++m.snap.seq;
  m.snap.mono_ms = now_ms;
  m.snap.life.main_player = a.player;
  m.snap.life.screen = a.player ? proto::Screen::InGame : proto::Screen::Unknown;
  gal::ErBackend::talk_into(a.talk, m.snap.ui);
  if (a.fields) {
    // The near list's characters, in the frames that read their fields; the frames between keep the last ones.
    m.snap.chars.clear();
    for (std::uint32_t i = 0; i < a.near_one_n; ++i) {
      const WorldAlone::NearOne& one = a.near_ones[i];
      if (!names_someone(one.handle)) continue;
      proto::Chr c;
      c.handle.raw = one.handle;
      c.param = one.param;
      c.entity = one.entity;
      c.kind = one.has_type ? static_cast<std::uint8_t>(one.type) : std::uint8_t{0};
      c.dead = one.dead;
      c.on_screen = one.on_screen;
      c.dist_m = one.distance >= 0.0f ? one.distance : std::numeric_limits<float>::infinity();
      c.bearing_deg = std::numeric_limits<float>::quiet_NaN();
      (void)m.snap.chars.try_push_back(c);
    }
  }
  // The character at hand, once the near list's numbers of this frame are in.
  if (a.offer.asked && a.offer.at_hand && a.offer.at_hand_handle && names_someone(*a.offer.at_hand_handle)) {
    WorldEvents::Hand* row = nullptr;
    for (WorldEvents::Hand& h : out.hands) {
      if (h.frames == 0 || (h.handle == *a.offer.at_hand_handle && h.span == at)) {
        row = &h;
        break;
      }
    }
    if (row == nullptr) {
      ++out.hands_more;
    } else {
      row->handle = *a.offer.at_hand_handle;
      row->span = static_cast<std::uint32_t>(at);
      ++row->frames;
      m.numbers_of(row->handle, row->entity, row->param);
    }
  }
  if (m.rules == 0) return;

  // ---- Augur's step, and what it told ----
  m.batch.clear();
  const std::uint64_t refused_before = m.augur.stats().refused;
  m.augur.step(augur::AugurInput{&m.snap, {}}, now_ms, m.ctx, m.batch);
  ++out.steps;
  out.refused += m.augur.stats().refused - refused_before;
  for (const augur::Event& ev : m.batch) {
    WorldEvent row;
    row.span = static_cast<std::uint32_t>(at);
    const std::uint64_t since = now_ms >= mark_ms ? now_ms - mark_ms : 0;
    row.since_mark_ms = static_cast<std::uint32_t>(std::min<std::uint64_t>(since, 0xFFFF'FFFFu));
    if (const auto* started = std::get_if<augur::NativeTalkStarted>(&ev.kind)) {
      row.kind = WorldEvent::kTalkStarted;
      row.record = started->signals.record;
      m.await_free = false;  // another talk before the offer came back: the one before has no second end
    } else if (const auto* ended = std::get_if<augur::NativeTalkEnded>(&ev.kind)) {
      row.kind = WorldEvent::kTalkEnded;
      row.held_ms = ended->held_ms;
      m.await_free = m.tell_free;
      m.ended_ms = now_ms;
    } else if (const auto* line = std::get_if<augur::NativeLineHeard>(&ev.kind)) {
      row.kind = line->phase == augur::LinePhase::Started ? WorldEvent::kLineStarted : WorldEvent::kLineEnded;
      row.line = line->talk_id.value_or(0);
      if (line->speaker && line->speaker->kind != augur::ActorRef::Kind::Player) row.speaker = line->speaker->handle.raw;
    } else {
      ++out.others;
      continue;
    }
    m.keep(out, row);
  }
  // The talk's second end (the thirty-fifth round): the first frame after a talk's end, that frame included, in
  // which the offer to talk is on screen again. The round's own telling, after Augur's events of the step.
  if (m.await_free && a.offer.shown && std::isfinite(*a.offer.shown) && *a.offer.shown > 0.0f) {
    WorldEvent row;
    row.kind = WorldEvent::kTalkFree;
    row.span = static_cast<std::uint32_t>(at);
    const std::uint64_t since = now_ms >= mark_ms ? now_ms - mark_ms : 0;
    row.since_mark_ms = static_cast<std::uint32_t>(std::min<std::uint64_t>(since, 0xFFFF'FFFFu));
    row.held_ms = static_cast<std::uint32_t>(std::min<std::uint64_t>(now_ms - m.ended_ms, 0xFFFF'FFFFu));
    m.keep(out, row);
    m.await_free = false;
  }
}

}  // namespace en::shell
