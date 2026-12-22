#include <doctest.h>

#include <limits>
#include <optional>

#include "en/dk/text.hpp"
#include "invented_map.hpp"

using namespace en::dk;
using invented::Bytes;
using Has = TextTable::Has;

namespace {

std::optional<FaultKind> refused(const Bytes& bytes, const TextLimits& limits = {}) {
  const auto t = TextTable::open(bytes, limits);
  return t ? std::nullopt : std::optional(t.error().kind);
}
constexpr std::int32_t kLowest = std::numeric_limits<std::int32_t>::min(), kHighest = std::numeric_limits<std::int32_t>::max();

}  // namespace

TEST_CASE("text: every number gives its own text, wherever its group stands") {
  // The groups in no order, with the ends of the range of numbers among them.
  const std::vector<invented::TextGroup> groups = {
      {500, {u"five", std::nullopt, u""}},
      {-3, {u"below"}},
      {10, {u"caf\u00e9 \u2020", std::nullopt}},
      {kHighest, {u"last"}},
      {kLowest, {u"first", std::u16string{0xd83d, 0xde00, 'x', 0xd83d}}},
  };
  const Bytes file = invented::text_table(groups);
  const auto t = TextTable::open(file);
  REQUIRE(t);
  CHECK(t->numbers() == 9);
  CHECK(t->without_text() == 2);
  CHECK(t->text(500) == "five");
  CHECK(t->has(501) == Has::NoText);
  CHECK_FALSE(t->text(501));
  CHECK(t->has(502) == Has::Text);
  CHECK(t->text(502) == "");
  CHECK(t->text(-3) == "below");
  CHECK(t->text(10) == "caf\u00e9 \u2020");
  CHECK(t->text(kHighest) == "last");
  CHECK(t->text(kLowest) == "first");
  CHECK(t->text(kLowest + 1) == "\U0001F600x\ufffd");  // a pair is one letter, half of one none
  for (const std::int32_t none : {503, 499, 12, 9, -4, -2, 0, kHighest - 1, kLowest + 2}) {
    CHECK(t->has(none) == Has::NoNumber);
    CHECK_FALSE(t->text(none));
  }
  CHECK(TextTable::open(file, {.max_letters = 2})->text(500) == "fi");
}

TEST_CASE("text: a table of many groups, against a plain list") {
  invented::Rng rng(330);
  std::vector<invented::TextGroup> groups;
  std::vector<std::pair<std::int32_t, std::optional<std::string>>> all;
  std::int32_t next = -50;
  for (int g = 0; g < 80; ++g) {
    next += 1 + static_cast<std::int32_t>(rng() % 5);
    invented::TextGroup group{next, {}};
    for (std::size_t i = 1 + rng() % 6; i > 0; --i, ++next) {
      if (rng() % 4 == 0) {
        group.texts.push_back(std::nullopt);
        all.emplace_back(next, std::nullopt);
      } else {
        const std::string word = "w" + std::to_string(rng() % 1000);
        group.texts.push_back(std::u16string(word.begin(), word.end()));
        all.emplace_back(next, word);
      }
    }
    groups.push_back(group);
  }
  const Bytes file = invented::text_table(groups);
  const auto t = TextTable::open(file);
  REQUIRE(t);
  CHECK(t->numbers() == all.size());
  std::size_t found = 0;
  for (std::int32_t n = -60; n < next + 10; ++n) {
    if (t->has(n) != Has::NoNumber) ++found;
  }
  CHECK(found == all.size());
  for (const auto& [n, text] : all) CHECK(t->text(n) == text);
}

TEST_CASE("text: a table that is none, is cut short, or was made another way") {
  const Bytes whole = invented::text_table({{5, {u"a", u"bc"}}, {9, {u"d"}}});
  // The last text runs up to the end of the file where its zero is missing.
  for (std::size_t n = 0; n < whole.size() - 2; ++n) {
    CHECK(refused(Bytes(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(n))) == FaultKind::Malformed);
  }
  const auto with = [&](std::size_t at, std::uint64_t v, unsigned n) {
    Bytes b = whole;
    invented::set(b, at, v, n);
    return refused(b);
  };
  constexpr std::size_t kGroups = 0x28, kPlaces = kGroups + 2 * 16;
  CHECK(with(0, 1, 1) == FaultKind::Malformed);
  CHECK(with(1, 1, 1) == FaultKind::Unsupported);
  CHECK(with(2, 1, 1) == FaultKind::Unsupported);
  CHECK(with(8, 0, 1) == FaultKind::Unsupported);
  CHECK(with(0x0c, 4, 4) == FaultKind::Malformed);
  CHECK(with(0x10, 0xffff'ffff, 4) == FaultKind::TooLarge);
  CHECK(with(0x10, 1, 4) == FaultKind::Malformed);
  CHECK(with(0x18, 0xffff'ffff'ffff'fff8, 8) == FaultKind::Malformed);
  CHECK(with(kGroups, 2, 4) == FaultKind::Malformed);                // its places reach past the list
  CHECK(with(kGroups + 8, 4, 4) == FaultKind::Malformed);            // it ends before it begins
  CHECK(with(kGroups + 8, 0x7fff'ffff, 4) == FaultKind::Malformed);
  CHECK(with(kGroups + 16 + 4, 6, 4) == FaultKind::Malformed);       // 6 to 9 would reach past the list
  Bytes twice = whole;
  invented::set(twice, kGroups + 16 + 4, 6, 4);                      // number 6 in both groups
  invented::set(twice, kGroups + 16 + 8, 6, 4);
  CHECK(refused(twice) == FaultKind::Malformed);
  CHECK(with(kPlaces, whole.size() - 1, 8) == FaultKind::Malformed);
  CHECK(with(kPlaces, 0xffff'ffff'ffff'ffff, 8) == FaultKind::Malformed);
  CHECK(refused(whole, {.max_numbers = 2}) == FaultKind::TooLarge);
}
