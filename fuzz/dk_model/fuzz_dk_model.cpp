// The devkit's model reader (en/dk/model.hpp) over arbitrary bytes: every triangle names three corners that are there,
// every corner is a finite number, a mesh with a fault is empty, and the limits hold. What its colours need changes nothing
// of that: a mesh has a spot for every corner or none, and the materials are as many as the file says.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/model.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const auto bytes = std::as_bytes(std::span(data, size));
  constexpr en::dk::ModelLimits kLimits{
      .max_records = 512, .max_meshes = 64, .max_corners = 4096, .max_numbers = 16'384,
      .max_materials = 32, .max_pictures = 64, .max_name = 32};
  const auto model = en::dk::read_model(bytes, kLimits);
  if (!model) return 0;
  if (!en::dk::looks_like_model(bytes) || model->meshes.size() > kLimits.max_meshes) std::abort();
  std::size_t corners = 0, numbers = 0;
  for (const en::dk::Model::Mesh& m : model->meshes) {
    if (m.fault && (!m.corners.empty() || !m.triangles.empty())) std::abort();
    if (m.triangles.size() % 3 != 0) std::abort();
    for (const std::uint32_t n : m.triangles) {
      if (n >= m.corners.size()) std::abort();
    }
    for (const en::dk::Point& p : m.corners) {
      if (!en::dk::finite(p)) std::abort();
    }
    corners += m.corners.size();
    numbers += m.triangles.size();
  }
  // A strip gives at most three numbers for each of its own.
  if (corners > kLimits.max_corners || numbers > 3 * std::size_t{kLimits.max_numbers}) std::abort();

  const auto coloured = en::dk::read_model(bytes, kLimits, en::dk::ModelParts::Colours);
  if (!coloured || coloured->meshes.size() != model->meshes.size()) std::abort();
  if (!model->materials.empty() || coloured->materials.size() > kLimits.max_records) std::abort();
  if (coloured->materials_broken > coloured->materials.size()) std::abort();
  for (std::size_t i = 0; i < model->meshes.size(); ++i) {
    const auto &plain = model->meshes[i], &mesh = coloured->meshes[i];
    if (mesh.corners != plain.corners || mesh.triangles != plain.triangles) std::abort();
    if (!mesh.spots.empty() && (mesh.spots.size() != mesh.corners.size() || mesh.spot_form == 0)) std::abort();
    for (const en::dk::Spot& s : mesh.spots) {
      if (!std::isfinite(s.across) || !std::isfinite(s.down)) std::abort();
    }
  }
  std::size_t pictures = 0;
  for (const auto& material : coloured->materials) pictures += material.pictures.size();
  if (pictures > kLimits.max_pictures) std::abort();
  return 0;
}
