#include "en/dk/placement.hpp"

#include <map>
#include <optional>
#include <string_view>

#include "en/dk/paths.hpp"
#include "little.hpp"

namespace en::dk {
namespace {

using little::Bytes;
using little::f32;
using little::fits;
using little::u32;
using little::u64;

constexpr std::uint64_t kHeaderBytes = 0x10;
constexpr std::uint32_t kFirstVersion = 73, kLastVersion = 74;
constexpr std::uint32_t kMostLists = 16;     // the game's files are said to have six
constexpr std::uint64_t kModelBytes = 0x10;  // of a record, as far as it is read
constexpr std::uint64_t kPartBytes = 0x68;
constexpr std::uint32_t kCharacter = 2, kSetAside = 10;
constexpr std::uint64_t kCharacterBytes = 0x14;  // of its block, as far as it is read
constexpr std::uint64_t kGroups = 0x1c;          // where they lie in the block that begins with the entity number
constexpr std::string_view kModels = "MODEL_PARAM_ST", kParts = "PARTS_PARAM_ST";

Point point(Bytes b, std::uint64_t at) noexcept { return {f32(b, at), f32(b, at + 4), f32(b, at + 8)}; }

// The next number of each type.
using Turns = std::map<std::uint32_t, std::uint32_t>;

std::optional<Fault> read_model(Bytes b, std::uint64_t at, const PlacementLimits& limits, Turns& turns,
                                Placement& out) {
  const std::uint64_t name = u64(b, at);
  if (name > b.size() - at) return Fault{FaultKind::Malformed, at, name, b.size() - at};
  Placement::Model m;
  m.type = u32(b, at + 8);
  m.name = little::wide_text(b, at + name, limits.max_name);
  out.models_amiss += u32(b, at + 0x0c) == turns[m.type]++ ? 0 : 1;
  out.characters += character_number(m.name) ? 1 : 0;
  out.models.push_back(std::move(m));
  return std::nullopt;
}

// The place of one of a part's blocks: 0 for none.
proto::Expected<std::uint64_t, Fault> block_of(Bytes b, std::uint64_t record, std::uint64_t where,
                                               std::uint64_t bytes) {
  if (!fits(b, record + where, 1, 8)) return proto::Unexpected{Fault{FaultKind::Malformed, record, where, b.size()}};
  const std::uint64_t block = u64(b, record + where);
  if (block == 0) return std::uint64_t{0};
  if (block > b.size() - record || !fits(b, record + block, 1, bytes)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, record + where, block, b.size() - record}};
  }
  return record + block;
}

std::optional<Fault> read_part(Bytes b, std::uint64_t at, Turns& turns, Placement& out) {
  Placement::Part p;
  p.type = u32(b, at + 0x0c);
  out.parts_amiss += u32(b, at + 0x10) == turns[p.type]++ ? 0 : 1;
  p.model = static_cast<std::int32_t>(u32(b, at + 0x14));
  p.position = point(b, at + 0x20);
  p.turn = point(b, at + 0x2c);
  p.scale = point(b, at + 0x38);
  const auto entity = block_of(b, at, 0x60, 4);
  if (!entity) return entity.error();
  if (*entity != 0) p.entity = u32(b, *entity);
  if (p.type == kCharacter || p.type == kSetAside) {
    const auto block = block_of(b, at, 0x68, kCharacterBytes);
    if (!block) return block.error();
    if (*block != 0) {
      Placement::Character c;
      c.row = static_cast<std::int32_t>(u32(b, *block + 0x0c)), c.talk = static_cast<std::int32_t>(u32(b, *block + 0x10));
      c.odd = u64(b, *block) != 0;
      const std::uint64_t groups = *entity + kGroups, end = groups + c.groups.size() * 4;
      c.cramped = *entity == 0 || (*block > *entity && *block < end) || !fits(b, groups, c.groups.size(), 4);
      if (!c.cramped) {
        for (std::size_t i = 0; i < c.groups.size(); ++i) c.groups[i] = u32(b, groups + i * 4);
      }
      p.character = c;
    }
  }
  out.parts.push_back(p);
  return std::nullopt;
}

bool known(std::uint32_t version) noexcept { return version >= kFirstVersion && version <= kLastVersion; }

// Every list, whatever their versions. `foreign` is the first version among them that this reader doesn't know.
std::optional<Fault> read_lists(Bytes b, const PlacementLimits& limits, Placement& out,
                                std::optional<std::uint32_t>& foreign) {
  bool models = false, parts = false;
  std::uint64_t at = kHeaderBytes;
  for (std::uint32_t list = 0; at != 0; ++list) {
    if (list == kMostLists) return Fault{FaultKind::TooLarge, at, list, kMostLists};
    if (!fits(b, at, 1, 0x10)) return Fault{FaultKind::Malformed, at, at, b.size()};
    const std::uint32_t version = u32(b, at);
    if (!foreign && !known(version)) foreign = version;
    if (list == 0) out.version = version;
    const std::uint32_t places = u32(b, at + 4);  // one for each record, and one for the next list
    if (places == 0 || !fits(b, at + 0x10, places, 8)) {
      return Fault{FaultKind::Malformed, at + 4, places, b.size()};
    }
    const std::string name = little::wide_text(b, u64(b, at + 8), 64);
    const bool is_models = name == kModels, is_parts = name == kParts;
    if (is_models || is_parts) {
      bool& seen = is_models ? models : parts;
      if (seen) return Fault{FaultKind::Malformed, at + 8, list, 1};
      seen = true;
      const std::uint32_t most = is_models ? limits.max_models : limits.max_parts;
      const std::uint64_t each = is_models ? kModelBytes : kPartBytes;
      if (places - 1 > most) return Fault{FaultKind::TooLarge, at + 4, places - 1, most};
      if (is_models) {
        out.models.reserve(places - 1);
      } else {
        out.parts.reserve(places - 1);
      }
      Turns turns;
      for (std::uint64_t i = 0; i + 1 < places; ++i) {
        const std::uint64_t place = at + 0x10 + i * 8, record = u64(b, place);
        if (!fits(b, record, 1, each)) return Fault{FaultKind::Malformed, place, record, b.size()};
        if (auto fault = is_models ? read_model(b, record, limits, turns, out) : read_part(b, record, turns, out)) {
          return fault;
        }
      }
    }
    const std::uint64_t link = at + 0x10 + (std::uint64_t{places} - 1) * 8, next = u64(b, link);
    if (next != 0 && next <= at) return Fault{FaultKind::Malformed, link, next, at};
    at = next;
  }
  if (!models || !parts) return Fault{FaultKind::Malformed, kHeaderBytes, models ? 1u : 0u, 2};
  for (std::size_t i = 0; i < out.parts.size(); ++i) {
    const Placement::Part& p = out.parts[i];
    if (p.model < -1 || (p.model >= 0 && static_cast<std::size_t>(p.model) >= out.models.size())) {
      return Fault{FaultKind::Malformed, i, static_cast<std::uint32_t>(p.model), out.models.size()};
    }
    if (p.type != kCharacter && p.type != kSetAside) continue;
    out.strange += p.model >= 0 && character_number(out.models[static_cast<std::size_t>(p.model)].name) ? 0 : 1;
  }
  return std::nullopt;
}

}  // namespace

bool looks_like_placement(Bytes file) noexcept { return little::begins(file, "MSB "); }

std::uint32_t placement_version(Bytes file) noexcept {
  return looks_like_placement(file) && fits(file, kHeaderBytes, 1, 4) ? u32(file, kHeaderBytes) : 0;
}

proto::Expected<Placement, Fault> read_placement(Bytes b, const PlacementLimits& limits) {
  if (b.size() < kHeaderBytes || !looks_like_placement(b)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, b.size(), kHeaderBytes}};
  }
  for (const auto& [at, value] : {std::pair{0x04, 1u}, std::pair{0x08, 0x10u}, std::pair{0x0c, 0xff01'0000u}}) {
    if (const std::uint32_t v = u32(b, static_cast<std::uint64_t>(at)); v != value) {
      return proto::Unexpected{Fault{FaultKind::Unsupported, static_cast<std::uint64_t>(at), v, value}};
    }
  }
  Placement out;
  std::optional<std::uint32_t> foreign;
  const auto fault = read_lists(b, limits, out, foreign);
  if (foreign && !limits.any_version && (fault || !out.borne_out())) {
    return proto::Unexpected{Fault{FaultKind::Unsupported, kHeaderBytes, *foreign, kLastVersion}};
  }
  if (fault) return proto::Unexpected{*fault};
  return out;
}

}  // namespace en::dk
