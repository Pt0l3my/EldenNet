#pragma once
// How large the characters' models are, and what a viewer of them has to read besides the corners and the triangles
// (0013 §19.4; DataPiler DP57): of all characters a few, spread evenly. Counts alone: no number of a character, no name
// and nothing of a model's shape leaves here.
#include <array>
#include <cstdint>
#include <optional>

#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

inline constexpr std::size_t kModelSizes = 5;  // up to 10,000 triangles, 50,000, 200,000, 1,000,000, and more
inline constexpr std::array<std::uint32_t, kModelSizes - 1> kModelSteps{10'000, 50'000, 200'000, 1'000'000};
inline constexpr std::size_t kFaultKinds = static_cast<std::size_t>(FaultKind::Stopped) + 1;

struct ModelCount {
  std::uint32_t there = 0;    // characters with a binder at the place that is known, and
  std::uint32_t taken = 0;    // of them, those that were opened
  std::uint32_t unread = 0;   // of these, those whose binder or whose model can't be read
  std::uint32_t without = 0;  // and those without a model
  std::uint32_t several = 0;  // with more than one: the first is counted
  std::array<std::uint32_t, kFaultKinds> why{};    // `unread` by the kind of fault
  std::uint64_t corners = 0, triangles = 0;        // of all models together
  std::uint32_t most_corners = 0, most_triangles = 0;
  std::array<std::uint32_t, kModelSizes> sizes{};  // models by their triangles
  std::uint64_t largest = 0;                       // bytes of the largest binder, unpacked

  std::uint32_t pieces = 0, most_pieces = 0;       // meshes
  std::uint32_t broken = 0;                        // of them, those that can't be read
  std::array<std::uint32_t, kFaultKinds> broken_why{};
  std::uint32_t coarser = 0;                       // sets of triangles for afar or for a blur
  // Of all pieces: each corner with joints of its own; the piece on one joint; neither, so the lead doesn't hold.
  std::uint32_t weighted = 0, hanging = 0, other = 0;
  // Of those that hang: on a joint that is there; with no joint; on one that isn't there. And of the first, those whose
  // joint doesn't lie at the model's own place, so that a picture without the joints would have them elsewhere.
  std::uint32_t on_joint = 0, on_none = 0, on_missing = 0, moved = 0;
  std::uint32_t joints = 0, most_joints = 0;
};

// Opens `most` characters at most. Faults: NotFound, when there is none at that place or `most` is 0; those of a look-up.
[[nodiscard]] proto::Expected<ModelCount, Fault> count_models(const GameFiles& files, std::uint32_t most);

}  // namespace en::dk
