// The AI pages' engine side (dll.hpp; PAGES §4.6.2; ARCH §11.1, §11.4, §11.5, §11.7): providers.toml, models.toml and
// secrets.toml read on T1; on T6, the configuration en-llm loads from them, the AI pages' facts, the changes and long
// commands of EldenNet's space, and en-llm's handle (T7–T8), made by T6 when a self-test or a model list first needs
// it and never destroyed (R14). T11 writes the files (logger.cpp), secrets.toml with an access list for this user
// alone (ARCH §11.5).
//
// No key leaves en-llm's Secret but into the request's own header (en-llm) and into secrets.toml (T11): never a log
// line, a topic, an answer or a recording. The log lines here are our own words and numbers, with the configuration's
// provider ids and preset names; en-llm's own lines are not taken, since a server's message could reach them.
#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>

#include "dll.hpp"
#include "en/core/conversation.hpp"
#include "en/llm/edit.hpp"
#include "en/llm/selftest.hpp"
#include "en/llm/service.hpp"
#include "en/llm/transport.hpp"
#include "en/proto/base_url.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/report.hpp"

namespace eldennet {

using en::shell::Line;
using en::shell::LogLevel;
namespace llm = en::llm;
namespace ov = en::overlay;

// What T1 read, handed to T6 once (Shell::ai_files).
struct AiFilesRead {
  std::optional<std::string> providers;
  std::optional<std::string> models;
  std::optional<std::string> settings;
  std::optional<llm::Secret> secrets;
  std::shared_ptr<llm::TransportFactory> transport;  // WinHTTP, loaded by T1 by its full path (ARCH §11.1)
};

namespace {

// The jobs AI › Models and servers shows, in its order (the owner's five, 2026-12-24): those "Try every job" tries, and
// Actions, whose provider is kept for a later version. The live short lines and a profile's draft are Dialogue's; the
// `selftest` slot stays in the files alone, so that an older providers.toml reads.
constexpr std::array<std::string_view, 5> kShownSlots = {llm::kDialogue, llm::kBarkPool, llm::kDecisions, llm::kActions,
                                                         llm::kMemory};

// Whom a shown job is on: Actions' own pick, else Dialogue's.
const std::vector<llm::ModelRef>& models_of(const llm::Config& cfg, std::string_view slot) {
  if (const auto it = cfg.reserved.find(slot); it != cfg.reserved.end() && !it->second.empty()) return it->second;
  return cfg.slot(slot).models;
}
constexpr std::uint64_t kSearchAgainMs = 15'000;  // between two searches for a server on this PC

// A provider's newest model list of this session, as the pages show it.
struct Listed {
  llm::CheckState state = llm::CheckState::Waiting;
  llm::ErrorClass error = llm::ErrorClass::None;
  int status = 0;
  int count = 0;
  std::int64_t ms = -1;
  std::vector<std::string> loaded;
};

// T6's own, made at the first wake that finds T1's files, never destroyed (R14).
struct AiState {
  AiFilesRead* files = nullptr;
  std::string providers;  // providers.toml as T6 holds it: as read, with the pages' edits made
  bool providers_present = false;
  llm::Secret secrets;    // secrets.toml likewise
  std::optional<llm::Config> config;
  bool refused = false;
  ov::AiRefusal refusal = ov::AiRefusal::Other;  // the last refusal's kind and line, for the pages' words
  std::uint32_t refusal_line = 0;
  std::unique_ptr<llm::Service> service;
  bool gate = false;      // as the handle was last told
  bool gate_now = false;  // the core's, as last told (ai_gate)
  bool settled = false;   // the files as read at the start have been looked at for a job with nobody on it
  std::optional<llm::SelfTest> selftest;
  std::uint64_t selftest_at = 0;
  bool selftest_logged = false;
  // The model lists: one run a provider, side by side, and those asked for that wait for the gate, for Pause AI's end
  // or for the end of a try-out. A provider is asked when it is added, when its key is set, when the player presses
  // "Look again", and once when the pages first show it.
  std::map<std::string, llm::SelfTest, std::less<>> listing;
  std::set<std::string, std::less<>> to_list;
  std::map<std::string, Listed, std::less<>> lists;
  // The search for model servers on this PC, for a player who runs their own and has none there yet: when the pages with
  // the tables open, and every fifteen seconds while they stay open, for a server is often started after looking. It
  // ends for the session once one is found or the player removes one, which must not come back by itself.
  bool search_wanted = false;
  bool search_over = false;
  std::uint64_t searched_at = 0;
  std::optional<llm::RequestId> searching;
  bool pages_open = false;  // the pages with the providers' tables are being looked at
  // The jobs as they were on the other side of `where`, for the player who tries one and returns (this session).
  std::map<llm::Where, llm::ProvidersEdit> kept_jobs;
  llm::RequestId next_id = 1;
  std::map<std::string, std::int64_t, std::less<>> answered;  // provider → when it last answered (since T1's start)
  // Providers whose last call was refused for their key (a model list's, or the handle's health), or for want of one:
  // kept until the provider answers again or its key or key's place changes, since a reload clears the health's.
  std::set<std::string, std::less<>> rejected;
  ov::AiFacts facts;
  std::uint64_t written_at = 0;  // when the pages' last change went to T11: an older reading of the files is passed over
  std::uint64_t revision = 1;  // the configuration's, each time one is taken (the space's model rows follow it)
  // What each provider listed at its newest answered list (the model list or a self-test): the pickers' choices.
  std::map<std::string, std::vector<std::string>, std::less<>> listed;
  std::set<std::string, std::less<>> refused_title;  // providers that refused a job asked for by its title alone
  // The server of the player's own that got every job by itself before it had ever answered: it gives them up to one that
  // does, should it turn out not to. Empty once anybody chooses who does a job.
  std::string unproven;
  std::set<llm::RequestId> live;  // the conversation's requests submitted and not yet ended
  // What only the files decide, worked out again when they change (toml++ reads them): not on every wake.
  bool dirty = true;
  std::vector<llm::ProviderEntry> offered;  // the presets' services that providers.toml has not
  std::map<std::string, std::string, std::less<>> names;  // provider id → what the pages call it
  std::set<std::string, std::less<>> suggested;           // the addresses of the presets' services
};
constinit AiState* g_ai = nullptr;

ov::AiRefusal refusal_of(llm::ConfigRefusal r) noexcept {
  switch (r) {
    case llm::ConfigRefusal::Other: return ov::AiRefusal::Other;
    case llm::ConfigRefusal::Scheme: return ov::AiRefusal::Scheme;
    case llm::ConfigRefusal::Credentials: return ov::AiRefusal::Credentials;
    case llm::ConfigRefusal::QueryOrFragment: return ov::AiRefusal::QueryOrFragment;
    case llm::ConfigRefusal::PlainPublic: return ov::AiRefusal::PlainPublic;
    case llm::ConfigRefusal::PlainCloud: return ov::AiRefusal::PlainCloud;
    case llm::ConfigRefusal::PlainKey: return ov::AiRefusal::PlainKey;
  }
  return ov::AiRefusal::Other;
}

const char* refusal_word(llm::ConfigRefusal r) noexcept {
  switch (r) {
    case llm::ConfigRefusal::Other: return "other";
    case llm::ConfigRefusal::Scheme: return "scheme";
    case llm::ConfigRefusal::Credentials: return "credentials";
    case llm::ConfigRefusal::QueryOrFragment: return "query";
    case llm::ConfigRefusal::PlainPublic: return "plain_public";
    case llm::ConfigRefusal::PlainCloud: return "plain_cloud";
    case llm::ConfigRefusal::PlainKey: return "plain_key";
  }
  return "other";
}

// A configuration error, for the log and the pages: the file, the line and the refusal's kind alone (the message can
// hold an address).
void log_refusal(AiState& st, const llm::ConfigError& e) {
  const std::string what = e.what();
  const std::string file = what.substr(0, what.find(':'));
  std::uint64_t line = e.line();
  if (line == 0) {
    if (const std::size_t at = what.rfind("(line "); at != std::string::npos) {
      line = std::strtoull(what.c_str() + at + 6, nullptr, 10);
    } else if (const std::size_t at2 = what.find(": line "); at2 != std::string::npos) {
      line = std::strtoull(what.c_str() + at2 + 7, nullptr, 10);
    }
  }
  const bool known = file == "providers.toml" || file == "models.toml" || file == "secrets.toml" ||
                     file == "settings.toml";
  st.refusal = refusal_of(e.refusal());
  st.refusal_line = line <= 0xFFFFFFFFu ? static_cast<std::uint32_t>(line) : 0;
  log(Line("ai_config").word("result", "refused").word("file", known ? file : "unknown").num("line", line)
          .word("why", refusal_word(e.refusal())),
      LogLevel::Warn);
}

std::optional<llm::Config> load(AiState& st, std::string_view providers, const llm::Secret& secrets) {
  llm::ConfigTexts texts;
  texts.providers = std::string(providers);
  texts.models = st.files->models;
  texts.settings = st.files->settings;
  texts.secrets = secrets.reveal();
  try {
    std::optional<llm::Config> cfg = llm::parse_config(texts, [](const std::string&) -> std::optional<std::string> {
      return std::nullopt;  // env: refs stay unresolved in game: keys come from secrets.toml (ARCH §11.5)
    });
    std::fill(texts.secrets->begin(), texts.secrets->end(), '\0');
    return cfg;
  } catch (const llm::ConfigError& e) {
    std::fill(texts.secrets->begin(), texts.secrets->end(), '\0');
    log_refusal(st, e);
    return std::nullopt;
  } catch (const std::exception&) {
    std::fill(texts.secrets->begin(), texts.secrets->end(), '\0');
    st.refusal = ov::AiRefusal::Other;
    st.refusal_line = 0;
    log(Line("ai_config").word("result", "refused").word("file", "unknown").num("line", 0), LogLevel::Warn);
    return std::nullopt;
  }
}

ov::AiFailure failure_of(llm::ErrorClass e, int status) noexcept {
  using E = llm::ErrorClass;
  using F = ov::AiFailure;
  switch (e) {
    case E::None: return F::None;
    case E::FirstTokenTimeout:
    case E::TotalTimeout: return F::TimedOut;
    case E::RateLimited: return F::RateLimited;
    case E::Auth: return F::KeyRefused;
    case E::BadRequest: return F::BadRequest;
    case E::Server: return status == 0 ? F::Unreachable : F::BadReply;
    case E::Empty:
    case E::Truncated: return F::BadReply;
    case E::Refused: return F::Refused;
    case E::Cancelled:
    case E::Preempted: return F::Cancelled;
    case E::Busy:
    case E::BudgetSpent: return F::Busy;
    case E::NoHealthyProvider:
    case E::Dropped: return F::NoProvider;
    case E::GateClosed: return F::GateClosed;
  }
  return F::None;
}

ov::AiStep step_of(llm::CheckState s) noexcept {
  switch (s) {
    case llm::CheckState::Waiting: return ov::AiStep::Waiting;
    case llm::CheckState::Running: return ov::AiStep::Running;
    case llm::CheckState::Passed: return ov::AiStep::Passed;
    case llm::CheckState::Failed: return ov::AiStep::Failed;
    case llm::CheckState::Skipped: return ov::AiStep::Skipped;
  }
  return ov::AiStep::Waiting;
}

ov::AiVerdict verdict_of(llm::Verdict v) noexcept {
  switch (v) {
    case llm::Verdict::None: return ov::AiVerdict::None;
    case llm::Verdict::Quick: return ov::AiVerdict::Quick;
    case llm::Verdict::Acceptable: return ov::AiVerdict::Acceptable;
    case llm::Verdict::Slow: return ov::AiVerdict::Slow;
  }
  return ov::AiVerdict::None;
}

// en-proto's slot names, as string views of constants (the facts keep views).
std::string_view slot_name(std::string_view s) noexcept {
  for (const std::string_view k : llm::known_slots()) {
    if (k == s) return k;
  }
  return {};
}

std::vector<ov::AiList> lists_of(const llm::SelfTestReport& r) {
  std::vector<ov::AiList> out;
  for (const llm::ListCheck& c : r.lists) {
    ov::AiList l;
    l.provider = c.provider;
    l.state = step_of(c.state);
    l.why = failure_of(c.error, c.status);
    l.listed = c.listed;
    for (const std::string& m : c.missing) l.missing.push_back(slot_name(m));
    out.push_back(std::move(l));
  }
  return out;
}

ov::AiWhere where_of(llm::Where w) noexcept {
  switch (w) {
    case llm::Where::Cloud: return ov::AiWhere::Cloud;
    case llm::Where::Own: return ov::AiWhere::Own;
    case llm::Where::Both: return ov::AiWhere::Both;
  }
  return ov::AiWhere::Cloud;
}

llm::Where where_now(const AiState& st) noexcept { return st.config ? st.config->where : llm::Where::Cloud; }

// The services the presets know that providers.toml has not, and what the pages call each provider.
void fill_offered(AiState& st) {
  st.offered.clear();
  st.names.clear();
  st.suggested.clear();
  const std::string_view models = st.files->models ? std::string_view(*st.files->models) : std::string_view();
  const std::vector<llm::ProviderConfig> none;
  for (const std::string& preset : llm::preset_ids(models)) {
    try {
      for (const llm::ProviderEntry& e : llm::preset_providers(models, preset, {})) st.suggested.insert(e.base_url);
      for (llm::ProviderEntry& e : llm::preset_providers(models, preset, st.config ? st.config->providers : none)) {
        if (std::none_of(st.offered.begin(), st.offered.end(), [&](const auto& o) { return o.base_url == e.base_url; })) {
          st.offered.push_back(std::move(e));
        }
      }
    } catch (const llm::ConfigError&) {
      continue;  // a preset of a server on this PC: the search finds it
    }
  }
  if (!st.config) return;
  for (const llm::ProviderConfig& p : st.config->providers) {
    std::string name = !p.name.empty() ? p.name : llm::service_name(models, p.base_url);
    if (name.empty()) name = p.id;
    st.names[p.id] = std::move(name);
  }
}

void fill_facts(AiState& st) {
  ov::AiFacts& f = st.facts;
  f.files = st.refused ? ov::AiFiles::Refused : st.config ? ov::AiFiles::Ready : ov::AiFiles::Missing;
  f.refusal = st.refusal;
  f.refusal_line = st.refusal_line;
  f.kept = st.refused && st.config.has_value();
  f.where = where_of(where_now(st));
  if (st.dirty) {
    f.keys_set = llm::keys_set(st.secrets.reveal());
    fill_offered(st);
    f.offered.clear();
    for (const llm::ProviderEntry& e : st.offered) {
      ov::AiProvider a;
      a.id = e.id;
      a.name = e.name.empty() ? e.id : e.name;
      a.cloud = e.kind == llm::ProviderKind::Cloud;
      a.base_url = e.base_url;
      a.key = e.key_ref.empty() ? ov::AiKey::NotNeeded : ov::AiKey::Missing;
      a.key_place = e.key_ref.empty() ? ov::AiKeyPlace::None : ov::AiKeyPlace::Secrets;
      a.key_name = e.id;
      a.offered = true;
      f.offered.push_back(std::move(a));
    }
    st.dirty = false;
  }
  f.providers.clear();
  f.slots.clear();
  // Each shown job's fixed budgets, en-llm's slot table (ARCH §11.4): code, the same in every preset and without a file.
  if (f.budgets.empty()) {
    for (const std::string_view slot : llm::kTriedJobs) {
      const llm::SlotBudget b = llm::default_budget(slot);
      const auto ms = [](llm::Millis m) { return static_cast<std::uint32_t>(m.count()); };
      f.budgets.push_back(ov::AiBudget{slot, b.max_tokens, b.temperature, ms(b.first_token), ms(b.first_token_local),
                                       ms(b.total), b.retries});
    }
  }
  const llm::HealthReport health =
      st.service ? st.service->client().health() : llm::HealthReport{};
  auto provider_health = [&](const std::string& id) -> const llm::HealthReport::Provider* {
    for (const auto& p : health.providers) {
      if (p.id == id) return &p;
    }
    return nullptr;
  };
  auto pair_cooling = [&](const std::string& provider, const std::string& model) {
    for (const auto& p : health.pairs) {
      if (p.provider == provider && p.model == model && p.cooling_left.count() > 0) return true;
    }
    return false;
  };
  if (st.config) {
    const llm::Config& cfg = *st.config;
    for (const llm::ProviderConfig& p : cfg.providers) {
      ov::AiProvider a;
      a.id = p.id;
      const auto name = st.names.find(p.id);
      a.name = name != st.names.end() ? name->second : p.id;
      a.cloud = p.kind == llm::ProviderKind::Cloud;
      a.base_url = p.base_url;
      const auto* h = provider_health(p.id);
      a.disabled = h != nullptr && h->disabled;
      a.cooling_s = h != nullptr ? static_cast<std::uint32_t>((h->cooling_left.count() + 999) / 1000) : 0;
      for (const auto& pair : health.pairs) {
        if (pair.provider == p.id && pair.cooling_left.count() > 0) ++a.pairs_cooling;
      }
      if (p.key_ref.rfind("secrets:", 0) == 0) {
        a.key_place = ov::AiKeyPlace::Secrets;
        a.key_name = p.key_ref.substr(8);
      } else if (p.key_ref.rfind("env:", 0) == 0) {
        a.key_place = ov::AiKeyPlace::Env;
      }
      a.suggests = st.suggested.count(p.base_url) != 0;
      a.plain = en::proto::plain_remote(p.base_url);
      if (a.disabled) st.rejected.insert(p.id);
      const bool refused = st.rejected.count(p.id) != 0;
      if (a.plain) {
        a.key = ov::AiKey::NotNeeded;  // http:// on another computer: never a key (parse_config refuses a key_ref there)
      } else if (p.key_ref.empty()) {
        a.key = refused ? ov::AiKey::Rejected : ov::AiKey::NotNeeded;  // no key's place: none, until one is asked for
      } else if (refused) {
        a.key = ov::AiKey::Rejected;
      } else {
        a.key = p.key ? ov::AiKey::Set : ov::AiKey::Missing;
      }
      if (const auto it = st.answered.find(p.id); it != st.answered.end()) a.answered_ms = it->second;
      a.wants_name = st.refused_title.count(p.id) != 0 &&
                     std::any_of(kShownSlots.begin(), kShownSlots.end(), [&](std::string_view slot) {
                       const std::vector<llm::ModelRef>& on = models_of(cfg, slot);
                       return !on.empty() && on.front().titled && on.front().provider == p.id;
                     });
      for (const std::string_view slot : kShownSlots) {
        const std::vector<llm::ModelRef>& on = models_of(cfg, slot);
        if (std::any_of(on.begin(), on.end(), [&](const llm::ModelRef& m) { return m.provider == p.id; })) {
          a.slots.push_back(slot);
        }
      }
      if (st.listing.count(p.id) != 0) {
        a.asked = ov::AiStep::Running;
      } else if (const auto it = st.lists.find(p.id); it != st.lists.end()) {
        const Listed& l = it->second;
        // A list that came is an answer, whether or not a job's model is on it (the job's row says that).
        a.asked = l.error == llm::ErrorClass::None ? ov::AiStep::Passed : step_of(l.state);
        a.why = failure_of(l.error, l.status);
        a.listed = l.count;
        a.list_ms = l.ms;
        a.loaded = l.loaded;
      }
      f.providers.push_back(std::move(a));
    }
    for (const std::string_view slot : kShownSlots) {
      const std::vector<llm::ModelRef>& on = models_of(cfg, slot);
      ov::AiSlot s;
      s.slot = slot;
      if (const auto it = cfg.borrowed.find(slot); it != cfg.borrowed.end()) s.same_as = slot_name(it->second);
      s.picked = cfg.picked.count(slot) != 0;
      if (slot == llm::kActions && !s.picked) s.same_as = llm::kDialogue;
      if (!on.empty()) {
        s.provider = on[0].provider;
        s.model = on[0].model;
        s.titled = on[0].titled;
      }
      if (on.size() > 1) {
        s.fallback_provider = on[1].provider;
        s.fallback = on[1].model;
      }
      s.healthy = std::any_of(on.begin(), on.end(), [&](const llm::ModelRef& m) {
        const auto* h = provider_health(m.provider);
        return (h == nullptr || (!h->disabled && h->cooling_left.count() == 0)) && !pair_cooling(m.provider, m.model);
      });
      f.slots.push_back(std::move(s));
    }
  }
  f.revision = st.revision;
  f.models.clear();
  for (const auto& [provider, ids] : st.listed) f.models.push_back(ov::AiModels{provider, ids});
  // The runs.
  f.searching = st.searching && st.searched_at == 0;  // the first search alone is told: the others would only flicker
  ov::AiSelfTest& t = f.selftest;
  t = ov::AiSelfTest{};
  if (st.selftest) {
    const llm::SelfTestReport& r = st.selftest->report();
    t.ran = true;
    t.running = !st.selftest->done();
    t.at_ms = st.selftest_at;
    t.lists = lists_of(r);
    for (const llm::JobCheck& c : r.jobs) {
      ov::AiJob j;
      j.slot = c.slot;
      j.state = step_of(c.state);
      j.why = failure_of(c.error, c.status);
      j.provider = c.provider;
      j.model = c.model;
      j.stood_in = c.stood_in;
      j.first_token_ms = c.first_token.count();
      j.total_ms = c.total.count();
      j.tokens_per_second = c.tokens_per_second;
      j.first_page_ms = c.first_page.count();
      j.verdict = verdict_of(c.verdict);
      t.jobs.push_back(std::move(j));
    }
  }
}

// The configuration taken anew after an edit: the handle reloads it (en-llm clears a rejected key's disabling).
void commit(AiState& st, std::string providers, llm::Secret secrets, llm::Config config) {
  st.providers = std::move(providers);
  st.providers_present = true;
  st.secrets = std::move(secrets);
  st.config = std::move(config);
  st.refused = false;
  st.dirty = true;
  ++st.revision;
  if (st.service) st.service->reload(*st.config);
}

bool ensure_service(Shell& s, AiState& st) {
  if (st.service) return true;
  if (!st.config || !st.files->transport) return false;
  llm::ServiceOptions options;  // no log: en-llm's lines are its own words, and a server's message could reach them
  options.keep_bodies = true;   // AI › Payloads (O183): each attempt's body as it went out, for ai_pump
  try {
    st.service = std::make_unique<llm::Service>(*st.config, st.files->transport, options);
  } catch (const std::exception&) {
    log(Line("ai_service").flag("ok", false), LogLevel::Warn);
    return false;
  }
  HANDLE wake = s.wake;
  st.service->set_notify([wake] { SetEvent(wake); });
  st.gate = st.gate_now;  // the core's gate, as last told (C15)
  st.service->set_gate_open(st.gate);
  log(Line("ai_service").flag("ok", true).num("workers", st.service->stats().workers));
  return true;
}

void log_selftest(const llm::SelfTestReport& r) {
  const auto passed = [](const auto& checks) {
    return static_cast<std::uint64_t>(std::count_if(checks.begin(), checks.end(), [](const auto& c) {
      return c.state == llm::CheckState::Passed;
    }));
  };
  Line l("selftest");
  const llm::JobCheck* talk = r.job(llm::kDialogue);
  l.word("result", r.passed() ? "passed" : "failed")
      .word("verdict", llm::to_string(talk != nullptr ? talk->verdict : llm::Verdict::None));
  l.num("lists", r.lists.size()).num("lists_passed", passed(r.lists));
  l.num("jobs", r.jobs.size()).num("jobs_passed", passed(r.jobs));
  if (talk != nullptr && talk->state == llm::CheckState::Passed) {
    l.num("first_token_ms", static_cast<std::uint64_t>(std::max<std::int64_t>(talk->first_token.count(), 0)))
        .num("tps", static_cast<std::uint64_t>(talk->tokens_per_second + 0.5))
        .num("first_page_ms", static_cast<std::uint64_t>(talk->first_page.count()));
  }
  log(l);
  for (const llm::JobCheck& c : r.jobs) {
    log(Line("selftest_job").word("slot", c.slot).word("state", llm::to_string(c.state))
            .word("why", llm::to_string(c.error)).num("ms", static_cast<std::uint64_t>(c.total.count()))
            .flag("stood_in", c.stood_in));
  }
}

// One provider's list, from a run of lists or a try-out's: how it stands, and the pickers' choices.
void note_list(AiState& st, const llm::ListCheck& c) {
  if (c.state == llm::CheckState::Running || c.state == llm::CheckState::Waiting || c.state == llm::CheckState::Skipped ||
      c.error == llm::ErrorClass::GateClosed || c.error == llm::ErrorClass::Cancelled) {
    return;  // not asked: how it stood still holds
  }
  if (st.config && st.config->provider(c.provider) == nullptr) return;  // removed while it was asked
  st.lists[c.provider] = Listed{c.state, c.error, c.status, c.listed, c.time.count(), c.loaded};
  if (c.error == llm::ErrorClass::None) {
    st.answered[c.provider] = static_cast<std::int64_t>(since_ms());
    st.listed[c.provider] = c.models;  // the pickers' choices: never logged
    st.rejected.erase(c.provider);
  }
  // Refused for its key, or for want of one: never for a key that was not sent (its key_ref names none kept yet),
  // whose row says Missing.
  if (c.error == llm::ErrorClass::Auth) {
    const llm::ProviderConfig* p = st.config ? st.config->provider(c.provider) : nullptr;
    if (p != nullptr && p->keys_resolved()) st.rejected.insert(c.provider);
  }
}

void note_answers(AiState& st, const llm::SelfTestReport& r) {
  for (const llm::ListCheck& c : r.lists) note_list(st, c);
  for (const llm::JobCheck& c : r.jobs) {
    if (c.state != llm::CheckState::Passed || c.provider.empty()) continue;
    st.answered[c.provider] = static_cast<std::int64_t>(since_ms());
    st.rejected.erase(c.provider);
  }
}

// providers.toml edited as `edit` says, checked, then held and written; false with a log line when refused.
// A file the player has just broken by hand is theirs to mend: it is never written over (the pages refuse too).
bool change_providers(AiState& st, const llm::ProvidersEdit& edit, const char* what) {
  if (st.refused) {
    log(Line("ai_change").word("what", what).flag("ok", false).word("why", "file_refused"), LogLevel::Warn);
    return false;
  }
  const llm::EditedText edited = llm::edit_providers(st.providers_present ? st.providers : std::string(), edit);
  if (!edited.ok) {
    log(Line("ai_change").word("what", what).flag("ok", false).word("why", edited.why), LogLevel::Warn);
    return false;
  }
  std::optional<llm::Config> cfg = load(st, edited.text, st.secrets);
  if (!cfg) {
    log(Line("ai_change").word("what", what).flag("ok", false).word("why", "result_refused"), LogLevel::Warn);
    return false;
  }
  commit(st, edited.text, llm::Secret(st.secrets.reveal()), std::move(*cfg));
  if (!edit.slots.empty() || edit.preset) st.unproven.clear();
  post_ai_write(AiWrite::providers(edit));
  st.written_at = since_ms();
  log(Line("ai_change").word("what", what).flag("ok", true).num("added", edit.add.size())
          .num("removed", edit.remove.size()));
  return true;
}

bool edit_key(AiState& st, std::string_view name, const llm::Secret* key) {
  llm::EditedSecrets edited = llm::edit_secrets(st.secrets.reveal(), name, key);
  if (!edited.ok) {
    log(Line("ai_change").word("what", "key").word("name", name).flag("ok", false).word("why", edited.why),
        LogLevel::Warn);
    return false;
  }
  if (st.providers_present) {
    std::optional<llm::Config> cfg = load(st, st.providers, edited.text);
    if (!cfg) return false;
    commit(st, st.providers, std::move(edited.text), std::move(*cfg));
  } else {
    st.secrets = std::move(edited.text);
    st.dirty = true;
  }
  post_ai_write(AiWrite::secret(std::string(name), key != nullptr ? std::optional<llm::Secret>(*key) : std::nullopt));
  st.written_at = since_ms();
  log(Line("ai_change").word("what", "key").word("name", name).flag("set", key != nullptr).flag("ok", true));
  // A new key, or none: the providers that name it are not refused until a call says so again.
  if (st.config) {
    for (const llm::ProviderConfig& p : st.config->providers) {
      if (p.key_ref == "secrets:" + std::string(name)) st.rejected.erase(p.id);
    }
  }
  return true;
}

// Whether a provider may answer: its key is kept, or it takes none, and no call has been refused for it.
bool may_answer(const AiState& st, const llm::ProviderConfig& p) {
  return p.keys_resolved() && st.rejected.count(p.id) == 0;
}

// The preset every job could take now: one all of whose services are in providers.toml, each ready to answer. Empty: none.
std::string ready_preset(const AiState& st, std::string_view of = {}) {
  if (!st.config || !st.files->models) return {};
  for (const std::string& preset : llm::preset_ids(*st.files->models)) {
    try {
      if (!llm::preset_providers(*st.files->models, preset, st.config->providers).empty()) continue;
      bool ready = true;
      bool names = of.empty();
      for (const llm::ProviderEntry& e : llm::preset_providers(*st.files->models, preset, {})) {
        for (const llm::ProviderConfig& p : st.config->providers) {
          if (p.base_url != e.base_url) continue;
          ready = ready && may_answer(st, p);
          names = names || p.id == of;
        }
      }
      if (ready && names) return preset;
    } catch (const llm::ConfigError&) {
      continue;
    }
  }
  return {};
}

// Whether each provider an edit names is still in providers.toml, and its preset's too.
bool still_there(const AiState& st, const llm::ProvidersEdit& edit) {
  if (!st.config) return false;
  const auto there = [&](const std::string& id) { return id.empty() || st.config->provider(id) != nullptr; };
  if (!std::all_of(edit.slots.begin(), edit.slots.end(), [&](const auto& e) { return there(e.provider); }) ||
      !std::all_of(edit.fallbacks.begin(), edit.fallbacks.end(), [&](const auto& e) { return there(e.provider); })) {
    return false;
  }
  if (!edit.preset || *edit.preset == "custom") return true;
  try {
    return st.files->models && llm::preset_providers(*st.files->models, *edit.preset, st.config->providers).empty();
  } catch (const llm::ConfigError&) {
    return false;
  }
}

// The model's name a job is given with a server of the player's own: none, since most answer with what they have
// loaded, whatever they are asked for by. Ollama answers to a name alone, and so does a server that has refused a title:
// theirs is the model they hold loaded, or the first they list.
bool needs_a_name(const AiState& st, const llm::ProviderConfig& p) {
  return p.flavor == llm::Flavor::Ollama || p.base_url.find(":11434/") != std::string::npos ||
         (p.kind == llm::ProviderKind::Local && st.refused_title.count(p.id) != 0);
}

std::string name_to_give(const AiState& st, const llm::ProviderConfig& p) {
  const auto ids = st.listed.find(p.id);
  if (!needs_a_name(st, p) || ids == st.listed.end()) return {};
  const auto l = st.lists.find(p.id);
  return en::proto::model_to_start(ids->second, l != st.lists.end() ? l->second.loaded : std::vector<std::string>{});
}

// Dialogue's provider, or null when it has none.
const llm::ProviderConfig* talk_provider(const AiState& st) {
  if (!st.config) return nullptr;
  const std::vector<llm::ModelRef>& talk = st.config->slot(llm::kDialogue).models;
  return talk.empty() ? nullptr : st.config->provider(talk.front().provider);
}

// The jobs moved by themselves, where the player's own choice leaves one answer (O88's presets, and the owner's word of
// 2026-12-24 for servers of one's own): Dialogue has nobody, or is on the side of `where` the player has turned from. The
// first provider that may answer does every job, by itself alone: a job needs no model's name. Where both sides may, the
// player's own servers go before a service, which costs money. Jobs that have somebody stay there until the other side
// can answer: a service with its key, or a server that has listed its models; so do those of a server that got them by
// itself and then did not answer. Once Dialogue is on the right side, any other job still on the wrong one follows it.
// True when it changed.
bool settle_jobs(AiState& st) {
  if (!st.config || st.refused) return false;
  const llm::Config& cfg = *st.config;
  const llm::Where where = cfg.where;
  const llm::ProviderConfig* on = talk_provider(st);
  const bool wrong_side = on != nullptr && ((where == llm::Where::Cloud && on->kind == llm::ProviderKind::Local) ||
                                            (where == llm::Where::Own && on->kind == llm::ProviderKind::Cloud));
  const bool silent = on != nullptr && on->id == st.unproven && [&] {
    const auto l = st.lists.find(on->id);  // a server that has no list to give is there all the same
    return l != st.lists.end() && l->second.error != llm::ErrorClass::None && l->second.error != llm::ErrorClass::BadRequest;
  }();
  // The first server of the player's own that may answer, or else the first service. One that has listed its models is
  // known to run, so it goes before one that has not.
  const auto first_of = [&](llm::ProviderKind kind) {
    for (const bool answered : {true, false}) {
      if (!answered && on != nullptr) break;
      for (const llm::ProviderConfig& p : cfg.providers) {
        if (p.kind != kind || !may_answer(st, p) || (answered && st.listed.count(p.id) == 0)) continue;
        const std::string name = name_to_give(st, p);
        if (needs_a_name(st, p) && name.empty()) continue;  // once it has listed one
        const std::string id = p.id;
        const bool own = kind == llm::ProviderKind::Local;
        if (!change_providers(st, llm::all_jobs_on(id, name), own ? "jobs_server" : "jobs_service")) return false;
        if (own && !answered) st.unproven = id;
        return true;
      }
    }
    return false;
  };
  if (silent && first_of(llm::ProviderKind::Local)) return true;
  if (on != nullptr && !wrong_side) {
    if (where == llm::Where::Both) return false;
    const std::optional<llm::ProvidersEdit> kept = llm::jobs_kept_to(
        cfg, where == llm::Where::Own ? llm::ProviderKind::Local : llm::ProviderKind::Cloud);
    return kept && change_providers(st, *kept, "jobs_kept");
  }
  if (const auto was = st.kept_jobs.find(where); was != st.kept_jobs.end()) {
    const llm::ProvidersEdit edit = std::move(was->second);
    st.kept_jobs.erase(was);
    if (still_there(st, edit) && change_providers(st, edit, "jobs_back")) return true;
  }
  if (where != llm::Where::Cloud && first_of(llm::ProviderKind::Local)) return true;
  if (where == llm::Where::Own) return false;
  if (const std::string preset = ready_preset(st); !preset.empty()) {
    return change_providers(st, llm::all_jobs_as(preset), "jobs_preset");
  }
  return first_of(llm::ProviderKind::Cloud);
}

// A call that asked for a job by its title alone, as it ended. Refused by a server of the player's own, that server's
// jobs are named from what it lists (give_names). A service's models cost money, so which one it is stays the player's
// choice: the pages say that it wants a name. One that refused the form of the answer says nothing of the title.
void note_title(AiState& st, const std::string& provider, const std::string& model, llm::ErrorClass error,
                const std::string& message) {
  const llm::ProviderConfig* p = st.config ? st.config->provider(provider) : nullptr;
  if (p == nullptr || (error != llm::ErrorClass::BadRequest && error != llm::ErrorClass::None)) return;
  const auto asked = [&](const std::vector<llm::ModelRef>& on) {
    return !on.empty() && on.front().titled && on.front().provider == provider && on.front().model == model;
  };
  if (!std::any_of(st.config->slots.begin(), st.config->slots.end(), [&](const auto& s) { return asked(s.second.models); })) {
    return;
  }
  if (error == llm::ErrorClass::None) {
    st.refused_title.erase(provider);  // it answers to a title after all
    return;
  }
  if (llm::names_form(message)) return;
  if (st.refused_title.insert(provider).second && p->kind == llm::ProviderKind::Local && st.listed.count(provider) == 0) {
    st.to_list.insert(provider);
  }
}

// The names the servers that refused a title need, each once its models are listed. True when a job got one.
bool give_names(AiState& st) {
  if (!st.config || st.refused || st.refused_title.empty()) return false;
  std::vector<llm::ProvidersEdit> edits;
  for (const std::string& id : st.refused_title) {
    const llm::ProviderConfig* p = st.config->provider(id);
    if (p == nullptr) continue;
    if (std::optional<llm::ProvidersEdit> edit = llm::titles_named(*st.config, id, name_to_give(st, *p))) {
      edits.push_back(std::move(*edit));
    }
  }
  bool any = false;
  for (const llm::ProvidersEdit& e : edits) any = change_providers(st, e, "named") || any;
  return any;
}

// `where` as the player chose it. The jobs' picks on the side they leave are kept for this session, and come back with
// it. The jobs move once the other side can answer (settle_jobs).
bool change_where(AiState& st, llm::Where where) {
  const llm::Where was = where_now(st);
  llm::ProvidersEdit edit;
  edit.where = where;
  std::optional<llm::ProvidersEdit> jobs;
  // Only where Dialogue is on the side they leave: jobs still waiting to move are none of its own.
  if (const llm::ProviderConfig* on = talk_provider(st); on != nullptr && was != where && was != llm::Where::Both &&
      (on->kind == llm::ProviderKind::Cloud) == (was == llm::Where::Cloud)) {
    jobs = llm::jobs_as_they_are(*st.config);
  }
  if (!change_providers(st, edit, "where")) return false;
  if (jobs) st.kept_jobs[was] = std::move(*jobs);
  if (where != llm::Where::Cloud) st.search_wanted = true;
  (void)settle_jobs(st);
  return true;
}

// Whether a provider is a server on this PC.
bool on_this_pc(const llm::ProviderConfig& p) {
  return p.kind == llm::ProviderKind::Local && en::proto::is_loopback_host(en::proto::host_of_url(p.base_url));
}

// A provider of the player's own, named by them or by what it is (never by its address, which its id would carry into
// the logs). The names keys are kept under are taken too: a new server must not find another's key under its own name.
llm::ProviderEntry own_entry(const AiState& st, const std::vector<llm::ProviderEntry>& beside, std::string name,
                             std::string base_url, bool local) {
  if (name.empty()) {
    name = !local ? "Another service"
           : en::proto::is_loopback_host(en::proto::host_of_url(base_url)) ? "This PC"
                                                                            : "Home server";
  }
  std::vector<std::string> taken = llm::keys_set(st.secrets.reveal());
  if (st.config) {
    for (const llm::ProviderConfig& p : st.config->providers) taken.push_back(p.id);
    const std::vector<std::string> refs = llm::secret_names(st.config->providers);
    taken.insert(taken.end(), refs.begin(), refs.end());
  }
  for (const llm::ProviderEntry& e : beside) taken.push_back(e.id);
  for (const llm::ProviderEntry& e : st.offered) taken.push_back(e.id);
  std::string id = llm::provider_id(name, taken);  // before the name is moved from
  return llm::own_provider(std::move(id), std::move(base_url), local, std::move(name));
}

// The model servers the search found on this PC, each added once under its product's name where it said what it is.
void take_search(AiState& st, const en::proto::ProbeOutcome& found) {
  st.searching.reset();
  if (found.error != llm::ErrorClass::None) {  // the gate closed: looked for again when it opens
    log(Line("servers_found").word("result", llm::to_string(found.error)));
    st.search_wanted = found.error == llm::ErrorClass::GateClosed;
    return;
  }
  const bool first = st.searched_at == 0;
  st.searched_at = std::max<std::uint64_t>(since_ms(), 1);
  llm::ProvidersEdit edit;
  if (where_now(st) != llm::Where::Cloud) {
    for (const en::proto::FoundServer& s : found.servers) {
      std::string url = "http://127.0.0.1:" + std::to_string(s.port) + "/v1";
      const std::string port = ":" + std::to_string(s.port) + "/";
      if (st.config && std::any_of(st.config->providers.begin(), st.config->providers.end(), [&](const auto& p) {
            return en::proto::is_loopback_host(en::proto::host_of_url(p.base_url)) &&
                   p.base_url.find(port) != std::string::npos;
          })) {
        continue;
      }
      std::string name;
      llm::Flavor flavor = llm::Flavor::OpenAI;
      if (s.confirmed && s.kind == "ollama") name = "Ollama", flavor = llm::Flavor::Ollama;
      if (s.confirmed && s.kind == "llamacpp") name = "llama.cpp", flavor = llm::Flavor::LlamaCpp;
      if (s.kind == "lmstudio") name = "LM Studio";  // its own port, which nothing else uses by custom
      if (s.kind == "koboldcpp") name = "KoboldCpp";  // likewise
      llm::ProviderEntry entry = own_entry(st, edit.add, std::move(name), std::move(url), true);
      entry.flavor = flavor;
      edit.add.push_back(std::move(entry));
    }
  }
  if (first || !found.servers.empty()) {  // finding nothing again and again is said once
    log(Line("servers_found").word("result", "ok").num("found", found.servers.size()).num("added", edit.add.size())
            .num("ms", static_cast<std::uint64_t>(found.time.count())));
  }
  if (edit.add.empty()) return;
  st.search_over = true;
  if (change_providers(st, edit, "found")) {
    for (const llm::ProviderEntry& e : edit.add) st.to_list.insert(e.id);
  }
}

// The lists and the search that wait, started once calls may go out: not while AI is paused, the gate is closed or a
// try-out runs, which asks the same providers itself.
void start_waiting(Shell& s, AiState& st) {
  if (s.ai_paused || !st.gate_now || (st.selftest && !st.selftest->done())) return;
  if (st.search_wanted && !st.search_over && !st.searching) {
    st.search_wanted = false;
    const bool one_here = st.config && std::any_of(st.config->providers.begin(), st.config->providers.end(), on_this_pc);
    if (where_now(st) != llm::Where::Cloud && !one_here && ensure_service(s, st)) st.searching = st.service->find_local();
  }
  if (st.to_list.empty() || !st.config || !ensure_service(s, st)) return;
  std::set<std::string, std::less<>> ids;
  ids.swap(st.to_list);
  for (const std::string& id : ids) {
    const llm::ProviderConfig* p = st.config->provider(id);
    if (p == nullptr || st.listing.count(id) != 0) continue;
    if (!p->keys_resolved()) continue;  // its row says that it has no key yet
    const auto [at, fresh] = st.listing.try_emplace(id, *st.config, true, st.next_id, id);
    (void)fresh;
    st.next_id += llm::kSelfTestIds;
    at->second.step(*st.service);
  }
}

// "Try every job", from its first step. The lists that run are the try-out's own.
void start_selftest(AiState& st) {
  for (auto& [id, list] : st.listing) list.cancel(*st.service);
  st.listing.clear();
  st.selftest.emplace(*st.config, false, st.next_id);
  st.next_id += llm::kSelfTestIds;
  st.selftest_at = since_ms();
  st.selftest_logged = false;
  st.selftest->step(*st.service);
  log(Line("selftest").word("result", "started").num("lists", st.selftest->report().lists.size()));
}

// The runs of lists that have ended: noted, logged, and the jobs moved where they waited for this answer.
void end_lists(AiState& st) {
  bool any = false;
  for (auto at = st.listing.begin(); at != st.listing.end();) {
    if (!at->second.done()) {
      ++at;
      continue;
    }
    for (const llm::ListCheck& c : at->second.report().lists) {
      if (c.error == llm::ErrorClass::GateClosed || c.error == llm::ErrorClass::Cancelled) {
        st.to_list.insert(c.provider);  // the gate closed on it: asked again when it opens
      }
      note_list(st, c);
      log(Line("models_list").word("result", c.error == llm::ErrorClass::None ? "answered" : llm::to_string(c.error))
              .num("listed", static_cast<std::uint64_t>(std::max(c.listed, 0))).num("loaded", c.loaded.size())
              .num("ms", static_cast<std::uint64_t>(std::max<std::int64_t>(c.time.count(), 0))));
    }
    at = st.listing.erase(at);
    any = true;
  }
  if (any) (void)settle_jobs(st);
}

// What an event of a try-out is for the calls' record: a job's request on its slot, or one of the lists it asks for.
en::core::CallStart run_start(const AiState& st, const llm::LlmEvent& e) {
  en::core::CallStart start;
  start.purpose = en::proto::CallPurpose::SelfTest;
  if (e.kind != en::proto::EventKind::ModelsEnded) start.slot = std::string(st.selftest->job_of(e.id));
  return start;
}

AiState* state(Shell& s) {
  if (g_ai != nullptr) return g_ai;
  AiFilesRead* files = s.ai_files.load(std::memory_order_acquire);
  if (files == nullptr) return nullptr;
  auto* st = new AiState();  // lives for the process (R14)
  st->files = files;
  st->providers_present = files->providers.has_value();
  if (files->providers) st->providers = *files->providers;
  if (files->secrets) st->secrets = *files->secrets;
  if (st->providers_present) {
    st->config = load(*st, st->providers, st->secrets);
    st->refused = !st->config;
  }
  log(Line("ai_config").word("result", st->refused ? "refused" : st->config ? "ready" : "missing")
          .num("providers", st->config ? st->config->providers.size() : 0)
          .word("preset", st->config ? st->config->preset : std::string("none")));
  g_ai = st;
  return st;
}

}  // namespace

AiWrite AiWrite::providers(llm::ProvidersEdit edit) {
  AiWrite w;
  w.file = File::Providers;
  w.edit = std::move(edit);
  return w;
}

AiWrite AiWrite::secret(std::string name, std::optional<llm::Secret> key) {
  AiWrite w;
  w.file = File::Secrets;
  w.name = std::move(name);
  w.key = std::move(key);
  return w;
}

void read_ai_files(Shell& s, const std::optional<std::string>& settings_text) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (s.paths.data.empty()) return;
    auto* files = new AiFilesRead();  // lives for the process (R14)
    const std::wstring config = s.paths.data + L"\\config";
    constexpr std::size_t kMax = 64u << 10;  // DESIGN §11.4: a larger file is refused by its size
    files->providers = read_config(config + L"\\providers.toml", kMax).text;
    if (files->providers && files->providers->empty()) files->providers.reset();  // not set up, and not a broken file
    if (ConfigText secrets = read_config(config + L"\\secrets.toml", kMax); secrets.text) {
      files->secrets = llm::Secret(std::move(*secrets.text));
    }
    // The presets: a models.toml beside the DLL, else those built in (ARCH §11.4).
    files->models = read_text(s.paths.dll_dir + L"\\content\\eldenring\\models.toml", kMax);
    const bool own_models = files->models.has_value();
    if (!own_models) files->models = std::string(llm::shipped_models());
    files->settings = settings_text;
    files->transport = llm::make_default_transport_factory();
    set_ai_folder(config);
    log(Line("ai_files").flag("providers", files->providers.has_value()).flag("models", own_models)
            .flag("secrets", files->secrets.has_value()).flag("transport", files->transport != nullptr));
    s.ai_files.store(files, std::memory_order_release);
  });
}

void ai_files_again(ConfigAgain& again, Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    AiState* st = state(s);
    if (st == nullptr || !again.providers || again.providers->empty() || (st->written_at != 0 && again.at_ms <= st->written_at)) return;
    const Unsaved left = unsaved();
    if (left.providers || left.secrets || (left.saved_ms != 0 && again.at_ms <= left.saved_ms)) return;
    llm::Secret secrets = again.secrets ? std::move(*again.secrets) : llm::Secret();
    const bool same_keys = secrets.reveal() == st->secrets.reveal();
    if (st->providers_present && *again.providers == st->providers && same_keys) {
      if (st->refused && st->config) {  // a hand edit that was refused, taken back
        st->refused = false;
        st->dirty = true;
        log(Line("ai_again").word("result", "taken_back"));
      }
      return;
    }
    std::optional<llm::Config> cfg = load(*st, *again.providers, secrets);
    if (!cfg) {
      st->refused = true;
      st->dirty = true;
      log(Line("ai_again").word("result", "refused").flag("in_use", st->config.has_value()), LogLevel::Warn);
      return;
    }
    if (!same_keys) st->rejected.clear();
    commit(*st, std::move(*again.providers), std::move(secrets), std::move(*cfg));
    if (st->pages_open) {
      for (const llm::ProviderConfig& p : st->config->providers) {
        if (st->lists.count(p.id) == 0) st->to_list.insert(p.id);
      }
    }
    log(Line("ai_again").word("result", "ready").num("providers", st->config->providers.size())
            .word("preset", st->config->preset).flag("keys", !same_keys));
  });
}

const en::overlay::AiFacts* ai_tick(Shell& s, bool gate_open, en::overlay::Space& space) noexcept {
  const en::overlay::AiFacts* out = nullptr;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    AiState* st = state(s);
    if (st == nullptr) return;
    st->gate_now = gate_open;  // the handle's gate and its events are ai_pump's, every wake
    if (!st->settled) {  // a file with a provider and nobody on Dialogue, as an earlier version left it
      st->settled = true;
      if (talk_provider(*st) == nullptr) (void)settle_jobs(*st);
    }
    // The pages with the providers' tables, just opened: each provider that has not answered this session is asked for
    // its models, and a player with servers of their own has this PC searched for one.
    const bool open = space.watching("providers");
    if (open && !st->pages_open) {
      if (st->config) {
        for (const llm::ProviderConfig& p : st->config->providers) {
          const auto l = st->lists.find(p.id);
          if (l == st->lists.end() || l->second.error != llm::ErrorClass::None) st->to_list.insert(p.id);
        }
      }
    }
    if (open && !st->search_over && !st->searching && where_now(*st) != llm::Where::Cloud &&
        (st->searched_at == 0 || since_ms() - st->searched_at >= kSearchAgainMs)) {
      st->search_wanted = true;
    }
    st->pages_open = open;
    fill_facts(*st);
    out = &st->facts;
  });
  return out;
}

void ai_gate(Shell& s, bool allowed) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    AiState* st = state(s);
    if (st == nullptr) return;
    st->gate_now = allowed;
    if (!st->service || allowed == st->gate) return;
    st->gate = allowed;
    st->service->set_gate_open(allowed);
  });
}

void ai_pump(Shell& s, bool allowed, std::vector<en::proto::LlmEvent>& conversation) noexcept {
  ai_gate(s, allowed);
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    AiState* st = state(s);
    if (st == nullptr) return;
    const std::uint64_t at = since_ms();
    // The calls' record: the client's count of the hour's requests, and the bound they count against.
    const auto bound = static_cast<std::uint32_t>(st->config ? st->config->requests_per_hour : 0);
    const int hour = st->service ? st->service->client().requests_last_hour() : 0;
    s.calls.hour(static_cast<std::uint32_t>(std::max(hour, 0)), bound, at);
    if (!st->service) start_waiting(s, *st);  // the first list or search makes the handle
    if (!st->service) return;
    std::vector<llm::LlmEvent> events;
    st->service->drain(events);
    std::vector<llm::LlmEvent> ends;
    for (llm::LlmEvent& e : events) {
      if (e.kind != en::proto::EventKind::ProbeEnded) s.payloads.event(e);  // AI › Payloads: what streams and what came, every call's (O183)
      if (e.kind == en::proto::EventKind::Ended) ends.push_back(e);  // replies.log's, once its row has taken it
      if (e.kind == en::proto::EventKind::Ended && e.chat) note_title(*st, e.chat->provider, e.chat->model, e.error(), e.chat->message);
      if (e.kind == en::proto::EventKind::Ended && e.pick) note_title(*st, e.pick->provider, e.pick->model, e.error(), {});
      // Each event into the calls' record first (it keeps no text but the pages shown, PV4): the runs' requests and
      // lists are made rows at their first event, the rest were made when sent.
      if (st->selftest && st->selftest->take(e)) {
        const en::core::CallStart start = run_start(*st, e);
        s.calls.event(e, at, &start);
        continue;
      }
      if (e.kind == en::proto::EventKind::ProbeEnded) {  // no call: it asked this PC alone
        if (st->searching == e.id) take_search(*st, e.probe);
        continue;
      }
      if (std::any_of(st->listing.begin(), st->listing.end(), [&](auto& l) { return l.second.take(e); })) {
        const en::core::CallStart start{std::string(), en::proto::CallPurpose::ModelList, std::string()};
        s.calls.event(e, at, &start);
        continue;
      }
      s.calls.event(e, at);
      workshop_llm(s, e);  // Tools › Workshop's newest exchange (workshop.cpp), while Developer views are on
      // The profile editor's drafts (their ids from kDraftRequests, below the conversation's): to its glue.
      if (e.id >= kDraftRequests && e.id < en::core::kConversationRequests) {
        if (e.kind == en::proto::EventKind::Ended) st->live.erase(e.id);
        profiles_llm_event(s, std::move(e));
        continue;
      }
      // The conversation's (its ids from kConversationRequests): to the core, as they came (C10).
      if (e.id >= en::core::kConversationRequests) {
        if (e.kind == en::proto::EventKind::Ended) st->live.erase(e.id);
        conversation.push_back(std::move(e));
      }
    }
    // AI › Payloads: the bodies of the attempts these events name (each kept before its first event), then the join
    // to the record's rows, which took the same events above.
    std::vector<llm::SentBody> bodies;
    st->service->drain_bodies(bodies);
    // The calls' two files (O240; callfiles.hpp), from the same bodies and ends, masked by the same scrub.
    const std::string when = bodies.empty() && ends.empty() ? std::string() : local_time_text();
    const auto scrub = [&s](std::string_view text) { return ai_mask_keys(s, text); };
    for (const llm::SentBody& b : bodies) {
      s.payloads.body(b.id, b.attempt, b.info, b.body);
      post_call_entry(en::shell::CallFile::Requests,
                      en::shell::request_entry(s.calls, scrub, kVersionLabel, when, at, b.id, b.attempt, b.info, b.body));
    }
    for (const llm::LlmEvent& e : ends) {
      // One that failed, by its class (not one let go on purpose): replies.log has the whole, but may not be to hand.
      const llm::ErrorClass error = e.chat ? e.chat->error : e.pick ? e.pick->error : llm::ErrorClass::None;
      if (error != llm::ErrorClass::None && error != llm::ErrorClass::Cancelled) {
        log(Line("llm").word("what", "failed").word("error", llm::to_string(error)).num("id", e.id), LogLevel::Warn);
      }
      post_call_entry(en::shell::CallFile::Replies,
                      en::shell::reply_entry(s.calls, scrub, kVersionLabel, when, at, e));
    }
    s.payloads.sync(s.calls);
    if (st->selftest && !st->selftest->done()) st->selftest->step(*st->service);
    for (auto& [id, list] : st->listing) {
      if (!list.done()) list.step(*st->service);
    }
    if (st->selftest && st->selftest->done() && !st->selftest_logged) {
      st->selftest_logged = true;
      log_selftest(st->selftest->report());
      note_answers(*st, st->selftest->report());
      const bool named = give_names(*st);
      (void)settle_jobs(*st);
      // A server that wanted a name has one now: tried again at once, so that the page tells how the jobs stand.
      if (named && !s.ai_paused && ensure_service(s, *st)) start_selftest(*st);
    }
    end_lists(*st);
    if (!st->selftest || st->selftest->done()) (void)give_names(*st);  // a refusal in play, or a list that came since
    start_waiting(s, *st);
  });
}

bool ai_submit(Shell& s, en::proto::LlmRequest request) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, false, [&] {
    const llm::RequestId id = request.id;
    const std::uint64_t at = since_ms();
    // C4 for own-initiative lines (c4.hpp): a bark slot's request while dormant or gated is refused before it leaves,
    // and counted; the core sends none then, and the model client would send none.
    if (!s.bark_requests.admit(request, s.gate_open, s.dormant)) {
      s.calls.withdraw(id);
      log(Line("llm").word("what", "submit").word("result", "dormant").num("id", id), LogLevel::Warn);
      return false;
    }
    // Pause AI (D15): refused before it leaves; it was no call, so the record keeps no row of it.
    if (s.ai_paused) {
      s.calls.withdraw(id);
      log(Line("llm").word("what", "submit").word("result", "paused").num("id", id));
      return false;
    }
    // A profile draft's row (the conversation's were made from the core's notes, conversation_out).
    if (id >= kDraftRequests && id < en::core::kConversationRequests) {
      const auto* chat = std::get_if<en::proto::ChatRequest>(&request.body);
      s.calls.sent(id, en::core::CallStart{chat != nullptr ? chat->slot : std::string(llm::kDraft),
                                           en::proto::CallPurpose::ProfileDraft, std::string()},
                   at);
    }
    // Tools › Workshop's newest exchange (workshop.cpp), while Developer views are on: the request as it is sent.
    if (const auto* chat = std::get_if<en::proto::ChatRequest>(&request.body); chat != nullptr) {
      const bool draft = id >= kDraftRequests && id < en::core::kConversationRequests;
      workshop_sent(s, request, draft ? en::proto::CallPurpose::ProfileDraft
                                : chat->purpose == en::proto::Purpose::OwnInitiative ? en::proto::CallPurpose::OwnInitiative
                                                                                     : en::proto::CallPurpose::Reply);
    }
    AiState* st = state(s);
    if (st == nullptr || !st->config || !ensure_service(s, *st)) {
      s.calls.not_sent(id, llm::ErrorClass::NoHealthyProvider, at);
      log(Line("llm").word("what", "submit").word("result", "no_service").num("id", id), LogLevel::Warn);
      return false;
    }
    const llm::SubmitResult r = st->service->submit(std::move(request));
    if (r == llm::SubmitResult::Accepted) {
      st->live.insert(id);
    } else {
      s.calls.not_sent(id, r == llm::SubmitResult::Full ? llm::ErrorClass::Dropped : llm::ErrorClass::NoHealthyProvider,
                       at);
    }
    // Words and numbers only: never a message of the request (PV rules).
    log(Line("llm").word("what", "submit").word("result", llm::to_string(r)).num("id", id),
        r == llm::SubmitResult::Accepted ? LogLevel::Debug : LogLevel::Warn);
    return r == llm::SubmitResult::Accepted;
  });
}

std::string ai_redact(Shell& s, std::string_view text) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, std::string("redacted"), [&] {
    std::string out(text);
    const auto replace = [&out](const std::string& value) {
      if (value.size() < 4) return;  // too short to be a key, and would match ordinary words
      for (std::size_t at = out.find(value); at != std::string::npos; at = out.find(value, at)) {
        out.replace(at, value.size(), "redacted");
        at += 8;
      }
    };
    if (const AiState* st = state(s); st != nullptr && st->config) {
      for (const llm::ProviderConfig& p : st->config->providers) {
        if (p.key) replace(p.key->reveal());
        for (const auto& [name, value] : p.secret_headers) replace(value.reveal());
      }
    }
    return llm::redact_credentials(out);
  });
}

std::string ai_mask_keys(Shell& s, std::string_view text) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, std::string(en::proto::kKeyMask), [&] {
    std::string out(text);
    const auto replace = [&out](const std::string& value) {
      if (value.size() < 4) return;  // too short to be a key, and would match ordinary words
      for (std::size_t at = out.find(value); at != std::string::npos; at = out.find(value, at)) {
        out.replace(at, value.size(), en::proto::kKeyMask);
        at += en::proto::kKeyMask.size();
      }
    };
    if (const AiState* st = state(s); st != nullptr && st->config) {
      for (const llm::ProviderConfig& p : st->config->providers) {
        if (p.key) replace(p.key->reveal());
        for (const auto& [name, value] : p.secret_headers) replace(value.reveal());
      }
    }
    return out;
  });
}

std::vector<std::string> ai_own_hosts(Shell& s) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, std::vector<std::string>{}, [&] {
    std::vector<std::string> out;
    if (const AiState* st = state(s); st != nullptr && st->config) {
      for (const llm::ProviderConfig& p : st->config->providers) {
        std::string host = en::shell::report_host(p.base_url);
        if (!host.empty() && llm::shipped_models().find(host) == std::string_view::npos) out.push_back(std::move(host));
      }
    }
    return out;
  });
}

void ai_cancel(Shell& s, en::proto::RequestId id) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    AiState* st = state(s);
    if (st == nullptr || !st->service) return;
    const bool live = st->service->cancel(id);
    log(Line("llm").word("what", "cancel").flag("live", live).num("id", id), LogLevel::Debug);
  });
}

std::string ai_slot_provider(Shell& s, std::string_view slot) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, std::string(), [&] {
    AiState* st = state(s);
    if (st == nullptr || !st->config || !st->files->transport) return std::string();
    const llm::Config& cfg = *st->config;
    const llm::SlotConfig* sc = &cfg.slot(slot);
    if (sc->models.empty()) {
      const auto lender = cfg.borrowed.find(slot);
      sc = &cfg.slot(lender != cfg.borrowed.end() ? std::string_view(lender->second) : llm::kDialogue);
    }
    return sc->models.empty() ? std::string() : sc->models.front().provider;
  });
}

en::proto::NetHealth ai_health(Shell& s) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, en::proto::NetHealth{}, [&] {
    en::proto::NetHealth h;
    AiState* st = state(s);
    if (st == nullptr || !st->config || !st->files->transport) return h;
    const llm::Config& cfg = *st->config;
    const llm::HealthReport health = st->service ? st->service->client().health() : llm::HealthReport{};
    // A slot has a model it can use now (en-proto's NetHealth): a configured provider whose keys resolved, neither
    // cooling nor disabled, and a pair that is not cooling. The first such model of the slot, or none.
    const auto usable = [&](const llm::SlotConfig& slot) -> const llm::ProviderConfig* {
      for (const llm::ModelRef& m : slot.models) {
        const auto p = std::find_if(cfg.providers.begin(), cfg.providers.end(),
                                    [&](const llm::ProviderConfig& c) { return c.id == m.provider; });
        if (p == cfg.providers.end() || !p->keys_resolved()) continue;
        const bool cooling = std::any_of(health.providers.begin(), health.providers.end(), [&](const auto& ph) {
          return ph.id == m.provider && (ph.disabled || ph.cooling_left.count() > 0);
        }) || std::any_of(health.pairs.begin(), health.pairs.end(), [&](const auto& pair) {
          return pair.provider == m.provider && pair.model == m.model && pair.cooling_left.count() > 0;
        });
        if (!cooling) return &*p;
      }
      return nullptr;
    };
    const llm::ProviderConfig* dialogue = usable(cfg.slot(llm::kDialogue));
    h.dialogue = dialogue != nullptr;
    h.dialogue_local = dialogue != nullptr && dialogue->kind == llm::ProviderKind::Local;
    // The decisions slot as en-llm filled it: its own models, or bark_live's where it names none (DESIGN §11.2), and
    // its own budget, which Config::slot would not give for a name it lacks; every known slot is in the map.
    if (const auto d = cfg.slots.find(llm::kDecisions); d != cfg.slots.end()) {
      if (const llm::ProviderConfig* p = usable(d->second)) {
        h.decisions = true;
        const auto& b = d->second.budget;
        h.decisions_first_token_ms = (p->kind == llm::ProviderKind::Local ? b.first_token_local : b.first_token).count();
      }
    }
    return h;
  });
}

void ai_change(Shell& s, en::overlay::Space& space, en::overlay::Space::Change& c) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    AiState* st = state(s);
    if (st == nullptr) return;
    if (c.key == "ai.where") {  // the space checked the value; the facts give the row back what the file holds
      const std::string to = c.value.is_string() ? c.value.get<std::string>() : std::string();
      (void)change_where(*st, to == "own" ? llm::Where::Own : to == "both" ? llm::Where::Both : llm::Where::Cloud);
      return;
    }
    // A job's pick: "slots.<slot>.model", the provider the space names with it, and the model's name where the player
    // typed one: with none the pick is whole (the owner's words of 2026-12-24). No provider either is a reset: the
    // preset's again, or Dialogue's. Neither a model's name nor a provider's id is logged.
    constexpr std::string_view kSuffix = ".model";
    if (c.key.rfind("slots.", 0) != 0 || c.key.size() <= 6 + kSuffix.size() ||
        c.key.compare(c.key.size() - kSuffix.size(), kSuffix.size(), kSuffix) != 0) {
      return;
    }
    const std::string slot = c.key.substr(6, c.key.size() - 6 - kSuffix.size());
    const std::string model = c.value.is_string() ? c.value.get<std::string>() : std::string();
    const auto restore = [&] {  // the job's rows as the configuration has them
      std::string now;
      std::string provider;
      if (st->config) {
        if (const std::vector<llm::ModelRef>& on = models_of(*st->config, slot); !on.empty()) {
          now = on.front().titled ? std::string() : on.front().model;
          provider = on.front().provider;
        }
      }
      space.set_value("slots." + slot + ".model", now);
      space.set_value("slots." + slot + ".provider", provider);
    };
    if (std::find(kShownSlots.begin(), kShownSlots.end(), slot) == kShownSlots.end() || !st->config) {
      restore();
      return;
    }
    llm::ProvidersEdit edit;
    llm::SlotEdit pick;
    pick.slot = slot;
    const std::vector<llm::ModelRef>& on = models_of(*st->config, slot);
    const std::string before = on.empty() ? std::string() : on.front().provider;
    const bool reset = c.provider.empty() && model.empty();
    if (!reset) {
      pick.provider = !c.provider.empty() ? c.provider : before;
      const llm::ProviderConfig* chosen = st->config->provider(pick.provider);
      if (chosen == nullptr) {
        restore();
        return;
      }
      pick.model = model.empty() ? name_to_give(*st, *chosen) : model;
    }
    const char* what = reset ? "job_reset" : pick.provider != before ? "provider" : "model";
    edit.slots.push_back(std::move(pick));
    if (!change_providers(*st, edit, what)) restore();
    if (reset) (void)settle_jobs(*st);  // Dialogue reset with no preset: the first provider again
  });
}

void ai_request(Shell& s, en::overlay::AiRequest& r) noexcept {
  // Pause AI for this session (the space's ai.pause, D15): for the core, in this wake, whether or not the AI files are
  // read yet.
  if (r.kind == ov::AiRequest::Kind::Pause) {
    ai_pause(s, r.on);
    return;
  }
  // "Write lines now" (the space's pools.prebake, PAGES §4.6.2): for the core, in this wake; it reads no AI file.
  if (r.kind == ov::AiRequest::Kind::Prebake) {
    s.prebake_asked = true;
    return;
  }
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    // A key's value, taken out of the request at once and the request's copy overwritten.
    std::optional<llm::Secret> key;
    if (r.kind == ov::AiRequest::Kind::SetKey) {
      key = llm::clean_key(r.key);
      std::fill(r.key.begin(), r.key.end(), '\0');
    }
    AiState* st = state(s);
    if (st == nullptr) return;
    const llm::ProviderConfig* provider = st->config ? st->config->provider(r.id) : nullptr;
    switch (r.kind) {
      case ov::AiRequest::Kind::SelfTest:
        if (s.ai_paused) {  // Pause AI (D15): nothing is sent (the space says kAiPausedSelfTest)
          log(Line("selftest").word("result", "refused").word("why", "paused"));
          return;
        }
        if (!st->config || !ensure_service(s, *st)) return;
        start_selftest(*st);
        return;
      case ov::AiRequest::Kind::ListModels:
        if (s.ai_paused) {  // Pause AI (D15): no provider is asked (the space says kAiPausedModelList)
          log(Line("models_list").word("result", "refused").word("why", "paused"));
          return;
        }
        if (!st->config) return;
        for (const llm::ProviderConfig& p : st->config->providers) {
          if (r.id.empty() || p.id == r.id) st->to_list.insert(p.id);
        }
        start_waiting(s, *st);
        return;
      case ov::AiRequest::Kind::AddOwn: {
        // The space checked the name and the address (en-proto's check_base_url); parse_config checks the result.
        llm::ProvidersEdit edit;
        edit.add.push_back(own_entry(*st, {}, r.name, r.base_url, r.local));
        const llm::Where where = where_now(*st);
        if (where == (r.local ? llm::Where::Cloud : llm::Where::Own)) edit.where = llm::Where::Both;  // seen on the page
        const std::string id = edit.add.front().id;
        if (!change_providers(*st, edit, "add_own")) return;
        (void)settle_jobs(*st);  // the first one does every job at once
        st->to_list.insert(id);
        start_waiting(s, *st);
        return;
      }
      case ov::AiRequest::Kind::UseForAll: {
        if (provider == nullptr) return;
        if (provider->kind == llm::ProviderKind::Cloud) {
          if (const std::string preset = ready_preset(*st, r.id); !preset.empty()) {
            (void)change_providers(*st, llm::all_jobs_as(preset), "all_jobs");
            return;
          }
        }
        (void)change_providers(*st, llm::all_jobs_on(r.id, name_to_give(*st, *provider)), "all_jobs");
        return;
      }
      case ov::AiRequest::Kind::Remove: {
        if (provider == nullptr) return;
        const llm::ProvidersEdit edit = llm::without_provider(
            *st->config, st->files->models ? std::string_view(*st->files->models) : std::string_view(), r.id);
        // Its key goes too, where no provider that stays names it.
        std::vector<llm::ProviderConfig> staying;
        std::vector<llm::ProviderConfig> going;
        for (const llm::ProviderConfig& p : st->config->providers) (p.id == r.id ? going : staying).push_back(p);
        const std::vector<std::string> kept = llm::secret_names(staying);
        const bool here = on_this_pc(*provider);
        if (!change_providers(*st, edit, "remove")) return;
        st->search_over = st->search_over || here;
        st->listed.erase(r.id);
        st->lists.erase(r.id);
        st->to_list.erase(r.id);
        st->rejected.erase(r.id);
        st->refused_title.erase(r.id);
        if (const auto list = st->listing.find(r.id); list != st->listing.end()) {
          list->second.cancel(*st->service);
          st->listing.erase(list);
        }
        for (const std::string& name : llm::secret_names(going)) {
          if (std::find(kept.begin(), kept.end(), name) == kept.end()) (void)edit_key(*st, name, nullptr);
        }
        (void)settle_jobs(*st);  // Dialogue may have lost its provider with it
        return;
      }
      case ov::AiRequest::Kind::SetKey: {
        if (!key) return;
        if (provider == nullptr) {
          // A service EldenNet offers: written to providers.toml with its key, in the same press.
          const auto offer = std::find_if(st->offered.begin(), st->offered.end(),
                                          [&](const llm::ProviderEntry& e) { return e.id == r.id; });
          if (offer == st->offered.end() || (st->config && st->config->provider(r.id) != nullptr)) return;
          llm::ProvidersEdit edit;
          edit.add.push_back(*offer);
          if (where_now(*st) == llm::Where::Own) edit.where = llm::Where::Both;
          if (!change_providers(*st, edit, "add_service")) return;
          provider = st->config->provider(r.id);
          if (provider == nullptr) return;
        }
        // Never a key to an address it would reach in clear text, nor over an environment variable's (the space
        // refused both; checked again here).
        if (en::proto::plain_remote(provider->base_url) || provider->key_ref.rfind("env:", 0) == 0) {
          log(Line("ai_change").word("what", "key").flag("ok", false).word("why", "not_here"), LogLevel::Warn);
          return;
        }
        // Nor to a provider with no key's place that no call has asked one for (its row reads Not needed, D197).
        if (provider->key_ref.empty() && st->rejected.count(r.id) == 0) {
          log(Line("ai_change").word("what", "key").flag("ok", false).word("why", "not_needed"), LogLevel::Warn);
          return;
        }
        std::string name;
        if (provider->key_ref.rfind("secrets:", 0) == 0) {
          name = provider->key_ref.substr(8);
        } else {
          // A provider whose entry had no key's place (a server of the player's own on this PC): it gets its own.
          llm::ProvidersEdit edit;
          edit.key_refs.push_back(llm::KeyRefEdit{r.id, "secrets:" + r.id});
          if (!change_providers(*st, edit, "key_place")) return;
          st->rejected.erase(r.id);
          name = r.id;
        }
        if (!edit_key(*st, name, &*key)) return;
        st->lists.erase(r.id);
        st->to_list.insert(r.id);  // whether the key is taken, its row says as soon as the service has answered
        (void)settle_jobs(*st);
        start_waiting(s, *st);
        return;
      }
      case ov::AiRequest::Kind::ClearKey:
        if (provider == nullptr || provider->key_ref.rfind("secrets:", 0) != 0) return;
        (void)edit_key(*st, provider->key_ref.substr(8), nullptr);
        return;
      case ov::AiRequest::Kind::Pause: return;    // taken above
      case ov::AiRequest::Kind::Prebake: return;  // likewise
    }
  });
}

void ai_pause(Shell& s, bool on) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] { s.pause_asked = on; });
}

bool ai_paused(const Shell& s) noexcept { return s.ai_paused; }

const en::proto::CallsView& ai_calls(const Shell& s) noexcept { return s.calls.view(); }

const en::proto::TracesView& ai_traces(const Shell& s) noexcept { return s.calls.traces(); }

const en::proto::PayloadsView& ai_payloads(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] { s.payloads.sync(s.calls); });
  return s.payloads.view();
}

void ai_pause_taken(Shell& s, bool on) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const bool changed = s.ai_paused != on;
    s.ai_paused = on;
    bool selftest_stopped = false;
    bool list_stopped = false;
    // What runs now would start more calls (the self-test's latency and JSON checks follow its lists): stopped, its
    // steps not done reading Skipped. A list or a request already sent ends as it ends, and is recorded.
    if (AiState* st = g_ai; on && st != nullptr && st->service) {
      if (st->selftest && !st->selftest->done()) {
        st->selftest->cancel(*st->service);
        selftest_stopped = true;
      }
      for (auto& [id, list] : st->listing) {
        list.cancel(*st->service);
        st->to_list.insert(id);  // asked again once AI is resumed
        list_stopped = true;
      }
      st->listing.clear();
    }
    log(Line("ai_pause").flag("on", on).flag("changed", changed).flag("selftest_stopped", selftest_stopped)
            .flag("list_stopped", list_stopped));
  });
}

void ai_test_pause(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    wchar_t buf[8];
    const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_PAUSE", buf, 8);
    if (n != 2 || std::wstring_view(buf, n) != L"on") return;
    log(Line("ai_pause").word("asked", "test").flag("accepted", kProbeBuild));
    if (kProbeBuild) s.pause_asked = true;
  });
}

}  // namespace eldennet
