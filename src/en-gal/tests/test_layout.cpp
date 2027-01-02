// gal/layouts/<build>.toml (layout.hpp; R7): a layout reads only for the build the gate matched; its fields stay within
// their classes; what it points at exists; enum tables cover their ranges and name only the snapshot enum's values;
// what the groups need is there; and a release build refuses leads. Every class, field, value and id is invented.
#include <doctest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>

#include "en/gal/builds.hpp"
#include "en/gal/layout.hpp"
#include "fake_image.hpp"

using namespace en::gal;
using namespace en::gal::test;

namespace {

BuildProfile gated(std::string_view key = "9.8.7.0-ww") {
  FakeImageSpec spec;
  spec.sections.push_back(FakeSection{".text", kCode, std::vector<std::uint8_t>(0x100, 0x00), 0});
  spec.version = FakeVersion{};
  spec.version->file_version = {9, 8, 7, 0};
  const BuiltImage built = build(spec);
  const SpanSource source(built.file);
  const auto image = read_image(source, ImageLayout::File);
  REQUIRE(image.has_value());
  const std::string builds_text =
      "schema = 1\n[[build]]\nkey = \"" + std::string(key) +
      "\"\napp = \"4.5.6\"\nfile_version = \"9.8.7.0\"\nproduct_name = \"INVENTED GAME\"\nregion = \"ww\"\n"
      "time_date_stamp = " +
      std::to_string(spec.time_date_stamp) + "\nsize_of_image = " + std::to_string(image->size_of_image) +
      "\nlayout = \"layouts/a.toml\"\nstatus = \"retired\"\n";
  const auto builds = parse_builds(builds_text);
  REQUIRE(builds.has_value());
  auto profile = gate(*image, *builds);
  REQUIRE(profile.has_value());
  return *profile;
}

constexpr std::string_view kSample = R"(schema = 1
build = "9.8.7.0-ww"
derived_from = "probe"
probe_record = "docs/ops/probes/9.8.7.0-ww.json"

[task]
group = { name = "Invented_Group", index = 3 }
register_abi = { task = "rdx", instance = "r9", group = "rcx" }
vtable_slots = 4
run_slot = 2
object_size = 0x40
status = "confirmed"

[class.Holder]
rtti = "Invented::Holder"
singleton = "HolderOne"
copy_size = 0x100
status = "confirmed"
[class.Holder.fields]
vtable = { off = 0x0, ty = "ptr" }
mode   = { off = 0x10, ty = "i32", group = "ui", range = [0, 3], enum = "mode" }
flags  = { off = 0x14, ty = "bit", bit = 6, group = "world" }
kinds  = { off = 0x18, ty = "u32", group = "ui", bits = "kinds" }
name   = { off = 0x20, ty = "utf16[16]", group = "player" }
inner  = { off = 0x40, ty = "ptr", to = "Inner", group = "world" }
slots  = { off = 0x50, ty = "array", elem = "Slot", len = 3, stride = 0x10, group = "ui" }
when   = { off = 0x80, ty = "u64", group = "boot" }
hour   = { off = 0x88, ty = "bits", word = 8, shift = 34, width = 5, group = "place", range = [0, 23] }
deep   = { off = 0x1E508, ty = "ptr", far = true, group = "world" }
wide   = { off = 0x1F1E8, ty = "dlvector", far = true, group = "world" }

[class.Inner]
copy_size = 0x20
status = "confirmed"
[class.Inner.fields]
level = { off = 0x4, ty = "u16", group = "player", range = [1, 999] }

[class.Slot]
stride = 0x10
status = "confirmed"
[class.Slot.fields]
handle = { off = 0x0, ty = "handle", group = "ui" }

[enum.mode]
values = { 0 = "Alpha", 1 = "Beta", 2 = "Gamma", 3 = "Delta", -1 = "Alpha" }

[bits.kinds]
values = { 4 = "modal", 16 = "main", 256 = "map" }

[param_list]
off = 0x40
step = 0x10
len = 5
hops = [0x18]
refs_off = 0x20
status = "confirmed"

[param.InventedParam]
slot = 4
rows = 12
row_size = 0x20
status = "confirmed"
fields = { name_id = { off = 0x0, ty = "i32" }, team = { off = 0x4, ty = "u8" } }

[fmg]
indexing = "loaded"
hops = [0x0]
groups_at = 0x28
group_stride = 16
npc_names = [40, 30, 4]
place_names = [41]
status = "confirmed"

[dlrf]
name_ptr_off = 0x8
status = "confirmed"

[selftest]
npc_name_ids = [101, 102]
place_name_ids = []
npc_param_ids = [7]
npc_heights = [7, 190, 8, 720]
)";

constexpr FieldNeed kFieldNeeds[] = {
    {"Holder", "mode", FieldType::I32}, {"Inner", "level", FieldType::U16}, {"Slot", "handle", FieldType::Handle}};
constexpr std::string_view kModeNames[] = {"Alpha", "Beta", "Gamma", "Delta", "Epsilon"};
constexpr EnumNeed kEnumNeeds[] = {{"mode", kModeNames}};
constexpr std::string_view kParamNeeds[] = {"InventedParam"};
const LayoutNeeds kNeeds{kFieldNeeds, kEnumNeeds, kParamNeeds, true};

// The sample with `from` replaced by `to`, once.
std::string changed(std::string_view from, std::string_view to) {
  std::string text(kSample);
  const std::size_t at = text.find(from);
  REQUIRE(at != std::string::npos);
  text.replace(at, from.size(), to);
  return text;
}

SchemaErrors refusal(const std::string& text, LayoutMode mode = LayoutMode::Release,
                     const LayoutNeeds& needs = kNeeds) {
  auto layout = load_layout(gated(), text, needs, mode, "layout.toml");
  REQUIRE_FALSE(layout.has_value());
  return layout.error();
}

bool has_error(const SchemaErrors& errors, std::string_view where, std::string_view problem) {
  for (const SchemaError& e : errors) {
    if (e.where == where && e.problem.find(problem) != std::string::npos) return true;
  }
  return false;
}

}  // namespace

TEST_CASE("a layout reads for the build the gate matched, with every table") {
  const auto layout = load_layout(gated(), kSample, kNeeds, LayoutMode::Release);
  REQUIRE(layout.has_value());
  CHECK(layout->build() == "9.8.7.0-ww");
  CHECK(layout->build_key().index == 0);
  CHECK(layout->derived_from() == "probe");
  REQUIRE(layout->task().has_value());
  CHECK(layout->task()->group_name == "Invented_Group");
  CHECK(layout->task()->group_index == 3);
  CHECK(layout->task()->run_slot == 2);
  CHECK(layout->task()->object_size == 0x40);
  const ClassLayout* holder = layout->find_class("Holder");
  REQUIRE(holder != nullptr);
  CHECK(holder->rtti == "Invented::Holder");
  CHECK(holder->copy_size == 0x100u);
  const FieldLayout* mode = holder->field("mode");
  REQUIRE(mode != nullptr);
  CHECK(mode->type == FieldType::I32);
  CHECK(mode->group == en::proto::Group::Ui);
  CHECK(mode->range == std::pair<std::int64_t, std::int64_t>{0, 3});
  CHECK(mode->enum_table == "mode");
  CHECK(holder->field("name")->size == 32);
  CHECK(holder->field("flags")->bit == 6);
  const FieldLayout* hour = holder->field("hour");
  REQUIRE(hour != nullptr);
  CHECK(hour->type == FieldType::Bits);
  CHECK(hour->size == 8);
  CHECK(hour->shift == 34);
  CHECK(hour->width == 5);
  CHECK(hour->range == std::pair<std::int64_t, std::int64_t>{0, 23});
  // Far fields: past the copy, each read by a copy of its own and kept past the copy in the reader's buffer.
  const FieldLayout* deep = holder->field("deep");
  const FieldLayout* wide = holder->field("wide");
  REQUIRE(deep != nullptr);
  REQUIRE(wide != nullptr);
  CHECK(deep->is_far);
  CHECK(deep->off == 0x1E508);
  CHECK(wide->is_far);
  CHECK(wide->size == 16);
  CHECK_FALSE(hour->is_far);
  CHECK(hour->at() == 0x88);
  CHECK(std::min(deep->at(), wide->at()) == 0x100);  // the first far field's bytes follow the copy
  CHECK(std::max(deep->at(), wide->at()) >= 0x108);
  CHECK(holder->far_bytes == 24);
  CHECK(holder->buffer_size() == 0x118);
  CHECK(holder->field("slots")->size == 0x30);
  CHECK(holder->field("when")->boot);
  CHECK_FALSE(holder->field("when")->group.has_value());
  CHECK(holder->field("absent") == nullptr);
  const EnumTable* table = layout->find_enum("mode");
  REQUIRE(table != nullptr);
  CHECK(table->name_of(2) == std::optional<std::string_view>("Gamma"));
  CHECK(table->name_of(-1) == std::optional<std::string_view>("Alpha"));
  CHECK_FALSE(table->name_of(4).has_value());
  const ParamLayout* param = layout->find_param("InventedParam");
  REQUIRE(param != nullptr);
  CHECK(param->row_size == 0x20);
  CHECK(param->rows == 12);
  REQUIRE(layout->param_list().has_value());
  CHECK(layout->param_list()->off == 0x40);
  CHECK(layout->param_list()->step == 0x10);
  CHECK(layout->param_list()->len == 5);
  CHECK(layout->param_list()->hops == std::vector<std::uint32_t>{0x18});
  CHECK(layout->param_list()->refs_off == 0x20);
  CHECK(param->fields.size() == 2);
  CHECK(layout->fmg()->group_stride == 16);
  CHECK(layout->fmg()->hops == std::vector<std::uint32_t>{0});
  CHECK(layout->fmg()->groups_at == 0x28);
  CHECK(layout->dlrf()->name_ptr_off == 8);
  CHECK(layout->selftest().npc_name_ids == std::vector<std::uint32_t>{101, 102});
  CHECK(layout->selftest().npc_heights == std::vector<std::uint32_t>{7, 190, 8, 720});
  CHECK(layout->max_copy_size() == 0x118);  // the largest copy and its far fields' bytes
  CHECK_FALSE(layout->has_leads());
}

TEST_CASE("a layout written for another build is refused, and only load_layout makes one (R7)") {
  static_assert(!std::is_default_constructible_v<Layout>);
  CHECK(has_error(refusal(changed("build = \"9.8.7.0-ww\"", "build = \"9.8.7.1-jp\"")), "layout.toml: build",
                  "is not the build the gate matched"));
  const auto other = load_layout(gated("9.8.7.0-ww"), changed("build = \"9.8.7.0-ww\"", "build = \"1.0.0.0-ww\""),
                                 kNeeds, LayoutMode::Dev);
  CHECK_FALSE(other.has_value());  // a dev build too
}

TEST_CASE("a release build refuses leads; a dev build reads them and says so") {
  const std::string lead =
      changed("[class.Inner]\ncopy_size = 0x20\nstatus = \"confirmed\"", "[class.Inner]\ncopy_size = 0x20");
  CHECK(has_error(refusal(lead), "layout.toml: class.Inner", "is a lead, which a release build refuses"));
  const auto dev = load_layout(gated(), lead, kNeeds, LayoutMode::Dev);
  REQUIRE(dev.has_value());
  CHECK(dev->has_leads());
  // A field may state its own status (WHY§614): a confirmed field in a lead class leaves the class a lead, and
  // the release build refuses the class; a lead field in a confirmed class is refused by its own name.
  const std::string level = "level = { off = 0x4, ty = \"u16\", group = \"player\", range = [1, 999]";
  const auto sure = load_layout(gated(), changed(level + " }", level + ", status = \"confirmed\" }"), kNeeds,
                                LayoutMode::Release);
  REQUIRE(sure.has_value());
  CHECK_FALSE(sure->has_leads());
  const std::string one_lead = changed(level + " }", level + ", status = \"lead\" }");
  CHECK(has_error(refusal(one_lead), "layout.toml: class.Inner.fields.level", "is a lead, which a release build refuses"));
  const auto dev_field = load_layout(gated(), one_lead, kNeeds, LayoutMode::Dev);
  REQUIRE(dev_field.has_value());
  CHECK(dev_field->has_leads());
  std::string in_lead = changed(level + " }", level + ", status = \"confirmed\" }");
  const std::string_view inner = "[class.Inner]\ncopy_size = 0x20\nstatus = \"confirmed\"";
  REQUIRE(in_lead.find(inner) != std::string::npos);
  in_lead.replace(in_lead.find(inner), inner.size(), "[class.Inner]\ncopy_size = 0x20");
  CHECK(has_error(refusal(in_lead), "layout.toml: class.Inner", "is a lead, which a release build refuses"));
  CHECK(has_error(refusal(changed(level + " }", level + ", status = \"sure\" }")), "layout.toml: class.Inner.fields.level.status", "must be one of lead, confirmed"));
  CHECK(has_error(refusal(changed("place_names = [41]\nstatus = \"confirmed\"",
                                  "place_names = [41]\nstatus = \"lead\"")),
                  "layout.toml: fmg", "is a lead"));
  CHECK(has_error(refusal(changed("object_size = 0x40\nstatus = \"confirmed\"", "object_size = 0x40")),
                  "layout.toml: task", "is a lead"));
}

TEST_CASE("a short array may lie far into its object, read by one copy of its own; a long one may not") {
  const std::string near = "slots  = { off = 0x50, ty = \"array\", elem = \"Slot\", len = 3";
  const auto far = load_layout(gated(),
                               changed(near, "slots  = { off = 0x5BF0, ty = \"array\", far = true, elem = \"Slot\", len = 3"),
                               kNeeds, LayoutMode::Release);
  REQUIRE(far.has_value());
  const ClassLayout* holder = far->find_class("Holder");
  REQUIRE(holder != nullptr);
  const FieldLayout* slots = holder->field("slots");
  REQUIRE(slots != nullptr);
  CHECK(slots->is_far);
  CHECK(slots->off == 0x5BF0);
  CHECK(slots->size == 0x30);
  CHECK(slots->at() >= 0x100);
  CHECK(slots->at() + slots->size <= holder->buffer_size());
  CHECK(holder->far_bytes == 24 + 0x30);
  const auto of = [&](const char* len) {
    return changed(near, (std::string("slots  = { off = 0x5BF0, ty = \"array\", far = true, elem = \"Slot\", len = ") + len));
  };
  CHECK(load_layout(gated(), of("64"), kNeeds, LayoutMode::Release).has_value());  // 1024 bytes
  CHECK(has_error(refusal(of("65")), "layout.toml: class.Holder.fields.slots.far", "an array of at most 1024 bytes"));
}

TEST_CASE("fields stay within their class, and what they name exists") {
  CHECK(has_error(refusal(changed("when   = { off = 0x80", "when   = { off = 0xFC")),
                  "layout.toml: class.Holder.fields.when", "runs past the class's copy size"));
  CHECK(has_error(refusal(changed("copy_size = 0x100", "copy_size = 0x4001")), "layout.toml: class.Holder.copy_size",
                  "must be between 0 and 16384"));
  CHECK(has_error(refusal(changed("ty = \"ptr\", far = true, group = \"world\"", "ty = \"ptr\", group = \"world\"")),
                  "layout.toml: class.Holder.fields.deep.off", "must be between 0 and 16383"));
  CHECK(has_error(refusal(changed("off = 0x1E508", "off = 0x100000")), "layout.toml: class.Holder.fields.deep.off",
                  "must be between 0 and 1048575"));
  CHECK(has_error(refusal(changed("ty = \"ptr\", far = true", "ty = \"utf16[4]\", far = true")),
                  "layout.toml: class.Holder.fields.deep.far", "applies only to the whole numbers"));
  CHECK(has_error(refusal(changed("copy_size = 0x100", "copy_size = 0")), "layout.toml: class.Holder.copy_size",
                  "may be 0 only where every field is far"));
  CHECK(has_error(refusal(changed("ty = \"u16\", group", "ty = \"u16\", far = 1, group")),
                  "layout.toml: class.Inner.fields.level.far", "must be true or false"));
  CHECK(has_error(refusal(changed("to = \"Inner\"", "to = \"Outer\"")), "layout.toml: class.Holder.fields.inner.to",
                  "names no class of the file"));
  CHECK(has_error(refusal(changed("elem = \"Slot\"", "elem = \"Slab\"")), "layout.toml: class.Holder.fields.slots.elem",
                  "names no class of the file"));
  CHECK(has_error(refusal(changed("[class.Slot]\nstride = 0x10", "[class.Slot]")), "layout.toml: class.Slot",
                  "needs a copy_size or a stride"));
  CHECK(has_error(refusal(changed("ty = \"utf16[16]\"", "ty = \"utf16[0]\"")),
                  "layout.toml: class.Holder.fields.name.ty", "utf16[n] with n from 1 to 1024"));
  CHECK(has_error(refusal(changed("ty = \"u16\"", "ty = \"u24\"")), "layout.toml: class.Inner.fields.level.ty",
                  "must be one of"));
  CHECK(has_error(refusal(changed("bit = 6", "bit = 8")), "layout.toml: class.Holder.fields.flags.bit",
                  "must be between 0 and 7"));
  CHECK(has_error(refusal(changed("word = 8, shift = 34", "word = 3, shift = 4")),
                  "layout.toml: class.Holder.fields.hour.word", "must be 1, 2, 4 or 8"));
  CHECK(has_error(refusal(changed("word = 8, shift = 34", "word = 4, shift = 28")),
                  "layout.toml: class.Holder.fields.hour.width", "runs past the word"));
  CHECK(has_error(refusal(changed("shift = 34, width = 5", "shift = 34, width = 33")),
                  "layout.toml: class.Holder.fields.hour.width", "must be between 1 and 32"));
  CHECK(has_error(refusal(changed("word = 8, shift = 34, width = 5", "word = 8, width = 5")),
                  "layout.toml: class.Holder.fields.hour.shift", "is missing"));
  CHECK(has_error(refusal(changed("range = [0, 23]", "range = [0, 32]")),
                  "layout.toml: class.Holder.fields.hour.range[1]", "must be between 0 and 31"));
  CHECK(has_error(refusal(changed("ty = \"u16\", group", "ty = \"u16\", shift = 2, group")),
                  "layout.toml: class.Inner.fields.level", "which only bits fields take"));
  CHECK(has_error(refusal(changed("range = [1, 999]", "range = [1, 70000]")),
                  "layout.toml: class.Inner.fields.level.range[1]", "must be between 0 and 65535"));
  CHECK(has_error(
      refusal(changed("vtable = { off = 0x0, ty = \"ptr\" }", "vtable = { off = 0x0, ty = \"f32\", range = [0, 1] }")),
      "layout.toml: class.Holder.fields.vtable.range", "applies only to whole-number fields"));
  // Named values are a whole number's, or a ptr's: the places in the game's image that it may lead to.
  const std::string vtable = "vtable = { off = 0x0, ty = \"ptr\" }";
  CHECK(has_error(refusal(changed(vtable, "vtable = { off = 0x0, ty = \"f32\", enum = \"mode\" }")),
                  "layout.toml: class.Holder.fields.vtable.enum", "applies only to whole-number fields, and to a ptr"));
  CHECK(has_error(refusal(changed(vtable, "vtable = { off = 0x0, ty = \"ptr\", enum = \"other\" }")),
                  "layout.toml: class.Holder.fields.vtable.enum", "names no enum"));
  CHECK(load_layout(gated(), changed(vtable, "vtable = { off = 0x0, ty = \"ptr\", enum = \"mode\" }"), kNeeds,
                    LayoutMode::Release).has_value());
  CHECK(has_error(refusal(changed("group = \"boot\"", "group = \"weather\"")),
                  "layout.toml: class.Holder.fields.when.group", "must be a read group"));
  CHECK(has_error(
      refusal(changed("vtable = { off = 0x0, ty = \"ptr\" }", "vtable = { off = 0x0, ty = \"ptr\", colour = 1 }")),
      "layout.toml: class.Holder.fields.vtable", "has an unknown key \"colour\""));
}

TEST_CASE("enum tables cover the ranges of the fields that use them, and name only the snapshot enum's values") {
  CHECK(has_error(refusal(changed("range = [0, 3], enum", "range = [0, 4], enum")),
                  "layout.toml: class.Holder.fields.mode", "has a range its enum table does not cover"));
  CHECK(has_error(refusal(changed("3 = \"Delta\"", "3 = \"Omega\"")), "layout.toml: enum.mode.values",
                  "maps to a name the snapshot's enum does not have"));
  CHECK(has_error(refusal(changed("enum = \"mode\"", "enum = \"moods\"")), "layout.toml: class.Holder.fields.mode.enum",
                  "names no enum table of the file"));
  CHECK(has_error(refusal(changed("-1 = \"Alpha\"", "00 = \"Alpha\"")), "layout.toml: enum.mode.values",
                  "maps one raw value twice"));
  CHECK(has_error(refusal(changed("-1 = \"Alpha\"", "x1 = \"Alpha\"")), "layout.toml: enum.mode.values",
                  "has a key that is not a whole number"));
}

TEST_CASE("a table of a field's bits names each bit once, and tells a bit with no name by its number") {
  const auto layout = load_layout(gated(), kSample, kNeeds, LayoutMode::Release);
  REQUIRE(layout.has_value());
  const BitsTable* kinds = layout->find_bits("kinds");
  REQUIRE(kinds != nullptr);
  CHECK(layout->find_bits("other") == nullptr);
  const BitsTable::Told both = kinds->tell(0x104);
  CHECK(both.names == std::vector<std::string_view>{"modal", "map"});
  CHECK(both.unnamed == 0);
  const BitsTable::Told odd = kinds->tell(0x8010);  // a bit the table does not name: told, never refused
  CHECK(odd.names == std::vector<std::string_view>{"main"});
  CHECK(odd.unnamed == 0x8000);
  CHECK(kinds->tell(0).names.empty());
  CHECK(has_error(refusal(changed("256 = \"map\"", "6 = \"map\"")), "layout.toml: bits.kinds.values",
                  "has a key that is not one bit"));
  CHECK(has_error(refusal(changed("256 = \"map\"", "256 = \"main\"")), "layout.toml: bits.kinds.values",
                  "gives one name to two bits"));
  CHECK(has_error(refusal(changed("256 = \"map\"", "256 = 7")), "layout.toml: bits.kinds.values.256",
                  "must be a bit's name"));
}

TEST_CASE("a field names its bits table, which must be there, fit the field and stand alone") {
  const auto layout = load_layout(gated(), kSample, kNeeds, LayoutMode::Release);
  REQUIRE(layout.has_value());
  const ClassLayout* holder = layout->find_class("Holder");
  REQUIRE(holder != nullptr);
  const FieldLayout* kinds = holder->field("kinds");
  REQUIRE(kinds != nullptr);
  CHECK(kinds->bits_table == "kinds");
  CHECK(layout->find_bits(kinds->bits_table) != nullptr);
  CHECK(layout->unused_bits().empty());
  const std::string_view tie = "ty = \"u32\", group = \"ui\", bits = \"kinds\"";
  CHECK(has_error(refusal(changed(tie, "ty = \"u32\", group = \"ui\", bits = \"other\"")),
                  "layout.toml: class.Holder.fields.kinds.bits", "names no bits table of the file"));
  // The table names bit 8 (256), which a field of eight bits does not have.
  CHECK(has_error(refusal(changed(tie, "ty = \"u8\", group = \"ui\", bits = \"kinds\"")),
                  "layout.toml: class.Holder.fields.kinds.bits", "names a table with a bit outside the field"));
  CHECK(has_error(refusal(changed(tie, "ty = \"f32\", group = \"ui\", bits = \"kinds\"")),
                  "layout.toml: class.Holder.fields.kinds.bits", "applies only to whole-number fields"));
  CHECK(has_error(refusal(changed(tie, "ty = \"u32\", group = \"ui\", enum = \"mode\", bits = \"kinds\"")),
                  "layout.toml: class.Holder.fields.kinds.bits", "cannot stand beside enum"));
  // A table no field names is no error: the file loads, and says which.
  const auto loose = load_layout(gated(), changed(tie, "ty = \"u32\", group = \"ui\""), kNeeds, LayoutMode::Release);
  REQUIRE(loose.has_value());
  CHECK(loose->unused_bits() == std::vector<std::string_view>{"kinds"});
}

TEST_CASE("everything the read groups need must be there, with its type") {
  CHECK(has_error(refusal(changed("level = { off = 0x4, ty = \"u16\"", "lvl = { off = 0x4, ty = \"u16\"")),
                  "layout.toml", "lacks the field \"Inner\".\"level\" that a read group needs"));
  CHECK(has_error(refusal(changed("level = { off = 0x4, ty = \"u16\"", "level = { off = 0x4, ty = \"u32\"")),
                  "layout.toml: class.Inner.fields.level", "must be of type u16"));
  CHECK(has_error(refusal(changed("[param.InventedParam]", "[param.OtherParam]")), "layout.toml",
                  "lacks the param \"InventedParam\" that a read group needs"));
  CHECK(has_error(refusal(changed("[enum.mode]", "[enum.other]")), "layout.toml",
                  "lacks the enum table \"mode\" that a read group needs"));
  LayoutNeeds no_task = kNeeds;
  no_task.task = false;
  const std::size_t task_at = std::string(kSample).find("[task]");
  const std::size_t task_end = std::string(kSample).find("[class.Holder]");
  std::string without_task(kSample);
  without_task.erase(task_at, task_end - task_at);
  CHECK(load_layout(gated(), without_task, no_task, LayoutMode::Release).has_value());
  CHECK(has_error(refusal(without_task), "layout.toml: task", "is missing"));
}

TEST_CASE("the param tables' list keeps to its form, and a table to its place in it") {
  CHECK(has_error(refusal(changed("slot = 4\nrows = 12", "slot = 5\nrows = 12")), "layout.toml: param.InventedParam.slot",
                  "is past the end of param_list"));
  CHECK(has_error(refusal(changed("rows = 12\n", "")), "layout.toml: param.InventedParam.rows", "is missing"));
  // A table of one row has no neighbours to measure a row's size between.
  CHECK(refusal(changed("rows = 12", "rows = 1")).size() == 1);
  CHECK(has_error(refusal(changed("hops = [0x18]", "hops = [0x1C]")), "layout.toml: param_list.hops[0]",
                  "must be a multiple of 8"));
  CHECK(has_error(refusal(changed("hops = [0x18]", "hops = [8, 8, 8, 8, 8]")), "layout.toml: param_list.hops",
                  "has more than 4 steps"));
  CHECK(has_error(refusal(changed("step = 0x10\nlen = 5", "step = 0x14\nlen = 5")), "layout.toml: param_list",
                  "off and step are multiples of 8"));
  CHECK(has_error(refusal(changed("refs_off = 0x20\nstatus = \"confirmed\"", "refs_off = 0x20\nstatus = \"lead\"")),
                  "layout.toml: param_list", "is a lead, which a release build refuses"));
  // No step at all: the entry's word is the block's own place.
  const auto flat = load_layout(gated(), changed("hops = [0x18]", "hops = []"), kNeeds, LayoutMode::Release);
  REQUIRE(flat.has_value());
  CHECK(flat->param_list()->hops.empty());
}

TEST_CASE("the two tables of places keep to their form: both of them, each with its four fields") {
  const std::string fields = "fields = { map = { off = 0x8, ty = \"u32\" }, pos = { off = 0xC, ty = \"vec3f\" }, "
                             "name = { off = 0x18, ty = \"i32\" }, flag = { off = 0x4, ty = \"u32\" } }\n";
  const auto table = [&](const std::string& key, const std::string& slot, const std::string& with) {
    std::string all = with;
    if (key == "graces") all.insert(all.find(" }\n"), ", area = { off = 0x1C, ty = \"i32\" }");
    return "[place_rows." + key + "]\nslot = " + slot + "\nrows = 9\nrow_size = 0x20\nstatus = \"confirmed\"\n" + all;
  };
  const auto with = [](const std::string& rows) { return changed("[param_list]\n", rows + "[param_list]\n"); };
  const auto both = load_layout(gated(), with(table("points", "2", fields) + table("graces", "3", fields)), kNeeds,
                                LayoutMode::Release);
  REQUIRE(both.has_value());
  REQUIRE(both->place_rows().has_value());
  CHECK(both->place_rows()->points.slot == 2);
  CHECK(both->place_rows()->graces.slot == 3);
  CHECK(both->place_rows()->graces.fields.size() == 5);
  CHECK_FALSE(both->has_leads());
  CHECK(has_error(refusal(with(table("points", "2", fields))), "layout.toml: place_rows.graces", "is missing"));
  CHECK(has_error(refusal(with(table("points", "2", fields) + table("graces", "5", fields))),
                  "layout.toml: place_rows.graces.slot", "is past the end of param_list"));
  std::string other = fields;
  other.replace(other.find("vec3f"), 5, "f32");
  CHECK(has_error(refusal(with(table("points", "2", other) + table("graces", "3", fields))),
                  "layout.toml: place_rows.points.fields", "must be map (u32), pos (vec3f), name (i32) and flag (u32)"));
  std::string lead = table("graces", "3", fields);
  lead.replace(lead.find("confirmed"), 9, "lead");
  CHECK(has_error(refusal(with(table("points", "2", fields) + lead)), "layout.toml: place_rows.graces",
                  "is a lead, which a release build refuses"));
}

TEST_CASE("the talk's words keep to their form: its tables, and a sheet with the text's number, and the voice's where it is known") {
  const std::string sheet = "[talk_words.sheet]\nslot = 3\nrows = 9\nrow_size = 0x60\ntype_mark = 7\n"
                            "status = \"confirmed\"\nfields = { text = { off = 0x4, ty = \"i32\" } }\n";
  const std::string tables = "[talk_words]\nlines = [360, 1]\nanswers = [33]\nstatus = \"confirmed\"\n";
  const auto with = [](std::string words, std::string_view from = "", std::string_view to = "") {
    if (!from.empty()) words.replace(words.find(from), from.size(), to);
    return changed("[param_list]\n", words + "[param_list]\n");
  };
  const auto l = load_layout(gated(), with(tables + sheet), kNeeds, LayoutMode::Release);
  REQUIRE(l.has_value());
  REQUIRE(l->talk_words().has_value());
  CHECK(l->talk_words()->lines == std::vector<std::uint32_t>{360, 1});
  CHECK(l->talk_words()->answers == std::vector<std::uint32_t>{33});
  CHECK(l->talk_words()->sheet.slot == 3);
  CHECK(l->max_copy_size() >= 0x60);
  CHECK_FALSE(l->has_leads());
  CHECK(has_error(refusal(with(tables)), "layout.toml: talk_words.sheet", "is missing"));
  CHECK(has_error(refusal(with(tables + sheet, "lines = [360, 1]\n", "")), "layout.toml: talk_words.lines", "names no table"));
  CHECK(has_error(refusal(with(tables + sheet, "slot = 3", "slot = 5")), "layout.toml: talk_words.sheet.slot",
                  "is past the end of param_list"));
  CHECK(has_error(refusal(with(tables + sheet, "text = {", "words = {")), "layout.toml: talk_words.sheet.fields",
                  "must be text and, where known, voice, text_f and voice_f (all i32)"));
  {
    const auto more = load_layout(gated(), with(tables + sheet, "ty = \"i32\" } }",
                                                "ty = \"i32\" }, voice = { off = 0x8, ty = \"i32\", status = \"lead\" } }"),
                                  kNeeds, LayoutMode::Dev);
    REQUIRE(more.has_value());
    REQUIRE(more->talk_words()->sheet.field("voice"));
    CHECK(more->talk_words()->sheet.field("voice")->off == 0x8);
    CHECK(more->talk_words()->sheet.field("text")->off == 0x4);
    CHECK_FALSE(more->talk_words()->sheet.field("voice_f"));
    CHECK(more->has_leads());
  }
  CHECK(has_error(refusal(with(tables + sheet, "confirmed", "lead")), "layout.toml: talk_words",
                  "is a lead, which a release build refuses"));
}

TEST_CASE("the wares keep to their form: the shops' table, and a table and words for each kind of thing") {
  const std::string shop = "[wares]\nstatus = \"confirmed\"\n[wares.shop]\nslot = 2\nrows = 9\nrow_size = 0x34\n"
                           "type_mark = 9\nstatus = \"confirmed\"\nfields = { thing = { off = 0x0, ty = \"i32\" }, "
                           "kind = { off = 0x17, ty = \"u8\" }, price = { off = 0x4, ty = \"i32\" } }\n";
  const std::string goods = "[wares.goods]\nkind = 3\ntab = \"tools\"\ninfos = [320, 20]\nwords = [324, 24]\n[wares.goods.sheet]\nslot = 3\n"
                            "rows = 9\nrow_size = 0xB0\nstatus = \"confirmed\"\nfields = { icon = { off = 0x30, ty = \"u16\" } }\n";
  const auto with = [](std::string words, std::string_view from = "", std::string_view to = "") {
    if (!from.empty()) words.replace(words.rfind(from), from.size(), to);
    return changed("[param_list]\n", words + "[param_list]\n");
  };
  const auto l = load_layout(gated(), with(shop + goods), kNeeds, LayoutMode::Release);
  REQUIRE(l.has_value());
  REQUIRE(l->wares().has_value());
  CHECK(l->wares()->shop.slot == 2);
  CHECK(l->wares()->shop.field("price")->off == 0x4);
  const auto& of = l->wares()->things[static_cast<std::size_t>(en::proto::ItemKind::Goods)];
  REQUIRE(of.has_value());
  CHECK(of->kind == 3);
  CHECK(of->infos == std::vector<std::uint32_t>{320, 20});
  CHECK(of->words == std::vector<std::uint32_t>{324, 24});
  CHECK(of->sheet.field("icon")->off == 0x30);
  CHECK_FALSE(of->sheet.field("order"));
  CHECK_FALSE(l->wares()->things[static_cast<std::size_t>(en::proto::ItemKind::Weapon)].has_value());
  CHECK(l->max_copy_size() >= 0xB0);
  CHECK_FALSE(l->has_leads());
  CHECK(has_error(refusal(with(shop)), "layout.toml: wares", "names no kind of thing"));
  CHECK(has_error(refusal(with(shop + goods, "slot = 3", "slot = 5")), "layout.toml: wares.goods.sheet.slot",
                  "is past the end of param_list"));
  CHECK(has_error(refusal(with(shop + goods, "slot = 2", "slot = 5")), "layout.toml: wares.shop.slot",
                  "is past the end of param_list"));
  CHECK(has_error(refusal(with(shop + goods, "icon = {", "image = {")), "layout.toml: wares.goods.sheet.fields",
                  "must be icon and, where known, group, order and sell (i32; whole numbers)"));
  const auto sums = load_layout(gated(), with(shop + goods, "} }", "}, sell = { off = 0x14, ty = \"i32\" } }"), kNeeds,
                                LayoutMode::Release);
  REQUIRE(sums.has_value());
  CHECK(sums->wares()->things[static_cast<std::size_t>(en::proto::ItemKind::Goods)]->sheet.field("sell")->off == 0x14);
  CHECK(has_error(refusal(with(shop + goods, "} }", "}, sell = { off = 0x14, ty = \"u32\" } }")),
                  "layout.toml: wares.goods.sheet.fields", "must be icon and"));  // it has a mark below 0
  CHECK(has_error(refusal(with(shop + goods, "price = {", "cost = {")), "layout.toml: wares.shop.fields", "must be thing and kind"));
  std::string twice = goods;
  while (twice.find("goods") != std::string::npos) twice.replace(twice.find("goods"), 5, "ashes");
  CHECK(has_error(refusal(with(shop + goods + twice)), "layout.toml: wares.ashes.kind", "is another kind's as well"));
  CHECK(has_error(refusal(with(shop + goods, "confirmed", "lead")), "layout.toml: wares.goods.sheet",
                  "is a lead, which a release build refuses"));
  CHECK(has_error(refusal(with(shop + goods, "\"tools\"", "\"rings\"")), "layout.toml: wares.goods.tab", "is no tab of the wares"));
  CHECK(has_error(refusal(with(shop + goods, "\"tools\"", "\"tools\"\ntabs = { keys = [1] }")), "layout.toml: wares.goods.tabs",
                  "needs either the sheet's group or by_number"));
  CHECK(load_layout(gated(), with(shop + goods, "\"tools\"", "\"tools\"\nby_number = [100, 100]\ntabs = { keys = [1] }"), kNeeds,
                    LayoutMode::Release)
            .has_value());
  CHECK(has_error(refusal(with(shop + goods, "\"tools\"", "\"tools\"\nby_number = [100, 0]")), "layout.toml: wares.goods.by_number",
                  "must be two numbers above 0"));
  const auto leads = load_layout(gated(), with(shop + goods, "confirmed", "lead"), kNeeds, LayoutMode::Dev);
  REQUIRE(leads.has_value());
  CHECK(leads->has_leads());
}

TEST_CASE("where what the player carries stands keeps to its form, and is a lead until it says otherwise") {
  const std::string shop = "[wares]\nstatus = \"confirmed\"\n[wares.shop]\nslot = 2\nrows = 9\nrow_size = 0x34\n"
                           "type_mark = 9\nstatus = \"confirmed\"\nfields = { thing = { off = 0x0, ty = \"i32\" }, "
                           "kind = { off = 0x17, ty = \"u8\" } }\n"
                           "[wares.goods]\nkind = 3\ntab = \"tools\"\n[wares.goods.sheet]\nslot = 3\nrows = 9\nrow_size = 0xB0\n"
                           "status = \"confirmed\"\nfields = { icon = { off = 0x30, ty = \"u16\" } }\n";
  const std::string own = "[wares.own]\nlist = 0x418\nlen = 0x414\nused = 0x420\nstep = 24\none = 0\nthing = 4\nmany = 8\n"
                          "kinds = [4, 0, 1, 2, 8]\nstatus = \"confirmed\"\n";
  const auto with = [&](std::string_view from = "", std::string_view to = "") {
    std::string words = shop + own;
    if (!from.empty()) {
      REQUIRE(words.rfind(from) != std::string::npos);
      words.replace(words.rfind(from), from.size(), to);
    }
    return changed("[param_list]\n", words + "[param_list]\n");
  };
  const auto l = load_layout(gated(), with(), kNeeds, LayoutMode::Release);
  REQUIRE(l.has_value());
  REQUIRE(l->wares()->own.has_value());
  const auto& of = *l->wares()->own;
  CHECK(of.list == 0x418);
  CHECK(of.len == 0x414);
  CHECK(of.used == 0x420);
  CHECK(of.step == 24);
  CHECK(of.one == 0);
  CHECK(of.thing == 4);
  CHECK(of.many == 8);
  CHECK(of.kinds == std::array<std::uint32_t, en::proto::kItemKinds>{4, 0, 1, 2, 8});
  CHECK_FALSE(l->has_leads());
  const auto lead = load_layout(gated(), with("\"confirmed\"", "\"lead\""), kNeeds, LayoutMode::Dev);
  REQUIRE(lead.has_value());
  CHECK(lead->has_leads());
  CHECK(has_error(refusal(with("\"confirmed\"", "\"lead\"")), "layout.toml: wares.own", "is a lead, which a release build refuses"));
  const auto refused = [&](std::string_view from, std::string_view to, std::string_view key, std::string_view why) {
    CAPTURE(to);
    CHECK(has_error(refusal(with(from, to)), key, why));
  };
  refused("list = 0x418", "list = 0x41C", "layout.toml: wares.own.list", "must be a multiple of 8");
  refused("len = 0x414", "len = 0x415", "layout.toml: wares.own.len", "must be a multiple of 4");
  refused("used = 0x420", "used = 0x520", "layout.toml: wares.own", "too far apart");
  refused("step = 24", "step = 8", "layout.toml: wares.own.step", "is less than an entry needs");
  refused("many = 8", "many = 4", "layout.toml: wares.own", "names one place of an entry twice");
  refused("[4, 0, 1, 2, 8]", "[4, 0, 1, 2]", "layout.toml: wares.own.kinds", "must be five different numbers");
  refused("[4, 0, 1, 2, 8]", "[4, 0, 1, 2, 16]", "layout.toml: wares.own.kinds", "must be five different numbers");
  refused("[4, 0, 1, 2, 8]", "[4, 0, 1, 2, 0]", "layout.toml: wares.own.kinds", "must be five different numbers");
  refused("kinds = [4, 0, 1, 2, 8]\n", "", "layout.toml: wares.own.kinds", "must be five different numbers");
  refused("one = 0\n", "", "layout.toml: wares.own.one", "");
  refused("one = 0\n", "one = 0\nsize = 3\n", "layout.toml: wares.own", "has an unknown key \"size\"");
}

TEST_CASE("the task, the provenance and the self-test ids keep to their forms") {
  CHECK(has_error(refusal(changed("run_slot = 2", "run_slot = 4")), "layout.toml: task.run_slot",
                  "must be below vtable_slots"));
  const std::string_view abi = "register_abi = { task = \"rdx\", instance = \"r9\", group = \"rcx\" }";
  CHECK(has_error(refusal(changed(abi, "register_abi = { task = \"rdx\", instance = \"r10\", group = \"rcx\" }")),
                  "layout.toml: task.register_abi.instance", "must be one of rcx, rdx, r8, r9"));
  CHECK(has_error(refusal(changed(abi, "register_abi = { task = \"rdx\", instance = \"rdx\", group = \"rcx\" }")),
                  "layout.toml: task.register_abi", "must name three different registers"));
  CHECK(has_error(refusal(changed(abi, "register_abi = { task = \"rdx\", instance = \"r9\" }")),
                  "layout.toml: task.register_abi.group", "is missing"));
  CHECK(has_error(refusal(changed(abi, "register_abi = \"v1\"")), "layout.toml: task.register_abi", "must be a table"));
  {
    const auto layout = load_layout(gated(), std::string(kSample), kNeeds, LayoutMode::Release);
    REQUIRE(layout.has_value());
    REQUIRE(layout->task().has_value());
    CHECK(layout->task()->register_abi == RegisterAbi{ArgRegister::Rdx, ArgRegister::R9, ArgRegister::Rcx});
    REQUIRE(layout->fmg().has_value());
    CHECK(layout->fmg()->npc_names == std::vector<std::uint32_t>{40, 30, 4});
    CHECK(layout->find_class("Holder")->singleton == "HolderOne");
  }
  CHECK(has_error(refusal(changed("singleton = \"HolderOne\"", "singleton = \"Holder One\"")),
                  "layout.toml: class.Holder.singleton", "must be 1 to 128 letters"));
  CHECK(has_error(refusal(changed("derived_from = \"probe\"", "derived_from = \"guess\"")), "layout.toml: derived_from",
                  "must be probe, or the key of the build it came from"));
  CHECK(load_layout(gated(), changed("derived_from = \"probe\"", "derived_from = \"9.8.6.0-ww\""), kNeeds,
                    LayoutMode::Release)
            .has_value());
  CHECK(has_error(
      refusal(changed("probe_record = \"docs/ops/probes/9.8.7.0-ww.json\"", "probe_record = \"/abs/x.json\"")),
      "layout.toml: probe_record", "must be a relative path"));
  CHECK(has_error(refusal(changed("npc_param_ids = [7]", "npc_param_ids = [-7]")),
                  "layout.toml: selftest.npc_param_ids[0]", "must be between 0 and 4294967295"));
  for (const char* other : {"flat", "nested"}) {
    CHECK(has_error(refusal(changed("indexing = \"loaded\"", std::string("indexing = \"") + other + "\"")),
                    "layout.toml: fmg.indexing", "must be loaded"));
  }
  // The items' tables (K465): a list a kind, each a lead where the layout says so.
  const std::string places = "place_names = [41]\n";
  {
    const std::string goods = places + "goods_names = [50, 51]\nash_names = [52]\n";
    const auto layout = load_layout(gated(), changed(places, goods), kNeeds, LayoutMode::Release);
    REQUIRE(layout.has_value());
    CHECK(layout->fmg()->item_names[0] == std::vector<std::uint32_t>{50, 51});
    CHECK(layout->fmg()->item_names[1].empty());
    CHECK(layout->fmg()->item_names[4] == std::vector<std::uint32_t>{52});
    CHECK_FALSE(layout->has_leads());
    const std::string lead = changed(places, goods + "leads = [\"ash_names\"]\n");
    CHECK(has_error(refusal(lead), "layout.toml: fmg.ash_names", "is a lead, which a release build refuses"));
    const auto dev = load_layout(gated(), lead, kNeeds, LayoutMode::Dev);
    REQUIRE(dev.has_value());
    CHECK(dev->fmg()->item_leads == std::array<bool, 5>{false, false, false, false, true});
    CHECK(dev->has_leads());
    CHECK(has_error(refusal(changed(places, goods + "leads = [\"weapon_names\"]\n")), "layout.toml: fmg.leads[0]",
                    "names no list of items' names that is here"));
    CHECK(has_error(refusal(changed(places, places + "goods_names = [1, 2, 3, 4, 5, 6, 7, 8, 9]\n")),
                    "layout.toml: fmg.goods_names", "has more than 8 tables"));
  }
  const std::string way = "hops = [0x0]\ngroups_at = 0x28\n";
  CHECK(has_error(refusal(changed(way, "groups_at = 0x28\n")), "layout.toml: fmg.hops", "is missing"));
  CHECK(has_error(refusal(changed(way, "hops = [0]\n")), "layout.toml: fmg.groups_at", "is missing"));
  CHECK(has_error(refusal(changed(way, "hops = [4]\ngroups_at = 0x28\n")), "layout.toml: fmg.hops[0]",
                  "must be a multiple of 8"));
  CHECK(has_error(refusal(changed("schema = 1", "schema = 3")), "layout.toml: schema", "must be between 1 and 2"));
  // Schema 2 is the build's table (test_table.cpp): it needs its provenance.
  CHECK(has_error(refusal(changed("schema = 1", "schema = 2")), "layout.toml: provenance", "is missing"));
  CHECK(has_error(refusal(std::string(kSample) + "\n[extra]\nx = 1\n"), "layout.toml", "has an unknown key \"extra\""));
  CHECK(has_error(refusal("not toml\n"), "layout.toml", "is not valid TOML"));
}

TEST_CASE("a lead [task] may hold only its group, which discovery never registers with; a confirmed one holds all") {
  const std::string_view task =
      "[task]\ngroup = { name = \"Invented_Group\", index = 3 }\nregister_abi = { task = \"rdx\", instance = \"r9\", "
      "group = \"rcx\" }\nvtable_slots = 4\nrun_slot = 2\nobject_size = 0x40\nstatus = \"confirmed\"\n";
  const std::string group_only = "[task]\ngroup = { name = \"Invented_Group\", index = 3 }\nstatus = \"lead\"\n";
  const auto dev = load_layout(gated(), changed(task, group_only), kNeeds, LayoutMode::Dev);
  REQUIRE(dev.has_value());
  REQUIRE(dev->task().has_value());
  CHECK(dev->task()->partial);
  CHECK(dev->task()->group_index == 3);
  CHECK(dev->task()->group_name == "Invented_Group");
  CHECK(dev->has_leads());
  // A release build refuses it as it refuses every lead.
  CHECK(has_error(refusal(changed(task, group_only)), "layout.toml: task", "is a lead"));
  // Without a status it is a lead too; a full lead is not partial.
  const auto unstated = load_layout(gated(), changed(task, "[task]\ngroup = { name = \"Invented_Group\", index = 3 }\n"),
                                    kNeeds, LayoutMode::Dev);
  REQUIRE(unstated.has_value());
  CHECK(unstated->task()->partial);
  const auto full = load_layout(gated(), changed("object_size = 0x40\nstatus = \"confirmed\"", "object_size = 0x40"),
                                kNeeds, LayoutMode::Dev);
  REQUIRE(full.has_value());
  CHECK_FALSE(full->task()->partial);
  // Confirmed, or a lead with any of R1's keys, needs them all.
  CHECK(has_error(refusal(changed(task, "[task]\ngroup = { name = \"Invented_Group\", index = 3 }\nstatus = "
                                        "\"confirmed\"\n")),
                  "layout.toml: task.register_abi", "is missing"));
  CHECK(has_error(refusal(changed(task, "[task]\ngroup = { name = \"Invented_Group\", index = 3 }\nvtable_slots = 4\n"),
                          LayoutMode::Dev),
                  "layout.toml: task.object_size", "is missing"));
  // The group itself is always required.
  CHECK(has_error(refusal(changed(task, "[task]\nstatus = \"lead\"\n"), LayoutMode::Dev), "layout.toml: task.group",
                  "is missing"));
}

TEST_CASE("check_layout makes load_layout's checks from builds.toml's entry, without the gate") {
  BuildEntry entry;
  entry.key = "9.8.7.0-ww";
  CHECK(check_layout(entry, kSample, kNeeds, LayoutMode::Release).empty());
  const SchemaErrors other = check_layout(entry, changed("build = \"9.8.7.0-ww\"", "build = \"9.8.7.1-jp\""), kNeeds,
                                          LayoutMode::Release, "layouts/a.toml");
  CHECK(has_error(other, "layouts/a.toml: build", "is not the build the gate matched"));
  const std::string lead =
      changed("[class.Inner]\ncopy_size = 0x20\nstatus = \"confirmed\"", "[class.Inner]\ncopy_size = 0x20");
  CHECK(check_layout(entry, lead, kNeeds, LayoutMode::Dev).empty());
  CHECK_FALSE(check_layout(entry, lead, kNeeds, LayoutMode::Release).empty());
  // Its notes: none for the sample; one for a bits table no field names; none for a file that does not pass.
  CHECK(note_layout(entry, kSample, kNeeds, LayoutMode::Release).empty());
  const std::string loose = changed("ty = \"u32\", group = \"ui\", bits = \"kinds\"", "ty = \"u32\", group = \"ui\"");
  const std::vector<std::string> notes = note_layout(entry, loose, kNeeds, LayoutMode::Release, "layouts/a.toml");
  REQUIRE(notes.size() == 1);
  CHECK(notes[0] == "layouts/a.toml: bits.kinds: no field names this table");
  CHECK(note_layout(entry, lead, kNeeds, LayoutMode::Release).empty());
}

TEST_CASE("group_needs tells each read group's confirmed fields, leads and missing ones by name") {
  BuildEntry entry;
  entry.key = "9.8.7.0-ww";
  const std::string text = std::string(kSample) + R"(
[class.world_clock]
copy_size = 0x20
status = "confirmed"
[class.world_clock.fields]
hour = { off = 0x0, ty = "u8", group = "place" }
minute = { off = 0x1, ty = "u8", group = "place", status = "lead" }
)";
  const std::vector<GroupNeeds> all = group_needs(entry, text, kNeeds, LayoutMode::Dev);
  REQUIRE(all.size() == en::proto::kGroupCount);
  const auto of = [&](std::string_view group) {
    for (const GroupNeeds& n : all) {
      if (en::proto::to_string(n.group) == group) return describe(n);
    }
    return std::string();
  };
  CHECK(of("place") ==
        "place: 1 of 2 fields confirmed; leads: world_clock.minute; runs without: field_area.place_id");
  CHECK(of("camera").find("0 of 3 fields confirmed; missing: ") != std::string::npos);
  CHECK(of("camera").find("; runs without: view.aspect") != std::string::npos);
  CHECK(of("status") == "status: status is off until S8 verifies it (O40)");
  // The journey's number may be missing while the layout is being made, never in a release.
  CHECK(of("player").find("; a release needs: save_data.ng_level") != std::string::npos);
  // A group runs with every field it needs; in a release none of them may be a lead.
  GroupNeeds place = all[static_cast<std::size_t>(en::proto::Group::Place)];
  CHECK(place.runs(LayoutMode::Dev));
  CHECK(!place.runs(LayoutMode::Release));
  place.missing.push_back("world_clock.hour");
  CHECK(!place.runs(LayoutMode::Dev));
  place.missing.clear();
  place.leads.clear();
  CHECK(place.runs(LayoutMode::Release));
  place.release.push_back("save_data.ng_level");
  CHECK(place.runs(LayoutMode::Dev));
  CHECK(!place.runs(LayoutMode::Release));
  CHECK(!all[static_cast<std::size_t>(en::proto::Group::Status)].runs(LayoutMode::Dev));
  // A file that does not pass says nothing here: its errors are check_layout's to tell.
  CHECK(group_needs(entry, text, kNeeds, LayoutMode::Release).empty());
}

TEST_CASE("layout: whose joints are the neck and the head is told by body, each once, with bounds that can hold") {
  const std::string bodies =
      "[joints]\nrow_size = 0x30\n[[joints.body]]\nmodel = 0\nneck = 78\nhead = 79\nneck_mm = [95, 115]\n"
      "up_mm = [250, 2200]\naside_mm = 1000\ncrown_mm = 200\nstatus = \"confirmed\"\n"
      "[[joints.body]]\nmodel = 4711\nneck = 12\nhead = 9\nneck_mm = [900, 1000]\nup_mm = [3000, 7000]\n"
      "aside_mm = 4000\ncrown_mm = 1100\nstatus = \"confirmed\"\n[param_list]\n";
  const auto with = [&](const std::string& from, const std::string& to) {
    std::string t = bodies;
    if (!from.empty()) t.replace(t.find(from), from.size(), to);
    return changed("[param_list]\n", t);
  };
  const auto read = load_layout(gated(), with("", ""), kNeeds, LayoutMode::Release);
  REQUIRE(read.has_value());
  REQUIRE(read->joints().has_value());
  CHECK(read->joints()->row_size == 0x30);
  const JointBody* const giant = read->joints()->of(4711);
  REQUIRE(giant != nullptr);
  CHECK(giant->neck == 12);
  CHECK(giant->head == 9);
  CHECK(giant->neck_from_m == doctest::Approx(0.9f));
  CHECK(giant->high_m == doctest::Approx(7.0f));
  CHECK(giant->crown_m == doctest::Approx(1.1f));
  CHECK(read->joints()->of(4490) == nullptr);
  CHECK_FALSE(read->has_leads());
  // Whose table is in the body's own axes says so; without a word it is the world's.
  CHECK_FALSE(giant->own_axes);
  const auto axes = load_layout(gated(), with("model = 4711\n", "model = 4711\naxes = \"body\"\n"), kNeeds,
                                LayoutMode::Release);
  REQUIRE(axes.has_value());
  CHECK(axes->joints()->of(4711)->own_axes);
  CHECK_FALSE(axes->joints()->of(0)->own_axes);
  CHECK(has_error(refusal(with("model = 4711\n", "model = 4711\naxes = \"sky\"\n")),
                  "layout.toml: joints.body[1].axes", "must be \"world\" or \"body\""));
  CHECK(has_error(refusal(with("status = \"confirmed\"", "status = \"lead\"")), "layout.toml: joints.body[0]",
                  "is a lead, which a release build refuses"));
  const std::string first = "layout.toml: joints.body[0]";
  CHECK(has_error(refusal(with("model = 4711", "model = 0")), "layout.toml: joints.body[1].model", "a row already"));
  CHECK(has_error(refusal(with("head = 79", "head = 78")), first, "one joint for the neck and the head"));
  CHECK(has_error(refusal(with("[95, 115]", "[115, 95]")), first + ".neck_mm", "the least and the most"));
  CHECK(has_error(refusal(with("[95, 115]", "[95]")), first + ".neck_mm", "the least and the most"));
  CHECK(has_error(refusal(with("row_size = 0x30", "row_size = 0x34")), "layout.toml: joints.row_size", "of 16"));
  // And an outline, where one is known: its rods in their order, or a word on what is wrong with one.
  CHECK(read->joints()->of(0)->rods.empty());
  const auto rods = [&](const std::string& list) { return with("model = 0\n", "model = 0\nrods = " + list + "\n"); };
  const auto drawn = load_layout(gated(), rods("[[78, 79, 170, 50, 60, 160], [18, 21, 240, 0, 120, 600]]"), kNeeds,
                                 LayoutMode::Release);
  REQUIRE(drawn.has_value());
  const std::vector<JointRod>& two = drawn->joints()->of(0)->rods;
  REQUIRE(two.size() == 2);
  CHECK(two[0].from == 78);
  CHECK(two[0].to == 79);
  CHECK(two[0].radius_m == doctest::Approx(0.17f));
  CHECK(two[0].past_m == doctest::Approx(0.05f));
  CHECK(two[1].least_m == doctest::Approx(0.12f));
  CHECK(two[1].most_m == doctest::Approx(0.6f));
  CHECK(has_error(refusal(rods("[]")), first + ".rods", "must be 1 to 16 rods"));
  CHECK(has_error(refusal(rods("[[78, 79, 170]]")), first + ".rods[0]", "must be six numbers"));
  CHECK(has_error(refusal(rods("[[78, 78, 170, 50, 60, 160]]")), first + ".rods[0]", "one joint for both its ends"));
  CHECK(has_error(refusal(rods("[[78, 79, 170, 50, 160, 60]]")), first + ".rods[0]", "the least length before"));
  CHECK(has_error(refusal(rods("[[78, 79, 9000, 50, 60, 160]]")), first + ".rods[0][2]", ""));
  CHECK(has_error(refusal(with("model = 4711\n", "model = 4711\naxes = \"body\"\nrods = [[1, 2, 100, 0, 60, 160]]\n")),
                  "layout.toml: joints.body[1].rods", "the world's axes"));
  for (const char* line : {"row_size = 0x30\n", "neck = 78\n", "up_mm = [250, 2200]\n", "crown_mm = 200\n"}) {
    CAPTURE(line);
    CHECK_FALSE(load_layout(gated(), with(line, ""), kNeeds, LayoutMode::Dev).has_value());
  }
}

TEST_CASE("layout: the characters' sets are read whole, and a table that a reader could not follow is refused") {
  const std::string manager =
      "[class.characters]\ncopy_size = 0x60\nstatus = \"confirmed\"\n[class.characters.fields]\n"
      "main_player = { off = 0x10, ty = \"ptr\", group = \"world\" }\n";
  const std::string sets =
      "[chr_sets]\nrecords = 0x1000\nrecord_step = 0x58\nfirst = 0x6F\ncount = 4\nblocks = 0x200\nblock_step = 0x160\n"
      "number = 0x8\nblock = 0xC\nslots_len = 0x10\nslots = 0x18\nslot_step = 0x10\npairs = 0x4000\npairs_len = 0x3000\n"
      "most = 1500\nsummoned = 0x71\nstatus = \"confirmed\"\n[param_list]\n";
  const auto with = [&](const std::string& from, const std::string& to) {
    std::string t = sets;
    if (!from.empty()) t.replace(t.find(from), from.size(), to);
    return changed("[param_list]\n", manager + t);
  };
  const auto read = load_layout(gated(), with("", ""), kNeeds, LayoutMode::Release);
  REQUIRE(read.has_value());
  REQUIRE(read->chr_sets().has_value());
  CHECK(read->chr_sets()->records == 0x1000);
  CHECK(read->chr_sets()->block_step == 0x160);
  CHECK(read->chr_sets()->summoned == 0x71);
  CHECK(read->chr_sets()->most == 1500);
  CHECK(read->chr_sets()->invaders.empty());
  // The types of those who invade: up to four, each a type and told once.
  const auto typed = [&](const std::string& list) {
    return with("summoned = 0x71\n", "summoned = 0x71\ninvaders = " + list + "\n");
  };
  const auto two = load_layout(gated(), typed("[20, 21]"), kNeeds, LayoutMode::Release);
  REQUIRE(two.has_value());
  CHECK(two->chr_sets()->invaders == std::vector<std::uint8_t>{20, 21});
  for (const char* list : {"[0]", "[256]", "[20, 20]", "[1, 2, 3, 4, 5]", "[\"20\"]", "20"}) {
    CAPTURE(list);
    CHECK_FALSE(refusal(typed(list)).empty());
  }
  CHECK_FALSE(read->has_leads());
  CHECK(has_error(refusal(with("status = \"confirmed\"", "status = \"lead\"")), "layout.toml: chr_sets",
                  "is a lead, which a release build refuses"));
  CHECK(has_error(refusal(changed("[param_list]\n", sets)), "layout.toml: chr_sets", "needs class.characters"));
  // Nothing may be left out, no address may be off its alignment, and the summoned are one of the sets with a record.
  for (const char* line : {"records = 0x1000\n", "pairs_len = 0x3000\n", "slot_step = 0x10\n", "summoned = 0x71\n"}) {
    CAPTURE(line);
    CHECK_FALSE(refusal(with(line, "")).empty());
  }
  for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{{"records = 0x1000", "records = 0x1004"},
                                                                                {"pairs = 0x4000", "pairs = 0x4004"},
                                                                                {"slots = 0x18", "slots = 0x1C"},
                                                                                {"slots = 0x18", "slots = 0x40"},
                                                                                {"summoned = 0x71", "summoned = 0x73"},
                                                                                {"summoned = 0x71", "summoned = 0x6E"},
                                                                                {"most = 1500", "most = 0"}}) {
    CAPTURE(to);
    CHECK_FALSE(refusal(with(from, to)).empty());
  }
}
