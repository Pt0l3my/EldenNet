#pragma once
// Bark pools, parts (b) and (c) of S13.2.a slice 9 (NPC §9.5; MEM §8.1, §8.4): the generated lines the core serves,
// the store requests that keep them, and the job that makes them. Pure: the store is en-store's, on T9, behind C8, and
// the model is en-llm's `bark_pool` slot.
//
// `PoolCache` holds the lines by pool key, a card variant at a time as the store answered them; serving reads it before
// the seeds (NPC §9.5's serving order) and never touches the store. `PoolPath` asks for them: once the shell says T9
// holds the pools file (CoreInput::Account's `pools`), it retires each loaded card's lines of an older hash, once per
// content load, and reads a card variant's lines the first time the variant is seen in a session. Its requests come
// from its own sequence numbers (kPoolSeq up), so the core routes their answers here before the playthrough's path; a
// pools file that is off (PoolsOff) or missing (NotOpen) stops every pools request for the session, and seeds serve.
//
// The job (part c) fills the keys of the variants the store has answered for, one at a time: at a calm moment (60 s
// without a combat signal and no boss bars, the AI allowed and not paused: the core's word), at most
// `pools.max_jobs_per_session` jobs a session (0 is off). A variant's keys are its card's triggers whose lines are
// `pool` or `pool_then_seed`, in triggers.toml's order: a combat trigger's `vs:tarnished` key, then its `vs:other` one
// where its event can set two others against each other, and `idle`'s key where the Tarnished is (`{region}:{time}:-`)
// for a card that says ambient lines; then, for such a card, what it says to its own at rest (NPC §9.8): `greet_npc`,
// and an answer once the line it answers has lines (`answer:idle`, `answer:greet_npc`), each with no place or hour in
// it (`-:-:-`). A key is filled when the store holds no state for it, or a `pending` one, or a
// `failed` one whose wait has passed; a key that is `ok` keeps its lines (no refill yet). A card that may not speak
// asks for none. The job's reply is held to validate_pool_batch; a batch of 8 or more good lines goes into the store
// (PoolPut) and the variant is read again, so serving has them at once. A failed job (no reply, an unreadable one, too
// few good lines) is tried once more 5 s later, told what the first batch missed; a second failure marks the key
// `failed` with a wait of an hour, and the seeds serve. The job's call has its own request ids (kPoolRequests up).
// A job in flight when the calm ends is let finish, as the memory job's, but while a conversation is open on a local
// model (NetHealth::dialogue_local) no job starts and a running one is cancelled and given back (part d).
//
// The calls' record (part d): each call is a row of the Requests page (CallNote::Batch, the card's label as its
// speaker), read "pool filled" once its lines went in and "not shown" when they were refused.
//
// A persona who fights (part e; NPC §9.11) has a card of its own (cards.hpp's persona_bark_card) among the cards, one
// variant per stage: its stage is read as the persona is met there, and its keys are its combat triggers' (and the
// unseeded `foe_fled` and `foe_healed`), `vs:other` first for a persona who can be summoned, never `idle` or
// `player_fell`. Its prompt is the persona's block at that stage. "Write lines now" reads no persona's stage it has
// not met: a persona's variants come only from meeting it.
//
// "Write lines now" (part d2; PAGES §4.6.2; NPC §9.5's pre-bake): the player asks for every variant of every card
// that may speak to be read and filled now. Its batches start at rest, which is the title screen, or the calm in the
// world without its minute's hold, and they are counted apart from the session's cap. It ends when no key is wanted
// and every variant it asked for has been read; the cap set to 0 ends it, as does a new content load.
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/bark_pool.hpp"
#include "en/core/gate.hpp"
#include "en/core/serving.hpp"
#include "en/proto/llm.hpp"
#include "en/core/conversation.hpp"  // CallNote
#include "en/proto/store.hpp"

namespace en::core {

struct Card;
struct Persona;
class Directory;
struct Trigger;
class Triggers;

// The pools' request ids: their own range of LlmRequest ids, above the memory job's (core.hpp's ranges).
inline constexpr proto::RequestId kPoolRequests = proto::RequestId{1} << 51;
inline constexpr Mono kPoolCalmMs = 60000;               // NPC §9.5: 60 s without a combat signal
inline constexpr Mono kPoolRetryMs = 5000;               // the job's one retry, this long after its failure
inline constexpr std::int64_t kPoolBackoffMs = 3600000;  // a failed key's wait (NPC §9.5)

// What the job reads beside its own state, the core's on each step.
struct PoolJobInput {
  std::span<const Card> cards;  // the content load's, then its personas' who fight (cards.hpp's persona_bark_card)
  const Directory* personas = nullptr;  // the content load's: a persona's card's persona (its block in the prompt)
  const Triggers* triggers = nullptr;
  std::span<const ContentFile> prompts;  // prompts/pool/ and prompts/registers/
  const SeedWords* words = nullptr;
  const Lexicon* lexicon = nullptr;
  const Sanitizer* sanitizer = nullptr;
  std::span<const std::string> player_names;  // the Tarnished's name as the game shows it
  std::string_view idle_ctx;                  // `{region}:{time}:-` where the Tarnished is; empty: no idle key
  std::uint32_t max_jobs = 0;                 // Behaviour::pools.max_jobs_per_session; 0 is off
  bool calm = false;                          // the core's calm (above), held kPoolCalmMs
  bool rest = false;                          // "Write lines now"'s: the title, or the calm without its hold
  const LightList* light = nullptr;           // the light check's keys (O224); null while features.light_check is off
  Safety safety = Safety::Faithful;           // Behaviour::safety, for what a batch may hold
};

// A card's variant by its id; nothing for a stage that bars its fighter's keys, which is no variant of its card (K278).
[[nodiscard]] std::optional<std::uint8_t> variant_index(const Card& card, std::string_view variant);
// Whether a persona speaks a trigger's pool lines: its combat keys (NPC §9.11), and the keys no one seeds
// (`foe_fled`, `foe_healed`), never `idle`, which is a card's; `player_fell` only for a character whose bio seeds it
// (NPC §4.5), as the seed is what says that it gloats at all.
[[nodiscard]] bool persona_trigger(const Card& card, const Trigger& t);

// The keys the job fills for a card's variant, in its order: each trigger with lines of its own, against the Tarnished
// and, where the trigger meets others, against another foe (first for a persona who can be summoned); an idle key at
// `idle_ctx` for a card that mutters. A persona's card gives its persona too. A set asks for the same ones outside the
// game (eval_pool.hpp).
[[nodiscard]] std::vector<PoolKey> pool_keys(const Card& card, std::string_view variant, const Triggers& triggers,
                                             std::string_view idle_ctx, const Persona* persona);
// What a common fighter who mutters says to its own at rest (NPC §9.8), in the job's order: a greeting, the answer to a
// mutter, the answer to a greeting; the job fills an answer once the line it answers has lines of its own. None for a
// card that doesn't mutter; a persona's says these live.
[[nodiscard]] std::vector<PoolKey> calm_keys(const Card& card, std::string_view variant, const Triggers& triggers);

class PoolCache {
 public:
  // A card variant's lines replace what the cache held for it.
  void fill(const proto::db::PoolRows& rows);
  // A key's lines, oldest first (empty: none).
  [[nodiscard]] std::span<const LineRef> lines(std::string_view key) const;
  // NPC §9.5's idle fallback for an idle key `{card}@{hash}/{variant}/idle/{r}:{t}:{w}`: the first of {r}:{t}:{w},
  // {r}:{t}:- and {r}:-:- with lines, and its lines; the key itself and nothing when none has.
  [[nodiscard]] std::pair<std::string, std::span<const LineRef>> idle(std::string_view key) const;
  [[nodiscard]] std::size_t size() const noexcept { return lines_held_; }
  // The keys starting with `prefix` that hold lines, and their lines (the Combat lines card's counts).
  [[nodiscard]] std::pair<std::size_t, std::size_t> counts(std::string_view prefix) const;
  void clear() noexcept;

 private:
  std::map<std::string, std::vector<LineRef>, std::less<>> by_key_;
  std::size_t lines_held_ = 0;
};

class PoolPath {
 public:
  // The shell's word (CoreInput::Account): T9 holds the pools file. Without it nothing is asked.
  void attach(bool pools) noexcept;
  // The cards of a content load (each card's id and hash): the cache empties, and each card's older lines are retired
  // once the path is attached.
  void set_cards(std::span<const Card> cards);
  // A card variant in the world: its lines are read the first time in the session.
  void saw(const Card& card, std::string_view variant);
  // "Write lines now": every variant of each card that may speak is read (as saw()), and its keys are filled at
  // rest, outside the session's cap. False, and nothing done, while the path is not attached or is off.
  bool prebake(std::span<const Card> cards);
  // Whether a result is the pools' (by its sequence number), and if so taken. A key's wait is the store's time to
  // its next try, counted from `at`.
  bool on_result(const proto::DbResult& r, Mono at);
  // The job: a retry that is due, or the next key's call, into the step's LLM requests.
  void step(Mono at, const PoolJobInput& in, std::vector<proto::LlmRequest>& out);
  // An event of the job's call (an id from kPoolRequests up); only its end is read.
  void on_llm(const proto::LlmEvent& e, Mono at, const PoolJobInput& in);
  // A conversation on a local model is open (NPC §9.5): the call in flight is cancelled and its job given back; its
  // key stays wanted, with no attempt counted. A retry waiting is dropped likewise.
  void yield(std::vector<proto::RequestId>& cancels);
  // The job's notes for the calls' record since the last time (a batch sent, its lines put in or refused), in order.
  void notes(std::vector<CallNote>& out);
  // The requests waiting, into the step's store requests.
  void pump(std::vector<proto::DbRequest>& out);

  [[nodiscard]] const PoolCache& cache() const noexcept { return cache_; }
  // Off for the session: the pools file tripped, is newer than this build reads, or is not there.
  [[nodiscard]] std::optional<proto::db::Fault> off() const noexcept { return off_; }
  [[nodiscard]] bool attached() const noexcept { return attached_; }
  // The variants asked for this session, and those answered (for the tests and the page's row, part d).
  [[nodiscard]] std::size_t asked() const noexcept { return asked_.size(); }
  [[nodiscard]] std::size_t answered() const noexcept { return answered_; }
  // The job's counts this session: started, whose lines went in, and failed twice (for the tests and part d's row).
  [[nodiscard]] std::uint32_t jobs() const noexcept { return jobs_; }
  [[nodiscard]] std::size_t filled() const noexcept { return filled_; }
  [[nodiscard]] std::size_t failed() const noexcept { return failed_; }
  // The key of the job in flight or waiting for its retry; empty when none.
  [[nodiscard]] std::string running() const;
  // "Write lines now" runs, and the batches it started.
  [[nodiscard]] bool prebaking() const noexcept { return prebake_; }
  [[nodiscard]] std::uint32_t prebake_jobs() const noexcept { return prebake_jobs_; }
  // Whether a key is wanted now (the job would start one, calm and within its cap).
  [[nodiscard]] bool wanted(Mono at, const PoolJobInput& in) const { return next_key(at, in).has_value(); }
  // Whether a variant of the card was asked for this session.
  [[nodiscard]] bool met(std::string_view card, std::string_view hash) const;

 private:
  struct KeyState {
    std::string status;  // ok, failed or pending: the store's, or ours since
    std::uint32_t attempts = 0;
    std::optional<Mono> due;  // a failed key's next try
  };
  struct Variant {
    std::string card, hash, variant;
  };
  struct Run {
    PoolKey key;
    std::uint32_t tries = 0;
    std::string reminder;
    std::optional<proto::RequestId> request;
    std::optional<Mono> retry_at;
    bool prebake = false;  // started by "Write lines now", outside the cap
    std::shared_ptr<const LightKeys> light;  // a persona's keys its prompt left live (light_for); null: none
  };

  void send(proto::DbRequest::Op op, std::string what);
  void retire_all();
  void drop_queue() noexcept;  // what was never sent is forgotten
  [[nodiscard]] std::optional<PoolKey> next_key(Mono at, const PoolJobInput& in) const;
  void call(const PoolJobInput& in, std::vector<proto::LlmRequest>& out);

  bool attached_ = false;
  std::optional<proto::db::Fault> off_;
  std::uint64_t seq_ = proto::db::kPoolSeq;
  std::vector<proto::DbRequest> queue_;
  std::map<std::uint64_t, std::string> in_flight_;            // by sequence number: what it asked ("" for a write)
  std::vector<std::pair<std::string, std::string>> cards_;  // the loaded cards' ids and hashes
  bool retired_ = false;                                      // this content load's retirements were sent
  std::set<std::string, std::less<>> asked_;                  // "{card}@{hash}/{variant}"
  std::size_t answered_ = 0;
  PoolCache cache_;
  std::vector<Variant> variants_;                      // answered, in that order: the job's order
  std::map<std::string, KeyState, std::less<>> states_;  // by key
  std::set<std::string, std::less<>> skip_;              // keys whose prompt would not render, this content load
  std::optional<Run> run_;
  std::vector<CallNote> notes_;
  proto::RequestId next_id_ = kPoolRequests;
  bool prebake_ = false;
  std::set<std::string, std::less<>> unread_;  // "{card}@{hash}/{variant}" asked for and not yet answered
  std::uint32_t prebake_jobs_ = 0;
  std::uint32_t jobs_ = 0;
  std::size_t filled_ = 0;
  std::size_t failed_ = 0;
};

}  // namespace en::core
