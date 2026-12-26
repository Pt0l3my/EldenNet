#include "frames.h"

#include <stdlib.h>

#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#define DR_MP3_ONLY_MP3
#define DR_MP3_FLOAT_OUTPUT
#define DRMP3_API static
#include "dr_mp3.h"

struct en_mp3 {
  drmp3dec decoder;
};

en_mp3* en_mp3_new(void) {
  en_mp3* const m = (en_mp3*)calloc(1, sizeof(en_mp3));
  if (m != NULL) drmp3dec_init(&m->decoder);
  return m;
}

void en_mp3_free(en_mp3* m) { free(m); }

en_mp3_frame en_mp3_next(en_mp3* m, const uint8_t* from, int bytes, float* out) {
  en_mp3_frame frame = {0, 0, 0, 0};
  drmp3dec_frame_info info = {0, 0, 0, 0, 0};
  const int samples = drmp3dec_decode_frame(&m->decoder, from, bytes, out, &info);
  frame.bytes = info.frame_bytes;
  if (samples > 0 && info.layer == 3) {
    frame.samples = samples, frame.channels = info.channels, frame.rate = info.sample_rate;
  }
  return frame;
}
