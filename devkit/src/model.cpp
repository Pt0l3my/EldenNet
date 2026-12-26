#include "en/dk/model.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <utility>

#include "en/dk/bnd4.hpp"
#include "little.hpp"

namespace en::dk {
namespace {

using little::Bytes;
using little::f32;
using little::fits;
using little::u16;
using little::u32;
using little::u8;

constexpr std::string_view kMagic{"FLVER\0", 6};
constexpr std::uint64_t kHeaderBytes = 0x80;

// The bytes of one record of each table, in the order they stand in.
constexpr std::uint64_t kDummy = 64, kMaterial = 32, kBone = 128, kMesh = 48, kSet = 32, kBuffer = 32, kLayout = 16,
                        kPicture = 32;
constexpr std::uint64_t kMember = 20;

// More than any mesh has any use for: past these a file only makes work.
constexpr std::uint32_t kMostMembers = 64, kMostBuffers = 64, kMostSets = 1024;

// A set's flags: drawn from afar (two steps), its numbers packed another way, drawn for a blur.
constexpr std::uint32_t kFar = 0x0300'0000, kPackedNumbers = 0x4000'0000, kBlur = 0x8000'0000;

// A corner's layout: three numbers of 32 bits, or four; what they stand for.
constexpr std::uint32_t kThree = 0x02, kFour = 0x03, kPosition = 0;

// A spot in a picture: two numbers of 32 bits, or two or four of 16 bits with a sign, of which 2,048 are once across.
constexpr std::uint32_t kSpot = 5, kTwoWide = 0x01;
constexpr float kAcross = 2048;
constexpr std::uint32_t kMostPictures = 64;  // of one material

struct SpotForm {
  std::uint32_t bytes = 0, spots = 0;  // no bytes for a form that isn't known
  bool wide = false;
};
constexpr SpotForm spot_form(std::uint32_t type) noexcept {
  switch (type) {
    case kTwoWide: return {8, 1, true};
    case kThree: return {12, 1, true};
    case kFour: return {16, 2, true};
    case 0x12:
    case 0x15: return {4, 1, false};
    case 0x16:
    case 0x1a:
    case 0x2e: return {8, 2, false};
    default: return {};
  }
}

Point point(Bytes b, std::uint64_t at) noexcept { return {f32(b, at), f32(b, at + 4), f32(b, at + 8)}; }

struct Tables {
  std::uint64_t data_at = 0, data_bytes = 0;
  std::uint64_t meshes_at = 0, sets_at = 0, buffers_at = 0, layouts_at = 0, materials_at = 0, pictures_at = 0;
  std::uint32_t meshes = 0, sets = 0, buffers = 0, layouts = 0, materials = 0, pictures = 0;
  unsigned number_bits = 0;  // of a triangle's number, for a set that doesn't say
  bool wide_names = false;   // of 16-bit letters; this reader knows no others
};

class Reader {
 public:
  Reader(Bytes b, const Tables& t, const ModelLimits& limits) noexcept : b_(b), t_(t), limits_(limits) {}

  std::optional<Fault> read(std::uint32_t index, Model::Mesh& mesh) {
    const std::uint64_t at = t_.meshes_at + index * kMesh;
    if (auto fault = corners(at, mesh)) return fault;
    return triangles(at, mesh);
  }

  // After `read`: a mesh without spots is no fault.
  void spots(std::uint32_t index, Model::Mesh& mesh) const {
    const std::uint64_t at = t_.meshes_at + index * kMesh;
    mesh.material = u32(b_, at + 4);
    const auto first = list(at + 40, kMostBuffers);
    if (!first) return;
    for (std::uint64_t i = 0; i < u32(b_, at + 40); ++i) {
      const std::uint32_t number = u32(b_, *first + i * 4);
      if (number >= t_.buffers) return;
      const std::uint64_t buffer = t_.buffers_at + number * kBuffer;
      const std::uint32_t layout = u32(b_, buffer + 4);
      const auto position = position_in(layout);
      if (!position) return;
      if (const auto found = spot_in(layout)) {
        mesh.spots_each += found->each;
        if (mesh.spot_form == 0) {
          mesh.spot_form = found->type, mesh.spots_apart = !*position;
          take(buffer, *found, mesh);
        }
      }
    }
  }

  // An empty one when a name or a picture of it isn't there.
  std::optional<Model::Material> material(std::uint32_t index) {
    const std::uint64_t at = t_.materials_at + index * kMaterial;
    const std::uint32_t file = u32(b_, at + 4), count = u32(b_, at + 8), first = u32(b_, at + 12);
    if (!t_.wide_names || index >= limits_.max_materials || file >= b_.size() || count > kMostPictures ||
        count > limits_.max_pictures - pictures_ ||
        (count != 0 && (first > t_.pictures || count > t_.pictures - first))) {
      return std::nullopt;
    }
    pictures_ += count;
    Model::Material out{text(file), {}};
    for (std::uint32_t i = 0; i < count; ++i) {
      const std::uint64_t picture = t_.pictures_at + std::uint64_t{first + i} * kPicture;
      const std::uint32_t path = u32(b_, picture), kind = u32(b_, picture + 4);
      if (path >= b_.size() || kind >= b_.size()) return std::nullopt;
      out.pictures.push_back({text(kind), text(path)});
    }
    return out;
  }

 private:
  struct SpotAt {
    std::uint32_t type = 0, place = 0, each = 0;  // the first's, and how many a corner has in this buffer
  };

  // A name lies at 0 when there is none.
  std::string text(std::uint32_t at) const { return at == 0 ? std::string() : little::wide_text(b_, at, limits_.max_name); }

  // The first spot in a layout that position_in has read.
  std::optional<SpotAt> spot_in(std::uint32_t layout) const {
    const std::uint64_t at = t_.layouts_at + layout * kLayout;
    std::optional<SpotAt> out;
    std::uint32_t lowest = 0, all = 0;
    for (std::uint64_t m = 0; m < u32(b_, at); ++m) {
      const std::uint64_t member = u32(b_, at + 12) + m * kMember;
      if (u32(b_, member + 12) != kSpot) continue;
      const std::uint32_t type = u32(b_, member + 8), turn = u32(b_, member + 16);
      all += std::max(1u, spot_form(type).spots);
      if (!out || turn < lowest) out = SpotAt{type, u32(b_, member + 4), 0}, lowest = turn;
    }
    if (out) out->each = all;
    return out;
  }

  void take(std::uint64_t buffer, const SpotAt& spot, Model::Mesh& mesh) const {
    const SpotForm form = spot_form(spot.type);
    const std::uint32_t each = u32(b_, buffer + 8), count = u32(b_, buffer + 12), begin = u32(b_, buffer + 28);
    if (form.bytes == 0 || count != mesh.corners.size() || each < form.bytes || spot.place > each - form.bytes) return;
    const auto place = data(begin, std::uint64_t{each} * count);
    if (!place) return;
    mesh.spots.reserve(count);
    for (std::uint64_t c = 0; c < count; ++c) {
      const std::uint64_t at = *place + c * each + spot.place;
      const auto one = [&](std::uint64_t i) {
        return form.wide ? f32(b_, at + i * 4)
                         : static_cast<float>(static_cast<std::int16_t>(u16(b_, at + i * 2))) / kAcross;
      };
      const Spot s{one(0), one(1)};
      if (!std::isfinite(s.across) || !std::isfinite(s.down)) return mesh.spots.clear();
      mesh.spots.push_back(s);
    }
  }

  // The place in the file of `bytes` bytes of the data, or none when they are not all there.
  std::optional<std::uint64_t> data(std::uint64_t at, std::uint64_t bytes) const noexcept {
    if (at > t_.data_bytes || bytes > t_.data_bytes - at) return std::nullopt;
    return t_.data_at + at;
  }

  // Where a corner's position lies in a buffer of this layout, if it does.
  proto::Expected<std::optional<std::uint32_t>, Fault> position_in(std::uint32_t layout) const {
    if (layout >= t_.layouts) return proto::Unexpected{Fault{FaultKind::Malformed, t_.layouts_at, layout, t_.layouts}};
    const std::uint64_t at = t_.layouts_at + layout * kLayout;
    const std::uint32_t members = u32(b_, at), first = u32(b_, at + 12);
    if (members > kMostMembers) return proto::Unexpected{Fault{FaultKind::TooLarge, at, members, kMostMembers}};
    if (!fits(b_, first, members, kMember)) {
      return proto::Unexpected{Fault{FaultKind::Malformed, at + 12, first, b_.size()}};
    }
    for (std::uint64_t m = 0; m < members; ++m) {
      const std::uint64_t member = first + m * kMember;
      if (u32(b_, member + 12) != kPosition || u32(b_, member + 16) != 0) continue;
      if (const std::uint32_t type = u32(b_, member + 8); type != kThree && type != kFour) {
        return proto::Unexpected{Fault{FaultKind::Unsupported, member + 8, type, kThree}};
      }
      return std::optional(u32(b_, member + 4));
    }
    return std::optional<std::uint32_t>{};
  }

  // The numbers of the mesh's sets or buffers: a list that lies anywhere in the file.
  proto::Expected<std::uint64_t, Fault> list(std::uint64_t at, std::uint32_t most) const {
    const std::uint32_t count = u32(b_, at), first = u32(b_, at + 4);
    if (count > most) return proto::Unexpected{Fault{FaultKind::TooLarge, at, count, most}};
    if (!fits(b_, first, count, 4)) return proto::Unexpected{Fault{FaultKind::Malformed, at + 4, first, b_.size()}};
    return first;
  }

  std::optional<Fault> corners(std::uint64_t at, Model::Mesh& mesh) {
    const auto first = list(at + 40, kMostBuffers);
    if (!first) return first.error();
    for (std::uint64_t i = 0; i < u32(b_, at + 40); ++i) {
      const std::uint32_t number = u32(b_, *first + i * 4);
      if (number >= t_.buffers) return Fault{FaultKind::Malformed, *first + i * 4, number, t_.buffers};
      const std::uint64_t buffer = t_.buffers_at + number * kBuffer;
      const auto position = position_in(u32(b_, buffer + 4));
      if (!position) return position.error();
      if (!*position) continue;  // this buffer holds something else of the corners
      const std::uint32_t each = u32(b_, buffer + 8), count = u32(b_, buffer + 12), begin = u32(b_, buffer + 28);
      if (each < 12 || **position > each - 12) return Fault{FaultKind::Malformed, buffer + 8, each, **position};
      if (count > limits_.max_corners - corners_) {
        return Fault{FaultKind::TooLarge, buffer + 12, count, limits_.max_corners - corners_};
      }
      const auto place = data(begin, std::uint64_t{each} * count);
      if (!place) return Fault{FaultKind::Malformed, buffer + 28, begin, t_.data_bytes};
      mesh.corners.reserve(count);
      for (std::uint64_t c = 0; c < count; ++c) {
        const std::uint64_t corner = *place + c * each + **position;
        const Point p = point(b_, corner);
        if (!finite(p)) return Fault{FaultKind::Malformed, corner, c, count};
        mesh.corners.push_back(p);
      }
      corners_ += count;
      return std::nullopt;
    }
    return Fault{FaultKind::Unsupported, at + 40, 0, 0};  // no buffer holds a position
  }

  std::optional<Fault> triangles(std::uint64_t at, Model::Mesh& mesh) {
    const auto first = list(at + 32, kMostSets);
    if (!first) return first.error();
    for (std::uint64_t i = 0; i < u32(b_, at + 32); ++i) {
      const std::uint32_t number = u32(b_, *first + i * 4);
      if (number >= t_.sets) return Fault{FaultKind::Malformed, *first + i * 4, number, t_.sets};
      const std::uint64_t set = t_.sets_at + number * kSet;
      const std::uint32_t flags = u32(b_, set);
      if ((flags & (kFar | kBlur)) != 0) {
        ++mesh.coarser_sets;
        continue;
      }
      if (auto fault = one_set(set, flags, mesh)) return fault;
    }
    return std::nullopt;
  }

  std::optional<Fault> one_set(std::uint64_t set, std::uint32_t flags, Model::Mesh& mesh) {
    if ((flags & kPackedNumbers) != 0) return Fault{FaultKind::Unsupported, set, flags, kPackedNumbers};
    const std::uint8_t strip = u8(b_, set + 4);
    if (strip > 1) return Fault{FaultKind::Unsupported, set + 4, strip, 1};
    const std::uint32_t count = u32(b_, set + 8), begin = u32(b_, set + 12), own_bits = u32(b_, set + 24);
    const std::uint32_t bits = own_bits != 0 ? own_bits : t_.number_bits;
    if (bits != 16 && bits != 32) return Fault{FaultKind::Unsupported, set + 24, bits, 32};
    if (count > limits_.max_numbers - numbers_) {
      return Fault{FaultKind::TooLarge, set + 8, count, limits_.max_numbers - numbers_};
    }
    const auto place = data(begin, std::uint64_t{count} * (bits / 8));
    if (!place) return Fault{FaultKind::Malformed, set + 12, begin, t_.data_bytes};
    numbers_ += count;
    const auto corners = static_cast<std::uint32_t>(mesh.corners.size());
    const auto number = [&](std::uint64_t i) -> std::uint32_t {
      return bits == 16 ? u16(b_, *place + i * 2) : u32(b_, *place + i * 4);
    };
    const auto outside = [&](std::uint64_t i) {
      return Fault{FaultKind::Malformed, *place + i * (bits / 8), number(i), corners};
    };
    if (strip == 0) {
      if (count % 3 != 0) return Fault{FaultKind::Malformed, set + 8, count, 3};
      mesh.triangles.reserve(mesh.triangles.size() + count);
      for (std::uint64_t i = 0; i < count; ++i) {
        const std::uint32_t n = number(i);
        if (n >= corners) return outside(i);
        mesh.triangles.push_back(n);
      }
      return std::nullopt;
    }
    // A strip: each number makes a triangle with the two before it, every second one the other way round. A number of
    // all ones starts a new strip, and so does 0xffff among wider numbers when there are too few corners for it.
    std::array<std::uint32_t, 2> last{};
    std::uint32_t held = 0;
    bool turned = false;
    for (std::uint64_t i = 0; i < count; ++i) {
      const std::uint32_t n = number(i);
      if (n >= corners) {
        if (n != 0xffff && n != 0xffffffff) return outside(i);
        held = 0;
        turned = false;
        continue;
      }
      if (held == 2) {
        if (n != last[0] && n != last[1] && last[0] != last[1]) {
          const std::uint32_t three[] = {last[turned ? 1 : 0], last[turned ? 0 : 1], n};
          mesh.triangles.insert(mesh.triangles.end(), std::begin(three), std::end(three));
        }
        turned = !turned;
        last = {last[1], n};
      } else {
        last[held++] = n;
      }
    }
    return std::nullopt;
  }

  Bytes b_;
  Tables t_;
  ModelLimits limits_;
  std::uint32_t corners_ = 0, numbers_ = 0, pictures_ = 0;
};

}  // namespace

bool looks_like_model(Bytes file) noexcept { return little::begins(file, kMagic); }

proto::Expected<Model, Fault> read_model(Bytes b, const ModelLimits& limits, ModelParts parts) {
  if (b.size() < kHeaderBytes || !looks_like_model(b)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, b.size(), kHeaderBytes}};
  }
  if (u16(b, 0x06) != 'L') return proto::Unexpected{Fault{FaultKind::Unsupported, 0x06, u16(b, 0x06), 'L'}};
  Model out;
  out.version = u32(b, 0x08);
  // The versions of this family from the one that gave a set of triangles its present 32 bytes.
  if (out.version < 0x20010 || out.version > 0x200ff) {
    return proto::Unexpected{Fault{FaultKind::Unsupported, 0x08, out.version, 0x20010}};
  }
  out.box = {point(b, 0x28), point(b, 0x34)};
  std::uint64_t joints_at = 0;
  std::uint32_t joints = 0;
  Tables t;
  t.data_at = u32(b, 0x0c);
  t.data_bytes = u32(b, 0x10);
  if (!fits(b, t.data_at, t.data_bytes)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0x10, t.data_bytes, b.size()}};
  }
  t.number_bits = u8(b, 0x48);
  t.wide_names = u8(b, 0x49) != 0;
  std::uint64_t at = kHeaderBytes;
  struct Table {
    std::uint64_t field, each;
    std::uint64_t* place;
    std::uint32_t* count;
  };
  const Table tables[] = {{0x14, kDummy, nullptr, nullptr},           {0x18, kMaterial, &t.materials_at, &t.materials},
                          {0x1c, kBone, &joints_at, &joints},         {0x20, kMesh, &t.meshes_at, &t.meshes},
                          {0x50, kSet, &t.sets_at, &t.sets},          {0x24, kBuffer, &t.buffers_at, &t.buffers},
                          {0x54, kLayout, &t.layouts_at, &t.layouts}};
  for (const Table& table : tables) {
    const std::uint32_t count = u32(b, table.field);
    const std::uint32_t most = table.count == &t.meshes ? limits.max_meshes : limits.max_records;
    if (count > most) return proto::Unexpected{Fault{FaultKind::TooLarge, table.field, count, most}};
    if (!fits(b, at, count, table.each)) {
      return proto::Unexpected{Fault{FaultKind::Malformed, table.field, count, b.size()}};
    }
    if (table.place != nullptr) *table.place = at;
    if (table.count != nullptr) *table.count = count;
    at += count * table.each;
  }
  if (parts == ModelParts::Colours) {
    // A table that the shape has no use for: one that isn't there leaves the materials without pictures of their own.
    const std::uint32_t pictures = u32(b, 0x58);
    if (pictures <= limits.max_records && fits(b, at, pictures, kPicture)) t.pictures_at = at, t.pictures = pictures;
  }
  out.joints.resize(joints);
  for (std::uint32_t i = 0; i < joints; ++i) {
    const std::uint64_t joint = joints_at + i * kBone;
    out.joints[i] = {point(b, joint), point(b, joint + 16), point(b, joint + 32),
                     static_cast<std::int16_t>(u16(b, joint + 28))};
  }
  Reader reader(b, t, limits);
  out.meshes.resize(t.meshes);
  for (std::uint32_t i = 0; i < t.meshes; ++i) {
    Model::Mesh& mesh = out.meshes[i];
    if (auto fault = reader.read(i, mesh)) {
      mesh = {};
      mesh.fault = fault;
    }
    if (parts == ModelParts::Colours && !mesh.fault) reader.spots(i, mesh);
    const std::uint64_t record = t.meshes_at + i * kMesh;
    mesh.weighted = u8(b, record);
    mesh.joint = static_cast<std::int32_t>(u32(b, record + 16));
  }
  if (parts == ModelParts::Shape) return out;
  out.materials.resize(t.materials);
  for (std::uint32_t i = 0; i < t.materials; ++i) {
    auto material = reader.material(i);
    if (material) out.materials[i] = std::move(*material);
    else ++out.materials_broken;
  }
  return out;
}

proto::Expected<Model, Fault> model_in(std::span<const std::byte> binder, ModelParts parts) {
  const auto opened = open_binder(binder);
  if (!opened) return proto::Unexpected{opened.error()};
  for (const Binder::File& f : opened->files()) {
    if (looks_like_model(f.bytes)) return read_model(f.bytes, {}, parts);
  }
  return proto::Unexpected{Fault{FaultKind::NotFound, 0, opened->files().size(), 0}};
}

}  // namespace en::dk
