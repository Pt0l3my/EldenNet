// Changes to providers.toml and secrets.toml from EldenNet's AI pages (edit.hpp).
#include "en/llm/edit.hpp"

#include <algorithm>
#include <set>
#include <sstream>

#include <toml.hpp>

#include "en/proto/base_url.hpp"
#include "en/proto/toml_check.hpp"
#include "en/proto/toml_keep.hpp"

namespace en::llm {

namespace {

constexpr std::size_t kMaxKeyBytes = 1024;

bool valid_name(std::string_view id) {
  if (id.empty() || id.size() > 64) return false;
  return std::all_of(id.begin(), id.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
           c == '.';
  });
}

// A player's text as toml++ reads it, once it has passed the engine's own check (en-proto's toml_check.hpp).
std::optional<toml::table> parse_player(std::string_view text, std::string_view file) {
  if (proto::unsafe_for_toml(text, proto::TomlText::Player)) return std::nullopt;
  toml::parse_result parsed = toml::parse(text, file);
  if (!parsed) return std::nullopt;
  return std::move(parsed).table();
}

const char* json_word(JsonMode m) {
  switch (m) {
    case JsonMode::None: return "none";
    case JsonMode::JsonObject: return "json_object";
    case JsonMode::JsonSchema: return "json_schema";
  }
  return "none";
}

std::string normalised(std::string url) {
  while (!url.empty() && (url.back() == '/' || url.back() == ' ')) url.pop_back();
  while (!url.empty() && url.front() == ' ') url.erase(url.begin());
  return std::string(proto::base_of_pasted(url));  // as parse_config reads it
}

bool known_slot(std::string_view slot) {
  const auto slots = known_slots();
  return slot == kActions || std::find(slots.begin(), slots.end(), slot) != slots.end();
}

// A job's model as its file gives it: nothing where the job has only its title.
std::string given(const ModelRef& m) { return m.titled ? std::string() : m.model; }

std::optional<Flavor> flavor_of(std::string_view word) {
  if (word == "openai") return Flavor::OpenAI;
  if (word == "ollama") return Flavor::Ollama;
  if (word == "llamacpp") return Flavor::LlamaCpp;
  if (word == "lmstudio") return Flavor::LmStudio;
  if (word == "koboldcpp") return Flavor::KoboldCpp;
  return std::nullopt;
}

}  // namespace

EditedText edit_providers(std::string_view text, const ProvidersEdit& edit) {
  EditedText out;
  toml::table root;
  if (!text.empty()) {
    std::optional<toml::table> parsed = parse_player(text, "providers.toml");
    if (!parsed) {
      out.why = "refused";
      return out;
    }
    root = std::move(*parsed);
  } else {
    root.insert_or_assign("schema", 1);
  }
  if (edit.preset) root.insert_or_assign("preset", *edit.preset);
  if (edit.where) root.insert_or_assign("where", std::string(to_string(*edit.where)));

  toml::node* node = root.get("provider");
  if (node == nullptr && !edit.add.empty()) {
    root.insert_or_assign("provider", toml::array{});
    node = root.get("provider");
  }
  toml::array* list = node != nullptr ? node->as_array() : nullptr;
  if (node != nullptr && list == nullptr) {
    out.why = "not_a_table";
    return out;
  }
  auto id_of = [](const toml::node& n) -> std::string {
    const toml::table* t = n.as_table();
    const toml::node* id = t != nullptr ? t->get("id") : nullptr;
    return id != nullptr && id->is_string() ? id->as_string()->get() : std::string();
  };
  for (const std::string& id : edit.remove) {
    if (list == nullptr) {
      out.why = "unknown_id";
      return out;
    }
    const auto at = std::find_if(list->begin(), list->end(), [&](const toml::node& n) { return id_of(n) == id; });
    if (at == list->end()) {
      out.why = "unknown_id";
      return out;
    }
    list->erase(at);
  }
  for (const ProviderEntry& e : edit.add) {
    if (!valid_name(e.id) || (e.base_url.rfind("https://", 0) != 0 && e.base_url.rfind("http://", 0) != 0) ||
        (!e.name.empty() && !valid_provider_name(e.name)) ||
        (!e.key_ref.empty() && e.key_ref.rfind("secrets:", 0) != 0 && e.key_ref.rfind("env:", 0) != 0)) {
      out.why = "bad_entry";
      return out;
    }
    if (std::any_of(list->begin(), list->end(), [&](const toml::node& n) { return id_of(n) == e.id; })) {
      out.why = "duplicate_id";
      return out;
    }
    toml::table t;
    t.insert_or_assign("id", e.id);
    if (!e.name.empty()) t.insert_or_assign("name", e.name);
    t.insert_or_assign("flavor", std::string(to_string(e.flavor)));
    t.insert_or_assign("kind", std::string(to_string(e.kind)));
    t.insert_or_assign("base_url", normalised(e.base_url));
    if (!e.key_ref.empty()) t.insert_or_assign("key_ref", e.key_ref);
    t.insert_or_assign("json_mode", std::string(json_word(e.json_mode)));
    list->push_back(std::move(t));
  }
  if (list != nullptr && list->empty()) {
    root.erase("provider");
    list = nullptr;
  }

  // A [slots.*] entry whose model is on a removed provider goes with it, and a fallback on one alone goes from its entry,
  // so that the file still names only providers it has.
  if (!edit.remove.empty()) {
    if (toml::table* slots = root.get_as<toml::table>("slots")) {
      std::vector<std::string> gone;
      for (auto&& [name, value] : *slots) {
        toml::table* slot = value.as_table();
        if (slot == nullptr) continue;
        const auto on_removed = [&](std::string_view key) {
          const toml::node* p = slot->get(key);
          return p != nullptr && p->is_string() &&
                 std::find(edit.remove.begin(), edit.remove.end(), p->as_string()->get()) != edit.remove.end();
        };
        if (on_removed("provider")) {
          gone.emplace_back(name.str());
        } else if (on_removed("fallback_provider")) {
          slot->erase("fallback");
          slot->erase("fallback_provider");
          if (slot->empty()) gone.emplace_back(name.str());
        }
      }
      for (const std::string& name : gone) slots->erase(name);
      if (slots->empty()) root.erase("slots");
    }
  }
  // A key's place on a provider's entry.
  for (const KeyRefEdit& k : edit.key_refs) {
    if (k.key_ref.rfind("secrets:", 0) != 0 || !valid_name(std::string_view(k.key_ref).substr(8))) {
      out.why = "bad_entry";
      return out;
    }
    toml::table* entry = nullptr;
    if (list != nullptr) {
      for (toml::node& n : *list) {
        if (id_of(n) == k.id) entry = n.as_table();
      }
    }
    if (entry == nullptr) {
      out.why = "unknown_id";
      return out;
    }
    entry->insert_or_assign("key_ref", k.key_ref);
  }

  // A job's provider and model: its [slots.<slot>] provider and model, the rest of the table kept; or the table gone.
  for (const SlotEdit& s : edit.slots) {
    if (!known_slot(s.slot)) {
      out.why = "unknown_slot";
      return out;
    }
    const bool gone = s.provider.empty() && s.model.empty();
    if (!gone && !valid_name(s.provider)) {
      out.why = "bad_entry";
      return out;
    }
    toml::node* slots_node = root.get("slots");
    if (slots_node != nullptr && !slots_node->is_table()) {
      out.why = "not_a_table";
      return out;
    }
    if (gone) {
      if (slots_node != nullptr) {
        toml::table* slots = slots_node->as_table();
        slots->erase(s.slot);
        if (slots->empty()) root.erase("slots");
      }
      continue;
    }
    if (slots_node == nullptr) {
      root.insert_or_assign("slots", toml::table{});
      slots_node = root.get("slots");
    }
    toml::table* slots = slots_node->as_table();
    toml::node* slot_node = slots->get(s.slot);
    if (slot_node != nullptr && !slot_node->is_table()) {
      out.why = "not_a_table";
      return out;
    }
    if (slot_node == nullptr) {
      slots->insert_or_assign(s.slot, toml::table{});
      slot_node = slots->get(s.slot);
    }
    toml::table* slot = slot_node->as_table();
    // A fallback the table gives with no provider of its own follows the job's: kept where it was.
    if (!s.fallback_provider.empty() && s.fallback_provider != s.provider && slot->get("fallback") != nullptr &&
        slot->get("fallback_provider") == nullptr) {
      if (!valid_name(s.fallback_provider)) {
        out.why = "bad_entry";
        return out;
      }
      slot->insert_or_assign("fallback_provider", s.fallback_provider);
    }
    slot->insert_or_assign("provider", s.provider);
    if (s.model.empty()) {
      slot->erase("model");
    } else {
      slot->insert_or_assign("model", s.model);
    }
  }

  // A job's fallback: its [slots.<slot>] fallback and fallback_provider, the rest of the table kept; or both gone.
  for (const FallbackEdit& fb : edit.fallbacks) {
    if (!known_slot(fb.slot)) {
      out.why = "unknown_slot";
      return out;
    }
    if (!fb.model.empty() && !valid_name(fb.provider)) {
      out.why = "bad_entry";
      return out;
    }
    toml::node* slots_node = root.get("slots");
    if (slots_node != nullptr && !slots_node->is_table()) {
      out.why = "not_a_table";
      return out;
    }
    toml::node* slot_node = slots_node != nullptr ? slots_node->as_table()->get(fb.slot) : nullptr;
    if (slot_node != nullptr && !slot_node->is_table()) {
      out.why = "not_a_table";
      return out;
    }
    if (fb.model.empty()) {
      if (slot_node != nullptr) {
        toml::table* slot = slot_node->as_table();
        slot->erase("fallback");
        slot->erase("fallback_provider");
        toml::table* slots = slots_node->as_table();
        if (slot->empty()) slots->erase(fb.slot);
        if (slots->empty()) root.erase("slots");
      }
      continue;
    }
    if (slots_node == nullptr) {
      root.insert_or_assign("slots", toml::table{});
      slots_node = root.get("slots");
    }
    toml::table* slots = slots_node->as_table();
    if (slot_node == nullptr) {
      slots->insert_or_assign(fb.slot, toml::table{});
      slot_node = slots->get(fb.slot);
    }
    toml::table* slot = slot_node->as_table();
    slot->insert_or_assign("fallback", fb.model);
    slot->insert_or_assign("fallback_provider", fb.provider);
  }
  out.text = proto::toml_keep(text, root);
  out.ok = true;
  return out;
}

ProviderEntry own_provider(std::string id, std::string base_url, bool local, std::string name) {
  ProviderEntry e;
  if (name != id) e.name = std::move(name);  // the pages show the id where there is no name
  e.flavor = Flavor::OpenAI;
  e.kind = local ? ProviderKind::Local : ProviderKind::Cloud;
  e.base_url = normalised(std::move(base_url));
  if (e.kind == ProviderKind::Cloud) e.key_ref = "secrets:" + id;
  e.id = std::move(id);
  return e;
}

std::string provider_id(std::string_view name, const std::vector<std::string>& taken) {
  std::string base;
  for (const char c : name) {
    const char low = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    if ((low >= 'a' && low <= 'z') || (low >= '0' && low <= '9')) {
      base += low;
    } else if (!base.empty() && base.back() != '-') {
      base += '-';
    }
    if (base.size() == 28) break;  // room for a number
  }
  while (!base.empty() && base.back() == '-') base.pop_back();
  if (base.empty()) base = "server";
  const auto held = [&](const std::string& id) {
    return std::any_of(taken.begin(), taken.end(), [&](const std::string& t) {
      return t.size() == id.size() && std::equal(t.begin(), t.end(), id.begin(), [](char x, char y) {
               return (x >= 'A' && x <= 'Z' ? static_cast<char>(x + 32) : x) == y;
             });
    });
  };
  std::string id = base;
  for (int n = 2; held(id); ++n) id = base + "-" + std::to_string(n);
  return id;
}

ProvidersEdit all_jobs_as(std::string_view preset) {
  ProvidersEdit edit;
  edit.preset = std::string(preset);
  for (const std::string_view slot : known_slots()) edit.slots.push_back(SlotEdit{std::string(slot), {}, {}, {}});
  edit.slots.push_back(SlotEdit{std::string(kActions), {}, {}, {}});
  return edit;
}

ProvidersEdit jobs_as_they_are(const Config& config) {
  ProvidersEdit edit = all_jobs_as(config.preset);
  for (const auto& [name, slot] : config.slots) {
    if (config.picked.count(name) != 0 && !slot.models.empty()) {
      edit.slots.push_back(SlotEdit{name, slot.models.front().provider, given(slot.models.front()), {}});
    }
    if (config.picked_fallback.count(name) != 0 && slot.models.size() > 1) {
      edit.fallbacks.push_back(FallbackEdit{name, slot.models[1].provider, slot.models[1].model});
    }
  }
  const auto actions = config.reserved.find(kActions);
  if (config.picked.count(kActions) != 0 && actions != config.reserved.end() && !actions->second.empty()) {
    const ModelRef& m = actions->second.front();
    edit.slots.push_back(SlotEdit{std::string(kActions), m.provider, given(m), {}});
  }
  return edit;
}

std::optional<ProvidersEdit> titles_named(const Config& config, std::string_view provider, std::string_view model) {
  ProvidersEdit edit;
  const auto name_it = [&](const std::string& slot, const std::vector<ModelRef>& models) {
    if (config.picked.count(slot) == 0 || models.empty()) return;
    const ModelRef& m = models.front();
    if (m.titled && m.provider == provider) edit.slots.push_back(SlotEdit{slot, m.provider, std::string(model), {}});
  };
  for (const auto& [name, slot] : config.slots) name_it(name, slot.models);
  for (const auto& [name, models] : config.reserved) name_it(name, models);
  if (model.empty() || edit.slots.empty()) return std::nullopt;
  return edit;
}

ProvidersEdit all_jobs_on(std::string_view provider, std::string_view model) {
  ProvidersEdit edit = all_jobs_as("custom");
  edit.slots.push_back(SlotEdit{std::string(kDialogue), std::string(provider), std::string(model), {}});
  return edit;
}

std::optional<ProvidersEdit> jobs_kept_to(const Config& config, ProviderKind kind) {
  const auto fits = [&](const ModelRef& m) {
    const ProviderConfig* p = config.provider(m.provider);
    return p != nullptr && p->kind == kind;
  };
  const std::vector<ModelRef>& talk = config.slot(kDialogue).models;
  if (talk.empty() || !fits(talk.front())) return std::nullopt;
  bool any = false;
  bool of_preset = false;  // one of them is the preset's own choice, so the preset cannot stand
  for (const auto& [name, slot] : config.slots) {
    if (slot.models.empty() || config.borrowed.count(name) != 0) continue;
    if (!fits(slot.models.front())) {
      any = true;
      of_preset = of_preset || config.picked.count(name) == 0;
    } else if (slot.models.size() > 1 && !fits(slot.models[1])) {
      any = true;
      of_preset = of_preset || config.picked_fallback.count(name) == 0;
    }
  }
  if (!any) return std::nullopt;
  ProvidersEdit edit = all_jobs_as(of_preset ? std::string_view("custom") : std::string_view(config.preset));
  for (const auto& [name, slot] : config.slots) {
    if (slot.models.empty() || config.borrowed.count(name) != 0 || !fits(slot.models.front())) continue;
    if (of_preset || config.picked.count(name) != 0) {
      edit.slots.push_back(SlotEdit{name, slot.models.front().provider, given(slot.models.front()), {}});
    }
    if (slot.models.size() > 1 && fits(slot.models[1]) && (of_preset || config.picked_fallback.count(name) != 0)) {
      edit.fallbacks.push_back(FallbackEdit{name, slot.models[1].provider, slot.models[1].model});
    }
  }
  return edit;
}

ProvidersEdit without_provider(const Config& config, std::string_view models_text, std::string_view id) {
  ProvidersEdit edit;
  edit.remove.emplace_back(id);
  bool keeps_preset = config.preset != "custom";
  if (keeps_preset) {
    std::vector<ProviderConfig> staying;
    for (const ProviderConfig& p : config.providers) {
      if (p.id != id) staying.push_back(p);
    }
    try {
      keeps_preset = preset_providers(models_text, config.preset, staying).empty();
    } catch (const ConfigError&) {
      keeps_preset = false;
    }
    if (!keeps_preset) edit.preset = "custom";
  }
  // Each job of its own choosing, or the preset's that goes: written with its provider named, or gone with it. An entry
  // may name no provider (the file's only one, or the preset's), so its own text does not tell.
  for (const auto& [name, slot] : config.slots) {
    if (slot.models.empty() || config.borrowed.count(name) != 0) continue;
    if (keeps_preset && config.picked.count(name) == 0 && config.picked_fallback.count(name) == 0) continue;
    const ModelRef& first = slot.models.front();
    if (first.provider == id) {
      edit.slots.push_back(SlotEdit{name, {}, {}, {}});
      continue;
    }
    if (!keeps_preset || config.picked.count(name) != 0) {
      edit.slots.push_back(SlotEdit{name, first.provider, given(first), {}});
    }
    if (slot.models.size() < 2) continue;
    const bool stands = slot.models[1].provider != id;
    edit.fallbacks.push_back(FallbackEdit{name, stands ? slot.models[1].provider : std::string(),
                                          stands ? slot.models[1].model : std::string()});
  }
  return edit;
}

std::vector<std::string> preset_ids(std::string_view models_text) {
  std::vector<std::string> out;
  const std::optional<toml::table> root = parse_player(models_text, "models.toml");
  if (!root) return out;
  const toml::table* presets = root->get_as<toml::table>("preset");
  if (presets == nullptr) return out;
  for (auto&& [name, value] : *presets) {
    if (value.is_table()) out.emplace_back(name.str());
  }
  return out;
}

std::vector<ProviderEntry> preset_providers(std::string_view models_text, std::string_view preset,
                                            const std::vector<ProviderConfig>& have) {
  const std::optional<toml::table> root = parse_player(models_text, "models.toml");
  if (!root) throw ConfigError("models.toml", "fails its checks");
  const toml::table* presets = root->get_as<toml::table>("preset");
  const toml::table* table = presets != nullptr ? presets->get_as<toml::table>(preset) : nullptr;
  if (table == nullptr) throw ConfigError("models.toml", "has no preset \"" + std::string(preset) + "\"");

  std::vector<std::pair<std::string, const toml::table*>> named;
  if (const toml::table* one = table->get_as<toml::table>("provider")) {
    named.emplace_back(std::string(preset), one);
  } else if (const toml::table* several = table->get_as<toml::table>("providers")) {
    for (auto&& [name, value] : *several) {
      if (const toml::table* spec = value.as_table()) named.emplace_back(std::string(name.str()), spec);
    }
  }
  if (named.empty()) throw ConfigError("models.toml", "preset." + std::string(preset) + " names no provider");

  std::vector<ProviderEntry> out;
  for (const auto& [name, spec] : named) {
    const std::optional<std::string> url = spec->get_as<std::string>("base_url") != nullptr
                                               ? std::optional<std::string>(spec->get_as<std::string>("base_url")->get())
                                               : std::nullopt;
    const std::optional<Flavor> flavor =
        spec->get_as<std::string>("flavor") != nullptr ? flavor_of(spec->get_as<std::string>("flavor")->get())
                                                       : std::nullopt;
    std::optional<ProviderKind> kind;
    if (const toml::value<std::string>* k = spec->get_as<std::string>("kind")) {
      kind = k->get() == "local" ? ProviderKind::Local : ProviderKind::Cloud;
    }
    // Matched as parse_config matches it: by base_url where the preset gives one, else by kind and flavour.
    const bool matched = std::any_of(have.begin(), have.end(), [&](const ProviderConfig& p) {
      if (url) return p.base_url == normalised(*url);
      return (!kind || p.kind == *kind) && (!flavor || p.flavor == *flavor);
    });
    if (matched) continue;
    if (!url) {
      throw ConfigError("models.toml", "preset." + std::string(preset) + "'s provider \"" + name +
                                           "\" has no base_url: the local probe finds it");
    }
    ProviderEntry e;
    e.id = name;
    if (const toml::value<std::string>* shown = spec->get_as<std::string>("name");
        shown != nullptr && valid_provider_name(shown->get())) {
      e.name = shown->get();
    }
    e.flavor = flavor.value_or(Flavor::OpenAI);
    e.base_url = normalised(*url);
    const bool loopback = proto::is_loopback_host(proto::host_of_url(e.base_url));
    e.kind = kind.value_or(loopback ? ProviderKind::Local : ProviderKind::Cloud);
    if (e.kind == ProviderKind::Cloud) e.key_ref = "secrets:" + name;
    out.push_back(std::move(e));
  }
  return out;
}

std::string service_name(std::string_view models_text, std::string_view base_url) {
  for (const std::string& preset : preset_ids(models_text)) {
    try {
      for (const ProviderEntry& e : preset_providers(models_text, preset, {})) {
        if (e.base_url == base_url) return e.name;
      }
    } catch (const ConfigError&) {
      continue;  // a preset that names no address
    }
  }
  return {};
}

std::vector<std::string> unused_providers(const Config& config) {
  std::set<std::string, std::less<>> used;
  for (const auto& [name, slot] : config.slots) {
    for (const ModelRef& m : slot.models) used.insert(m.provider);
  }
  for (const auto& [name, models] : config.reserved) {
    for (const ModelRef& m : models) used.insert(m.provider);
  }
  std::vector<std::string> out;
  for (const ProviderConfig& p : config.providers) {
    if (used.count(p.id) == 0) out.push_back(p.id);
  }
  return out;
}

std::vector<std::string> secret_names(const std::vector<ProviderConfig>& providers) {
  std::vector<std::string> out;
  auto take = [&](const std::string& ref) {
    if (ref.rfind("secrets:", 0) == 0 && ref.size() > 8) out.push_back(ref.substr(8));
  };
  for (const ProviderConfig& p : providers) {
    take(p.key_ref);
    for (const std::string& ref : p.unresolved_refs) take(ref);
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

EditedSecrets edit_secrets(std::string_view text, std::string_view name, const Secret* value) {
  EditedSecrets out;
  if (!valid_name(name)) {
    out.why = "bad_name";
    return out;
  }
  toml::table root;
  if (!text.empty()) {
    std::optional<toml::table> parsed = parse_player(text, "secrets.toml");
    if (!parsed) {
      out.why = "refused";
      return out;
    }
    root = std::move(*parsed);
  }
  toml::node* node = root.get("keys");
  if (node == nullptr) {
    root.insert_or_assign("keys", toml::table{});
    node = root.get("keys");
  }
  toml::table* keys = node->as_table();
  if (keys == nullptr) {
    out.why = "not_a_table";
    return out;
  }
  if (value != nullptr) {
    keys->insert_or_assign(name, value->reveal());
  } else {
    keys->erase(name);
  }
  std::ostringstream written;
  written << root << "\n";
  std::string made = written.str();
  out.text = Secret(std::move(made));
  // The stream's own buffer held the keys too: overwrite it before it goes.
  std::string left = written.str();
  std::fill(left.begin(), left.end(), '\0');
  written.str(left);
  std::fill(left.begin(), left.end(), '\0');
  // toml++'s nodes hold the keys as well: overwritten before `root` goes at the end of this function.
  for (auto&& [key, held] : *keys) {
    if (toml::value<std::string>* s = held.as_string()) std::fill(s->get().begin(), s->get().end(), '\0');
  }
  out.ok = true;
  return out;
}

std::vector<std::string> keys_set(std::string_view secrets_text) {
  std::vector<std::string> out;
  std::optional<toml::table> root = parse_player(secrets_text, "secrets.toml");
  if (!root) return out;
  if (toml::table* keys = root->get_as<toml::table>("keys")) {
    for (auto&& [name, value] : *keys) {
      if (toml::value<std::string>* s = value.as_string()) {
        if (!s->get().empty()) out.emplace_back(name.str());
        std::fill(s->get().begin(), s->get().end(), '\0');
      }
    }
  }
  return out;
}

std::optional<Secret> clean_key(std::string_view typed) {
  while (!typed.empty() && (typed.front() == ' ' || typed.front() == '\t' || typed.front() == '\r' ||
                            typed.front() == '\n')) {
    typed.remove_prefix(1);
  }
  while (!typed.empty() && (typed.back() == ' ' || typed.back() == '\t' || typed.back() == '\r' ||
                            typed.back() == '\n')) {
    typed.remove_suffix(1);
  }
  if (typed.empty() || typed.size() > kMaxKeyBytes) return std::nullopt;
  for (const char c : typed) {
    const auto u = static_cast<unsigned char>(c);
    if (u <= 0x20 || u == 0x7F) return std::nullopt;
  }
  return Secret(std::string(typed));
}

}  // namespace en::llm
