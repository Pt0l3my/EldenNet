// gal/layouts/<build>.toml (layout.hpp; ARCH §6.3; R7).
#include "en/gal/layout.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <functional>
#include <limits>

#include "en/gal/roles.hpp"
#include "en/proto/render.hpp"
#include "toml_reader.hpp"

namespace en::gal {

using proto::Expected;
using proto::Unexpected;

const char* to_string(FieldType type) noexcept {
  switch (type) {
    case FieldType::U8: return "u8";
    case FieldType::U16: return "u16";
    case FieldType::U32: return "u32";
    case FieldType::U64: return "u64";
    case FieldType::I32: return "i32";
    case FieldType::F32: return "f32";
    case FieldType::Bool8: return "bool8";
    case FieldType::Bit: return "bit";
    case FieldType::Bits: return "bits";
    case FieldType::Ptr: return "ptr";
    case FieldType::Handle: return "handle";
    case FieldType::Vec3f: return "vec3f";
    case FieldType::Vec4f: return "vec4f";
    case FieldType::Mat4f: return "mat4f";
    case FieldType::Utf16: return "utf16[n]";
    case FieldType::DlVector: return "dlvector";
    case FieldType::DlMap: return "dlmap";
    case FieldType::Array: return "array";
  }
  return "u8";
}

const char* to_string(ArgRegister r) noexcept {
  switch (r) {
    case ArgRegister::Rcx: return "rcx";
    case ArgRegister::Rdx: return "rdx";
    case ArgRegister::R8: return "r8";
    case ArgRegister::R9: return "r9";
  }
  return "rcx";
}

const char* to_string(Recipe r) noexcept {
  switch (r) {
    case Recipe::Accessor: return "accessor";
    case Recipe::Class: return "class";
    case Recipe::InstanceClass: return "instance_class";
    case Recipe::Table: return "table";
    case Recipe::Relation: return "relation";
    case Recipe::Invariant: return "invariant";
  }
  return "accessor";
}

const char* to_string(ItemCheck c) noexcept {
  switch (c) {
    case ItemCheck::Placement: return "placement";
    case ItemCheck::Agree: return "agree";
    case ItemCheck::Witness: return "witness";
    case ItemCheck::Digest: return "digest";
    case ItemCheck::Class: return "class";
    case ItemCheck::SelfTest: return "self_test";
    case ItemCheck::SecondSource: return "second_source";
    case ItemCheck::Verdict: return "verdict";
  }
  return "placement";
}

const char* to_string(Verdict v) noexcept {
  switch (v) {
    case Verdict::Adds: return "adds";
    case Verdict::Removes: return "removes";
    case Verdict::Reads: return "reads";
    case Verdict::Unknown: return "unknown";
  }
  return "unknown";
}

bool ItemEntry::passed(ItemCheck c) const noexcept { return std::find(checks.begin(), checks.end(), c) != checks.end(); }

static const FieldLayout* named(const std::vector<FieldLayout>& fields, std::string_view name) noexcept {
  for (const FieldLayout& f : fields) {
    if (f.name == name) return &f;
  }
  return nullptr;
}

const FieldLayout* ClassLayout::field(std::string_view name) const noexcept { return named(fields, name); }
const FieldLayout* ParamLayout::field(std::string_view name) const noexcept { return named(fields, name); }

std::optional<std::string_view> EnumTable::name_of(std::int64_t raw) const noexcept {
  const auto it =
      std::lower_bound(values.begin(), values.end(), raw,
                       [](const std::pair<std::int64_t, std::string>& v, std::int64_t r) { return v.first < r; });
  if (it == values.end() || it->first != raw) return std::nullopt;
  return std::string_view(it->second);
}

const ClassLayout* Layout::find_class(std::string_view name) const noexcept {
  for (const ClassLayout& c : classes_) {
    if (c.name == name) return &c;
  }
  return nullptr;
}

BitsTable::Told BitsTable::tell(std::uint32_t raw) const {
  Told out;
  out.unnamed = raw;
  for (const auto& [bit, name] : values) {
    if ((raw & bit) == 0) continue;
    out.names.emplace_back(name);
    out.unnamed &= ~bit;
  }
  return out;
}

const BitsTable* Layout::find_bits(std::string_view name) const noexcept {
  for (const BitsTable& b : bits_) {
    if (b.name == name) return &b;
  }
  return nullptr;
}

std::vector<std::string_view> Layout::unused_bits() const {
  std::vector<std::string_view> out;
  for (const BitsTable& b : bits_) {
    bool used = false;
    for (const ClassLayout& c : classes_) {
      for (const FieldLayout& f : c.fields) used = used || f.bits_table == b.name;
    }
    if (!used) out.emplace_back(b.name);
  }
  return out;
}

const EnumTable* Layout::find_enum(std::string_view name) const noexcept {
  for (const EnumTable& e : enums_) {
    if (e.name == name) return &e;
  }
  return nullptr;
}

const ParamLayout* Layout::find_param(std::string_view name) const noexcept {
  for (const ParamLayout& p : params_) {
    if (p.name == name) return &p;
  }
  return nullptr;
}

const ItemEntry* Layout::find_item(std::string_view label) const noexcept {
  for (const ItemEntry& i : items_) {
    if (i.label == label) return &i;
  }
  return nullptr;
}

const ItemEntry* Layout::find_item(std::uint32_t id) const noexcept {
  for (const ItemEntry& i : items_) {
    if (i.id == id) return &i;
  }
  return nullptr;
}

const JointBody* JointsLayout::of(std::int64_t model) const noexcept {
  for (const JointBody& b : bodies) {
    if (b.model == model) return &b;
  }
  return nullptr;
}

bool Layout::has_leads() const noexcept {
  const auto lead = [](LayoutStatus s) { return s == LayoutStatus::Lead; };
  if (task_ && lead(task_->status)) return true;
  if (fmg_ && (lead(fmg_->status) || std::ranges::any_of(fmg_->item_leads, std::identity{}))) return true;
  if (param_list_ && lead(param_list_->status)) return true;
  if (chr_sets_ && lead(chr_sets_->status)) return true;
  if (joints_ && std::ranges::any_of(joints_->bodies, lead, &JointBody::status)) return true;
  if (dlrf_ && lead(dlrf_->status)) return true;
  // A field's own status counts where it states one: a lead field in a confirmed class is a lead all the same.
  const auto lead_field = [&](const std::vector<FieldLayout>& fields) {
    return std::any_of(fields.begin(), fields.end(), [&](const FieldLayout& f) { return f.status && lead(*f.status); });
  };
  if (place_rows_ && (lead(place_rows_->points.status) || lead_field(place_rows_->points.fields) ||
                      lead(place_rows_->graces.status) || lead_field(place_rows_->graces.fields))) {
    return true;
  }
  if (talk_words_ && (lead(talk_words_->status) || lead(talk_words_->sheet.status) || lead_field(talk_words_->sheet.fields))) {
    return true;
  }
  if (wares_) {
    const auto lead_sheet = [&](const ParamLayout& p) { return lead(p.status) || lead_field(p.fields); };
    if (lead(wares_->status) || lead_sheet(wares_->shop) || (wares_->own && lead(wares_->own->status))) return true;
    if (std::ranges::any_of(wares_->things, [&](const auto& t) { return t && lead_sheet(t->sheet); })) return true;
  }
  return std::any_of(classes_.begin(), classes_.end(),
                     [&](const ClassLayout& c) { return lead(c.status) || lead_field(c.fields); }) ||
         std::any_of(params_.begin(), params_.end(),
                     [&](const ParamLayout& p) { return lead(p.status) || lead_field(p.fields); }) ||
         std::any_of(items_.begin(), items_.end(), [&](const ItemEntry& i) { return lead(i.status); });
}

std::uint32_t Layout::max_copy_size() const noexcept {
  std::uint32_t most = 0;
  for (const ClassLayout& c : classes_) {
    most = std::max({most, c.copy_size.value_or(0) + c.far_bytes, c.stride.value_or(0) + c.far_bytes});
  }
  for (const ParamLayout& p : params_) most = std::max(most, p.row_size);
  if (talk_words_) most = std::max(most, talk_words_->sheet.row_size);
  if (wares_) {
    most = std::max(most, wares_->shop.row_size);
    for (const auto& t : wares_->things) most = std::max(most, t ? t->sheet.row_size : 0);
  }
  return most;
}

namespace {

using toml_read::Errors;
using toml_read::Table;

constexpr std::array<std::string_view, 12> kGroupNames = {"session", "world", "combat", "player", "flags",  "text",
                                                          "ui",      "place", "camera", "params", "status", "boot"};
static_assert(kGroupNames.size() == proto::kGroupCount + 1, "proto::Group's names, in its order, then boot");

// A type's name, and its size where the name alone fixes it (0 for utf16[n], bits and array).
struct TypeName {
  std::string_view name;
  FieldType type;
  std::uint32_t size;
};
constexpr std::array<TypeName, 17> kTypes = {{{"u8", FieldType::U8, 1},
                                              {"u16", FieldType::U16, 2},
                                              {"u32", FieldType::U32, 4},
                                              {"u64", FieldType::U64, 8},
                                              {"i32", FieldType::I32, 4},
                                              {"f32", FieldType::F32, 4},
                                              {"bool8", FieldType::Bool8, 1},
                                              {"bit", FieldType::Bit, 1},
                                              {"bits", FieldType::Bits, 0},
                                              {"ptr", FieldType::Ptr, 8},
                                              {"handle", FieldType::Handle, 8},
                                              {"vec3f", FieldType::Vec3f, 12},
                                              {"vec4f", FieldType::Vec4f, 16},
                                              {"mat4f", FieldType::Mat4f, 64},
                                              {"dlvector", FieldType::DlVector, 16},
                                              {"dlmap", FieldType::DlMap, 16},
                                              {"array", FieldType::Array, 0}}};

// The whole numbers a type can hold, for its range; nothing for a type that holds none.
std::optional<std::pair<std::int64_t, std::int64_t>> domain_of(FieldType type) {
  switch (type) {
    case FieldType::U8: return std::pair<std::int64_t, std::int64_t>{0, 0xFF};
    case FieldType::U16: return std::pair<std::int64_t, std::int64_t>{0, 0xFFFF};
    case FieldType::U32: return std::pair<std::int64_t, std::int64_t>{0, 0xFFFFFFFFLL};
    case FieldType::U64: return std::pair<std::int64_t, std::int64_t>{0, std::numeric_limits<std::int64_t>::max()};
    case FieldType::I32:
      return std::pair<std::int64_t, std::int64_t>{std::numeric_limits<std::int32_t>::min(),
                                                   std::numeric_limits<std::int32_t>::max()};
    case FieldType::Bool8: return std::pair<std::int64_t, std::int64_t>{0, 1};
    default: return std::nullopt;
  }
}

std::optional<LayoutStatus> read_status(Table& t, Errors& errors) {
  const auto status = t.text("status", false);
  if (!status) return LayoutStatus::Lead;  // an entry that does not say is a lead: a release build refuses it
  if (*status == "lead") return LayoutStatus::Lead;
  if (*status == "confirmed") return LayoutStatus::Confirmed;
  errors.add(t.where("status"), "must be one of lead, confirmed");
  return std::nullopt;
}

// One field: { off, ty, far?, group?, range?, bit?, word?, shift?, width?, to?, enum?, elem?, len?, stride?, status? }. `param`
// fields take off and ty only. A far field's off may lie anywhere below kMaxFarOffset.
std::optional<FieldLayout> read_field(const toml::table& t, std::string name, const std::string& path, Errors& errors,
                                      bool param) {
  Table f(t, path, errors);
  FieldLayout out;
  out.name = std::move(name);
  bool ok = true;
  if (!param) {
    if (const toml::node* flag = f.node("far", false)) {
      if (flag->is_boolean()) {
        out.is_far = flag->value<bool>().value_or(false);
      } else {
        errors.add(f.where("far"), "must be true or false");
      }
    }
  }
  if (const auto off = f.integer("off", true, 0, (out.is_far ? kMaxFarOffset : kMaxCopySize) - 1)) {
    out.off = static_cast<std::uint32_t>(*off);
  } else {
    ok = false;
  }
  const auto ty = f.text("ty", true);
  if (!ty) {
    ok = false;
  } else if (ty->starts_with("utf16[") && ty->ends_with("]")) {
    const std::string_view digits = std::string_view(*ty).substr(6, ty->size() - 7);
    std::uint32_t n = 0;
    const auto [end, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), n);
    if (ec != std::errc{} || end != digits.data() + digits.size() || n == 0 || n > 1024) {
      errors.add(f.where("ty"), "must hold utf16[n] with n from 1 to 1024");
      ok = false;
    } else {
      out.type = FieldType::Utf16;
      out.len = n;
      out.size = 2 * n;
    }
  } else {
    const auto known = std::find_if(kTypes.begin(), kTypes.end(), [&](const TypeName& k) { return k.name == *ty; });
    if (known == kTypes.end()) {
      errors.add(f.where("ty"),
                 "must be one of u8, u16, u32, u64, i32, f32, bool8, bit, bits, ptr, handle, vec3f, mat4f, utf16[n], "
                 "dlvector, dlmap, array");
      ok = false;
    } else {
      out.type = known->type;
      out.size = known->size;
    }
  }
  if (param && ok && (out.type == FieldType::Array || out.type == FieldType::Bit || out.type == FieldType::Bits)) {
    errors.add(f.where("ty"), "is not a type a param row's field may have");
    ok = false;
  }

  if (!param) {
    if (const auto group = f.text("group", false)) {
      std::optional<std::size_t> index;
      for (std::size_t i = 0; i < kGroupNames.size(); ++i) {
        if (kGroupNames[i] == *group) index = i;
      }
      if (!index) {
        errors.add(f.where("group"),
                   "must be a read group: session, world, combat, player, flags, text, ui, place, "
                   "camera, params, status, or boot");
      } else if (*index == proto::kGroupCount) {
        out.boot = true;
      } else {
        out.group = static_cast<proto::Group>(*index);  // kGroupNames follows proto::Group's order, then boot
      }
    }
    // A run of bits: the word's size in bytes (1, 2, 4 or 8), the run's lowest bit and its length, all within the word.
    const bool bits = ok && out.type == FieldType::Bits;
    const auto word = f.integer("word", bits, 1, 8);
    const auto shift = f.integer("shift", bits, 0, 63);
    const auto width = f.integer("width", bits, 1, 32);
    if ((word || shift || width) && ok && !bits) errors.add(path, "has word, shift or width, which only bits fields take");
    std::optional<std::pair<std::int64_t, std::int64_t>> bits_domain;
    if (bits) {
      if (!word || !shift || !width) {
        ok = false;
      } else if (*word != 1 && *word != 2 && *word != 4 && *word != 8) {
        errors.add(f.where("word"), "must be 1, 2, 4 or 8");
        ok = false;
      } else if (*shift + *width > 8 * *word) {
        errors.add(f.where("width"), "runs past the word");
        ok = false;
      } else {
        out.size = static_cast<std::uint32_t>(*word);
        out.shift = static_cast<std::uint8_t>(*shift);
        out.width = static_cast<std::uint8_t>(*width);
        bits_domain = std::pair<std::int64_t, std::int64_t>{0, (std::int64_t{1} << *width) - 1};
      }
    }
    if (const toml::node* range = f.node("range", false)) {
      const auto domain = !ok ? std::nullopt : bits_domain ? bits_domain : domain_of(out.type);
      if (ok && !domain) {
        errors.add(f.where("range"), "applies only to whole-number fields");
      } else if (domain) {
        out.range = toml_read::range_of(*range, f.where("range"), errors, domain->first, domain->second);
      }
    }
    const auto bit = f.integer("bit", ok && out.type == FieldType::Bit, 0, 7);
    if (bit) {
      if (ok && out.type != FieldType::Bit) errors.add(f.where("bit"), "applies only to bit fields");
      out.bit = static_cast<std::uint8_t>(*bit);
    }
    if (const auto to = f.text("to", false)) {
      if (ok && out.type != FieldType::Ptr) errors.add(f.where("to"), "applies only to ptr fields");
      out.to = *to;
    }
    if (const auto table = f.text("enum", false)) {
      // A ptr's values are places in the game's image, from its start: what an object's first word leads to tells its class.
      if (ok && !domain_of(out.type) && !bits_domain && out.type != FieldType::Ptr) {
        errors.add(f.where("enum"), "applies only to whole-number fields, and to a ptr into the game's image");
      }
      out.enum_table = *table;
    }
    if (const auto table = f.text("bits", false)) {
      if (ok && !domain_of(out.type) && !bits_domain) errors.add(f.where("bits"), "applies only to whole-number fields");
      if (!out.enum_table.empty()) errors.add(f.where("bits"), "cannot stand beside enum: a field has one table");
      out.bits_table = *table;
    }
    const bool array = ok && out.type == FieldType::Array;
    const auto elem = f.text("elem", array);
    const auto len = f.integer("len", array, 1, 256);
    const auto stride = f.integer("stride", array, 1, kMaxCopySize);
    if ((elem || len || stride) && ok && !array) errors.add(path, "has elem, len or stride, which only arrays take");
    if (array) {
      if (elem) out.elem = *elem;
      if (len && stride) {
        out.len = static_cast<std::uint32_t>(*len);
        out.stride = static_cast<std::uint32_t>(*stride);
        out.size = out.len * out.stride;  // at most 256 × 0x4000
      } else {
        ok = false;
      }
    }
  }
  if (f.has("status")) {
    out.status = read_status(f, errors);
    if (!out.status) ok = false;
  }
  f.done();
  if (!ok) return std::nullopt;
  return out;
}

// The fields of a class or a param row, each within `bound` bytes.
std::vector<FieldLayout> read_fields(const toml::table& t, const std::string& path, Errors& errors,
                                     std::optional<std::uint32_t> bound, bool param) {
  std::vector<FieldLayout> fields;
  if (t.size() > 256) errors.add(path, "has more than 256 fields");
  for (auto&& [key, node] : t) {
    const std::string at = path + "." + std::string(key.str());
    if (!toml_read::is_identifier(key.str(), 64)) {
      errors.add(path, "has a field whose name is not 1 to 64 letters, digits and _");
      continue;
    }
    const toml::table* ft = node.as_table();
    if (ft == nullptr) {
      errors.add(at, "must be a table");
      continue;
    }
    std::optional<FieldLayout> field = read_field(*ft, std::string(key.str()), at, errors, param);
    if (!field) continue;
    if (field->is_far) {
      // Read by a copy of its own: a type of a few bytes, sixteen floats, or a short array, anywhere in the first MiB of
      // its object.
      const bool small = field->type != FieldType::Utf16 && field->type != FieldType::DlMap && field->size != 0 &&
                         (field->type == FieldType::Mat4f ||
                          field->size <= (field->type == FieldType::Array ? kMaxFarArray : kMaxFarBytes));
      if (!small) {
        errors.add(at + ".far",
                   "applies only to the whole numbers, f32, bool8, bit, bits, ptr, handle, vec3f, vec4f, mat4f, "
                   "dlvector and an array of at most 1024 bytes");
        continue;
      }
      if (std::uint64_t{field->off} + field->size > kMaxFarOffset) {
        errors.add(at, "runs past the first MiB of its object");
      }
    } else if (bound && std::uint64_t{field->off} + field->size > *bound) {
      errors.add(at, "runs past the class's copy size");
    }
    fields.push_back(std::move(*field));
  }
  return fields;
}

void read_class(const toml::table& t, std::string name, const std::string& path, Errors& errors, ClassLayout& out) {
  Table c(t, path, errors);
  out.name = std::move(name);
  if (const auto rtti = c.text("rtti", false)) out.rtti = *rtti;
  if (const auto singleton = c.text("singleton", false)) {
    if (!toml_read::is_identifier(*singleton, 128)) {
      errors.add(c.where("singleton"), "must be 1 to 128 letters, digits and _");
    }
    out.singleton = *singleton;
  }
  if (const auto size = c.integer("copy_size", false, 0, kMaxCopySize))
    out.copy_size = static_cast<std::uint32_t>(*size);
  if (const auto stride = c.integer("stride", false, 1, kMaxCopySize)) out.stride = static_cast<std::uint32_t>(*stride);
  if (!c.has("copy_size") && !c.has("stride")) errors.add(path, "needs a copy_size or a stride");
  if (out.copy_size && out.stride && *out.copy_size > *out.stride) {
    errors.add(c.where("copy_size"), "is larger than the stride");
  }
  out.status = read_status(c, errors).value_or(LayoutStatus::Lead);
  const std::optional<std::uint32_t> bound = out.copy_size ? out.copy_size : out.stride;
  if (const toml::table* fields = c.table("fields", false)) {
    out.fields = read_fields(*fields, c.where("fields"), errors, bound, false);
  }
  // The far fields' places in the reader's buffer: past the copy, each at a multiple of eight. They need a class
  // that is copied by its size (not an element of a run), and a copy of nothing only where every field is far and
  // no class is checked (the check reads the object's first word).
  const bool any_far = std::any_of(out.fields.begin(), out.fields.end(), [](const FieldLayout& f) { return f.is_far; });
  const bool all_far = !out.fields.empty() &&
                       std::all_of(out.fields.begin(), out.fields.end(), [](const FieldLayout& f) { return f.is_far; });
  if (any_far && !out.copy_size) {
    errors.add(path, "has far fields, which need a copy_size (0 where every field is far)");
  }
  if (out.copy_size && *out.copy_size == 0) {
    if (!all_far) errors.add(c.where("copy_size"), "may be 0 only where every field is far");
    if (!out.rtti.empty()) {
      errors.add(c.where("copy_size"), "must hold the object's first 8 bytes where the class has an rtti");
    }
  }
  std::uint32_t next = (out.copy_size.value_or(0) + 7u) & ~7u;
  for (FieldLayout& f : out.fields) {
    if (!f.is_far) continue;
    f.far_at = next;
    next += (f.size + 7u) & ~7u;
  }
  out.far_bytes = next - out.copy_size.value_or(0);
  if (!any_far) out.far_bytes = 0;
  c.done();
}

void read_enum(const toml::table& t, std::string name, const std::string& path, Errors& errors, EnumTable& out) {
  Table e(t, path, errors);
  out.name = std::move(name);
  if (const toml::table* values = e.table("values", true)) {
    if (values->empty() || values->size() > 4096) errors.add(e.where("values"), "must map 1 to 4096 raw values");
    for (auto&& [key, node] : *values) {
      const std::string_view k = key.str();
      std::int64_t raw = 0;
      const auto [end, ec] = std::from_chars(k.data(), k.data() + k.size(), raw);
      if (ec != std::errc{} || end != k.data() + k.size()) {
        errors.add(e.where("values"), "has a key that is not a whole number");
        continue;
      }
      const auto* s = node.as_string();
      if (s == nullptr || !toml_read::is_identifier(s->get(), 64)) {
        errors.add(e.where("values") + "." + std::string(k), "must be an enum value's name");
        continue;
      }
      out.values.emplace_back(raw, s->get());
    }
    std::sort(out.values.begin(), out.values.end());
    for (std::size_t i = 1; i < out.values.size(); ++i) {
      if (out.values[i].first == out.values[i - 1].first) errors.add(e.where("values"), "maps one raw value twice");
    }
  }
  e.done();
}

void read_param(const toml::table& t, std::string name, const std::string& path, Errors& errors, ParamLayout& out) {
  Table p(t, path, errors);
  out.name = std::move(name);
  if (const auto slot = p.integer("slot", true, 0, 1023)) out.slot = static_cast<std::uint32_t>(*slot);
  // (Two rows at the least: a row's size is measured between neighbours, and a table of one row has none.)
  if (const auto rows = p.integer("rows", true, 2, 0xFFFF)) out.rows = static_cast<std::uint32_t>(*rows);
  const auto row = p.integer("row_size", true, 1, kMaxCopySize);
  if (row) out.row_size = static_cast<std::uint32_t>(*row);
  if (const auto mark = p.integer("type_mark", false, 1, 0xFFFF'FFFFLL)) out.type_mark = static_cast<std::uint32_t>(*mark);
  out.status = read_status(p, errors).value_or(LayoutStatus::Lead);
  if (const toml::table* fields = p.table("fields", true)) {
    out.fields = read_fields(*fields, p.where("fields"), errors,
                             row ? std::optional<std::uint32_t>(out.row_size) : std::nullopt, true);
  }
  p.done();
}

// [task]. A confirmed one holds every key. A lead may hold only its group (the derivation's offline round gives the
// group's index, and the in-game round R1 finds the rest): it is `partial` then, and discovery never registers with it.
TaskLayout read_task(const toml::table& t, Errors& errors) {
  Table k(t, "task", errors);
  TaskLayout out;
  const toml::node* status = t.get("status");
  const std::optional<std::string_view> stated = status != nullptr ? status->value<std::string_view>() : std::nullopt;
  const bool lead = !stated || *stated != "confirmed";
  const bool full = !lead || k.has("register_abi") || k.has("vtable_slots") || k.has("run_slot") || k.has("object_size");
  out.partial = !full;
  if (const toml::table* group = k.table("group", true)) {
    Table g(*group, k.where("group"), errors);
    if (const auto name = g.text("name", true)) {
      if (!toml_read::is_identifier(*name, 64)) errors.add(g.where("name"), "must be 1 to 64 letters, digits and _");
      out.group_name = *name;
    }
    if (const auto index = g.integer("index", true, 0, 4095)) out.group_index = static_cast<std::uint32_t>(*index);
    g.done();
  }
  if (const toml::table* abi = k.table("register_abi", full)) {
    Table a(*abi, k.where("register_abi"), errors);
    const auto reg = [&](std::string_view key, ArgRegister& to) {
      const auto name = a.text(key, true);
      if (!name) return false;
      for (const ArgRegister r : {ArgRegister::Rcx, ArgRegister::Rdx, ArgRegister::R8, ArgRegister::R9}) {
        if (*name == to_string(r)) {
          to = r;
          return true;
        }
      }
      errors.add(a.where(key), "must be one of rcx, rdx, r8, r9");
      return false;
    };
    const bool t = reg("task", out.register_abi.task);
    const bool i = reg("instance", out.register_abi.instance);
    const bool g = reg("group", out.register_abi.group);
    const RegisterAbi& r = out.register_abi;
    if (t && i && g && (r.task == r.instance || r.task == r.group || r.instance == r.group)) {
      errors.add(k.where("register_abi"), "must name three different registers");
    }
    a.done();
  }
  const auto slots = k.integer("vtable_slots", full, 1, 64);
  if (slots) out.vtable_slots = static_cast<std::uint32_t>(*slots);
  if (const auto run = k.integer("run_slot", full, 0, 63)) {
    out.run_slot = static_cast<std::uint32_t>(*run);
    if (slots && out.run_slot >= out.vtable_slots) errors.add(k.where("run_slot"), "must be below vtable_slots");
  }
  if (const auto size = k.integer("object_size", full, 0, kMaxCopySize))
    out.object_size = static_cast<std::uint32_t>(*size);
  out.status = read_status(k, errors).value_or(LayoutStatus::Lead);
  k.done();
  return out;
}

std::vector<std::uint32_t> read_ids(Table& t, std::string_view key, Errors& errors) {
  std::vector<std::uint32_t> out;
  const toml::array* ids = t.array(key, false);
  if (ids == nullptr) return out;
  if (ids->size() > 64) errors.add(t.where(key), "has more than 64 ids");
  for (std::size_t i = 0; i < ids->size() && i < 64; ++i) {
    if (const auto id =
            toml_read::integer_of(*ids->get(i), toml_read::indexed(t.where(key), i), errors, 0, 0xFFFFFFFFLL)) {
      out.push_back(static_cast<std::uint32_t>(*id));
    }
  }
  return out;
}

// The key in [fmg] of the tables of a kind of item's names, by proto::ItemKind.
constexpr std::array<std::string_view, proto::kItemKinds> kItemNames{"goods_names", "weapon_names", "armour_names",
                                                                     "talisman_names", "ash_names"};

// The table in [wares] of a kind of thing, by proto::ItemKind.
constexpr std::array<std::string_view, proto::kItemKinds> kWareThings{"goods", "weapons", "armour", "talismans", "ashes"};

// [wares]: the shops' rows and the kinds of things in them (layout.hpp, WaresLayout).
WaresLayout read_wares(const toml::table& table, Errors& errors) {
  Table w(table, "wares", errors);
  WaresLayout out;
  out.status = read_status(w, errors).value_or(LayoutStatus::Lead);
  const auto whole = [](const FieldLayout& x) {
    return !x.is_far && (x.type == FieldType::U8 || x.type == FieldType::U16 || x.type == FieldType::U32 ||
                         x.type == FieldType::I32);
  };
  if (const toml::table* shop = w.table("shop", true)) {
    read_param(*shop, "shop", "wares.shop", errors, out.shop);
    constexpr std::array<std::string_view, 9> kFields{"thing", "kind", "price", "coin", "amount", "set", "icon", "offer", "stock"};
    const auto known = [&](const FieldLayout& x) {
      return whole(x) && std::ranges::find(kFields, x.name) != kFields.end() &&
             (x.name != "amount" || x.type == FieldType::U16);
    };
    if (!out.shop.field("thing") || !out.shop.field("kind") || !std::ranges::all_of(out.shop.fields, known)) {
      errors.add("wares.shop.fields", "must be thing and kind and, where known, price, coin, amount (u16), set, icon, offer "
                                      "and stock (whole numbers)");
    }
  }
  std::vector<std::uint32_t> kinds;
  for (std::size_t k = 0; k < kWareThings.size(); ++k) {
    const toml::table* const t = w.table(kWareThings[k], false);
    if (t == nullptr) continue;
    const std::string path = "wares." + std::string(kWareThings[k]);
    Table one(*t, path, errors);
    WaresLayout::Thing thing;
    if (const auto kind = one.integer("kind", true, 0, 255)) thing.kind = static_cast<std::uint32_t>(*kind);
    if (std::ranges::find(kinds, thing.kind) != kinds.end()) errors.add(one.where("kind"), "is another kind's as well");
    kinds.push_back(thing.kind);
    const auto tab_of = [&](std::string_view name, const std::string& where) {
      const auto at = std::ranges::find(proto::kWareTabs, name);
      if (at == proto::kWareTabs.end()) errors.add(where, "is no tab of the wares");
      return static_cast<proto::WareTab>(at == proto::kWareTabs.end() ? 0 : at - proto::kWareTabs.begin());
    };
    if (const auto tab = one.text("tab", true)) thing.tab = tab_of(*tab, one.where("tab"));
    if (const toml::table* const tabs = one.table("tabs", false)) {
      Table groups(*tabs, one.where("tabs"), errors);
      for (const auto& [name, list] : *tabs) {
        const proto::WareTab tab = tab_of(name.str(), groups.where(name.str()));
        for (const std::uint32_t group : read_ids(groups, name.str(), errors)) thing.groups.emplace_back(group, tab);
      }
      groups.done();
    }
    if (const auto by = read_ids(one, "by_number", errors); !by.empty()) {
      if (by.size() != 2 || by[0] == 0 || by[1] == 0) {
        errors.add(one.where("by_number"), "must be two numbers above 0");
      } else {
        thing.div = by[0];
        thing.mod = by[1];
      }
    }
    thing.infos = read_ids(one, "infos", errors);
    thing.words = read_ids(one, "words", errors);
    if (thing.infos.size() > 4) errors.add(one.where("infos"), "has more than 4 tables");
    if (thing.words.size() > 4) errors.add(one.where("words"), "has more than 4 tables");
    if (const toml::table* sheet = one.table("sheet", true)) {
      read_param(*sheet, std::string(kWareThings[k]), path + ".sheet", errors, thing.sheet);
      const auto known = [&](const FieldLayout& x) {
        return whole(x) && (x.name == "icon" || x.name == "group" || x.name == "order" ||
                            (x.name == "sell" && x.type == FieldType::I32));
      };
      if (!thing.sheet.field("icon") || !std::ranges::all_of(thing.sheet.fields, known)) {
        errors.add(path + ".sheet.fields", "must be icon and, where known, group, order and sell (i32; whole numbers)");
      }
      if (thing.sheet.row_size > proto::kWareRow) errors.add(path + ".sheet.row_size", "is larger than a thing's row may be");
      if (!thing.groups.empty() && !thing.sheet.field("group") == (thing.div == 0)) {
        errors.add(one.where("tabs"), "needs either the sheet's group or by_number");
      }
    }
    one.done();
    out.things[k] = std::move(thing);
  }
  if (kinds.empty()) errors.add("wares", "names no kind of thing");
  if (const toml::table* const t = w.table("own", false)) {
    Table one(*t, "wares.own", errors);
    WaresLayout::Own own;
    const auto take = [&](std::string_view key, std::uint32_t& into, std::int64_t most, std::uint32_t whole) {
      const auto v = one.integer(key, true, 0, most);
      if (v && *v % whole != 0) errors.add(one.where(key), "must be a multiple of " + std::to_string(whole));
      if (v) into = static_cast<std::uint32_t>(*v);
    };
    take("list", own.list, kMaxFarOffset - 8, 8);
    take("len", own.len, kMaxFarOffset - 4, 4);
    take("used", own.used, kMaxFarOffset - 4, 4);
    take("step", own.step, 256, 4);
    take("one", own.one, 252, 4);
    take("thing", own.thing, 252, 4);
    take("many", own.many, 252, 4);
    const auto [least, last] = std::minmax({own.list, own.len, own.used});
    if (last - least > WaresLayout::kOwnHead - 8) errors.add("wares.own", "has the list's head too far apart");
    if (std::max({own.one, own.thing, own.many}) + 4 > own.step) errors.add(one.where("step"), "is less than an entry needs");
    if (own.one == own.thing || own.one == own.many || own.thing == own.many) {
      errors.add("wares.own", "names one place of an entry twice");
    }
    const std::vector<std::uint32_t> bits = read_ids(one, "kinds", errors);
    std::vector<std::uint32_t> sorted = bits;
    std::ranges::sort(sorted);
    if (bits.size() != own.kinds.size() || sorted.back() > 15 || std::ranges::adjacent_find(sorted) != sorted.end()) {
      errors.add(one.where("kinds"), "must be five different numbers below 16: of goods, weapons, armour, talismans and ashes");
    } else {
      std::ranges::copy(bits, own.kinds.begin());
    }
    own.status = read_status(one, errors).value_or(LayoutStatus::Lead);
    one.done();
    out.own = own;
  }
  w.done();
  return out;
}

// Places of the gear, each below the array's length and none named twice.
std::vector<std::uint32_t> read_places(Table& t, std::string_view key, bool required, std::size_t most,
                                       std::vector<std::uint32_t>& taken, Errors& errors) {
  std::vector<std::uint32_t> out;
  const toml::array* const list = t.array(key, required);
  if (list == nullptr) return out;
  if (list->empty() || list->size() > most) {
    errors.add(t.where(key), "must be 1 to " + std::to_string(most) + " places");
    return out;
  }
  for (std::size_t i = 0; i < list->size(); ++i) {
    const std::string where = toml_read::indexed(t.where(key), i);
    const auto at = toml_read::integer_of(*list->get(i), where, errors, 0, 63);
    if (!at) continue;
    if (std::ranges::find(taken, static_cast<std::uint32_t>(*at)) != taken.end()) errors.add(where, "is named twice");
    taken.push_back(static_cast<std::uint32_t>(*at));
    out.push_back(static_cast<std::uint32_t>(*at));
  }
  return out;
}

// A body's `rods`, six numbers each: from which joint to which, then in millimetres its radius, how far it goes on past
// the second, and the least and the most from joint to joint.
void read_rods(Table& r, JointBody& b, Errors& errors) {
  const toml::array* const list = r.array("rods", false);
  if (list == nullptr) return;
  if (list->empty() || list->size() > proto::kFigureRods) {
    errors.add(r.where("rods"), "must be 1 to " + std::to_string(proto::kFigureRods) + " rods");
    return;
  }
  if (b.own_axes) errors.add(r.where("rods"), "need the world's axes");
  for (std::size_t i = 0; i < list->size(); ++i) {
    const std::string where = toml_read::indexed(r.where("rods"), i);
    const toml::array* const six = list->get(i)->as_array();
    if (six == nullptr || six->size() != 6) {
      errors.add(where, "must be six numbers: from, to, radius, past, least, most");
      continue;
    }
    constexpr std::array<std::array<std::int64_t, 2>, 6> kBounds{
        {{0, 1023}, {0, 1023}, {10, 2000}, {0, 1000}, {1, 5000}, {1, 5000}}};
    std::array<std::int64_t, 6> v{};
    bool all = true;
    for (std::size_t k = 0; k < v.size(); ++k) {
      const auto n =
          toml_read::integer_of(*six->get(k), toml_read::indexed(where, k), errors, kBounds[k][0], kBounds[k][1]);
      all = all && n.has_value();
      v[k] = n.value_or(0);
    }
    if (!all) continue;
    if (v[0] == v[1]) errors.add(where, "has one joint for both its ends");
    if (v[4] >= v[5]) errors.add(where, "must have the least length before the most");
    const auto metres = [](std::int64_t mm) { return static_cast<float>(mm) / 1000.0f; };
    b.rods.push_back(JointRod{static_cast<std::uint32_t>(v[0]), static_cast<std::uint32_t>(v[1]), metres(v[2]),
                              metres(v[3]), metres(v[4]), metres(v[5])});
  }
}

// [joints]: the bodies whose neck and head are known (layout.hpp, JointBody). Lengths in the file are millimetres.
JointsLayout read_joints(const toml::table& table, Errors& errors) {
  Table t(table, "joints", errors);
  JointsLayout out;
  if (const auto size = t.integer("row_size", true, 0x30, 0x100)) out.row_size = static_cast<std::uint32_t>(*size);
  if (out.row_size % 16 != 0) errors.add(t.where("row_size"), "must be a multiple of 16");
  const toml::array* const list = t.array("body", true);
  if (list != nullptr && (list->empty() || list->size() > kMaxJointBodies)) {
    errors.add(t.where("body"), "must be 1 to " + std::to_string(kMaxJointBodies) + " bodies");
  }
  for (std::size_t i = 0; list != nullptr && i < list->size() && i < kMaxJointBodies; ++i) {
    const std::string where = toml_read::indexed(t.where("body"), i);
    const toml::table* const row = list->get(i)->as_table();
    if (row == nullptr) {
      errors.add(where, "must be a table");
      continue;
    }
    Table r(*row, where, errors);
    JointBody b;
    const auto metres = [](std::int64_t mm) { return static_cast<float>(mm) / 1000.0f; };
    const auto between = [&](std::string_view key, std::int64_t most, float& from, float& to) {
      const toml::array* const two = r.array(key, true);
      if (two == nullptr) return;
      if (two->size() != 2) {
        errors.add(r.where(key), "must be the least and the most");
        return;
      }
      const auto a = toml_read::integer_of(*two->get(0), toml_read::indexed(r.where(key), 0), errors, 1, most);
      const auto z = toml_read::integer_of(*two->get(1), toml_read::indexed(r.where(key), 1), errors, 1, most);
      if (!a || !z) return;
      if (*a >= *z) errors.add(r.where(key), "must be the least and the most");
      from = metres(*a);
      to = metres(*z);
    };
    if (const auto model = r.integer("model", true, 0, 9999)) b.model = *model;
    if (const auto neck = r.integer("neck", true, 0, 1023)) b.neck = static_cast<std::uint32_t>(*neck);
    if (const auto head = r.integer("head", true, 0, 1023)) b.head = static_cast<std::uint32_t>(*head);
    if (const auto axes = r.text("axes", false)) {
      b.own_axes = *axes == "body";
      if (!b.own_axes && *axes != "world") errors.add(r.where("axes"), "must be \"world\" or \"body\"");
    }
    between("neck_mm", 5000, b.neck_from_m, b.neck_to_m);
    between("up_mm", 50000, b.low_m, b.high_m);
    if (const auto aside = r.integer("aside_mm", true, 1, 50000)) b.aside_m = metres(*aside);
    if (const auto crown = r.integer("crown_mm", true, 0, 10000)) b.crown_m = metres(*crown);
    read_rods(r, b, errors);
    b.status = read_status(r, errors).value_or(LayoutStatus::Lead);
    r.done();
    if (b.neck == b.head) errors.add(where, "has one joint for the neck and the head");
    if (out.of(b.model) != nullptr) errors.add(where + ".model", "has a row already");
    out.bodies.push_back(b);
  }
  t.done();
  return out;
}

// The places of the pointers on a way through the game's objects, in turn.
std::vector<std::uint32_t> read_hops(Table& t, Errors& errors) {
  std::vector<std::uint32_t> out;
  const toml::array* hops = t.array("hops", true);
  if (hops == nullptr) return out;
  if (hops->size() > kMaxHops) errors.add(t.where("hops"), "has more than " + std::to_string(kMaxHops) + " steps");
  for (std::size_t i = 0; i < hops->size() && i < kMaxHops; ++i) {
    const std::string where = toml_read::indexed(t.where("hops"), i);
    const auto hop = toml_read::integer_of(*hops->get(i), where, errors, 0, 0xFFFF);
    if (hop && *hop % 8 != 0) errors.add(where, "must be a multiple of 8");
    if (hop) out.push_back(static_cast<std::uint32_t>(*hop));
  }
  return out;
}

// ---- The build's table (schema 2) ----

template <class E, std::size_t N>
using Words = std::array<std::pair<std::string_view, E>, N>;

constexpr Words<Recipe, 6> kRecipes = {{{"accessor", Recipe::Accessor},
                                        {"class", Recipe::Class},
                                        {"instance_class", Recipe::InstanceClass},
                                        {"table", Recipe::Table},
                                        {"relation", Recipe::Relation},
                                        {"invariant", Recipe::Invariant}}};
constexpr Words<ItemCheck, 8> kChecks = {{{"placement", ItemCheck::Placement},
                                          {"agree", ItemCheck::Agree},
                                          {"witness", ItemCheck::Witness},
                                          {"digest", ItemCheck::Digest},
                                          {"class", ItemCheck::Class},
                                          {"self_test", ItemCheck::SelfTest},
                                          {"second_source", ItemCheck::SecondSource},
                                          {"verdict", ItemCheck::Verdict}}};
constexpr Words<Verdict, 4> kVerdicts = {
    {{"adds", Verdict::Adds}, {"removes", Verdict::Removes}, {"reads", Verdict::Reads}, {"unknown", Verdict::Unknown}}};
constexpr Words<IdKind, kIdKindCount> kItemKinds = {
    {{"static", IdKind::Static}, {"function", IdKind::Function}, {"class", IdKind::Class}, {"table", IdKind::Table}}};

template <class E, std::size_t N>
std::optional<E> word_of(const Words<E, N>& words, std::string_view text) noexcept {
  for (const auto& [name, value] : words) {
    if (name == text) return value;
  }
  return std::nullopt;
}

// Which kinds a recipe finds (proposal 0005 §6.1).
bool recipe_finds(Recipe r, IdKind kind) noexcept {
  switch (r) {
    case Recipe::Accessor:
    case Recipe::InstanceClass:
    case Recipe::Invariant: return kind == IdKind::Static;
    case Recipe::Class: return kind == IdKind::Class;
    case Recipe::Table: return kind == IdKind::Table;
    case Recipe::Relation: return kind == IdKind::Function || kind == IdKind::Static;
  }
  return false;
}

// A list of distinct words of one of the closed sets above, 0 to `max` of them.
template <class E, std::size_t N>
std::vector<E> read_words(Table& t, std::string_view key, bool required, const Words<E, N>& words, std::size_t max,
                          const char* problem, Errors& errors) {
  std::vector<E> out;
  const toml::array* list = t.array(key, required);
  if (list == nullptr) return out;
  if (list->size() > max) errors.add(t.where(key), "has more than " + std::to_string(max) + " items");
  for (std::size_t i = 0; i < list->size() && i < max; ++i) {
    const toml::node* node = list->get(i);
    const auto* text = node != nullptr ? node->as_string() : nullptr;
    const std::optional<E> value = text != nullptr ? word_of(words, text->get()) : std::nullopt;
    if (!value) {
      errors.add(toml_read::indexed(t.where(key), i), problem);
    } else if (std::find(out.begin(), out.end(), *value) != out.end()) {
      errors.add(toml_read::indexed(t.where(key), i), "is listed twice");
    } else {
      out.push_back(*value);
    }
  }
  return out;
}

// A list of offsets from the start of the image, each above 0 and below `image_size`, none twice; `ascending` wants
// them in order too.
std::vector<std::uint32_t> read_rvas(Table& t, std::string_view key, bool required, std::size_t max,
                                     std::uint32_t image_size, bool ascending, Errors& errors) {
  std::vector<std::uint32_t> out;
  const toml::array* list = t.array(key, required);
  if (list == nullptr) return out;
  if (list->size() > max) errors.add(t.where(key), "has more than " + std::to_string(max) + " offsets");
  for (std::size_t i = 0; i < list->size() && i < max; ++i) {
    const toml::node* node = list->get(i);
    const std::string path = toml_read::indexed(t.where(key), i);
    if (node == nullptr) continue;
    const auto rva = toml_read::integer_of(*node, path, errors, 1, 0xFFFFFFFFLL);
    if (!rva) continue;
    const auto value = static_cast<std::uint32_t>(*rva);
    if (value >= image_size) {
      errors.add(path, "lies outside the build's image");
    } else if (std::find(out.begin(), out.end(), value) != out.end()) {
      errors.add(path, "is listed twice");
    } else if (ascending && !out.empty() && value < out.back()) {
      errors.add(path, "must be above the offset before it");
    } else {
      out.push_back(value);
    }
  }
  return out;
}

bool lower_hex(std::string_view s, std::size_t digits) noexcept {
  return s.size() == digits &&
         std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

// One [item.<label>]: { id, kind, rva | vtables, length?, stride?, count?, found_by, witnesses?, digest?, verdict?,
// checks?, status? }. Numbers, our labels and fixed words only: no key of it can carry a byte of the game.
void read_item(const toml::table& t, std::string label, const std::string& path, std::uint32_t image_size,
               Errors& errors, ItemEntry& out) {
  Table i(t, path, errors);
  out.label = std::move(label);
  std::optional<IdKind> kind;
  if (const auto text = i.text("kind", true)) {
    kind = word_of(kItemKinds, *text);
    if (!kind) errors.add(i.where("kind"), "must be one of static, function, class, table");
  }
  if (kind) out.kind = *kind;
  if (const auto id = i.integer("id", true, 1000, 4999)) {
    out.id = static_cast<std::uint32_t>(*id);
    if (kind && kind_of_number(out.id) != kind) errors.add(i.where("id"), "lies outside its kind's block");
  }
  const bool is_class = kind == IdKind::Class;
  // Where it is: a class has its tables of methods, everything else one offset.
  if (kind && is_class) {
    out.vtables = read_rvas(i, "vtables", true, kMaxVtables, image_size, true, errors);
    if (i.has("vtables") && out.vtables.empty()) errors.add(i.where("vtables"), "must list 1 to 64 offsets");
  } else if (kind) {
    if (const auto rva = i.integer("rva", true, 1, 0xFFFFFFFFLL)) {
      out.rva = static_cast<std::uint32_t>(*rva);
      if (out.rva >= image_size) {
        errors.add(i.where("rva"), "lies outside the build's image");
      } else if (kind == IdKind::Static && out.rva % 8 != 0) {
        errors.add(i.where("rva"), "must be a multiple of 8 for a static");
      }
    }
  }
  if (kind == IdKind::Function) {
    if (const auto length = i.integer("length", true, 1, kMaxFunctionLength)) {
      out.length = static_cast<std::uint32_t>(*length);
      if (out.rva < image_size && out.length > image_size - out.rva) {
        errors.add(i.where("length"), "runs past the build's image");
      }
    }
    if (const auto digest = i.text("digest", false)) {
      if (!lower_hex(*digest, kDigestHexDigits)) {
        errors.add(i.where("digest"), "must be 32 lower-case hex digits");
      } else {
        out.digest = *digest;
      }
    }
    if (const auto verdict = i.text("verdict", false)) {
      out.verdict = word_of(kVerdicts, *verdict);
      if (!out.verdict) errors.add(i.where("verdict"), "must be one of adds, removes, reads, unknown");
    }
  }
  if (kind == IdKind::Table) {
    if (const auto stride = i.integer("stride", true, 8, 64)) out.stride = static_cast<std::uint32_t>(*stride);
    if (const auto count = i.integer("count", true, 1, 65536)) out.count = static_cast<std::uint32_t>(*count);
    if (out.rva < image_size && static_cast<std::uint64_t>(out.stride) * out.count > image_size - out.rva) {
      errors.add(i.where("count"), "runs past the build's image");
    }
  }
  out.found_by = read_words(i, "found_by", true, kRecipes, kRecipes.size(),
                            "must be one of accessor, class, instance_class, table, relation, invariant", errors);
  if (i.has("found_by") && out.found_by.empty()) errors.add(i.where("found_by"), "must name at least one recipe");
  for (const Recipe r : out.found_by) {
    if (kind && !recipe_finds(r, *kind)) {
      errors.add(i.where("found_by"), std::string("names ") + to_string(r) + ", which finds no " + to_string(*kind));
    }
  }
  if (kind && !is_class) {
    out.witnesses = read_rvas(i, "witnesses", false, kMaxWitnesses, image_size, false, errors);
  }
  out.checks = read_words(i, "checks", false, kChecks, kChecks.size(),
                          "must be one of placement, agree, witness, digest, class, self_test, second_source, verdict",
                          errors);
  if (const auto status = read_status(i, errors)) out.status = *status;
  i.done();

  // A check an entry claims must have what it checks; one recipe alone never confirms an id (proposal 0005 §7.1).
  if (out.passed(ItemCheck::Witness) && out.witnesses.empty()) {
    errors.add(path + ".checks", "names witness, but the entry has no witnesses");
  }
  if (out.passed(ItemCheck::Digest) && out.digest.empty()) {
    errors.add(path + ".checks", "names digest, but the entry has no digest");
  }
  if (out.passed(ItemCheck::Verdict) && !out.verdict) {
    errors.add(path + ".checks", "names verdict, but the entry has no verdict");
  }
  if (out.status == LayoutStatus::Confirmed && kind) {
    const auto lacks = [&](ItemCheck c) {
      if (!out.passed(c)) errors.add(path + ".status", std::string("is confirmed without the check ") + to_string(c));
    };
    lacks(ItemCheck::Placement);
    lacks(ItemCheck::Agree);
    if (is_class) {
      lacks(ItemCheck::Class);
    } else {
      lacks(ItemCheck::Witness);
    }
    if (kind == IdKind::Function) lacks(ItemCheck::Digest);
  }
}

// [provenance]: { method, tool, tool_sha256, round, date, leads? }.
TableProvenance read_provenance(const toml::table& t, Errors& errors) {
  Table p(t, "provenance", errors);
  TableProvenance out;
  if (const auto method = p.text("method", true)) {
    if (*method != "own-derivation") errors.add(p.where("method"), "must be own-derivation");  // O4, O48
  }
  const auto version_form = [](std::string_view s) {
    return !s.empty() && s.size() <= 48 && std::all_of(s.begin(), s.end(), [](char c) {
      return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' ||
             c == '+' || c == '-';
    });
  };
  if (const auto tool = p.text("tool", true)) {
    if (!version_form(*tool)) {
      errors.add(p.where("tool"), "must be a version label of 1 to 48 letters, digits and . _ + -");
    } else {
      out.tool = *tool;
    }
  }
  if (const auto sha = p.text("tool_sha256", true)) {
    if (!lower_hex(*sha, 64)) {
      errors.add(p.where("tool_sha256"), "must be 64 lower-case hex digits");
    } else {
      out.tool_sha256 = *sha;
    }
  }
  if (const auto round = p.text("round", true)) {
    if (!is_id_label(*round)) {
      errors.add(p.where("round"), "must be a label of ours: lower-case letters, digits and _");
    } else {
      out.round = *round;
    }
  }
  if (const auto date = p.text("date", true)) {
    if (!toml_read::is_date(*date)) {
      errors.add(p.where("date"), "must be a date, YYYY-MM-DD");
    } else {
      out.date = *date;
    }
  }
  if (const toml::array* leads = p.array("leads", false)) {
    if (auto list = toml_read::strings_of(*leads, p.where("leads"), errors, 16, 64)) out.leads = std::move(*list);
  }
  p.done();
  return out;
}

// One table of a field's bits: values = { 4 = "modal", 16 = "main", ... }, each key one bit.
void read_bits(const toml::table& t, std::string name, const std::string& path, Errors& errors, BitsTable& out) {
  Table e(t, path, errors);
  out.name = std::move(name);
  if (const toml::table* values = e.table("values", true)) {
    if (values->empty() || values->size() > 32) errors.add(e.where("values"), "must name 1 to 32 bits");
    for (auto&& [key, node] : *values) {
      const std::string_view k = key.str();
      std::uint32_t bit = 0;
      const auto [end, ec] = std::from_chars(k.data(), k.data() + k.size(), bit);
      if (ec != std::errc{} || end != k.data() + k.size() || !std::has_single_bit(bit)) {
        errors.add(e.where("values"), "has a key that is not one bit (a power of two)");
        continue;
      }
      const auto* s = node.as_string();
      if (s == nullptr || !toml_read::is_identifier(s->get(), 64)) {
        errors.add(e.where("values") + "." + std::string(k), "must be a bit's name");
        continue;
      }
      out.values.emplace_back(bit, s->get());
    }
    std::sort(out.values.begin(), out.values.end());
    for (std::size_t i = 1; i < out.values.size(); ++i) {
      if (out.values[i].first == out.values[i - 1].first) errors.add(e.where("values"), "names one bit twice");
    }
    for (std::size_t i = 0; i < out.values.size(); ++i) {
      for (std::size_t j = i + 1; j < out.values.size(); ++j) {
        if (out.values[i].second == out.values[j].second) errors.add(e.where("values"), "gives one name to two bits");
      }
    }
  }
  e.done();
}

// Each enum table total over the range of every field that uses it.
void check_enum_use(const std::vector<FieldLayout>& fields, const std::string& path,
                    const std::vector<EnumTable>& enums, Errors& errors) {
  for (const FieldLayout& f : fields) {
    if (f.enum_table.empty()) continue;
    const auto table =
        std::find_if(enums.begin(), enums.end(), [&](const EnumTable& e) { return e.name == f.enum_table; });
    if (table == enums.end()) {
      errors.add(path + "." + f.name + ".enum", "names no enum table of the file");
      continue;
    }
    if (!f.range) continue;
    if (f.range->second - f.range->first >= 4096) {
      errors.add(path + "." + f.name + ".range", "is wider than 4096 values, too wide for an enum");
      continue;
    }
    for (std::int64_t raw = f.range->first; raw <= f.range->second; ++raw) {
      if (!table->name_of(raw)) {
        errors.add(path + "." + f.name, "has a range its enum table does not cover");
        break;
      }
    }
  }
}

// Each bits table a field names is there, and every bit it names lies inside the field.
void check_bits_use(const std::vector<FieldLayout>& fields, const std::string& path,
                    const std::vector<BitsTable>& tables, Errors& errors) {
  for (const FieldLayout& f : fields) {
    if (f.bits_table.empty()) continue;
    const auto table =
        std::find_if(tables.begin(), tables.end(), [&](const BitsTable& b) { return b.name == f.bits_table; });
    if (table == tables.end()) {
      errors.add(path + "." + f.name + ".bits", "names no bits table of the file");
      continue;
    }
    const std::uint32_t width = f.width != 0 ? f.width : std::min<std::uint32_t>(f.size * 8, 32);
    for (const auto& [bit, name] : table->values) {
      if (width < 32 && bit >= (std::uint32_t{1} << width)) {
        errors.add(path + "." + f.name + ".bits", "names a table with a bit outside the field");
        break;
      }
    }
  }
}

}  // namespace

Expected<Layout, SchemaErrors> load_layout(const BuildProfile& profile, std::string_view text, const LayoutNeeds& needs,
                                           LayoutMode mode, std::string_view file) {
  return Layout::read(profile.entry(), profile.key(), text, needs, mode, file);
}

SchemaErrors check_layout(const BuildEntry& entry, std::string_view text, const LayoutNeeds& needs, LayoutMode mode,
                          std::string_view file) {
  auto layout = Layout::read(entry, proto::BuildKey{}, text, needs, mode, file);
  return layout ? SchemaErrors{} : std::move(layout.error());
}

std::vector<std::string> note_layout(const BuildEntry& entry, std::string_view text, const LayoutNeeds& needs,
                                     LayoutMode mode, std::string_view file) {
  std::vector<std::string> notes;
  const auto layout = Layout::read(entry, proto::BuildKey{}, text, needs, mode, file);
  if (!layout) return notes;
  for (const std::string_view name : layout->unused_bits()) {
    notes.push_back(std::string(file) + ": bits." + std::string(name) + ": no field names this table");
  }
  return notes;
}

std::string describe(const GroupNeeds& n) {
  const auto list = [](const char* word, const std::vector<std::string>& names) {
    std::string out;
    for (const std::string& name : names) out += (out.empty() ? word : ", ") + name;
    return out;
  };
  const std::size_t needed = n.confirmed + n.leads.size() + n.missing.size();
  std::string line = std::string(proto::to_string(n.group)) + ": ";
  if (needed != 0) line += std::to_string(n.confirmed) + " of " + std::to_string(needed) + " fields confirmed";
  line += list("; leads: ", n.leads) + list("; missing: ", n.missing);
  if (!n.rest.empty()) line += (needed != 0 ? "; " : "") + n.rest;
  return line + list("; runs without: ", n.without) + list("; a release needs: ", n.release);
}

std::vector<GroupNeeds> group_needs(const BuildEntry& entry, std::string_view text, const LayoutNeeds& needs,
                                    LayoutMode mode, std::string_view file) {
  std::vector<GroupNeeds> out;
  const auto layout = Layout::read(entry, proto::BuildKey{}, text, needs, mode, file);
  if (!layout) return out;
  const roles::Bound bound(*layout);
  for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
    GroupNeeds& n = out.emplace_back();
    n.group = static_cast<proto::Group>(g);
    for (std::size_t f = 0; f < roles::kFldCount; ++f) {
      const roles::FieldSpec& s = roles::spec(static_cast<roles::Fld>(f));
      if (s.use.boot || s.use.group != n.group) continue;
      const FieldLayout* field = bound.field(static_cast<roles::Fld>(f));
      std::string name = std::string(roles::label(s.cls)) + "." + std::string(s.name);
      const bool lead = field != nullptr && field->status.value_or(bound.cls(s.cls)->status) == LayoutStatus::Lead;
      if (roles::release_must(static_cast<roles::Fld>(f)) && (field == nullptr || lead)) n.release.push_back(name);
      if (field == nullptr) {
        (s.optional ? n.without : n.missing).push_back(std::move(name));
      } else if (s.optional) {
        continue;
      } else if (lead) {
        n.leads.push_back(std::move(name));
      } else {
        ++n.confirmed;
      }
    }
    // Every field is there, or none is needed, and something else keeps the group from running.
    if (const auto gap = bound.gap(n.group); gap && n.missing.empty()) {
      n.rest = std::string(gap->where) + " " + gap->problem;
    }
  }
  return out;
}

Expected<Layout, SchemaErrors> Layout::read(const BuildEntry& entry, proto::BuildKey build_key,
                                            std::string_view text, const LayoutNeeds& needs, LayoutMode mode,
                                            std::string_view file) {
  const std::string_view build_text = entry.key;
  Errors errors{std::string(file)};
  const std::optional<toml::table> doc = toml_read::parse(text, errors);
  if (!doc) return Unexpected{errors.take()};
  Table root(*doc, "", errors);
  Layout layout;
  layout.build_key_ = build_key;
  if (const auto schema = root.integer("schema", true, 1, 2)) layout.schema_ = static_cast<std::uint32_t>(*schema);
  if (const auto build = root.text("build", true)) {
    if (*build != build_text) errors.add("build", "is not the build the gate matched");  // R7
    layout.build_ = *build;
  }
  if (const auto from = root.text("derived_from", true)) {
    if (*from != "probe" && !toml_read::is_build_key(*from)) {
      errors.add("derived_from", "must be probe, or the key of the build it came from");
    }
    layout.derived_from_ = *from;
  }
  if (const auto record = root.text("probe_record", true)) {
    if (!toml_read::is_relative_path(*record)) errors.add("probe_record", "must be a relative path");
    layout.probe_record_ = *record;
  }
  if (const toml::table* task = root.table("task", needs.task)) layout.task_ = read_task(*task, errors);
  if (const toml::table* classes = root.table("class", false)) {
    if (classes->size() > 256) errors.add("class", "has more than 256 classes");
    for (auto&& [key, node] : *classes) {
      const std::string path = "class." + std::string(key.str());
      const toml::table* t = node.as_table();
      if (!toml_read::is_identifier(key.str(), 64) || t == nullptr) {
        errors.add("class", "has an entry that is not a table named with letters, digits and _");
        continue;
      }
      ClassLayout c;
      read_class(*t, std::string(key.str()), path, errors, c);
      layout.classes_.push_back(std::move(c));
    }
  }
  if (const toml::table* enums = root.table("enum", false)) {
    for (auto&& [key, node] : *enums) {
      const toml::table* t = node.as_table();
      if (!toml_read::is_identifier(key.str(), 64) || t == nullptr) {
        errors.add("enum", "has an entry that is not a table named with letters, digits and _");
        continue;
      }
      EnumTable e;
      read_enum(*t, std::string(key.str()), "enum." + std::string(key.str()), errors, e);
      layout.enums_.push_back(std::move(e));
    }
  }
  if (const toml::table* bits = root.table("bits", false)) {
    for (auto&& [key, node] : *bits) {
      const toml::table* t = node.as_table();
      if (!toml_read::is_identifier(key.str(), 64) || t == nullptr) {
        errors.add("bits", "has an entry that is not a table named with letters, digits and _");
        continue;
      }
      BitsTable b;
      read_bits(*t, std::string(key.str()), "bits." + std::string(key.str()), errors, b);
      layout.bits_.push_back(std::move(b));
    }
  }
  if (const toml::table* params = root.table("param", false)) {
    for (auto&& [key, node] : *params) {
      const toml::table* t = node.as_table();
      if (!toml_read::is_identifier(key.str(), 64) || t == nullptr) {
        errors.add("param", "has an entry that is not a table named with letters, digits and _");
        continue;
      }
      ParamLayout p;
      read_param(*t, std::string(key.str()), "param." + std::string(key.str()), errors, p);
      layout.params_.push_back(std::move(p));
    }
  }
  if (const toml::table* rows = root.table("place_rows", false)) {
    Table r(*rows, "place_rows", errors);
    PlaceRowsLayout out;
    for (const auto& [key, table] : {std::pair{"points", &out.points}, std::pair{"graces", &out.graces}}) {
      const toml::table* t = r.table(key, true);
      if (t == nullptr) continue;
      const std::string path = std::string("place_rows.") + key;
      read_param(*t, key, path, errors, *table);
      constexpr std::array<std::pair<std::string_view, FieldType>, 5> kFields{{{"map", FieldType::U32},
                                                                               {"pos", FieldType::Vec3f},
                                                                               {"name", FieldType::I32},
                                                                               {"flag", FieldType::U32},
                                                                               {"area", FieldType::I32}}};
      const bool graces = table == &out.graces;
      const auto want = std::span(kFields).first(graces ? 5 : 4);
      bool all = table->fields.size() == want.size();
      for (const auto& [name, type] : want) {
        const auto f = std::find_if(table->fields.begin(), table->fields.end(), [&](const FieldLayout& x) { return x.name == name; });
        all = all && f != table->fields.end() && f->type == type && !f->is_far;
      }
      if (!all) {
        errors.add(path + ".fields", graces ? "must be map (u32), pos (vec3f), name (i32), flag (u32) and area (i32)"
                                            : "must be map (u32), pos (vec3f), name (i32) and flag (u32)");
      }
    }
    r.done();
    layout.place_rows_ = std::move(out);
  }
  if (const toml::table* words = root.table("talk_words", false)) {
    Table w(*words, "talk_words", errors);
    TalkWordsLayout out;
    out.lines = read_ids(w, "lines", errors);
    out.answers = read_ids(w, "answers", errors);
    if (out.lines.empty()) errors.add(w.where("lines"), "names no table");
    if (out.lines.size() > 8) errors.add(w.where("lines"), "has more than 8 tables");
    if (out.answers.size() > 8) errors.add(w.where("answers"), "has more than 8 tables");
    out.status = read_status(w, errors).value_or(LayoutStatus::Lead);
    if (const toml::table* sheet = w.table("sheet", true)) {
      read_param(*sheet, "sheet", "talk_words.sheet", errors, out.sheet);
      const auto& f = out.sheet.fields;
      const auto known = [](const FieldLayout& x) {
        return (x.name == "text" || x.name == "voice" || x.name == "text_f" || x.name == "voice_f") &&
               x.type == FieldType::I32 && !x.is_far;
      };
      if (!out.sheet.field("text") || !std::all_of(f.begin(), f.end(), known)) {
        errors.add("talk_words.sheet.fields", "must be text and, where known, voice, text_f and voice_f (all i32)");
      }
    }
    w.done();
    layout.talk_words_ = std::move(out);
  }
  if (const toml::table* wares = root.table("wares", false)) layout.wares_ = read_wares(*wares, errors);
  if (const toml::table* fmg = root.table("fmg", false)) {
    Table f(*fmg, "fmg", errors);
    FmgLayout out;
    if (const auto indexing = f.text("indexing", true)) {
      if (*indexing != "loaded") errors.add(f.where("indexing"), "must be loaded");
      out.indexing = *indexing;
    }
    out.hops = read_hops(f, errors);
    if (const auto at = f.integer("groups_at", true, 0, 0x1000)) out.groups_at = static_cast<std::uint32_t>(*at);
    if (out.groups_at % 4 != 0) errors.add(f.where("groups_at"), "must be a multiple of 4");
    if (const auto stride = f.integer("group_stride", true, 1, 256))
      out.group_stride = static_cast<std::uint32_t>(*stride);
    out.npc_names = read_ids(f, "npc_names", errors);
    out.place_names = read_ids(f, "place_names", errors);
    if (out.npc_names.size() > 8) errors.add(f.where("npc_names"), "has more than 8 tables");
    if (out.place_names.size() > 8) errors.add(f.where("place_names"), "has more than 8 tables");
    for (std::size_t k = 0; k < kItemNames.size(); ++k) {
      out.item_names[k] = read_ids(f, kItemNames[k], errors);
      if (out.item_names[k].size() > 8) errors.add(f.where(kItemNames[k]), "has more than 8 tables");
    }
    if (const toml::array* leads = f.array("leads", false)) {
      const auto named = toml_read::strings_of(*leads, f.where("leads"), errors, kItemNames.size(), 32);
      for (std::size_t i = 0; named && i < named->size(); ++i) {
        const auto k = std::ranges::find(kItemNames, (*named)[i]) - kItemNames.begin();
        if (k == std::ssize(kItemNames) || out.item_names[static_cast<std::size_t>(k)].empty()) {
          errors.add(toml_read::indexed(f.where("leads"), i), "names no list of items' names that is here");
        } else {
          out.item_leads[static_cast<std::size_t>(k)] = true;
        }
      }
    }
    out.status = read_status(f, errors).value_or(LayoutStatus::Lead);
    f.done();
    layout.fmg_ = std::move(out);
  }
  if (const toml::table* gear = root.table("gear", false)) {
    Table g(*gear, "gear", errors);
    GearPlaces out;
    std::vector<std::uint32_t> taken;
    out.left = read_places(g, "left", true, 3, taken, errors);
    out.right = read_places(g, "right", true, 3, taken, errors);
    out.ammo = read_places(g, "ammo", false, 4, taken, errors);
    out.armour = read_places(g, "armour", true, 4, taken, errors);
    if (out.armour.size() != 4) errors.add(g.where("armour"), "must be the head's, the chest's, the arms' and the legs'");
    out.talismans = read_places(g, "talismans", false, 8, taken, errors);
    out.bare = read_ids(g, "bare", errors);
    g.done();
    const ClassLayout* const sheet = layout.find_class("player_data");
    const FieldLayout* const array = sheet != nullptr ? sheet->field("gear") : nullptr;
    if (array == nullptr) {
      errors.add("gear", "needs the array class.player_data.fields.gear");
    } else if (std::ranges::any_of(taken, [&](std::uint32_t at) { return at >= array->len; })) {
      errors.add("gear", "names a place past the array's end");
    }
    layout.gear_ = std::move(out);
  }
  if (const toml::table* sets = root.table("chr_sets", false)) {
    Table t(*sets, "chr_sets", errors);
    ChrSets out;
    const auto take = [&](std::string_view key, std::uint32_t& into, std::int64_t least, std::int64_t most, std::uint32_t whole) {
      const auto v = t.integer(key, true, least, most);
      if (v && *v % whole != 0) errors.add(t.where(key), "must be a multiple of " + std::to_string(whole));
      if (v) into = static_cast<std::uint32_t>(*v);
    };
    constexpr std::int64_t kFar = kMaxFarOffset - 1;
    take("records", out.records, 0, kFar, 8);
    take("record_step", out.record_step, 8, 0x1000, 8);
    take("first", out.first, 1, (1 << kHandleSetBits) - 2, 1);
    take("count", out.count, 1, 32, 1);
    take("blocks", out.blocks, 0, kFar, 8);
    take("block_step", out.block_step, 8, 0x1000, 8);
    take("number", out.number, 0, kMaxSetRecord - 4, 4);
    take("block", out.block, 0, kMaxSetRecord - 4, 4);
    take("slots_len", out.slots_len, 0, kMaxSetRecord - 4, 4);
    take("slots", out.slots, 0, kMaxSetRecord - 8, 8);
    take("slot_step", out.slot_step, 8, 0x100, 8);
    take("pairs", out.pairs, 0, kFar, 8);
    take("pairs_len", out.pairs_len, 0, kFar, 4);
    take("most", out.most, 1, 4096, 1);
    take("summoned", out.summoned, 0, (1 << kHandleSetBits) - 1, 1);
    if (const toml::array* types = t.array("invaders", false)) {
      for (const toml::node& n : *types) {
        const auto v = n.value_exact<std::int64_t>();
        if (!v || *v < 1 || *v > 0xFF || out.invaders.size() == kMaxInvaderTypes ||
            std::ranges::find(out.invaders, static_cast<std::uint8_t>(*v)) != out.invaders.end()) {
          errors.add(t.where("invaders"), "must be up to " + std::to_string(kMaxInvaderTypes) +
                                               " types from 1 to 255, each once");
          break;
        }
        out.invaders.push_back(static_cast<std::uint8_t>(*v));
      }
    }
    out.status = read_status(t, errors).value_or(LayoutStatus::Lead);
    t.done();
    if (out.first + out.count >= (1u << kHandleSetBits)) errors.add("chr_sets", "leaves no number for the open field's set");
    if (out.summoned < out.first || out.summoned >= out.first + out.count) {
      errors.add("chr_sets.summoned", "must be one of the sets from first on");
    }
    if (layout.find_class("characters") == nullptr) errors.add("chr_sets", "needs class.characters");
    layout.chr_sets_ = out;
  }
  if (const toml::table* joints = root.table("joints", false)) layout.joints_ = read_joints(*joints, errors);
  if (const toml::table* list = root.table("param_list", false)) {
    Table l(*list, "param_list", errors);
    ParamList out;
    if (const auto off = l.integer("off", true, 0, kMaxFarOffset - 1)) out.off = static_cast<std::uint32_t>(*off);
    if (const auto step = l.integer("step", true, 8, 0x1000)) out.step = static_cast<std::uint32_t>(*step);
    if (const auto len = l.integer("len", true, 1, 4096)) out.len = static_cast<std::uint32_t>(*len);
    if (const auto refs = l.integer("refs_off", true, 0, 0x1000)) out.refs_off = static_cast<std::uint32_t>(*refs);
    if (out.off % 8 != 0 || out.step % 8 != 0) errors.add("param_list", "holds pointers: off and step are multiples of 8");
    out.hops = read_hops(l, errors);
    out.status = read_status(l, errors).value_or(LayoutStatus::Lead);
    l.done();
    layout.param_list_ = std::move(out);
    for (const ParamLayout& p : layout.params_) {
      if (p.slot >= layout.param_list_->len) errors.add("param." + p.name + ".slot", "is past the end of param_list");
    }
    if (layout.place_rows_) {
      for (const ParamLayout* p : {&layout.place_rows_->points, &layout.place_rows_->graces}) {
        if (p->slot >= layout.param_list_->len) errors.add("place_rows." + p->name + ".slot", "is past the end of param_list");
      }
    }
    if (layout.talk_words_ && layout.talk_words_->sheet.slot >= layout.param_list_->len) {
      errors.add("talk_words.sheet.slot", "is past the end of param_list");
    }
    if (layout.wares_) {
      if (layout.wares_->shop.slot >= layout.param_list_->len) errors.add("wares.shop.slot", "is past the end of param_list");
      for (const auto& t : layout.wares_->things) {
        if (t && t->sheet.slot >= layout.param_list_->len) {
          errors.add("wares." + t->sheet.name + ".sheet.slot", "is past the end of param_list");
        }
      }
    }
  }
  if (const toml::table* dlrf = root.table("dlrf", false)) {
    Table d(*dlrf, "dlrf", errors);
    DlrfLayout out;
    if (const auto off = d.integer("name_ptr_off", true, 0, 0x1000))
      out.name_ptr_off = static_cast<std::uint32_t>(*off);
    out.status = read_status(d, errors).value_or(LayoutStatus::Lead);
    d.done();
    layout.dlrf_ = out;
  }
  if (const toml::table* selftest = root.table("selftest", false)) {
    Table s(*selftest, "selftest", errors);
    layout.selftest_.npc_name_ids = read_ids(s, "npc_name_ids", errors);
    layout.selftest_.place_name_ids = read_ids(s, "place_name_ids", errors);
    layout.selftest_.npc_param_ids = read_ids(s, "npc_param_ids", errors);
    layout.selftest_.npc_heights = read_ids(s, "npc_heights", errors);
    if (layout.selftest_.npc_heights.size() % 2 != 0) errors.add(s.where("npc_heights"), "is not rows and heights by turns");
    s.done();
  }
  // The build's table, since schema 2 (proposal 0005 §5): in a schema 1 file both keys are unknown, and refused so.
  if (layout.schema_ >= 2) {
    if (const toml::table* provenance = root.table("provenance", true)) {
      layout.provenance_ = read_provenance(*provenance, errors);
    }
    if (const toml::table* items = root.table("item", false)) {
      if (items->size() > kMaxIds) errors.add("item", "has more than 4000 items");
      for (auto&& [key, node] : *items) {
        const toml::table* t = node.as_table();
        if (!is_id_label(key.str()) || t == nullptr) {
          errors.add("item", "has an entry that is not a table named with a label of ours");
          continue;
        }
        const std::string path = "item." + std::string(key.str());
        ItemEntry item;
        read_item(*t, std::string(key.str()), path, entry.size_of_image, errors, item);
        if (item.id != 0 && layout.find_item(item.id) != nullptr) errors.add(path + ".id", "is another item's id");
        layout.items_.push_back(std::move(item));
      }
    }
  }
  root.done();

  // The table against the catalogue: every item is an id of gal/ids.toml, under its label, number and kind.
  if (!layout.items_.empty() && needs.ids == nullptr) {
    errors.add("item", "needs the catalogue, gal/ids.toml, which was not given");
  }
  for (const ItemEntry& item : layout.items_) {
    if (needs.ids == nullptr) break;
    const std::string path = "item." + item.label;
    const IdEntry* id = needs.ids->find(item.label);
    if (id == nullptr) {
      errors.add(path, "is no label of the catalogue");
    } else if (id->number != item.id) {
      errors.add(path + ".id", "is not the catalogue's number for this label");
    } else if (id->kind != item.kind) {
      errors.add(path + ".kind", "is not the catalogue's kind for this id");
    } else if (id->status == IdStatus::Retired) {
      errors.add(path, "is a retired id");
    }
  }

  // Across the file: what fields point at, enum tables, what the groups need, and leads.
  for (const ClassLayout& c : layout.classes_) {
    const std::string path = "class." + c.name;
    for (const FieldLayout& f : c.fields) {
      if (!f.to.empty() && layout.find_class(f.to) == nullptr) {
        errors.add(path + ".fields." + f.name + ".to", "names no class of the file");
      }
      if (!f.elem.empty() && layout.find_class(f.elem) == nullptr) {
        errors.add(path + ".fields." + f.name + ".elem", "names no class of the file");
      }
    }
    check_enum_use(c.fields, path + ".fields", layout.enums_, errors);
    check_bits_use(c.fields, path + ".fields", layout.bits_, errors);
  }
  for (const FieldNeed& need : needs.fields) {
    const ClassLayout* c = layout.find_class(need.cls);
    const FieldLayout* f = c != nullptr ? c->field(need.field) : nullptr;
    if (f == nullptr) {
      errors.add("", "lacks the field " + toml_read::shown(need.cls) + "." + toml_read::shown(need.field) +
                         " that a read group needs");
    } else if (f->type != need.type) {
      errors.add("class." + std::string(need.cls) + ".fields." + std::string(need.field),
                 std::string("must be of type ") + to_string(need.type));
    }
  }
  for (const EnumNeed& need : needs.enums) {
    const EnumTable* e = layout.find_enum(need.table);
    if (e == nullptr) {
      errors.add("", "lacks the enum table " + toml_read::shown(need.table) + " that a read group needs");
      continue;
    }
    for (const auto& [raw, name] : e->values) {
      if (std::find(need.names.begin(), need.names.end(), name) == need.names.end()) {
        errors.add("enum." + e->name + ".values", "maps to a name the snapshot's enum does not have");
        break;
      }
    }
  }
  for (const std::string_view param : needs.params) {
    if (layout.find_param(param) == nullptr) {
      errors.add("", "lacks the param " + toml_read::shown(param) + " that a read group needs");
    }
  }
  if (mode == LayoutMode::Release) {
    const auto refuse = [&](const std::string& path) { errors.add(path, "is a lead, which a release build refuses"); };
    if (layout.task_ && layout.task_->status == LayoutStatus::Lead) refuse("task");
    if (layout.fmg_ && layout.fmg_->status == LayoutStatus::Lead) refuse("fmg");
    for (std::size_t k = 0; layout.fmg_ && k < kItemNames.size(); ++k) {
      if (layout.fmg_->item_leads[k]) refuse("fmg." + std::string(kItemNames[k]));
    }
    if (layout.param_list_ && layout.param_list_->status == LayoutStatus::Lead) refuse("param_list");
    if (layout.chr_sets_ && layout.chr_sets_->status == LayoutStatus::Lead) refuse("chr_sets");
    if (layout.dlrf_ && layout.dlrf_->status == LayoutStatus::Lead) refuse("dlrf");
    for (std::size_t i = 0; layout.joints_ && i < layout.joints_->bodies.size(); ++i) {
      if (layout.joints_->bodies[i].status == LayoutStatus::Lead) refuse(toml_read::indexed("joints.body", i));
    }
    // A lead class is refused whole, whatever its fields say of themselves; in a confirmed one, each field that
    // says it is a lead.
    const auto refuse_fields = [&](const std::string& path, const std::vector<FieldLayout>& fields) {
      for (const FieldLayout& f : fields) {
        if (f.status == LayoutStatus::Lead) refuse(path + ".fields." + f.name);
      }
    };
    for (const ClassLayout& c : layout.classes_) {
      if (c.status == LayoutStatus::Lead) {
        refuse("class." + c.name);
      } else {
        refuse_fields("class." + c.name, c.fields);
      }
    }
    for (const ParamLayout& p : layout.params_) {
      if (p.status == LayoutStatus::Lead) {
        refuse("param." + p.name);
      } else {
        refuse_fields("param." + p.name, p.fields);
      }
    }
    if (layout.place_rows_) {
      for (const ParamLayout* p : {&layout.place_rows_->points, &layout.place_rows_->graces}) {
        if (p->status == LayoutStatus::Lead) {
          refuse("place_rows." + p->name);
        } else {
          refuse_fields("place_rows." + p->name, p->fields);
        }
      }
    }
    if (const auto& words = layout.talk_words_) {
      if (words->status == LayoutStatus::Lead) refuse("talk_words");
      if (words->sheet.status == LayoutStatus::Lead) {
        refuse("talk_words.sheet");
      } else {
        refuse_fields("talk_words.sheet", words->sheet.fields);
      }
    }
    if (const auto& wares = layout.wares_) {
      const auto sheet = [&](const std::string& path, const ParamLayout& p) {
        if (p.status == LayoutStatus::Lead) {
          refuse(path);
        } else {
          refuse_fields(path, p.fields);
        }
      };
      if (wares->status == LayoutStatus::Lead) refuse("wares");
      sheet("wares.shop", wares->shop);
      for (const auto& t : wares->things) {
        if (t) sheet("wares." + t->sheet.name + ".sheet", t->sheet);
      }
      if (wares->own && wares->own->status == LayoutStatus::Lead) refuse("wares.own");
    }
    for (const ItemEntry& i : layout.items_) {
      if (i.status == LayoutStatus::Lead) refuse("item." + i.label);
    }
  }
  if (!errors.empty()) return Unexpected{errors.take()};
  return layout;
}

}  // namespace en::gal
