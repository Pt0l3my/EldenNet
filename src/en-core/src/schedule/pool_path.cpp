#include "en/core/pool_path.hpp"

#include <algorithm>
#include <type_traits>
#include <variant>

#include "en/core/bark_lint.hpp"
#include "en/core/barks.hpp"
#include "en/core/cards.hpp"
#include "en/core/identity.hpp"
#include "en/core/light_check.hpp"
#include "en/core/triggers.hpp"

namespace en::core {

namespace {

// "{card}@{hash}/{variant}/": the prefix of every key of a card variant.
std::string variant_prefix(std::string_view card, std::string_view hash, std::string_view variant) {
  std::string out;
  out.reserve(card.size() + hash.size() + variant.size() + 3);
  out.append(card).append("@").append(hash).append("/").append(variant).append("/");
  return out;
}

const Card* find_card(std::span<const Card> cards, std::string_view id, std::string_view hash) {
  for (const Card& c : cards) {
    if (c.id == id && c.hash == hash) return &c;
  }
  return nullptr;
}

std::optional<std::uint8_t> variant_index(const Card& c, std::string_view variant) {
  for (std::size_t i = 0; i < c.variants.size() && i < 256; ++i) {
    if (c.variants[i].id == variant) return static_cast<std::uint8_t>(i);
  }
  return std::nullopt;
}

// A persona's card's persona (part e), from the content load's directory; null for a card.
const Persona* persona_for(const PoolJobInput& in, const Card& card) {
  const std::string_view id = persona_of(card);
  if (id.empty() || in.personas == nullptr) return nullptr;
  const std::optional<std::size_t> i = in.personas->find(id);
  return i ? &in.personas->persona(*i) : nullptr;
}

// Whether a persona speaks a trigger's pool lines: its combat keys (NPC §9.11), and the keys no one seeds
// (`foe_fled`, `foe_healed`), never `idle`, which is a card's; `player_fell` only for a character whose bio seeds it
// (NPC §4.5), as the seed is what says that it gloats at all.
bool persona_trigger(const Card& card, const Trigger& t) {
  if (t.lines == LineSource::Pool || card.seed.contains(t.id)) return true;
  return std::find(kPersonaCombatKeys.begin(), kPersonaCombatKeys.end(), t.id) != kPersonaCombatKeys.end();
}

// A failed call's word for the key's state (proto's PoolKeyState::last_error): a CallOutcome's, or ours.
const char* failure_word(proto::ErrorClass e) noexcept {
  switch (e) {
    case proto::ErrorClass::FirstTokenTimeout:
    case proto::ErrorClass::TotalTimeout: return "timed out";
    case proto::ErrorClass::Refused: return "refused";
    default: return "failed";
  }
}

}  // namespace

void PoolCache::fill(const proto::db::PoolRows& rows) {
  const std::string prefix = variant_prefix(rows.card, rows.card_hash, rows.variant);
  for (auto it = by_key_.lower_bound(prefix); it != by_key_.end() && it->first.starts_with(prefix);) {
    lines_held_ -= it->second.size();
    it = by_key_.erase(it);
  }
  for (const proto::db::PoolLineRow& row : rows.lines) {
    if (!row.key.starts_with(prefix)) continue;  // the store's range is the prefix's; never another variant's
    auto& lines = by_key_[row.key];
    if (lines.size() >= proto::db::kPoolKeyLines) continue;
    lines.push_back(LineRef{pool_line_id(row.id), row.text, true});
    ++lines_held_;
  }
}

std::span<const LineRef> PoolCache::lines(std::string_view key) const {
  const auto it = by_key_.find(key);
  if (it == by_key_.end()) return {};
  return it->second;
}

std::pair<std::string, std::span<const LineRef>> PoolCache::idle(std::string_view key) const {
  // The ctx is the last part: "{r}:{t}:{w}". Region names hold no ':' or '/', so the last two ':' split it.
  const std::size_t slash = key.rfind('/');
  const std::size_t w = key.rfind(':');
  const std::size_t t = w == std::string_view::npos || w == 0 ? std::string_view::npos : key.rfind(':', w - 1);
  if (slash == std::string_view::npos || t == std::string_view::npos || t < slash) return {std::string(key), {}};
  const std::string_view head = key.substr(0, t + 1);  // "...{r}:"
  const std::string_view time = key.substr(t + 1, w - t - 1);
  const std::string tries[3] = {std::string(key), std::string(head).append(time).append(":-"),
                                std::string(head).append("-:-")};
  for (std::size_t i = 0; i < 3; ++i) {
    if (i > 0 && tries[i] == tries[i - 1]) continue;  // the key was already {r}:{t}:- or {r}:-:-
    if (const auto found = lines(tries[i]); !found.empty()) return {tries[i], found};
  }
  return {std::string(key), {}};
}

std::pair<std::size_t, std::size_t> PoolCache::counts(std::string_view prefix) const {
  std::size_t keys = 0;
  std::size_t lines = 0;
  for (auto it = by_key_.lower_bound(prefix); it != by_key_.end() && it->first.starts_with(prefix); ++it) {
    if (it->second.empty()) continue;
    ++keys;
    lines += it->second.size();
  }
  return {keys, lines};
}

void PoolCache::clear() noexcept {
  by_key_.clear();
  lines_held_ = 0;
}

void PoolPath::attach(bool pools) noexcept {
  attached_ = pools;
  if (!pools) {
    drop_queue();
    return;
  }
  if (!retired_ && !cards_.empty()) retire_all();
}

void PoolPath::set_cards(std::span<const Card> cards) {
  cache_.clear();
  asked_.clear();
  unread_.clear();
  variants_.clear();
  states_.clear();
  skip_.clear();
  run_.reset();  // its reply, if one comes, finds no run
  prebake_ = false;  // a new content load ends "Prepare lines now"; the player may ask again
  cards_.clear();
  cards_.reserve(cards.size());
  for (const Card& c : cards) cards_.emplace_back(c.id, c.hash);
  retired_ = false;
  if (attached_ && !off_) retire_all();
}

void PoolPath::saw(const Card& card, std::string_view variant) {
  // A persona's stage that bars its combat keys (K278) is no variant of its card: nothing to read.
  if (!attached_ || off_ || variant.empty() || (!persona_of(card).empty() && !variant_index(card, variant))) return;
  std::string what = variant_prefix(card.id, card.hash, variant);
  what.pop_back();  // "{card}@{hash}/{variant}"
  if (asked_.contains(what)) return;
  asked_.insert(what);
  unread_.insert(what);
  send(proto::db::PoolQuery{card.id, card.hash, std::string(variant)}, std::move(what));
}

bool PoolPath::prebake(std::span<const Card> cards) {
  if (!attached_ || off_) return false;
  for (const Card& c : cards) {
    // A persona's stages are read as the persona is met, at its stage then (never a stage it has not reached).
    if (!c.may_speak() || !persona_of(c).empty()) continue;
    for (const CardVariant& v : c.variants) saw(c, v.id);
  }
  prebake_ = true;
  return true;
}

bool PoolPath::met(std::string_view card, std::string_view hash) const {
  std::string prefix = std::string(card).append("@").append(hash).append("/");
  const auto it = asked_.lower_bound(prefix);
  return it != asked_.end() && it->starts_with(prefix);
}

bool PoolPath::on_result(const proto::DbResult& r, Mono at) {
  const auto it = in_flight_.find(r.seq);
  if (it == in_flight_.end()) return false;
  if (!it->second.empty()) unread_.erase(it->second);  // a read answered, whatever its answer
  in_flight_.erase(it);
  std::visit(
      [&](const auto& v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, proto::db::PoolRows>) {
          cache_.fill(v);
          ++answered_;
          const auto same = [&](const Variant& x) {
            return x.card == v.card && x.hash == v.card_hash && x.variant == v.variant;
          };
          if (std::none_of(variants_.begin(), variants_.end(), same)) {
            variants_.push_back(Variant{v.card, v.card_hash, v.variant});
          }
          for (const proto::db::PoolKeyState& k : v.keys) {
            KeyState ks{k.status, k.attempts, std::nullopt};
            if (k.next_try_at) {
              const std::int64_t wait = std::max<std::int64_t>(*k.next_try_at - v.now_ms, 0);
              ks.due = at + static_cast<Mono>(wait);
            }
            states_[k.key] = std::move(ks);
          }
        } else if constexpr (std::is_same_v<T, proto::db::PoolsOff>) {
          off_ = v.cause;
          run_.reset();
          prebake_ = false;
          drop_queue();
        } else if constexpr (std::is_same_v<T, proto::db::Failed>) {
          // No pools file (NotOpen) is off for the session; a request's own fault (Invalid, Busy) is not, and the
          // variant it asked for serves its seeds until the next content load or session.
          if (v.fault == proto::db::Fault::NotOpen || v.fault == proto::db::Fault::TooNew) {
            off_ = v.fault;
            run_.reset();
            prebake_ = false;
            drop_queue();
          }
        }
      },
      r.result);
  return true;
}

std::vector<PoolKey> pool_keys(const Card& card, std::string_view variant, const Triggers& triggers,
                               std::string_view idle_ctx, const Persona* persona) {
  std::vector<PoolKey> out;
  // A persona who can be summoned meets other foes first: its `vs:other` keys come before its `vs:tarnished` ones.
  const bool other_first = persona != nullptr && persona->record.contains("companion");
  std::set<std::string_view> done;  // a trigger of several rows (one per kind) counts once
  const std::span<const Trigger> rows = triggers.rows();
  for (const Trigger& t : rows) {
    if (t.lines != LineSource::Pool && t.lines != LineSource::PoolThenSeed) continue;
    if (persona != nullptr && !persona_trigger(card, t)) continue;
    if (!done.insert(t.id).second) continue;
    const auto add = [&](std::string_view ctx) {
      out.push_back(PoolKey{card.id, card.hash, std::string(variant), t.id, std::string(ctx)});
    };
    if (t.reaction == Reaction::Idle) {
      if (card.ambient && !idle_ctx.empty()) add(idle_ctx);
      continue;
    }
    // A trigger of several rows meets others when any of its kinds does.
    const bool others = std::any_of(rows.begin(), rows.end(),
                                    [&](const Trigger& u) { return u.id == t.id && meets_others(u); });
    if (others && other_first) add("vs:other");
    add("vs:tarnished");
    if (others && !other_first) add("vs:other");
  }
  return out;
}

std::vector<PoolKey> calm_keys(const Card& card, std::string_view variant, const Triggers& triggers) {
  std::vector<PoolKey> out;
  if (!card.ambient) return out;
  const auto live = [&](Reaction r) {
    const Trigger* t = triggers.find(to_string(r));
    return t != nullptr && t->lines == LineSource::LiveThenSeed;
  };
  const auto add = [&](std::string_view trigger) {
    out.push_back(PoolKey{card.id, card.hash, std::string(variant), std::string(trigger), std::string(kCalmCtx)});
  };
  if (live(Reaction::GreetNpc)) add(to_string(Reaction::GreetNpc));
  if (live(Reaction::Answer)) {
    add(answer_key(motive_of(Reaction::Idle)));
    if (live(Reaction::GreetNpc)) add(answer_key(motive_of(Reaction::GreetNpc)));
  }
  return out;
}

std::string PoolPath::running() const { return run_ ? run_->key.text() : std::string(); }

std::optional<PoolKey> PoolPath::next_key(Mono at, const PoolJobInput& in) const {
  const auto wanted = [&](const std::string& key) {
    if (skip_.contains(key)) return false;
    const auto st = states_.find(key);
    if (st == states_.end()) return cache_.lines(key).empty();
    if (st->second.status == "pending") return true;
    return st->second.status == "failed" && st->second.due && at >= *st->second.due;
  };
  for (const Variant& v : variants_) {
    const Card* card = find_card(in.cards, v.card, v.hash);
    if (card == nullptr || !card->may_speak() || !variant_index(*card, v.variant)) continue;
    const Persona* persona = persona_for(in, *card);
    if (!persona_of(*card).empty() && persona == nullptr) continue;
    for (PoolKey& k : pool_keys(*card, v.variant, *in.triggers, in.idle_ctx, persona)) {
      if (wanted(k.text())) return std::move(k);
    }
    // Then what a card says to its own at rest: an answer once the line it answers has lines of its own (a mutter's in
    // any place or hour).
    if (persona != nullptr) continue;
    const std::string prefix = variant_prefix(v.card, v.hash, v.variant);
    for (PoolKey& k : calm_keys(*card, v.variant, *in.triggers)) {
      if (k.base() == to_string(Reaction::Answer)) {
        if (cache_.counts(prefix + std::string(k.detail()) + "/").first == 0) continue;
      }
      if (wanted(k.text())) return std::move(k);
    }
  }
  return std::nullopt;
}

void PoolPath::step(Mono at, const PoolJobInput& in, std::vector<proto::LlmRequest>& out) {
  if (!attached_ || off_ || in.triggers == nullptr || in.words == nullptr || in.lexicon == nullptr ||
      in.sanitizer == nullptr) {
    return;
  }
  if (in.max_jobs == 0) prebake_ = false;  // pools off ends "Prepare lines now" too
  // A batch of "Prepare lines now" runs at rest (the title, or the calm without its hold); the job's own, calm.
  const bool may = in.calm || (prebake_ && in.rest);
  if (run_) {
    if (!run_->request && run_->retry_at && at >= *run_->retry_at && (in.calm || (run_->prebake && in.rest))) {
      call(in, out);
    }
    return;
  }
  if (!may || in.max_jobs == 0 || (!prebake_ && jobs_ >= in.max_jobs)) return;
  std::optional<PoolKey> key = next_key(at, in);
  if (!key) {
    if (prebake_ && unread_.empty()) prebake_ = false;  // every variant read and none wanted: done
    return;
  }
  if (prebake_) {
    ++prebake_jobs_;
  } else {
    ++jobs_;
  }
  run_ = Run{std::move(*key), 0, std::string(), std::nullopt, std::nullopt, prebake_, nullptr};
  call(in, out);
}

void PoolPath::call(const PoolJobInput& in, std::vector<proto::LlmRequest>& out) {
  Run& run = *run_;
  run.retry_at.reset();
  const Card* card = find_card(in.cards, run.key.card, run.key.card_hash);
  const std::optional<std::uint8_t> variant = card ? variant_index(*card, run.key.variant) : std::nullopt;
  std::vector<std::string> recent;
  for (const LineRef& l : cache_.lines(run.key.text())) recent.push_back(l.text);
  PoolPromptInput pin;
  pin.card = card;
  pin.variant = variant.value_or(0);
  pin.persona = card != nullptr ? persona_for(in, *card) : nullptr;
  pin.key = run.key;
  pin.recent = recent;
  pin.reminder = run.reminder;
  auto messages = card && variant ? pool_messages(in.prompts, pin)
                                  : proto::Expected<std::vector<proto::Message>, std::string>(
                                        proto::Unexpected{std::string("the key's card is not loaded")});
  if (!messages) {  // a defect of the pack's prompts: the key waits for the next content load
    skip_.insert(run.key.text());
    run_.reset();
    return;
  }
  proto::ChatRequest c;
  c.slot = std::string(proto::kBarkPool);
  c.purpose = proto::Purpose::Background;
  run.light = in.light != nullptr && pin.persona != nullptr ? light_for(*in.light, pin.persona->id, *messages) : nullptr;
  c.messages = std::move(*messages);
  c.json_schema = pool_schema();
  ++run.tries;
  run.request = next_id_++;
  notes_.push_back(CallNote{CallNote::What::Batch, *run.request, 0, 0, c.slot, card->label_fallback, {}});
  out.push_back(proto::LlmRequest::chat(*run.request, std::move(c)));
}

void PoolPath::yield(std::vector<proto::RequestId>& cancels) {
  if (!run_) return;
  if (run_->request) cancels.push_back(*run_->request);
  const bool prebake = run_->prebake;
  run_.reset();  // its late end finds no job
  std::uint32_t& given = prebake ? prebake_jobs_ : jobs_;
  if (given > 0) --given;
}

void PoolPath::notes(std::vector<CallNote>& out) {
  for (CallNote& n : notes_) out.push_back(std::move(n));
  notes_.clear();
}

void PoolPath::on_llm(const proto::LlmEvent& e, Mono at, const PoolJobInput& in) {
  if (!run_ || !run_->request || e.id != *run_->request || e.kind != proto::EventKind::Ended) return;
  Run& run = *run_;
  run.request.reset();
  const proto::ChatResult result = e.chat.value_or(proto::ChatResult{});
  const std::string key = run.key.text();
  const Card* card = find_card(in.cards, run.key.card, run.key.card_hash);
  if (card == nullptr || in.words == nullptr || in.lexicon == nullptr || in.sanitizer == nullptr) {
    run_.reset();
    return;
  }
  std::string error;
  std::optional<PoolBatch> batch;
  if (result.error == proto::ErrorClass::None) {
    if (const std::optional<std::vector<std::string>> lines = parse_pool_reply(result.text)) {
      std::vector<std::string> kept;
      for (const LineRef& l : cache_.lines(key)) kept.push_back(l.text);
      PoolChecks checks;
      checks.card = card;
      checks.words = in.words;
      checks.lexicon = in.lexicon;
      checks.sanitizer = in.sanitizer;
      checks.safety = in.safety;
      checks.player_names = in.player_names;
      checks.key_lines = kept;
      checks.light = run.light.get();
      batch = validate_pool_batch(run.key, *lines, checks);
      for (const PoolRejection& r : batch->rejected) {  // O224: each catch on the batch's row, by short ids alone
        if (r.hard != HardList::Light || !run.light || r.index >= lines->size()) continue;
        notes_.push_back(CallNote{CallNote::What::Light, e.id, 0, 0, proto::to_string(proto::LightEnd::Dropped), {},
                                  light_catch(light_keys_in((*lines)[r.index], *run.light))});
      }
      if (batch->ok()) {
        proto::db::PoolPut put{run.key.card, run.key.card_hash, run.key.variant, run.key.trigger, run.key.ctx, {},
                               result.model};
        for (std::string& line : batch->accepted) {
          std::string norm = normalised_line(line);
          put.lines.push_back(proto::db::PoolLine{std::move(line), std::move(norm)});
        }
        send(std::move(put), std::string());
        send(proto::db::PoolQuery{run.key.card, run.key.card_hash, run.key.variant},
             run.key.card + "@" + run.key.card_hash + "/" + run.key.variant);
        KeyState& st = states_[key];
        st.status = "ok";
        st.due.reset();
        ++filled_;
        notes_.push_back(CallNote{CallNote::What::Filled, e.id, 0, 0, {}, {}, {}});
        run_.reset();
        return;
      }
      error = "too few";
    } else {
      error = "unreadable";
    }
    notes_.push_back(CallNote{CallNote::What::Withheld, e.id, 0, 0, {}, {}, {}});  // answered, its lines refused
  } else {
    error = failure_word(result.error);
  }
  if (run.tries < 2) {
    // NPC §9.5's one retry, told what the first batch missed (nothing to tell after a provider's failure).
    run.reminder = result.error == proto::ErrorClass::None ? pool_reminder(batch ? &*batch : nullptr) : std::string();
    run.retry_at = at + kPoolRetryMs;
    return;
  }
  KeyState& st = states_[key];
  st.status = "failed";
  ++st.attempts;
  st.due = at + static_cast<Mono>(kPoolBackoffMs);
  send(proto::db::PoolKeyState{key, "failed", st.attempts, std::nullopt, error, kPoolBackoffMs}, std::string());
  ++failed_;
  run_.reset();
}

void PoolPath::pump(std::vector<proto::DbRequest>& out) {
  if (queue_.empty()) return;
  if (!attached_ || off_) {
    drop_queue();
    return;
  }
  for (auto& req : queue_) out.push_back(std::move(req));
  queue_.clear();
}

void PoolPath::send(proto::DbRequest::Op op, std::string what) {
  proto::DbRequest req;
  req.seq = seq_++;
  req.op = std::move(op);
  in_flight_.emplace(req.seq, std::move(what));
  queue_.push_back(std::move(req));
}

void PoolPath::drop_queue() noexcept {
  for (const proto::DbRequest& req : queue_) {
    if (const auto it = in_flight_.find(req.seq); it != in_flight_.end()) {
      if (!it->second.empty()) unread_.erase(it->second);
      in_flight_.erase(it);
    }
  }
  queue_.clear();
}

void PoolPath::retire_all() {
  retired_ = true;
  for (const auto& [id, hash] : cards_) send(proto::db::PoolRetire{id, hash}, std::string());
}

}  // namespace en::core
