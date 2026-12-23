// The saved characters for the dashboard with the game closed (O76; proposal 0014 §6): their list, and one file opened
// for reading alone. Nothing here writes a byte of a playthrough's file: the connection is read-only, no backup is
// rotated, no save is compared, no migration runs and no conversation is recovered.
#include <algorithm>
#include <utility>

#include "en/store/files.hpp"
#include "en/store/migrate.hpp"
#include "en/store/store.hpp"

namespace en::store {

namespace db = proto::db;

namespace {

using State = db::SavedCharacter::State;

// Whether this build reads a file of that version as it stands: its own version, or a newer one that says an older
// reader may (MEM §10). An older one would need its migrations first.
Result<State> state_of(const Db& d) {
  auto version = user_version(d);
  if (!version) return Unexpected{version.error()};
  const std::uint32_t top = top_of(playthrough_migrations());
  if (*version == top) return State::Ready;
  if (*version < top) return State::Older;
  auto oldest = meta_get(d, "schema_min_reader");
  if (!oldest) return Unexpected{oldest.error()};
  const auto n = number_of(oldest->value_or(""));
  return n && *n <= static_cast<std::int64_t>(top) ? State::Ready : State::Newer;
}

// A file open for reading, with meta's counters read.
Result<Playthrough> open_reading(const SaveFolder& folder, std::uint64_t steamid64, std::uint8_t slot,
                                 const std::string& fp8, int busy_timeout_ms) {
  auto file = Db::open_to_read(folder.live(slot, fp8), FileKind::Playthrough, busy_timeout_ms);
  if (!file) return Unexpected{file.error()};
  auto state = state_of(*file);
  if (!state) return Unexpected{state.error()};
  if (*state == State::Newer) return Unexpected{Fault::TooNew};
  if (*state != State::Ready) return Unexpected{Fault::Invalid};
  Playthrough pt;
  pt.db = std::move(*file);
  pt.folder = folder;
  pt.key.steamid64 = steamid64;
  pt.key.slot = slot;
  pt.key.fp8 = fp8;
  if (auto r = load_meta(pt); !r) return Unexpected{r.error()};
  return pt;
}

}  // namespace

db::CharacterList StoreCore::characters(const db::Characters& c) {
  db::CharacterList out;
  const SaveFolder folder = save_folder(cfg_.saves, c.steamid64);
  for (const LiveFile& f : live_files(folder)) {
    db::SavedCharacter row;
    row.slot = f.slot;
    row.fp8 = f.fp8;
    row.last_played = f.changed;
    auto pt = open_reading(folder, c.steamid64, f.slot, f.fp8, cfg_.busy_timeout_ms);
    if (!pt) {
      row.state = pt.error() == Fault::TooNew    ? State::Newer
                  : pt.error() == Fault::Invalid ? State::Older
                                                 : State::Damaged;
    } else if (auto newest = newest_pt(*pt); !newest) {
      row.state = State::Damaged;
    } else {
      row.journey = pt->journey;
      row.play_ms = *newest;
    }
    out.rows.push_back(std::move(row));
  }
  std::stable_sort(out.rows.begin(), out.rows.end(), [](const db::SavedCharacter& a, const db::SavedCharacter& b) {
    return a.last_played > b.last_played;
  });
  return out;
}

Result<db::Opened> StoreCore::browse(const db::Browse& b) {
  const SaveFolder folder = save_folder(cfg_.saves, b.steamid64);
  // Only a file the list would show: a slot and a fingerprint of ours that is there, never a path made of the request.
  const auto files = live_files(folder);
  if (std::none_of(files.begin(), files.end(),
                   [&](const LiveFile& f) { return f.slot == b.slot && f.fp8 == b.fp8; })) {
    return Unexpected{Fault::Invalid};
  }
  auto pt = open_reading(folder, b.steamid64, b.slot, b.fp8, cfg_.busy_timeout_ms);
  if (!pt) return Unexpected{pt.error()};
  pt_ = std::move(*pt);
  reading_ = true;
  auto newest = newest_pt(*pt_);
  if (!newest) return Unexpected{newest.error()};
  db::Opened opened;
  opened.reading = true;
  opened.read_at = *newest;
  return gather(std::move(opened));
}

}  // namespace en::store
