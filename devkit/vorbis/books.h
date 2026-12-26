#pragma once
/* libvorbis's code books: the 598 that the game's sound engine names by number (0013 §21.1), out of libvorbis's own
   source, and those that a stranger's file brings along. */
#include <ogg/ogg.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Writes a book as the head of a plain Vorbis stream holds it. 0 when it did, else the number is past the last. */
int en_vorbis_put_book(unsigned number, oggpack_buffer* out);

/* How much the books of a plain stream's third head hold, read as libvorbis reads them and given back at once: 1 when no
   book has more than `entries` and all together no more than `values` numbers, 0 when they do, -1 when they are broken.
   libvorbis itself takes 8 million entries, and lays two lists of them on the stack. */
int en_vorbis_books_fit(ogg_packet* head, long entries, long values);

#ifdef __cplusplus
}
#endif
