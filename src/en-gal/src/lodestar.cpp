// Lodestar's finder and its numbers-only report (lodestar.hpp; proposal 0005 §6.2, §11).
#include "en/gal/lodestar.hpp"

#include <algorithm>
#include <cstring>
#include <map>
#include <set>
#include <string_view>
#include <utility>

#include "code.hpp"
#include "en/gal/fd4.hpp"
#include "en/gal/image_bytes.hpp"
#include "en/gal/layout_look.hpp"
#include "en/gal/lodestar_trial.hpp"
#include "en/gal/resolve.hpp"
#include "en/gal/roles.hpp"
#include "en/gal/rtti.hpp"
#include "en/gal/x86.hpp"
#include "en/proto/watch.hpp"

namespace en::gal::lodestar {

namespace {

constexpr std::size_t kMaxListed = 64;

std::set<std::uint32_t> accepted_hits(const fd4::Result& result) {
  std::set<std::uint32_t> out;
  for (const fd4::Site& s : result.sites) {
    if (!s.refused) out.insert(s.hit);
  }
  return out;
}

}  // namespace

Found find(const ImageInfo& image, const ByteSource& source, std::uint64_t file_size, const derive::Leads& leads,
           const RecipeSet& recipes, const Builds* builds, const Catalogue* ids) {
  Found out;
  // ---- What the image holds under each lead's name: counts only ----
  {
    const Catalogue none;
    out.lead_classes = Namer(image, source, leads, ids != nullptr ? *ids : none).lead_classes();
  }
  // ---- The image ----
  out.image.has_version = image.version.has_value();
  if (image.version) out.image.file_version = image.version->file_version;
  out.image.time_date_stamp = image.time_date_stamp;
  out.image.size_of_image = image.size_of_image;
  out.image.file_size = file_size;
  out.image.sections = image.sections.size();
  out.image.functions = image.functions.size();
  if (builds != nullptr) {
    const auto gated = gate(image, *builds);
    out.image.known_build = gated.has_value();
    if (!gated) out.image.gate_problem = gated.error().problem;
  } else {
    out.image.gate_problem = GateProblem::UnknownBuild;
  }

  // ---- The derivation, as R0 ran it: the classes, the groups' table, and the pattern for the comparison ----
  derive::Options options;
  options.file_size = file_size;
  const derive::Result derived = derive::derive(image, source, leads, options);
  for (const derive::VtableSetResult& set : derived.sets) {
    ClassFound c;
    c.label = set.label;
    c.status = set.status;
    c.type_descriptor = set.type_descriptor;
    c.classes = set.classes;
    c.vtables = set.primary;
    std::sort(c.vtables.begin(), c.vtables.end());
    if (c.vtables.size() > kMaxListed) c.vtables.resize(kMaxListed);
    out.classes.push_back(std::move(c));
  }
  out.table.status = derived.group.status;
  if (!derived.group.candidates.empty()) {
    const derive::GroupCandidate& g = derived.group.candidates.front();
    out.table.rva = g.at;
    out.table.entries = g.entries;
    out.table.stride = g.stride;
    out.table.name_offset = g.name_offset;
    out.table.wide = g.wide;
    out.table.index = g.index;
  }

  // ---- The accessor's shape ----
  const RecipeSpec* recipe = recipes.find(roles::kAccessorRecipeId);
  if (recipe == nullptr) return out;
  AccessorFound& a = out.accessor;
  a.recipe = true;
  const ImageBytes img(image, source);
  fd4::Config config;
  config.code = recipe->section;
  config.path_suffix = recipe->path_suffix;
  const fd4::Result by_shape = fd4::find(img, recipe->accessor(), config);
  a.hits = by_shape.hits;
  a.sites = by_shape.sites.size();
  a.expect = a.hits < recipe->expect_min ? Expect::Below : a.hits > recipe->expect_max ? Expect::Above : Expect::Within;
  std::map<std::uint32_t, StaticFound> statics;
  std::set<std::uint32_t> class_objects;
  std::set<std::uint32_t> getters;
  std::map<std::uint32_t, std::set<std::uint32_t>> statics_of_class;  // by class object
  std::map<std::uint32_t, std::set<std::uint32_t>> classes_of_static;
  for (const fd4::Site& s : by_shape.sites) {
    if (s.refused) {
      const auto reason = static_cast<std::size_t>(*s.refused);
      if (reason < a.refused.size()) ++a.refused[reason];
      continue;
    }
    ++a.accepted;
    StaticFound& one = statics[s.static_slot];
    one.rva = s.static_slot;
    if (one.sites == 0) one.class_object = s.class_object;
    ++one.sites;
    if (one.witnesses.size() < kMaxSiteWitnesses) one.witnesses.push_back(s.hit);
    class_objects.insert(s.class_object);
    getters.insert(s.getter);
    statics_of_class[s.class_object].insert(s.static_slot);
    classes_of_static[s.static_slot].insert(s.class_object);
  }
  for (const auto& [object, slots] : statics_of_class) a.shared_class_objects += slots.size() > 1 ? 1 : 0;
  for (const auto& [slot, objects] : classes_of_static) a.shared_statics += objects.size() > 1 ? 1 : 0;
  a.statics_found = statics.size();
  a.class_objects = class_objects.size();
  for (const auto& [rva, one] : statics) {
    if (a.statics.size() >= kMaxStaticsReported) break;
    a.statics.push_back(one);
  }
  for (const std::uint32_t g : getters) {
    if (a.getters.size() >= kMaxListed) break;
    a.getters.push_back(g);
  }

  // ---- The accessor's other shapes: what each reaches that the accessor's own sites do not ----
  for (const RecipeSpec& other : recipes.recipes) {
    if (other.kind != RecipeKind::Accessor || other.id == roles::kAccessorRecipeId) continue;
    VariantFound v;
    v.label = other.id;
    fd4::Config c;
    c.code = other.section;
    c.path_suffix = other.path_suffix;
    const fd4::Result r = fd4::find(img, other.accessor(), c);
    v.hits = r.hits;
    v.expect = v.hits < other.expect_min ? Expect::Below : v.hits > other.expect_max ? Expect::Above : Expect::Within;
    std::map<std::uint32_t, StaticFound> reached;
    for (const fd4::Site& site : r.sites) {
      if (site.refused) {
        const auto reason = static_cast<std::size_t>(*site.refused);
        if (reason < v.refused.size()) ++v.refused[reason];
        continue;
      }
      ++v.accepted;
      StaticFound& one = reached[site.static_slot];
      one.rva = site.static_slot;
      if (one.sites == 0) one.class_object = site.class_object;
      ++one.sites;
      if (one.witnesses.size() < kMaxSiteWitnesses) one.witnesses.push_back(site.hit);
    }
    v.statics_found = reached.size();
    for (auto& [rva, one] : reached) {
      const auto known = statics.find(rva);
      if (known != statics.end()) {
        ++v.known;
        v.agreeing += known->second.class_object == one.class_object ? 1 : 0;
        continue;
      }
      // A new static's class object must be its own: one that another static has, of any shape, is counted.
      const auto shared = statics_of_class.find(one.class_object);
      const bool taken = shared != statics_of_class.end() && (shared->second.size() > 1 || *shared->second.begin() != rva);
      v.shared_class_objects += taken ? 1 : 0;
      statics_of_class[one.class_object].insert(rva);
      if (v.statics.size() < kMaxListed) v.statics.push_back(std::move(one));
    }
    a.variants.push_back(std::move(v));
  }

  // ---- The withdrawn pattern, in memory only: do the two accept the same sites? ----
  if (derived.fd4.idiom) {
    a.pattern = true;
    fd4::Config old = config;
    old.code = ".text";  // the derivation cuts and counts it there
    const fd4::Result by_pattern = fd4::find(img, *derived.fd4.idiom, old);
    a.pattern_hits = by_pattern.hits;
    const std::set<std::uint32_t> p = accepted_hits(by_pattern);
    const std::set<std::uint32_t> s = accepted_hits(by_shape);
    a.pattern_accepted = p.size();
    for (const std::uint32_t hit : s) {
      if (p.count(hit) != 0) {
        ++a.both;
      } else {
        ++a.only_shape;
      }
    }
    a.only_pattern = p.size() - a.both;
    // The sites the pattern alone accepts: why the shape does not stand there, and the statics only they load.
    const SectionCopy* text = img.named(config.code);
    std::set<std::uint32_t> pattern_statics;
    std::map<std::pair<std::uint8_t, std::uint8_t>, std::uint64_t> why;
    std::map<std::uint32_t, StaticFound> extra;
    for (const fd4::Site& site : by_pattern.sites) {
      if (site.refused) continue;
      pattern_statics.insert(site.static_slot);
      if (s.count(site.hit) != 0 || text == nullptr) continue;
      const std::optional<shape::Mismatch> miss = shape::mismatch_at(img, *text, recipe->shape, site.hit);
      if (miss) ++why[{miss->step, static_cast<std::uint8_t>(miss->differs)}];
      if (statics.count(site.static_slot) != 0) continue;  // a static the shape's own sites load too
      StaticFound& one = extra[site.static_slot];
      one.rva = site.static_slot;
      if (one.sites == 0) one.class_object = site.class_object;
      ++one.sites;
      if (one.witnesses.size() < kMaxSiteWitnesses) one.witnesses.push_back(site.hit);
    }
    a.pattern_statics = pattern_statics.size();
    for (const auto& [key, count] : why) {
      a.only_pattern_why.push_back(Why{key.first, static_cast<shape::Differs>(key.second), count});
    }
    for (auto& [rva, one] : extra) {
      if (a.only_pattern_statics.size() >= kMaxListed) break;
      a.only_pattern_statics.push_back(std::move(one));
    }
  }
  return out;
}

std::vector<StaticFound> all_statics(const AccessorFound& accessor) {
  std::vector<StaticFound> out = accessor.statics;
  std::set<std::uint32_t> seen;
  for (const StaticFound& s : out) seen.insert(s.rva);
  for (const VariantFound& v : accessor.variants) {
    for (const StaticFound& s : v.statics) {
      if (seen.insert(s.rva).second) out.push_back(s);
    }
  }
  return out;
}

// ---- The namer ----

struct Namer::State {
  struct Lead {
    std::uint32_t id = 0;
    std::string label;
    bool listed = false;  // the catalogue holds it as an active static
  };
  enum Match : std::uint8_t { kExact, kImp, kBase, kRelated };
  struct Accepts {
    std::size_t lead = 0;
    Match match = kExact;
  };
  std::uint64_t base = 0;
  std::uint64_t size = 0;
  std::vector<Lead> leads;
  std::map<std::uint32_t, bool> vtables;                   // every table of methods of the walk: is it a class's primary one?
  std::multimap<std::uint32_t, Accepts> accepts;           // by table of methods: the leads its class answers
  // By a [statics] lead's label: the primary tables of methods of the classes of its name (1) or its name with Imp (2).
  std::map<std::string, std::map<std::uint32_t, int>, std::less<>> static_leads;
  std::vector<LeadClasses> classes;
};

namespace {

std::uint32_t count_text(const ImageBytes& img, const std::string& needle) {
  std::uint32_t n = 0;
  for (const SectionCopy& c : img.sections()) {
    // SAFETY: a byte vector's storage seen as characters, its own length.
    const auto* begin = reinterpret_cast<const char*>(c.bytes.data());
    const std::string_view hay(begin, c.bytes.size());
    for (std::size_t at = hay.find(needle); at != std::string_view::npos; at = hay.find(needle, at + 1)) ++n;
  }
  return n;
}

}  // namespace

Namer::Namer(const ImageInfo& image, const ByteSource& source, const derive::Leads& leads, const Catalogue& ids)
    : state_(std::make_unique<State>()) {
  State& st = *state_;
  st.base = image.image_base;
  st.size = image.size_of_image;
  const ImageBytes img(image, source);
  const rtti::Walk walk = rtti::walk(img);
  // Each class of the walk by its innermost name, compared here and kept nowhere.
  std::map<std::uint32_t, std::string> name_of;  // by type descriptor
  const auto name = [&](std::uint32_t td) -> const std::string& {
    auto it = name_of.find(td);
    if (it == name_of.end()) it = name_of.emplace(td, derive::innermost_class(img, td).value_or(std::string())).first;
    return it->second;
  };
  for (const rtti::Vtable& v : walk.vtables) {
    const rtti::Locator& loc = walk.locators[v.locator];
    st.vtables[v.rva] = loc.offset == 0 && !name(loc.type_descriptor).empty();
  }
  for (const derive::NamedLead& lead : leads.singletons) {
    const IdEntry* id = ids.find(lead.label, true);
    State::Lead l;
    l.listed = id != nullptr && id->kind == IdKind::Static && id->status == IdStatus::Active;
    l.id = l.listed ? id->number : 0;
    l.label = l.listed ? id->label : lead.label;
    const std::size_t index = st.leads.size();
    st.leads.push_back(l);
    LeadClasses c;
    c.label = l.label;
    c.id = l.id;
    const std::string imp = lead.name + "Imp";
    std::set<std::uint32_t> exact_tds, imp_tds, related_tds;
    for (const rtti::Locator& loc : walk.locators) {
      const std::string& n = name(loc.type_descriptor);
      if (n == lead.name) {
        exact_tds.insert(loc.type_descriptor);
      } else if (n == imp) {
        imp_tds.insert(loc.type_descriptor);
      } else if (n.find(lead.name) != std::string::npos) {
        related_tds.insert(loc.type_descriptor);
      }
    }
    c.related = static_cast<std::uint32_t>(related_tds.size());
    c.named = static_cast<std::uint32_t>(exact_tds.size());
    c.named_imp = static_cast<std::uint32_t>(imp_tds.size());
    std::set<std::uint32_t> counted;
    for (const rtti::Vtable& v : walk.vtables) {
      const rtti::Locator& loc = walk.locators[v.locator];
      if (loc.offset != 0) continue;
      std::optional<State::Match> match;
      if (exact_tds.count(loc.type_descriptor) != 0) {
        match = State::kExact;
      } else if (imp_tds.count(loc.type_descriptor) != 0) {
        match = State::kImp;
      } else {
        for (const std::uint32_t b : loc.bases) {
          if (exact_tds.count(b) != 0 || imp_tds.count(b) != 0) match = State::kBase;
        }
      }
      // A class under a longer name answers only for a lead the image has no class of its own name for.
      if (!match && exact_tds.empty() && imp_tds.empty() && related_tds.count(loc.type_descriptor) != 0) {
        match = State::kRelated;
        st.accepts.emplace(v.rva, State::Accepts{index, *match});
        continue;  // not counted among the lead's own tables of methods
      }
      if (!match) continue;
      if (counted.insert(v.rva).second) ++c.vtables;
      st.accepts.emplace(v.rva, State::Accepts{index, *match});
    }
    for (const char* form : {".?AV", ".?AU"}) {
      c.texts += count_text(img, std::string(form) + lead.name + "@");
      c.texts += count_text(img, std::string(form) + imp + "@");
    }
    st.classes.push_back(std::move(c));
  }
  for (const derive::StaticLead& lead : leads.statics) {
    if (lead.rtti.empty()) continue;
    const std::size_t cut = lead.rtti.rfind("::");
    const std::string inner = cut == std::string::npos ? lead.rtti : lead.rtti.substr(cut + 2);
    const std::string imp = inner + "Imp";
    std::map<std::uint32_t, int>& tables = st.static_leads[lead.label];
    for (const rtti::Vtable& v : walk.vtables) {
      const rtti::Locator& loc = walk.locators[v.locator];
      if (loc.offset != 0) continue;
      const std::string& n = name(loc.type_descriptor);
      if (n == inner) {
        tables[v.rva] = 1;
      } else if (n == imp) {
        tables[v.rva] = 2;
      }
    }
  }
}

Namer::~Namer() = default;

int Namer::static_lead_class(std::string_view label, std::uint32_t vtable) const {
  const auto lead = state_->static_leads.find(label);
  if (lead == state_->static_leads.end()) return 0;
  const auto table = lead->second.find(vtable);
  return table == lead->second.end() ? 0 : table->second;
}

std::uint32_t Namer::static_lead_tables(std::string_view label) const {
  const auto lead = state_->static_leads.find(label);
  return lead == state_->static_leads.end() ? 0 : static_cast<std::uint32_t>(lead->second.size());
}

const std::vector<LeadClasses>& Namer::lead_classes() const noexcept { return state_->classes; }

InstancesFound Namer::pass(const ByteSource& live, const AccessorFound& accessor, const ReadWord& read_word) const {
  const State& st = *state_;
  InstancesFound out;
  const auto in_image = [&](std::uint64_t va) { return va >= st.base && va - st.base < st.size; };
  struct Hit {
    std::uint32_t slot = 0;
    std::uint32_t vtable = 0;
  };
  std::vector<std::array<std::vector<Hit>, 4>> hits(st.leads.size());  // by lead, by how it matched
  const std::vector<StaticFound> statics = all_statics(accessor);
  for (std::size_t n = 0; n < statics.size(); ++n) {
    const StaticFound& s = statics[n];
    // A static only a variant reaches: what it holds is said for itself, whatever it is.
    out.held.push_back(NewStatic{s.rva, Holds::Nothing, 0, false});
    NewStatic* fresh = &out.held.back();
    ++out.tried;
    std::array<std::byte, 8> raw{};
    std::uint64_t instance = 0;
    if (live.read(s.rva, raw)) std::memcpy(&instance, raw.data(), 8);
    if (instance == 0) {
      ++out.null;
      continue;
    }
    // An object the game keeps inside its own image is read through the image's view, as the slot was; one on the
    // heap through the caller's guarded read.
    std::optional<std::uint64_t> word;
    if (in_image(instance)) {
      ++out.in_image;
      std::array<std::byte, 8> first{};
      if (live.read(instance - st.base, first)) {
        std::uint64_t v = 0;
        std::memcpy(&v, first.data(), 8);
        word = v;
      }
    } else if (read_word) {
      word = read_word(instance);
    }
    if (!word) {
      ++out.unread;
      fresh->holds = Holds::Unread;
      continue;
    }
    const std::uint32_t rva = in_image(*word) ? static_cast<std::uint32_t>(*word - st.base) : 0;
    const auto known = rva != 0 ? st.vtables.find(rva) : st.vtables.end();
    if (known == st.vtables.end() || !known->second) {
      ++out.unclassed;
      fresh->holds = Holds::Unclassed;
      continue;
    }
    ++out.classed;
    const auto range = st.accepts.equal_range(rva);
    fresh->holds = Holds::Classed;
    fresh->vtable = rva;
    fresh->lead = range.first != range.second;
    for (auto it = range.first; it != range.second; ++it) {
      hits[it->second.lead][it->second.match].push_back(Hit{s.rva, rva});
    }
  }
  // The statics only a variant reaches, apart: the same findings, where a reviewer looks for them first.
  for (std::size_t n = accessor.statics.size(); n < out.held.size(); ++n) out.new_statics.push_back(out.held[n]);
  for (std::size_t i = 0; i < st.leads.size(); ++i) {
    ++out.leads;
    const State::Lead& lead = st.leads[i];
    // The class itself (by its name, or its name with Imp) before a class that only derives from it.
    std::vector<Hit> own = hits[i][State::kExact];
    own.insert(own.end(), hits[i][State::kImp].begin(), hits[i][State::kImp].end());
    const bool by_base = own.empty() && !hits[i][State::kBase].empty();
    const bool by_related = own.empty() && !by_base;
    const std::vector<Hit>& chosen = by_base ? hits[i][State::kBase] : by_related ? hits[i][State::kRelated] : own;
    const Hit first = chosen.empty() ? Hit{}
                                     : *std::min_element(chosen.begin(), chosen.end(),
                                                         [](const Hit& a, const Hit& b) { return a.slot < b.slot; });
    if (!lead.listed) {
      ++out.unlisted;
      out.others.push_back(OtherLead{lead.label, static_cast<std::uint32_t>(chosen.size()), first.slot, first.vtable});
      continue;
    }
    ManagerFound m;
    m.label = lead.label;
    m.id = lead.id;
    if (!chosen.empty()) {
      m.status = chosen.size() == 1 ? derive::Status::Derived : derive::Status::Ambiguous;
      m.rva = first.slot;
      m.vtable = first.vtable;
      m.by_base = by_base;
      m.by_related = by_related;
      m.imp = !by_base && !by_related && hits[i][State::kExact].empty();
      for (std::size_t k = 0; k < statics.size(); ++k) {
        if (statics[k].rva != m.rva) continue;
        m.sites = statics[k].sites;
        m.witnesses = statics[k].witnesses;
        m.variant = k >= accessor.statics.size();
      }
    }
    out.named += m.status == derive::Status::Derived ? 1 : 0;
    out.ambiguous += m.status == derive::Status::Ambiguous ? 1 : 0;
    out.managers.push_back(std::move(m));
  }
  std::sort(out.managers.begin(), out.managers.end(),
            [](const ManagerFound& a, const ManagerFound& b) { return a.id < b.id; });
  return out;
}

std::vector<std::uint32_t> Namer::vtables(std::uint32_t id) const {
  std::vector<std::uint32_t> out;
  for (const auto& [rva, accepts] : state_->accepts) {
    if (state_->leads[accepts.lead].listed && state_->leads[accepts.lead].id == id) out.push_back(rva);
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::vector<std::uint32_t> Namer::primary_tables() const {
  std::vector<std::uint32_t> out;
  for (const auto& [rva, primary] : state_->vtables) {
    if (primary) out.push_back(rva);
  }
  return out;  // the map's order: ascending
}

std::vector<Namer::LeadTable> Namer::lead_tables() const {
  std::vector<LeadTable> out;
  for (const auto& [rva, accepts] : state_->accepts) {
    const State::Lead& lead = state_->leads[accepts.lead];
    out.push_back(LeadTable{rva, lead.listed ? lead.id : 0, lead.label});
  }
  return out;
}

namespace {

void recount(InstancesFound& held) {
  held.named = 0;
  held.ambiguous = 0;
  for (const ManagerFound& m : held.managers) {
    held.named += m.status == derive::Status::Derived ? 1 : 0;
    held.ambiguous += m.status == derive::Status::Ambiguous ? 1 : 0;
  }
}

// What the searches found for a manager goes with it from pass to pass.
void keep_searches(ManagerFound& m, const ManagerFound& before) {
  m.search_found = before.search_found;
  m.search_runs = before.search_runs;
  m.search_candidates = before.search_candidates;
  m.search_checked = before.search_checked;
  m.search_unreadable = before.search_unreadable;
  m.search_objects = before.search_objects;
  m.search_slots = before.search_slots;
  m.search_refs = before.search_refs;
  m.in_data = before.in_data;
  m.in_data_rva = before.in_data_rva;
}

}  // namespace

void set_by_search(InstancesFound& held, std::uint32_t id, const SlotSearchResult& result) {
  for (ManagerFound& m : held.managers) {
    if (m.id != id) continue;
    ++m.search_runs;
    m.search_candidates = result.candidates;
    m.search_checked = result.checked;
    m.search_unreadable = result.unreadable;
    // A run that finds nothing after one that found something does not undo it: the earlier slots stay reported.
    if (result.slots.empty() && m.search_found != 0) continue;
    m.search_found = static_cast<std::uint32_t>(result.slots.size());
    m.search_objects = result.objects;
    m.search_slots = result.slots;
    std::sort(m.search_slots.begin(), m.search_slots.end());
    if (m.search_slots.size() > 16) m.search_slots.resize(16);
    if (result.slots.empty()) continue;
    if (m.status == derive::Status::Derived && !m.by_search) continue;  // a static of the accessor's holds it
    m.status = result.objects == 1 ? derive::Status::Derived : derive::Status::Ambiguous;
    m.rva = m.search_slots.front();
    m.vtable = result.vtable;
    m.by_search = true;
    m.variant = false;
    m.by_base = false;
    m.by_related = false;
    m.imp = false;
    m.sites = 0;
    m.witnesses.clear();
    m.pass = held.passes;
  }
  recount(held);
}

void set_search_refs(InstancesFound& held, std::uint32_t id, const std::vector<std::uint32_t>& counts,
                     const std::vector<std::vector<std::uint32_t>>& places) {
  for (ManagerFound& m : held.managers) {
    if (m.id != id || counts.size() != m.search_slots.size() || places.size() != counts.size()) continue;
    m.search_refs = counts;
    if (!m.by_search || m.status != derive::Status::Derived || counts.empty()) continue;
    const std::size_t best =
        static_cast<std::size_t>(std::max_element(counts.begin(), counts.end()) - counts.begin());  // the first of equals
    m.rva = m.search_slots[best];
    m.sites = counts[best];
    m.witnesses = places[best];
    if (m.witnesses.size() > kMaxSiteWitnesses) m.witnesses.resize(kMaxSiteWitnesses);
  }
}

std::vector<References> references(const ImageInfo& image, const ByteSource& source, std::string_view section,
                                   std::span<const std::uint32_t> rvas, std::size_t max) {
  std::vector<References> out(rvas.size());
  if (rvas.empty()) return out;
  const ImageBytes img(image, source);
  const SectionCopy* text = img.named(section);
  if (text == nullptr || text->bytes.size() < 8) return out;
  const std::size_t size = text->bytes.size();
  const auto limit = static_cast<std::uint32_t>(text->rva + size);
  std::vector<std::uint32_t> last(rvas.size(), 0);
  // Every place where four bytes, read as a displacement from the instruction's end, lead to a slot (the end is
  // right after them, or after an immediate of 1, 2 or 4 bytes); then the instruction that holds them, looked for a
  // few bytes back and read as the resolver reads a witness.
  for (std::size_t p = 0; p + 4 <= size; ++p) {
    std::int32_t disp = 0;
    std::memcpy(&disp, text->bytes.data() + p, 4);
    const std::int64_t reach = static_cast<std::int64_t>(text->rva) + static_cast<std::int64_t>(p) + 4 + disp;
    for (std::size_t k = 0; k < rvas.size(); ++k) {
      const std::int64_t gap = static_cast<std::int64_t>(rvas[k]) - reach;
      if (gap != 0 && gap != 1 && gap != 2 && gap != 4) continue;
      // The instruction that holds those four bytes. First by reading on from the start of the function they lie
      // in, which keeps to the instructions' own borders; where that does not arrive at them (data among the code),
      // by the longest reading a few bytes back (a reading that leaves a prefix off is an instruction too).
      const auto here = static_cast<std::uint32_t>(text->rva + p);
      std::optional<std::uint32_t> found;
      const auto refers = [&](std::uint32_t at) {
        const std::optional<x86::Instruction> insn = code::detail::step(*text, at, limit);
        if (!insn || !insn->rip_relative || insn->disp_size != 4 || at + insn->disp_at != here) return false;
        const std::optional<std::uint32_t> to = code::rip_target(img, *text, code::Decoded{at, *insn});
        return to && *to == rvas[k];
      };
      for (std::uint32_t at = code::sync_point(image, *text, here); at <= here;) {
        const std::optional<x86::Instruction> insn = code::detail::step(*text, at, limit);
        if (!insn || insn->length == 0) break;
        if (at + insn->length > here) {
          if (refers(at)) found = at;
          break;
        }
        at += insn->length;
      }
      for (std::uint32_t back = 4; !found && back >= 1 && back <= p; --back) {
        if (refers(here - back)) found = here - back;
      }
      if (!found || (out[k].count != 0 && *found == last[k])) continue;
      last[k] = *found;
      ++out[k].count;
      if (out[k].places.size() < max) out[k].places.push_back(*found);
    }
  }
  return out;
}

void set_in_data(InstancesFound& held, std::uint32_t id, std::uint32_t count, std::uint32_t first) {
  for (ManagerFound& m : held.managers) {
    if (m.id != id) continue;
    m.in_data = count;
    m.in_data_rva = count != 0 ? first : 0;
  }
}

InstancesFound name_instances(const ImageInfo& image, const ByteSource& live, const AccessorFound& accessor,
                              const derive::Leads& leads, const Catalogue& ids, const ReadWord& read_word) {
  return Namer(image, live, leads, ids).pass(live, accessor, read_word);
}

void merge(InstancesFound& held, const InstancesFound& later) {
  const std::uint32_t pass = held.passes + 1;
  std::vector<ManagerFound> managers = std::move(held.managers);
  // The counts and what each static held are the fullest pass's: a pass made as the game closes finds most statics
  // empty and is not what the round found.
  const bool fuller = held.passes == 0 || later.null <= held.null;
  InstancesFound before;
  if (!fuller) before = std::move(held);
  held = later;
  if (!fuller) {
    held.tried = before.tried;
    held.null = before.null;
    held.unread = before.unread;
    held.in_image = before.in_image;
    held.unclassed = before.unclassed;
    held.classed = before.classed;
    held.others = std::move(before.others);
    held.new_statics = std::move(before.new_statics);
    held.held = std::move(before.held);
  }
  held.passes = pass;
  for (ManagerFound& m : held.managers) {
    const auto it = std::find_if(managers.begin(), managers.end(), [&](const ManagerFound& o) { return o.id == m.id; });
    if (it == managers.end()) {
      if (m.status == derive::Status::Derived) m.pass = pass;
      continue;
    }
    if (it->status == derive::Status::Derived && it->by_search && m.status == derive::Status::Derived) {
      // A pass names what the search named first: the accessor's static with its sites is the stronger finding
      // (the search can run in the moment between a save loading and the next pass).
      m.pass = pass;
      keep_searches(m, *it);
    } else if (it->status == derive::Status::Derived) {
      m = *it;  // named once, named for the round
    } else if (m.status == derive::Status::Derived) {
      m.pass = pass;
      keep_searches(m, *it);
    } else if (it->by_search) {
      m = *it;  // the search found two objects of its class: that stands until a pass names it
    } else {
      keep_searches(m, *it);
    }
  }
  recount(held);
}

namespace {

std::string hex(std::uint32_t v) {
  static constexpr char kDigits[] = "0123456789ABCDEF";
  std::string out;
  do {
    out.insert(out.begin(), kDigits[v & 0xF]);
    v >>= 4;
  } while (v != 0);
  return "0x" + out;
}

std::string hex_list(const std::vector<std::uint32_t>& values) {
  std::string out = "[";
  for (std::size_t i = 0; i < values.size(); ++i) out += (i != 0 ? ", " : "") + hex(values[i]);
  return out + "]";
}

template <typename T>
std::string word_list(const std::vector<T>& words) {
  std::string out = "[";
  for (std::size_t i = 0; i < words.size(); ++i) out += std::string(i != 0 ? ", " : "") + "\"" + to_string(words[i]) + "\"";
  return out + "]";
}

std::string quoted_list(const std::vector<std::string>& texts) {
  std::string out = "[";
  for (std::size_t i = 0; i < texts.size(); ++i) out += std::string(i != 0 ? ", " : "") + "\"" + texts[i] + "\"";
  return out + "]";
}

}  // namespace

DraftTable draft_table(const Found& found, const Catalogue& ids, const TableProvenance& provenance,
                       const ImageInfo& image, const ByteSource& source) {
  // What was found, as entries; the catalogue's labels, numbers and kinds.
  std::vector<ItemEntry> entries;
  if (found.instances) {
    for (const ManagerFound& m : found.instances->managers) {
      if (m.status != derive::Status::Derived) continue;
      ItemEntry e;
      e.label = m.label;
      e.id = m.id;
      e.kind = IdKind::Static;
      e.rva = m.rva;
      // A static of the accessor's is given by two recipes that agree; one the search found, by its instance alone.
      e.found_by = m.by_search ? std::vector<Recipe>{Recipe::InstanceClass}
                               : std::vector<Recipe>{Recipe::Accessor, Recipe::InstanceClass};
      e.witnesses = m.witnesses;
      if (e.witnesses.size() > kMaxWitnesses) e.witnesses.resize(kMaxWitnesses);
      e.checks = m.by_search ? std::vector<ItemCheck>{ItemCheck::Class}
                             : std::vector<ItemCheck>{ItemCheck::Agree, ItemCheck::Class};
      entries.push_back(std::move(e));
    }
  }
  for (const InvariantFound& v : found.invariants) {
    const IdEntry* id = ids.find(v.label, true);
    if (id == nullptr || id->kind != IdKind::Static || id->status != IdStatus::Active || id->number != v.id) continue;
    ItemEntry e;
    e.label = id->label;
    e.id = id->number;
    e.kind = IdKind::Static;
    e.rva = v.rva;
    e.found_by = {Recipe::Invariant};
    e.witnesses = v.witnesses;
    if (e.witnesses.size() > kMaxWitnesses) e.witnesses.resize(kMaxWitnesses);
    entries.push_back(std::move(e));
  }
  for (const ClassFound& c : found.classes) {
    const IdEntry* id = ids.find(c.label, true);
    if (c.status != derive::Status::Derived || c.vtables.empty() || id == nullptr || id->kind != IdKind::Class ||
        id->status != IdStatus::Active) {
      continue;
    }
    ItemEntry e;
    e.label = id->label;
    e.id = id->number;
    e.kind = IdKind::Class;
    e.vtables = c.vtables;
    std::sort(e.vtables.begin(), e.vtables.end());
    if (e.vtables.size() > kMaxVtables) e.vtables.resize(kMaxVtables);
    e.found_by = {Recipe::Class};
    entries.push_back(std::move(e));
  }
  if (found.table.status == derive::Status::Derived && found.table.entries != 0) {
    for (const IdEntry& id : ids.entries()) {
      if (id.kind != IdKind::Table || id.status != IdStatus::Active) continue;
      ItemEntry e;
      e.label = id.label;
      e.id = id.number;
      e.kind = IdKind::Table;
      e.rva = found.table.rva;
      e.stride = found.table.stride;
      e.count = found.table.entries;
      e.found_by = {Recipe::Table};
      entries.push_back(std::move(e));
      break;  // the catalogue's first table is the task groups'
    }
  }
  std::sort(entries.begin(), entries.end(), [](const ItemEntry& a, const ItemEntry& b) { return a.id < b.id; });

  DraftTable out;
  out.text = "[provenance]\nmethod = \"own-derivation\"\ntool = \"" + provenance.tool + "\"\ntool_sha256 = \"" +
             provenance.tool_sha256 + "\"\nround = \"" + provenance.round + "\"\ndate = \"" + provenance.date + "\"\n";
  if (!provenance.leads.empty()) out.text += "leads = " + quoted_list(provenance.leads) + "\n";
  for (ItemEntry& e : entries) {
    // Each entry against the image, as a start will check it: first its placement alone, then each witness.
    ItemEntry bare = e;
    bare.witnesses.clear();
    if (!check_item(image, source, bare).ok()) {
      ++out.left_out;
      continue;
    }
    e.checks.insert(e.checks.begin(), ItemCheck::Placement);
    std::vector<std::uint32_t> standing;
    for (const std::uint32_t w : e.witnesses) {
      bare.witnesses = {w};
      if (check_item(image, source, bare).ok()) {
        standing.push_back(w);
      } else {
        ++out.witnesses_dropped;
      }
    }
    e.witnesses = std::move(standing);
    if (!e.witnesses.empty()) e.checks.push_back(ItemCheck::Witness);
    std::sort(e.checks.begin(), e.checks.end());
    out.text += "\n[item." + e.label + "]\nid = " + std::to_string(e.id) + "\nkind = \"" + to_string(e.kind) + "\"\n";
    if (e.kind == IdKind::Class) {
      out.text += "vtables = " + hex_list(e.vtables) + "\n";
    } else {
      out.text += "rva = " + hex(e.rva) + "\n";
    }
    if (e.kind == IdKind::Table) {
      out.text += "stride = " + std::to_string(e.stride) + "\ncount = " + std::to_string(e.count) + "\n";
    }
    out.text += "found_by = " + word_list(e.found_by) + "\n";
    if (!e.witnesses.empty()) out.text += "witnesses = " + hex_list(e.witnesses) + "\n";
    out.text += "checks = " + word_list(e.checks) + "\nstatus = \"lead\"\n";
    ++out.entries;
  }
  return out;
}

bool complete(const Found& found) {
  const AccessorFound& a = found.accessor;
  if (!a.recipe || a.expect != Expect::Within || a.accepted == 0) return false;
  if (a.shared_class_objects != 0 || a.shared_statics != 0) return false;
  return !a.pattern || a.only_shape == 0;
}

// ---- The report: schema 18, kind `lodestar`. No key takes a pattern, and there is no free string. ----

namespace {

using report::Key;
using report::Type;
using report::Writer;

constexpr std::array<std::string_view, 7> kStatus = {"derived",    "ambiguous",  "refused", "missing",
                                                     "not_unique", "needs_slot", "depends"};
constexpr std::array<std::string_view, 4> kGate = {"known", "no_version", "unknown_build", "fingerprint_differs"};
constexpr std::array<std::string_view, 3> kExpect = {"within", "below", "above"};
constexpr std::array<std::string_view, 4> kDiffers = {"narrow", "other_register", "other", "undecodable"};
constexpr std::array<std::string_view, 4> kHolds = {"nothing", "unread", "unclassed", "classed"};
constexpr std::array<std::string_view, 6> kWordKinds = {"zero", "small", "vtable", "image", "heap", "other"};
// Augur's kinds of the thirty-fourth round's rows (WorldEvent's kinds from 1), in our own words.
constexpr std::array<std::string_view, 6> kTalkEventWords = {"none", "talk_started", "talk_ended", "line_started",
                                                             "line_ended", "talk_free"};
// The thirty-sixth round's words: what a word named a character by, how an episode ended by the round's own rule
// (never Augur's), and what Lore's sheet takes a flag for.
constexpr std::array<std::string_view, 3> kFoeNamedBy = {"handle", "address", "entity_id"};
constexpr std::array<std::string_view, 4> kFoeOutcome = {"open", "felled", "died", "left"};
// The foes watch's moments, by the launcher's own labels for them (proto::watch::moment_label), and the way its
// pictures were taken (proto::watch::kShots*).
constexpr std::array<std::string_view, proto::watch::kMomentKinds> kFoeMoments = {
    "moment", "test",    "flag", "episode_open", "episode_close", "health_zero",
    "episode", "menu", "lead", "after",        "steady", "press"};
static_assert([] {
  for (std::uint32_t i = 0; i < proto::watch::kMomentKinds; ++i) {
    if (kFoeMoments[i] != proto::watch::moment_label(i)) return false;
  }
  return true;
}());
constexpr std::array<std::string_view, 3> kFoePictures = {"none", "copy", "failed"};
static_assert(proto::watch::kShotsCopy == 1 && proto::watch::kShotsFailed == 2);
constexpr std::array<std::string_view, 6> kFoeFlagKinds = {"defeated", "encountered", "global", "bar_in_use",
                                                           "world",    "job"};
// The leads for the game's menus that the thirty-fifth round kept, in the catalogue's order (roles.hpp, from
// Fld::MenuUp), then the menus' open kinds: our own names (Engine's K264), each still a lead.
constexpr std::array<std::string_view, WorldMenuLeads::kLeads> kMenuLeadWords = {
    "menus.menu_up", "menus.npc_menu", "hud_leads.hud_state", "menus.open_kinds"};
constexpr std::array<std::string_view, 3> kJumpAs = {"fraction", "whole", "hour"};
constexpr std::array<std::string_view, 3> kTreeMatch = {"start", "index", "address"};
constexpr std::array<std::string_view, 2> kSheetOf = {"save_data", "sheet"};
// The scan by phases: what a target is, and the round's patterns (the twenty-second round's, in its order).
constexpr std::array<std::string_view, 3> kPhaseTarget = {"static", "player", "part"};
constexpr std::array<std::string_view, 4> kFollowPattern = {"subtitle", "talk_sign", "marked", "partner"};
constexpr std::array<std::string_view, 14> kPhasePattern = {"menu_open",           "mounted",
                                                            "locked_on",           "loadings",
                                                            "place",               "mounted_elsewhere",
                                                            "locked_on_elsewhere", "menu_open_elsewhere",
                                                            "loadings_elsewhere",  "summoned",
                                                            "invaded",             "talking",
                                                            "talking_to_first",    "other"};
constexpr std::array<std::string_view, 7> kCheck = {"is",         "equal",   "with_player", "block",
                                                    "bits_equal", "changed", "bit_at_zero"};
constexpr std::array<std::string_view, 9> kRefusal = {"unreadable",    "static_section", "static_alignment",
                                                      "class_section", "getter_section", "getter_not_function",
                                                      "no_path",       "path_section",   "path_text"};

constexpr Key U(std::string_view name) { return Key{name, Type::Unsigned}; }
constexpr Key B(std::string_view name) { return Key{name, Type::Boolean}; }
constexpr Key O(std::string_view name) { return Key{name, Type::Object}; }
constexpr Key AO(std::string_view name) { return Key{name, Type::Array, Type::Object}; }
constexpr Key AU(std::string_view name) { return Key{name, Type::Array, Type::Unsigned}; }
template <std::size_t N>
constexpr Key W(std::string_view name, const std::array<std::string_view, N>& words) {
  return Key{name, Type::Word, Type::Object, words};
}

constexpr auto kKeys = std::to_array<Key>({
    B("complete"),
    // image
    O("image"), AU("file_version"), B("has_version"), U("time_date_stamp"), U("size_of_image"), U("file_size"),
    U("sections"), U("functions"), W("build", kGate),
    // accessor
    O("accessor"), B("recipe"), U("hits"), U("sites"), U("accepted"), AO("refused"), W("reason", kRefusal), U("count"),
    W("expect", kExpect), U("statics_found"), U("class_objects"), U("shared_class_objects"), U("shared_statics"), AO("statics"), U("rva"), U("class_object"),
    AU("witnesses"), AU("getters"), AO("variants"), U("known"), U("agreeing"),
    // the comparison with the withdrawn pattern: counts only
    O("pattern"), B("cut"), U("both"), U("only_shape"), U("only_pattern"), AO("why"), U("step"),
    W("differs", kDiffers), AO("only_pattern_statics"),
    // classes and the groups' table
    AO("classes"), Key{"label", Type::Label}, W("status", kStatus), U("type_descriptor"), U("classes_derived"),
    AU("vtables"), O("instances"), U("tried"), U("null"), U("unread"), U("unclassed"), U("classed"), U("leads"),
    U("unlisted"), U("named"), U("ambiguous"), U("passes"), AO("managers"), U("id"), U("vtable"), B("imp"), U("pass"),
    B("by_base"), AO("lead_classes"), U("named_imp"), U("vtable_count"), U("texts"), U("in_image"), B("by_search"),
    U("search_found"), B("variant"), U("search_runs"), U("search_candidates"), U("search_checked"),
    U("search_unreadable"), U("search_objects"), AU("search_slots"), U("in_data"), U("in_data_rva"), U("related"),
    AO("others"), U("held"), B("by_related"), AU("search_refs"), AO("new_statics"), W("holds", kHolds), B("lead"),
    // The reader's trial (in game)
    O("trial"), U("steps"), U("readings"), U("elapsed_ms"), U("reading_p50_us"), U("reading_p99_us"),
    U("reading_max_us"), U("copies"), U("fault_implausible"), U("fault_stack"), U("fault_copy"), U("fault_budget"),
    U("fault_thread"), U("fault_injected"), U("same"), U("other"), U("fault"), U("torn"), U("world_readings"),
    U("stage_changes"), U("null_runs"), U("null_longest"), U("null_world"),
    // The searches by what an object holds (in game)
    O("clock"), U("candidates"), U("unreadable"), AO("clock_hits"), U("offset"), U("width"), U("ticks"), U("wraps"),
    B("has_hour"), U("hour_offset"), U("hour_steps"), O("rising"), AO("rising_hits"), U("rose"), U("still"),
    U("risen"), O("search"), U("pointer_like"), U("live"), U("not_committed"), U("no_access"), U("asked"),
    U("refused_gone"), U("refused_access"), U("copy_failed"), U("steps_cut"), O("members"), U("objects"),
    U("pointers"), AO("member_hits"), B("embedded"),
    // The object scan (in game)
    O("scan"), U("regions"), U("mib"), U("sweeps"), B("done"), B("own_known"), AO("nodes"), U("level"), U("parent"),
    U("holders"), U("slots"), U("slot"), B("is_static"), AO("held_statics"),
    // The watch (in game)
    O("watch"), AO("watched"), B("deref"), B("for_clock"), U("empty"), U("moved"), U("vtable_same"), U("same_address"),
    U("span"), AO("words"), W("kind", kWordKinds), U("flips"), U("changes_low"), U("rises_low"), U("changes_high"),
    U("rises_high"), AO("bit_hits"), U("bit"), U("jumps"), U("hour_bit"), AO("rise_hits"), U("rises"), B("whole"),
    U("rate_micro"), AO("hour_hits"), AO("jump_events"), W("as", kJumpAs), U("second"), U("from"), U("to"),
    B("deeper"), U("via"), B("words_left_out"), U("wide_ways"), AO("invariants"),
    // The sweep (in game)
    O("sweep"), AO("targets"), U("bytes"), U("changed_words"), U("busy_words"), U("changed_pages"),
    U("quiet_pages"), U("single_flips"),
    U("other_changes"), AO("flip_events"), B("set"), AU("mark_seconds"), AO("mark_flips"), U("mark"),
    B("retired"),
    // The tree beside the flags (in game)
    O("tree"), U("records"), U("off_shape"), B("capped"), U("order"), AO("fields"), U("nonzero"), U("distinct"),
    U("lowest"), U("highest"), U("multiples"), U("addresses"), B("ordered"), AO("joins"), U("target"), U("flip"),
    W("match", kTreeMatch), U("field"), AU("values"), B("reached"), U("depth"), U("key_field"),
    AU("divisor_at"), AU("block_at"),
    // EldenNet's own reader on the flags (in game)
    O("backend"), B("discovered"), B("flags_group"), B("ready"), U("items"), U("table_items"), U("table_refused"),
    U("calls"), U("reads"), B("known_read"), B("known_set"), B("tripped"), U("reader_faults"), AO("flags"),
    U("flag"), B("always_set"), B("expected"), B("valid"), B("agrees"),
    // The state search (in game)
    O("state"), B("title_clean"), AU("alive"), U("fields_after_title"), U("fields_after_world"),
    U("fields_after_again"), AO("state_hits"), U("value"), U("slots_hit"), AO("looks"), U("took_ms"), B("through"),
    B("overrun"), U("again"), U("same_as"), U("slots_differ"), U("fields_differ"),
    // The character search (in game)
    O("chars"), U("manager_bytes"), U("pointer_words"), U("targets_read"), B("targets_cut"), U("characters"),
    U("players"), AO("char_pointers"), B("player"), AO("lists"), B("three"), U("chr_at"), U("elements"),
    B("has_player"), B("has_distance"), U("distance_at"), AO("sets"), U("player_bytes"), U("members_total"),
    AO("player_members"), U("save_bytes"), U("save_members_total"), AO("save_members"), B("has_fraction"),
    U("fraction_at"),
    // The pair search (in game)
    O("pair"), U("first"), U("objects_first"), U("objects_second"), U("words_first"), U("bytes_first"),
    U("word_hits"), U("byte_hits"), AO("pair_hits"),
    // The parts watch (in game)
    O("parts"), U("player_word"), U("holder_at"), U("absent"), U("restarts"), U("phase"), AU("phase_passes"),
    AO("part_list"), U("part"), B("fraction"), AU("changed"), U("moves_total"), AO("moves"), U("falls_total"),
    AO("falls"), U("fell"), B("has_max"), U("max_at"),
    // EldenNet's own reader on the world's leads (in game). hp, max_hp and slot are numbers of the tester's own
    // character, written with the owner's word; no key holds a position.
    O("world"), U("lacks"), U("state_frames"), U("slot_frames"), U("player_frames"), U("hp_frames"), U("hp_over"),
    U("pos_frames"), U("list_frames"), U("near_most"), U("near_read"), U("near_chr"), U("near_distance"),
    U("near_rising"), AU("pos_frames_by"), AU("pos_moved_by"), AO("at_marks"), B("there"), B("loaded"), B("has_hp"),
    U("hp"), U("max_hp"), U("near"),
    // The characters within three metres of the main player, one by one, by the marks passed (`mark`): the
    // game's own numbers of each (its handle's two halves, its entity id, its kind's number) and counts of frames.
    AO("close_by"), U("handle_word"), U("area_word"), U("entity_id"), U("kind_number"), U("close_looks"),
    U("dead_looks"), U("on_screen_looks"), U("at_hand_looks"), U("nearest_cm"), B("has_distance"),
    AU("close_more_by"),
    // The thirty-third round: the game's talk record as EldenNet's own reader read it through the layout. Counts of
    // frames, and each pair of line number and speaker in the order it first came, with the speaker's handle in two
    // halves and, where the near list held that handle, its entity id and its kind's number.
    U("frame_us"), U("frame_most_us"), U("frame_bytes"), U("frame_bytes_most"), U("frame_copies"),
    U("talk_asked"), U("talk_way"), U("talk_failed"), U("talk_more"), AU("talk_way_by"),
    AO("talk_lines"), U("line_number"), U("speaker_word"), U("speaker_area"), U("line_looks"), U("first_mark"),
    U("last_mark"), U("came"), B("last_same"),
    // The thirty-fourth round: the talk as events. Augur's own kinds from the reader's frames, each against the
    // marks (the marks passed, and the time since the last), a line's with its id and its speaker's numbers; and
    // the leads beside the record, counted by span, with each kind of act the offer named and each character at
    // hand by the game's own numbers.
    O("talk_events"), U("rules"), B("line_rule"), U("payloads_refused"), U("other_events"), U("augur_us"), U("augur_most_us"), AO("event_rows"), W("event", kTalkEventWords),
    U("since_mark_ms"), B("record"), U("held_ms"), AU("fade_read_by"), AU("fade_full_by"), AU("fade_part_by"),
    AU("spoken_read_by"), AU("spoken_self_by"), AU("spoken_other_by"), U("offer_asked"), U("offer_failed"),
    AU("offer_read_by"), AU("offer_shown_by"), AU("at_hand_by"), AU("at_hand_spoken_by"), AO("offer_kinds"),
    U("shown"), AO("hands"), U("kinds_more"), U("hands_more"),
    // The thirty-fifth round: the menus by family. Each different value a lead took in a span (its low and its
    // high half), with the frames it stood and the time since the span's mark at its first and its last frame;
    // and by lead the frames that read a value.
    O("menu_leads"), U("leads_asked"), U("leads_failed"), AU("leads_read"), U("leads_more"), AO("lead_rows"),
    W("menu_lead", kMenuLeadWords), U("value_high"), U("first_ms"), U("last_ms"),
    // A character's other fields through the layout: counts only.
    U("fields_bound"), U("fields_frames"), U("chr_self"), U("chr_object"), U("chr_handle"), U("chr_param"),
    U("chr_kin"), U("chr_entity"), U("chr_dead"), U("chr_on_screen"), U("handles_shared"), U("objects_most"),
    U("handles_most"), U("kinds_most"), U("entities_most"), U("teams_most"), U("team_group_most"), U("self_frames"),
    U("self_handle_frames"), U("self_param_frames"), U("self_dead_frames"), U("self_team_alone_frames"),
    AU("chr_object_by"), AU("chr_dead_by"), AU("chr_on_screen_by"),
    U("chr_block"), U("chr_block_self"), U("chr_type_main"), U("types_most"), U("self_type_none_frames"),
    U("self_block_frames"), U("zero_fields_frames"), U("dead_at_zero"), AU("self_frames_by"), AU("self_dead_by"),
    AU("self_block_changes_by"), AU("calls_by"), AU("player_by"), AU("hp_zero_by"), U("clock_frames"),
    U("clock_steps"), U("clock_same"), U("clock_jumps"), U("play_frames"), U("play_rose"), U("play_fell"),
    U("sheet_frames"), U("level_frames"), U("level_changes"), U("name_frames"), U("name_changes"), U("name_letters"),
    U("fp_frames"), U("fp_over"), AU("fp_changes_by"), U("stamina_frames"), U("stamina_over"),
    AU("stamina_changes_by"), U("deaths_frames"), U("deaths_rose"), U("deaths_other"), U("hp_falls"),
    AU("level_changes_by"), AU("hp_most_changes_by"), AU("fp_most_changes_by"), AU("stamina_most_changes_by"),
    U("lock_frames"), AU("lock_set_by"), AU("lock_fields_by"), AU("lock_near_by"),
    AU("fp_low_by"), AU("stamina_low_by"), U("load_frames"), AU("load_rose_by"), AU("load_other_by"),
    U("ride_frames"), AU("ride_set_by"), U("ride_values"), U("open_frames"), AU("open_set_by"), AU("odd_kind_by"),
    // The sheet scan (in game). `first` and `last` under `numbers` are numbers of the tester's own character,
    // written with the owner's word (O122); no key holds a text, and a run that reads as one is told by its place.
    O("sheet"), B("sheet_classed"), B("sheet_is_first"), B("sheet_is_second"), AO("sheets"), W("sheet_of", kSheetOf),
    U("text_fields"), U("address_fields"), U("restless"), AO("numbers"), U("last"), U("changes"), U("phases"),
    AO("text_runs"), U("run_fields"), B("numbers_cut"), U("rose_only_total"), AO("rose_only"), B("from_nothing"), U("rose_times"), U("part_passes"), AO("matches"),
    U("anchor"), U("equal_passes"), U("changed_together"),
    // The character survey (in game): behaviour only, no value of any character.
    O("survey"), U("tracked"), U("most_listed"), U("deaths"), U("fields_total"), AO("survey_fields"), U("seen"),
    U("changed_for"), U("most"), U("zeros"), U("small"), U("block_like"), U("id_like"), B("player_alone"),
    AU("handles"), AO("pairs"), U("a"), U("b"), U("holds_for"), U("of"), U("dead_total"), AO("dead_bits"),
    U("agree_alive"), U("agree_dead"), U("against"), U("screen_total"), AO("screen_bits"), U("look"),
    U("flipped_in"), AO("checks"), W("check", kCheck), U("player_holds"), U("player_of"), U("sheet_same"),
    U("sheet_other"), U("sheet_none"), U("vitals_seen"), U("fp_ok"), U("fp_none"), U("fp_changed"),
    U("stamina_ok"), U("stamina_none"), U("stamina_changed"),
    // The scan by phases (in game): where a field or a bit fits a pattern of the tester's phases; no value.
    O("phase_scan"), U("targets_total"), U("targets_copied"), AU("phase_copies"), AU("phase_once"),
    AU("phase_overtaken"), AU("phase_late"),
    AO("phase_targets"), W("target_is", kPhaseTarget),
    U("part_word"), U("group"), U("copied_times"), U("phases_seen"), U("window_at"), AO("patterns"),
    W("phase_pattern", kPhasePattern),
    // `fit_rows`: one number a fit, so that thousands fit the report: from its lowest bits up, the notes (4 bits:
    // 1 the whole field fits, 2 the two values differ in one bit, 4 the value outside is nothing, 8 the value
    // inside is 1 to 255), the bit (5 bits), the offset (17 bits), and which of `phase_targets` (the rest).
    U("tried_on"), U("whole_fits"), U("bit_fits"), B("fits_cut"), AU("fit_rows"),
    // The watch of listed fields (in game): counts by the tester's spans; a value only of a state of the game's
    // own (a menu's), and when it changed.
    O("field_watch"), U("fast_passes"), U("slow_passes"), AU("mark_ms"), AO("watch_fields"), U("bit_of"), B("fast"),
    U("field_looks"), U("set_looks"), U("changed_looks"), U("rose_by_one"), AU("field_looks_by"), AU("set_by"),
    AU("changed_by"), U("values_seen"), AU("values_told"), AU("change_ms"), AU("change_to"),
    // A watched field behind one pointer of its static's object (`via_word`: where that pointer stands), and the
    // looks in which the pointer was nothing or could not be read.
    U("no_way_looks"),
    // The search for the camera's matrix (in game): where a candidate lies, and counts of looks; no axis, no
    // position, no angle.
    O("camera_seek"), U("searches"), U("objects_copied"), U("seek_looks"), U("without_player"),
    AO("camera_candidates"), B("own"), U("via_word"), B("columns"), B("inverse"), U("shaped"), U("near_player"),
    U("towards"),
    U("away"), U("up_level"), U("cross_plus"), U("cross_minus"), AU("seek_looks_by"), AU("turn_plus_by"),
    AU("turn_minus_by"), AU("round_plus_by"), AU("round_minus_by"), AU("rose_by"), AU("fell_by"), AU("swung_by"),
    AU("moved_by"), AU("follows_by"), AU("still_fractions"), AU("still_classes"),
    // The search for where some near characters are listed, and the near characters' types (in game): places,
    // counts, and the types' own values.
    O("handle_seek"), U("seeks"), AU("seeks_by"), AO("handle_candidates"), B("holds_address"), U("seek_hits"),
    AU("seek_hits_by"), AO("near_kinds"), U("kind_value"), U("sightings"), AU("sightings_by"),
    // The camera through the layout, the set of players and the ride state's values (in game): counts by span,
    // places, and the types' and the ride state's own values.
    O("camera_read"), U("fov_in_range"), U("fov_changes"), U("aspect_in_range"), U("aspect_changes"),
    O("player_set"), U("listed_looks"), AU("listed_looks_by"), AU("entries_by"), AU("most_by"), AU("self_by"),
    AU("others_by"), AU("same_class_by"), AO("set_kinds"), AU("set_places"), AO("ride_states"),
    // The twenty-seventh round (in game). The camera's counts by span. The manager's other lists: places, counts
    // and the types' own values; two of its words by their values. The talk: the number's values, counts of its
    // matches, and the places and lengths of text; no character of any text.
    AU("shaped_by"), AU("near_player_by"), AU("towards_by"), AU("fov_changes_by"),
    O("lists_seek"), AU("passes_by"), AO("other_lists"), U("word"), AU("direct_by"),
    AO("list_kinds"), AU("list_places"), AO("word_values"), U("more"), AU("addresses_by"), AO("value_kinds"),
    O("talk"), U("talk_looks"), AU("talk_looks_by"), AU("subtitle_by"), AU("number_by"), AO("talk_numbers"),
    U("numbers_more"), AU("near_known_by"), AU("as_handle_by"), AU("as_handle_half_by"), AU("as_entity_by"),
    AU("as_param_by"), U("text_searches"), U("text_searches_cut"), AU("text_searches_by"), U("text_searches_held"),
    AU("text_searches_held_by"), AU("text_searches_marked_by"), U("long_reads"), U("long_cut"), U("long_more"),
    U("deep_objects"),
    AO("text_places"), U("inner"), U("length_changes"), U("to_end"), AU("length_by"), AU("lengths"),
    U("texts_more"), U("sightings_lost"),
    // The twenty-eighth round (in game). The follow: places of fields and counts of looks, no value. `fit_rows`
    // as the scan by phases writes them; in the partner's rows the bit's five bits say which of the near
    // characters' ids both values were (1 a half of a handle, 2 an entity id, 4 an NPC param id, 8 a half of an
    // address), and the note 8 that the talks with the subtitles off agree. The summoned spirits through the
    // layout: counts by span, and the two counts' and the types' own values. The subtitles' two states by value.
    O("follow"), U("follow_looks"), U("folded"), U("mixed"), AU("follow_looks_by"), AU("talk_sign_by"),
    AU("marked_by"), AU("quiet_by"), AO("follow_targets"), AO("follow_patterns"), W("follow_pattern", kFollowPattern),
    U("on_looks"), U("off_looks"), B("learned"), AO("follow_candidates"), AU("on_by"), AU("off_by"),
    AU("other_by"), U("candidates_more"), U("near_kept"),
    O("summons"), U("frames"), AU("frames_by"), AU("list_by"), AU("head_by"), AU("slots_by"), AU("not_chr_by"),
    AU("refused_by"),
    AU("near_by"), AU("far_by"), AU("head_near_by"), AU("head_far_by"),
    AO("summon_groups"), AO("summon_counts"), AO("head_kinds"), AO("slot_kinds"),
    AO("subtitle_talk_states"), AO("subtitle_event_states"),
    // The twenty-ninth round (in game). The tape's own counts; the tape is a file of its own beside the report
    // (lodestar_trial.hpp's TapeSeek gives its format): the fields that changed, with their values, text taken out.
    O("tape"), U("tape_looks"), U("tape_held"), AU("tape_looks_by"), U("roots"), U("tape_targets"),
    U("targets_more"), U("tape_copies"), U("bytes_read"), U("tape_refused"), U("tape_changes"), U("changes_noise"),
    U("noise_sampled"), U("noise_rested"),
    U("noisy_fields"), U("noise_turns"), U("noise_turns_more"), U("targets_late"), U("tape_skipped"),
    U("tape_cut"), U("lean_look"), B("first_again"), U("tape_passes"), U("passes_rest"), U("accounts_late"),
    U("tape_readings"), U("read_us"),
    U("tape_restless"), U("wide_runs"), U("narrow_runs"),
    U("name_hits"), U("name_cuts"), AU("watch_moved"), U("account_hits"), U("account_low_hits"), U("accounts"), U("account_look"), U("tape_bytes"),
    B("tape_full"), B("tape_done"), U("look_us_most"), U("look_ms_total"),
    // The thirtieth round (in game): what the tape's rule spared, its guard words, and what its copies and its
    // rule cost; and, under cost, the two halves of the searches' copies (the asking, the copy), timed apart.
    U("spared_words"), U("spare_probes"), U("spared_by_page"), U("spare_waits"), U("arenas"), U("kept_fields"), 
    U("guard_words"), U("guards_broken"), U("guard_tests"), U("tape_copy_ms"), U("scrub_ms"), U("always_readings"), U("slot_changes"),
    U("hand_changes"), U("hand_drops"), U("hand_held"),
    // What the round itself cost: EldenNet's own figures.
    O("cost"), U("own_mb_start"), U("own_mb_most"), U("own_mb_end"), U("reader_busy_ms"), U("session_s"),
    U("ask_ms"), U("copy_ms"), U("ask_most_us"), U("copy_most_us"),
    // The thirty-first round: the asking counted apart, the tape's thread and operator new, and the leaving.
    U("questions"), U("again_step"), U("again_across"), U("failed_again"), U("tape_warm_looks"), U("tape_news"),
    U("tape_news_looks"), B("left"), U("left_ms"),
    // The thirty-sixth round: the foes watch. The places where the HUD's object, or an object one word behind it,
    // named a character near by; the episodes, each a place naming one character from one look to a later one,
    // with the round's own outcome; and the watched flags, as first answered, as last, and each change between.
    O("foes"), U("foe_looks"), U("foe_looks_read"), U("head_most"), U("children_most"), U("children_more_most"),
    U("self_hits"), U("hits_more"), U("words_unguarded"), U("words_text"), U("last_look_ms"), U("places_dropped"),
    U("look_us"), U("look_most_us"), U("look_bytes"), U("look_bytes_most"), U("look_copies"),
    U("gap_most_ms"), U("gaps_half_s"), U("gaps_one_s"), U("gaps_away"),
    U("episodes_dropped"), AO("foe_places"),
    B("in_head"), U("behind"), U("at"), W("named_by", kFoeNamedBy), U("episodes_kept"), U("dropped"),
    // Since schema 44: every near character's dead bit beside its health, counted (foes.hpp's DeadHealth: none left
    // without the bit, some left without it, none with it, some with it), and a row for each whose two don't agree.
    AU("dead_health"), AO("odd_dead"), B("dead_bit"), U("odd_looks"), U("nearest_dm"), U("odd_dead_more"),
    AO("foe_episodes"), U("place"), U("gone_ms"), U("looks_found"), U("hp_first"), U("hp_last"), U("hp_least"),
    U("hp_most"), U("hp_gone"), B("dead_seen"), U("self_hp_gone"), B("self_zero_seen"), U("block_id"), U("hour"),
    U("minute"), U("hour_gone"), U("minute_gone"), W("outcome", kFoeOutcome), AU("near_words"), U("words_have"),
    U("words_out"),
    U("words_still"), B("words_cut"), U("flags_asked"), U("flag_reads"), AO("flag_rows"),
    W("flag_kind", kFoeFlagKinds), B("answered"), B("set_first"), B("set_now"), AO("flag_changes"), U("at_ms"),
    U("changes_dropped"), B("first_answer"), U("changes_seen"),
    // Since the owner's O221 (K264): the menus beside the foes (the three kept leads and the open kinds by value;
    // the states the four took together, as the moments tell them apart), the round's moments (each a time, our
    // own label and the row it is about; told: the one its look signalled to the launcher), and the launcher's
    // own counts of its pictures of the game's window.
    O("foe_menus"), U("menus_asked"), U("menus_failed"), AU("menus_read"), U("menu_rows_more"), AO("menu_rows"),
    AO("menu_states"), U("kinds_kept"), U("menu_up_byte"), U("npc_menu"), U("hud_bits"), U("stood"), U("told_n"),
    U("menu_states_more"),
    AO("foe_moments"), W("moment", kFoeMoments), U("state_row"), B("told"), U("moments_more"), AU("moments_by"),
    AU("moments_told"), AU("moments_held"),
    // A moment's reference, for its picture (the owner, 2026-12-19): the main player's block, the game's clock and
    // the main player's health, and the nearest characters, nearest first: the game's two numbers for each, its
    // distance in tenths of a metre (65535: none read), and which of them have the on-screen and the dead bit
    // (bit i: the i-th).
    U("self_hp"), AU("near_entities"), AU("near_kind_ids"), AU("near_dm"), U("near_on_screen"), U("near_dead"),
    O("pictures"), W("pictures_by", kFoePictures), U("taken"), U("no_rate"), U("no_cap"), U("no_front"),
    U("no_capture"), U("no_cover"), U("kib"),
    // Since Engine's K279 (the owner's O222; schema 39): the row an "after" follows; a pictured moment's cost
    // outside the game (its copy and its encode, in microseconds); and, of the pictures, the moments that got
    // none for the main menu's system page, how many pictures were timed, and each time's mean and longest.
    U("of_row"), U("copy_us"), U("encode_us"), U("no_system"), U("timed"), U("copy_us_mean"), U("copy_us_most"),
    U("encode_us_mean"), U("encode_us_most"),
    // Since Engine's K300 and K303 (schema 40): the looks an episode was held open over (its place named nobody,
    // or another, for one look); whom the places name at a moment's look (each place's row, and the game's own
    // number for its character); and, of a focused job's moment at a press, which press it was (1: the first).
    U("held_over"), AU("named_places"), AU("named_entities"), U("press"),
    // The tables' survey (plan 20, Engine's K303): the two stores' lists, shapes and counts as flat rows of numbers
    // (lodestar.hpp's TablesStore names each row's columns), the walker's own costs, and samples of headers and of
    // the ways to them under the tape's text rule: no string's byte, and no byte of a param row's data.
    O("tables"), U("table_passes"), AU("pass_ms"), AU("pass_copies"), U("table_copies"), U("table_cuts"),
    U("table_dropped"), U("differ"), U("ids_kept"), O("text_store"), O("param_store"), AU("text_lookups"),
    AU("param_lookups"), U("text_wanted"), U("param_wanted"), AU("table_lists"), AU("counts"), AU("shapes"),
    AU("paths"), AU("stored"), AU("rows"), U("rows_more"), AO("samples"), U("what"), U("list"),
    AU("sample_words"), AU("runs"), U("tables_found"), U("nulls"), U("failed"), U("strings"), U("present"),
    U("shape_searches"),
    // The names' search of a tables job (Engine's K336; lodestar.hpp's TablesNames names each row's columns): counts of
    // the fields of the rows of kinds, and by a kind near or a foe's bar the number of its name, the table that has it
    // and its string's length. No string, and no other value of a row.
    O("names_search"), AU("name_tables"), AU("name_sheets"), AU("name_fields"), AU("name_fields_by"),
    AU("name_answers"), U("name_verdict"), U("name_sheet"), U("name_at"), U("name_bars_wanted"), U("names_left"),
    // The sheets' search of a tables job, since package 53 (lodestar.hpp's TablesSheets names each row's columns): counts
    // of the fields that hold texts' numbers, places in a row, and the ids of rows the player stood by or lines were.
    O("sheets_search"), AU("sheet_rows"), AU("sheet_fields"), AU("sheet_arrivals"), AU("sheet_places"),
    AU("sheet_answers"), AU("sheet_flags"), AU("sheet_lit"), U("sheet_lines"), U("sheets_left"),
    // The watch of small numbers (plan 21): rows of words and of their changes (lodestar.hpp's SmallFound); a
    // value only where it reads below 32 or all ones.
    O("small_watch"), U("small_looks"), U("small_absent"), AU("small_looks_by"), AU("small_words"), AU("small_events"),
    U("small_events_more"),
    // Since schema 51 (package 64): what the walks from a body found (lodestar.hpp's PointsFound): counts alone. The
    // points are in the file beside the report.
    O("body_points"), U("point_looks"), U("point_subjects"), U("point_subjects_more"), U("point_objects"),
    U("point_refused"), U("points_kept"), U("points_held"), U("points_more"), U("point_changes"), U("point_bytes"),
    U("point_breaks"), U("point_turns_cut"), B("point_full"), AU("point_walks"),
    // Since schema 53 (round 54, where no walk ended): the walks given up, the longest search of their table, and the
    // walk that was not over.
    U("point_left"), U("point_probes_most"), AU("point_under_way"),
    // Since schema 55 (package 70, the compass; O280): the search for the numbers that turn with the view (lodestar.hpp's
    // TurnsFound): counts alone. The numbers are in the file beside the report.
    O("view_turns"), U("turn_looks"), U("turn_unread"), U("turn_stage"), U("turn_again"), U("turn_statics"), U("turn_late_left"),
    U("turn_kept_bytes"), U("turn_kept_more"), B("turn_deepest"), U("turn_followed"), U("turn_followed_more"),
    U("turn_holders"), U("turn_holders_more"), U("turn_degrees"), U("turn_changes"), U("turn_bytes"), U("turn_cut"),
    B("turn_full"), AU("turn_walks"), AU("turn_by_depth"), AU("turn_passes"),
    // Since schema 56 (package 73, a list's marker; K1321): the same search led by the presses, one of which may have come
    // too soon, and the small numbers told on the ways to its marker.
    B("turn_by_marks"), B("turn_missed"), U("turn_stirs"),
    // Since schema 57 (package 75): the objects that hold a place's two numbers.
    U("turn_places"), U("turn_places_more"),
    // Since schema 52 (O268): the trials that change something for a moment (lodestar.hpp's TrialsFound).
    O("trials"), U("trial_looks"), B("trial_stopped"), U("trial_sheet"), AU("trial_spans"), AU("trial_places"), AU("trial_lines"),
    // Since schema 56 too (package 74; the owner's "Try turning people"): the bodies turned.
    AU("trial_turns"),
    // Since schema 57 (package 75; the owner's "Allow compass test"): the times the compass was put away.
    AU("trial_switches"),
    // Since schema 54 (package 69): the game's own silent sounds, by where they lie and how long they last.
    AU("trial_sound"),
    // And the talk's words as EldenNet's own reader proved and found them (lodestar.hpp's WordsFound): counts alone.
    O("talk_words"), U("words_looks"), U("words_ready_looks"), U("words_state"), U("words_sheet_miss"), U("words_text_miss"),
    U("words_table"), U("words_lines"), U("words_lines_more"), U("words_read"), U("words_no_text"), U("words_wordless"),
    U("words_unread"), U("words_units_most"), AU("words_tables"),
    // Since package 51 (schema 41): the ids of the text tables a job names, by group (never a text); and a job's readings
    // through the build's table, rows of numbers (layout_look.hpp's LayoutFound names each row's columns): a value, or
    // whether a pointer is there, or whom a handle names by the number of a kind; no address and no handle.
    AU("text_ranges"), U("text_ranges_more"),
    O("layout_reads"), U("layout_looks"), AU("layout_looks_by"), AU("layout_rows"), AU("layout_stands"),
    U("layout_us"), U("layout_us_most"), U("felled_looks"), AU("felled_rows"), U("felled_more"),
    // Since package 52 (schema 42): EldenNet's own reader on the two stores of tables (layout_look.hpp's StoresFound names
    // the columns): how far each proof came and why it stopped, and by a kind near or a foe's bar the number of its
    // name, the table that has it and its string's length. And a param table's row ends with the mark of its own name.
    O("store_reads"), U("store_ticks"), AU("store_proofs"), AU("store_names"), U("store_names_more"),
    // Since package 54 (schema 45): where the player stood, by the same reader: the number of the place's name and how far
    // off it is, that name's table and its text's length, and the number of the area's name.
    AU("store_places"), U("store_places_more"),
    // Since package 56 (schema 46), in a job of items: the gear and the goods held, by their numbers, and each one's name
    // by the walker (StoresFound and TablesFound name the columns); EldenNet's reader answers them among `store_names`.
    AU("store_gear"), U("store_gear_looks"), AU("store_goods"), U("store_goods_looks"), U("store_items_more"),
    AU("store_goods_entries"),
    AU("item_lookups"), U("items_wanted"),
    // Since package 57 (schema 47), beside the foes: each time a character near had less health than a look before.
    AO("blows"), U("hp_before"), U("hp_after"), U("blows_more"),
    // Since package 60 (schema 48), among the layout's readings: by a character near, whether it rests in a pose and how
    // far it has noticed the player (LayoutFound's `leads` names the columns).
    U("leads_looks"), AU("leads_rows"), U("leads_more"),
    // Since package 61 (schema 49), there too: the characters asked for by their handles, near or not (LayoutFound's
    // `bodies` names the columns), and how the nearest eight were found by theirs.
    // Since schema 50 both have a column more: whether the game has the body switched on (round 51's lead).
    U("bodies_looks"), AU("bodies_rows"), U("bodies_more"), AU("bodies_near"), U("bodies_odd"), U("bodies_most_us"),
    // Since schema 58 (package 78, an invader's whole visit): the set that each of them stands in, by its handle.
    AU("bodies_sets"),
    O("table"), U("entries"), U("stride"), B("has_name_offset"), U("name_offset"), B("wide"), U("index"),
});

constexpr report::Vocabulary kVocabulary{"lodestar", 58, kKeys, report::kMaxLargeReportBytes};

// Each list that a round fills has a cap of its own, in rows; the report must hold it whole, for one item too many
// refuses the report and all that the run gathered.
constexpr bool fits_whole(std::size_t rows, std::size_t columns) { return rows * columns <= report::kMaxArrayItems; }
static_assert(fits_whole(LayoutWatch::kMaxStands, 9) && fits_whole(LayoutWatch::kMaxFelled, 9) &&
              fits_whole(LayoutWatch::kMaxLeads, 10) && fits_whole(LayoutWatch::kMaxBodies, LayoutWatch::kBodyColumns));
static_assert(fits_whole(TablesSeek::kMaxTableRows, TablesSeek::kRowColumns) && fits_whole(TablesSeek::kMaxRangeRows, 3) &&
              fits_whole(StoresWatch::kMaxGoodsRows, 5) && fits_whole(StoresWatch::kMaxGearRows, 5) &&
              fits_whole(TablesSeek::kMaxNameAnswers, 8) && fits_whole(SmallWatch::kMaxEvents, 6));

std::string_view status_word(derive::Status s) {
  const auto i = static_cast<std::size_t>(s);
  return i < kStatus.size() ? kStatus[i] : kStatus[3];
}

std::string_view gate_word(const ImageFound& image) {
  if (image.known_build) return kGate[0];
  switch (image.gate_problem.value_or(GateProblem::UnknownBuild)) {
    case GateProblem::NoVersion: return kGate[1];
    case GateProblem::UnknownBuild: return kGate[2];
    case GateProblem::FingerprintDiffers: return kGate[3];
  }
  return kGate[2];
}

void numbers(Writer& w, std::string_view key, std::span<const std::uint32_t> values) {
  w.begin_array(key);
  for (const std::uint32_t v : values) w.number(v);
  w.end_array();
}

// One reading of the camera's transform, as a candidate of the search or as the layout's own.
void camera_told(Writer& w, const CameraTold& t) {
  w.boolean("own", t.own);
  w.number("via_word", t.via);
  w.number("offset", t.offset);
  w.boolean("columns", t.columns);
  w.boolean("inverse", t.inverse);
  w.number("seek_looks", t.looks);
  w.number("shaped", t.shaped);
  w.number("near_player", t.nearby);
  w.number("towards", t.towards);
  w.number("away", t.away);
  w.number("up_level", t.up_level);
  w.number("cross_plus", t.cross_plus);
  w.number("cross_minus", t.cross_minus);
  numbers(w, "seek_looks_by", t.looks_by);
  numbers(w, "turn_plus_by", t.turn_plus_by);
  numbers(w, "turn_minus_by", t.turn_minus_by);
  numbers(w, "round_plus_by", t.round_plus_by);
  numbers(w, "round_minus_by", t.round_minus_by);
  numbers(w, "rose_by", t.rose_by);
  numbers(w, "fell_by", t.fell_by);
  numbers(w, "swung_by", t.swung_by);
  numbers(w, "moved_by", t.moved_by);
  numbers(w, "follows_by", t.follows_by);
  numbers(w, "still_fractions", t.still_fractions);
  numbers(w, "still_classes", t.still_classes);
}

void statics(Writer& w, std::string_view key, const std::vector<StaticFound>& list) {
  w.begin_array(key);
  for (const StaticFound& s : list) {
    w.begin_object();
    w.number("rva", s.rva);
    w.number("class_object", s.class_object);
    w.number("sites", s.sites);
    numbers(w, "witnesses", s.witnesses);
    w.end_object();
  }
  w.end_array();
}

void refusals(Writer& w, const std::array<std::uint64_t, 9>& refused) {
  w.begin_array("refused");
  for (std::size_t i = 0; i < refused.size() && i < kRefusal.size(); ++i) {
    if (refused[i] == 0) continue;
    w.begin_object();
    w.word("reason", kRefusal[i]);
    w.number("count", refused[i]);
    w.end_object();
  }
  w.end_array();
}

std::string_view expect_word(Expect e) {
  const auto i = static_cast<std::size_t>(e);
  return kExpect[i < kExpect.size() ? i : 0];
}

}  // namespace

const report::Vocabulary& vocabulary() noexcept { return kVocabulary; }

proto::Expected<std::string, report::Problem> write_report(const Found& found) {
  Writer w(kVocabulary);
  w.boolean("complete", complete(found));

  w.begin_object("image");
  w.boolean("has_version", found.image.has_version);
  w.begin_array("file_version");
  for (const std::uint16_t v : found.image.file_version) w.number(v);
  w.end_array();
  w.number("time_date_stamp", found.image.time_date_stamp);
  w.number("size_of_image", found.image.size_of_image);
  w.number("file_size", found.image.file_size);
  w.number("sections", found.image.sections);
  w.number("functions", found.image.functions);
  w.word("build", gate_word(found.image));
  w.end_object();

  const AccessorFound& a = found.accessor;
  w.begin_object("accessor");
  w.boolean("recipe", a.recipe);
  w.number("hits", a.hits);
  w.number("sites", a.sites);
  w.number("accepted", a.accepted);
  refusals(w, a.refused);
  w.word("expect", expect_word(a.expect));
  w.number("statics_found", a.statics_found);
  w.number("class_objects", a.class_objects);
  w.number("shared_class_objects", a.shared_class_objects);
  w.number("shared_statics", a.shared_statics);
  statics(w, "statics", a.statics);
  numbers(w, "getters", a.getters);
  w.begin_array("variants");
  for (const VariantFound& v : a.variants) {
    w.begin_object();
    w.label("label", v.label);
    w.number("hits", v.hits);
    w.number("accepted", v.accepted);
    refusals(w, v.refused);
    w.word("expect", expect_word(v.expect));
    w.number("statics_found", v.statics_found);
    w.number("known", v.known);
    w.number("agreeing", v.agreeing);
    w.number("shared_class_objects", v.shared_class_objects);
    statics(w, "statics", v.statics);
    w.end_object();
  }
  w.end_array();
  w.begin_object("pattern");
  w.boolean("cut", a.pattern);
  w.number("hits", a.pattern_hits);
  w.number("accepted", a.pattern_accepted);
  w.number("both", a.both);
  w.number("only_shape", a.only_shape);
  w.number("only_pattern", a.only_pattern);
  w.number("statics_found", a.pattern_statics);
  w.begin_array("why");
  for (const Why& y : a.only_pattern_why) {
    w.begin_object();
    w.number("step", y.step);
    const auto kind = static_cast<std::size_t>(y.differs);
    w.word("differs", kDiffers[kind < kDiffers.size() ? kind : 2]);
    w.number("count", y.count);
    w.end_object();
  }
  w.end_array();
  statics(w, "only_pattern_statics", a.only_pattern_statics);
  w.end_object();
  w.end_object();

  w.begin_array("classes");
  for (const ClassFound& c : found.classes) {
    w.begin_object();
    w.label("label", c.label);
    w.word("status", status_word(c.status));
    w.number("type_descriptor", c.type_descriptor);
    w.number("classes_derived", c.classes);
    numbers(w, "vtables", c.vtables);
    w.end_object();
  }
  w.end_array();

  w.begin_array("lead_classes");
  for (const LeadClasses& c : found.lead_classes) {
    w.begin_object();
    w.number("id", c.id);
    w.label("label", c.label);
    w.number("named", c.named);
    w.number("named_imp", c.named_imp);
    w.number("vtable_count", c.vtables);
    w.number("texts", c.texts);
    w.number("related", c.related);
    w.end_object();
  }
  w.end_array();

  if (found.instances) {
    const InstancesFound& n = *found.instances;
    w.begin_object("instances");
    w.number("tried", n.tried);
    w.number("null", n.null);
    w.number("unread", n.unread);
    w.number("in_image", n.in_image);
    w.number("unclassed", n.unclassed);
    w.number("classed", n.classed);
    w.number("leads", n.leads);
    w.number("unlisted", n.unlisted);
    w.number("named", n.named);
    w.number("ambiguous", n.ambiguous);
    w.number("passes", n.passes);
    w.begin_array("managers");
    for (const ManagerFound& m : n.managers) {
      w.begin_object();
      w.number("id", m.id);
      w.label("label", m.label);
      w.word("status", status_word(m.status));
      w.number("rva", m.rva);
      w.number("vtable", m.vtable);
      w.number("sites", m.sites);
      w.boolean("imp", m.imp);
      w.boolean("by_base", m.by_base);
      w.boolean("by_related", m.by_related);
      w.boolean("variant", m.variant);
      w.boolean("by_search", m.by_search);
      w.number("search_found", m.search_found);
      w.number("search_runs", m.search_runs);
      w.number("search_candidates", m.search_candidates);
      w.number("search_checked", m.search_checked);
      w.number("search_unreadable", m.search_unreadable);
      w.number("search_objects", m.search_objects);
      numbers(w, "search_slots", m.search_slots);
      numbers(w, "search_refs", m.search_refs);
      w.number("in_data", m.in_data);
      w.number("in_data_rva", m.in_data_rva);
      w.number("pass", m.pass);
      numbers(w, "witnesses", m.witnesses);
      w.end_object();
    }
    w.end_array();
    w.begin_array("others");
    for (const OtherLead& o : n.others) {
      w.begin_object();
      w.label("label", o.label);
      w.number("held", o.held);
      w.number("rva", o.rva);
      w.number("vtable", o.vtable);
      w.end_object();
    }
    w.end_array();
    for (const auto& [key, list] : {std::pair<std::string_view, const std::vector<NewStatic>*>{"new_statics", &n.new_statics},
                                    std::pair<std::string_view, const std::vector<NewStatic>*>{"held_statics", &n.held}}) {
      w.begin_array(key);
      for (const NewStatic& x : *list) {
        w.begin_object();
        w.number("rva", x.rva);
        const auto holds = static_cast<std::size_t>(x.holds);
        w.word("holds", kHolds[holds < kHolds.size() ? holds : 0]);
        w.number("vtable", x.vtable);
        w.boolean("lead", x.lead);
        w.end_object();
      }
      w.end_array();
    }
    w.end_object();
  }

  if (found.trial) {
    const TrialFound& t = *found.trial;
    static constexpr std::array<std::string_view, kTrialFaultKinds> kFaultKeys = {
        "fault_implausible", "fault_stack", "fault_copy", "fault_budget", "fault_thread", "fault_injected"};
    w.begin_object("trial");
    w.number("steps", t.steps);
    w.number("readings", t.readings);
    w.number("world_readings", t.world_readings);
    w.number("stage_changes", t.stage_changes);
    w.number("elapsed_ms", t.elapsed_ms);
    w.number("reading_p50_us", t.reading_p50_us);
    w.number("reading_p99_us", t.reading_p99_us);
    w.number("reading_max_us", t.reading_max_us);
    w.number("copies", t.copies);
    for (std::size_t k = 0; k < kTrialFaultKinds; ++k) w.number(kFaultKeys[k], t.faults[k]);
    w.begin_array("managers");
    for (const TrialManager& m : t.managers) {
      w.begin_object();
      w.number("id", m.id);
      w.label("label", m.label);
      w.number("null", m.null);
      w.number("null_runs", m.null_runs);
      w.number("null_longest", m.null_longest);
      w.number("null_world", m.null_world);
      w.number("same", m.same);
      w.number("other", m.other);
      w.number("fault", m.fault);
      w.number("torn", m.torn);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.clock) {
    const ClockFound& c = *found.clock;
    w.begin_object("clock");
    w.number("candidates", c.candidates);
    w.number("passes", c.passes);
    w.number("unreadable", c.unreadable);
    w.begin_array("clock_hits");
    for (const ClockHit& h : c.hits) {
      w.begin_object();
      w.number("rva", h.rva);
      w.number("offset", h.offset);
      w.number("width", h.width);
      w.number("ticks", h.ticks);
      w.number("wraps", h.wraps);
      w.boolean("has_hour", h.has_hour);
      w.number("hour_offset", h.hour_offset);
      w.number("hour_steps", h.hour_steps);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }
  if (found.rising) {
    const RisingFound& r = *found.rising;
    w.begin_object("rising");
    w.number("candidates", r.candidates);
    w.number("passes", r.passes);
    w.number("unreadable", r.unreadable);
    w.number("risen", r.risen);
    w.begin_array("rising_hits");
    for (const RisingHit& h : r.hits) {
      w.begin_object();
      w.number("rva", h.rva);
      w.number("offset", h.offset);
      w.number("rose", h.rose);
      w.number("still", h.still);
      w.number("other", h.other);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.search) {
    const SearchFound& f = *found.search;
    w.begin_object("search");
    w.number("pointer_like", f.pointer_like);
    w.number("live", f.live);
    w.number("not_committed", f.not_committed);
    w.number("no_access", f.no_access);
    w.number("asked", f.asked);
    w.number("refused_gone", f.refused_gone);
    w.number("refused_access", f.refused_access);
    w.number("copy_failed", f.copy_failed);
    w.number("steps", f.steps);
    w.number("steps_cut", f.steps_cut);
    w.end_object();
  }
  if (found.members) {
    const MembersFound& f = *found.members;
    w.begin_object("members");
    w.number("objects", f.objects);
    w.number("unreadable", f.unreadable);
    w.number("pointers", f.pointers);
    w.number("passes", f.passes);
    w.begin_array("member_hits");
    for (const MemberHit& h : f.hits) {
      w.begin_object();
      w.number("id", h.id);
      w.label("label", h.label);
      w.number("rva", h.rva);
      w.number("offset", h.offset);
      w.boolean("embedded", h.embedded);
      w.number("vtable", h.vtable);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.scan) {
    const ScanFound& f = *found.scan;
    w.begin_object("scan");
    w.boolean("done", f.done);
    w.boolean("own_known", f.own_known);
    w.number("regions", f.regions);
    w.number("mib", f.mib);
    w.number("unreadable", f.unreadable);
    w.number("sweeps", f.sweeps);
    w.number("elapsed_ms", f.elapsed_ms);
    w.begin_array("nodes");
    for (const ScanNode& x : f.nodes) {
      w.begin_object();
      w.number("level", x.level);
      w.number("id", x.id);
      w.label("label", x.label);
      w.number("vtable", x.vtable);
      w.number("parent", x.parent);
      w.number("offset", x.offset);
      w.boolean("embedded", x.embedded);
      w.number("holders", x.holders);
      w.number("slots", x.slots);
      w.number("slot", x.slot);
      w.boolean("is_static", x.is_static);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.watch) {
    const WatchFound& f = *found.watch;
    w.begin_object("watch");
    w.number("passes", f.passes);
    w.number("wide_ways", f.wide_ways);
    w.begin_array("watched");
    for (const WatchObject& o : f.objects) {
      w.begin_object();
      w.label("label", o.label);
      w.number("id", o.id);
      w.number("rva", o.rva);
      w.number("offset", o.offset);
      w.boolean("deref", o.deref);
      w.boolean("deeper", o.deeper);
      w.number("via", o.via);
      w.boolean("for_clock", o.clock);
      w.boolean("wide", o.wide);
      w.boolean("words_left_out", o.words_left_out);
      w.number("readings", o.readings);
      w.number("empty", o.empty);
      w.number("unreadable", o.unreadable);
      w.number("moved", o.moved);
      w.number("vtable_same", o.vtable_same);
      w.number("same_address", o.same_address);
      w.number("span", o.span);
      w.number("vtable", o.vtable);
      w.begin_array("words");
      for (const WatchWord& x : o.words) {
        w.begin_object();
        w.number("offset", x.offset);
        const auto kind = static_cast<std::size_t>(x.kind);
        w.word("kind", kWordKinds[kind < kWordKinds.size() ? kind : 5]);
        // A count of nothing is left out: most words never change, and a long round's report must stay small.
        if (x.flips != 0) w.number("flips", x.flips);
        if (x.changes_low != 0) w.number("changes_low", x.changes_low);
        if (x.rises_low != 0) w.number("rises_low", x.rises_low);
        if (x.changes_high != 0) w.number("changes_high", x.changes_high);
        if (x.rises_high != 0) w.number("rises_high", x.rises_high);
        w.end_object();
      }
      w.end_array();
      w.begin_array("bit_hits");
      for (const BitHit& h : o.bits) {
        w.begin_object();
        w.number("offset", h.offset);
        w.number("bit", h.bit);
        w.number("ticks", h.ticks);
        w.number("wraps", h.wraps);
        w.number("jumps", h.jumps);
        w.boolean("has_hour", h.has_hour);
        w.number("hour_offset", h.hour_offset);
        w.number("hour_bit", h.hour_bit);
        w.number("hour_steps", h.hour_steps);
        w.end_object();
      }
      w.end_array();
      w.begin_array("rise_hits");
      for (const RiseHit& h : o.rises) {
        w.begin_object();
        w.number("offset", h.offset);
        w.boolean("whole", h.whole);
        w.number("rises", h.rises);
        w.number("jumps", h.jumps);
        w.number("rate_micro", h.rate_micro);
        w.end_object();
      }
      w.end_array();
      w.begin_array("hour_hits");
      for (const HourHit& h : o.hours) {
        w.begin_object();
        w.number("offset", h.offset);
        w.number("bit", h.bit);
        w.number("steps", h.steps);
        w.number("jumps", h.jumps);
        w.end_object();
      }
      w.end_array();
      w.begin_array("jump_events");
      for (const JumpEvent& e : o.jumps) {
        w.begin_object();
        w.number("offset", e.offset);
        w.number("bit", e.bit);
        const auto as = static_cast<std::size_t>(e.as);
        w.word("as", kJumpAs[as < kJumpAs.size() ? as : 0]);
        w.number("second", e.second);
        w.number("from", e.from);
        w.number("to", e.to);
        w.end_object();
      }
      w.end_array();
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.sweep) {
    const SweepFound& f = *found.sweep;
    w.begin_object("sweep");
    w.number("passes", f.passes);
    w.begin_array("mark_seconds");
    for (const std::uint32_t s : f.mark_seconds) w.number(s);
    w.end_array();
    w.begin_array("targets");
    for (const SweepTarget& t : f.targets) {
      w.begin_object();
      w.label("label", t.label);
      w.number("id", t.id);
      w.number("rva", t.rva);
      w.number("offset", t.offset);
      w.boolean("deeper", t.deeper);
      w.number("via", t.via);
      w.number("bytes", t.bytes);
      w.number("readings", t.readings);
      w.number("empty", t.empty);
      w.number("unreadable", t.unreadable);
      w.number("moved", t.moved);
      w.number("changed_words", t.changed_words);
      w.number("busy_words", t.busy_words);
      w.number("changed_pages", t.changed_pages);
      w.number("quiet_pages", t.quiet_pages);
      w.number("single_flips", t.single_flips);
      w.number("other_changes", t.other_changes);
      w.boolean("retired", t.retired);
      w.begin_array("mark_flips");
      for (const MarkFlip& e : t.mark_flips) {
        w.begin_object();
        w.number("mark", e.mark);
        w.number("offset", e.flip.offset);
        w.number("bit", e.flip.bit);
        w.boolean("set", e.flip.set);
        w.number("second", e.flip.second);
        w.end_object();
      }
      w.end_array();
      w.begin_array("flip_events");
      for (const SweepFlip& e : t.flips) {
        w.begin_object();
        w.number("offset", e.offset);
        w.number("bit", e.bit);
        w.boolean("set", e.set);
        w.number("second", e.second);
        w.end_object();
      }
      w.end_array();
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.tree) {
    const TreeFound& t = *found.tree;
    w.begin_object("tree");
    w.number("rva", t.rva);
    w.number("offset", t.offset);
    w.boolean("done", t.done);
    w.boolean("capped", t.capped);
    w.number("records", t.records);
    w.number("off_shape", t.off_shape);
    w.number("unreadable", t.unreadable);
    w.number("order", t.order);
    w.number("key_field", t.key_field);
    w.begin_array("divisor_at");
    for (const std::uint32_t v : t.divisor_at) w.number(v);
    w.end_array();
    w.begin_array("block_at");
    for (const std::uint32_t v : t.block_at) w.number(v);
    w.end_array();
    w.begin_array("fields");
    for (const TreeField& f : t.fields) {
      w.begin_object();
      w.number("offset", f.offset);
      w.number("nonzero", f.nonzero);
      w.number("distinct", f.distinct);
      w.number("lowest", f.lowest);
      w.number("highest", f.highest);
      w.number("multiples", f.multiples);
      w.number("addresses", f.addresses);
      w.boolean("ordered", f.rising);
      w.end_object();
    }
    w.end_array();
    w.begin_array("joins");
    for (const TreeJoin& j : t.joins) {
      w.begin_object();
      w.number("mark", j.mark);
      w.number("target", j.target);
      w.number("flip", j.flip);
      w.number("bit", j.bit);
      const auto match = static_cast<std::size_t>(j.match);
      w.word("match", kTreeMatch[match < kTreeMatch.size() ? match : 0]);
      w.number("field", j.field);
      w.begin_array("values");
      for (const std::uint32_t v : j.values) w.number(v);
      w.end_array();
      w.boolean("reached", j.reached);
      w.number("depth", j.depth);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.backend) {
    const BackendFound& b = *found.backend;
    w.begin_object("backend");
    w.boolean("discovered", b.discovered);
    w.boolean("flags_group", b.flags_group);
    w.boolean("ready", b.ready);
    w.number("items", b.items);
    w.number("table_items", b.table_items);
    w.number("table_refused", b.table_refused);
    w.number("calls", b.calls);
    w.number("reads", b.reads);
    w.boolean("known_read", b.known_read);
    w.boolean("known_set", b.known_set);
    w.boolean("tripped", b.tripped);
    w.number("reader_faults", b.reader_faults);
    w.begin_array("flags");
    for (const BackendFlag& f : b.flags) {
      w.begin_object();
      w.number("flag", f.flag);
      w.boolean("always_set", f.known);
      w.boolean("expected", f.expected);
      w.boolean("valid", f.valid);
      w.boolean("set", f.set);
      w.boolean("agrees", f.valid && f.set == f.expected);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.state) {
    const StateFound& f = *found.state;
    w.begin_object("state");
    w.number("candidates", f.candidates);
    w.number("asked", f.asked);
    w.number("passes", f.passes);
    w.boolean("title_clean", f.title_clean);
    w.boolean("overrun", f.overrun);
    w.begin_array("looks");
    for (const StateLook& l : f.looks) {
      w.begin_object();
      w.number("took_ms", l.took_ms);
      w.boolean("through", l.through);
      w.boolean("overrun", l.overrun);
      w.end_object();
    }
    w.end_array();
    w.begin_array("alive");
    for (const std::uint32_t v : f.alive) w.number(v);
    w.end_array();
    w.number("fields_after_title", f.fields_after_title);
    w.number("fields_after_world", f.fields_after_world);
    w.number("fields_after_again", f.fields_after_again);
    w.number("slots_hit", f.slots_hit);
    w.number("slots_differ", f.slots_differ);
    w.number("fields_differ", f.fields_differ);
    w.begin_array("state_hits");
    for (const StateHit& h : f.hits) {
      w.begin_object();
      w.number("rva", h.rva);
      w.number("offset", h.offset);
      w.number("value", h.value);
      w.number("again", h.again);
      w.number("same_as", h.same_as);
      w.number("sites", h.sites);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.chars) {
    const CharFound& f = *found.chars;
    const auto members = [&](std::string_view name, const std::vector<CharMember>& list) {
      w.begin_array(name);
      for (const CharMember& m : list) {
        w.begin_object();
        w.number("offset", m.offset);
        w.number("vtable", m.vtable);
        w.number("pointers", m.pointers);
        w.number("classed", m.classed);
        w.end_object();
      }
      w.end_array();
    };
    w.begin_object("chars");
    w.number("rva", f.rva);
    w.number("asked", f.asked);
    w.number("passes", f.passes);
    w.boolean("overrun", f.overrun);
    w.begin_array("looks");
    for (const CharLook& l : f.looks) {
      w.begin_object();
      w.number("mark", l.mark);
      w.boolean("through", l.through);
      w.boolean("overrun", l.overrun);
      w.boolean("cut", l.cut);
      w.number("took_ms", l.took_ms);
      w.number("reads", l.reads);
      w.number("manager_bytes", l.manager_bytes);
      w.number("pointer_words", l.pointer_words);
      w.number("targets_read", l.targets_read);
      w.boolean("targets_cut", l.targets_cut);
      w.number("characters", l.characters);
      w.number("players", l.players);
      w.begin_array("char_pointers");
      for (const CharPointer& c : l.pointers) {
        w.begin_object();
        w.number("offset", c.offset);
        w.boolean("player", c.player);
        w.end_object();
      }
      w.end_array();
      w.begin_array("lists");
      for (const CharList& c : l.lists) {
        w.begin_object();
        w.number("offset", c.offset);
        w.number("bytes", c.bytes);
        w.boolean("three", c.three);
        w.number("stride", c.stride);
        w.number("chr_at", c.chr_at);
        w.number("elements", c.elements);
        w.number("characters", c.characters);
        w.boolean("has_player", c.has_player);
        w.boolean("has_distance", c.has_distance);
        w.number("distance_at", c.distance_at);
        w.boolean("has_fraction", c.has_fraction);
        w.number("fraction_at", c.fraction_at);
        w.boolean("expected", c.expected);
        w.end_object();
      }
      w.end_array();
      w.begin_array("sets");
      for (const CharSet& c : l.sets) {
        w.begin_object();
        w.number("offset", c.offset);
        w.number("chr_at", c.chr_at);
        w.number("vtable", c.vtable);
        w.end_object();
      }
      w.end_array();
      w.number("player_bytes", l.player_bytes);
      w.number("members_total", l.members_total);
      members("player_members", l.members);
      w.number("save_bytes", l.save_bytes);
      w.number("save_members_total", l.save_members_total);
      members("save_members", l.save_members);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.pair) {
    const PairFound& f = *found.pair;
    w.begin_object("pair");
    w.number("first", f.first);
    w.number("second", f.second);
    w.number("candidates", f.candidates);
    w.number("asked", f.asked);
    w.number("passes", f.passes);
    w.boolean("overrun", f.overrun);
    w.begin_array("looks");
    for (const StateLook& l : f.looks) {
      w.begin_object();
      w.number("took_ms", l.took_ms);
      w.boolean("through", l.through);
      w.boolean("overrun", l.overrun);
      w.end_object();
    }
    w.end_array();
    w.number("objects_first", f.objects_first);
    w.number("objects_second", f.objects_second);
    w.number("words_first", f.words_first);
    w.number("bytes_first", f.bytes_first);
    w.number("word_hits", f.word_hits);
    w.number("byte_hits", f.byte_hits);
    w.number("leads", f.leads);
    w.begin_array("pair_hits");
    for (const PairHit& h : f.hits) {
      w.begin_object();
      w.number("rva", h.rva);
      w.number("offset", h.offset);
      w.number("width", h.width);
      w.number("sites", h.sites);
      w.boolean("lead", h.lead);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.parts) {
    const PartsFound& f = *found.parts;
    w.begin_object("parts");
    w.number("player_word", f.player_word);
    w.number("holder_at", f.holder_at);
    w.number("passes", f.passes);
    w.number("absent", f.absent);
    w.number("restarts", f.restarts);
    w.number("phase", f.phase);
    w.begin_array("phase_passes");
    for (const std::uint32_t v : f.phase_passes) w.number(v);
    w.end_array();
    w.begin_array("part_list");
    for (const PartFound& p : f.parts) {
      w.begin_object();
      w.number("index", p.index);
      w.number("vtable", p.vtable);
      w.number("bytes", p.bytes);
      w.end_object();
    }
    w.end_array();
    w.number("moves_total", f.moves_total);
    w.begin_array("moves");
    for (const PartMove& m : f.moves) {
      w.begin_object();
      w.number("part", m.part);
      w.number("offset", m.offset);
      w.boolean("fraction", m.fraction);
      w.number("span", m.span);
      w.begin_array("changed");
      for (const std::uint32_t v : m.changed) w.number(v);
      w.end_array();
      w.end_object();
    }
    w.end_array();
    w.number("falls_total", f.falls_total);
    w.begin_array("falls");
    for (const PartFall& p : f.falls) {
      w.begin_object();
      w.number("part", p.part);
      w.number("offset", p.offset);
      w.number("fell", p.fell);
      w.number("rose", p.rose);
      w.boolean("has_max", p.has_max);
      w.number("max_at", p.max_at);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  w.begin_array("invariants");
  for (const InvariantFound& v : found.invariants) {
    w.begin_object();
    w.number("id", v.id);
    w.label("label", v.label);
    w.number("rva", v.rva);
    w.number("offset", v.offset);
    w.number("rose", v.rose);
    w.number("passes", v.passes);
    w.number("sites", v.sites);
    numbers(w, "witnesses", v.witnesses);
    w.end_object();
  }
  w.end_array();

  if (found.survey) {
    const SurveyFound& f = *found.survey;
    w.begin_object("survey");
    w.number("passes", f.passes);
    w.number("absent", f.absent);
    w.number("tracked", f.tracked);
    w.number("most_listed", f.most_listed);
    w.number("phase", f.phase);
    w.begin_array("phase_passes");
    for (const std::uint32_t v : f.phase_passes) w.number(v);
    w.end_array();
    w.number("deaths", f.deaths);
    w.number("fields_total", f.fields_total);
    w.begin_array("survey_fields");
    for (const SurveyField& r : f.fields) {
      w.begin_object();
      w.number("offset", r.offset);
      w.number("seen", r.seen);
      w.number("changed_for", r.changed_for);
      w.number("distinct", r.distinct);
      w.number("most", r.most);
      w.number("zeros", r.zeros);
      w.number("small", r.small);
      w.number("addresses", r.addresses);
      w.number("block_like", r.block_like);
      w.number("id_like", r.id_like);
      w.boolean("player_alone", r.player_alone);
      w.end_object();
    }
    w.end_array();
    w.begin_array("handles");
    for (const std::uint32_t v : f.handles) w.number(v);
    w.end_array();
    w.begin_array("pairs");
    for (const SurveyPair& r : f.pairs) {
      w.begin_object();
      w.number("a", r.a);
      w.number("b", r.b);
      w.number("holds_for", r.holds);
      w.number("of", r.of);
      w.end_object();
    }
    w.end_array();
    w.number("dead_total", f.dead_total);
    w.begin_array("dead_bits");
    for (const SurveyDead& r : f.dead_bits) {
      w.begin_object();
      w.number("offset", r.offset);
      w.number("bit", r.bit);
      w.boolean("set", r.set);
      w.number("agree_alive", r.agree_alive);
      w.number("agree_dead", r.agree_dead);
      w.number("against", r.against);
      w.end_object();
    }
    w.end_array();
    w.number("screen_total", f.screen_total);
    w.begin_array("screen_bits");
    for (const SurveyFlip& r : f.screen_bits) {
      w.begin_object();
      w.number("offset", r.offset);
      w.number("bit", r.bit);
      w.number("look", r.look);
      w.number("passes", r.passes);
      w.number("still", r.still);
      w.number("flipped_in", r.flipped_in);
      w.end_object();
    }
    w.end_array();
    w.begin_array("checks");
    for (const SurveyCheck& r : f.checks) {
      w.begin_object();
      w.word("check", kCheck[std::min<std::size_t>(r.kind, kCheck.size() - 1)]);
      w.number("a", r.a);
      w.number("b", r.b);
      w.number("holds_for", r.holds);
      w.number("of", r.of);
      w.number("player_holds", r.player_holds);
      w.number("player_of", r.player_of);
      w.end_object();
    }
    w.end_array();
    w.number("sheet_same", f.sheet_same);
    w.number("sheet_other", f.sheet_other);
    w.number("sheet_none", f.sheet_none);
    w.number("vitals_seen", f.vitals_seen);
    w.number("fp_ok", f.fp_ok);
    w.number("fp_none", f.fp_none);
    w.number("fp_changed", f.fp_changed);
    w.number("stamina_ok", f.stamina_ok);
    w.number("stamina_none", f.stamina_none);
    w.number("stamina_changed", f.stamina_changed);
    w.end_object();
  }

  if (found.world) {
    const WorldRead& f = *found.world;
    w.begin_object("world");
    w.number("lacks", f.lacks);
    w.number("calls", f.calls);
    w.number("state_frames", f.state_frames);
    w.number("slot_frames", f.slot_frames);
    w.number("player_frames", f.player_frames);
    w.number("hp_frames", f.hp_frames);
    w.number("hp_over", f.hp_over);
    w.number("pos_frames", f.pos_frames);
    w.number("list_frames", f.list_frames);
    w.number("near_most", f.near_most);
    w.number("near_read", f.near_read);
    w.number("near_chr", f.near_chr);
    w.number("near_distance", f.near_distance);
    w.number("near_rising", f.near_rising);
    w.begin_array("pos_frames_by");
    for (const std::uint32_t v : f.pos_frames_by) w.number(v);
    w.end_array();
    w.begin_array("pos_moved_by");
    for (const std::uint32_t v : f.pos_moved_by) w.number(v);
    w.end_array();
    w.begin_array("at_marks");
    for (const WorldAt& a : f.at_marks) {
      w.begin_object();
      w.number("mark", a.mark);
      w.boolean("there", a.there);
      w.boolean("loaded", a.loaded);
      w.number("slot", a.slot);
      w.boolean("player", a.player);
      w.boolean("has_hp", a.has_hp);
      w.number("hp", a.hp);
      w.number("max_hp", a.max_hp);
      w.number("near", a.near_all);
      w.end_object();
    }
    w.end_array();
    if (!f.close_by.empty()) {
      w.begin_array("close_by");
      for (std::size_t i = 0; i < f.close_by.size(); ++i) {
        const WorldClose& c = f.close_by[i];
        if (c.handle == 0) continue;
        w.begin_object();
        w.number("mark", i / WorldRead::kClose);
        w.number("handle_word", c.handle & 0xFFFF'FFFFu);
        w.number("area_word", c.handle >> 32);
        w.number("entity_id", c.entity);
        w.number("kind_number", c.param);
        w.number("close_looks", c.looks);
        w.number("dead_looks", c.dead);
        w.number("on_screen_looks", c.on_screen);
        w.number("at_hand_looks", c.at_hand);
        w.boolean("has_distance", c.nearest_cm != 0xFFFF'FFFFu);
        w.number("nearest_cm", c.nearest_cm != 0xFFFF'FFFFu ? c.nearest_cm : 0);
        w.end_object();
      }
      w.end_array();
      numbers(w, "close_more_by", f.close_more_by);
    }
    if (f.talk_asked != 0) {
      w.number("frame_us", f.frame_us);
      w.number("frame_most_us", f.frame_most_us);
      w.number("frame_bytes", f.frame_bytes);
      w.number("frame_bytes_most", f.frame_bytes_most);
      w.number("frame_copies", f.frame_copies);
      w.number("talk_asked", f.talk_asked);
      w.number("talk_way", f.talk_way);
      w.number("talk_failed", f.talk_failed);
      w.number("talk_more", f.talk_more);
      numbers(w, "talk_way_by", f.talk_way_by);
      w.begin_array("talk_lines");
      for (const WorldLine& l : f.lines) {
        if (l.looks == 0) continue;
        w.begin_object();
        w.number("line_number", l.line);
        w.number("speaker_word", l.speaker & 0xFFFF'FFFFu);
        w.number("speaker_area", l.speaker >> 32);
        w.number("entity_id", l.entity);
        w.number("kind_number", l.param);
        w.number("line_looks", l.looks);
        w.number("first_mark", l.first_span);
        w.number("last_mark", l.last_span);
        w.number("came", l.came);
        w.boolean("last_same", l.last_same);
        w.end_object();
      }
      w.end_array();
    }
    if (f.events.on) {
      const WorldEvents& e = f.events;
      const auto by = [&](std::string_view key, const std::array<std::uint32_t, WorldEvents::kSpans>& counts) {
        // As the other counts by span: the spans the round had, no more.
        const std::size_t spans = std::min<std::size_t>(std::max<std::size_t>(f.calls_by.size(), 1), counts.size());
        w.begin_array(key);
        for (std::size_t i = 0; i < spans; ++i) w.number(counts[i]);
        w.end_array();
      };
      w.begin_object("talk_events");
      w.number("rules", e.rules);
      w.boolean("line_rule", e.line_rule);
      w.number("steps", e.steps);
      w.number("augur_us", e.augur_us);
      w.number("augur_most_us", e.augur_most_us);
      w.number("payloads_refused", e.refused);
      w.number("other_events", e.others);
      w.number("more", e.more);
      w.begin_array("event_rows");
      for (std::uint32_t i = 0; i < e.n && i < e.rows.size(); ++i) {
        const WorldEvent& r = e.rows[i];
        w.begin_object();
        w.word("event", kTalkEventWords[r.kind < kTalkEventWords.size() ? r.kind : 0]);
        w.number("mark", r.span);
        w.number("since_mark_ms", r.since_mark_ms);
        if (r.kind == WorldEvent::kLineStarted || r.kind == WorldEvent::kLineEnded) {
          w.number("line_number", r.line);
          w.number("speaker_word", r.speaker & 0xFFFF'FFFFu);
          w.number("speaker_area", r.speaker >> 32);
          w.number("entity_id", r.entity);
          w.number("kind_number", r.param);
        }
        if (r.kind == WorldEvent::kTalkStarted) w.boolean("record", r.record);
        if (r.kind == WorldEvent::kTalkEnded || r.kind == WorldEvent::kTalkFree) w.number("held_ms", r.held_ms);
        w.end_object();
      }
      w.end_array();
      by("fade_read_by", e.fade_read_by);
      by("fade_full_by", e.fade_full_by);
      by("fade_part_by", e.fade_part_by);
      by("spoken_read_by", e.spoken_read_by);
      by("spoken_self_by", e.spoken_self_by);
      by("spoken_other_by", e.spoken_other_by);
      w.number("offer_asked", e.offer_asked);
      w.number("offer_failed", e.offer_failed);
      by("offer_read_by", e.offer_read_by);
      by("offer_shown_by", e.offer_shown_by);
      by("at_hand_by", e.at_hand_by);
      by("at_hand_spoken_by", e.at_hand_spoken_by);
      w.begin_array("offer_kinds");
      for (const WorldEvents::Kind& k : e.kinds) {
        if (k.frames == 0) continue;
        w.begin_object();
        w.number("value", k.value);
        w.number("mark", k.span);
        w.number("frames", k.frames);
        w.number("shown", k.shown);
        w.end_object();
      }
      w.end_array();
      w.begin_array("hands");
      for (const WorldEvents::Hand& h : e.hands) {
        if (h.frames == 0) continue;
        w.begin_object();
        w.number("handle_word", h.handle & 0xFFFF'FFFFu);
        w.number("area_word", h.handle >> 32);
        w.number("entity_id", h.entity);
        w.number("kind_number", h.param);
        w.number("mark", h.span);
        w.number("frames", h.frames);
        w.end_object();
      }
      w.end_array();
      w.number("kinds_more", e.kinds_more);
      w.number("hands_more", e.hands_more);
      if (e.menus.on) {
        // The thirty-fifth round: the leads for the menus by family, a row for each value a lead took in a span.
        const WorldMenuLeads& m = e.menus;
        w.begin_object("menu_leads");
        w.number("leads_asked", m.asked);
        w.number("leads_failed", m.failed);
        w.begin_array("leads_read");
        for (const std::uint32_t n : m.read) w.number(n);
        w.end_array();
        w.number("leads_more", m.more);
        w.begin_array("lead_rows");
        for (std::uint32_t i = 0; i < m.n && i < m.rows.size(); ++i) {
          const WorldMenuLeads::Row& r = m.rows[i];
          if (r.frames == 0) continue;
          w.begin_object();
          w.word("menu_lead", kMenuLeadWords[r.lead < kMenuLeadWords.size() ? r.lead : 0]);
          w.number("mark", r.span);
          w.number("value", r.value & 0xFFFF'FFFFu);
          w.number("value_high", r.value >> 32);
          w.number("frames", r.frames);
          w.number("first_ms", r.first_ms);
          w.number("last_ms", r.last_ms);
          w.end_object();
        }
        w.end_array();
        w.end_object();
      }
      w.end_object();
    }
    w.number("fields_bound", f.fields_bound);
    w.number("fields_frames", f.fields_frames);
    w.number("chr_self", f.chr_self);
    w.number("chr_object", f.chr_object);
    w.number("chr_handle", f.chr_handle);
    w.number("chr_param", f.chr_param);
    w.number("chr_kin", f.chr_kin);
    w.number("chr_entity", f.chr_entity);
    w.number("chr_dead", f.chr_dead);
    w.number("chr_on_screen", f.chr_on_screen);
    w.number("handles_shared", f.handles_shared);
    w.number("objects_most", f.objects_most);
    w.number("handles_most", f.handles_most);
    w.number("kinds_most", f.kinds_most);
    w.number("entities_most", f.entities_most);
    w.number("teams_most", f.teams_most);
    w.number("team_group_most", f.team_group_most);
    w.number("self_frames", f.self_frames);
    w.number("self_handle_frames", f.self_handle_frames);
    w.number("self_param_frames", f.self_param_frames);
    w.number("self_dead_frames", f.self_dead_frames);
    w.number("self_team_alone_frames", f.self_team_alone_frames);
    numbers(w, "chr_object_by", f.chr_object_by);
    numbers(w, "chr_dead_by", f.chr_dead_by);
    numbers(w, "chr_on_screen_by", f.chr_on_screen_by);
    w.number("chr_block", f.chr_block);
    w.number("chr_block_self", f.chr_block_self);
    w.number("chr_type_main", f.chr_type_main);
    w.number("types_most", f.types_most);
    w.number("self_type_none_frames", f.self_type_none_frames);
    w.number("self_block_frames", f.self_block_frames);
    w.number("zero_fields_frames", f.zero_fields_frames);
    w.number("dead_at_zero", f.dead_at_zero);
    numbers(w, "self_frames_by", f.self_frames_by);
    numbers(w, "self_dead_by", f.self_dead_by);
    numbers(w, "self_block_changes_by", f.self_block_changes_by);
    numbers(w, "calls_by", f.calls_by);
    numbers(w, "player_by", f.player_by);
    numbers(w, "hp_zero_by", f.hp_zero_by);
    w.number("clock_frames", f.clock_frames);
    w.number("clock_steps", f.clock_steps);
    w.number("clock_same", f.clock_same);
    w.number("clock_jumps", f.clock_jumps);
    w.number("play_frames", f.play_frames);
    w.number("play_rose", f.play_rose);
    w.number("play_fell", f.play_fell);
    w.number("sheet_frames", f.sheet_frames);
    w.number("level_frames", f.level_frames);
    w.number("level_changes", f.level_changes);
    w.number("name_frames", f.name_frames);
    w.number("name_changes", f.name_changes);
    w.number("name_letters", f.name_letters);
    w.number("fp_frames", f.fp_frames);
    w.number("fp_over", f.fp_over);
    numbers(w, "fp_changes_by", f.fp_changes_by);
    w.number("stamina_frames", f.stamina_frames);
    w.number("stamina_over", f.stamina_over);
    numbers(w, "stamina_changes_by", f.stamina_changes_by);
    w.number("deaths_frames", f.deaths_frames);
    w.number("deaths_rose", f.deaths_rose);
    w.number("deaths_other", f.deaths_other);
    w.number("hp_falls", f.hp_falls);
    numbers(w, "level_changes_by", f.level_changes_by);
    numbers(w, "hp_most_changes_by", f.hp_most_changes_by);
    numbers(w, "fp_most_changes_by", f.fp_most_changes_by);
    numbers(w, "stamina_most_changes_by", f.stamina_most_changes_by);
    w.number("lock_frames", f.lock_frames);
    numbers(w, "lock_set_by", f.lock_set_by);
    numbers(w, "lock_fields_by", f.lock_fields_by);
    numbers(w, "lock_near_by", f.lock_near_by);
    numbers(w, "fp_low_by", f.fp_low_by);
    numbers(w, "stamina_low_by", f.stamina_low_by);
    w.number("load_frames", f.load_frames);
    numbers(w, "load_rose_by", f.load_rose_by);
    numbers(w, "load_other_by", f.load_other_by);
    w.number("ride_frames", f.ride_frames);
    numbers(w, "ride_set_by", f.ride_set_by);
    w.number("ride_values", f.ride_values);
    w.number("open_frames", f.open_frames);
    numbers(w, "open_set_by", f.open_set_by);
    numbers(w, "odd_kind_by", f.odd_kind_by);
    w.end_object();
  }

  if (found.sheet) {
    const SheetFound& f = *found.sheet;
    w.begin_object("sheet");
    w.number("passes", f.passes);
    w.number("absent", f.absent);
    w.number("phase", f.phase);
    numbers(w, "phase_passes", f.phase_passes);
    w.boolean("sheet_classed", f.sheet_classed);
    w.boolean("sheet_is_first", f.sheet_is_first);
    w.boolean("sheet_is_second", f.sheet_is_second);
    w.number("part_passes", f.part_passes);
    w.begin_array("matches");
    for (const SheetMatch& r : f.matches) {
      w.begin_object();
      w.number("anchor", r.anchor);
      w.number("offset", r.offset);
      w.number("equal_passes", r.equal);
      w.number("of", r.of);
      w.number("changed_together", r.together);
      w.end_object();
    }
    w.end_array();
    w.begin_array("sheets");
    for (const SheetObject& o : f.objects) {
      w.begin_object();
      w.word("sheet_of", kSheetOf[std::min<std::size_t>(o.which, kSheetOf.size() - 1)]);
      w.boolean("there", o.there);
      w.number("bytes", o.bytes);
      w.number("passes", o.passes);
      w.number("moved", o.moved);
      w.number("fields_total", o.fields_total);
      w.number("text_fields", o.text_fields);
      w.number("address_fields", o.address_fields);
      w.number("restless", o.restless);
      w.boolean("numbers_cut", o.cut);
      w.begin_array("numbers");
      for (const SheetField& r : o.fields) {
        w.begin_object();
        w.number("offset", r.offset);
        w.number("first", r.first);
        w.number("last", r.last);
        w.number("changes", r.changes);
        w.number("phases", r.phases);
        w.end_object();
      }
      w.end_array();
      w.begin_array("text_runs");
      for (const SheetText& r : o.texts) {
        w.begin_object();
        w.number("offset", r.offset);
        w.number("run_fields", r.fields);
        w.end_object();
      }
      w.end_array();
      w.number("rose_only_total", o.rises_total);
      w.begin_array("rose_only");
      for (const SheetRise& r : o.rises) {
        w.begin_object();
        w.number("offset", r.offset);
        w.number("phases", r.phases);
        w.boolean("from_nothing", r.from_nothing);
        w.number("rose_times", r.times);
        w.end_object();
      }
      w.end_array();
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.phases) {
    const PhaseFound& f = *found.phases;
    w.begin_object("phase_scan");
    w.number("passes", f.passes);
    w.number("absent", f.absent);
    w.number("phase", f.phase);
    w.number("targets_total", f.targets_total);
    w.number("targets_copied", f.targets_copied);
    numbers(w, "phase_copies", f.copies_by);
    numbers(w, "phase_once", f.once_by);
    numbers(w, "phase_overtaken", f.overtaken_by);
    numbers(w, "phase_late", f.late_by);
    w.begin_array("phase_targets");
    for (const PhaseTarget& t : f.targets) {
      w.begin_object();
      w.word("target_is", kPhaseTarget[std::min<std::size_t>(t.kind, kPhaseTarget.size() - 1)]);
      w.number("id", t.id);
      w.number("rva", t.rva);
      w.number("part_word", t.part);
      w.number("group", t.group);
      w.number("bytes", t.bytes);
      w.number("copied_times", t.copies);
      w.number("phases_seen", t.phases_seen);
      w.number("window_at", t.skip);
      w.end_object();
    }
    w.end_array();
    w.begin_array("patterns");
    for (const PhasePatternFound& p : f.patterns) {
      w.begin_object();
      w.word("phase_pattern", kPhasePattern[std::min<std::size_t>(p.pattern, kPhasePattern.size() - 1)]);
      w.number("tried_on", p.targets);
      w.number("whole_fits", p.wholes);
      w.number("bit_fits", p.bits);
      w.boolean("fits_cut", p.cut);
      w.begin_array("fit_rows");
      for (const PhaseHit& h : p.hits) {
        const std::uint64_t notes =
            (h.whole ? 1u : 0u) | (h.one_bit ? 2u : 0u) | (h.off_zero ? 4u : 0u) | (h.on_small ? 8u : 0u);
        w.number((std::uint64_t{h.target} << 26) | (std::uint64_t{h.offset & 0x1FFFFu} << 9) |
                 (std::uint64_t{h.bit & 31u} << 4) | notes);
      }
      w.end_array();
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.fields) {
    const FieldsFound& f = *found.fields;
    w.begin_object("field_watch");
    w.number("fast_passes", f.fast_passes);
    w.number("slow_passes", f.slow_passes);
    w.number("absent", f.absent);
    numbers(w, "mark_ms", f.mark_ms);
    w.begin_array("watch_fields");
    for (const FieldTold& t : f.fields) {
      w.begin_object();
      w.word("target_is", kPhaseTarget[std::min<std::size_t>(t.kind, kPhaseTarget.size() - 1)]);
      w.number("id", t.id);
      w.number("rva", t.rva);
      w.number("offset", t.offset);
      w.number("bit_of", t.bit);
      w.boolean("fast", t.fast);
      w.number("field_looks", t.looks);
      w.number("set_looks", t.set);
      w.number("changed_looks", t.changes);
      w.number("rose_by_one", t.rose);
      numbers(w, "field_looks_by", t.looks_by);
      numbers(w, "set_by", t.set_by);
      numbers(w, "changed_by", t.changes_by);
      w.number("values_seen", t.values_seen);
      numbers(w, "values_told", t.values);
      numbers(w, "change_ms", t.change_ms);
      numbers(w, "change_to", t.change_to);
      if (t.via != 0xFFFF'FFFFu) {
        w.number("via_word", t.via);
        w.number("no_way_looks", t.no_way);
      }
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.camera) {
    const CameraFound& f = *found.camera;
    w.begin_object("camera_seek");
    w.number("searches", f.searches);
    w.number("objects_copied", f.objects);
    w.number("seek_looks", f.looks);
    w.number("without_player", f.without_player);
    w.begin_array("camera_candidates");
    for (const CameraTold& t : f.candidates) {
      w.begin_object();
      camera_told(w, t);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  if (found.handles) {
    const HandleFound& f = *found.handles;
    w.begin_object("handle_seek");
    w.number("seeks", f.seeks);
    numbers(w, "seeks_by", f.seeks_by);
    w.number("objects_copied", f.objects);
    w.begin_array("handle_candidates");
    for (const HandleTold& t : f.candidates) {
      w.begin_object();
      w.boolean("own", t.own);
      w.number("via_word", t.via);
      w.number("offset", t.offset);
      w.boolean("holds_address", t.address);
      w.number("seek_hits", t.hits);
      numbers(w, "seek_hits_by", t.hits_by);
      w.end_object();
    }
    w.end_array();
    w.begin_array("near_kinds");
    for (const KindTold& k : found.kinds) {
      w.begin_object();
      w.number("kind_value", k.value);
      w.number("sightings", k.sightings);
      numbers(w, "sightings_by", k.sightings_by);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }

  const auto kinds = [&](std::string_view key, const std::vector<KindTold>& list) {
    w.begin_array(key);
    for (const KindTold& k : list) {
      w.begin_object();
      w.number("kind_value", k.value);
      w.number("sightings", k.sightings);
      numbers(w, "sightings_by", k.sightings_by);
      w.end_object();
    }
    w.end_array();
  };
  // The near characters' types by value where no search for their lists is made (the twenty-seventh round).
  if (!found.handles && !found.kinds.empty()) kinds("near_kinds", found.kinds);
  if (found.camera_read) {
    const CameraReadFound& f = *found.camera_read;
    w.begin_object("camera_read");
    camera_told(w, f.told);
    w.number("fov_in_range", f.fov_in_range);
    w.number("fov_changes", f.fov_changes);
    w.number("aspect_in_range", f.aspect_in_range);
    w.number("aspect_changes", f.aspect_changes);
    if (!f.shaped_by.empty()) {
      numbers(w, "shaped_by", f.shaped_by);
      numbers(w, "near_player_by", f.nearby_by);
      numbers(w, "towards_by", f.towards_by);
      numbers(w, "fov_changes_by", f.fov_changes_by);
    }
    w.end_object();
  }
  if (found.player_set) {
    const SetFound& f = *found.player_set;
    w.begin_object("player_set");
    w.number("listed_looks", f.looks);
    w.number("absent", f.absent);
    numbers(w, "listed_looks_by", f.looks_by);
    numbers(w, "entries_by", f.entries_by);
    numbers(w, "most_by", f.most_by);
    numbers(w, "self_by", f.self_by);
    numbers(w, "others_by", f.others_by);
    numbers(w, "same_class_by", f.same_class_by);
    kinds("set_kinds", f.kinds);
    numbers(w, "set_places", f.places);
    w.end_object();
  }
  if (!found.ride_states.empty()) kinds("ride_states", found.ride_states);
  if (found.lists) {
    const ListsFound& f = *found.lists;
    w.begin_object("lists_seek");
    w.number("passes", f.passes);
    w.number("absent", f.absent);
    numbers(w, "passes_by", f.passes_by);
    w.begin_array("other_lists");
    for (const ListTold& t : f.lists) {
      w.begin_object();
      w.number("word", t.word);
      w.number("listed_looks", t.looks);
      numbers(w, "listed_looks_by", t.looks_by);
      numbers(w, "direct_by", t.direct_by);
      numbers(w, "entries_by", t.entries_by);
      numbers(w, "most_by", t.most_by);
      numbers(w, "self_by", t.self_by);
      numbers(w, "others_by", t.others_by);
      numbers(w, "same_class_by", t.same_class_by);
      kinds("list_kinds", t.kinds);
      numbers(w, "list_places", t.places);
      w.end_object();
    }
    w.end_array();
    w.begin_array("word_values");
    for (const ValueTold& v : f.values) {
      w.begin_object();
      w.number("word", v.word);
      w.number("listed_looks", v.looks);
      w.number("more", v.more);
      numbers(w, "addresses_by", v.addresses_by);
      kinds("value_kinds", v.values);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }
  if (found.talk) {
    const TalkFound& f = *found.talk;
    w.begin_object("talk");
    w.number("talk_looks", f.looks);
    numbers(w, "talk_looks_by", f.looks_by);
    numbers(w, "subtitle_by", f.line_by);
    numbers(w, "number_by", f.number_by);
    kinds("talk_numbers", f.numbers);
    w.number("numbers_more", f.numbers_more);
    numbers(w, "near_known_by", f.near_known_by);
    numbers(w, "as_handle_by", f.as_handle_by);
    numbers(w, "as_handle_half_by", f.as_handle_half_by);
    numbers(w, "as_entity_by", f.as_entity_by);
    numbers(w, "as_param_by", f.as_param_by);
    w.number("text_searches", f.searches);
    w.number("text_searches_cut", f.searches_cut);
    numbers(w, "text_searches_by", f.searches_by);
    w.number("text_searches_held", f.searches_held);
    numbers(w, "text_searches_held_by", f.searches_held_by);
    numbers(w, "text_searches_marked_by", f.searches_marked_by);
    w.number("long_reads", f.long_reads);
    w.number("long_cut", f.long_cut);
    w.number("long_more", f.long_more);
    w.number("objects_copied", f.objects);
    w.number("deep_objects", f.deep_objects);
    w.begin_array("text_places");
    for (const TextTold& t : f.texts) {
      w.begin_object();
      w.number("depth", t.depth);
      w.number("via_word", t.via);
      w.number("inner", t.inner);
      w.number("offset", t.offset);
      w.number("sightings", t.sightings);
      w.number("length_changes", t.length_changes);
      w.number("to_end", t.to_end);
      w.number("long_reads", t.long_reads);
      w.number("long_cut", t.long_cut);
      numbers(w, "sightings_by", t.sightings_by);
      numbers(w, "length_by", t.length_by);
      numbers(w, "lengths", t.lengths);
      w.end_object();
    }
    w.end_array();
    w.number("texts_more", f.texts_more);
    w.number("sightings_lost", f.sightings_lost);
    w.end_object();
  }
  if (found.follow) {
    const FollowFound& f = *found.follow;
    w.begin_object("follow");
    w.number("follow_looks", f.looks);
    w.number("folded", f.folded);
    w.number("mixed", f.mixed);
    w.number("absent", f.absent);
    numbers(w, "follow_looks_by", f.looks_by);
    numbers(w, "subtitle_by", f.subtitle_by);
    numbers(w, "talk_sign_by", f.sign_by);
    numbers(w, "marked_by", f.marked_by);
    numbers(w, "quiet_by", f.quiet_by);
    w.begin_array("follow_targets");
    for (const PhaseTarget& t : f.targets) {
      w.begin_object();
      w.word("target_is", kPhaseTarget[std::min<std::size_t>(t.kind, kPhaseTarget.size() - 1)]);
      w.number("id", t.id);
      w.number("rva", t.rva);
      w.number("part_word", t.part);
      w.number("bytes", t.bytes);
      w.number("copied_times", t.copies);
      w.end_object();
    }
    w.end_array();
    w.begin_array("follow_patterns");
    for (const FollowPatternFound& p : f.patterns) {
      w.begin_object();
      w.word("follow_pattern", kFollowPattern[std::min<std::size_t>(p.pattern, kFollowPattern.size() - 1)]);
      w.number("on_looks", p.on_looks);
      w.number("off_looks", p.off_looks);
      w.number("whole_fits", p.wholes);
      w.number("bit_fits", p.bits);
      w.boolean("fits_cut", p.cut);
      w.begin_array("fit_rows");
      for (const PhaseHit& h : p.hits) {
        const std::uint64_t notes =
            (h.whole ? 1u : 0u) | (h.one_bit ? 2u : 0u) | (h.off_zero ? 4u : 0u) | (h.on_small ? 8u : 0u);
        w.number((std::uint64_t{h.target} << 26) | (std::uint64_t{h.offset & 0x1FFFFu} << 9) |
                 (std::uint64_t{h.bit & 31u} << 4) | notes);
      }
      w.end_array();
      w.end_object();
    }
    w.end_array();
    w.boolean("learned", f.learned);
    w.begin_array("follow_candidates");
    for (const FollowCandidate& c : f.candidates) {
      w.begin_object();
      w.number("target", c.target);
      w.number("offset", c.offset);
      w.number("bit_of", c.bit);
      numbers(w, "on_by", c.on_by);
      numbers(w, "off_by", c.off_by);
      numbers(w, "other_by", c.other_by);
      w.end_object();
    }
    w.end_array();
    w.number("candidates_more", f.candidates_more);
    w.number("near_kept", f.near_kept);
    w.end_object();
  }
  if (found.summons) {
    const SummonsFound& f = *found.summons;
    w.begin_object("summons");
    w.number("frames", f.frames);
    numbers(w, "frames_by", f.frames_by);
    numbers(w, "list_by", f.list_by);
    numbers(w, "head_by", f.head_by);
    numbers(w, "slots_by", f.slots_by);
    numbers(w, "most_by", f.most_by);
    numbers(w, "not_chr_by", f.not_chr_by);
    numbers(w, "refused_by", f.refused_by);
    numbers(w, "near_by", f.near_by);
    numbers(w, "far_by", f.far_by);
    numbers(w, "head_near_by", f.head_near_by);
    numbers(w, "head_far_by", f.head_far_by);
    kinds("summon_groups", f.groups);
    kinds("summon_counts", f.counts);
    kinds("head_kinds", f.head_kinds);
    kinds("slot_kinds", f.slot_kinds);
    w.end_object();
  }
  if (!found.subtitle_talk.empty()) kinds("subtitle_talk_states", found.subtitle_talk);
  if (!found.subtitle_event.empty()) kinds("subtitle_event_states", found.subtitle_event);
  if (found.tape) {
    const TapeFound& f = *found.tape;
    w.begin_object("tape");
    w.number("tape_looks", f.looks);
    w.number("tape_held", f.held);
    numbers(w, "tape_looks_by", f.looks_by);
    w.number("roots", f.roots);
    w.number("tape_targets", f.targets);
    w.number("targets_more", f.targets_more);
    w.number("tape_copies", f.copies);
    w.number("bytes_read", f.bytes_read);
    w.number("tape_refused", f.refused);
    w.number("tape_changes", f.changes);
    w.number("changes_noise", f.changes_noise);
    w.number("noise_sampled", f.noise_sampled);
    w.number("noise_rested", f.noise_rested);
    w.number("noisy_fields", f.noisy_fields);
    w.number("noise_turns", f.noise_turns);
    w.number("noise_turns_more", f.noise_turns_more);
    w.number("targets_late", f.targets_late);
    w.number("tape_skipped", f.skipped);
    w.number("tape_cut", f.cut);
    w.number("lean_look", f.lean_look);
    w.boolean("first_again", f.first_again);
    w.number("tape_passes", f.passes);
    w.number("passes_rest", f.passes_rest);
    w.number("accounts_late", f.accounts_late);
    w.number("tape_readings", f.readings);
    w.number("read_us", f.read_us);
    w.number("tape_restless", f.restless);
    w.number("wide_runs", f.wide_runs);
    w.number("narrow_runs", f.narrow_runs);
    w.number("name_hits", f.name_hits);
    w.number("name_cuts", f.name_cuts);
    numbers(w, "watch_moved", f.moved);
    w.number("account_hits", f.account_hits);
    w.number("account_low_hits", f.account_low_hits);
    w.number("accounts", f.accounts);
    w.number("account_look", f.account_look);
    w.number("tape_bytes", f.tape_bytes);
    w.boolean("tape_full", f.full);
    w.boolean("tape_done", f.done);
    w.number("look_us_most", f.look_us_most);
    w.number("look_ms_total", f.look_us_total / 1000);
    w.number("spared_words", f.spared_words);
    w.number("spare_probes", f.spare_probes);
    w.number("spared_by_page", f.spared_by_page);
    w.number("spare_waits", f.spare_waits);
    w.number("arenas", f.arenas);
    w.number("kept_fields", f.kept_fields);
    w.number("guard_words", f.guard_words);
    w.number("guards_broken", f.guards_broken);
    w.number("guard_tests", f.guard_tests);
    w.number("tape_copy_ms", f.copy_us / 1000);
    w.number("scrub_ms", f.scrub_us / 1000);
    w.number("always_readings", f.always_readings);
    w.number("slot_changes", f.slot_changes);
    w.number("hand_changes", f.hand_changes);
    w.number("hand_drops", f.hand_drops);
    w.number("hand_held", f.hand_held);
    w.end_object();
  }
  if (found.small) {
    const SmallFound& f = *found.small;
    w.begin_object("small_watch");
    w.number("small_looks", f.looks);
    w.number("small_absent", f.absent);
    numbers(w, "small_looks_by", f.looks_by);
    numbers(w, "small_words", f.words);
    numbers(w, "small_events", f.events);
    w.number("small_events_more", f.events_more);
    w.end_object();
  }
  if (found.points) {
    const PointsFound& f = *found.points;
    w.begin_object("body_points");
    w.number("point_looks", f.looks);
    w.number("point_subjects", f.subjects);
    w.number("point_subjects_more", f.subjects_more);
    w.number("point_objects", f.objects);
    w.number("point_refused", f.refused);
    w.number("points_kept", f.kept);
    w.number("points_held", f.points);
    w.number("points_more", f.points_more);
    w.number("point_changes", f.changes);
    w.number("point_bytes", f.bytes);
    w.number("point_breaks", f.breaks);
    w.number("point_turns_cut", f.turns_cut);
    w.boolean("point_full", f.full);
    numbers(w, "point_walks", f.walked);
    w.number("point_left", f.left);
    w.number("point_probes_most", f.probes_most);
    numbers(w, "point_under_way", f.under_way);
    w.end_object();
  }
  if (found.turns) {
    const TurnsFound& f = *found.turns;
    w.begin_object("view_turns");
    w.number("turn_looks", f.looks);
    w.number("turn_unread", f.unread);
    w.number("turn_stage", f.stage);
    w.number("turn_again", f.again);
    w.number("turn_statics", f.statics);
    w.number("turn_late_left", f.late_left);
    w.number("turn_kept_bytes", f.kept_bytes);
    w.number("turn_kept_more", f.kept_more);
    w.boolean("turn_deepest", f.deepest);
    w.number("turn_followed", f.followed);
    w.number("turn_followed_more", f.followed_more);
    w.number("turn_holders", f.holders);
    w.number("turn_holders_more", f.holders_more);
    w.number("turn_degrees", f.turned);
    w.number("turn_changes", f.changes);
    w.number("turn_bytes", f.bytes);
    w.number("turn_cut", f.cut);
    w.boolean("turn_full", f.full);
    numbers(w, "turn_walks", f.walked);
    numbers(w, "turn_by_depth", f.by_depth);
    numbers(w, "turn_passes", f.passes);
    w.boolean("turn_by_marks", f.by_marks);
    w.boolean("turn_missed", f.missed);
    w.number("turn_stirs", f.stirs);
    w.number("turn_places", f.places);
    w.number("turn_places_more", f.places_more);
    w.end_object();
  }
  if (found.trials) {
    const TrialsFound& f = *found.trials;
    w.begin_object("trials");
    w.number("trial_looks", f.looks);
    w.boolean("trial_stopped", f.stopped);
    w.number("trial_sheet", f.sheet);
    numbers(w, "trial_sound", f.sound);
    numbers(w, "trial_spans", f.spans);
    numbers(w, "trial_places", f.places);
    numbers(w, "trial_lines", f.lines);
    numbers(w, "trial_turns", f.turns);
    numbers(w, "trial_switches", f.switches);
    w.end_object();
  }
  if (found.words) {
    const WordsFound& f = *found.words;
    w.begin_object("talk_words");
    w.number("words_looks", f.looks);
    w.number("words_ready_looks", f.ready_looks);
    w.number("words_state", f.state);
    w.number("words_sheet_miss", f.sheet_miss);
    w.number("words_text_miss", f.text_miss);
    w.number("words_table", f.table);
    w.number("words_lines", f.lines);
    w.number("words_lines_more", f.lines_more);
    w.number("words_read", f.read);
    w.number("words_no_text", f.no_text);
    w.number("words_wordless", f.wordless);
    w.number("words_unread", f.unread);
    w.number("words_units_most", f.units_most);
    numbers(w, "words_tables", f.tables);
    w.end_object();
  }
  if (found.layout) {
    const LayoutFound& f = *found.layout;
    w.begin_object("layout_reads");
    w.number("layout_looks", f.looks);
    numbers(w, "layout_looks_by", f.looks_by);
    numbers(w, "layout_rows", f.rows);
    numbers(w, "layout_stands", f.stands);
    w.number("layout_us", f.took_us);
    w.number("layout_us_most", f.most_us);
    if (f.felled_looks != 0) {
      w.number("felled_looks", f.felled_looks);
      numbers(w, "felled_rows", f.felled);
      w.number("felled_more", f.felled_more);
    }
    if (f.leads_looks != 0) {
      w.number("leads_looks", f.leads_looks);
      numbers(w, "leads_rows", f.leads);
      w.number("leads_more", f.leads_more);
    }
    if (f.bodies_looks != 0) {
      w.number("bodies_looks", f.bodies_looks);
      numbers(w, "bodies_rows", f.bodies);
      w.number("bodies_more", f.bodies_more);
      numbers(w, "bodies_near", f.bodies_near);
      w.number("bodies_odd", f.bodies_odd);
      w.number("bodies_most_us", f.bodies_most_us);
      numbers(w, "bodies_sets", f.bodies_sets);
    }
    w.end_object();
  }
  if (found.stores) {
    const StoresFound& f = *found.stores;
    w.begin_object("store_reads");
    w.number("store_ticks", f.ticks);
    numbers(w, "store_proofs", f.proofs);
    numbers(w, "store_names", f.names);
    w.number("store_names_more", f.names_more);
    numbers(w, "store_places", f.places);
    w.number("store_places_more", f.places_more);
    numbers(w, "store_gear", f.gear);
    w.number("store_gear_looks", f.gear_looks);
    numbers(w, "store_goods", f.goods);
    numbers(w, "store_goods_entries", {f.goods_entries.begin(), f.goods_entries.end()});
    w.number("store_goods_looks", f.goods_looks);
    w.number("store_items_more", f.items_more);
    w.end_object();
  }
  if (found.tables) {
    // The tables' survey. Rows of numbers only: places, counts, ids and our own labels; the samples are what the
    // walker kept of headers and ways after the tape's text rule took every run of text out.
    const TablesFound& f = *found.tables;
    const auto store = [&](std::string_view key, const TablesStore& t) {
      w.begin_object(key);
      w.boolean("there", t.there);
      w.number("span", t.span);
      numbers(w, "table_lists", t.lists);
      numbers(w, "counts", t.counts);
      numbers(w, "shapes", t.shapes);
      numbers(w, "paths", t.paths);
      numbers(w, "stored", t.stored);
      numbers(w, "rows", t.rows);
      w.number("rows_more", t.rows_more);
      w.begin_array("samples");
      for (const TablesSample& x : t.samples) {
        w.begin_object();
        w.number("what", x.what);
        w.number("list", x.list);
        w.number("slot", x.slot);
        numbers(w, "sample_words", x.words);
        numbers(w, "runs", x.runs);
        w.end_object();
      }
      w.end_array();
      w.number("tables_found", t.tables);
      w.number("nulls", t.nulls);
      w.number("failed", t.failed);
      w.number("items", t.items);
      w.number("strings", t.strings);
      w.number("present", t.present);
      w.number("searches", t.searches);
      w.number("shape_searches", t.shape_searches);
      w.end_object();
    };
    w.begin_object("tables");
    w.number("table_passes", f.passes);
    w.number("asked", f.asked);
    numbers(w, "pass_ms", f.pass_ms);
    numbers(w, "pass_copies", f.pass_copies);
    w.number("table_copies", f.copies);
    w.number("table_refused", f.refused);
    w.number("table_cuts", f.cuts);
    w.number("table_dropped", f.dropped);
    w.number("differ", f.differ);
    w.boolean("capped", f.capped);
    w.number("ids_kept", f.ids_kept);
    store("text_store", f.text);
    store("param_store", f.params);
    numbers(w, "text_lookups", f.text_lookups);
    numbers(w, "item_lookups", f.item_lookups);
    w.number("items_wanted", f.items_wanted);
    numbers(w, "param_lookups", f.param_lookups);
    w.number("text_wanted", f.text_wanted);
    w.number("param_wanted", f.param_wanted);
    if (!f.text_ranges.empty()) {
      numbers(w, "text_ranges", f.text_ranges);
      w.number("text_ranges_more", f.text_ranges_more);
    }
    if (f.names) {
      w.begin_object("names_search");
      numbers(w, "name_tables", f.names->tables);
      numbers(w, "name_sheets", f.names->sheets);
      numbers(w, "name_fields", f.names->fields);
      numbers(w, "name_fields_by", f.names->by);
      numbers(w, "name_answers", f.names->answers);
      w.number("name_verdict", f.names->verdict);
      w.number("name_sheet", f.names->sheet);
      w.number("name_at", f.names->at);
      w.number("name_bars_wanted", f.names->bars_wanted);
      w.number("names_left", f.names->left);
      w.end_object();
    }
    if (f.sheets) {
      w.begin_object("sheets_search");
      numbers(w, "sheet_rows", f.sheets->sheets);
      numbers(w, "sheet_fields", f.sheets->fields);
      numbers(w, "sheet_arrivals", f.sheets->arrivals);
      numbers(w, "sheet_places", f.sheets->places);
      numbers(w, "sheet_answers", f.sheets->answers);
      numbers(w, "sheet_flags", f.sheets->flags);
      numbers(w, "sheet_lit", f.sheets->lit);
      w.number("sheet_lines", f.sheets->lines);
      w.number("sheets_left", f.sheets->left);
      w.end_object();
    }
    w.end_object();
  }

  if (found.cost) {
    w.begin_object("cost");
    w.number("own_mb_start", found.cost->own_mb_start);
    w.number("own_mb_most", found.cost->own_mb_most);
    w.number("own_mb_end", found.cost->own_mb_end);
    w.number("reader_busy_ms", found.cost->reader_busy_ms);
    w.number("session_s", found.cost->session_s);
    w.number("asked", found.cost->asked);
    w.number("ask_ms", found.cost->ask_us / 1000);
    w.number("copy_ms", found.cost->copy_us / 1000);
    w.number("ask_most_us", found.cost->ask_most_us);
    w.number("copy_most_us", found.cost->copy_most_us);
    w.number("questions", found.cost->questions);
    w.number("again_step", found.cost->again_step);
    w.number("again_across", found.cost->again_across);
    w.number("failed_again", found.cost->failed_again);
    w.number("tape_warm_looks", found.cost->tape_warm_looks);
    w.number("tape_news", found.cost->tape_news);
    w.number("tape_news_looks", found.cost->tape_news_looks);
    w.boolean("left", found.cost->left);
    w.number("left_ms", found.cost->left_ms);
    w.end_object();
  }
  if (found.foes && found.foes->on) {
    // The thirty-sixth round: the foes watch. What was not read is left out of a row, never written as nothing.
    const WorldFoes& f = *found.foes;
    w.begin_object("foes");
    w.number("foe_looks", f.looks);
    w.number("foe_looks_read", f.looks_read);
    w.number("head_most", f.head_most);
    w.number("children_most", f.children_most);
    w.number("children_more_most", f.children_more_most);
    w.number("self_hits", f.self_hits);
    w.number("hits_more", f.hits_more);
    w.number("words_unguarded", f.words_unguarded);
    w.number("words_text", f.words_text);
    w.number("name_hits", f.words_name);
    w.number("account_hits", f.words_account);
    w.number("last_look_ms", f.last_ms);
    w.number("look_us", f.look_us);
    w.number("look_most_us", f.look_most_us);
    w.number("look_bytes", f.look_bytes);
    w.number("look_bytes_most", f.look_bytes_most);
    w.number("look_copies", f.look_copies);
    w.number("gap_most_ms", f.gap_most_ms);
    w.number("gaps_half_s", f.gaps_half_s);
    w.number("gaps_one_s", f.gaps_one_s);
    w.number("gaps_away", f.gaps_away);
    w.number("places_dropped", f.places_dropped);
    w.number("episodes_dropped", f.episodes_dropped);
    w.number("held_over", f.held_over);
    w.begin_array("dead_health");
    for (const std::uint64_t v : f.dead_health) w.number(v);
    w.end_array();
    w.begin_array("odd_dead");
    for (std::uint32_t i = 0; i < f.odd_dead_n && i < f.odd_dead.size(); ++i) {
      const WorldFoes::OddDead& o = f.odd_dead[i];
      w.begin_object();
      w.number("entity_id", o.entity);
      w.number("kind_number", o.param);
      w.boolean("dead_bit", o.dead);
      w.number("odd_looks", o.looks);
      w.number("first_ms", o.first_ms);
      w.number("last_ms", o.last_ms);
      w.number("hp_first", o.hp_first);
      w.number("hp_last", o.hp_last);
      w.number("hp_most", o.hp_max);
      if (o.dist_dm != FoesLook::kNoDistance) w.number("nearest_dm", o.dist_dm);
      w.end_object();
    }
    w.end_array();
    w.number("odd_dead_more", f.odd_dead_more);
    w.begin_array("blows");
    for (std::uint32_t i = 0; i < f.blow_n && i < f.blows.size(); ++i) {
      const WorldFoes::Blow& b = f.blows[i];
      w.begin_object();
      w.number("at_ms", b.ms);
      w.number("entity_id", b.entity);
      w.number("kind_number", b.param);
      w.number("hp_before", b.before);
      w.number("hp_after", b.after);
      w.end_object();
    }
    w.end_array();
    w.number("blows_more", f.blows_more);
    w.begin_array("foe_places");
    for (std::uint32_t i = 0; i < f.place_n && i < f.places.size(); ++i) {
      const WorldFoes::Place& p = f.places[i];
      w.begin_object();
      w.boolean("in_head", p.behind < 0);
      if (p.behind >= 0) w.number("behind", static_cast<std::uint64_t>(p.behind));
      w.number("at", p.at);
      w.word("named_by", kFoeNamedBy[p.kind < kFoeNamedBy.size() ? p.kind : 0]);
      w.number("episodes_kept", p.episodes);
      w.number("dropped", p.dropped);
      w.end_object();
    }
    w.end_array();
    w.boolean("words_cut", found.foes_words_cut);
    w.begin_array("foe_episodes");
    for (std::uint32_t i = 0; i < f.episode_n && i < f.episodes.size(); ++i) {
      const WorldFoes::Episode& e = f.episodes[i];
      w.begin_object();
      w.number("place", e.place);
      w.number("entity_id", e.entity);
      w.number("kind_number", e.param);
      w.number("first_ms", e.first_ms);
      w.number("last_ms", e.last_ms);
      if (e.outcome != WorldFoes::kOpen) w.number("gone_ms", e.gone_ms);
      w.number("looks_found", e.looks);
      if (e.hp_read) {
        w.number("hp_first", e.hp_first);
        w.number("hp_last", e.hp_last);
        w.number("hp_least", e.hp_least);
        w.number("hp_most", e.hp_max);
      }
      if (e.hp_gone_read) w.number("hp_gone", e.hp_gone);
      if (e.dead_seen) w.boolean("dead_seen", true);
      if (e.self_hp_read) w.number("self_hp_gone", e.self_hp_gone);
      if (e.self_zero_seen) w.boolean("self_zero_seen", true);
      if (e.block != 0) w.number("block_id", e.block);
      if (e.hour != WorldFoes::kNoTime) {
        w.number("hour", e.hour);
        w.number("minute", e.minute);
      }
      if (e.hour_gone != WorldFoes::kNoTime) {
        w.number("hour_gone", e.hour_gone);
        w.number("minute_gone", e.minute_gone);
      }
      w.word("outcome", kFoeOutcome[e.outcome < kFoeOutcome.size() ? e.outcome : 0]);
      if (!found.foes_words_cut) {
        w.begin_array("near_words");
        for (const std::uint32_t word : e.words) w.number(word);
        w.end_array();
        w.number("words_have", e.words_have);
        w.number("words_still", e.words_still);
        w.number("words_out", e.words_out);
      }
      w.end_object();
    }
    w.end_array();
    w.number("flags_asked", f.flags_asked);
    w.number("flag_reads", f.flag_reads);
    const std::size_t flags = std::min<std::size_t>({found.foe_flags.size(), f.flags_asked, WorldFoes::kFlags});
    w.begin_array("flag_rows");
    for (std::size_t i = 0; i < flags; ++i) {
      w.begin_object();
      w.number("flag", found.foe_flags[i].id);
      const std::uint8_t kind = found.foe_flags[i].kind;
      w.word("flag_kind", kFoeFlagKinds[kind < kFoeFlagKinds.size() ? kind : 0]);
      w.boolean("answered", f.flag_valid[i]);
      if (f.flag_valid[i]) {
        w.boolean("set_first", f.flag_first[i]);
        w.boolean("set_now", f.flag_now[i]);
        w.number("changes_seen", f.flag_changes[i]);
      }
      w.end_object();
    }
    w.end_array();
    w.begin_array("flag_changes");
    for (std::uint32_t i = 0; i < f.change_n && i < f.changes.size(); ++i) {
      const WorldFoes::Change& c = f.changes[i];
      if (c.flag >= flags) continue;
      w.begin_object();
      w.number("flag", found.foe_flags[c.flag].id);
      w.boolean("set", c.set);
      if (c.first_answer) w.boolean("first_answer", true);
      w.number("at_ms", c.ms);
      if (c.hour != WorldFoes::kNoTime) {
        w.number("hour", c.hour);
        w.number("minute", c.minute);
      }
      w.end_object();
    }
    w.end_array();
    w.number("changes_dropped", f.changes_dropped);
    if (f.menus_on) {
      // The menus beside the foes: the three kept leads and the open kinds, by value; then the states.
      w.begin_object("foe_menus");
      w.number("menus_asked", f.menus_asked);
      w.number("menus_failed", f.menus_failed);
      w.begin_array("menus_read");
      for (const std::uint64_t n : f.menus_read) w.number(n);
      w.end_array();
      w.number("menu_rows_more", f.menu_rows_more);
      w.begin_array("menu_rows");
      for (std::uint32_t i = 0; i < f.menu_row_n && i < f.menu_rows.size(); ++i) {
        const WorldFoes::MenuRow& r = f.menu_rows[i];
        if (r.looks == 0) continue;
        w.begin_object();
        w.word("menu_lead", kMenuLeadWords[r.which < kMenuLeadWords.size() ? r.which : 0]);
        w.number("value", r.value & 0xFFFF'FFFFu);
        w.number("value_high", r.value >> 32);
        w.number("looks_found", r.looks);
        w.number("first_ms", r.first_ms);
        w.number("last_ms", r.last_ms);
        w.end_object();
      }
      w.end_array();
      w.begin_array("menu_states");
      for (std::uint32_t i = 0; i < f.menu_state_n && i < f.menu_states.size(); ++i) {
        const WorldFoes::MenuState& r = f.menu_states[i];
        w.begin_object();
        w.number("kinds_kept", r.kinds);
        w.number("menu_up_byte", r.menu_up);
        w.number("npc_menu", r.npc_menu);
        w.number("hud_bits", r.hud_state);
        w.number("looks_found", r.looks);
        w.number("first_ms", r.first_ms);
        w.number("last_ms", r.last_ms);
        w.number("stood", r.stood);
        w.number("told_n", r.told);
        w.end_object();
      }
      w.end_array();
      w.number("menu_states_more", f.menu_states_more);
      w.end_object();
    }
    // The round's moments: what a picture of the game's window was asked for, in the order they came.
    w.begin_array("foe_moments");
    for (std::uint32_t i = 0; i < f.moment_n && i < f.moments.size(); ++i) {
      const WorldFoes::Moment& m = f.moments[i];
      const std::uint32_t kind = m.kind < kFoeMoments.size() ? m.kind : 0;
      w.begin_object();
      w.number("at_ms", m.ms);
      w.word("moment", kFoeMoments[kind]);
      if (kind == proto::watch::kMomentFlag) {
        if (m.what < flags) w.number("flag", found.foe_flags[m.what].id);
      } else if (kind == proto::watch::kMomentMenu || kind == proto::watch::kMomentLead) {
        w.number("state_row", m.what);
      } else if (kind == proto::watch::kMomentAfter) {
        if (m.what < f.moment_n) w.number("of_row", m.what);
      } else if (kind == proto::watch::kMomentPress) {
        w.number("press", m.what);
      } else if (kind != proto::watch::kMomentHealthZero && kind != proto::watch::kMomentSteady) {
        w.number("place", m.what);
      }
      w.boolean("told", m.told);
      if (m.pictured) {
        w.number("copy_us", m.copy_us);
        w.number("encode_us", m.encode_us);
      }
      if (m.block != 0) w.number("block_id", m.block);
      if (m.hour != WorldFoes::kNoTime) {
        w.number("hour", m.hour);
        w.number("minute", m.minute);
      }
      if (m.hp_read) w.number("self_hp", m.hp);
      const std::size_t count = std::min<std::size_t>(m.near_n, m.nearest.size());
      std::uint32_t shown = 0, dead = 0;
      w.begin_array("near_entities");
      for (std::size_t k = 0; k < count; ++k) w.number(m.nearest[k].entity);
      w.end_array();
      w.begin_array("near_kind_ids");
      for (std::size_t k = 0; k < count; ++k) w.number(m.nearest[k].param);
      w.end_array();
      w.begin_array("near_dm");
      for (std::size_t k = 0; k < count; ++k) {
        w.number(m.nearest[k].dist_dm);
        shown |= m.nearest[k].on_screen ? std::uint32_t{1} << k : 0;
        dead |= m.nearest[k].dead ? std::uint32_t{1} << k : 0;
      }
      w.end_array();
      w.number("near_on_screen", shown);
      w.number("near_dead", dead);
      const std::size_t named = std::min<std::size_t>(m.named_n, m.named.size());
      w.begin_array("named_places");
      for (std::size_t k = 0; k < named; ++k) w.number(m.named[k].place);
      w.end_array();
      w.begin_array("named_entities");
      for (std::size_t k = 0; k < named; ++k) w.number(m.named[k].entity);
      w.end_array();
      w.end_object();
    }
    w.end_array();
    w.number("moments_more", f.moments_more);
    w.begin_array("moments_by");
    for (const std::uint32_t n : f.moments_by) w.number(n);
    w.end_array();
    w.begin_array("moments_told");
    for (const std::uint32_t n : f.moments_told) w.number(n);
    w.end_array();
    w.begin_array("moments_held");
    for (const std::uint32_t n : f.moments_held) w.number(n);
    w.end_array();
    if (f.pictures.read) {
      // The launcher's own counts, from outside the game: the pictures taken, and the moments that got none, by
      // the reason (one within the second, the run's cap, the game's window not in front, the capture failing,
      // another window lying over the game's).
      const WorldFoes::Pictures& p = f.pictures;
      w.begin_object("pictures");
      w.word("pictures_by", kFoePictures[p.state < kFoePictures.size() ? p.state : 0]);
      w.number("taken", p.taken);
      w.number("no_rate", p.rate);
      w.number("no_cap", p.cap);
      w.number("no_front", p.away);
      w.number("no_capture", p.failed);
      w.number("no_cover", p.covered);
      w.number("kib", p.kib);
      w.number("no_system", p.system_page);
      w.number("timed", p.timed);
      if (p.timed != 0) {
        w.number("copy_us_mean", p.copy_us / p.timed);
        w.number("copy_us_most", p.copy_most_us);
        w.number("encode_us_mean", p.encode_us / p.timed);
        w.number("encode_us_most", p.encode_most_us);
      }
      w.end_object();
    }
    w.end_object();
  }
  w.begin_object("table");
  w.word("status", status_word(found.table.status));
  w.number("rva", found.table.rva);
  w.number("entries", found.table.entries);
  w.number("stride", found.table.stride);
  w.boolean("has_name_offset", found.table.name_offset.has_value());
  w.number("name_offset", found.table.name_offset.value_or(0));
  w.boolean("wide", found.table.wide);
  w.number("index", found.table.index);
  w.end_object();
  return w.finish();
}

std::uint32_t TrialsFound::idle() const noexcept {
  std::uint32_t out = 0;
  for (std::size_t i = 0; i + kSpanColumns <= spans.size(); i += kSpanColumns) {
    const std::uint32_t what = spans[i], mark = spans[i + 1], opened = spans[i + 6];
    if (what != 0 && what != 2 && opened == 0 && mark < 32) out |= 1u << mark;
  }
  return out;
}

}  // namespace en::gal::lodestar
