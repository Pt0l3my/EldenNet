// The profile editor's glue in the DLL (dll.hpp; S7.2.b; NPC §4.7): the Characters pages' facts from the loaded content
// and the player's own layer files, and the editor's commands made on T6: a check by en-core's own load
// (profile.hpp's check_layer), a save written by T11 (logger.cpp: beside the file and renamed over it, the previous
// kept as <file>.bak) and answered when it is written, a reset and a restore likewise, and a draft asked of en-llm's
// handle on the draft slot (ai.cpp) and answered when it ends. After a write, the content is loaded again once no
// conversation is open, so the next line takes the player's notes (NPC §4.7's "Effect").
//
// - **One validating entry point** (GraceUI's invariant 3): the space has checked each command's shape; here the text
// is
//   checked as the load checks it, and nothing is written that the load would refuse.
// - **Privacy** (NPC §4.7, PV4): the log names the target, the revision, the size and the outcome's codes, never the
//   player's text, their notes or the model's draft.
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "dll.hpp"
#include "en/core/content_view.hpp"
#include "en/core/own_list.hpp"
#include "en/core/profile.hpp"
#include "en/core/speech_content.hpp"
#include "en/core/speech_lint.hpp"
#include "en/overlay/devkit.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/types_facts.hpp"

namespace eldennet {

using en::shell::Line;
using en::shell::LogLevel;
namespace ov = en::overlay;
namespace ec = en::core;

namespace {

constexpr std::string_view kPersonaKey = "persona.";
constexpr std::string_view kCharacterKey = "character.";  // a character profile's (NPC §4.5)
constexpr std::string_view kOwnKey = "mine.";  // a character of the player's own, or somebody met who has none yet
constexpr std::string_view kCardKey = "card.";            // an archetype card's, on NPC types: its row's own key there

struct PendingWrite {
  ov::ProfileRequest request;
  std::string path;      // the layer's, relative to the overrides folder
  std::string text;      // what was written (Write), for the files kept
  bool remove = false;   // a reset
  bool restore = false;  // a restore's first step: the .bak read
};

struct PendingDraft {
  ov::ProfileRequest request;
  en::proto::RequestId id = 0;
  ec::DraftInput input;
};

// What the check of one of the player's files found, kept while no file changes: a check is a whole load, and the rows
// are worked out again whenever somebody is met.
struct LayerRead {
  std::uint32_t rev = 0, warnings = 0;
  bool newer = false, refused = false, layer = false;
  std::string base_hash;
  nlohmann::json fields = nlohmann::json::object();
};

// T6's own, made at the first content load and never destroyed (R14).
struct ProfilesState {
  std::vector<ec::ContentFile> files;  // the shipped pack's, then the overrides folder's, as loaded (writes applied)
  ec::Realm realm = ec::Realm::Game;
  std::optional<ec::Lexicon> lexicon;  // the pack's, for a draft's safety check
  ov::CharacterFacts facts;
  std::vector<ec::MetPerson> met;        // the journey's people, as last looked at (kMetEveryMs)
  std::uint64_t met_at = 0;
  std::vector<ec::Knowledge::LandTurn> turns;  // the turns of the land, and which this journey has seen (as `met`)
  std::vector<ec::OwnListed> own;        // the player's own characters and whom one may be written for, by the rows
  std::map<std::string, LayerRead> reads;  // by path, while no file changes
  std::optional<std::map<std::string, ec::LayerCheck>> checks;  // one load's answer for all of them
  ov::TypeFacts types;                   // NPC types', worked out again when either of the next two moves on
  ec::AllowTable types_allow;            // the player's [allow] they were worked out from
  std::uint64_t types_revision = 0;      // and the characters' revision; 0: not yet
  bool rows_dirty = true;                // the files or the content changed: the rows are worked out again
  bool reload = false;                   // a write was made: load the content again once no conversation is open
  std::uint64_t written_at = 0;          // when the last write was taken into `files`
  std::optional<ec::LastLoaded> last;    // the versions of the player's own files in use (content_again.hpp)
  std::uint64_t next_token = 1;
  std::map<std::uint64_t, PendingWrite> writes;
  std::optional<PendingDraft> draft;
  int drafts = 0;                        // this session's
  en::proto::RequestId next_draft = kDraftRequests;
  // The values each draft proposed this session, by row: a save that takes one marks the layer `assisted` (PL12).
  std::map<std::string, std::vector<nlohmann::json>, std::less<>> proposed;
  bool gate_open = false;
};
constinit ProfilesState* g_profiles = nullptr;
constexpr std::uint64_t kMetEveryMs = 1000;

// The profile a row's key names: a persona's, a character's, a card's or the Tarnished's; an empty id: none of them.
ec::LayerTarget profile_of(std::string_view key) {
  if (key.rfind(kPersonaKey, 0) == 0) return {std::string(key.substr(kPersonaKey.size())), ec::LayerOf::Persona};
  if (key.rfind(kCharacterKey, 0) == 0) return {std::string(key.substr(kCharacterKey.size())), ec::LayerOf::Character};
  if (key.rfind(kOwnKey, 0) == 0) return {std::string(key.substr(kOwnKey.size())), ec::LayerOf::Own};
  if (key.rfind(kCardKey, 0) == 0) return {std::string(key.substr(kCardKey.size())), ec::LayerOf::Card};
  if (key == ec::kTarnishedId) return {std::string(key), ec::LayerOf::Tarnished};
  return {};
}

ec::LayerOf kind_of(const ec::Persona& p) { return p.character ? ec::LayerOf::Character : ec::LayerOf::Persona; }

const ec::OwnListed* listed(const ProfilesState& st, std::string_view id) {
  const auto it = std::find_if(st.own.begin(), st.own.end(), [&](const ec::OwnListed& o) { return o.id == id; });
  return it == st.own.end() ? nullptr : &*it;
}

// The loaded profile a layer stands over: its shipped record's hash, or nothing while it is not loaded. A character of
// the player's own stands over none: an empty one, while the page lists it. So does the Tarnished's bio, always.
std::optional<std::string> shipped_hash(const ProfilesState& st, const ec::Core& core, const ec::LayerTarget& t) {
  if (t.of == ec::LayerOf::Tarnished) return std::string();
  if (t.of == ec::LayerOf::Own) return listed(st, t.id) != nullptr ? std::optional<std::string>("") : std::nullopt;
  if (t.of == ec::LayerOf::Card) {
    const ec::CardSet& set = core.identity().cards();
    const auto at = set.index(t.id);
    if (!at || !set.cards[*at].may_speak()) return std::nullopt;
    return ec::record_hash(set.cards[*at]);
  }
  const ec::Persona* p = core.directory().pack().persona(t.id);
  if (p == nullptr || kind_of(*p) != t.of) return std::nullopt;  // the id is the other kind's
  return p->hash;
}

const ec::ContentFile* file_at(const ProfilesState& st, std::string_view path) {
  const ec::ContentFile* found = nullptr;
  for (const ec::ContentFile& f : st.files) {
    if (f.path == path) found = &f;  // the last of a path wins, as the load takes it
  }
  return found;
}

void put_file(ProfilesState& st, const std::string& path, const std::string* text) {
  std::erase_if(st.files, [&](const ec::ContentFile& f) {
    return f.path == path && f.origin == ec::ContentOrigin::Override;
  });
  if (text != nullptr) st.files.push_back(ec::ContentFile{path, *text, ec::ContentOrigin::Override});
  st.reads.clear();
  st.checks.reset();
  st.rows_dirty = true;
}

std::vector<ov::ProfileMessage> messages_of(const std::vector<ec::LayerFinding>& findings) {
  std::vector<ov::ProfileMessage> out;
  for (const ec::LayerFinding& f : findings) out.push_back(ov::ProfileMessage{f.field, f.item, f.error, ec::words(f)});
  return out;
}

// The words a register's or a news field's value takes on the pages are en-overlay's: here only the ids.
std::string string_at(const nlohmann::json& j, std::initializer_list<const char*> path) {
  const nlohmann::json* v = &j;
  for (const char* k : path) {
    if (!v->is_object() || !v->contains(k)) return {};
    v = &(*v)[k];
  }
  return v->is_string() ? v->get<std::string>() : std::string();
}

LayerRead read_file(ProfilesState& st, const ec::ContentFile& f) {
  LayerRead r;
  std::vector<ec::LayerFinding> read;
  const auto layer = ec::read_layer(f, read);
  r.rev = ec::layer_rev(f.text);
  r.newer = std::any_of(read.begin(), read.end(),
                        [](const ec::LayerFinding& x) { return x.problem == ec::LayerProblem::NewerSchema; });
  if (!layer) {
    r.refused = !r.newer;
    return r;
  }
  r.fields = layer->fields;
  r.base_hash = layer->base_hash;
  // The same load the core runs, for its warnings, and for an error the speech parts find (a template mark).
  if (!st.checks) st.checks = ec::check_layers(st.files);
  const ec::LayerCheck& c = (*st.checks)[f.path];
  r.refused = !c.ok();
  r.layer = c.ok();
  r.warnings = static_cast<std::uint32_t>(
      std::count_if(c.findings.begin(), c.findings.end(), [](const ec::LayerFinding& x) { return !x.error; }));
  return r;
}

// The row's part from the player's own layer file, as it stands.
void own_layer(ov::ProfileRow& r, ProfilesState& st, const ec::LayerTarget& t, std::string_view hash) {
  const std::string path = ec::layer_path(t.id, t.of);
  const ec::ContentFile* f = file_at(st, path);
  if (f == nullptr) return;
  auto it = st.reads.find(path);
  if (it == st.reads.end()) it = st.reads.emplace(path, read_file(st, *f)).first;
  const LayerRead& read = it->second;
  r.rev = read.rev;
  r.newer = read.newer;
  r.refused = read.refused;
  r.layer = read.layer;
  r.warnings = read.warnings;
  r.fields = read.fields;
  r.updated = !read.base_hash.empty() && read.base_hash != hash;
}

// A record's subjects, as written.
std::vector<std::string> subjects_of(const nlohmann::json& record) {
  std::vector<std::string> out;
  if (const auto it = record.find("subjects"); it != record.end() && it->is_array()) {
    for (const auto& s : *it) {
      if (s.is_string()) out.push_back(s.get<std::string>());
    }
  }
  return out;
}

// The kinds that have lines, for Characters › NPC types' notes: each archetype card as shipped, with the player's
// layer.
std::vector<ov::ProfileRow> card_rows(ProfilesState& st, const ec::Core& core) {
  std::vector<ov::ProfileRow> rows;
  for (const ec::Card& c : core.identity().cards().cards) {
    if (!c.may_speak()) continue;
    const nlohmann::json& shipped = c.shipped_record();
    ov::ProfileRow r;
    r.card = true;
    r.key = std::string(kCardKey) + c.id;
    r.name = c.label_fallback;
    r.register_id = string_at(shipped, {"register"});
    r.bark_words_max = shipped.value("bark_words_max", 10);
    r.subjects = subjects_of(shipped);
    own_layer(r, st, {c.id, ec::LayerOf::Card}, ec::record_hash(c));
    rows.push_back(std::move(r));
  }
  return rows;
}

// The player's own characters, and somebody met whom one may be written for (own_list.hpp), by the game's own name for
// them where it is known, else by the player's words.
void own_rows(ProfilesState& st, const ec::Core& core, std::vector<ov::ProfileRow>& rows) {
  st.met = core.met();  // as the content loaded now binds them
  st.turns = core.knowledge().land_turns(core.flags());
  st.own = ec::own_list(st.files, st.met, core.directory());
  for (const ec::OwnListed& o : st.own) {
    ov::ProfileRow r;
    r.own = true;
    r.key = std::string(kOwnKey) + o.id;
    r.again = o.again;
    own_layer(r, st, {o.id, ec::LayerOf::Own}, {});
    r.name = o.name;
    if (const auto i = core.directory().find(o.id); r.name.empty() && i) r.name = core.shown_name(*i);
    if (r.name.empty()) r.name = string_at(r.fields, {"brief"});
    if (r.name.empty()) r.name = "Someone you have met";
    r.summary = string_at(r.fields, {"summary"});
    r.subjects = subjects_of(r.fields);
    r.register_id = string_at(r.fields, {"register"});
    r.turns = en::shell::turns_for(st.turns, r.fields);
    rows.push_back(std::move(r));
  }
}

// The rows of Named NPCs: the Tarnished's own bio, then every persona and character of the loaded content that the
// realm voices (a test one only in the tests' realm), by its first-meeting name, with its first-meeting fields and the
// player's own layer file as it stands.
void work_out_rows(ProfilesState& st, const ec::Core& core) {
  std::vector<ov::ProfileRow> rows;
  const ec::ContentPack& pack = core.directory().pack();
  for (const ec::Persona& p : pack.personas) {
    if (p.character && p.character->own) continue;  // from the player's files, below
    const ec::PersonaRow* index = pack.row(p.id);
    if (index != nullptr && index->test_only && st.realm != ec::Realm::Eval) continue;
    ov::ProfileRow r;
    r.key = std::string(p.character ? kCharacterKey : kPersonaKey) + p.id;
    r.name = p.display_name_fallback;
    if (const auto i = core.directory().find(p.id)) r.also = core.other_names(*i, r.name);
    r.title = p.title;
    r.what_they_are = string_at(p.record, {"public", "what_they_are"});
    r.role = string_at(p.record, {"public", "role"});
    r.summary = string_at(p.record, {"public", "summary"});
    r.subjects = subjects_of(p.record);
    r.register_id = string_at(p.record, {"register"});
    r.news = string_at(p.record, {"awareness", "news"});
    r.boss = index != nullptr && index->boss;  // the "Boss" tag (D67); the name stays the first-meeting one (SP3)
    if (index != nullptr) {
      std::vector<ov::DevkitBody> bodies;
      for (const ec::NpcParamRow& body : index->npc_params) {
        bodies.push_back({body.param, body.verified && body.from_stage.empty() && body.reveal_stage.empty()});
      }
      r.models = ov::devkit_models_of(bodies);
    }
    own_layer(r, st, {p.id, kind_of(p)}, p.hash);
    rows.push_back(std::move(r));
  }
  own_rows(st, core, rows);
  std::stable_sort(rows.begin(), rows.end(), [](const ov::ProfileRow& a, const ov::ProfileRow& b) { return a.name < b.name; });
  {  // the player's own bio of the Tarnished, the first row
    ov::ProfileRow r;
    r.tarnished = true;
    r.key = std::string(ec::kTarnishedId);
    r.name = "You, the Tarnished";
    own_layer(r, st, {r.key, ec::LayerOf::Tarnished}, {});
    rows.insert(rows.begin(), std::move(r));
  }
  std::vector<ov::ProfileRow> cards = card_rows(st, core);
  if (rows != st.facts.rows || cards != st.facts.cards) {
    st.facts.rows = std::move(rows);
    st.facts.cards = std::move(cards);
    ++st.facts.revision;
  }
  st.rows_dirty = false;
}

void answer(ov::Space& space, const ov::ProfileRequest& r, ov::ProfileAnswer a, const char* what) {
  // The log: the command, its row, the revision and the outcome's code, never a text (NPC §4.7).
  log(Line("profile").word("what", what).word("target", r.key).num("rev", r.rev)
          .word("result", a.error.empty() ? "ok" : a.error).num("messages", a.messages.size()));
  space.answer_profile(r, a);
}

ov::ProfileAnswer refusal(std::string code, std::string words = {}) {
  ov::ProfileAnswer a;
  a.error = std::move(code);
  a.detail = std::move(words);
  return a;
}

// The candidate layer a check or a save makes of the view's doc: the fields set (null and an empty note leave a field
// to the shipped profile), at revision `rev`, over the shipped record's hash; a character of the player's own, for whom
// they were met as (`seen`). A number that is no whole number is said in `bad`.
ec::PersonaLayer layer_of(const ov::ProfileRequest& r, const ec::LayerTarget& t, const std::string& hash,
                          std::vector<ec::SeenRecord> seen, std::uint32_t rev, bool assisted,
                          std::vector<ov::ProfileMessage>& bad) {
  const bool whole = t.of == ec::LayerOf::Own || t.of == ec::LayerOf::Tarnished;  // over no profile: a field or nothing
  ec::PersonaLayer l;
  l.persona = t.id;
  l.of = t.of;
  l.file = ec::layer_path(t.id, t.of);
  l.rev = rev;
  l.base_hash = hash;
  l.assisted = assisted;
  l.seen = std::move(seen);
  for (const auto& [k, v] : r.doc.items()) {
    if (v.is_null()) continue;
    if (whole && v.is_array() && v.empty()) continue;
    if ((k == "instructions" || whole) && v.is_string()) {
      const std::string text = v.get<std::string>();
      if (text.find_first_not_of(" \t\r\n") != std::string::npos) l.fields[k] = text;
    } else if ((k == "reply_words_max" || k == "bark_words_max") && v.is_number()) {
      const double d = v.get<double>();
      if (std::floor(d) != d || d < -1e9 || d > 1e9) {
        bad.push_back(ov::ProfileMessage{
            k, -1, true, ec::words(ec::LayerFinding{{}, k, -1, true, ec::LayerProblem::OutOfRange, {}})});
      } else {
        l.fields[k] = static_cast<std::int64_t>(d);
      }
    } else {
      l.fields[k] = v;
    }
  }
  return l;
}

bool post(ProfilesState& st, Shell& s, const PendingWrite& w, ProfileWrite::Op op, std::string text) {
  ProfileWrite pw;
  pw.op = op;
  pw.folder = s.paths.data + L"\\overrides";
  pw.rel = w.path;
  pw.text = std::move(text);
  pw.token = st.next_token;
  if (!post_profile_write(pw)) return false;  // C17's eight waiting: busy
  st.writes.emplace(st.next_token++, w);
  return true;
}

void make(Shell& s, ProfilesState& st, const ec::Core& core, ov::Space& space, ov::ProfileRequest r) {
  using K = ov::ProfileRequest::Kind;
  const ec::LayerTarget target = profile_of(r.key);
  const std::optional<std::string> hash = target.id.empty() ? std::nullopt : shipped_hash(st, core, target);
  const char* what = r.kind == K::Check ? "check" : r.kind == K::Save ? "save" : r.kind == K::Reset ? "reset"
                     : r.kind == K::Restore ? "restore" : "draft";
  if (!hash || s.paths.data.empty()) {
    answer(space, r, refusal("not_now", "That profile is not loaded just now."), what);
    return;
  }
  const std::string path = ec::layer_path(target.id, target.of);
  const ec::ContentFile* now = file_at(st, path);
  const std::uint32_t current = now != nullptr ? ec::layer_rev(now->text) : 0;
  if (r.kind == K::Check || r.kind == K::Save) {
    if (r.kind == K::Save && r.rev != current) {
      answer(space, r, refusal("conflict"), what);  // the view says "Changed elsewhere since you opened it."
      return;
    }
    // A draft's proposal taken and saved marks the layer assisted (PL12), and it stays so.
    bool assisted = false;
    if (now != nullptr) {
      std::vector<ec::LayerFinding> ignored;
      if (const auto old = ec::read_layer(*now, ignored)) {
        assisted = old->assisted;
      }
    }
    if (const auto it = st.proposed.find(r.key); it != st.proposed.end()) {
      for (const nlohmann::json& v : it->second) {
        for (const auto& [k, value] : r.doc.items()) assisted = assisted || (!value.is_null() && value == v.value(k, nlohmann::json()));
      }
    }
    std::vector<ov::ProfileMessage> bad;
    const ec::OwnListed* own = target.of == ec::LayerOf::Own ? listed(st, target.id) : nullptr;
    ec::PersonaLayer layer = layer_of(r, target, *hash, own != nullptr ? own->seen : std::vector<ec::SeenRecord>{},
                                      current + 1, assisted, bad);
    const std::string text = ec::layer_text(layer);
    const ec::LayerCheck c = ec::check_layer(st.files, ec::ContentFile{path, text, ec::ContentOrigin::Override});
    std::vector<ov::ProfileMessage> messages = messages_of(c.findings);
    messages.insert(messages.begin(), bad.begin(), bad.end());
    if (r.kind == K::Check) {
      ov::ProfileAnswer a;
      a.messages = std::move(messages);
      answer(space, r, std::move(a), what);
      return;
    }
    if (!c.ok() || !bad.empty()) {
      ov::ProfileAnswer a = refusal("invalid_value");  // the view says "Not saved: see the messages below."
      a.messages = std::move(messages);
      answer(space, r, std::move(a), what);
      return;
    }
    PendingWrite w{r, path, text, false, false};
    if (!post(st, s, w, ProfileWrite::Op::Write, text)) answer(space, r, refusal("busy", "Busy: try again."), what);
    return;
  }
  if (r.kind == K::Reset) {
    if (now == nullptr) {  // gone since the page asked: done already
      answer(space, r, ov::ProfileAnswer{}, what);
      return;
    }
    PendingWrite w{r, path, {}, true, false};
    if (!post(st, s, w, ProfileWrite::Op::Remove, {})) answer(space, r, refusal("busy", "Busy: try again."), what);
    return;
  }
  if (r.kind == K::Restore) {
    PendingWrite w{r, path, {}, false, true};
    if (!post(st, s, w, ProfileWrite::Op::ReadBak, {})) answer(space, r, refusal("busy", "Busy: try again."), what);
    return;
  }
  // A draft (NPC §4.7): one at a time, at most 20 a session, only while the gate allows the network, on the draft slot.
  if (st.draft) {
    answer(space, r, refusal("busy", "A draft is being written: wait for it."), what);
    return;
  }
  if (!st.facts.draft_blocked.empty()) {
    answer(space, r, refusal("not_now", st.facts.draft_blocked), what);
    return;
  }
  ec::DraftInput in;
  in.notes = r.notes;
  in.of = target.of;
  // NPC §4.7's fixed phrases, by what the profile is.
  if (target.of == ec::LayerOf::Card) {
    in.kind_phrase = "a common fighter";
  } else if (target.of == ec::LayerOf::Tarnished) {
    in.kind_phrase = "the writer's own character, as a stranger sees them";
  } else if (const ec::PersonaRow* row = core.directory().pack().row(target.id); row != nullptr && row->boss) {
    in.kind_phrase = "a great foe met in battle";
  }
  if (now != nullptr) {
    std::vector<ec::LayerFinding> ignored;
    if (const auto old = ec::read_layer(*now, ignored)) {
      for (const std::string_view f : ec::draft_fields(in.of)) {
        if (const auto it = old->fields.find(std::string(f)); it != old->fields.end()) in.current[std::string(f)] = *it;
      }
    }
  }
  auto messages = ec::draft_messages(core.directory().pack().others, in);
  if (!messages) {
    log(Line("profile").word("what", "draft").word("target", r.key).word("result", "no_prompt"), LogLevel::Warn);
    answer(space, r, refusal("internal", "No draft: its prompt could not be made."), what);
    return;
  }
  en::proto::ChatRequest chat;
  chat.slot = std::string(en::proto::kDraft);
  chat.purpose = en::proto::Purpose::Reply;  // the player asked: not own-initiative (NPC §4.7)
  chat.messages = std::move(*messages);
  chat.max_tokens = in.of == ec::LayerOf::Own ? ec::kDraftOwnMaxTokens : ec::kDraftMaxTokens;
  chat.json_schema = ec::draft_schema(in.of);
  const en::proto::RequestId rid = st.next_draft++;
  if (!ai_submit(s, en::proto::LlmRequest::chat(rid, std::move(chat)))) {
    answer(space, r, refusal("not_now", "No draft: no model is ready for it."), what);
    return;
  }
  ++st.drafts;
  st.draft = PendingDraft{r, rid, std::move(in)};
  st.rows_dirty = true;  // the documents' draft line follows the count
  log(Line("profile").word("what", "draft").word("target", r.key).word("result", "sent").num("id", rid)
          .num("notes_chars", r.notes.size()).num("drafts", static_cast<std::uint64_t>(st.drafts)));
}

const char* why_words(en::proto::ErrorClass e) {
  using E = en::proto::ErrorClass;
  switch (e) {
    case E::Auth: return "No draft: the provider refused its key.";
    case E::FirstTokenTimeout:
    case E::TotalTimeout: return "No draft: the provider took too long.";
    case E::RateLimited: return "No draft: the provider asks you to wait; try again shortly.";
    case E::GateClosed: return "No draft: EldenNet may not use the network just now.";
    case E::NoHealthyProvider:
    case E::Busy: return "No draft: no model is ready for it.";
    case E::Cancelled: return "The draft was stopped.";
    default: return "No draft: the provider failed.";
  }
}

void draft_ended(ProfilesState& st, ov::Space& space, const en::proto::LlmEvent& e) {
  if (!st.draft || st.draft->id != e.id) return;
  const PendingDraft d = std::move(*st.draft);
  st.draft.reset();
  st.rows_dirty = true;
  const en::proto::ChatResult* chat = e.chat ? &*e.chat : nullptr;
  if (chat == nullptr || !chat->ok()) {
    answer(space, d.request, refusal("not_now", why_words(chat != nullptr ? chat->error : en::proto::ErrorClass::Server)),
           "draft");
    return;
  }
  const ec::Lexicon none;
  const ec::DraftResult got = ec::read_draft(chat->text, d.input, st.lexicon ? *st.lexicon : none);
  ov::ProfileAnswer a;
  a.draft = got.draft;
  // Draft words, for the owner's review. A sentence left out for a name it invented is not marked (NPC §4.7).
  if (got.unreadable) {
    a.notice = "The model's answer could not be read as a draft: try again.";
  } else if (got.discarded) {
    a.notice = "The draft held a word EldenNet never uses, so it was set aside.";
  } else if (got.cut > 0) {
    a.notice = "Part of the draft was cut to fit the fields' lengths.";
  }
  if (!got.draft.empty()) st.proposed[d.request.key].push_back(got.draft);
  log(Line("profile").word("what", "draft").word("target", d.request.key).word("result", "ended")
          .num("fields", got.draft.size()).flag("discarded", got.discarded).flag("unreadable", got.unreadable)
          .num("dropped", got.dropped).num("cut", got.cut));
  space.answer_profile(d.request, a);
}

}  // namespace

FolderRead profiles_standing(const std::vector<ec::ContentFile>& files, std::uint64_t read_at) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, FolderRead::Wait, [&] {
    const ProfilesState* st = g_profiles;
    if (st == nullptr) return FolderRead::New;  // nothing has loaded this session
    if (!st->writes.empty() || st->reload) return FolderRead::Wait;
    if (read_at <= st->written_at) return FolderRead::Older;
    return ec::same_overrides(st->files, files) ? FolderRead::Same : FolderRead::New;
  });
}

void profiles_loaded(Shell& s, const ec::Core& core, std::vector<ec::ContentFile> files, ec::Realm realm,
                     std::optional<ec::LastLoaded> last) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    (void)s;
    if (g_profiles == nullptr) g_profiles = new ProfilesState();
    ProfilesState& st = *g_profiles;
    st.last = last ? std::move(*last) : ec::LastLoaded(files);
    st.files = std::move(files);
    st.reads.clear();
    st.checks.reset();
    st.realm = realm;
    // The pack's lexicon, for a draft's safety check (the pack the core loaded: its others).
    std::string banned;
    std::string safety;
    for (const ec::ContentFile& f : core.directory().pack().others) {
      if (f.path == ec::kBannedPath) banned = f.text;
      if (f.path == ec::kSafetyPath) safety = f.text;
    }
    if (auto lex = ec::parse_lexicon(banned, safety)) st.lexicon = std::move(*lex);
    st.rows_dirty = true;
  });
}

const ov::CharacterFacts* profiles_facts(Shell& s, const ec::Core& core, bool gate_open) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, static_cast<const ov::CharacterFacts*>(nullptr), [&] {
    ProfilesState* st = g_profiles;
    if (st == nullptr) return static_cast<const ov::CharacterFacts*>(nullptr);
    // Whom the Tarnished has met since the last look, and whose names the game has given since.
    if (const std::uint64_t now = since_ms(); now - st->met_at >= kMetEveryMs) {
      st->met_at = now;
      if (std::vector<ec::MetPerson> met = core.met(); met != st->met) {
        st->met = std::move(met);
        st->rows_dirty = true;
      }
      if (core.knowledge().land_turns(core.flags()) != st->turns) st->rows_dirty = true;
    }
    if (st->rows_dirty) work_out_rows(*st, core);
    if (const std::uint32_t words = core.behaviour().replies.words_max; words != st->facts.reply_words) {
      st->facts.reply_words = words;
      ++st->facts.revision;
    }
    // The draft helper's provider, and why it cannot run now (draft words, for the owner's review).
    st->gate_open = gate_open;
    std::string provider = ai_slot_provider(s, en::proto::kDraft);
    std::string blocked;
    if (provider.empty()) {
      blocked = "Drafts need a model: set one up on AI › Models and servers.";
    } else if (ai_paused(s)) {
      blocked = std::string(en::proto::kAiPausedDraft);  // Pause AI (D15): no call leaves
    } else if (!gate_open) {
      blocked = "Drafts wait until EldenNet may use the network.";
    } else if (st->drafts >= ec::kDraftsPerSession) {
      blocked = "This session's 20 drafts are used.";
    }
    if (provider != st->facts.draft_provider || blocked != st->facts.draft_blocked) {
      st->facts.draft_provider = std::move(provider);
      st->facts.draft_blocked = std::move(blocked);
      ++st->facts.revision;
    }
    return static_cast<const ov::CharacterFacts*>(&st->facts);
  });
}

const ov::TypeFacts* types_facts(const ec::Core& core) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, static_cast<const ov::TypeFacts*>(nullptr), [&] {
    ProfilesState* st = g_profiles;
    const ec::TypeTable* table = core.npc_types();
    if (st == nullptr || table == nullptr || st->facts.revision == 0) return static_cast<const ov::TypeFacts*>(nullptr);
    const ec::AllowTable& allow = core.behaviour().allow;
    if (st->types_revision != st->facts.revision || st->types_allow != allow) {
      std::vector<en::shell::NamedSlot> named;
      for (const ov::ProfileRow& r : st->facts.rows) {
        if (r.tarnished || (r.own && !r.layer)) continue;  // EldenNet speaks for neither: there is nothing to allow
        if (ec::LayerTarget t = profile_of(r.key); !t.id.empty()) named.push_back({std::move(t.id), r.name, t.of});
      }
      st->types = en::shell::type_facts(*table, allow, named);
      st->types_allow = allow;
      st->types_revision = st->facts.revision;
    }
    return static_cast<const ov::TypeFacts*>(&st->types);
  });
}

void profiles_request(Shell& s, const ec::Core& core, ov::Space& space, ov::ProfileRequest request) noexcept {
  const bool done = en::proto::ffi_guard(en::proto::Component::DllMain, false, [&] {
    if (g_profiles == nullptr) {
      answer(space, request, refusal("not_now", "Profiles are not loaded yet."), "request");
      return true;
    }
    make(s, *g_profiles, core, space, std::move(request));
    return true;
  });
  if (done) return;
  en::proto::ffi_guard(en::proto::Component::DllMain,
                       [&] { space.answer_profile(request, refusal("internal")); });  // a fault: still answered once
}

void profiles_llm_event(Shell& s, en::proto::LlmEvent event) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    (void)s;
    ov::Space* space = overlay_space();
    if (g_profiles == nullptr || space == nullptr || event.kind != en::proto::EventKind::Ended) return;
    draft_ended(*g_profiles, *space, event);
  });
}

void profiles_tick(Shell& s, ec::Core& core) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    ProfilesState* st = g_profiles;
    ov::Space* space = overlay_space();
    if (st == nullptr) return;
    // T11's writes, each answering its command.
    ProfileWritten done;
    while (take_profile_written(done)) {
      const auto it = st->writes.find(done.token);
      if (it == st->writes.end()) continue;
      PendingWrite w = std::move(it->second);
      st->writes.erase(it);
      const char* what = w.remove ? "reset" : w.restore ? "restore" : "save";
      if (w.restore && done.ok) {
        // The version before the last, checked as the load checks it, then written over the file at the next revision.
        std::vector<ec::LayerFinding> read;
        const ec::ContentFile bak{w.path, done.text, ec::ContentOrigin::Override};
        auto layer = ec::read_layer(bak, read);
        const ec::ContentFile* now = file_at(*st, w.path);
        if (!layer) {
          if (space != nullptr) answer(*space, w.request, refusal("not_now", "The earlier version cannot be read."), what);
          continue;
        }
        layer->rev = (now != nullptr ? ec::layer_rev(now->text) : 0) + 1;
        const std::string text = ec::layer_text(*layer);
        const ec::LayerCheck c = ec::check_layer(st->files, ec::ContentFile{w.path, text, ec::ContentOrigin::Override});
        if (!c.ok()) {
          ov::ProfileAnswer a = refusal("invalid_value", "The earlier version holds a problem, so it was not restored.");
          a.messages = messages_of(c.findings);
          if (space != nullptr) answer(*space, w.request, std::move(a), what);
          continue;
        }
        PendingWrite again{w.request, w.path, text, false, false};
        if (!post(*st, s, again, ProfileWrite::Op::Write, text) && space != nullptr) {
          answer(*space, w.request, refusal("busy", "Busy: try again."), what);
        }
        continue;
      }
      if (!done.ok) {
        const char* words = w.restore ? "There is no earlier version to restore."
                                      : "The file could not be written: check that the overrides folder can be written to.";
        if (space != nullptr) answer(*space, w.request, refusal(w.restore ? "not_now" : "internal", words), what);
        continue;
      }
      put_file(*st, w.path, w.remove ? nullptr : &w.text);
      if (!w.remove) st->last->checked(w.path, w.text);  // as the editor's command checked it
      st->written_at = since_ms();
      st->reload = true;
      log(Line("profile_write").word("what", what).word("target", w.request.key).num("rev", ec::layer_rev(w.text))
              .num("bytes", w.text.size()));
      ov::ProfileAnswer a;
      a.chosen = w.request.key;  // the row the list chooses next: the same row, a layer keeps its persona's key (D218)
      if (space != nullptr) answer(*space, w.request, std::move(a), what);
    }
    // A draft whose page every view has left is cancelled (WHY§377 (4)); its command is answered once all the same.
    if (st->draft && space != nullptr &&
        !space->watching(std::string(ov::kProfilesFamily) + "/" + st->draft->request.key)) {
      ai_cancel(s, st->draft->id);
      const PendingDraft d = std::move(*st->draft);
      st->draft.reset();
      st->rows_dirty = true;
      answer(*space, d.request, refusal("not_now", "The draft was stopped: its page was left."), "draft");
    }
    // The content loaded again with the player's files once no conversation is open: the next line takes them.
    if (st->reload && core.conversation().state() == en::proto::ConvState::Closed) {
      st->reload = false;
      ec::ContentAgain again = st->last->make(st->files, st->realm);
      const bool made = static_cast<bool>(again.parts);
      const std::vector<ec::ContentError> errors =
          made ? std::vector<ec::ContentError>{} : std::move(again.parts.error());
      if (made) core.take_content(std::move(*again.parts));
      ec::record_load(s.content_view, st->files, errors, core, st->realm, since_ms(),
                      en::proto::ReloadLayer::Overrides, again.held);  // Content packs (PAGES §4.6.9)
      log(Line("content_load").word("why", "profile").flag("ok", errors.empty()).num("files", st->files.size())
              .num("errors", errors.size()).num("warnings", core.content_warnings().size()),
          errors.empty() ? LogLevel::Info : LogLevel::Warn);
      st->rows_dirty = true;
    }
  });
}

}  // namespace eldennet
