// The checks record (checks.hpp; WHY§689, WHY§752).
#include "en/core/checks.hpp"

#include <algorithm>
#include <array>
#include <toml.hpp>

#include "../content/schema.hpp"
#include "id_toml.hpp"

namespace en::core {

namespace {

using namespace schema;

constexpr std::array<std::string_view, 7> kStatuses = {"frostbite",  "poison",  "scarlet_rot", "sleep",
                                                       "hemorrhage", "madness", "death_blight"};

// A kind key: a slug, or two parts joined by ':' (a prefix and a slug or a row number).
bool kind_key(std::string_view s) {
  if (s.empty() || s.size() > 64) return false;
  const std::size_t colon = s.find(':');
  const auto part = [](std::string_view p) {
    return !p.empty() && std::all_of(p.begin(), p.end(), [](char c) {
      return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
  };
  if (colon == std::string_view::npos) return part(s);
  return part(s.substr(0, colon)) && part(s.substr(colon + 1)) && s.find(':', colon + 1) == std::string_view::npos;
}

class Reader {
 public:
  Reader(const ContentFile& f, Errors& errors) : check_(f.path, errors) {}

  // One entry: `verified`, `evidence`, `note`, and in `[s1]` the `chr_type` values.
  Verification entry(const toml::node& n, const std::string& at, std::vector<std::uint8_t>* chr_types = nullptr) {
    const auto* t = n.as_table();
    if (t == nullptr) {
      check_.error(n, at, "must be a table");
      return {};
    }
    for (auto&& [k, v] : *t) {
      const std::string key(k.str());
      const std::string path = at + "." + key;
      if (key == "verified") {
        if (!v.is_boolean()) check_.error(v, path, "must be true or false");
      } else if (key == "evidence") {
        const auto* a = v.as_array();
        if (a == nullptr || !std::all_of(a->begin(), a->end(), [](const toml::node& e) {
              return e.is_string() && !e.as_string()->get().empty();
            })) {
          check_.error(v, path, "must be an array of strings");
        }
      } else if (key == "note") {
        if (!v.is_string()) check_.error(v, path, "must be a string");
      } else if (key == "chr_type" && chr_types != nullptr) {
        const auto* a = v.as_array();
        if (a == nullptr) {
          check_.error(v, path, "must be an array of whole numbers from 0 to 255");
          continue;
        }
        for (const toml::node& e : *a) {
          const auto* i = e.as_integer();
          if (i == nullptr || i->get() < 0 || i->get() > 255) {
            check_.error(e, path, "must be an array of whole numbers from 0 to 255");
            break;
          }
          chr_types->push_back(static_cast<std::uint8_t>(i->get()));
        }
      } else {
        check_.error(v, at, "has an unknown key " + shown(key));
      }
    }
    return read_verification(*t, at, check_);
  }

  // A table of entries keyed by a kind key or, for `s8.status`, a status's name.
  void keyed(const toml::node& n, const std::string& at, std::map<std::string, Verification, std::less<>>& out,
             bool statuses) {
    const auto* t = n.as_table();
    if (t == nullptr) {
      check_.error(n, at, "must be a table");
      return;
    }
    for (auto&& [k, v] : *t) {
      const std::string key(k.str());
      const bool ok = statuses ? std::find(kStatuses.begin(), kStatuses.end(), key) != kStatuses.end() : kind_key(key);
      if (!ok) {
        check_.error(v, at, statuses ? "has a key that is no status of DESIGN §9.9" : "has a key that is no kind key");
        continue;
      }
      out.emplace(key, entry(v, at + "." + key));
    }
  }

  // A table whose keys are fixed: each found key's entry goes to its slot.
  template <std::size_t N>
  void fixed(const toml::node& n, const std::string& at, const std::array<std::string_view, N>& keys,
             const std::array<Verification*, N>& slots, const std::array<std::vector<std::uint8_t>*, N>& chr = {}) {
    const auto* t = n.as_table();
    if (t == nullptr) {
      check_.error(n, at, "must be a table");
      return;
    }
    for (auto&& [k, v] : *t) {
      const auto it = std::find(keys.begin(), keys.end(), k.str());
      if (it == keys.end()) {
        check_.error(v, at, "has an unknown key " + shown(k.str()));
        continue;
      }
      const auto i = static_cast<std::size_t>(it - keys.begin());
      *slots[i] = entry(v, at + "." + std::string(k.str()), chr[i]);
    }
  }

  Checker& check() { return check_; }

 private:
  Checker check_;
};

std::optional<ChecksRecord> read_record(const ContentFile& f, Errors& errors) {
  const std::optional<toml::table> t = schema::parse(f, kContentFileMaxBytes, errors);
  if (!t) return std::nullopt;
  Reader r(f, errors);
  ChecksRecord rec;
  std::string stem = f.path.substr(kChecksFolder.size());
  stem = stem.substr(0, stem.size() - 5);  // ".toml"
  bool has_schema = false;
  for (auto&& [k, v] : *t) {
    const std::string key(k.str());
    if (key == "schema") {
      has_schema = true;
      if (const auto* i = v.as_integer(); i == nullptr || i->get() != 1) r.check().error(v, "schema", "must be 1");
    } else if (key == "build") {
      const auto* s = v.as_string();
      if (s == nullptr || s->get() != stem) {
        r.check().error(v, "build", "must be the build's key, as the file's name gives it");
      } else {
        rec.build = s->get();
      }
    } else if (key == "s3") {
      const auto* s3 = v.as_table();
      if (s3 == nullptr) {
        r.check().error(v, "s3", "must be a table");
        continue;
      }
      for (auto&& [k3, v3] : *s3) {
        if (k3.str() == "observer") {
          rec.s3_observer = r.entry(v3, "s3.observer");
        } else if (k3.str() == "detector") {
          r.keyed(v3, "s3.detector", rec.s3_detector, false);
        } else {
          r.check().error(v3, "s3", "has an unknown key " + shown(k3.str()));
        }
      }
    } else if (key == "s7") {
      r.fixed<3>(v, "s7", {"npc_last_hit_by", "team_pairs", "turned"},
                 {&rec.s7_npc_last_hit_by, &rec.s7_team_pairs, &rec.s7_turned});
    } else if (key == "s8") {
      const auto* s8 = v.as_table();
      if (s8 == nullptr) {
        r.check().error(v, "s8", "must be a table");
        continue;
      }
      for (auto&& [k8, v8] : *s8) {
        if (k8.str() == "status") {
          r.keyed(v8, "s8.status", rec.s8_status, true);
        } else if (k8.str() == "sleep") {
          r.keyed(v8, "s8.sleep", rec.s8_sleep, false);
        } else {
          r.check().error(v8, "s8", "has an unknown key " + shown(k8.str()));
        }
      }
    } else if (key == "conceal") {
      r.fixed<2>(v, "conceal", {"crouching", "invisible"}, {&rec.conceal_crouching, &rec.conceal_invisible});
    } else if (key == "s1") {
      r.fixed<2>(v, "s1", {"invader", "spirit_summon"}, {&rec.s1_invader, &rec.s1_spirit_summon},
                 {&rec.invader_chr_types, &rec.spirit_summon_chr_types});
    } else {
      r.check().error(v, "(top)", "has an unknown key " + shown(key));
    }
  }
  if (!has_schema) errors.add(f.path, 0, "schema: is missing");
  if (rec.build.empty() && !t->contains("build")) errors.add(f.path, 0, "build: is missing");
  return rec;
}

bool holds(const std::map<std::string, Verification, std::less<>>& m, std::string_view key, Realm realm) {
  const auto it = m.find(key);
  return it != m.end() && it->second.holds(realm);
}

}  // namespace

proto::Expected<Checks, std::vector<ContentError>> Checks::parse(std::span<const ContentFile> others) {
  std::vector<ContentError> problems;
  Errors errors(problems);
  Checks out;
  for (const ContentFile& f : others) {
    if (f.path.rfind(kChecksFolder, 0) != 0) continue;
    const std::string_view name = std::string_view(f.path).substr(kChecksFolder.size());
    if (name.find('/') != std::string_view::npos || name.size() <= 5 || name.substr(name.size() - 5) != ".toml") {
      errors.add(f.path, 0, "is not a checks record: checks/<build>.toml");
      continue;
    }
    if (auto rec = read_record(f, errors)) out.records_.push_back(std::move(*rec));
  }
  errors.finish();
  if (!problems.empty()) return proto::Unexpected{std::move(problems)};
  return out;
}

const ChecksRecord& Checks::record(std::string_view build) const noexcept {
  for (const ChecksRecord& r : records_) {
    if (r.build == build) return r;
  }
  return empty_;
}

bool Checks::passed(std::string_view build, std::string_view check, Realm realm) const noexcept {
  return core::passed(record(build), check, realm);
}

bool passed(const ChecksRecord& r, std::string_view check, Realm realm) noexcept {
  const auto after = [&](std::string_view prefix) -> std::optional<std::string_view> {
    if (check.substr(0, prefix.size()) != prefix) return std::nullopt;
    return check.substr(prefix.size());
  };
  if (check == "s3.observer") return r.s3_observer.holds(realm);
  if (const auto k = after("s3.detector.")) return holds(r.s3_detector, *k, realm);
  if (check == "s7.npc_last_hit_by") return r.s7_npc_last_hit_by.holds(realm);
  if (check == "s7.team_pairs") return r.s7_team_pairs.holds(realm);
  if (check == "s7.turned") return r.s7_turned.holds(realm);
  if (const auto k = after("s8.status.")) return holds(r.s8_status, *k, realm);
  if (const auto k = after("s8.sleep.")) return holds(r.s8_sleep, *k, realm);
  if (check == "conceal.crouching") return r.conceal_crouching.holds(realm);
  if (check == "conceal.invisible") return r.conceal_invisible.holds(realm);
  if (check == "s1.invader") return r.s1_invader.holds(realm);
  if (check == "s1.spirit_summon") return r.s1_spirit_summon.holds(realm);
  return false;  // a check the record has no place for: unknown, so held
}

}  // namespace en::core
