// The store in the core (store_path.hpp; ARCH §9; MEM §1.5, §8.3, §8.6, §9.1).
#include "en/core/store_path.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <iterator>
#include <nlohmann/json.hpp>

#include "en/augur/audience.hpp"
#include "en/augur/words.hpp"
#include "en/core/facts.hpp"
#include "en/core/memory_job.hpp"
#include "en/core/situation.hpp"  // actor_key
#include "en/proto/blake3.hpp"

namespace en::core {

namespace {

using json = nlohmann::json;
namespace db = proto::db;

template <class... F>
struct Overloaded : F... {
  using F::operator()...;
};
template <class... F>
Overloaded(F...) -> Overloaded<F...>;

// A text's length as SQLite's length() counts it, in code points: a page's `end` in an NpcSaid's `pages` is where the
// trim's substr() cuts the text, so it is counted the same way (MEM §9.6's T1: a cut between two pages keeps the
// first).
std::size_t sql_length(std::string_view text) noexcept {
  std::size_t n = 0;
  for (const char c : text) n += (static_cast<unsigned char>(c) & 0xC0u) != 0x80u ? 1u : 0u;
  return n;
}

std::string hex(std::span<const std::uint8_t> bytes) {
  static constexpr char kDigits[] = "0123456789abcdef";
  std::string out;
  out.reserve(bytes.size() * 2);
  for (const std::uint8_t b : bytes) {
    out.push_back(kDigits[b >> 4]);
    out.push_back(kDigits[b & 0xF]);
  }
  return out;
}

// UTF-8 to UTF-16LE code units (MEM §8.3: the name as the save holds it). A malformed byte is taken as itself.
std::vector<std::uint8_t> utf16le(std::string_view s) {
  std::vector<std::uint8_t> out;
  const auto put = [&](std::uint32_t u) {
    out.push_back(static_cast<std::uint8_t>(u & 0xFF));
    out.push_back(static_cast<std::uint8_t>(u >> 8));
  };
  for (std::size_t i = 0; i < s.size();) {
    const auto c = static_cast<unsigned char>(s[i]);
    std::uint32_t cp = c;
    std::size_t n = 1;
    if (c >= 0xF0 && i + 3 < s.size()) {
      cp = ((c & 0x07u) << 18) | ((static_cast<unsigned char>(s[i + 1]) & 0x3Fu) << 12) |
           ((static_cast<unsigned char>(s[i + 2]) & 0x3Fu) << 6) | (static_cast<unsigned char>(s[i + 3]) & 0x3Fu);
      n = 4;
    } else if (c >= 0xE0 && i + 2 < s.size()) {
      cp = ((c & 0x0Fu) << 12) | ((static_cast<unsigned char>(s[i + 1]) & 0x3Fu) << 6) |
           (static_cast<unsigned char>(s[i + 2]) & 0x3Fu);
      n = 3;
    } else if (c >= 0xC0 && i + 1 < s.size()) {
      cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3Fu);
      n = 2;
    }
    if (cp >= 0x10000) {
      cp -= 0x10000;
      put(0xD800 + (cp >> 10));
      put(0xDC00 + (cp & 0x3FF));
    } else {
      put(cp);
    }
    i += n;
  }
  return out;
}

std::string stage_id(const Directory& cast, std::uint32_t persona, std::size_t stage) {
  if (persona >= cast.size()) return {};
  const Persona& p = cast.persona(persona);
  return stage < p.stages.size() ? p.stages[stage].id : std::string();
}

std::string stage_now(const Directory& cast, const KnowledgeView* known, std::uint32_t persona) {
  const std::size_t s = known != nullptr && persona < known->personas.size() ? known->personas[persona].stage : 0;
  return stage_id(cast, persona, s);
}

void bars_json(const proto::FixedVector<augur::BossRef, 3>& bars, json& j) {
  json a = json::array();
  for (const augur::BossRef& b : bars) a.push_back(b.name_id);
  j["bars"] = a;
}

// Where the persona the event names stood (augur's spot), for its last-seen point (MEM §2.2): `at`, three numbers to
// the centimetre in the block's own frame, and `at_block`, the block's packed id. Nothing when it was not present.
void spot_json(const augur::Event& ev, json& j) {
  if (!ev.spot) return;
  json at = json::array();
  for (const float v : ev.spot->pos) {
    at.push_back(std::isfinite(v) ? std::round(static_cast<double>(v) * 100.0) / 100.0 : 0.0);
  }
  j["at"] = std::move(at);
  j["at_block"] = ev.spot->block.packed;
}

// The stored payload of each P kind (MEM §1.1): ids and numbers, never a handle of the session.
json payload_of(const augur::Event& ev, const Directory& cast, const KnowledgeView* known) {
  json j = json::object();
  std::visit(
      Overloaded{
          [&](const augur::PlaceEntered& e) {
            j["place_id"] = e.place_id;
            j["prev"] = e.prev ? json(*e.prev) : json(nullptr);
          },
          [&](const augur::GraceRested& e) { j["grace"] = e.grace ? json(*e.grace) : json(nullptr); },
          [&](const augur::GraceLit& e) {
            j["flag"] = e.flag;
            j["grace"] = e.grace;
          },
          [&](const augur::FlagChanged& e) {
            j["alias"] = e.alias ? *e.alias : std::string();
            j["value"] = e.value;
            j["verified"] = e.verified;
          },
          [&](const augur::BossFightStarted& e) { bars_json(e.bars, j); },
          [&](const augur::BossFightEnded& e) {
            bars_json(e.bars, j);
            j["outcome"] = augur::to_string(e.outcome);
          },
          [&](const augur::PersonaAttacked& e) { j["via"] = augur::to_string(e.via); },
          [&](const augur::PersonaDied& e) {
            j["by_player"] = e.by_player;
            j["stage"] = stage_now(cast, known, e.persona.index);  // its fell line's (K72)
          },
          [&](const augur::FoughtBeside& e) { j["boss"] = e.boss; },
          [&](const augur::NativeTalkEnded& e) {
            j["held_ms"] = e.held_ms;
            if (e.persona) j["stage"] = stage_now(cast, known, e.persona->index);
            if (e.persona) spot_json(ev, j);
          },
          [&](const augur::PersonaSeen& e) {
            spot_json(ev, j);
            j["stage"] = stage_now(cast, known, e.persona.index);  // a quest step's that stands at a sighting (K72)
          },
          [&](const augur::StageChanged& e) {
            j["from"] = stage_id(cast, e.persona.index, e.from);
            j["to"] = stage_id(cast, e.persona.index, e.to);
          },
          [&](const augur::PlayerDied& e) {
            j["killer"] = e.killer ? json(actor_key(*e.killer, cast)) : json(nullptr);
            j["in_boss"] = e.in_boss;
          },
          [&](const augur::PlayerSaid& e) { j["source"] = e.input == augur::InputSource::Voice ? "voice" : "typed"; },
          [&](const augur::NpcSaid& e) {
            j["to"] = e.to ? json(actor_key(*e.to, cast)) : json(nullptr);
            j["motive"] = augur::to_string(e.motive);
            j["cue"] = nullptr;
            j["pages"] = json::array({json{{"end", 0}, {"pt", ev.t_play_ms}}});  // its end set at the commit, below
          },
          [&](const augur::JourneyChanged& e) { j["ng_lvl"] = e.ng_lvl; },
          [&](const auto&) {},
      },
      ev.kind);
  return j;
}

}  // namespace

proto::PlaythroughKey playthrough_key(std::uint64_t steamid64, std::uint8_t slot, std::string_view name,
                                      std::uint8_t archetype, std::uint8_t gift) {
  const proto::Blake3::Digest key = proto::Blake3::derive_key("eldennet playthrough fp v1").finish();
  proto::Blake3 h = proto::Blake3::keyed(key);
  std::vector<std::uint8_t> body;
  for (int i = 0; i < 8; ++i) body.push_back(static_cast<std::uint8_t>(steamid64 >> (8 * i)));
  body.push_back(slot);
  std::string_view trimmed = name;
  while (!trimmed.empty() && trimmed.back() == '\0') trimmed.remove_suffix(1);
  const std::vector<std::uint8_t> units = utf16le(trimmed);
  body.push_back(static_cast<std::uint8_t>(std::min<std::size_t>(units.size() / 2, 0xFF)));
  body.insert(body.end(), units.begin(), units.end());
  body.push_back(archetype);
  body.push_back(gift);
  h.update(std::as_bytes(std::span<const std::uint8_t>(body)));
  proto::PlaythroughKey k;
  k.steamid64 = steamid64;
  k.slot = slot;
  k.fp8 = hex(h.finish()).substr(0, 8);
  proto::Blake3 n;
  n.update(std::as_bytes(std::span<const std::uint8_t>(units)));
  k.name_hash = hex(n.finish());
  k.archetype = archetype;
  k.gift = gift;
  return k;
}

std::string memory_off_text(db::Fault cause, bool for_session) {
  // A file of a newer EldenNet is refused at every load, so no load of this session mends it.
  std::string out = for_session || cause == db::Fault::TooNew ? "Memory is off for this session: "
                                                              : "Memory is off until you load your character again: ";
  switch (cause) {
    case db::Fault::Busy:
      out += "its file is in use by another program.";
      break;
    case db::Fault::Full:
      out += "the disk is full.";
      break;
    case db::Fault::Corrupt:
    case db::Fault::NotADb:
      out += "its file is damaged. The newest backup will be used next time.";
      break;
    case db::Fault::TooNew:
      out += "its file was made by a newer EldenNet.";
      break;
    default:
      out += "its file could not be read or written.";
      break;
  }
  return out;
}

void StorePath::set_enabled(bool on) {
  if (enabled_ == on) return;
  enabled_ = on;
  if (!on) close();
}

void StorePath::open(const proto::PlaythroughKey& key, proto::Pt pt_now, std::uint16_t journey, Mono now) {
  close();
  now_ = now;
  if (!available()) return;
  key_ = key;
  open_pt_ = pt_now;
  open_journey_ = journey;
  journey_ = journey;
  busy_tries_ = 0;
  retry_at_.reset();
  mode_ = Mode::Opening;
  waiting_open_ = true;
  open_seq_ = ++seq_;
  queued_.push_back(proto::DbRequest{open_seq_, db::Open{key, pt_now, journey, account_why_}});
  urgent_ = true;
}

void StorePath::browse(std::uint8_t slot, std::string fp8, Mono now) {
  close();
  now_ = now;
  if (steamid_ == 0 || fp8.empty()) return;
  browse_ = db::Browse{steamid_, slot, std::move(fp8)};
  busy_tries_ = 0;
  mode_ = Mode::Opening;
  open_seq_ = ++seq_;
  queued_.push_back(proto::DbRequest{open_seq_, *browse_});
  urgent_ = true;
}

void StorePath::close() {
  if (mode_ == Mode::Open || mode_ == Mode::Opening || mode_ == Mode::Choice) {
    queued_.push_back(proto::DbRequest{++seq_, db::Close{}});
    urgent_ = true;
  }
  mode_ = Mode::Off;
  waiting_open_ = false;
  key_.reset();
  browse_.reset();
  read_at_ = 0;
  choice_.reset();
  facts_.clear();
  ++facts_rev_;
  first_frame_.reset();
  forgotten_.clear();
  noted_frame_.reset();
  reached_.clear();
  reached_journey_ = 0;
  unsent_reached_.clear();
  books_.clear();
  unsent_book_.reset();
  ++book_rev_;
  sightings_of(0);
  convs_.clear();
  replies_.clear();
  bundles_.clear();
  on_the_way_.clear();
  unnumbered_.clear();
  bundle_seqs_.clear();
  jobs_.clear();
  job_seqs_.clear();
  input_seq_ = 0;
  lived_seq_ = 0;
  news_.clear();
  by_hand_.clear();
  merge_after_.clear();
  exchanges_.clear();
  overheard_.clear();
  side_job_pt_.clear();
  dropped_ += held_.size();
  held_.clear();
  open_seq_ = fold_seq_ = 0;
  retry_at_.reset();
  down_for_session_ = restored_ = anew_ = low_disk_ = false;
}

void StorePath::resolve(db::Choice choice) {
  if (mode_ != Mode::Choice) return;
  mode_ = Mode::Opening;
  open_seq_ = ++seq_;
  queued_.push_back(proto::DbRequest{open_seq_, db::Resolve{choice}});
  urgent_ = true;
}

bool StorePath::picture(std::uint16_t journey, proto::EventId event, std::uint32_t width, std::uint32_t height) {
  if (mode_ != Mode::Open || journey != journey_ || event <= 0) return false;
  send(db::PutPicture{journey, event, width, height}, false);
  return true;
}

bool StorePath::decision(const proto::DecisionPick& pick, proto::Pt pt) {
  if (mode_ != Mode::Open) return false;
  db::PutDecision d;
  d.journey = journey_;
  d.pt = pt;
  d.task = pick.task;
  d.subject = pick.subject;
  d.options = pick.option_keys;
  d.chosen = pick.key;
  d.confidence = pick.probability();
  d.backend = pick.by != proto::DecidedBy::Model             ? "rules"
              : pick.via == proto::DecisionVia::SystemOne ? "system_one"
                                                          : "chat";
  d.latency_ms = pick.latency.count();
  d.prompt_hash = pick.prompt_hash;
  send(std::move(d), false);
  return true;
}

bool StorePath::forget(std::uint16_t journey, const std::string& persona, proto::Pt at_pt, std::uint64_t ask) {
  if (mode_ != Mode::Open || journey != journey_) return false;
  send(db::Forget{journey, persona, at_pt}, true);  // at once: a forget's backup and its rows go before later writes
  Forgetting& f = forgetting_[seq_];
  f.ask = ask;
  f.journey = journey;
  f.persona = persona;
  if (const auto it = forgotten_.find(persona); it != forgotten_.end()) f.before = it->second;
  proto::Pt& latest = forgotten_[persona];
  latest = std::max(latest, at_pt);
  const auto gone = [&](const std::string& p) { return persona.empty() || p == persona; };
  const auto take = [&](auto& from, auto& to) {
    for (auto it = from.begin(); it != from.end();) {
      if (gone(it->first)) to.insert(from.extract(it++));
      else ++it;
    }
  };
  take(facts_, f.facts);
  ++facts_rev_;
  take(jobs_, f.jobs);
  take(news_, f.news);
  take(merge_after_, f.merge_after);
  std::erase_if(bundles_, [&](const auto& kv) { return gone(kv.first); });
  std::erase_if(on_the_way_, [&](const auto& kv) { return gone(kv.first); });
  std::erase_if(unnumbered_, [&](const auto& kv) { return gone(kv.first); });
  // Nor what was asked before it and is still on its way: a bundle, or the id of a job that is gone.
  std::erase_if(bundle_seqs_, [&](const auto& kv) { return gone(kv.second); });
  std::erase_if(job_seqs_, [&](const auto& kv) { return gone(kv.second); });
  if (persona.empty()) {
    f.sightings = std::exchange(sightings_, {});  // met again as they stand there again
    std::erase_if(reached_, [&](const std::string& k) {
      if (!k.starts_with(db::kPortraitNote)) return false;
      f.portraits.push_back(k);
      return true;
    });
    exchanges_.clear();
    overheard_.clear();
    side_job_pt_.clear();
  } else {
    std::erase_if(exchanges_, [&](const auto& kv) { return gone(kv.first.first) || gone(kv.first.second); });
    for (auto& [conv, who] : overheard_) who.erase(persona);
    side_job_pt_.erase(persona);
  }
  return true;
}

bool StorePath::change(std::uint16_t journey, const std::string& persona, const std::string& item,
                       std::optional<std::string> text, std::uint64_t ask, std::optional<double> weight) {
  if (mode_ != Mode::Open || journey != journey_ || persona.empty() || item.empty()) return false;
  if (!weight && (item.front() == 'k' || item == db::kNameItem)) {
    ByHand& h = by_hand_[persona];
    if (std::ranges::find(h.stays, item) == h.stays.end()) h.stays.push_back(item);
    h.upto = next_event_ - 1;
    // Its words until now; as a talk ends, what is held of them is asked for anew, and the last answer serves.
    const MemoryBundle* const b = bundle(persona);
    const auto before = on_the_way_.find(persona);
    if (b != nullptr || before != on_the_way_.end()) {
      const std::vector<Memory>& all = b != nullptr ? b->memories : before->second;
      const auto was = std::ranges::find_if(all, [&](const Memory& m) { return m.k.id == item; });
      if (was != all.end()) h.gone.push_back(ByHand::Gone{was->k.text, text.value_or(std::string())});
    }
  }
  send(db::ChangeMemory{journey, persona, item, std::move(text), weight}, true);
  Forgetting& f = forgetting_[seq_];
  f.ask = ask;
  f.journey = journey;
  f.persona = persona;
  f.item = item;
  if (item == db::kTalkItem) {  // the memory still to be written of it goes with it (db::ChangeMemory)
    if (const auto it = jobs_.find(persona); it != jobs_.end() && it->second.cause == proto::JobCause::Conversation) {
      f.jobs.insert(jobs_.extract(it));
      std::erase_if(job_seqs_, [&](const auto& kv) { return kv.second == persona; });
      if (const auto n = news_.find(persona); n != news_.end()) f.news.insert(news_.extract(n));
      if (const auto m = merge_after_.find(persona); m != merge_after_.end()) {
        f.merge_after.insert(merge_after_.extract(m));
      }
    }
  }
  read_anew(persona);
  return true;
}

// The store could not forget, and changed nothing: what this session held of them is as it was. A memory that was being
// written is asked for again.
void StorePath::put_back(Forgetting f) {
  if (mode_ != Mode::Open || f.journey != journey_) return;
  if (!f.item.empty()) {
    // One memory's change: nothing was held back but the last talk's job.
  } else if (f.before) {
    forgotten_[f.persona] = *f.before;
  } else {
    forgotten_.erase(f.persona);
  }
  for (auto& [who, facts] : f.facts) facts_.insert_or_assign(who, std::move(facts));
  ++facts_rev_;
  for (auto& [who, job] : f.jobs) {
    if (job.id == 0) continue;  // its first save's answer was passed over: the next open finds it in the file
    if (job.state == proto::JobState::Running) job.state = proto::JobState::Queued;
    jobs_.insert_or_assign(who, std::move(job));
  }
  for (auto& [who, news] : f.news) news_.insert_or_assign(who, std::move(news));
  for (auto& [who, upto] : f.merge_after) merge_after_.insert_or_assign(who, upto);
  for (proto::SightingRow& s : f.sightings) {
    const auto same = [&](const proto::SightingRow& o) { return o.same(s); };
    if (std::none_of(sightings_.begin(), sightings_.end(), same)) sightings_.push_back(std::move(s));
  }
  for (std::string& k : f.portraits) {
    if (const auto at = std::lower_bound(reached_.begin(), reached_.end(), k); at == reached_.end() || *at != k) {
      reached_.insert(at, std::move(k));
    }
  }
}

void StorePath::note_first_frame(std::uint16_t journey, proto::FirstFrame frame, bool replace) {
  noted_frame_ = NotedFrame{journey, frame, replace};
  if (mode_ == Mode::Open) take_frame();
}

void StorePath::take_frame() {
  if (!noted_frame_ || noted_frame_->journey != journey_) return;
  if (!first_frame_ || noted_frame_->replace) {
    first_frame_ = noted_frame_->frame;
    send(db::PutFirstFrame{journey_, noted_frame_->frame, noted_frame_->replace}, false);
  }
  noted_frame_.reset();
}

void StorePath::note_reached(std::uint16_t journey, std::string_view region, proto::Pt pt) {
  if (region.empty()) return;
  if (journey != reached_journey_) {
    reached_.clear();
    unsent_reached_.clear();
    reached_journey_ = journey;
  }
  const auto at = std::lower_bound(reached_.begin(), reached_.end(), region);
  if (at != reached_.end() && *at == region) return;
  reached_.insert(at, std::string(region));
  if (mode_ == Mode::Open && journey == journey_) {
    send(db::PutReached{journey, std::string(region), pt}, false);
  } else if (mode_ == Mode::Opening || mode_ == Mode::Choice) {
    unsent_reached_.emplace_back(std::string(region), pt);
  }
}

void StorePath::take_reached() {
  if (reached_journey_ == journey_) {
    for (auto& [region, pt] : unsent_reached_) send(db::PutReached{journey_, std::move(region), pt}, false);
  }
  unsent_reached_.clear();
}

void StorePath::note_book(std::uint16_t journey, std::vector<std::string> open, proto::Pt pt) {
  if (mode_ != Mode::Open || journey != journey_) {
    if (mode_ == Mode::Opening || mode_ == Mode::Choice) unsent_book_ = db::PutBook{journey, std::move(open), pt};
    return;
  }
  const std::span<const std::string> kept = book_open(journey);
  std::copy_if(kept.begin(), kept.end(), std::back_inserter(open), [](const std::string& id) { return proto::book_note(id); });
  std::sort(open.begin(), open.end());
  open.erase(std::unique(open.begin(), open.end()), open.end());
  if (std::equal(kept.begin(), kept.end(), open.begin(), open.end())) return;
  books_[journey] = open;
  ++book_rev_;
  send(db::PutBook{journey, std::move(open), pt}, false);
}

std::span<const std::string> StorePath::book_open(std::uint16_t journey) const noexcept {
  const auto at = books_.find(journey);
  return at == books_.end() ? std::span<const std::string>() : std::span<const std::string>(at->second);
}

void StorePath::sightings_of(std::uint16_t journey) {
  if (journey != 0 && journey == sightings_journey_) return;
  sightings_.clear();
  unsent_sightings_.clear();
  sightings_journey_ = journey;
}

void StorePath::note_sighting(std::uint16_t journey, const proto::SightingRow& seen) {
  if (seen.param == 0 && seen.bar == 0) return;
  sightings_of(journey);
  const auto same = [&](const proto::SightingRow& r) { return r.same(seen); };
  if (sightings_.size() >= proto::kMaxSightings || std::any_of(sightings_.begin(), sightings_.end(), same)) return;
  sightings_.push_back(seen);
  if (mode_ == Mode::Open && journey == journey_) {
    send(db::PutSighting{journey, seen}, false);
  } else if (mode_ == Mode::Opening || mode_ == Mode::Choice) {
    unsent_sightings_.push_back(seen);
  }
}

void StorePath::take_sightings() {
  if (sightings_journey_ == journey_) {
    for (const proto::SightingRow& s : unsent_sightings_) send(db::PutSighting{journey_, s}, false);
  }
  unsent_sightings_.clear();
}

std::optional<proto::Pt> StorePath::forgot_at(std::string_view persona) const {
  std::optional<proto::Pt> at;
  for (const std::string_view key : {persona, std::string_view{}}) {
    if (const auto f = forgotten_.find(key); f != forgotten_.end() && (!at || f->second > *at)) at = f->second;
  }
  return at;
}

std::vector<MemoryTrouble> StorePath::troubles() const {
  std::vector<MemoryTrouble> out;
  if (browse_) return out;  // off game the list of saved characters says how each file stands
  if (mode_ == Mode::Down) {
    std::string fix = "Conversations still work, but nothing said is kept. ";
    const std::string again = down_for_session_ ? "start the game again." : "load your character again.";
    switch (down_) {
      case db::Fault::Busy: fix += "Close the program that holds the file, then " + again; break;
      case db::Fault::Full: fix += "Free some space on the disk, then " + again; break;
      case db::Fault::Corrupt:
      case db::Fault::NotADb: fix += "Then " + again; break;
      case db::Fault::TooNew: fix += "Install the newer EldenNet again: this one leaves the file as it is."; break;
      default: fix += "Then " + again; break;
    }
    out.push_back(MemoryTrouble{memory_off_text(down_, down_for_session_), std::move(fix), true});
    return out;
  }
  if (mode_ == Mode::Off) return out;
  if (restored_) {
    out.push_back(MemoryTrouble{std::string(kBackupRestored),
                                "What came after that backup is lost. The damaged file is kept beside the new one.",
                                false});
  }
  if (anew_) {
    out.push_back(MemoryTrouble{std::string(kMemoryAnew),
                                "What characters remembered of you is lost. The damaged file is kept beside the new "
                                "one.",
                                false});
  }
  if (low_disk_) out.push_back(MemoryTrouble{std::string(kLowDisk), "Free some space on the disk.", false});
  return out;
}

void StorePath::fail(db::Fault cause, bool for_session, Effect& e) {
  mode_ = Mode::Down;
  down_ = cause;
  down_for_session_ = for_session;
  dropped_ += held_.size();
  held_.clear();
  choice_.reset();
  e.ready = waiting_open_;
  waiting_open_ = false;
  e.notices.push_back(
      StoreNotice{ToastClass::Degraded, proto::ToastLevel::Warning, memory_off_text(cause, for_session)});
}

StorePath::Effect StorePath::on_result(const proto::DbResult& r) {
  Effect e;
  // A Forget's end, whatever has become of the file since: whoever asked is waiting for it.
  if (const auto it = forgetting_.find(r.seq); it != forgetting_.end()) {
    Forgetting f = std::move(it->second);
    forgetting_.erase(it);
    e.forgot = Effect::Forgot{f.ask, f.journey, f.persona, std::holds_alternative<db::Done>(r.result), f.item};
    if (const auto* why = std::get_if<db::Failed>(&r.result)) e.forgot->gone = why->fault == db::Fault::Invalid;
    if (!e.forgot->done) put_back(std::move(f));
  }
  if (mode_ == Mode::Off || mode_ == Mode::Down) return e;
  if (const auto* t = std::get_if<db::Tripped>(&r.result)) {
    fail(t->cause, true, e);
    return e;
  }
  if (r.seq == open_seq_) {
    open_seq_ = 0;
    const db::Opened* o = std::get_if<db::Opened>(&r.result);
    if (const auto* res = std::get_if<db::Resolved>(&r.result)) o = &res->opened;
    if (const auto* f = std::get_if<db::Failed>(&r.result)) {
      if (f->fault == db::Fault::Busy && busy_tries_ < kBusyRetries && (key_ || browse_)) {
        ++busy_tries_;
        retry_at_ = now_ + kBusyRetryMs;  // the lifecycle waits a little longer
        return e;
      }
      fail(f->fault, false, e);
      return e;
    }
    if (o == nullptr) return e;
    restored_ = restored_ || o->restored_backup;  // a choice's answer is the same open, gone on
    anew_ = anew_ || o->started_anew;
    low_disk_ = low_disk_ || o->low_disk;
    next_event_ = o->next_event_id;
    next_conv_ = o->next_conv_id;
    read_at_ = o->read_at;
    journey_ = o->journey;
    jobs_.clear();
    for (const proto::MemoryJob& j : o->open_jobs) {
      if (j.journey == journey_ && j.kind == proto::JobKind::Journal && j.state != proto::JobState::Done) {
        jobs_[j.persona] = j;
      }
    }
    facts_stale_ = o->facts_stale;
    first_frame_ = o->first_frame;
    forgotten_.clear();
    for (const proto::ForgotRow& f : o->forgotten) forgotten_[f.persona] = f.at_pt;
    // O207's latch: the file's, and what was noted while it opened, if of its journey.
    if (reached_journey_ != journey_) {
      reached_.clear();
      unsent_reached_.clear();
      reached_journey_ = journey_;
    }
    for (const std::string& r : o->reached) {
      const auto at = std::lower_bound(reached_.begin(), reached_.end(), r);
      if (at == reached_.end() || *at != r) reached_.insert(at, r);
      std::erase_if(unsent_reached_, [&](const auto& u) { return u.first == r; });  // the file's own stands
    }
    books_.clear();
    for (const proto::BookHeld& b : o->books) books_[b.journey] = b.open;
    ++book_rev_;
    // Whom the Tarnished met, likewise: the file's own first, then those met while it opened.
    sightings_of(journey_);
    std::vector<proto::SightingRow> met = o->sightings;
    for (const proto::SightingRow& s : sightings_) {
      const auto same = [&](const proto::SightingRow& r) { return r.same(s); };
      if (std::none_of(o->sightings.begin(), o->sightings.end(), same)) {
        if (met.size() < proto::kMaxSightings) met.push_back(s);
      } else {
        std::erase_if(unsent_sightings_, same);
      }
    }
    sightings_ = std::move(met);
    if (o->restored_backup) {
      e.notices.push_back(StoreNotice{ToastClass::Degraded, proto::ToastLevel::Warning, std::string(kBackupRestored)});
    }
    if (o->started_anew) {
      e.notices.push_back(StoreNotice{ToastClass::Degraded, proto::ToastLevel::Warning, std::string(kMemoryAnew)});
    }
    if (o->low_disk) {
      e.notices.push_back(StoreNotice{ToastClass::Degraded, proto::ToastLevel::Warning, std::string(kLowDisk)});
    }
    e.ready = waiting_open_;
    waiting_open_ = false;
    if (o->rollback.kind == db::Rollback::Kind::Choice) {
      mode_ = Mode::Choice;
      choice_ = o->rollback.summary;
      return e;
    }
    choice_.reset();
    e.recent_lines = o->recent_lines;
    // The journey's facts, refolded before any write goes out (WHY§689).
    fold_seq_ = ++seq_;
    queued_.push_back(proto::DbRequest{fold_seq_, db::EventsForFold{journey_}});
    urgent_ = true;
    return e;
  }
  if (r.seq == fold_seq_) {
    fold_seq_ = 0;
    facts_.clear();
    ++facts_rev_;
    if (const auto* f = std::get_if<db::FoldEvents>(&r.result)) {
      for (proto::PersonaFacts& p : fold_all(f->events)) facts_[p.persona] = std::move(p);
    }
    if (facts_stale_) {
      db::PutFacts put;
      put.journey = journey_;
      for (const auto& [id, f] : facts_) put.personas.push_back(f);
      send(std::move(put), false);
      facts_stale_ = false;
    }
    mode_ = Mode::Open;
    lift();
    take_frame();
    take_reached();
    take_sightings();
    if (auto noted = std::exchange(unsent_book_, std::nullopt)) note_book(noted->journey, std::move(noted->open), noted->pt);
    return e;
  }
  if (const auto j = job_seqs_.find(r.seq); j != job_seqs_.end()) {
    if (const auto* saved = std::get_if<db::JobSaved>(&r.result)) {
      if (const auto it = jobs_.find(j->second); it != jobs_.end()) {
        it->second.id = saved->id;
        // What came while the first save was on its way: the job up to it.
        if (const auto m = merge_after_.find(j->second);
            m != merge_after_.end() && it->second.state == proto::JobState::Queued) {
          proto::MemoryJob more = it->second;
          more.upto_event_id = std::max(more.upto_event_id.value_or(0), m->second);
          merge_after_.erase(m);
          job_seqs_.erase(j);
          save_job(more);
          return e;
        }
      }
    }
    job_seqs_.erase(j);
    return e;
  }
  if (r.seq == lived_seq_ && lived_seq_ != 0) {
    lived_seq_ = 0;
    if (const auto* in = std::get_if<db::LivedInputResult>(&r.result)) {
      e.lived_input = *in;
      e.lived_persona = lived_persona_;
    }
    return e;
  }
  if (r.seq == input_seq_) {
    input_seq_ = 0;
    if (const auto* in = std::get_if<db::JobInputResult>(&r.result)) e.job_input = *in;
    return e;
  }
  if (const auto b = bundle_seqs_.find(r.seq); b != bundle_seqs_.end()) {
    const std::string persona = b->second;
    bundle_seqs_.erase(b);
    if (const auto* res = std::get_if<db::BundleResult>(&r.result)) {
      MemoryBundle m;
      if (res->journal) m.journal = journal_of(*res->journal);
      m.memories = memories_of(res->memories);
      m.prev_tail = res->prev_tail;
      m.pending = res->pending_count;
      m.lived = res->lived;
      m.gear = gear_seen(res->prev_shown);
      m.settled = settled_of(res->prev_shown);
      m.told = told_marks(res->prev_shown);
      ask_for_numbers(persona, m);
      bundles_[persona] = std::move(m);
      on_the_way_.erase(persona);
    }
    return e;
  }
  return e;  // a write's Done, or its fault: the store counts it (MEM §8.6)
}

std::optional<std::uint32_t> StorePath::line_mark(std::uint32_t line) const {
  if (!key_ || mode_ != Mode::Open) return std::nullopt;
  std::array<std::uint8_t, 9> who{};
  for (std::size_t i = 0; i < 8; ++i) who[i] = static_cast<std::uint8_t>(key_->steamid64 >> (8 * i));
  who[8] = key_->slot;
  proto::Blake3 k = proto::Blake3::derive_key("eldennet told line v1");
  k.update(std::as_bytes(std::span<const std::uint8_t>(who)));
  k.update(key_->fp8);
  k.update(key_->name_hash);
  proto::Blake3 h = proto::Blake3::keyed(k.finish());
  std::array<std::uint8_t, 4> number{};
  for (std::size_t i = 0; i < 4; ++i) number[i] = static_cast<std::uint8_t>(line >> (8 * i));
  h.update(std::as_bytes(std::span<const std::uint8_t>(number)));
  const proto::Blake3::Digest d = h.finish();
  return std::uint32_t{d[0]} | std::uint32_t{d[1]} << 8 | std::uint32_t{d[2]} << 16 | std::uint32_t{d[3]} << 24;
}

void StorePath::want_bundle(const std::string& persona) {
  if (persona.empty() || mode_ != Mode::Open) return;  // before the file is open, the conversation's start asks
  for (const auto& [seq, p] : bundle_seqs_) {
    if (p == persona) return;  // one in flight already
  }
  const std::uint64_t seq = ++seq_;
  bundle_seqs_[seq] = persona;
  queued_.push_back(proto::DbRequest{seq, db::Bundle{journey_, persona}});
}

std::vector<proto::MemoryJob> StorePath::runnable() const {
  std::vector<proto::MemoryJob> out;
  for (const auto& [p, j] : jobs_) {
    if (j.state == proto::JobState::Queued && j.id != 0) out.push_back(j);
  }
  std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.created_pt < b.created_pt; });
  return out;
}

void StorePath::want_job_input(proto::RowId job) {
  if (mode_ != Mode::Open || input_seq_ != 0) return;
  input_seq_ = ++seq_;
  queued_.push_back(proto::DbRequest{input_seq_, db::JobInput{job}});
  urgent_ = true;
}

void StorePath::save_job(const proto::MemoryJob& job) {
  if (mode_ != Mode::Open) return;
  jobs_[job.persona] = job;
  const std::uint64_t seq = ++seq_;
  job_seqs_[seq] = job.persona;
  queued_.push_back(proto::DbRequest{seq, db::UpsertJob{job}});
  urgent_ = true;
  // A run that ended with a newer conversation waiting: that conversation's job now (MEM §3.1).
  if (job.state != proto::JobState::Running) {
    if (const auto m = merge_after_.find(job.persona); m != merge_after_.end()) {
      proto::MemoryJob next = job;
      if (job.state == proto::JobState::Done) {
        next.id = 0;
        next.from_event_id = job.upto_event_id;
      }
      next.upto_event_id = m->second;
      next.state = proto::JobState::Queued;
      next.attempts = 0;
      merge_after_.erase(m);
      save_job(next);
    }
  }
}

void StorePath::commit_journal(db::CommitJournal c) {
  if (mode_ != Mode::Open) return;
  const std::string persona = c.version.persona;
  if (!c.facts.empty()) ++facts_rev_;
  for (const proto::FactRow& f : c.facts) {  // the verified facts, in RAM too
    proto::PersonaFacts& pf = facts_[persona];
    pf.persona = persona;
    std::erase_if(pf.facts, [&](const proto::FactRow& r) { return r.key == f.key; });
    pf.facts.push_back(f);
    std::sort(pf.facts.begin(), pf.facts.end(), [](const auto& a, const auto& b) { return a.key < b.key; });
  }
  if (const auto h = by_hand_.find(persona); h != by_hand_.end() && c.version.upto_event_id >= h->second.upto) {
    by_hand_.erase(h);
  }
  send(std::move(c), false);
  news_.erase(persona);
  if (auto it = jobs_.find(persona); it != jobs_.end()) {
    it->second.state = proto::JobState::Done;
    proto::MemoryJob done = it->second;
    jobs_.erase(it);
    if (merge_after_.contains(persona)) save_job(done);  // the waiting conversation's job, from this one's upto
  }
  read_anew(persona);
}

ByHand StorePath::by_hand(std::string_view persona) const {
  const auto it = by_hand_.find(persona);
  return it != by_hand_.end() ? it->second : ByHand{};
}

void StorePath::want_lived_input(const std::string& persona) {
  if (mode_ != Mode::Open || lived_seq_ != 0) return;
  lived_seq_ = ++seq_;
  lived_persona_ = persona;
  queued_.push_back(proto::DbRequest{lived_seq_, db::LivedInput{journey_, persona}});
  urgent_ = true;
}

void StorePath::commit_lived(db::CommitLived c) {
  if (mode_ != Mode::Open) return;
  const std::string persona = c.version.persona;
  send(std::move(c), false);
  read_anew(persona);
}

std::vector<std::pair<std::string, std::string>> StorePath::job_news(std::string_view persona) const {
  const auto it = news_.find(persona);
  return it != news_.end() ? it->second : std::vector<std::pair<std::string, std::string>>{};
}

const MemoryBundle* StorePath::bundle(std::string_view persona) const {
  const auto it = bundles_.find(persona);
  return it != bundles_.end() ? &it->second : nullptr;
}

void StorePath::ask_for_numbers(const std::string& persona, const MemoryBundle& m) {
  if (search_model_.empty() ||
      std::ranges::all_of(m.memories, [&](const Memory& x) { return x.model == search_model_; })) {
    unnumbered_.erase(persona);
    return;
  }
  Unnumbered& u = unnumbered_[persona];
  if (u.asked < kNumbersAsked) u.at = now_ + (kNumbersMs << u.asked++);
}

void StorePath::set_search_model(std::string model) {
  if (model == search_model_) return;
  search_model_ = std::move(model);
  unnumbered_.clear();
  for (const auto& [persona, m] : bundles_) ask_for_numbers(persona, m);
}

void StorePath::read_anew(const std::string& persona) {
  // One still on its way was asked for before what was just written: it is let go, or it would stand for the new one.
  std::erase_if(bundle_seqs_, [&](const auto& kv) { return kv.second == persona; });
  if (const auto b = bundles_.find(persona); b != bundles_.end()) {
    on_the_way_.insert_or_assign(persona, std::move(b->second.memories));
    bundles_.erase(b);
  }
  unnumbered_.erase(persona);
  want_bundle(persona);
}

void StorePath::tick(Mono now) {
  now_ = now;
  for (auto& [persona, u] : unnumbered_) {
    if (!u.at || now < *u.at) continue;
    u.at.reset();
    want_bundle(persona);
  }
  if (!retry_at_ || now < *retry_at_ || (!key_ && !browse_) || mode_ != Mode::Opening) return;
  retry_at_.reset();
  open_seq_ = ++seq_;
  if (browse_) {
    queued_.push_back(proto::DbRequest{open_seq_, *browse_});
  } else {
    queued_.push_back(proto::DbRequest{open_seq_, db::Open{*key_, open_pt_, open_journey_, account_why_}});
  }
  urgent_ = true;
}

std::optional<proto::RowId> StorePath::conversation_row(proto::ConvId conv) const {
  const auto it = convs_.find(conv);
  if (it == convs_.end()) return std::nullopt;
  return it->second;
}

void StorePath::send(proto::DbRequest::Op op, bool speech) {
  queued_.push_back(proto::DbRequest{++seq_, std::move(op)});
  urgent_ = urgent_ || speech;
}

void StorePath::add(Op op) {
  if (mode_ == Mode::Open) {
    emit(op);
    return;
  }
  if (mode_ != Mode::Opening && mode_ != Mode::Choice) return;  // memory off: the RAM log alone
  // Held until the file is ready (MEM §9.1): a later page joins its held reply, and the ring drops the oldest
  // non-speech write when full.
  if (op.kind == Op::Kind::Page) {
    for (auto it = held_.rbegin(); it != held_.rend(); ++it) {
      if (it->kind == Op::Kind::Event && it->conv == op.conv && it->reply == op.reply && it->event.kind == "NpcSaid") {
        it->event.text = it->event.text.value_or("") + " " + op.text;
        json p = json::parse(it->event.payload, nullptr, false);
        if (p.is_object() && p["pages"].is_array()) {
          p["pages"].push_back(json{{"end", sql_length(*it->event.text)}, {"pt", op.pt}});
          it->event.payload = p.dump();
        }
        it->event.t_play_end_ms = op.pt;
        return;
      }
    }
  }
  if (held_.size() >= kHeldCap) {
    auto victim = std::find_if(held_.begin(), held_.end(), [](const Op& o) { return !o.speech; });
    if (victim == held_.end()) victim = held_.begin();
    held_.erase(victim);
    ++dropped_;
  }
  held_.push_back(std::move(op));
}

void StorePath::lift() {
  std::vector<Op> held = std::move(held_);
  held_.clear();
  for (Op& op : held) emit(op);
}

// A write goes out: its ids from the file's counters, an event's fold into the facts it moves.
void StorePath::emit(Op& op) {
  switch (op.kind) {
    case Op::Kind::ConvOpen: {
      op.row.id = next_conv_++;
      convs_[op.conv] = op.row.id;
      send(db::ConvOpen{op.row}, true);
      return;
    }
    case Op::Kind::ConvClose: {
      const auto row = conversation_row(op.conv);
      if (!row) return;
      op.row.id = *row;
      const proto::Pt ended = op.row.ended_pt.value_or(op.pt);
      send(db::ConvClose{op.row}, true);
      // Who overheard enough of it has a memory of it to write (MEM §3.1), up to its last event.
      if (const auto it = overheard_.find(op.conv); it != overheard_.end()) {
        const std::map<std::string, int> heard = std::move(it->second);
        overheard_.erase(it);
        for (const auto& [who, lines] : heard) {
          if (lines >= kOverheardLines) side_job(who, proto::JobCause::Witness, next_event_ - 1, ended);
        }
      }
      return;
    }
    case Op::Kind::Page: {
      const auto it = replies_.find({op.conv, op.reply});
      if (it == replies_.end()) return;
      send(db::AppendPage{it->second, op.text, op.pt}, true);
      return;
    }
    case Op::Kind::Job: {
      // MEM §3.1: up to this conversation's end, the last event this file has been given.
      const proto::EventId upto = next_event_ - 1;
      auto it = jobs_.find(op.persona);
      // The run in flight takes it once it ends; so does a job whose first save is not answered yet, which has no id to
      // be saved under again.
      if (it != jobs_.end() && (it->second.state == proto::JobState::Running || it->second.id == 0)) {
        merge_after_[op.persona] = upto;
        return;
      }
      proto::MemoryJob job;
      if (it != jobs_.end()) {
        job = it->second;  // queued, deferred or parked: extended, its attempts reset
      } else {
        job.journey = journey_;
        job.persona = op.persona;
        job.kind = proto::JobKind::Journal;
        job.cause = proto::JobCause::Conversation;
        job.created_pt = op.pt;
      }
      job.upto_event_id = upto;
      if (const auto row = conversation_row(op.conv)) job.conv_id = *row;
      job.state = proto::JobState::Queued;
      job.attempts = 0;
      jobs_[op.persona] = job;
      save_job(job);
      return;
    }
    case Op::Kind::Event:
      break;
  }
  proto::StoredEvent& ev = op.event;
  ev.id = next_event_++;
  if (op.conv != 0) {
    if (const auto row = conversation_row(op.conv)) ev.conv_id = *row;
  }
  if (ev.kind == "NpcSaid" && op.conv != 0) replies_[{op.conv, op.reply}] = ev.id;
  // A later journey (NG+) starts a new partition of facts (MEM §9.4); the store starts its epoch.
  const bool next_journey = ev.kind == "JourneyChanged" && ev.journey > journey_;
  if (next_journey) {
    journey_ = ev.journey;
    facts_.clear();
    ++facts_rev_;
    bundles_.clear();
    on_the_way_.clear();
    unnumbered_.clear();
    bundle_seqs_.clear();  // nor one of the last journey's still on its way
    // The last journey's waiting memories stay with it, in the file (MEM §9.4: the new one's jobs start empty).
    jobs_.clear();
    job_seqs_.clear();
    news_.clear();
    by_hand_.clear();
    merge_after_.clear();
    exchanges_.clear();
    side_job_pt_.clear();
    first_frame_.reset();  // speaking up's inputs are the journey's own
    overheard_.clear();
    forgotten_.clear();
    reached_.clear();  // and so is O207's latch
    unsent_reached_.clear();
    reached_journey_ = journey_;
    sightings_of(0);  // whom the Tarnished met, likewise: noted again while they stand there
    sightings_of(journey_);
  }
  db::Append a;
  // Each persona's facts the event moved, as rows; a key the fold cleared goes as a row with no value, which the store
  // deletes (away_pt, MEM §2.2).
  const auto put = [&](const proto::PersonaFacts& f, const std::vector<std::string>& keys) {
    if (keys.empty()) return;
    ++facts_rev_;
    proto::PersonaFacts delta;
    delta.persona = f.persona;
    for (const std::string& k : keys) {
      if (const proto::FactRow* row = find_fact(f, k)) {
        delta.facts.push_back(*row);
      } else {
        delta.facts.push_back(proto::FactRow{k, std::string(), ev.id, ev.t_play_ms});
      }
    }
    a.facts.push_back(std::move(delta));
  };
  std::vector<std::string> witnesses;  // who has a memory of its own to write of this sight (MEM §3.1)
  for (const auto& [persona, how] : augur::perceivers(ev, augur::VisCtx{ev.journey})) {
    if (ev.journey != journey_) continue;
    if (starts_job(ev, how)) witnesses.push_back(persona);
    if (op.conv != 0 && how == proto::How::Overheard && ev.kind == "PlayerSaid") ++overheard_[op.conv][persona];
    proto::PersonaFacts& f = facts_[persona];
    f.persona = persona;
    put(f, fold_fact(f, ev, how));
  }
  if (const auto named = named_persona(ev); named && ev.journey == journey_) {
    proto::PersonaFacts& f = facts_[*named];
    f.persona = *named;
    put(f, fold_named(f, ev));
  }
  // A line between two NPCs, no conversation of the Tarnished's: a talk they may remember.
  const bool between = ev.kind == "NpcSaid" && op.conv == 0 && ev.journey == journey_;
  const std::string from(between ? persona_of(ev.subject) : std::string_view());
  const std::string to(between ? persona_of(ev.object) : std::string_view());
  const proto::EventId id = ev.id;
  const proto::Pt pt = ev.t_play_ms;
  const bool death = ev.kind == "PersonaDied";
  a.event = std::move(ev);
  send(std::move(a), op.speech);
  if (!from.empty() && !to.empty() && from != to) note_exchange(from, to, id, pt);
  for (const std::string& who : witnesses) side_job(who, proto::JobCause::Witness, id, pt, death);
  if (next_journey) take_frame();  // the core noted the JourneyChanged's frame as it saw it
}

void StorePath::note_exchange(const std::string& from, const std::string& to, proto::EventId ev, proto::Pt pt) {
  Exchange& x = exchanges_[std::minmax(from, to)];
  if (x.first.empty() || pt < x.pt || pt - x.pt > kExchangeGapMs) x = Exchange{pt, from, false};
  x.pt = pt;
  x.answered = x.answered || from != x.first;
  if (!x.answered) return;
  for (const std::string& who : {from, to}) side_job(who, proto::JobCause::Exchange, ev, pt);
}

void StorePath::side_job(const std::string& who, proto::JobCause cause, proto::EventId ev, proto::Pt pt, bool death) {
  if (const auto it = jobs_.find(who); it != jobs_.end()) {
    // The job it has, up to this event, in the state it is in: one put off or parked is not tried again for this. One
    // running is let end, and the event waits above its watermark; a death has the next job at once.
    const bool running = it->second.state == proto::JobState::Running;
    if (running && !death) return;
    if (running || it->second.id == 0) {
      merge_after_[who] = ev;
      return;
    }
    proto::MemoryJob job = it->second;
    job.upto_event_id = ev;
    save_job(job);
    return;
  }
  const auto last = side_job_pt_.find(who);
  if (!death && last != side_job_pt_.end() && pt >= last->second && pt - last->second < kSideJobEveryMs) return;
  side_job_pt_[who] = pt;
  proto::MemoryJob job;
  job.journey = journey_;
  job.persona = who;
  job.kind = proto::JobKind::Journal;
  job.cause = cause;
  job.created_pt = pt;
  job.upto_event_id = ev;
  job.state = proto::JobState::Queued;
  save_job(job);
}

// The stored form of one P event: actors by profile id, its payload, its frozen audience.
proto::StoredEvent StorePath::stored(const augur::Event& ev, const Directory& cast, const KnowledgeView* known) const {
  proto::StoredEvent s;
  s.journey = static_cast<std::uint16_t>(ev.journey + 1);
  s.t_play_ms = static_cast<proto::Pt>(ev.t_play_ms);
  s.kind = std::string(augur::kind_name(ev.kind));
  s.rule = ev.rule ? *ev.rule : std::string();
  s.source = augur::to_string(ev.source);
  s.conf = ev.confidence;
  if (ev.subject) s.subject = actor_key(*ev.subject, cast);
  if (ev.object) s.object = actor_key(*ev.object, cast);
  if (ev.place.place_id) s.place_id = *ev.place.place_id;
  s.region = std::string(ev.place.region.view());
  if (ev.place.block.packed != 0) s.block = ev.place.block.packed;
  s.payload = payload_of(ev, cast, known).dump();
  s.seen = ev.seen;  // the Tarnished's audience (DESIGN §5.4), frozen with the personas'
  augur::freeze_into(s, ev, [&](augur::PersonaId id) -> std::optional<std::string> {
    if (id.index >= cast.size()) return std::nullopt;
    return cast.persona(id.index).id;
  });
  return s;
}

void StorePath::write(const std::vector<augur::Event>& events, const Directory& cast, const KnowledgeView* known,
                      Mono now) {
  now_ = now;
  if (mode_ == Mode::Off || mode_ == Mode::Down) return;
  for (const augur::Event& ev : events) {
    if (ev.event_class != augur::Class::P) continue;
    // Speech is the conversation's, written with its commit (commit()).
    if (std::holds_alternative<augur::PlayerSaid>(ev.kind) || std::holds_alternative<augur::NpcSaid>(ev.kind) ||
        std::holds_alternative<augur::ConversationEnded>(ev.kind)) {
      continue;
    }
    Op op;
    op.event = stored(ev, cast, known);
    add(std::move(op));
  }
  // MEM §4.1's prefetch: a persona that came near has its bundle asked for before the talk key.
  for (const augur::Event& ev : events) {
    if (const auto* a = std::get_if<augur::PersonaApproached>(&ev.kind);
        a != nullptr && a->persona.index < cast.size()) {
      want_bundle(cast.persona(a->persona.index).id);
    }
  }
}

std::string tod_text(proto::Clock c) {
  std::string s(5, ':');
  s[0] = static_cast<char>('0' + c.h / 10 % 10);
  s[1] = static_cast<char>('0' + c.h % 10);
  s[3] = static_cast<char>('0' + c.m / 10 % 10);
  s[4] = static_cast<char>('0' + c.m % 10);
  return s;
}

std::optional<proto::Clock> tod_clock(std::string_view tod) {
  const auto digit = [&](std::size_t i) { return tod[i] >= '0' && tod[i] <= '9'; };
  if (tod.size() != 5 || tod[2] != ':' || !digit(0) || !digit(1) || !digit(3) || !digit(4)) return std::nullopt;
  const int h = (tod[0] - '0') * 10 + (tod[1] - '0');
  const int m = (tod[3] - '0') * 10 + (tod[4] - '0');
  if (h > 23 || m > 59) return std::nullopt;
  return proto::Clock{static_cast<std::uint8_t>(h), static_cast<std::uint8_t>(m)};
}

void StorePath::commit(const Commit& c, const augur::Event* ev, const Directory& cast, const KnowledgeView* known,
                       proto::Pt pt, std::optional<proto::Clock> tod) {
  if (mode_ == Mode::Off || mode_ == Mode::Down) return;
  Op op;
  op.conv = c.conv;
  op.reply = c.reply;
  op.speech = true;
  switch (c.kind) {
    case Commit::Kind::Started: {
      const auto idx = cast.find(c.persona);
      if (!idx) return;
      const Persona& p = cast.persona(*idx);
      op.kind = Op::Kind::ConvOpen;
      op.row.journey = journey_;
      op.row.persona = c.persona;
      op.row.stage = stage_now(cast, known, static_cast<std::uint32_t>(*idx));
      op.row.started_pt = pt;
      op.row.persona_hash = p.hash.empty() ? std::string("-") : p.hash;
      op.row.kb_hash = std::to_string(cast.pack().hash);
      add(std::move(op));
      if (bundle(c.persona) == nullptr) want_bundle(c.persona);
      return;
    }
    case Commit::Kind::NpcPage:
      op.kind = Op::Kind::Page;
      op.text = c.text;
      op.pt = pt;
      add(std::move(op));
      return;
    case Commit::Kind::CutOff:
      return;
    case Commit::Kind::PlayerSaid:
    case Commit::Kind::NpcSaid:
    case Commit::Kind::Ended:
      break;
  }
  if (ev == nullptr) return;
  op.kind = Op::Kind::Event;
  op.event = stored(*ev, cast, known);
  op.event.text = c.kind == Commit::Kind::Ended ? std::nullopt : std::optional<std::string>(c.text);
  if (tod && c.kind != Commit::Kind::Ended) op.event.tod = tod_text(*tod);
  if (c.kind == Commit::Kind::NpcSaid) {
    op.event.t_play_end_ms = op.event.t_play_ms;
    json p = json::parse(op.event.payload, nullptr, false);
    if (p.is_object()) {
      // The first page ends where its text does, as each later page's end is its text's (a trim between the two keeps
      // it whole: MEM §9.6's T1, which the core-level oracle found at 0).
      if (p["pages"].is_array() && !p["pages"].empty()) p["pages"][0]["end"] = sql_length(c.text);
      if (!c.cue.empty()) p["cue"] = c.cue;
      if (!c.keys.empty()) p["keys"] = c.keys;  // the turn's subject keys (O202; MEM §2.3)
      if (!c.scope.empty()) p["scope"] = c.scope;  // an own line's spoken key (spoke_pt)
      op.event.payload = p.dump();
    }
  }
  if (c.kind == Commit::Kind::Ended) {
    const auto idx = cast.find(c.persona);
    json p = json::object();
    p["reason"] = to_string(c.reason);  // the core's own word; the augur event carries Augur's five
    p["player_lines"] = c.player_lines;
    p["committed"] = c.committed;
    p["known"] = c.known ? json::parse(*c.known, nullptr, false) : json(nullptr);
    if (p["known"].is_discarded()) p["known"] = nullptr;
    p["stage"] = idx ? stage_now(cast, known, static_cast<std::uint32_t>(*idx)) : std::string();
    spot_json(*ev, p);
    op.event.payload = p.dump();
  }
  const proto::Pt at = op.event.t_play_ms;
  const bool queues =
      c.kind == Commit::Kind::Ended && c.told && c.player_lines >= db::kJobPlayerLines && c.committed >= db::kJobCommittedLines;
  if (queues && c.known) {  // the news it brought, against world_seen before this end's fold
    const json k = json::parse(*c.known, nullptr, false);
    const auto f = facts_.find(c.persona);
    auto& news = news_[c.persona];
    for (const json& pair : k.is_array() ? k : json::array()) {
      if (!pair.is_array() || pair.size() != 2 || !pair[0].is_string() || !pair[1].is_string()) continue;
      const std::string item = pair[0].get<std::string>();
      bool seen = false;
      if (f != facts_.end()) {
        for (const auto& [i, w] : fact_pairs(f->second, fact::kWorldSeen)) seen = seen || i == item;
      }
      const bool listed = std::any_of(news.begin(), news.end(), [&](const auto& n) { return n.first == item; });
      if (!seen && !listed && news.size() < 3) news.emplace_back(item, pair[1].get<std::string>());
    }
  }
  add(std::move(op));
  if (c.kind == Commit::Kind::Ended) {
    Op close;
    close.kind = Op::Kind::ConvClose;
    close.conv = c.conv;
    close.row.ended_pt = at;
    close.row.end_reason = to_string(c.reason);
    close.row.player_lines = c.player_lines;
    close.row.committed_lines = c.committed;
    close.row.shown_context = c.shown_context.empty() ? std::string("[]") : c.shown_context;
    close.speech = true;
    add(std::move(close));
    // The next conversation's tail is this one's: the bundle again, after the close (T9 answers in order).
    read_anew(c.persona);
    // MEM §3.1: a conversation in which a line of the Tarnished's was answered, one that is more than a greeting, queues
    // the persona's job.
    if (queues) {
      Op job;
      job.kind = Op::Kind::Job;
      job.conv = c.conv;
      job.persona = c.persona;
      job.pt = at;
      add(std::move(job));
    }
  }
}

void StorePath::pump(Mono now, std::vector<proto::DbRequest>& out) {
  now_ = now;
  if (browse_) {  // the store refuses a write to a file it reads; none is sent it
    std::erase_if(queued_, [](const proto::DbRequest& r) {
      return !std::holds_alternative<db::Browse>(r.op) && !std::holds_alternative<db::Close>(r.op) &&
             !std::holds_alternative<db::EventsForFold>(r.op) && !std::holds_alternative<db::Bundle>(r.op);
    });
  }
  if (queued_.empty()) return;
  if (!urgent_ && now < last_flush_ + kCoalesceMs) return;
  for (proto::DbRequest& r : queued_) out.push_back(std::move(r));
  queued_.clear();
  urgent_ = false;
  last_flush_ = now;
}

}  // namespace en::core
