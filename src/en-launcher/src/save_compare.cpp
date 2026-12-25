#include "en/launcher/save_compare.hpp"

#include <algorithm>
#include <array>

namespace en::launcher {

namespace {

// Every value of a byte about as often as any other: over 4,096 bytes each comes 16 times, and the squares of what is
// over or under add up to some 255. Sealed bytes stay below 400 (one block in ten million doesn't); plain ones, zeros
// and texts are far above.
bool sealed_block(std::span<const std::byte> block) noexcept {
  std::array<std::uint32_t, 256> n{};
  for (const std::byte b : block) ++n[std::to_integer<std::size_t>(b)];
  constexpr std::int64_t mean = kSealedBlock / 256;
  std::int64_t sum = 0;
  for (const std::uint32_t c : n) {
    const std::int64_t d = static_cast<std::int64_t>(c) - mean;
    sum += d * d;
  }
  return sum < 400 * mean;
}

}  // namespace

std::optional<SealedPart> find_sealed(std::span<const std::byte> save) noexcept {
  if (save.size() > kSaveMost) return std::nullopt;
  SealedPart best{}, run{};
  bool twice = false;
  const auto close = [&] {
    if (run.size > best.size) {
      best = run;
      twice = false;
    } else if (run.size != 0 && run.size == best.size) {
      twice = true;
    }
    run = {};
  };
  for (std::size_t at = 0; at + kSealedBlock <= save.size(); at += kSealedBlock) {
    if (sealed_block(save.subspan(at, kSealedBlock))) {
      if (run.size == 0) run.at = at;
      run.size += kSealedBlock;
    } else {
      close();
    }
  }
  close();
  if (best.size < kSealedLeast || twice) return std::nullopt;
  return best;
}

SavesTold compare_sealed(std::span<const std::byte> before, std::span<const std::byte> after) noexcept {
  const auto a = find_sealed(before), b = find_sealed(after);
  if (!a || !b) return SavesTold::NotTold;
  if (*a != *b) return SavesTold::NotTheSame;
  // The copy ends somewhere in the block after the stretch: that much more is compared, up to where zeros fill it.
  const std::size_t end = std::min({a->at + a->size + kSealedBlock, before.size(), after.size()});
  std::size_t zeros = 0;
  for (std::size_t i = a->at; i < end; ++i) {
    if (before[i] != after[i]) return SavesTold::NotTheSame;
    zeros = before[i] == std::byte{0} ? zeros + 1 : 0;
    if (zeros == 32) break;
  }
  return SavesTold::Same;
}

std::string_view said(SavesTold told) noexcept {
  switch (told) {
    case SavesTold::Same: return "the same";
    case SavesTold::NotTheSame: return "not the same";
    case SavesTold::NotTold: break;
  }
  return "not told";
}

}  // namespace en::launcher
