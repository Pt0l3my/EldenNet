#pragma once
// AI › Models and servers' Combat lines card (PAGES §4.6.2; NPC §9.5; roadmap S13.2.a slice 9 part d2): the bark
// pools' state in plain data the core fills (Core::pools_view) and en-overlay's space publishes (the topic `ai.pools`).
//
// - **Counts only.** A pool line is never listed before it plays (PAGES §4.6.2's rule), so nothing here holds a line,
//   a key's text or a prompt: the state, the session's batches, and per kind of NPC (a card) how many moments have
//   lines and how many lines they hold, from the variants read this session.
// - **Every kind listed** (G5's rule for counts): each card that may speak is a row, met this session or not; a card
//   whose variants were not read this session is `met = false`, its counts unknown rather than nought.
// - The card's words are our own (its `label_fallback`), never a runtime name.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace en::proto {

// What the pools are doing now, the first that holds in this order.
enum class PoolState : std::uint8_t {
  Closed,       // the pools' file is not open this session (no saves folder yet, or memory off)
  Unavailable,  // the file tripped, is newer than this version reads, or is missing: seed lines serve
  Off,          // pools.max_jobs_per_session is 0
  Preparing,    // a batch is in flight, or waits for its retry
  Paused,       // Pause AI
  Held,         // no model call is allowed now (the gate, the ladder)
  Talk,         // a conversation is open on a local model, which serves the reply alone
  Fight,        // someone is engaged, or a boss's bar is up
  Prebake,      // "Write lines now" runs: its variants are being read, or its next batch is about to start
  Ready,        // no moment is wanted: every kind met has its lines (or waits after failing twice)
  Spent,        // the session's batches are used, and moments are still wanted
  Away,         // not in the world (the title, a load): batches wait for the world, or "Write lines now"
  Calming,      // in the world, waiting for a minute of calm
};

struct PoolCardRow {
  std::string label;        // the card's own words, or a named character's name
  bool met = false;         // a variant of it was read this session
  std::size_t moments = 0;  // its keys with lines, as read this session
  std::size_t lines = 0;    // the lines they hold

  friend bool operator==(const PoolCardRow&, const PoolCardRow&) = default;
};

struct PoolsView {
  PoolState state = PoolState::Closed;
  std::string preparing;         // Preparing: the row's label of the batch in flight; empty for one with no row
  bool prebake = false;          // "Write lines now" runs
  std::uint32_t jobs = 0;        // batches started this session, within the cap
  std::uint32_t prebake_jobs = 0;  // batches "Write lines now" started, outside it
  std::uint32_t max_jobs = 0;    // pools.max_jobs_per_session
  std::size_t filled = 0;        // batches whose lines went in, this session
  std::size_t failed = 0;        // moments that failed twice and wait an hour
  std::vector<PoolCardRow> cards;  // each card that may speak, in the content's order, then who was met of the named

  friend bool operator==(const PoolsView&, const PoolsView&) = default;
};

}  // namespace en::proto
