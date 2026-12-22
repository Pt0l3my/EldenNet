// The devkit's binder (en/dk/bnd4.hpp) over arbitrary bytes: every inner file lies inside, and every name is read.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <span>
#include <string>

#include "en/dk/bnd4.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const auto bytes = std::as_bytes(std::span(data, size));
  constexpr std::uint32_t kName = 64;
  const auto binder = en::dk::open_binder(bytes, {.index = {}, .max_binder_files = 1000, .max_name = kName});
  if (!binder) return 0;
  if (!en::dk::looks_like_binder(bytes) || binder->files().size() > 1000) std::abort();
  const std::less_equal<const std::byte*> before;
  for (const en::dk::Binder::File& f : binder->files()) {
    if (!before(bytes.data(), f.bytes.data()) || !before(f.bytes.data() + f.bytes.size(), bytes.data() + size)) {
      std::abort();
    }
    if (binder->name(f).size() > 3 * kName) std::abort();  // a letter of 16 bits is three bytes at most
  }
  return 0;
}
