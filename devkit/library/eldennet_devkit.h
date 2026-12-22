/* The devkit's reader behind a plain C interface: eldennet-devkit.dll, for DataPiler's own helper process on the
 * player's PC and for nothing else (EldenNet O75 and O79; DataPiler DP39 and its design 0003).
 *
 *   It hands over what a reader made of a file: a text by its table and its number. It never hands over a file, takes
 *   no path within the archives and lists none. What it hands over is the game's: it is for the player's own PC, and
 *   the caller's own rules keep it there.
 *   It reads the player's install alone and changes nothing. The archives' keys are found in the player's own
 *   executable at each en_dk_open, stay in memory and are never handed over. The Oodle library is the one in the
 *   game's folder.
 *   It never looks at the running game, writes and prints nothing, starts no thread, and does nothing when it is loaded
 *   or unloaded.
 *
 * Every string is UTF-8. Every call answers one of the EN_DK_ numbers, and no exception leaves a call. A game that is
 * open is used by one thread at a time.
 */
#ifndef ELDENNET_DEVKIT_H
#define ELDENNET_DEVKIT_H

#include <stdint.h>

/* Raised with every change to what stands below. A caller refuses a library of another number. */
#define EN_DK_ABI 1u

#ifdef __cplusplus
extern "C" {
#endif

enum {
  EN_DK_OK = 0,
  EN_DK_NOT_FOUND = 1, /* no such file; an expansion that is not installed answers this too */
  EN_DK_BUSY = 2,      /* another program holds the file */
  EN_DK_IO = 3,
  EN_DK_MALFORMED = 4,
  EN_DK_DAMAGED = 5,
  EN_DK_TOO_LARGE = 6,
  EN_DK_UNSUPPORTED = 7,
  EN_DK_NO_KEY = 8,
  EN_DK_NO_OODLE = 9,
  EN_DK_STOPPED = 10,     /* the callback asked for it */
  EN_DK_WRONG_CALL = 100, /* an argument that can't be */
  EN_DK_NO_MEMORY = 101,
  EN_DK_FAILED = 102 /* anything else; a fault of the library's */
};

enum { EN_DK_ITEMS = 0, EN_DK_MENUS = 1 };                  /* names and descriptions; talk, menus and events */
enum { EN_DK_BASE = 0, EN_DK_FIRST = 1, EN_DK_SECOND = 2 }; /* the base game, and the expansion's two layers */

typedef struct en_dk_game en_dk_game;

typedef struct en_dk_about {
  uint32_t has_version; /* 0 or 1 */
  uint32_t version[4];  /* the executable's file version */
  uint32_t archives;    /* found beside the executable */
  uint32_t usable;      /* of them, those that a key opens */
  uint32_t oodle;       /* EN_DK_OK when the player's library is loaded, or why it is not */
} en_dk_about;

typedef struct en_dk_text_count {
  uint32_t tables;  /* read */
  uint32_t refused; /* files in the binder that are no table this reader knows */
  uint32_t why;     /* the first refusal's EN_DK_ number, EN_DK_OK for none */
  uint32_t numbers; /* handed over */
  uint32_t texts;   /* of them, those with a text, an empty one among them */
} en_dk_text_count;

/* One number of one table. `text` holds `bytes` bytes of UTF-8, valid for this call alone and with no zero to end it.
 * It is NULL when the number has no text, which is not the same as an empty text. A text of more than 32,768 letters
 * is cut there. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_text)(void* context, uint32_t table, int32_t number, const char* text, uint32_t bytes);

#ifndef EN_DK_API
#define EN_DK_API
#endif

EN_DK_API uint32_t en_dk_abi(void);
/* The build's label, which stays valid while the library is loaded. */
EN_DK_API const char* en_dk_label(void);

/* Opens the install that `executable` belongs to: its full path, ended by a zero. On EN_DK_OK the game is `*game`, to
 * be closed with en_dk_close; on anything else it is NULL. `about` may be NULL. It searches the executable for the
 * keys, so it takes a moment. */
EN_DK_API int32_t en_dk_open(const char* executable, en_dk_game** game, en_dk_about* about);
/* NULL does nothing. */
EN_DK_API void en_dk_close(en_dk_game* game);

/* Hands over every number of every table of one of the text binders, table by table and the lowest number first.
 * `language` is the game's own five small letters for one, "engus" for English. `count` may be NULL; it is filled in
 * whatever the answer. */
EN_DK_API int32_t en_dk_text(en_dk_game* game, const char* language, uint32_t binder, uint32_t layer,
                             en_dk_take_text take, void* context, en_dk_text_count* count);

#ifdef __cplusplus
}
#endif

#endif /* ELDENNET_DEVKIT_H */
