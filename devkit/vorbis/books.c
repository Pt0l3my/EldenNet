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
