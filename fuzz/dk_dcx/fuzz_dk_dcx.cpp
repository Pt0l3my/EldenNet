// The devkit's packed container (en/dk/dcx.hpp) over arbitrary bytes. The Unpacker stands in for a library: it says
// yes or no by the bytes it is given, and writes everywhere it may.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/dcx.hpp"

namespace {

class StandIn final : public en::dk::Unpacker {
 public:
  [[nodiscard]] bool takes(en::dk::Packing packing) const noexcept override {
    return packing != en::dk::Packing::Other;
  }
  [[nodiscard]] std::size_t room() const noexcept override { return 16; }
  [[nodiscard]] bool unpack(en::dk::Packing, std::span<const std::byte> in, std::span<std::byte> out,
                            std::size_t size) override {
    if (out.size() != size + room()) std::abort();
    std::byte all{};
    for (const std::byte b : in) all ^= b;
    std::fill(out.begin(), out.end(), all);
    return (all & std::byte{1}) == std::byte{0};
  }
};

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const auto bytes = std::as_bytes(std::span(data, size));
  const auto header = en::dk::read_dcx_header(bytes);
  if (header && header->file_bytes() > size) std::abort();
  StandIn unpacker;
  constexpr std::uint64_t kMost = 1u << 20;
  const auto out = en::dk::unpack(bytes, unpacker, {.index = {}, .max_unpacked = kMost});
  if (out && (!header || !en::dk::looks_packed(bytes) || out->size() != header->unpacked || out->size() > kMost)) {
    std::abort();
  }
  return 0;
}
