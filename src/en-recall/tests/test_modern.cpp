// The bigger search model (O284): its author's form read as it lies, the pieces and the numbers of a reference in
// another language (tests/fixtures/recall/README.md), and a file that isn't whole refused.
#include <doctest.h>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "../src/gguf.hpp"
#include "../src/kernels.hpp"
#include "../src/modern.hpp"
#include "en/recall/model.hpp"

using namespace en::recall;

namespace {

using Pieces = std::vector<std::int32_t>;

const std::filesystem::path kFixtures = EN_RECALL_FIXTURES;

std::string bytes_of(const std::filesystem::path& path) {
  std::ifstream f(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

float alike(const std::vector<float>& a, const std::vector<float>& b) {
  float dot = 0, x = 0, y = 0;
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i) dot += a[i] * b[i], x += a[i] * a[i], y += b[i] * b[i];
  return dot / std::sqrt(x * y);
}

void as_published(const Model& m, const char* rows, float least) {
  const nlohmann::json all = nlohmann::json::parse(bytes_of(kFixtures / rows));
  REQUIRE(all.size() >= 6);
  for (const auto& row : all) {
    const std::string text = row.at("text").get<std::string>();
    CAPTURE(text);
    CHECK(m.cut(text, Side::Kept) == row.at("pieces").get<Pieces>());
    const std::vector<float> v = m.embed(text, Side::Asked);  // the net makes no difference between the sides
    CHECK(alike(v, row.at("numbers").get<std::vector<float>>()) > least);
    float length = 0;
    for (const float f : v) length += f * f;
    CHECK(length == doctest::Approx(1.0F).epsilon(0.001));
  }
}

// A net out of these bytes, its rows read from them.
auto open_bytes(const std::string& bytes) {
  return open_modern(
      bytes,
      [&bytes](std::uint64_t from, std::span<char> to) {
        if (from > bytes.size() || to.size() > bytes.size() - from) return false;
        std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(from), to.size(), to.begin());
        return true;
      },
      plain_kernels(), "x");
}

}  // namespace

TEST_CASE("the bigger net's kind gives the numbers its reference gives, by either way of multiplying") {
  for (const Way way : {Way::Best, Way::Plain}) {
    const auto m = Model::open_file(kFixtures / "tiny-modern.model", way);
    REQUIRE(m);
    CHECK((*m)->name() == "tiny-modern");
    CHECK((*m)->dims() == 32);
    as_published(**m, "tiny-modern.json", 0.99999F);
  }
}

// EN_BIG_SEARCH_MODEL=<the file as its author publishes it> looks at the real one too: 137 MB that no build fetches.
std::string big_model() {
#if defined(_MSC_VER)  // whose library marks getenv unsafe
  char* value = nullptr;
  std::size_t size = 0;
  if (_dupenv_s(&value, &size, "EN_BIG_SEARCH_MODEL") != 0 || value == nullptr) return {};
  const std::string out(value);
  std::free(value);
  return out;
#else
  const char* value = std::getenv("EN_BIG_SEARCH_MODEL");
  return value == nullptr ? std::string() : value;
#endif
}

TEST_CASE("the bigger model itself gives the published one's numbers") {
  const std::string path = big_model();
  if (path.empty()) {
    MESSAGE("EN_BIG_SEARCH_MODEL names no file: not looked at");
    return;
  }
  for (const Way way : {Way::Best, Way::Plain}) {
    const auto m = Model::open_file(path, way);
    REQUIRE(m);
    CHECK((*m)->dims() == 384);
    as_published(**m, "bekko-embedding-v1-a25m.json", 0.9994F);
  }
}

TEST_CASE("the small net's file opens the same way, and what is no file is told") {
  const auto m = Model::open_file(kFixtures / "tiny.model");
  REQUIRE(m);
  CHECK((*m)->name() == "tiny");
  CHECK(Model::open_file(kFixtures / "no such file").error() == "the file can't be read");
  CHECK(Model::open_file(kFixtures / "README.md").error() == "no search model");
}

TEST_CASE("the bigger net's cutter: spaces, letters it has no piece for, bytes that are no text, a long text") {
  const auto m = Model::open_file(kFixtures / "tiny-modern.model");
  REQUIRE(m);
  const auto cut = [&](std::string_view text) { return (*m)->cut(text, Side::Kept); };
  CHECK(cut("the river") == cut(" \t the \r\n\n  river\n"));
  CHECK(cut("\xFF\xC3 the\xE2 riv\x80" "er") == cut("the river"));
  CHECK(cut("\xED\xA0\x80\xC0\xAF\xF5") == cut(""));
  CHECK(cut("\xC3\xA9") == Pieces{2, 40, 5, 6, 1});      // its two bytes, behind the space before a word
  CHECK(cut("\xE2\x82\xAC") == Pieces{2, 40, 7, 3, 1});  // a byte that has a piece, and one that has none
  CHECK(cut("<bos>").size() > 4);                        // a sign of the net's own typed out is letters
  std::string text;
  for (int i = 0; i < 4000; ++i) text += "the river ";
  const Pieces most = cut(text);
  CHECK(most.size() == 256);
  CHECK(most.front() == 2);
  CHECK(most.back() == 1);
  CHECK((*m)->embed(text, Side::Kept).size() == 32);
}

TEST_CASE("a bigger net whose file isn't whole is refused, wherever it ends, and one with other sizes too") {
  const std::string whole = bytes_of(kFixtures / "tiny-modern.model");
  REQUIRE(whole.size() > 30000);
  REQUIRE(open_bytes(whole));
  for (std::size_t n = 0; n < whole.size(); n += n < 6000 ? 7 : 331) {
    CAPTURE(n);
    CHECK_FALSE(open_bytes(whole.substr(0, n)));
  }
  CHECK_FALSE(open_bytes(whole.substr(0, whole.size() - 1)));
  const auto with = [&](std::string_view said, std::size_t after, char byte) {
    std::string other = whole;
    const std::size_t at = other.find(said);
    REQUIRE(at != std::string::npos);
    other[at + said.size() + after] = byte;
    return open_bytes(other);
  };
  // A whole number stands behind its name and its kind.
  for (const char* key : {".block_count", ".embedding_length", ".feed_forward_length", ".attention.head_count",
                          ".attention.sliding_window_pattern"}) {
    CAPTURE(key);
    CHECK_FALSE(with(key, 4, 0));
    CHECK_FALSE(with(key, 4, key == std::string_view(".attention.sliding_window_pattern") ? 0 : 99));
  }
  CHECK(with("GGUF", 0, 2).error() == "a form this version doesn't read");
  CHECK(with("general.architecture", 4 + 8, 'x').error() == "a net this version doesn't know");
  CHECK(with(".hidden_activation", 4 + 8, 'r').error() == "a net this version doesn't know");
  CHECK(with("blk.2.ffn_up.weight", 4 + 16, 1).error() == "numbers of a kind this version doesn't read");
}

TEST_CASE("when the bigger net's file can't be read any more, a text is like nothing") {
  const std::string whole = bytes_of(kFixtures / "tiny-modern.model");
  bool there = true;
  const auto m = open_modern(
      whole,
      [&](std::uint64_t from, std::span<char> to) {
        if (there) std::copy_n(whole.begin() + static_cast<std::ptrdiff_t>(from), to.size(), to.begin());
        return there;
      },
      best_kernels(), "x");
  REQUIRE(m);
  const std::vector<float> before = (*m)->embed("the river", Side::Kept);
  CHECK(alike(before, before) == doctest::Approx(1.0F));
  there = false;
  const std::vector<float> after = (*m)->embed("the river", Side::Kept);
  CHECK(after == std::vector<float>(32, 0.0F));
  CHECK(likeness(std::span<const float>(before), pack(after)) == 0);
}

TEST_CASE("a float of 16 bits") {
  CHECK(from_half(0x3C00) == 1.0F);
  CHECK(from_half(0xC000) == -2.0F);
  CHECK(from_half(0x3555) == doctest::Approx(0.33325F).epsilon(0.0001));
  CHECK(from_half(0x0001) == std::ldexp(1.0F, -24));
  CHECK(from_half(0x8000) == 0.0F);
  CHECK(from_half(0x7C00) == 0.0F);
}
