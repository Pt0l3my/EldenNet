#pragma once
// The bark pools' file (NPC §9.5; MEM §8.1, §8.4, §8.5): `pools.sqlite`, global, shared by playthroughs, needing no
// account. Generated lines for each pool key, and each key's generation state. None of these opens a transaction:
// StoreCore wraps each request in one. A changed card hash retires a card's older lines, which stay 30 days for audit
// and are never served; `retired` holds the unix ms of their retirement (0: live).
#include <cstdint>
#include <filesystem>
#include <string>

#include "en/proto/store.hpp"
#include "en/store/db.hpp"

namespace en::store {

struct Pools {
  Db db;
  std::filesystem::path path;
  std::int64_t now_ms = 0;  // the wall time of the request being run, in unix ms
};

// NPC §9.5: retired lines are kept this long, then purged.
inline constexpr std::int64_t kPoolRetiredKeepMs = std::int64_t{30} * 24 * 60 * 60 * 1000;

// A key's text from its parts, as the core's PoolKey writes it: `{card}@{card_hash}/{variant}/{trigger}/{ctx}`.
[[nodiscard]] std::string pool_key_text(const proto::db::PoolPut& p);

// A batch's lines for its key (a line whose norm the key holds is skipped) and the key marked `ok`, its attempts
// counted. Invalid: a part empty or holding '/', or a line or norm empty.
[[nodiscard]] Result<void> put_pool_lines(Pools& pools, const proto::db::PoolPut& p);
// A key's state, written over the last. Invalid: an unknown status or an empty key.
[[nodiscard]] Result<void> put_pool_key(Pools& pools, const proto::db::PoolKeyState& k);
// A card's live lines of any other hash retired, and its keys of any other hash dropped; the rows changed.
[[nodiscard]] Result<std::uint64_t> retire_pool_lines(Pools& pools, const proto::db::PoolRetire& r);
// Lines retired longer than kPoolRetiredKeepMs deleted; the rows deleted.
[[nodiscard]] Result<std::uint64_t> purge_pool_lines(Pools& pools);
// A card variant's live lines, the newest kPoolKeyLines of each key (by key, then oldest first), and its keys' states.
[[nodiscard]] Result<proto::db::PoolRows> pool_rows(const Pools& pools, const proto::db::PoolQuery& q);

// The path of the copy taken before migrating the pools file from `from` to `to`, beside it (MEM §10). An older copy
// of the same name is removed first.
[[nodiscard]] std::filesystem::path pools_pre_migration(const std::filesystem::path& live, std::uint32_t from,
                                                        std::uint32_t to);

}  // namespace en::store
