// en_fuzz_recall_model: the search model's file (en-recall's model.hpp), which a player may have fetched, and the texts
// that go into it: what NPCs keep, what the player types, and what a model server answered. An input that begins as
// such a file does is read as one, and asked for two texts if it is taken; any other is a text for the tests' small
// net. A finding, besides an exception and any sanitizer report: a file that one way of multiplying takes and the other
// refuses; numbers of another count than the net's; a text cut into no pieces, into more than the net has places for or
// into one that its list hasn't got; numbers whose length isn't one; two ways of multiplying that give two meanings; a
// kept text that isn't like itself.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/recall/model.hpp"

namespace {

using namespace en::recall;
using Net = std::shared_ptr<const Model>;

constexpr std::size_t kPlaces = 24;   // the small net's (tests/fixtures/recall/README.md)
constexpr std::int32_t kPieces = 80;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

// The tests' small net, which must open.
Net small(Way way) {
  std::ifstream f(EN_RECALL_FIXTURES "/tiny.model", std::ios::binary);
  auto m = Model::open({std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()}, way);
  if (!m) fail("the tests' own net doesn't open");
  return *m;
}

void file(std::string_view bytes) {
  const auto best = Model::open(std::string(bytes), Way::Best);
  const auto plain = Model::open(std::string(bytes), Way::Plain);
  if (static_cast<bool>(best) != static_cast<bool>(plain)) fail("one way takes the file and the other doesn't");
  if (!best) {
    if (best.error().empty()) fail("a file refused without a word why");
    return;
  }
  // Its numbers may be anything, no numbers among them: they are only counted.
  for (const Net& m : {*best, *plain}) {
    for (const std::string_view text : {"the old river", "A bell, \xC3\x89 !"}) {
      if (m->embed(text, Side::Asked).size() != m->dims()) fail("numbers of another count than the net's");
      if (pack(m->embed(text, Side::Kept)).size() != m->dims()) fail("another count of them kept");
    }
  }
}

void text(std::string_view said) {
  static const Net best = small(Way::Best), plain = small(Way::Plain);
  for (const Side side : {Side::Kept, Side::Asked}) {
    const std::vector<std::int32_t> pieces = best->cut(said, side);
    if (pieces.size() < 2 || pieces.size() > kPlaces) fail("a text of no pieces, or of more than there are places");
    for (const std::int32_t p : pieces) {
      if (p < 0 || p >= kPieces) fail("a piece that the list hasn't got");
    }
    const std::vector<float> a = best->embed(said, side), b = plain->embed(said, side);
    if (a.size() != best->dims() || b.size() != a.size()) fail("numbers of another count than the net's");
    float aa = 0, bb = 0, ab = 0;
    for (std::size_t i = 0; i < a.size(); ++i) aa += a[i] * a[i], bb += b[i] * b[i], ab += a[i] * b[i];
    if (!(std::fabs(aa - 1.0F) < 0.001F) || !(std::fabs(bb - 1.0F) < 0.001F)) fail("a length that isn't one");
    if (!(ab > 0.999F)) fail("two ways of multiplying, two meanings");
    const std::string kept = pack(a);
    if (!(likeness(kept, kept) > 0.999F) || !(likeness(std::span<const float>(a), kept) > 0.99F)) {
      fail("a kept text that isn't like itself");
    }
  }
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  // SAFETY: char and uint8_t are both one byte, and the view is gone before the input is.
  const std::string_view in(reinterpret_cast<const char*>(data), size);
  if (in.starts_with("ENRECALL")) {
    file(in);
  } else {
    text(in);
  }
  return 0;
}
