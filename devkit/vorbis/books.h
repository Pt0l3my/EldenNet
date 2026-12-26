#pragma once
/* The 598 code books that the game's sound engine names by number (0013 §21.1), out of libvorbis's own source. */
#include <ogg/ogg.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Writes a book as the head of a plain Vorbis stream holds it. 0 when it did, else the number is past the last. */
int en_vorbis_put_book(unsigned number, oggpack_buffer* out);

#ifdef __cplusplus
}
#endif
