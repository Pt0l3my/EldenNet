/* The table's order is that of libvorbis's three files: cmake/vorbis.cmake lists their books. */
#include "books.h"

#include "codebook.h"
#include "books/floor/floor_books.h"
#include "books/uncoupled/res_books_uncoupled.h"
#include "books/coupled/res_books_stereo.h"

static const static_codebook* const books[] = {
#include "en_vorbis_books.inc"
};

int en_vorbis_put_book(unsigned number, oggpack_buffer* out) {
  if (number >= sizeof(books) / sizeof(books[0])) return -1;
  return vorbis_staticbook_pack(books[number], out);
}

int en_vorbis_books_fit(ogg_packet* head, long entries, long values) {
  oggpack_buffer in;
  oggpack_readinit(&in, head->packet, (int)head->bytes);
  oggpack_adv(&in, 7 * 8); /* the head's number and "vorbis" */
  long books_left = oggpack_read(&in, 8) + 1;
  if (books_left <= 0) return -1;
  for (; books_left > 0; --books_left) {
    static_codebook* const book = vorbis_staticbook_unpack(&in);
    if (book == NULL) return -1;
    const long own = book->entries, wide = book->dim > 0 ? book->dim : 1;
    vorbis_staticbook_destroy(book);
    if (own > entries || own > values / wide) return 0;
    values -= own * wide;
  }
  return 1;
}
