// en_fuzz_archive: the archive of all logs (src/eldennet's archive.hpp), packed and read back. The input is a byte for the
// size of the pieces it is given in, then the text to pack, in which a 0xFF stands for a run copied from what came
// before it: its length and how far back, two bytes each. So a few bytes make long matches, near and far, which is what the
// packer chooses between. Read back by the tests' own strict decoder (lzma_check.hpp). A finding, besides an exception
// and any sanitizer report: a stream that does not give the text back to the byte, or a size that is not its own.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <vector>

#include "../../src/eldennet/tests/lzma_check.hpp"
#include "en/shell/archive.hpp"

namespace {

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

constexpr std::size_t kMost = std::size_t{1} << 18;

std::vector<std::uint8_t> text_of(std::span<const std::uint8_t> in) {
  std::vector<std::uint8_t> out;
  for (std::size_t i = 0; i < in.size() && out.size() < kMost; ++i) {
    if (in[i] != 0xFF || i + 4 >= in.size() || out.empty()) {
      out.push_back(in[i]);
      continue;
    }
    const std::size_t length = std::min<std::size_t>(in[i + 1] | in[i + 2] << 8, kMost - out.size());
    const std::size_t back = 1 + (in[i + 3] | in[i + 4] << 8) % out.size();
    for (std::size_t k = 0; k < length; ++k) out.push_back(out[out.size() - back]);
    i += 4;
  }
  return out;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size == 0) return 0;
  const std::size_t piece = std::size_t{1} << (data[0] % 19);
  const std::vector<std::uint8_t> text = text_of({data + 1, size - 1});
  std::vector<std::uint8_t> packed;
  en::shell::LzmaEncoder e([&](std::span<const std::uint8_t> b) {
    packed.insert(packed.end(), b.begin(), b.end());
    return true;
  });
  // Byte by byte only for the first few thousand: the rest of a long text goes in one piece.
  std::size_t at = 0;
  for (std::size_t pieces = 0; at < text.size(); ++pieces) {
    const std::size_t n = std::min(pieces < 4096 ? piece : text.size(), text.size() - at);
    if (!e.write(std::span(text).subspan(at, n))) fail("a write refused");
    at += n;
  }
  if (!e.finish()) fail("the end refused");
  if (e.packed() != packed.size()) fail("a size that is not its own");
  const auto props = en::shell::LzmaEncoder::properties();
  const auto back = en::shell::check::unlzma(props, packed, text.size());
  if (!back || *back != text) fail("the text does not come back");
  return 0;
}
