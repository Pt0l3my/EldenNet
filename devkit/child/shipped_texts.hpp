#pragma once
// EldenNet's shipped content (content/eldenring), built into the reader's program, which reads no file of ours: what
// the question Words holds against the game's texts.
#include <span>
#include <string_view>

namespace en::dk::child {

struct ShippedText {
  std::string_view name;  // below content/eldenring, with /
  std::string_view text;
};
[[nodiscard]] std::span<const ShippedText> shipped_texts() noexcept;  // devkit/CMakeLists.txt makes it

}  // namespace en::dk::child
