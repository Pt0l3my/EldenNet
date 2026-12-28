// The store's requests on one playthrough file (playthrough.hpp; MEM §8.6, §8.7). The event log's own SQL is in
// events.cpp; this file holds the rest: meta's counters, epochs, conversations, facts, journal and lived versions, jobs
// and the queries that read them back.
#include "en/store/playthrough.hpp"

#include <algorithm>
#include <set>

namespace en::store {

namespace {

using proto::EventId;
using proto::RowId;

Result<std::int64_t> meta_number(const Db& db, std::string_view key, std::int64_t fallback) {
  auto v = meta_get(db, key);
  if (!v) return Unexpected{v.error()};
  if (!*v) return fallback;
  const auto n = number_of(**v);
  if (!n) return Unexpected{Fault::Corrupt};
  return *n;
}

// The newest event as one of a persona's memories was last changed by hand (change_memory): up to it no line of their
// talks is told word for word again. An event's id is never given twice, so it hides nothing said later.
std::string untold_key(std::uint16_t journey, const std::string& persona) {
  return "untold." + number_text(journey) + "." + persona;
}

proto::JobState state_of(std::string_view w) {
  if (w == "running") return proto::JobState::Running;
  if (w == "deferred") return proto::JobState::Deferred;
  if (w == "parked") return proto::JobState::Parked;
  if (w == "done") return proto::JobState::Done;
  return proto::JobState::Queued;
}

proto::JobCause cause_of(std::string_view w) {
  if (w == "conversation") return proto::JobCause::Conversation;
  if (w == "exchange") return proto::JobCause::Exchange;
  if (w == "witness") return proto::JobCause::Witness;
  return proto::JobCause::None;
}

constexpr std::string_view kJobColumns =
    "id, journey, persona, kind, cause, conv_id, from_event_id, upto_event_id, journal_version, state, attempts, "
    "created_pt, last_error, last_try_wall";

constexpr std::string_view kConvColumns =
    "id, journey, epoch, persona, stage, started_pt, ended_pt, end_reason, player_lines, committed_lines, "
    "first_event_id, last_event_id, shown_context, persona_hash, kb_hash, model_fp";

proto::ConversationRow read_conv(const Stmt& s) {
  proto::ConversationRow c;
  c.id = s.i64(0);
  c.journey = static_cast<std::uint16_t>(s.i64(1));
  c.epoch = s.i64(2);
  c.persona = s.text(3);
  c.stage = s.text(4);
  c.started_pt = s.i64(5);
  c.ended_pt = s.opt_i64(6);
  c.end_reason = s.text(7);
  c.player_lines = static_cast<std::uint32_t>(s.i64(8));
  c.committed_lines = static_cast<std::uint32_t>(s.i64(9));
  c.first_event_id = s.opt_i64(10);
  c.last_event_id = s.opt_i64(11);
  c.shown_context = s.text(12);
  c.persona_hash = s.text(13);
  c.kb_hash = s.text(14);
  c.model_fp = s.opt_text(15);
  return c;
}

proto::MemoryJob read_job(const Stmt& s) {
  proto::MemoryJob j;
  j.id = s.i64(0);
  j.journey = static_cast<std::uint16_t>(s.i64(1));
  j.persona = s.text(2);
  j.kind = s.text(3) == "lived" ? proto::JobKind::Lived : proto::JobKind::Journal;
  j.cause = cause_of(s.text(4));
  j.conv_id = s.opt_i64(5);
  j.from_event_id = s.opt_i64(6);
  j.upto_event_id = s.opt_i64(7);
  if (const auto v = s.opt_i64(8)) j.journal_version = static_cast<std::uint32_t>(*v);
  j.state = state_of(s.text(9));
  j.attempts = static_cast<std::uint32_t>(s.i64(10));
  j.created_pt = s.i64(11);
  j.last_error = s.text(12);
  j.last_try_wall = s.opt_i64(13);
  return j;
}

constexpr std::string_view kJournalColumns =
    "journey, persona, version, as_of_pt, from_event_id, upto_event_id, conv_id, summary, keepsakes, next_keepsake, "
    "disposition, told_name, told_name_verified, told_name_heard, model_fp, prompt_hash, persona_hash, job_id, "
    "written_wall, feeling";

proto::JournalVersion read_journal(const Stmt& s) {
  proto::JournalVersion v;
  v.journey = static_cast<std::uint16_t>(s.i64(0));
  v.persona = s.text(1);
  v.version = static_cast<std::uint32_t>(s.i64(2));
  v.as_of_pt = s.i64(3);
  v.from_event_id = s.i64(4);
  v.upto_event_id = s.i64(5);
  v.conv_id = s.opt_i64(6);
  v.summary = s.text(7);
  v.keepsakes = s.text(8);
  v.next_keepsake = static_cast<std::uint32_t>(s.i64(9));
  v.disposition = static_cast<std::int8_t>(s.i64(10));
  v.told_name = s.opt_text(11);
  v.told_name_verified = s.i64(12) != 0;
  v.told_name_heard = s.i64(13) != 0;
  v.model_fp = s.text(14);
  v.prompt_hash = s.text(15);
  v.persona_hash = s.text(16);
  v.job_id = s.opt_i64(17);
  v.written_wall = s.i64(18);
  v.feeling = s.opt_text(19);
  return v;
}

constexpr std::string_view kLivedColumns =
    "journey, persona, version, journal_version, as_of_pt, towards, aims, learned, self_line, self_pt, manner, "
    "manner_pt, next_entry, model_fp, prompt_hash, persona_hash, job_id, written_wall";

proto::LivedVersion read_lived(const Stmt& s) {
  proto::LivedVersion v;
  v.journey = static_cast<std::uint16_t>(s.i64(0));
  v.persona = s.text(1);
  v.version = static_cast<std::uint32_t>(s.i64(2));
  v.journal_version = static_cast<std::uint32_t>(s.i64(3));
  v.as_of_pt = s.i64(4);
  v.towards = s.text(5);
  v.aims = s.text(6);
  v.learned = s.text(7);
  v.self_line = s.opt_text(8);
  v.self_pt = s.opt_i64(9);
  v.manner = s.opt_text(10);
  v.manner_pt = s.opt_i64(11);
  v.next_entry = static_cast<std::uint32_t>(s.i64(12));
  v.model_fp = s.text(13);
  v.prompt_hash = s.text(14);
  v.persona_hash = s.text(15);
  v.job_id = s.opt_i64(16);
  v.written_wall = s.i64(17);
  return v;
}

Result<std::optional<proto::JournalVersion>> newest_journal(const Db& db, std::uint16_t journey,
                                                            const std::string& persona) {
  auto s = Stmt::prepare(db, "SELECT " + std::string(kJournalColumns) +
                                 " FROM npc_journal WHERE journey = ?1 AND persona = ?2 ORDER BY version DESC LIMIT 1");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{journey}).bind(2, std::string_view(persona));
  auto r = s->step();
  if (!r) return Unexpected{r.error()};
  if (!*r) return std::optional<proto::JournalVersion>{};
  return std::optional<proto::JournalVersion>{read_journal(*s)};
}

Result<std::optional<proto::LivedVersion>> newest_lived(const Db& db, std::uint16_t journey,
                                                        const std::string& persona) {
  auto s = Stmt::prepare(db, "SELECT " + std::string(kLivedColumns) +
                                 " FROM npc_lived WHERE journey = ?1 AND persona = ?2 ORDER BY version DESC LIMIT 1");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{journey}).bind(2, std::string_view(persona));
  auto r = s->step();
  if (!r) return Unexpected{r.error()};
  if (!*r) return std::optional<proto::LivedVersion>{};
  return std::optional<proto::LivedVersion>{read_lived(*s)};
}

Result<std::vector<proto::FactRow>> facts_of(const Db& db, std::uint16_t journey, const std::string& persona) {
  auto s = Stmt::prepare(db,
                         "SELECT key, value, src_event, updated_pt FROM npc_facts WHERE journey = ?1 AND persona = ?2 "
                         "ORDER BY key");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{journey}).bind(2, std::string_view(persona));
  std::vector<proto::FactRow> out;
  for (;;) {
    auto r = s->step();
    if (!r) return Unexpected{r.error()};
    if (!*r) break;
    out.push_back(proto::FactRow{s->text(0), s->text(1), s->opt_i64(2), s->i64(3)});
  }
  return out;
}

Result<void> set_facts(const Db& db, std::uint16_t journey, const std::string& persona,
                       const std::vector<proto::FactRow>& facts) {
  if (facts.empty()) return {};
  if (persona.empty()) return Unexpected{Fault::Invalid};
  auto s = Stmt::prepare(db,
                         "INSERT INTO npc_facts (journey, persona, key, value, src_event, updated_pt) "
                         "VALUES (?1, ?2, ?3, ?4, ?5, ?6) ON CONFLICT (journey, persona, key) DO UPDATE SET "
                         "value = excluded.value, src_event = excluded.src_event, updated_pt = excluded.updated_pt");
  if (!s) return Unexpected{s.error()};
  // A row with no value is a fact the fold cleared (away_pt, MEM §2.2): it goes.
  auto gone = Stmt::prepare(db, "DELETE FROM npc_facts WHERE journey = ?1 AND persona = ?2 AND key = ?3");
  if (!gone) return Unexpected{gone.error()};
  for (const proto::FactRow& f : facts) {
    if (f.key.empty()) return Unexpected{Fault::Invalid};
    if (f.value.empty()) {
      gone->reset();
      gone->bind(1, std::int64_t{journey}).bind(2, std::string_view(persona)).bind(3, std::string_view(f.key));
      if (auto r = gone->run(); !r) return r;
      continue;
    }
    s->reset();
    s->bind(1, std::int64_t{journey}).bind(2, std::string_view(persona)).bind(3, std::string_view(f.key));
    s->bind(4, std::string_view(f.value)).bind(5, f.src_event).bind(6, f.updated_pt);
    if (auto r = s->run(); !r) return r;
  }
  return {};
}

constexpr std::string_view kProof = "verified:";  // a claim's proof, `verified:<check_key>` (MEM §2.2)

// A claim's proofs, written with the journal version that promoted them (MEM §3.6 steps 7 and 10). No event gives a
// proof, so its src_event says where in the event log it was written: the version's last event, or, for a version
// written in a later epoch than its evidence (a job left over from before a Keep), that epoch's first event. A trim
// then takes a proof by its versions' rule (rollback.cpp), so one the timeline Keep kept wrote stays as long as its
// version (MEM §9.3). The first promotion stands: a later version that holds the claim proved still neither retimes it
// nor takes it over.
Result<void> put_proofs(const Playthrough& pt, const proto::JournalVersion& v,
                        const std::vector<proto::FactRow>& proofs) {
  if (proofs.empty()) return {};
  auto at = Stmt::prepare(pt.db, "SELECT max(?1, coalesce((SELECT start_event_id FROM epochs WHERE epoch = ?2), 0))");
  if (!at) return Unexpected{at.error()};
  at->bind(1, v.upto_event_id).bind(2, std::int64_t{pt.epoch});
  auto r = at->step();
  if (!r) return Unexpected{r.error()};
  const EventId written = *r ? at->i64(0) : v.upto_event_id;
  auto s = Stmt::prepare(pt.db,
                         "INSERT INTO npc_facts (journey, persona, key, value, src_event, updated_pt) "
                         "VALUES (?1, ?2, ?3, ?4, ?5, ?6) ON CONFLICT (journey, persona, key) DO NOTHING");
  if (!s) return Unexpected{s.error()};
  for (const proto::FactRow& f : proofs) {
    if (!f.key.starts_with(kProof) || f.key.size() == kProof.size()) return Unexpected{Fault::Invalid};
    s->reset();
    s->bind(1, std::int64_t{v.journey}).bind(2, std::string_view(v.persona)).bind(3, std::string_view(f.key));
    s->bind(4, std::string_view(f.value)).bind(5, written).bind(6, f.updated_pt);
    if (auto w = s->run(); !w) return w;
  }
  return {};
}

Result<proto::EventId> watermark_of(const Db& db, std::uint16_t journey, const std::string& persona) {
  auto s = Stmt::prepare(db, "SELECT watermark FROM memory_progress WHERE journey = ?1 AND persona = ?2");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{journey}).bind(2, std::string_view(persona));
  auto r = s->step();
  if (!r) return Unexpected{r.error()};
  return *r ? s->i64(0) : EventId{0};
}

}  // namespace

Result<void> load_meta(Playthrough& pt) {
  auto next = meta_number(pt.db, "next_event_id", 1);
  if (!next) return Unexpected{next.error()};
  auto conv = meta_number(pt.db, "next_conv_id", 1);
  if (!conv) return Unexpected{conv.error()};
  auto journey = meta_number(pt.db, "current_journey", 1);
  if (!journey) return Unexpected{journey.error()};
  auto epoch = meta_number(pt.db, "current_epoch", 0);
  if (!epoch) return Unexpected{epoch.error()};
  if (*next < 1 || *conv < 1 || *journey < 1 || *journey > 0xFFFF) return Unexpected{Fault::Corrupt};
  pt.next_event_id = *next;
  pt.next_conv_id = *conv;
  pt.journey = static_cast<std::uint16_t>(*journey);
  pt.epoch = *epoch;
  return {};
}

Result<std::int64_t> new_epoch(Playthrough& pt, std::uint16_t journey, proto::Pt start_pt, std::string_view reason) {
  auto s = Stmt::prepare(pt.db,
                         "INSERT INTO epochs (journey, start_pt, start_event_id, reason, created_wall) "
                         "VALUES (?1, ?2, ?3, ?4, ?5)");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{journey}).bind(2, start_pt).bind(3, pt.next_event_id).bind(4, reason).bind(5, pt.wall);
  if (auto r = s->run(); !r) return Unexpected{r.error()};
  const std::int64_t epoch = pt.db.last_insert_rowid();
  if (auto r = meta_set(pt.db, "current_epoch", number_text(epoch)); !r) return Unexpected{r.error()};
  if (auto r = meta_set(pt.db, "current_journey", number_text(journey)); !r) return Unexpected{r.error()};
  pt.epoch = epoch;
  pt.journey = journey;
  return epoch;
}

Result<void> append(Playthrough& pt, const proto::db::Append& a) {
  if (a.event.kind == "JourneyChanged" && a.event.journey > pt.journey) {
    if (auto r = new_epoch(pt, a.event.journey, a.event.t_play_ms, "journey"); !r) return Unexpected{r.error()};
  }
  if (auto r = events::insert(pt, a.event); !r) return r;
  for (const proto::PersonaFacts& f : a.facts) {
    if (auto r = set_facts(pt.db, a.event.journey, f.persona, f.facts); !r) return r;
  }
  return {};
}

Result<void> append_page(Playthrough& pt, const proto::db::AppendPage& p) { return events::add_page(pt, p); }

Result<void> conv_open(Playthrough& pt, const proto::ConversationRow& row) {
  if (row.id < 1 || row.persona.empty()) return Unexpected{Fault::Invalid};
  auto s = Stmt::prepare(pt.db,
                         "INSERT INTO conversations (id, journey, epoch, persona, stage, started_pt, shown_context, "
                         "persona_hash, kb_hash, model_fp) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)");
  if (!s) return Unexpected{s.error()};
  s->bind(1, row.id).bind(2, std::int64_t{row.journey}).bind(3, pt.epoch).bind(4, std::string_view(row.persona));
  s->bind(5, std::string_view(row.stage)).bind(6, row.started_pt);
  s->bind(7, std::string_view(row.shown_context.empty() ? std::string("[]") : row.shown_context));
  s->bind(8, std::string_view(row.persona_hash)).bind(9, std::string_view(row.kb_hash)).bind(10, row.model_fp);
  if (auto r = s->run(); !r) return r;
  if (row.id >= pt.next_conv_id) {
    pt.next_conv_id = row.id + 1;
    if (auto r = meta_set(pt.db, "next_conv_id", number_text(pt.next_conv_id)); !r) return r;
  }
  return {};
}

Result<void> conv_close(Playthrough& pt, const proto::ConversationRow& row) {
  auto s = Stmt::prepare(pt.db,
                         "UPDATE conversations SET ended_pt = ?2, end_reason = ?3, player_lines = ?4, "
                         "committed_lines = ?5, first_event_id = ?6, last_event_id = ?7, shown_context = ?8, "
                         "model_fp = coalesce(?9, model_fp) WHERE id = ?1");
  if (!s) return Unexpected{s.error()};
  s->bind(1, row.id)
      .bind(2, row.ended_pt)
      .bind(3, std::string_view(row.end_reason.empty() ? "closed" : row.end_reason));
  s->bind(4, std::int64_t{row.player_lines}).bind(5, std::int64_t{row.committed_lines});
  s->bind(6, row.first_event_id).bind(7, row.last_event_id);
  s->bind(8, std::string_view(row.shown_context.empty() ? std::string("[]") : row.shown_context)).bind(9, row.model_fp);
  if (auto r = s->run(); !r) return r;
  if (pt.db.changes() != 1) return Unexpected{Fault::Invalid};
  return {};
}

Result<RowId> upsert_job(Playthrough& pt, const proto::MemoryJob& job) {
  if (job.persona.empty()) return Unexpected{Fault::Invalid};
  const bool fresh = job.id == 0;
  auto s = Stmt::prepare(
      pt.db, fresh ? "INSERT INTO memory_jobs (journey, persona, kind, cause, conv_id, from_event_id, upto_event_id, "
                     "journal_version, state, attempts, created_pt, last_error, last_try_wall) VALUES "
                     "(?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14)"
                   : "UPDATE memory_jobs SET journey = ?2, persona = ?3, kind = ?4, cause = ?5, conv_id = ?6, "
                     "from_event_id = ?7, upto_event_id = ?8, journal_version = ?9, state = ?10, attempts = ?11, "
                     "created_pt = ?12, last_error = ?13, last_try_wall = ?14 WHERE id = ?1");
  if (!s) return Unexpected{s.error()};
  if (!fresh) s->bind(1, job.id);
  s->bind(2, std::int64_t{job.journey}).bind(3, std::string_view(job.persona));
  s->bind(4, std::string_view(proto::to_string(job.kind)));
  if (job.cause == proto::JobCause::None) {
    s->bind_null(5);
  } else {
    s->bind(5, std::string_view(proto::to_string(job.cause)));
  }
  s->bind(6, job.conv_id).bind(7, job.from_event_id).bind(8, job.upto_event_id);
  if (job.journal_version) {
    s->bind(9, std::int64_t{*job.journal_version});
  } else {
    s->bind_null(9);
  }
  s->bind(10, std::string_view(proto::to_string(job.state))).bind(11, std::int64_t{job.attempts});
  s->bind(12, job.created_pt);
  if (job.last_error.empty()) {
    s->bind_null(13);
  } else {
    s->bind(13, std::string_view(job.last_error));
  }
  s->bind(14, job.last_try_wall);
  if (auto r = s->run(); !r) return Unexpected{r.error()};
  if (fresh) return pt.db.last_insert_rowid();
  if (pt.db.changes() != 1) return Unexpected{Fault::Invalid};
  return job.id;
}

Result<void> commit_journal(Playthrough& pt, const proto::db::CommitJournal& c) {
  const proto::JournalVersion& v = c.version;
  if (v.persona.empty() || v.version < 1) return Unexpected{Fault::Invalid};
  auto s = Stmt::prepare(pt.db, "INSERT INTO npc_journal (" + std::string(kJournalColumns) +
                                    ") VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, "
                                    "?17, ?18, ?19, ?20)");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{v.journey}).bind(2, std::string_view(v.persona)).bind(3, std::int64_t{v.version});
  s->bind(4, v.as_of_pt).bind(5, v.from_event_id).bind(6, v.upto_event_id).bind(7, v.conv_id);
  s->bind(8, std::string_view(v.summary))
      .bind(9, std::string_view(v.keepsakes))
      .bind(10, std::int64_t{v.next_keepsake});
  s->bind(11, std::int64_t{v.disposition}).bind(12, v.told_name).bind(13, std::int64_t{v.told_name_verified ? 1 : 0});
  s->bind(14, std::int64_t{v.told_name_heard ? 1 : 0}).bind(15, std::string_view(v.model_fp));
  s->bind(16, std::string_view(v.prompt_hash)).bind(17, std::string_view(v.persona_hash)).bind(18, c.job);
  s->bind(19, v.written_wall != 0 ? v.written_wall : pt.wall).bind(20, v.feeling);
  if (auto r = s->run(); !r) return r;
  // The watermark the version covers (MEM §3.7): it moves only on a commit.
  auto w =
      Stmt::prepare(pt.db,
                    "INSERT INTO memory_progress (journey, persona, watermark, updated_pt) VALUES (?1, ?2, ?3, ?4) "
                    "ON CONFLICT (journey, persona) DO UPDATE SET watermark = excluded.watermark, "
                    "updated_pt = excluded.updated_pt");
  if (!w) return Unexpected{w.error()};
  w->bind(1, std::int64_t{v.journey}).bind(2, std::string_view(v.persona)).bind(3, v.upto_event_id).bind(4, v.as_of_pt);
  if (auto r = w->run(); !r) return r;
  if (c.job) {
    auto j = Stmt::prepare(pt.db, "UPDATE memory_jobs SET state = 'done' WHERE id = ?1");
    if (!j) return Unexpected{j.error()};
    j->bind(1, *c.job);
    if (auto r = j->run(); !r) return r;
  }
  if (auto r = keep_memories(pt, c); !r) return r;
  auto untold = meta_number(pt.db, untold_key(v.journey, v.persona), 0);
  if (!untold) return Unexpected{untold.error()};
  if (*untold > 0) {
    if (auto r = events::let_go_of_lines(pt.db, v.journey, v.persona, std::min(*untold, v.upto_event_id)); !r) {
      return Unexpected{r.error()};
    }
  }
  return put_proofs(pt, v, c.facts);
}

Result<void> commit_lived(Playthrough& pt, const proto::db::CommitLived& c) {
  const proto::LivedVersion& v = c.version;
  if (v.persona.empty() || v.version < 1) return Unexpected{Fault::Invalid};
  auto s = Stmt::prepare(pt.db, "INSERT INTO npc_lived (" + std::string(kLivedColumns) +
                                    ") VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, "
                                    "?17, ?18)");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{v.journey}).bind(2, std::string_view(v.persona)).bind(3, std::int64_t{v.version});
  s->bind(4, std::int64_t{v.journal_version}).bind(5, v.as_of_pt).bind(6, std::string_view(v.towards));
  s->bind(7, std::string_view(v.aims)).bind(8, std::string_view(v.learned)).bind(9, v.self_line).bind(10, v.self_pt);
  s->bind(11, v.manner)
      .bind(12, v.manner_pt)
      .bind(13, std::int64_t{v.next_entry})
      .bind(14, std::string_view(v.model_fp));
  s->bind(15, std::string_view(v.prompt_hash)).bind(16, std::string_view(v.persona_hash)).bind(17, c.job);
  s->bind(18, v.written_wall != 0 ? v.written_wall : pt.wall);
  if (auto r = s->run(); !r) return r;
  if (c.job) {
    auto j = Stmt::prepare(pt.db, "UPDATE memory_jobs SET state = 'done' WHERE id = ?1");
    if (!j) return Unexpected{j.error()};
    j->bind(1, *c.job);
    if (auto r = j->run(); !r) return r;
  }
  return {};
}

Result<void> put_first_frame(Playthrough& pt, const proto::db::PutFirstFrame& f) {
  const std::string key = "first_frame." + number_text(f.journey);
  if (!f.replace) {
    auto have = meta_get(pt.db, key);
    if (!have) return Unexpected{have.error()};
    if (*have) return {};  // the first one written stands
  }
  return meta_set(pt.db, key, number_text(f.frame.pt) + (f.frame.at_start ? " 1" : " 0"));
}

// O207's latch: `reached.<journey>.<region>` = the play time it was first stood in. A key that is no slug is never
// written (regions.toml's keys are slugs, so the core sends none).
Result<void> put_reached(Playthrough& pt, const proto::db::PutReached& r) {
  const bool slug = !r.region.empty() && r.region.size() <= 32 &&
                    std::all_of(r.region.begin(), r.region.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
  if (!slug) return {};
  const std::string key = "reached." + number_text(r.journey) + "." + r.region;
  auto have = meta_get(pt.db, key);
  if (!have) return Unexpected{have.error()};
  if (*have) return {};  // the first one written stands
  return meta_set(pt.db, key, number_text(r.pt));
}

// O234: `book.<journey>.<id>` = the play time the text was first open at, for each text of the list; the journey's
// others go. An id with any other character than the content's own is never written (the core sends none).
Result<void> put_book(Playthrough& pt, const proto::db::PutBook& b) {
  auto all = books(pt.db);
  if (!all) return Unexpected{all.error()};
  std::vector<std::string> kept;
  for (proto::BookHeld& h : *all) {
    if (h.journey == b.journey) kept = std::move(h.open);
  }
  const std::string prefix = "book." + number_text(b.journey) + ".";
  for (const std::string& id : b.open) {
    const bool plain = !id.empty() && std::all_of(id.begin(), id.end(), [](char c) {
      return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '#' || c == '~' || c == '@';
    });
    if (!plain || std::find(kept.begin(), kept.end(), id) != kept.end()) continue;
    if (auto w = meta_set(pt.db, prefix + id, number_text(b.pt)); !w) return w;
  }
  for (const std::string& id : kept) {
    if (std::find(b.open.begin(), b.open.end(), id) != b.open.end()) continue;
    auto s = Stmt::prepare(pt.db, "DELETE FROM meta WHERE k = ?1");
    if (!s) return Unexpected{s.error()};
    const std::string key = prefix + id;
    s->bind(1, std::string_view(key));
    if (auto w = s->run(); !w) return w;
  }
  return {};
}

Result<void> put_sighting(Playthrough& pt, const proto::db::PutSighting& p) {
  const proto::SightingRow& w = p.seen;
  if (w.param == 0 && w.bar == 0) return {};
  auto s = Stmt::prepare(pt.db,
                         "INSERT INTO sightings (journey, param, entity, bar, name_id, first_pt, foe) "
                         "SELECT ?1, ?2, ?3, ?4, ?5, ?6, ?8 "
                         "WHERE (SELECT count(*) FROM sightings WHERE journey = ?1) < ?7 "
                         "ON CONFLICT (journey, param, entity, bar) DO NOTHING");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{p.journey}).bind(2, std::int64_t{w.param}).bind(3, std::int64_t{w.entity});
  s->bind(4, std::int64_t{w.bar}).bind(5, std::int64_t{w.name_id}).bind(6, w.first_pt);
  s->bind(7, static_cast<std::int64_t>(proto::kMaxSightings)).bind(8, std::int64_t{w.foe ? 1 : 0});
  return s->run();
}

// A picture GraceUI took (S14.3.e; WHY§1129): its event must be the journey's, its size 1 to 512 each way; the same event
// again replaces the size. The row goes with its event (ON DELETE CASCADE).
Result<void> put_picture(Playthrough& pt, const proto::db::PutPicture& p) {
  if (p.width < 1 || p.width > 512 || p.height < 1 || p.height > 512 || p.event <= 0) return {};
  auto s = Stmt::prepare(pt.db,
                         "INSERT INTO pictures (event_id, journey, width, height) SELECT id, journey, ?3, ?4 FROM events "
                         "WHERE id = ?1 AND journey = ?2 "
                         "ON CONFLICT (event_id) DO UPDATE SET width = excluded.width, height = excluded.height");
  if (!s) return Unexpected{s.error()};
  s->bind(1, p.event).bind(2, std::int64_t{p.journey});
  s->bind(3, std::int64_t{p.width}).bind(4, std::int64_t{p.height});
  return s->run();
}

// A decision call's one row (ARCH §11.8; MEM §8.7): its keys as a JSON array, the pick one of them; never a text.
Result<void> put_decision(Playthrough& pt, const proto::db::PutDecision& d) {
  const auto word = [](const std::string& s, std::size_t max) {
    return !s.empty() && s.size() <= max && std::all_of(s.begin(), s.end(), [](char c) {
      return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
             c == ':' || c == '.';
    });
  };
  if (!word(d.task, 64) || d.options.empty() || d.options.size() > 12) return {};
  if (d.backend != "chat" && d.backend != "system_one" && d.backend != "rules") return {};
  if (d.subject && !word(*d.subject, 128)) return {};
  std::string options = "[";
  for (const std::string& k : d.options) {
    if (!word(k, 32)) return {};
    options += (options.size() > 1 ? ",\"" : "\"") + k + "\"";
  }
  options += "]";
  if (std::find(d.options.begin(), d.options.end(), d.chosen) == d.options.end()) return {};
  auto s = Stmt::prepare(pt.db,
                         "INSERT INTO decisions (journey, t_play_ms, task, subject, options, chosen, confidence, "
                         "backend, latency_ms, prompt_hash) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{d.journey}).bind(2, std::int64_t{d.pt}).bind(3, std::string_view(d.task));
  s->bind(4, d.subject).bind(5, std::string_view(options)).bind(6, std::string_view(d.chosen));
  if (d.confidence && *d.confidence >= 0.0 && *d.confidence <= 1.0) {
    s->bind(7, *d.confidence);
  } else {
    s->bind_null(7);
  }
  s->bind(8, std::string_view(d.backend)).bind(9, std::max<std::int64_t>(d.latency_ms, 0));
  if (word(d.prompt_hash, 32)) {
    s->bind(10, std::string_view(d.prompt_hash));
  } else {
    s->bind_null(10);
  }
  return s->run();
}

Result<void> change_memory(Playthrough& pt, const proto::db::ChangeMemory& c) {
  namespace pdb = proto::db;
  if (c.persona.empty() || c.item.empty() || (c.text && c.text->empty())) return Unexpected{Fault::Invalid};
  if (c.weight && (c.text || c.item.front() != 'k' || !(*c.weight > 0 && *c.weight <= 1))) {
    return Unexpected{Fault::Invalid};
  }
  // ?1 the journey, ?2 the persona, ?3 the item, ?4 its new wording, its weight or null: each named in every statement.
  constexpr std::string_view kWhose = " WHERE journey = ?1 AND persona = ?2 AND ?3 <> '' AND (?4 IS NULL OR ?4 <> '')";
  const auto update = [&](const std::string& table, const std::string& set,
                          const std::string& where) -> Result<std::uint64_t> {
    auto s = Stmt::prepare(pt.db, "UPDATE " + table + " SET " + set + std::string(kWhose) + " AND " + where);
    if (!s) return Unexpected{s.error()};
    s->bind(1, std::int64_t{c.journey}).bind(2, std::string_view(c.persona)).bind(3, std::string_view(c.item));
    if (c.weight) {
      s->bind(4, *c.weight);
    } else {
      s->bind(4, c.text);
    }
    if (auto r = s->run(); !r) return Unexpected{r.error()};
    return static_cast<std::uint64_t>(pt.db.changes());
  };
  // A list of the core's JSON objects: the one with the id gone, or with other words. A claim's check belongs to the
  // words it was made of (MEM §2.5), so new ones have none.
  const auto listed = [&](const std::string& table, const std::string& column, const std::string& and_is = {}) {
    const std::string of = " FROM json_each(" + table + "." + column + ") k";
    const std::string is = "(json_extract(k.value, '$.id') = ?3" + and_is + ")";
    const std::string now = c.weight ? "json_set(k.value, '$.weight', ?4)"
                                     : "json_remove(json_set(k.value, '$.text', ?4), '$.check_key')";
    const std::string rest = c.text || c.weight
                                 ? "(SELECT json_group_array(json(CASE WHEN " + is + " THEN " + now +
                                       " ELSE k.value END) ORDER BY k.key)" + of + ")"
                                 : "(SELECT json_group_array(json(k.value) ORDER BY k.key)" + of + " WHERE " + is +
                                       " IS NOT 1)";
    return update(table, column + " = " + rest, "EXISTS (SELECT 1" + of + " WHERE " + is + ")");
  };
  const auto single = [&](const std::string& column) {
    return update("npc_lived", c.text ? column + " = json_set(" + column + ", '$.text', ?4)" : column + " = NULL",
                  column + " IS NOT NULL");
  };
  const std::string newest =
      "version = (SELECT max(n.version) FROM npc_journal n WHERE n.journey = ?1 AND n.persona = ?2)";
  Result<std::uint64_t> changed = 0u;
  if (c.item == pdb::kSummaryItem) {
    changed = update("npc_journal", c.text ? "summary = ?4" : "summary = ''", c.text ? newest : "summary <> ''");
  } else if (c.item == pdb::kFeelingItem) {
    changed = update("npc_journal", c.text ? "feeling = ?4" : "feeling = NULL",
                     c.text ? newest + " AND feeling IS NOT NULL" : "feeling IS NOT NULL");
  } else if (c.item == pdb::kNameItem) {
    changed = update("npc_journal", "told_name = ?4, told_name_verified = 0, told_name_heard = 0",
                     "told_name IS NOT NULL");
  } else if (c.item == pdb::kTalkItem) {
    if (c.text) return Unexpected{Fault::Invalid};
    changed = events::let_go_of_lines(pt.db, c.journey, c.persona, std::nullopt);
    // Nothing is left to write of it. What else they saw meanwhile goes with their next memory, past the watermark.
    auto j = Stmt::prepare(pt.db,
                           "UPDATE memory_jobs SET state = 'done' WHERE journey = ?1 AND persona = ?2 "
                           "AND kind = 'journal' AND cause = 'conversation' AND state <> 'done'");
    if (!j) return Unexpected{j.error()};
    j->bind(1, std::int64_t{c.journey}).bind(2, std::string_view(c.persona));
    if (auto r = j->run(); !r) return r;
  } else {
    switch (c.item.front()) {
      case 'k': {
        // A number was given twice in playthroughs begun before 2026-12-27: the newest memory of it is meant, and the
        // other one in an old version, told apart by when it was first written, stays as it was.
        const std::string since = "(SELECT json_extract(m.body, '$.since_pt') FROM memories m WHERE m.journey = ?1 AND "
                                  "m.persona = ?2 AND m.item = ?3 ORDER BY m.version DESC LIMIT 1)";
        changed = listed("npc_journal", "keepsakes",
                         " AND (" + since + " IS NULL OR json_extract(k.value, '$.since_pt') IS " + since + ")");
        if (!changed) break;
        auto rows = change_rows(pt, c);  // one that left the list stands there alone
        if (!rows) return Unexpected{rows.error()};
        *changed += *rows;
        break;
      }
      case 't':
        changed = listed("npc_lived", "towards");
        break;
      case 'a':
        changed = listed("npc_lived", "aims");
        break;
      case 'l':
        changed = listed("npc_lived", "learned");
        break;
      case 's':
        changed = c.item == "s" ? single("self_line") : changed;
        break;
      case 'm':
        changed = c.item == "m" ? single("manner") : changed;
        break;
      default:
        break;
    }
  }
  if (!changed) return Unexpected{changed.error()};
  if (*changed == 0) return Unexpected{Fault::Invalid};
  if (c.weight) return {};  // its words are what they were, and so are the lines they came from
  auto j = newest_journal(pt.db, c.journey, c.persona);
  if (!j) return Unexpected{j.error()};
  if (*j) {
    if (auto r = events::let_go_of_lines(pt.db, c.journey, c.persona, (*j)->upto_event_id); !r) {
      return Unexpected{r.error()};
    }
  }
  // The lines whose memory is still to be written stay for it alone, and go with it (commit_journal).
  return meta_set(pt.db, untold_key(c.journey, c.persona), number_text(pt.next_event_id - 1));
}

Result<void> put_facts(Playthrough& pt, const proto::db::PutFacts& f) {
  // The journey's fold replaces the facts the events give; a fact no event gives (a claim's proof, `verified:*`, MEM
  // §3.6 step 7) is not in the fold and stays, as the trim left it.
  auto d = Stmt::prepare(pt.db, "DELETE FROM npc_facts WHERE journey = ?1 AND key NOT GLOB 'verified:*'");
  if (!d) return Unexpected{d.error()};
  d->bind(1, std::int64_t{f.journey});
  if (auto r = d->run(); !r) return r;
  for (const proto::PersonaFacts& p : f.personas) {
    if (auto r = set_facts(pt.db, f.journey, p.persona, p.facts); !r) return r;
  }
  return meta_set(pt.db, "facts_stale", "0");
}

Result<proto::db::BundleResult> bundle(const Playthrough& pt, const proto::db::Bundle& q) {
  proto::db::BundleResult out;
  auto j = newest_journal(pt.db, q.journey, q.persona);
  if (!j) return Unexpected{j.error()};
  out.journal = std::move(*j);
  auto l = newest_lived(pt.db, q.journey, q.persona);
  if (!l) return Unexpected{l.error()};
  out.lived = std::move(*l);
  auto f = facts_of(pt.db, q.journey, q.persona);
  if (!f) return Unexpected{f.error()};
  out.facts = std::move(*f);
  // The most recent ended conversation with the persona in this journey, and its tail (block 6a).
  auto c = Stmt::prepare(pt.db,
                         "SELECT id, shown_context FROM conversations "
                         "WHERE journey = ?1 AND persona = ?2 AND ended_pt IS NOT NULL "
                         "ORDER BY started_pt DESC, id DESC LIMIT 1");
  if (!c) return Unexpected{c.error()};
  c->bind(1, std::int64_t{q.journey}).bind(2, std::string_view(q.persona));
  auto has = c->step();
  if (!has) return Unexpected{has.error()};
  if (*has) {
    out.prev_conv = c->i64(0);
    out.prev_shown = c->text(1);
    if (out.prev_shown == "[]") {
      // A talk that a crash ended has none (rollback.cpp closes its row): what is carried on from talk to talk, the
      // list of what the two have talked through, stands in the one before it.
      auto older = Stmt::prepare(pt.db,
                                 "SELECT shown_context FROM conversations "
                                 "WHERE journey = ?1 AND persona = ?2 AND ended_pt IS NOT NULL AND shown_context <> '[]' "
                                 "ORDER BY started_pt DESC, id DESC LIMIT 1");
      if (!older) return Unexpected{older.error()};
      older->bind(1, std::int64_t{q.journey}).bind(2, std::string_view(q.persona));
      auto found = older->step();
      if (!found) return Unexpected{found.error()};
      if (*found) out.prev_shown = older->text(0);
    }
    // The lines come from the newest talk in which they said something: the chat box opened and closed again, or a line
    // nobody answered, is no talk of theirs (facts.cpp's meeting() draws the same line).
    auto spoke = Stmt::prepare(pt.db,
                               "SELECT id FROM conversations c "
                               "WHERE journey = ?1 AND persona = ?2 AND ended_pt IS NOT NULL "
                               "AND EXISTS (SELECT 1 FROM events e WHERE e.conv_id = c.id AND e.kind = 'NpcSaid') "
                               "ORDER BY started_pt DESC, id DESC LIMIT 1");
    if (!spoke) return Unexpected{spoke.error()};
    spoke->bind(1, std::int64_t{q.journey}).bind(2, std::string_view(q.persona));
    auto some = spoke->step();
    if (!some) return Unexpected{some.error()};
    if (*some) {
      auto untold = meta_number(pt.db, untold_key(q.journey, q.persona), 0);
      if (!untold) return Unexpected{untold.error()};
      auto tail = events::tail(pt.db, q.journey, q.persona, spoke->i64(0), *untold, kTailLines);
      if (!tail) return Unexpected{tail.error()};
      out.prev_tail = std::move(*tail);
    }
  }
  auto w = watermark_of(pt.db, q.journey, q.persona);
  if (!w) return Unexpected{w.error()};
  auto n = events::count_seen_by(pt.db, q.journey, q.persona, *w);
  if (!n) return Unexpected{n.error()};
  out.pending_count = *n;
  auto m = memories_of(pt.db, q.journey, q.persona);
  if (!m) return Unexpected{m.error()};
  out.memories = std::move(*m);
  return out;
}

Result<proto::db::JobInputResult> job_input(const Playthrough& pt, const proto::db::JobInput& q) {
  proto::db::JobInputResult out;
  auto s = Stmt::prepare(pt.db, "SELECT " + std::string(kJobColumns) + " FROM memory_jobs WHERE id = ?1");
  if (!s) return Unexpected{s.error()};
  s->bind(1, q.job);
  auto r = s->step();
  if (!r) return Unexpected{r.error()};
  if (!*r) return Unexpected{Fault::Invalid};
  out.job = read_job(*s);
  auto j = newest_journal(pt.db, out.job.journey, out.job.persona);
  if (!j) return Unexpected{j.error()};
  out.journal = std::move(*j);
  auto w = watermark_of(pt.db, out.job.journey, out.job.persona);
  if (!w) return Unexpected{w.error()};
  out.watermark = *w;
  auto untold = meta_number(pt.db, untold_key(out.job.journey, out.job.persona), 0);
  if (!untold) return Unexpected{untold.error()};
  out.untold = static_cast<proto::EventId>(*untold);
  auto ev = events::seen_by(pt.db, out.job.journey, out.job.persona, out.watermark, out.job.upto_event_id);
  if (!ev) return Unexpected{ev.error()};
  out.evidence = std::move(*ev);
  // The conversations the evidence's lines belong to, for their `shown_context`.
  std::set<RowId> convs;
  for (const proto::StoredEvent& e : out.evidence) {
    if (e.conv_id) convs.insert(*e.conv_id);
  }
  auto cs = Stmt::prepare(pt.db, "SELECT " + std::string(kConvColumns) + " FROM conversations WHERE id = ?1");
  if (!cs) return Unexpected{cs.error()};
  for (const RowId id : convs) {
    cs->reset();
    cs->bind(1, id);
    auto got = cs->step();
    if (!got) return Unexpected{got.error()};
    if (!*got) continue;
    out.conversations.push_back(read_conv(*cs));
  }
  auto all = memories_of(pt.db, out.job.journey, out.job.persona);
  if (!all) return Unexpected{all.error()};
  out.memories = std::move(*all);
  return out;
}

Result<proto::db::LivedInputResult> lived_input(const Playthrough& pt, const proto::db::LivedInput& q) {
  proto::db::LivedInputResult out;
  auto l = newest_lived(pt.db, q.journey, q.persona);
  if (!l) return Unexpected{l.error()};
  out.lived = std::move(*l);
  auto j = newest_journal(pt.db, q.journey, q.persona);
  if (!j) return Unexpected{j.error()};
  out.journal = std::move(*j);
  auto f = facts_of(pt.db, q.journey, q.persona);
  if (!f) return Unexpected{f.error()};
  out.facts = std::move(*f);
  return out;
}

Result<proto::db::FoldEvents> fold_events(const Playthrough& pt, const proto::db::EventsForFold& q) {
  auto all = events::all_of(pt.db, q.journey);
  if (!all) return Unexpected{all.error()};
  return proto::db::FoldEvents{q.journey, std::move(*all)};
}

Result<proto::db::PageRows> page(const Playthrough& pt, const proto::db::PageQuery& q) {
  using W = proto::db::PageQuery::What;
  proto::db::PageRows out;
  out.what = q.what;
  out.journey = q.journey;
  out.conv = q.conv;
  const auto rows = [](Stmt& s, auto&& each) -> Result<void> {
    for (;;) {
      auto r = s.step();
      if (!r) return Unexpected{r.error()};
      if (!*r) return {};
      each(s);
    }
  };
  switch (q.what) {
    case W::Journeys: {
      auto s = Stmt::prepare(pt.db,
                             "SELECT j.journey, (SELECT min(start_pt) FROM epochs WHERE journey = j.journey), "
                             "(SELECT max(t_play_ms) FROM events WHERE journey = j.journey), "
                             "(SELECT count(*) FROM conversations WHERE journey = j.journey), "
                             "(SELECT count(*) FROM pictures WHERE journey = j.journey) "
                             "FROM (SELECT DISTINCT journey FROM epochs) j ORDER BY j.journey");
      if (!s) return Unexpected{s.error()};
      if (auto r = rows(*s, [&](const Stmt& st) {
            proto::db::JourneyRow j;
            j.journey = static_cast<std::uint16_t>(st.i64(0));
            j.first_pt = st.opt_i64(1).value_or(0);
            j.last_pt = std::max<proto::Pt>(j.first_pt, st.opt_i64(2).value_or(0));
            j.conversations = static_cast<std::uint32_t>(st.i64(3));
            j.pictures = static_cast<std::uint32_t>(st.i64(4));
            j.current = j.journey == pt.journey;
            out.journeys.push_back(j);
          });
          !r) {
        return Unexpected{r.error()};
      }
      return out;
    }
    case W::Conversations: {
      auto s = Stmt::prepare(pt.db, "SELECT " + std::string(kConvColumns) +
                                        " FROM conversations WHERE journey = ?1 ORDER BY started_pt DESC, id DESC "
                                        "LIMIT ?2");
      if (!s) return Unexpected{s.error()};
      s->bind(1, std::int64_t{q.journey}).bind(2, static_cast<std::int64_t>(proto::db::kPageConversations));
      if (auto r = rows(*s, [&](const Stmt& st) { out.conversations.push_back(read_conv(st)); }); !r) {
        return Unexpected{r.error()};
      }
      return out;
    }
    case W::Transcript: {
      auto s = Stmt::prepare(pt.db, "SELECT " + std::string(kConvColumns) + " FROM conversations WHERE id = ?1");
      if (!s) return Unexpected{s.error()};
      s->bind(1, q.conv);
      if (auto r = rows(*s, [&](const Stmt& st) { out.conversations.push_back(read_conv(st)); }); !r) {
        return Unexpected{r.error()};
      }
      if (out.conversations.empty()) return out;  // forgotten, or trimmed: nothing to show
      out.journey = out.conversations.front().journey;
      auto lines = events::lines_of(pt.db, q.conv);
      if (!lines) return Unexpected{lines.error()};
      out.lines = std::move(*lines);
      return out;
    }
    case W::Memories: {
      // Every persona with facts, a journal or memory work in the journey, by id.
      auto s = Stmt::prepare(pt.db,
                             "SELECT persona FROM npc_facts WHERE journey = ?1 UNION "
                             "SELECT persona FROM npc_journal WHERE journey = ?1 UNION "
                             "SELECT persona FROM memory_jobs WHERE journey = ?1 ORDER BY 1");
      if (!s) return Unexpected{s.error()};
      s->bind(1, std::int64_t{q.journey});
      std::vector<std::string> personas;
      if (auto r = rows(*s, [&](const Stmt& st) { personas.push_back(st.text(0)); }); !r) {
        return Unexpected{r.error()};
      }
      auto jobs = Stmt::prepare(pt.db,
                                "SELECT sum(state IN ('queued', 'deferred', 'parked')), sum(state = 'running'), "
                                "(SELECT state FROM memory_jobs WHERE journey = ?1 AND persona = ?2 "
                                "ORDER BY id DESC LIMIT 1) FROM memory_jobs WHERE journey = ?1 AND persona = ?2");
      if (!jobs) return Unexpected{jobs.error()};
      // Fell (PAGES §4.6.4): a stored death of theirs in this journey that the Tarnished perceived, never a flag alone
      // and never the session's own view; a rollback trims it with the event.
      auto fell = Stmt::prepare(pt.db,
                                "SELECT 1 FROM events WHERE journey = ?1 AND kind = 'PersonaDied' AND seen = 1 "
                                "AND subject = ?2 LIMIT 1");
      if (!fell) return Unexpected{fell.error()};
      // The cited talk lines' conversations: each keepsake's "e:<id>" refs that name an event of this journey with a
      // conversation, read from the journal's own JSON (valid by the table's CHECK).
      auto cites = Stmt::prepare(pt.db,
                                 "SELECT DISTINCT e.id, e.conv_id FROM json_each(?1) k, json_each(k.value, '$.refs') r "
                                 "JOIN events e ON e.id = CAST(substr(r.value, 3) AS INTEGER) "
                                 "WHERE r.type = 'text' AND r.value GLOB 'e:[0-9]*' "
                                 "AND e.journey = ?2 AND e.conv_id IS NOT NULL ORDER BY e.id");
      if (!cites) return Unexpected{cites.error()};
      auto kept = Stmt::prepare(pt.db,
                                "SELECT count(*) FROM (SELECT max(version), state FROM memories WHERE journey = ?1 "
                                "AND persona = ?2 GROUP BY item) WHERE state = 'held'");
      if (!kept) return Unexpected{kept.error()};
      for (const std::string& persona : personas) {
        proto::db::MemoryCard c;
        c.persona = persona;
        kept->reset();
        kept->bind(1, std::int64_t{q.journey}).bind(2, std::string_view(persona));
        auto held = kept->step();
        if (!held) return Unexpected{held.error()};
        c.kept = *held ? static_cast<std::uint32_t>(kept->i64(0)) : 0;
        auto f = facts_of(pt.db, q.journey, persona);
        if (!f) return Unexpected{f.error()};
        c.facts = std::move(*f);
        auto j = newest_journal(pt.db, q.journey, persona);
        if (!j) return Unexpected{j.error()};
        c.journal = std::move(*j);
        if (c.journal) {
          cites->reset();
          cites->bind(1, std::string_view(c.journal->keepsakes)).bind(2, std::int64_t{q.journey});
          if (auto r = rows(*cites, [&](const Stmt& st) { c.cites.emplace_back(st.i64(0), st.i64(1)); }); !r) {
            return Unexpected{r.error()};
          }
        }
        auto l = newest_lived(pt.db, q.journey, persona);
        if (!l) return Unexpected{l.error()};
        c.lived = std::move(*l);
        auto talk = events::last_talk(pt.db, q.journey, persona);
        if (!talk) return Unexpected{talk.error()};
        c.talk = *talk;
        jobs->reset();
        jobs->bind(1, std::int64_t{q.journey}).bind(2, std::string_view(persona));
        auto got = jobs->step();
        if (!got) return Unexpected{got.error()};
        if (*got) {
          c.queued = static_cast<std::uint32_t>(jobs->opt_i64(0).value_or(0));
          c.running = static_cast<std::uint32_t>(jobs->opt_i64(1).value_or(0));
          if (const auto last = jobs->opt_text(2)) c.last = state_of(*last);
        }
        fell->reset();
        const std::string subject = "persona:" + persona;
        fell->bind(1, std::int64_t{q.journey}).bind(2, std::string_view(subject));
        auto died = fell->step();
        if (!died) return Unexpected{died.error()};
        c.fell = *died;
        out.cards.push_back(std::move(c));
      }
      return out;
    }
    case W::Kept: {
      const std::string held = "(SELECT id, item, max(version) AS version, state, body FROM memories "
                               "WHERE journey = ?1 AND persona = ?2 GROUP BY item)";
      const std::string newest = " FROM " + held + " m WHERE m.state = 'held' ORDER BY "
                                 "json_extract(m.body, '$.updated_pt') DESC, CAST(substr(m.item, 2) AS INTEGER) DESC "
                                 "LIMIT ?3";
      auto s = Stmt::prepare(pt.db, "SELECT m.id, m.item, m.version, m.body" + newest);
      if (!s) return Unexpected{s.error()};
      const auto of = [&q](Stmt& st) {
        st.bind(1, std::int64_t{q.journey}).bind(2, std::string_view(q.persona));
        st.bind(3, static_cast<std::int64_t>(proto::db::kPageMemories));
      };
      of(*s);
      if (auto r = rows(*s, [&](const Stmt& st) {
            out.kept.push_back(proto::MemoryRow{st.i64(0), st.text(1), static_cast<std::uint32_t>(st.i64(2)),
                                                st.text(3), {}, {}});
          });
          !r) {
        return Unexpected{r.error()};
      }
      auto cites = Stmt::prepare(pt.db,
                                 "SELECT DISTINCT e.id, e.conv_id FROM (SELECT m.body" + newest + ") k, "
                                 "json_each(k.body, '$.refs') r JOIN events e ON e.id = CAST(substr(r.value, 3) AS "
                                 "INTEGER) WHERE r.type = 'text' AND r.value GLOB 'e:[0-9]*' AND e.journey = ?1 "
                                 "AND e.conv_id IS NOT NULL ORDER BY e.id");
      if (!cites) return Unexpected{cites.error()};
      of(*cites);
      if (auto r = rows(*cites, [&](const Stmt& st) { out.cites.emplace_back(st.i64(0), st.i64(1)); }); !r) {
        return Unexpected{r.error()};
      }
      return out;
    }
    case W::Backups:
      return out;  // the store answers it from the files (files.hpp's backups_of)
    case W::Seen: {
      auto e = events::perceived(pt.db, q.journey, proto::db::kPageSeen);
      if (!e) return Unexpected{e.error()};
      out.seen = std::move(*e);
      return out;
    }
    case W::Graph: {
      auto m = events::moments_of(pt.db, q.journey, proto::db::kPageMoments);
      if (!m) return Unexpected{m.error()};
      out.moments = std::move(*m);
      auto f = events::fights_of(pt.db, q.journey, proto::db::kPageFights);
      if (!f) return Unexpected{f.error()};
      out.fights = std::move(*f);
      // Which of them have a picture (S14.3.e), for a step's `image`: within the moments and fights read, ascending.
      if (!out.moments.empty() || !out.fights.empty()) {
        const proto::EventId from = std::min(out.moments.empty() ? out.fights.front().id : out.moments.front().id,
                                             out.fights.empty() ? out.moments.front().id : out.fights.front().id);
        auto s = Stmt::prepare(pt.db, "SELECT event_id FROM pictures WHERE journey = ?1 AND event_id >= ?2 ORDER BY event_id");
        if (!s) return Unexpected{s.error()};
        s->bind(1, std::int64_t{q.journey}).bind(2, from);
        if (auto r = rows(*s, [&](const Stmt& st) { out.pictured.push_back(st.i64(0)); }); !r) {
          return Unexpected{r.error()};
        }
      }
      return out;
    }
  }
  return out;
}

Result<std::vector<proto::MemoryJob>> open_jobs(const Db& db) {
  auto s = Stmt::prepare(db, "SELECT " + std::string(kJobColumns) +
                                 " FROM memory_jobs WHERE state IN ('queued', 'running', 'deferred', 'parked') "
                                 "ORDER BY created_pt, id");
  if (!s) return Unexpected{s.error()};
  std::vector<proto::MemoryJob> out;
  for (;;) {
    auto r = s->step();
    if (!r) return Unexpected{r.error()};
    if (!*r) break;
    out.push_back(read_job(*s));
  }
  return out;
}

Result<std::vector<proto::BookHeld>> books(const Db& db) {
  auto s = Stmt::prepare(db, "SELECT CAST(substr(k, 6) AS INTEGER) AS j, k FROM meta WHERE k GLOB 'book.*' ORDER BY j, k");
  if (!s) return Unexpected{s.error()};
  std::vector<proto::BookHeld> out;
  for (;;) {
    auto r = s->step();
    if (!r) return Unexpected{r.error()};
    if (!*r) break;
    const auto journey = static_cast<std::uint16_t>(s->i64(0));
    const std::string key(s->text(1));
    const std::size_t dot = key.find('.', 5);  // after "book." and the journey
    if (dot == std::string::npos) continue;
    if (out.empty() || out.back().journey != journey) out.push_back(proto::BookHeld{journey, {}});
    out.back().open.push_back(key.substr(dot + 1));
  }
  return out;
}

Result<std::vector<std::string>> reached(const Db& db, std::uint16_t journey) {
  const std::string prefix = "reached." + number_text(journey) + ".";
  auto s = Stmt::prepare(db, "SELECT k FROM meta WHERE k GLOB ?1 ORDER BY k");
  if (!s) return Unexpected{s.error()};
  const std::string pattern = prefix + "*";
  s->bind(1, std::string_view(pattern));
  std::vector<std::string> out;
  for (;;) {
    auto r = s->step();
    if (!r) return Unexpected{r.error()};
    if (!*r) break;
    out.push_back(s->text(0).substr(prefix.size()));
  }
  return out;
}

Result<std::vector<proto::SightingRow>> sightings(const Db& db, std::uint16_t journey) {
  auto s = Stmt::prepare(db, "SELECT param, entity, name_id, bar, first_pt, foe FROM sightings WHERE journey = ?1 "
                             "ORDER BY first_pt, param, entity, bar");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{journey});
  std::vector<proto::SightingRow> out;
  for (;;) {
    auto r = s->step();
    if (!r) return Unexpected{r.error()};
    if (!*r) break;
    const auto n = [&](int column) { return static_cast<std::uint32_t>(s->i64(column)); };
    out.push_back(proto::SightingRow{n(0), n(1), n(2), n(3), s->i64(4), s->i64(5) != 0});
  }
  return out;
}

Result<std::optional<proto::FirstFrame>> first_frame(const Db& db, std::uint16_t journey) {
  auto v = meta_get(db, "first_frame." + number_text(journey));
  if (!v) return Unexpected{v.error()};
  if (!*v) return std::optional<proto::FirstFrame>{};
  const std::string_view text = **v;
  const std::size_t gap = text.find(' ');
  if (gap == std::string_view::npos) return std::optional<proto::FirstFrame>{};
  const auto at = number_of(text.substr(0, gap));
  const std::string_view start = text.substr(gap + 1);
  if (!at || (start != "0" && start != "1")) return std::optional<proto::FirstFrame>{};  // unreadable: none
  return std::optional<proto::FirstFrame>{proto::FirstFrame{*at, start == "1"}};
}

Result<std::vector<proto::ForgotRow>> forgotten_latest(const Db& db, std::uint16_t journey) {
  auto s = Stmt::prepare(db,
                         "SELECT coalesce(persona, ''), max(at_pt) FROM forgotten WHERE journey = ?1 "
                         "GROUP BY coalesce(persona, '') ORDER BY 1");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{journey});
  std::vector<proto::ForgotRow> out;
  for (;;) {
    auto r = s->step();
    if (!r) return Unexpected{r.error()};
    if (!*r) break;
    out.push_back(proto::ForgotRow{s->text(0), s->i64(1)});
  }
  return out;
}

}  // namespace en::store
