#pragma once
// Changes to providers.toml and secrets.toml (ARCH §11.1, §11.4, §11.5) made from EldenNet's AI pages: the preset in
// use, the providers a preset names, the providers no job uses, and the keys. Each edit takes the file's text and
// gives the new one, or why not in our own words: never a key, never the file's text. Every other key and table of the
// file is kept with its value. providers.toml keeps the player's comments and layout too (en-proto's toml_keep.hpp);
// secrets.toml does not, since toml++ writes its table again so that no copy of a key is left in memory. The caller
// checks the result with parse_config before it relies on it, and writes it beside the file and renames it over.
//
// A preset never holds a key (O88): the providers it names are written to providers.toml with a key_ref of their
// own, `secrets:<id>`, and the key goes to secrets.toml under that name, written only through edit_secrets.
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/llm/config.hpp"
#include "en/llm/secret.hpp"

namespace en::llm {

// One provider of providers.toml as the pages write it: the endpoint and where its key is, with the defaults of
// ARCH §11.1 for the rest (requests at once by kind, the reasoning switch and headers left to the player's file).
struct ProviderEntry {
  std::string id;
  Flavor flavor = Flavor::OpenAI;
  ProviderKind kind = ProviderKind::Cloud;
  std::string base_url;
  std::string key_ref;                       // "secrets:<id>" for a cloud provider; empty for none
  JsonMode json_mode = JsonMode::JsonSchema;  // PAGES §4.6.2's default
  std::string name = {};                      // as the player calls it; empty: none written, and the pages show the id

  bool operator==(const ProviderEntry&) const = default;
};

// A job's provider and model as the pages choose them (PAGES §4.5's `[slots.<slot>]` rows): the slot's `provider` and
// `model` written, any fallback the player's file gives it kept where it is. A provider with no model is whole: the
// `model` key goes, and the job has its title (config.hpp's ModelRef). With neither, the slot's table is removed, so the
// preset's models hold again ("Reset to preset").
struct SlotEdit {
  std::string slot;      // a slot in use (known_slots()), or Actions'
  std::string provider;  // the provider's id, which providers.toml has; empty with no model: [slots.<slot>] removed
  std::string model;     // as the player wrote it; empty: none given
  // With a provider: the provider the slot's fallback is on now. Where the table gives a fallback and names no
  // fallback_provider, that fallback would follow the job to a new provider; this one is written as its
  // fallback_provider instead, so that it stays where it was. Empty, or the provider itself: nothing written.
  std::string fallback_provider;

  bool operator==(const SlotEdit&) const = default;
};

// A job's fallback as the pages choose it (PAGES §4.5's `[slots.<slot>]` `fallback` and `fallback_provider`): both
// written, the provider always named so that the fallback stays where it is when the job moves; the rest of the table
// kept, and the table made when there is none (its model then the preset's, which the caller checks the job has). An
// empty model removes both keys, and the table with them when nothing else is left, so the preset's fallback holds
// again.
struct FallbackEdit {
  std::string slot;      // a slot in use (known_slots())
  std::string provider;  // with a model: the fallback's provider's id, which providers.toml has
  std::string model;     // empty: the slot's fallback and fallback_provider removed

  bool operator==(const FallbackEdit&) const = default;
};

// Where a provider's key is kept, set on its entry: `secrets:<name>`, for a key the pages set on a provider whose entry
// had none (a server of the player's own on this PC).
struct KeyRefEdit {
  std::string id;
  std::string key_ref;

  bool operator==(const KeyRefEdit&) const = default;
};

struct ProvidersEdit {
  std::optional<std::string> preset;  // providers.toml's preset ("custom" or a preset of models.toml)
  std::vector<ProviderEntry> add;     // appended, each once: an id providers.toml has already is refused
  // By id, with every [slots.*] entry whose model is on one of them; a slot whose fallback alone is loses the fallback.
  std::vector<std::string> remove;
  std::vector<SlotEdit> slots;        // made after the rest, in order
  std::vector<KeyRefEdit> key_refs;   // likewise
  std::vector<FallbackEdit> fallbacks;  // after the slots, in order
  std::optional<Where> where = {};      // providers.toml's `where`
};

struct EditedText {
  bool ok = false;
  std::string text;
  // When not ok: "refused" (the file's text fails its checks: it is never written over), "not_a_table",
  // "duplicate_id", "unknown_id", "bad_entry", "unknown_slot".
  std::string why;
};

// A provider of the player's own, from AI › Models and servers' form: an OpenAI-compatible endpoint (ARCH §11.1's
// default flavour), local when it is reached by http:// on this PC or the home network (one request at once, no key's
// place: this PC's may take one on its row, the home network's never), and cloud otherwise, its key then in
// secrets:<id>. `base_url` is as en-proto's check_base_url wrote it.
[[nodiscard]] ProviderEntry own_provider(std::string id, std::string base_url, bool local, std::string name = {});

// The id of a provider the pages add, made from what the player calls it: small letters, digits and single dashes, at
// most 32, numbered when one of `taken` (compared without case: provider ids and the names keys are kept under) has it
// already: "Storeroom PC" is "storeroom-pc", then "storeroom-pc-2". A name with nothing to keep is "server".
[[nodiscard]] std::string provider_id(std::string_view name, const std::vector<std::string>& taken);

// Every job on one provider: the preset "custom", every [slots.*] in use gone but Dialogue's, which names it, so that
// each other job borrows it; `model` empty where none is named. For the first server of a player who has no model yet, and for one who moves from a cloud
// service to a server of their own.
[[nodiscard]] ProvidersEdit all_jobs_on(std::string_view provider, std::string_view model);

// Every job as the preset has it: the preset written, every [slots.*] in use gone. Its providers are the caller's to
// add (preset_providers).
[[nodiscard]] ProvidersEdit all_jobs_as(std::string_view preset);

// The jobs as they are, preset, picks and fallbacks, as the edit that brings them back once they have changed: for the
// player who tries the other choice of `where` and returns.
[[nodiscard]] ProvidersEdit jobs_as_they_are(const Config& config);

// Every job that has only its title on `provider` given a model's name there: for a server that refuses a name it does
// not know. The jobs that follow Dialogue follow it still. Nothing when no job of the player's file is titled there.
[[nodiscard]] std::optional<ProvidersEdit> titles_named(const Config& config, std::string_view provider,
                                                        std::string_view model);

// Every job kept to one kind of provider, the kind Conversation's is of: a job (or a fallback) on the other kind loses
// its own pick, and has the preset's model or Conversation's again. Nothing when none is on the other kind, or when
// Conversation is, or has no model: its new model is the caller's to choose (all_jobs_on, all_jobs_as).
[[nodiscard]] std::optional<ProvidersEdit> jobs_kept_to(const Config& config, ProviderKind kind);

// A provider taken out with what depends on it, so that the file still reads: the preset, when it needs that provider,
// becomes "custom", with the models it gave the jobs on other providers written as theirs.
[[nodiscard]] ProvidersEdit without_provider(const Config& config, std::string_view models_text, std::string_view id);

// providers.toml's text with `edit` made; an empty text makes a new file (`schema = 1` and the edit).
[[nodiscard]] EditedText edit_providers(std::string_view text, const ProvidersEdit& edit);

// The presets models.toml defines, by id (toml++ keeps a table's keys in order); none when it has none or fails its
// checks.
[[nodiscard]] std::vector<std::string> preset_ids(std::string_view models_text);

// The providers the preset names that none of `have` matches (as parse_config matches them: by base_url where the
// preset gives one, else by kind and flavour), as entries to add: each named as the preset names it (its one
// `provider = { ... }` by the preset's id), with its key in secrets:<id> when it is a cloud one. Throws ConfigError
// for a preset models.toml lacks, and for a provider the preset gives no base_url and `have` does not match (a local
// preset's, which the local probe fills: later work).
[[nodiscard]] std::vector<ProviderEntry> preset_providers(std::string_view models_text, std::string_view preset,
                                                          const std::vector<ProviderConfig>& have);

// What a preset of models.toml calls the service at `base_url` ("OpenRouter"), for a provider whose entry has no name;
// empty when none names it.
[[nodiscard]] std::string service_name(std::string_view models_text, std::string_view base_url);

// The providers no slot names, for its model or its fallback, the reserved slots included: in providers.toml's order.
[[nodiscard]] std::vector<std::string> unused_providers(const Config& config);

// The secrets.toml names `providers` refer to (key_ref and header values "secrets:NAME").
[[nodiscard]] std::vector<std::string> secret_names(const std::vector<ProviderConfig>& providers);

struct EditedSecrets {
  bool ok = false;
  Secret text;      // the new file's text, which holds every key: never logged, shown or kept in a std::string
  std::string why;  // when not ok: "refused", "not_a_table", "bad_name"
};

// secrets.toml's text with the key `name` set to `value`, or removed when `value` is null; an empty text makes a new
// file. A name is a provider id's form (1 to 64 letters, digits, '_', '-' or '.').
[[nodiscard]] EditedSecrets edit_secrets(std::string_view text, std::string_view name, const Secret* value);

// The names secrets.toml holds a key under (a non-empty string), by name; none when it fails its checks. For the
// pages' key rows, which say only whether a key is set.
[[nodiscard]] std::vector<std::string> keys_set(std::string_view secrets_text);

// A key as the player typed it: surrounding spaces and line ends taken off. Nothing when what is left is empty, longer
// than 1024 bytes, or holds a control character or a space.
[[nodiscard]] std::optional<Secret> clean_key(std::string_view typed);

}  // namespace en::llm
