// The devkit's quick searches for RSA public keys (en/dk/keys.hpp), over arbitrary files.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/keys.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const auto file = std::as_bytes(std::span(data, size));
  const auto found = en::dk::find_keys(en::gal::SpanSource(file), {.max_keys = 4});
  if (!found || found->keys.size() > 4) std::abort();
  if (found->keys.size() > found->counts.text_keys + found->counts.binary_keys) std::abort();
  for (const en::dk::FoundKey& k : found->keys) {
    if (k.key.block_bytes() < 128 || k.key.block_bytes() > en::dk::PublicKey::kMaxBlockBytes) std::abort();
  }
  return 0;
}
