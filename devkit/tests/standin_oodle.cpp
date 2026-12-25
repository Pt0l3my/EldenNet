// A library of our own that stands in for the player's Oodle in the tests: the same call with the same arguments, over
// the tests' packing (invented.hpp: a count, then the byte that stands there so often). With EN_STANDIN_BARE it holds
// another call instead. It is never packaged.
#include <cstddef>
#include <cstdint>

#ifdef EN_STANDIN_BARE

extern "C" __declspec(dllexport) int StandInWithoutTheCall() { return 0; }

#else

extern "C" __declspec(dllexport) std::intptr_t __stdcall OodleLZ_Decompress(
    const void* in, std::intptr_t in_bytes, void* out, std::intptr_t out_bytes, int fuzz_safe, int check_crc,
    int verbosity, void* window, std::intptr_t window_bytes, void* callback, void* callback_data, void* memory,
    std::intptr_t memory_bytes, int phase) {
  // The switches the reader has to pass: safe on damaged input, quiet, nothing shared, one thread.
  if (fuzz_safe != 1 || check_crc != 0 || verbosity != 0 || window != nullptr || window_bytes != 0 ||
      callback != nullptr || callback_data != nullptr || memory != nullptr || memory_bytes != 0 || phase != 3) {
    return 0;
  }
  const auto* from = static_cast<const unsigned char*>(in);
  auto* to = static_cast<unsigned char*>(out);
  std::intptr_t at = 0;
  for (std::intptr_t i = 0; i + 1 < in_bytes; i += 2) {
    if (from[i] > out_bytes - at) return 0;
    for (unsigned n = from[i]; n != 0; --n) to[at++] = from[i + 1];
  }
  for (int i = 0; i < 64; ++i) to[at + i] = 0xee;  // the real one may write past the end while it works
  return at;
}

#endif
