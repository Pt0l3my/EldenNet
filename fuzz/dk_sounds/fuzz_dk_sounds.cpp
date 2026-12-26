// The sound engine's banks and recordings (en/dk/sound_bank.hpp, en/dk/recording.hpp), over arbitrary bytes: what is
// told of a bank lies within it, every event's sounds are there and each once, a silence has a length, and a recording that reads to the end
// doesn't once its last byte is gone.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/recording.hpp"
#include "en/dk/sound_bank.hpp"

namespace {

void check(bool right) {
  if (!right) std::abort();
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  using namespace en::dk;
  const auto bytes = std::as_bytes(std::span(data, size));
  if (const auto bank = open_sound_bank(bytes, {.max_entries = 2'000, .max_recordings = 2'000, .max_steps = 20'000})) {
    for (const auto& r : bank->recordings()) check(r.at <= size && r.bytes <= size - r.at);
    check(bank->sounds().size() + bank->events().size() <= bank->entries() && bank->odd() <= bank->entries());
    for (const auto& e : bank->events()) {
      check(std::is_sorted(e.sounds.begin(), e.sounds.end()));
      check(std::adjacent_find(e.sounds.begin(), e.sounds.end()) == e.sounds.end());
      check(e.sounds.empty() || e.sounds.back() < bank->sounds().size());
    }
    for (const auto& s : bank->sounds()) {
      check(s.settings.bytes <= size && (s.made() || (s.settings.bytes == 0 && !s.settings.seconds)));
      check(!s.settings.seconds || (s.maker() == kSilenceMaker && *s.settings.seconds >= 0 && *s.settings.seconds <= 86'400));
    }
  }
  const auto r = read_recording(bytes, size);
  if (!r) return 0;
  check(r->channels != 0 && r->rate != 0 && r->data_at <= size && r->data_bytes <= size - r->data_at);
  check(r->seconds() >= 0);
  const auto packets = check_recording(bytes, *r);
  if (!packets) return 0;
  check(*packets <= r->data_bytes / 2);
  if (*packets != 0) {
    Recording cut = *r;
    --cut.data_bytes;
    check(!check_recording(bytes, cut));
  }
  return 0;
}
