#include "en/dk/model_count.hpp"

#include <algorithm>
#include <span>
#include <vector>

#include "en/dk/bnd4.hpp"
#include "en/dk/model.hpp"
#include "en/dk/paths.hpp"
#include "spread.hpp"

namespace en::dk {
namespace {

std::size_t of(const Fault& f) { return static_cast<std::size_t>(f.kind); }

// Whether a joint lies elsewhere than the model itself, by itself or by one that it hangs on.
bool moved(const Model& m, std::int32_t joint) {
  const Point none, one{1, 1, 1};
  for (std::size_t steps = 0; joint >= 0 && static_cast<std::size_t>(joint) < m.joints.size(); ++steps) {
    const Model::Joint& j = m.joints[static_cast<std::size_t>(joint)];
    if (j.place != none || j.turn != none || j.scale != one) return true;
    if (steps == m.joints.size()) return true;  // round in circles: nowhere
    joint = j.parent;
  }
  return false;
}

void take(const Model& m, ModelCount& out) {
  std::uint64_t corners = 0, triangles = 0;
  for (const Model::Mesh& mesh : m.meshes) {
    corners += mesh.corners.size(), triangles += mesh.triangles.size() / 3, out.coarser += mesh.coarser_sets;
    if (mesh.fault) ++out.broken, ++out.broken_why[of(*mesh.fault)];
    if (mesh.weighted != 0) {
      ++(mesh.weighted == 1 ? out.weighted : out.other);
      continue;
    }
    ++out.hanging;
    if (mesh.joint < 0) {
      ++out.on_none;
    } else if (static_cast<std::size_t>(mesh.joint) >= m.joints.size()) {
      ++out.on_missing;
    } else {
      ++out.on_joint, out.moved += moved(m, mesh.joint);
    }
  }
  const auto pieces = static_cast<std::uint32_t>(m.meshes.size()), joints = static_cast<std::uint32_t>(m.joints.size());
  out.pieces += pieces, out.most_pieces = std::max(out.most_pieces, pieces);
  out.joints += joints, out.most_joints = std::max(out.most_joints, joints);
  // The reader's own limits keep both far below 32 bits.
  out.corners += corners, out.most_corners = std::max(out.most_corners, static_cast<std::uint32_t>(corners));
  out.triangles += triangles, out.most_triangles = std::max(out.most_triangles, static_cast<std::uint32_t>(triangles));
  ++out.sizes[static_cast<std::size_t>(std::lower_bound(kModelSteps.begin(), kModelSteps.end(), triangles) -
                                       kModelSteps.begin())];
}

std::optional<Fault> character(const GameFiles& files, std::uint16_t number, ModelCount& out) {
  const auto bytes = files.read(character_model_path(number));
  if (!bytes) return bytes.error();
  const auto binder = open_binder(*bytes);
  if (!binder) return binder.error();
  std::vector<std::span<const std::byte>> models;
  for (const Binder::File& f : binder->files()) {
    if (looks_like_model(f.bytes)) models.push_back(f.bytes);
  }
  if (models.empty()) return ++out.without, std::nullopt;
  const auto model = read_model(models.front());
  if (!model) return model.error();
  out.several += models.size() > 1, out.largest = std::max<std::uint64_t>(out.largest, bytes->size());
  take(*model, out);
  return std::nullopt;
}

}  // namespace

proto::Expected<ModelCount, Fault> count_models(const GameFiles& files, std::uint32_t most) {
  ModelCount out;
  std::vector<std::uint16_t> numbers;
  for (std::uint16_t n = 0; n < 10'000; ++n) {
    const auto there = files.find(character_model_path(n));
    if (there) {
      numbers.push_back(n);
    } else if (there.error().kind != FaultKind::NotFound) {
      return proto::Unexpected{there.error()};
    }
  }
  out.there = static_cast<std::uint32_t>(numbers.size());
  for (const std::uint32_t i : spread(out.there, most)) {
    ++out.taken;
    if (const auto fault = character(files, numbers[i], out)) ++out.unread, ++out.why[of(*fault)];
  }
  if (out.taken == 0) return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, most}};
  return out;
}

}  // namespace en::dk
