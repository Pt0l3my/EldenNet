/* One frame of an MP3 after another (proposal 0022): dr_mp3's decoding, which is minimp3's, and nothing else of it. How
 * a file is walked, and what of it is taken, is en/dk/voice_file.hpp's. */
#ifndef EN_MP3_FRAMES_H
#define EN_MP3_FRAMES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EN_MP3_MOST_SAMPLES 2304 /* of a frame, its channels together */

typedef struct en_mp3 en_mp3;
en_mp3* en_mp3_new(void); /* NULL: out of memory */
void en_mp3_free(en_mp3* m);

typedef struct en_mp3_frame {
  int bytes;    /* passed over, the frame's own among them; 0: there is no more */
  int samples;  /* of each channel, in `out`, the channels side by side; 0: no sound came of these bytes */
  int channels; /* 1 or 2 */
  int rate;     /* samples a second */
} en_mp3_frame;

/* The next frame of `bytes` bytes. `out` has room for EN_MP3_MOST_SAMPLES, each from about -1 to 1. */
en_mp3_frame en_mp3_next(en_mp3* m, const uint8_t* from, int bytes, float* out);

#ifdef __cplusplus
}
#endif
#endif
