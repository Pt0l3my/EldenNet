// The search model: the same pieces and the same numbers as the published nets give, which a reference of their own
// kind worked out beforehand (tests/fixtures/recall/README.md), and a file that isn't whole is refused.
#include <doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "../src/kernels.hpp"
#include "en/recall/model.hpp"

using namespace en::recall;

namespace {

std::string bytes_of(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

std::string fixture(const char* name) { return bytes_of(std::string(EN_RECALL_FIXTURES) + "/" + name); }

Side side_of(const nlohmann::json& row) { return row.at("side").get<std::string>() == "q" ? Side::Asked : Side::Kept; }

float alike(const std::vector<float>& a, const std::vector<float>& b) {
  float dot = 0, x = 0, y = 0;
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i) dot += a[i] * b[i], x += a[i] * a[i], y += b[i] * b[i];
  return dot / std::sqrt(x * y);
}

void as_published(const Model& m, const char* rows, float least) {
  const nlohmann::json all = nlohmann::json::parse(fixture(rows));
  REQUIRE(all.size() >= 6);
  for (const auto& row : all) {
    const std::string text = row.at("text").get<std::string>();
    CAPTURE(text);
    CHECK(m.cut(text, side_of(row)) == row.at("pieces").get<std::vector<std::int32_t>>());
    const std::vector<float> v = m.embed(text, side_of(row));
    CHECK(alike(v, row.at("numbers").get<std::vector<float>>()) > least);
    float length = 0;
    for (const float f : v) length += f * f;
    CHECK(length == doctest::Approx(1.0F).epsilon(0.001));
  }
}

}  // namespace

TEST_CASE("a small net gives the numbers its reference gives, by either way of multiplying") {
  for (const Way way : {Way::Best, Way::Plain}) {
    const auto m = Model::open(fixture("tiny.model"), way);
    REQUIRE(m);
    CHECK((*m)->name() == "tiny");
    CHECK((*m)->least() == doctest::Approx(0.5));
    CHECK((*m)->twin() == doctest::Approx(0.9));
    CHECK((*m)->dims() == 16);
    as_published(**m, "tiny.json", 0.9995F);
  }
}

TEST_CASE("both ways of multiplying give the same, however wide a row and however large its numbers") {
  for (const std::size_t in : {1u, 15u, 16u, 384u, 528u, 529u, 544u, 1536u, 4096u, 4097u}) {
    for (const int w : {127, -127}) {
      constexpr std::size_t kRows = 5;  // four at a time, and one alone
      const std::vector<float> x(kRows * in, 2.0F);
      const std::vector<std::int8_t> row(in, static_cast<std::int8_t>(w));
      const float scale = 0.5F, bias = 3.0F;
      std::vector<float> plain(kRows), best(kRows);
      plain_kernels().multiply(x.data(), kRows, in, row.data(), &scale, &bias, 1, plain.data());
      best_kernels().multiply(x.data(), kRows, in, row.data(), &scale, &bias, 1, best.data());
      CAPTURE(in);
      CAPTURE(w);
      const float sum = static_cast<float>(w) * static_cast<float>(in) + bias;
      for (std::size_t t = 0; t < kRows; ++t) {
        CHECK(plain[t] == doctest::Approx(sum).epsilon(0.0001));
        CHECK(best[t] == doctest::Approx(sum).epsilon(0.0001));
      }
    }
  }
}

TEST_CASE("a text longer than the net's places is cut at its end, its closing piece kept") {
  const auto m = Model::open(fixture("tiny.model"));
  REQUIRE(m);
  std::string text;
  for (int i = 0; i < 400; ++i) text += "the river ";
  const std::vector<std::int32_t> cut = (*m)->cut(text, Side::Kept);
  CHECK(cut.size() == 24);
  CHECK(cut.front() == 2);
  CHECK(cut.back() == 3);
  CHECK((*m)->embed(text, Side::Asked).size() == 16);
  // Bytes that are no text do no harm, and a word past every length is one unknown piece.
  CHECK((*m)->cut("\xFF\xC3 \xF0\x9F bell\xE2", Side::Kept) == std::vector<std::int32_t>{2, 40, 3});
  CHECK((*m)->cut(std::string(300, 'a'), Side::Kept) == std::vector<std::int32_t>{2, 1, 3});
}

TEST_CASE("a file that isn't whole is refused, wherever it ends") {
  const std::string whole = fixture("tiny.model");
  REQUIRE(whole.size() > 5000);
  for (std::size_t n = 0; n < whole.size(); n += n < 2000 ? 13 : 211) {
    CAPTURE(n);
    CHECK_FALSE(Model::open(whole.substr(0, n)));
  }
  CHECK_FALSE(Model::open(whole.substr(0, whole.size() - 1)));
  std::string other = whole;
  other[8] = 2;  // a later form
  CHECK(Model::open(other).error() == "a form this version doesn't read");
  other = whole;
  other[0] = 'X';
  CHECK(Model::open(other).error() == "no search model");
  // Sizes that say more than the file holds.
  for (const char* key : {"\"words\":", "\"dims\":", "\"places\":", "\"inner\":", "\"layers\":", "\"pieces\":"}) {
    other = whole;
    const std::string said = key;
    const std::size_t at = other.substr(0, 4096).rfind(said);  // the sizes stand behind the parts' places
    REQUIRE(at != std::string::npos);
    other[at + said.size()] = '9';
    CAPTURE(said);
    CHECK_FALSE(Model::open(other));
  }
}

TEST_CASE("a head that speaks of more than any PC holds is refused before room is made for it") {
  std::string head = R"({"net":"bert","cut":"wordpiece","name":"x","words":1,"dims":1048576,"places":1048576,)"
                     R"("inner":1,"heads":1,"layers":1,"pieces":1,"at":{"words":0,"places":1048640}})";
  std::string file = "ENRECALL" + std::string("\x01\0\0\0", 4);
  const auto size = static_cast<std::uint32_t>(head.size());
  for (int k = 0; k < 4; ++k) file += static_cast<char>((size >> (8 * k)) & 0xFF);
  file += head + std::string((1u << 20) + 4096, '\0');
  CHECK_NOTHROW(CHECK_FALSE(Model::open(file)));
}

TEST_CASE("what is kept of a text is one byte a number, and is as alike as the text was") {
  const auto m = Model::open(fixture("tiny.model"));
  REQUIRE(m);
  const std::vector<float> a = (*m)->embed("the old ferryman", Side::Kept);
  const std::vector<float> b = (*m)->embed("the bell of the river", Side::Kept);
  const std::string pa = pack(a);
  const std::string pb = pack(b);
  CHECK(pa.size() == 16);
  CHECK(likeness(std::span<const float>(a), pa) > 0.9999F);
  CHECK(likeness(pa, pa) == doctest::Approx(1.0F));
  CHECK(likeness(std::span<const float>(a), pb) == doctest::Approx(alike(a, b)).epsilon(0.01));
  CHECK(likeness(pa, pb) == doctest::Approx(alike(a, b)).epsilon(0.01));
  CHECK(likeness(pa, pb.substr(1)) == 0);
  CHECK(likeness(std::span<const float>(), std::string_view()) == 0);
  CHECK(pack(std::vector<float>(4, 0.0F)) == std::string(4, '\0'));
}

TEST_CASE("a text's own bound: more near to everyday lines, once they are learned, and the same for all without a measure") {
  // The tiny net's file with a measure in its head.
  std::string file = fixture("tiny.model");
  std::uint32_t head = 0;
  std::memcpy(&head, file.data() + 12, 4);
  nlohmann::json told = nlohmann::json::parse(file.substr(16, head));
  const auto with = [&](double everyday) {
    told["everyday"] = everyday;
    std::string h = told.dump();
    h.resize((h.size() + 16 + 63) / 64 * 64 - 16, ' ');
    const auto size = static_cast<std::uint32_t>(h.size());
    std::string out = file.substr(0, 12) + std::string(4, '\0') + h + file.substr(16 + head);
    std::memcpy(out.data() + 12, &size, 4);
    auto m = Model::open(std::move(out));
    REQUIRE(m);
    return *m;
  };
  const auto plain = *Model::open(file);
  const std::vector<float> v = plain->embed("the old ferryman", Side::Asked);
  plain->learn_everyday();
  CHECK(plain->bound(v) == plain->least());

  const auto one = with(0.01);
  CHECK(one->bound(v) == one->least());  // nothing learned yet
  one->learn_everyday();
  one->learn_everyday();
  const float high = one->bound(v);  // to so small a net all lines are near to each other
  CHECK(high > one->least());
  CHECK(high < 1);
  const auto more = with(0.02);
  more->learn_everyday();
  CHECK(more->bound(v) == doctest::Approx(std::max(more->least(), high - 0.01F)));
  CHECK(one->bound(std::vector<float>(3, 0.5F)) == one->least());  // another net's numbers
}

// The shipped model, where the build has it (cmake/search_model.cmake).
TEST_CASE("the shipped model gives the published one's numbers") {
  const std::string path = EN_SEARCH_MODEL_FILE;
  if (path.empty()) {
    MESSAGE("this build has no search model: not looked at");
    return;
  }
  const auto m = Model::open(bytes_of(path));
  REQUIRE(m);
  CHECK((*m)->name() == "bge-small-en-v1.5");
  CHECK((*m)->least() == doctest::Approx(0.53));
  CHECK((*m)->twin() == doctest::Approx(0.9));
  CHECK((*m)->dims() == 384);
  const auto bound = [&](const char* text) { return (*m)->bound((*m)->embed(text, Side::Asked)); };
  CHECK(bound("How much is that lantern?") == (*m)->least());
  (*m)->learn_everyday();
  CHECK(bound("How much is that lantern?") > (*m)->least() + 0.05F);
  CHECK(bound("Do you still think of my brother's hanging?") == (*m)->least());
  as_published(**m, "bge-small-en-v1.5.json", 0.998F);
  // And it does what it is for: the line that asks after a memory lies nearest to it.
  const std::vector<std::string> kept = {"The Tarnished gave me a silver ring and asked for nothing in return.",
                                         "They told me that they had a brother who drowned at the ferry.",
                                         "I warned them of the soldiers at the bridge; they laughed."};
  const std::vector<std::string> asked = {"Do you still wear what I gave you?", "Do you remember my family?",
                                          "Did I listen to your warning?"};
  for (std::size_t i = 0; i < asked.size(); ++i) {
    const std::vector<float> v = (*m)->embed(asked[i], Side::Asked);
    std::size_t best = 0;
    float most = -1;
    for (std::size_t k = 0; k < kept.size(); ++k) {
      const float f = likeness(std::span<const float>(v), pack((*m)->embed(kept[k], Side::Kept)));
      if (f > most) most = f, best = k;
    }
    CAPTURE(asked[i]);
    CHECK(best == i);
  }
}
