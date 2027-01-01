/* The devkit's reader behind a plain C interface: eldennet-devkit.dll, for DataPiler's own helper process on the
 * player's PC and for nothing else (EldenNet O75 and O79; DataPiler DP39 and its design 0003).
 *
 *   It hands over what a reader made of a file: a text by its table and its number, the numbers of what stands in a
 *   map, a map tile's pixels, how high the ground lies, a great fight's numbers, where a script sets a flag that the
 *   caller names and what it asks before, what it asks before it switches a character that the caller names on or off,
 *   the flags of a talk that the caller names, which movements that the caller names a character's body has, which of its
 *   movements turn it on the spot, where a script has a body that the caller names play one, how many images of one kind
 *   have which form, or counts over the talk scripts, the voices' recordings, the characters' models and their colours.
 *   It never hands over a file, takes no path within the
 *   archives and lists none. What it hands over is the game's: it is for the player's own PC, and the caller's own rules
 *   keep it there.
 *   It reads the player's install alone and changes nothing. The archives' keys are found in the player's own
 *   executable at each en_dk_open, stay in memory and are never handed over. So do the rows of the archives' indexes
 *   that a call needed: they are opened once and wiped with the last close. The Oodle library is the one in the game's
 *   folder.
 *   It never looks at the running game, writes and prints nothing, starts no thread, and does nothing when it is loaded
 *   or unloaded.
 *
 * Every string is UTF-8. Every call answers one of the EN_DK_ numbers, and no exception leaves a call. A game that is
 * open is used by one thread at a time; en_dk_open_again gives each further thread one of its own.
 */
#ifndef ELDENNET_DEVKIT_H
#define ELDENNET_DEVKIT_H

#include <stdint.h>

/* Raised with every change to what stands below. A caller refuses a library of another number. */
#define EN_DK_ABI 28u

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

/* Something that stands in a map, as the map's placement file has it. */
typedef struct en_dk_place {
  uint32_t type;      /* the game's own number for the kind: 2 a character, 10 a character set aside */
  int32_t model;      /* a character's model, 1234 for "c1234"; -1 for none and for any other kind of model */
  uint32_t entity;    /* 0 for none */
  uint32_t character; /* 1 when the two numbers below were read: the types 2 and 10 alone have them */
  int32_t row;        /* in the table of characters; -1 or 0 may stand for none, as in the file */
  int32_t talk;       /* likewise */
  float position[3];  /* in the map's own frame, in metres; a file may hold a number that is no finite one */
  float turn[3];
} en_dk_place;

typedef struct en_dk_place_count {
  uint32_t version; /* of the file */
  uint32_t parts;   /* in it, of every type */
  uint32_t given;   /* handed over */
  uint32_t odd;     /* of them, characters whose block begins as no other's does: their row and talk may be wrong */
  uint32_t through; /* 1 when the file was read to its end: the counts above and below are of the whole file then */
  uint32_t models;  /* that the file names */
  uint32_t characters;   /* of them, characters' by their names: with 0 no character can stand in the map */
  uint32_t models_amiss; /* models whose number within their type isn't the next one of that type */
  uint32_t parts_amiss;  /* parts, likewise */
  uint32_t strange;      /* characters whose model is none, or no character's */
} en_dk_place_count;

/* `place` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_place)(void* context, const en_dk_place* place);

/* A place on one of the game's map sheets, and the pieces of the map that touch it. The game draws there the tile whose
 * `pieces` are these, less those that the player hasn't found. */
typedef struct en_dk_mask {
  uint32_t sheet, level;
  uint32_t column, row; /* the row counted from below */
  uint32_t exists;      /* 0 when the game draws nothing there */
  uint32_t pieces;      /* one bit each */
} en_dk_mask;

typedef struct en_dk_mask_count {
  uint32_t sheets;  /* read */
  uint32_t refused; /* sheets whose list is none this reader knows */
  uint32_t why;     /* the first refusal's EN_DK_ number, EN_DK_OK for none */
  uint32_t given;   /* handed over */
} en_dk_mask_count;

/* `mask` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_mask)(void* context, const en_dk_mask* mask);

/* The map alone, for drawing it: all that lies outside the map is wholly see-through, and all that is map is opaque.
 * The game's tiles hold more: the dark ground a sheet lies on, a strip of it in a corner of its own, and the shade
 * round the maps underground. EN_DK_TILE_WHOLE gives the tile as the game has it, for checks. */
enum { EN_DK_TILE_MAP = 0, EN_DK_TILE_WHOLE = 1 };

typedef struct en_dk_picture {
  uint32_t width, height; /* in pixels, after it was made smaller */
  uint32_t bytes;         /* 4 for each pixel */
  uint32_t seen;          /* pixels written that aren't wholly see-through; 0 for a tile with nothing to draw */
} en_dk_picture;

/* The kinds of images that a tool is to show: the icons, and what the characters' models wear. */
enum { EN_DK_ICONS = 0, EN_DK_CHARACTERS = 1 };
enum { EN_DK_PACKS_MOST = 200 };
/* An image's format, by our own numbers: BC1 to BC7 by theirs. Another one is told by its code. */
enum { EN_DK_FORM_OTHER = 0, EN_DK_FORM_RGBA8 = 8, EN_DK_FORM_BGRA8 = 9, EN_DK_FORM_BGR8 = 10 };

typedef struct en_dk_form {
  uint32_t format;
  uint32_t code; /* 0 but for EN_DK_FORM_OTHER: a DXGI format's number, or four letters or the bits of one pixel */
  uint32_t width, height, levels;
  uint32_t images; /* that have this form */
} en_dk_form;

typedef struct en_dk_form_count {
  uint64_t largest;   /* bytes of the largest pack that was opened, unpacked */
  uint32_t places[3]; /* packs in each of the places a kind's may lie in: icons in high quality, without one, in low;
                         characters' in high quality, in low, without one */
  uint32_t packs;     /* together */
  uint32_t numbers;   /* different items, or characters, among them */
  uint32_t others;    /* packs beside the icons that are none by their name */
  uint32_t opened;
  uint32_t unread; /* of them, those that could not be read; they count for nothing below */
  uint32_t why;    /* the first of these's EN_DK_ number, EN_DK_OK for none */
  uint32_t images;
  uint32_t odd;     /* of them, those of no form here */
  uint32_t odd_why; /* as `why` */
  uint32_t forms;   /* handed over */
  uint32_t unused;
} en_dk_form_count;

/* `form` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_form)(void* context, const en_dk_form* form);

/* What came of the models a stretch of ground is made of. */
typedef struct en_dk_pieces {
  uint32_t maps;           /* placement files read */
  uint32_t maps_refused;   /* there, and not readable */
  uint32_t pieces;         /* models read */
  uint32_t pieces_refused;
  uint32_t meshes_refused; /* parts of the models read */
  uint32_t placed;         /* times that a model is put somewhere */
  uint32_t left_out;       /* of them, those left out: they stand nowhere, or their turn can't be followed */
  uint32_t why;            /* the first refusal's EN_DK_ number, EN_DK_OK for none */
} en_dk_pieces;

enum { EN_DK_HEIGHT_TILES = 41 };        /* of a sheet, across and down */
enum { EN_DK_HEIGHT_NO_GROUND = -32767 };
enum { EN_DK_PUTS_MAX = 64 };
/* Whose ground was read at a sample: nobody's, the 1 km squares' own, the far view's, or that of a map put there. */
enum { EN_DK_GROUND_NONE = 0, EN_DK_GROUND_SQUARES = 1, EN_DK_GROUND_AFAR = 2, EN_DK_GROUND_MAPS = 3 };

/* A map outside the open world, by its four numbers written as one, and where its origin lies in the open world of the
 * sheet it is put on, in metres: what the game's own conversion makes of it, which the caller works out. */
typedef struct en_dk_put {
  double x, y, z;
  uint32_t map;
  uint32_t unused;
} en_dk_put;

typedef struct en_dk_land {
  uint32_t side;         /* samples across, and down, at the level asked for */
  uint32_t bytes;        /* 2 for each */
  uint32_t from_squares; /* samples of level 0 with ground of the 1 km squares' own models */
  uint32_t from_afar;    /* and with the far view's, where those have none */
  uint32_t from_maps;    /* and with the ground of the maps put on it, where that is the highest */
  uint32_t slabs;        /* level pieces taken away that meet no ground round them: squares of sea nobody sees */
  uint32_t slab_samples;
  uint32_t specks;       /* models of the squares left out for their size: under 32 m, they are no land */
  uint32_t marks;        /* pieces of their ground taken away: some metres at the middle of a tile without land */
  uint32_t filled;       /* samples of level 0 where nothing was read, filled from the ground round them */
  uint32_t sloped;       /* and those of the sea near a straight end of it, which lead over to what lies beyond */
  uint32_t cut_short;    /* 1 when there were more triangles than are taken */
  uint32_t area;         /* the open world that the sheet shows, 60 or 61 */
  int32_t west, north;   /* the world's metres at the sheet's west and north edges, where its first sample lies */
  en_dk_pieces squares, afar;
} en_dk_land;

/* What the 65 by 65 samples of one tile of level 0 are made of; the edges are shared with the tiles beside it. */
typedef struct en_dk_tile_ground {
  uint32_t squares, afar, maps, none;
} en_dk_tile_ground;

/* A cell of 2 m that someone gets to on foot, in the map's own frame: cell 0 begins at its origin. */
typedef struct en_dk_cell {
  int16_t row, column; /* northward, and eastward */
  float height;        /* metres */
} en_dk_cell;

typedef struct en_dk_cave {
  uint32_t cells;             /* there are */
  uint32_t seeds;             /* characters that stand somewhere in the map */
  uint32_t standing;          /* of them, those with a floor under them */
  uint32_t on_top;            /* of these, those whose own floor is their cell's */
  uint32_t other_way;         /* those with a surface under them that faces the other way */
  uint32_t against_the_clock; /* 1 when a floor's corners go round against the clock, seen from above */
  uint32_t layers, reached;   /* floors of a cell, one above the other; and those someone gets to */
  uint32_t backdrops, coarse; /* models left out: kilometres of rock, and what is only seen from afar */
  uint32_t widest, narrowest_backdrop; /* metres of the widest model taken and the narrowest backdrop, 0 for none */
  uint32_t cut_short;
  uint32_t turned;            /* times that a model is turned about the vertical alone */
  uint32_t tilted;            /* and in any other way: these are left out */
  en_dk_pieces pieces;
} en_dk_cave;

/* A number of one of the great fights, out of a map's event script (DataPiler DP43). Nothing else that a script does is
 * handed over. */
enum {
  EN_DK_FIGHT_BAR = 1, /* an event shows a health bar for `entity`; `number` is the number of the name on it */
  EN_DK_FIGHT_FALL = 2 /* an event settles that `entity` is dead, and sets the flag `number`, or none when it is 0 */
};
typedef struct en_dk_fight {
  uint32_t what;   /* EN_DK_FIGHT_ */
  uint32_t kind;   /* the game's own number for the step that says it, 0 when `number` is */
  uint32_t event;  /* the event it stands in: one of the map's, or one that every map shares */
  uint32_t entity;
  uint32_t number;
  uint32_t after;  /* a fall: 1 when the flag is set after the step that settles the death */
} en_dk_fight;

typedef struct en_dk_fight_count {
  uint32_t version;
  uint32_t events, steps; /* in the file */
  uint32_t amiss;         /* places where one thing doesn't begin where the last one ended: 0 bears the form out */
  uint32_t shared;        /* EN_DK_OK when the events that every map shares could be read, or why not */
  uint32_t shared_amiss;
  uint32_t given;         /* handed over */
  uint32_t runs;          /* events gone through, one for each start */
  uint32_t lost;          /* starts of an event that stands nowhere */
  uint32_t short_of;      /* steps that want more numbers than their event was handed */
  uint32_t odd;           /* steps of a kind known here, with numbers that aren't laid out as that kind's */
  uint32_t nameless;      /* bars without a character's number or a name's */
  uint32_t hidden;        /* steps that take a bar away */
  uint32_t falls;         /* steps that settle a death */
  uint32_t cut_short;     /* 1 when events start each other without an end */
  uint32_t header[16];    /* of a file this reader doesn't know, the header's numbers, which show how it is laid out */
} en_dk_fight_count;

/* `fight` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_fight)(void* context, const en_dk_fight* fight);

enum { EN_DK_NO_MAP = 0x7fffffff };
enum { EN_DK_PLACEMENTS = 0, EN_DK_SCRIPTS = 1, EN_DK_TALKS = 2 };
enum { EN_DK_MAPS_MOST = 65536 };

/* A place in a map's event script that sets one of the flags a caller named, or takes it back (DataPiler DP44). */
enum {
  EN_DK_FLAG_ALONE = 1,
  EN_DK_FLAG_RANGE = 2,       /* with every flag from one number to another */
  EN_DK_FLAG_ONE_OF_RANGE = 3 /* one flag of such a range, picked at random, so it may be this one */
};
typedef struct en_dk_flag {
  uint32_t flag;
  uint32_t event; /* the event it stands in: one of the map's, or one that every map shares */
  uint32_t sets;  /* 1 when it sets the flag, 0 when it takes it back */
  uint32_t how;   /* EN_DK_FLAG_ */
  uint32_t kind;  /* the game's own number for the step */
  uint32_t first, last; /* the range (DataPiler DP48); the flag itself, twice, when the step sets it alone */
} en_dk_flag;

typedef struct en_dk_flag_count {
  uint32_t version;
  uint32_t events, steps;
  uint32_t amiss;
  uint32_t shared;
  uint32_t shared_amiss;
  uint32_t given;
  uint32_t runs;
  uint32_t lost;
  uint32_t short_of;
  uint32_t odd;
  uint32_t cut_short;  /* these twelve as in en_dk_fight_count */
  uint32_t alone;      /* steps gone through that set or take back a single flag, whichever it is */
  uint32_t ranges;     /* those that do it to a range */
  uint32_t odd_ranges; /* steps of the kinds that take a range, laid out otherwise */
  uint32_t own;        /* events gone through whose own number, with their slot's, is that of a flag asked about */
  uint32_t header[16];
} en_dk_flag_count;

/* `flag` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_flag)(void* context, const en_dk_flag* flag);

enum { EN_DK_FLAGS_MOST = 1024 };

/* A body that a map holds for one of the characters whose rows a caller named (DataPiler DP50). */
typedef struct en_dk_body {
  uint32_t entity;    /* 0 for none: no script can name it by itself */
  int32_t row;        /* in the table of characters */
  uint32_t type;      /* 2 a character, 10 one set aside */
  uint32_t groups[8]; /* whose numbers a script may name in its place; 0 for none */
} en_dk_body;

typedef struct en_dk_body_count {
  uint32_t version;
  uint32_t characters; /* in the map, of both types, whoever they are */
  uint32_t given;      /* handed over */
  uint32_t grouped;    /* characters that belong to a group, whoever they are */
  uint32_t cramped;    /* characters whose record has no room for groups: with any of them the groups are in doubt */
} en_dk_body_count;

/* `body` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_body)(void* context, const en_dk_body* body);

/* A step in a map's event script that switches a body on or off that a caller named, and the flags that the same event
 * asks before it (DataPiler DP50). */
enum { EN_DK_ASKS_MOST = 8 };
enum { /* what the event has waited for before the step, on the way there that waits least */
  EN_DK_AFTER_NOTHING = 0,
  EN_DK_AFTER_TIME = 1, /* some time alone */
  EN_DK_AFTER_SOMETHING = 2
};
typedef struct en_dk_switch {
  uint32_t body;  /* a body's own number, or that of a group, as the step names it */
  uint32_t event; /* the event it stands in: one of the map's, or one that every map shares */
  uint32_t on;    /* 1 when it switches the body on, 0 when it switches it off */
  uint32_t after; /* EN_DK_AFTER_ */
  uint32_t asks;  /* how many flags follow; EN_DK_ASKS_MOST + 1 when the event asks more, and then none does */
  uint32_t ways;  /* that lead to the step through the event; 0 when there are more than are followed, or no flag is told */
  uint32_t flags[EN_DK_ASKS_MOST]; /* the lowest number first */
  uint32_t set[EN_DK_ASKS_MOST];   /* for each of them, on which of the ways it has to be set: bit n for the way n */
  uint32_t clear[EN_DK_ASKS_MOST]; /* and on which clear; 0 in both: it is asked, and the step can be reached either way */
} en_dk_switch;

typedef struct en_dk_switch_count {
  uint32_t version;
  uint32_t events, steps;
  uint32_t amiss;
  uint32_t shared;
  uint32_t shared_amiss;
  uint32_t given;
  uint32_t runs;
  uint32_t lost;
  uint32_t short_of;
  uint32_t odd;
  uint32_t cut_short;   /* these twelve as in en_dk_fight_count */
  uint32_t switches;    /* steps gone through that switch a body, whoever it is; for en_dk_sets, that set a flag or clear it */
  uint32_t unreached;   /* of them, those that no way through their event leads to */
  uint32_t jumps;       /* steps that may leave out what follows them, or end the event */
  uint32_t lost_jumps;  /* of them, those that lead nowhere */
  uint32_t passed_over; /* steps that may be jumps or waits, of a kind that isn't known here */
  uint32_t header[16];
} en_dk_switch_count;

/* `change` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_switch)(void* context, const en_dk_switch* change);

/* A movement that a caller named, and what a character's body has of it (DataPiler DP66). */
enum { EN_DK_MOVEMENTS_MOST = 64 };
enum { /* what the tables of the character's movements say of it */
  EN_DK_ENTRY_NONE = 0,
  EN_DK_ENTRY_OWN = 1,     /* it stands for itself */
  EN_DK_ENTRY_TAKES = 2,   /* it moves as another does */
  EN_DK_ENTRY_ANOTHER = 3, /* it is another altogether */
  EN_DK_ENTRY_UNCLEAR = 4  /* it is there, and not laid out as an entry is */
};
typedef struct en_dk_movement {
  uint32_t number; /* as the caller named it: its set times a million, and its number in the set */
  uint32_t file;   /* 1 when it has a file of its own */
  uint32_t entry;  /* EN_DK_ENTRY_ */
  uint32_t lasts;  /* milliseconds; 0 when no file says it */
  uint32_t by;     /* 1 when that is how long the other lasts, which it takes or is */
} en_dk_movement;

typedef struct en_dk_movement_count {
  uint32_t binders; /* of the character's movements, that are there */
  uint32_t split;   /* of them, those that one is split into, and */
  uint32_t by_set;  /* those that are split by their sets */
  uint32_t unread;  /* of them all, those that can't be read */
  uint32_t why;     /* the first of them: an EN_DK_ number */
  uint32_t files;   /* of movements in these binders, whichever they are */
  uint32_t agree;   /* of them, those whose number in the binder is their name's */
  uint32_t tables;
  uint32_t tables_amiss; /* that can't be read, or whose set isn't told by their name */
  uint32_t entries; /* in the tables that can */
  uint32_t looked;  /* files opened for how long they last */
  uint32_t silent;  /* of these, those that don't say it as is known here */
} en_dk_movement_count;

/* `movement` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_movement)(void* context, const en_dk_movement* movement);

/* A movement that turns a character's body on the spot, or that a caller named (DataPiler DP67): the way of the body as a
 * whole, from its first moment to its last, and nothing of how its limbs move. */
enum { /* what the movement's file says of that way */
  EN_DK_WAY_NONE = 0,    /* there is no such movement */
  EN_DK_WAY_STILL = 1,   /* it has none: nothing but the limbs moves */
  EN_DK_WAY_READ = 2,
  EN_DK_WAY_UNCLEAR = 3, /* something like it is there, and doesn't hold together */
  EN_DK_WAY_OTHER = 4    /* the file isn't laid out as is known here */
};
typedef struct en_dk_turning {
  uint32_t number;
  uint32_t named;  /* 1 when the caller asked for it, so that it is told whatever it does */
  uint32_t says;   /* EN_DK_WAY_; what follows is 0 but for EN_DK_WAY_READ */
  int32_t turns;   /* tenths of a degree, those past a whole turn as well; the sign is the side */
  uint32_t moves;  /* millimetres from where it begins to where it ends */
  uint32_t lasts;  /* milliseconds */
} en_dk_turning;

typedef struct en_dk_turning_count {
  uint32_t binders; /* of the character's movements, that are there */
  uint32_t unread;  /* of them, those that can't be read */
  uint32_t why;     /* the first of them: an EN_DK_ number */
  uint32_t files;   /* movements that have a file, each once: the four next together */
  uint32_t other, still, unclear, read; /* by what their files say, as in EN_DK_WAY_ */
  uint32_t again;   /* further files of the same movements */
  uint32_t agree;   /* of those read, as long as the curves of the limbs say */
  uint32_t turned;  /* of those read, that turn the body by 20 degrees or more, wherever it ends */
  uint32_t to_one[4], to_other[4]; /* of these, on the spot (it ends less than a metre away), by the side, above zero first,
                                      and how far: below 67.5 degrees, 112.5, 157.5, and more */
} en_dk_turning_count;

/* `turning` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_turning)(void* context, const en_dk_turning* turning);

/* A step in a map's event script that has a body that a caller named play a movement (DataPiler DP66). */
typedef struct en_dk_play {
  uint32_t body;    /* a body's own number, or that of a group, as the step names it */
  uint32_t event;   /* the event it stands in: one of the map's, or one that every map shares */
  uint32_t bank, kind; /* the step's own: 2003 18 plays a movement, 2004 14 turns the body to another */
  int32_t movement; /* -1 or 0 for a turn that names none */
  uint32_t target;  /* whom the body turns to; 0 for a step that has none */
} en_dk_play;

typedef struct en_dk_play_count {
  uint32_t version;
  uint32_t events, steps;
  uint32_t amiss;
  uint32_t shared;
  uint32_t shared_amiss;
  uint32_t given;
  uint32_t runs;
  uint32_t lost;
  uint32_t short_of;
  uint32_t odd;
  uint32_t cut_short; /* these twelve as in en_dk_fight_count */
  uint32_t played;    /* steps gone through that play a movement, whoever's, and */
  uint32_t turned;    /* those that turn a body */
  uint32_t named;     /* of both, those with one of the movements asked about */
  uint32_t header[16];
} en_dk_play_count;

/* `play` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_play)(void* context, const en_dk_play* play);

/* A step of a map's event script that sets one of the flags a caller named, or takes it back, with one of the flags that
 * the same event asks before it (DataPiler DP53). A step has a record for each flag asked, or one alone. */
typedef struct en_dk_set {
  uint32_t step;  /* the steps of this map's answer by turn, from 1 */
  uint32_t flag;
  uint32_t event; /* as in en_dk_switch */
  uint32_t on;    /* 1 when it is set, 0 when it is taken back */
  uint32_t how;   /* EN_DK_FLAG_ */
  uint32_t after; /* EN_DK_AFTER_ */
  uint32_t ways, asks, ask, set, clear; /* as in en_dk_talk */
} en_dk_set;

/* `step` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_set)(void* context, const en_dk_set* step);

/* A step of a talk script that sets one of the flags a caller named, or clears it, with one of the flags that are asked on
 * the way there (DataPiler DP52). A step has a record for each flag asked, or one alone. */
enum { EN_DK_ASKS_MORE = 0x7fffffff };
typedef struct en_dk_talk {
  uint32_t talk;  /* the talk's number. A record with nothing else says that its script is there and could be read */
  uint32_t step;  /* the script's steps by turn, from 1 */
  uint32_t flag;
  uint32_t on;    /* 1 when it is set, 0 when it is cleared */
  uint32_t ways;  /* that lead to the step; 0 when there are more than are followed, or no flag is told */
  uint32_t asks;  /* how many flags are asked, each in a record of its own; EN_DK_ASKS_MORE: too many, and none is told */
  uint32_t ask;   /* one of them, the lowest number first; 0 when none is asked or told */
  uint32_t set;   /* on which of the ways it has to be set: bit n for the way n; with `ways` at 0, 1 when on every way */
  uint32_t clear; /* and on which clear; 0 in both: it is asked, and the step can be reached either way */
} en_dk_talk;

typedef struct en_dk_talk_count {
  uint32_t files;     /* in the map's binder */
  uint32_t talks;     /* talk scripts among them that could be read */
  uint32_t unread;    /* those that couldn't be */
  uint32_t why;       /* the first one's answer */
  uint32_t amiss;     /* talks that don't come to the counts they state: 0 speaks for the reading */
  uint32_t given;     /* records */
  uint32_t begun;     /* parts of a script that nothing in it calls */
  uint32_t states;    /* of all parts */
  uint32_t unreached; /* of them, those that nothing leads to */
  uint32_t calls;     /* of one part by another */
  uint32_t lost;      /* of them, those of a part that isn't there */
  uint32_t words;     /* what a call or a branch works out */
  uint32_t odd;       /* of them, those that don't come out */
  uint32_t sets;      /* steps that set or clear a flag, whichever, each time a part is gone through */
  uint32_t unsettled; /* of them, those whose flag isn't known */
  uint32_t elsewhere; /* steps of another kind that name one of the flags */
  uint32_t cut_short; /* talks that weren't gone through whole */
  uint32_t takers[24]; /* what they are: a bank, a kind and how often, eight times, the most often first. Bank 0 is what
                          asks the game something */
  uint32_t odd_at[16]; /* the bytes at which words that don't come out stop: a byte and how often, eight times */
  uint32_t head[27];  /* the first one's head that couldn't be read or came to other counts: sizes and counts alone */
  uint32_t differs[10]; /* talks of `amiss`, by what differs: numbers that every known talk has alike, the counts of bytes,
                           inner heads, parts, states, branches, calls, numbers and places of branches, and a branch to no
                           state */
  uint32_t came_to[6];  /* what the talk of `head` came to, when it could be read: parts, states, branches, calls, numbers
                           and places of branches */
} en_dk_talk_count;

/* `step` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_talk)(void* context, const en_dk_talk* step);

/* A flag of a talk that a caller named itself (DataPiler DP54). */
enum {
  EN_DK_TALK_SETS = 1,
  EN_DK_TALK_CLEARS = 2,
  EN_DK_TALK_ASKS = 3,
  EN_DK_TALK_COUNTS = 4 /* it asks for the number that begins at this flag, many flags read as its bits: a lead */
};
/* The flags of one talk: one more than DataPiler may tell of it, so that it sees when there are more. */
enum { EN_DK_TALKS_MOST = 10, EN_DK_TALK_FLAGS_MOST = 501 };
typedef struct en_dk_talk_flag {
  uint32_t talk; /* the talk's number. A record with nothing else says that its script is there and could be read */
  uint32_t turn; /* the talk's flags as the script comes to them, from 1 */
  uint32_t flag;
  uint32_t does; /* EN_DK_TALK_ */
} en_dk_talk_flag;

/* `flag` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_talk_flag)(void* context, const en_dk_talk_flag* flag);

enum { EN_DK_ROWS_MOST = 1024, EN_DK_BODIES_MOST = 8192 };

/* Room for the records of one call, for a caller whose own callback would be slow or would hold up its other threads. */
typedef struct en_dk_room {
  void* at;         /* `bytes` bytes, which may be 0 */
  uint64_t bytes;
  uint64_t used;    /* set it to 0 before the call; larger than `bytes` afterwards when it didn't hold them all */
  uint32_t record;  /* the size of one of the call's records */
  uint32_t zero;
} en_dk_room;

/* Something that was counted. `what` says what, `of` which of it, and `n` how many. No number of a line, a text, a script,
 * a recording or a character stands in one, nor any number of a question's answer above 100 (DataPiler DP57 to DP59). */
typedef struct en_dk_tally {
  uint32_t what;
  int32_t of[4];
  uint32_t n[6]; /* one that is larger than 32 bits is told as the largest that they hold */
} en_dk_tally;

/* `tally` is valid for this call alone. Answer 0 to go on, anything else to stop. */
typedef int32_t (*en_dk_take_tally)(void* context, const en_dk_tally* tally);

enum {
  /* en_dk_count_talks. A stir is one thing that happens where nothing did before: a question's answer changed. The flags
   * stand in one of seven ways (en/dk/talk_count.hpp): all clear, all set, every second set, one in eight, another one in
   * eight, seven in eight, and all clear with those among them that never change. */
  EN_DK_TALLY_TALKS = 1,    /* n: scripts, those that can't be read, scripts met once more, calls, calls of a part that isn't
                               there, maps that can't be read; of: the first refusal's EN_DK_ number */
  EN_DK_TALLY_CALL = 2,     /* of: bank, kind; n: scripts, calls, the fewest numbers that it takes, the most */
  EN_DK_TALLY_NUMBER = 3,   /* of: bank, kind, which of its numbers, from 1; n: different ones over each script, scripts with
                               one that isn't known, and of the known: rows of the talk sheet, texts, whole ones up to 100, and
                               numbers of a machine of the script that no call leads to, but for the first */
  EN_DK_TALLY_QUESTION = 4, /* of: the question; n: scripts, the fewest numbers that it is asked with, the most, scripts that
                               were asked it before a line */
  EN_DK_TALLY_COMPARED = 5, /* of: the question, a number up to 100 that its answer is held against, -2 for one with a
                               part behind the point, or -1 for any other;
                               n: scripts */
  EN_DK_TALLY_FIT = 6,      /* of: the call that offers an answer (its kind), the question; n: scripts, numbers that the
                               question's answer is held against, those of them that are an answer offered */
  EN_DK_TALLY_ROWS = 7,     /* n: rows, those that no call leads to, those of more than one script, rows that a call names, of
                               them those within another's run, scripts with a row that isn't known; of: numbers that a call
                               names and that are no row */
  EN_DK_TALLY_RUN = 8,      /* of: a run's rows, 11 for more than 10; n: runs */
  EN_DK_TALLY_OWNER = 9,    /* of: which of `people`, from 0; n: 0 no such script, 1 it names no row, 2 another's speaks a row of its
                               own, 3 only another of the same person's does, 4 its rows are its own */
  /* Wherever a stir is told of, 100 stands for what lies behind the first choice, with one run for each answer. */
  EN_DK_TALLY_ANSWER = 10,  /* of: the stir it follows, 0 for none, the turn, the question, the answer tried; n: runs that
                               stopped there, runs that say more then, runs that ask on, 1 when it was taken */
  EN_DK_TALLY_STIR = 11,    /* of: the question, the answer; n: scripts that ask it, scripts that say more then, lines more,
                               its turn among the stirs that were followed, 0 for none, scripts that then ask what
                               they didn't ask before */
  EN_DK_TALLY_HALT = 12,    /* of: the stir, the way of the flags, why (0 over, 1 asks again, 2 comes round, 3 waits, 4 asks
                               what isn't known, 5 a flag that isn't known, 6 does what isn't read, 7 odd, 8 too long, 9 a
                               choice), the question; with 6 what isn't read (1 to 10, or from 128 the byte that put
                               something not known into the words: en/dk/next_lines.hpp), with 7 the byte at which the
                               words stop, with 8 what there is too much of (1 steps, 2 lines, 3 machines out at once, 4
                               words worked out, 5 answers offered); n: scripts, those of them that said a line */
  EN_DK_TALLY_SAID = 13,    /* of: the stir, the way of the flags; n: scripts that say no line, 1, 2 to 5, more */
  EN_DK_TALLY_WORK = 14,    /* n: millions of bytes worked out, 1 when the search was cut short */
  EN_DK_TALLY_SETTLED = 15, /* of: a question, the answer that it has where nothing happens; n: scripts that ask it then, 1 when
                               it is another one than it had alone */
  EN_DK_TALLY_STAYS = 16,   /* What is asked where scripts stay: those that wait or come round and never came to the talk's
                               key where nothing happens, or say no line after a stir; of: the stir, 0 in the machine called last
                               and 1 in one that waits for another, or 2 on the way from the talk's key back to it where no line
                               is said, the question, a number up to 100 that its answer is held
                               against, -1 and -2 as in EN_DK_TALLY_COMPARED, or -3 for one that isn't known, for none and for
                               a flag; n: scripts where it is to be the same, another, above or at least, below or at most, or
                               is held against nothing */
  EN_DK_TALLY_DONE = 17,    /* A kind of call that is done on the way from the talk's key back to it, where no line is said; of:
                               bank, kind, which is 0 for calls of a machine; n: scripts */
  EN_DK_TALLY_SOUGHT = 18,  /* What came of looking for the flags and answers with which those scripts say a line; of: what, and
                               0: nothing; n: scripts, runs, scripts given up before all was tried
                               1: 1 the key pressed later, 2 asked for again without an end; n: scripts that say a line then
                               2: how many answers were changed, 3 for more, 4 where one is how somebody fares (gone off, dead,
                                  struck, their health, why a talk is broken off): LIKELY no line of the talk; n: scripts that say a
                                  line with that, 1, 2 to 5, more
                               3: how many flags were, 8 for more; n: scripts
                               4: a question, its answer then, -1 for one that isn't 0 to 100; n: scripts, those where no other was
                               5: why the run ends behind the line, the question, as in EN_DK_TALLY_HALT; n: scripts */
  EN_DK_TALLY_NEAR = 19,    /* Of those that nothing brings to a line, the place nearest to one that they come to, on a map of all
                               ways through the script where only what can't be for somebody near and well is shut; of: what, for
                               the flags as they stand, and 10 more for the nearest of all runs with other flags and answers, and
                               0: the steps left, 9 for more, 10 where no way leads to a line; 0; what is shut on the map, 0 also
                                  what flags rule out that never change, 1 how somebody fares alone, 2 words that never come out, 3
                                  nothing; n: scripts
                               1: a question that a branch asks which leads nearer, -1 for how the machine called stands, -2 for
                                  none; how it is held, 0 the same, 1 another, 2 above or at least, 3 below or at most, 4 against
                                  nothing; a number up to 100 that it is held against, and -1 to -3 as in EN_DK_TALLY_STAYS; n:
                                  scripts, those where the branch held, didn't, and wasn't looked at
                               2: likewise of the branch taken there instead, 3: or by a machine that had called this one
                               4: 1 its machine came back there, 2 it was there to the end; n: scripts
                               5: what the machine called there had come back with when a branch of 1 was looked at, up to 100,
                                  -1 for another, -3 for none or one that isn't known, -4 while it was at it; n: scripts
                               6: the bank of a call that is done there; 0; its kind, 0 for calls of a machine; n: scripts */

  /* en_dk_count_voices */
  EN_DK_TALLY_BANKS = 20,       /* n: banks, those that can't be read, those cut short, sounds that no recording holds;
                                   of: the first refusal's EN_DK_ number */
  EN_DK_TALLY_BANK_FOLDER = 21, /* of: which folder; n: banks */
  EN_DK_TALLY_VERSION = 22,     /* of: a version; n: banks, entries, events, sounds, entries too short, actions that play what
                                   is in another bank */
  EN_DK_TALLY_ARCHIVE = 23,     /* of: which archive; n: banks, recordings in files of their own */
  EN_DK_TALLY_RECORDINGS = 24,  /* n: recordings, whole in a bank, begun in one, in a file, nowhere, without a head that
                                   reads; of: the first of these's EN_DK_ number */
  EN_DK_TALLY_FILE_PLACE = 25,  /* of: which place; n: recordings */
  EN_DK_TALLY_FORM = 26,        /* of: packing, channels, rate; n: recordings */
  EN_DK_TALLY_LENGTH = 27,      /* of: 0 under 3 s, 1 to 5, 2 to 15, 3 to 30, 4 longer, 5 not told; n: recordings */
  EN_DK_TALLY_READ = 28,        /* n: recordings gone through whole, those that read to the very end, of them those without a
                                   packet, and of all recordings those with a head of another form; of: the first refusal */
  EN_DK_TALLY_WAY = 29,         /* of: a row's first voice or its second; n: rows with one, an event, a sound, a recording, a
                                   head that reads, and rows whose two voices are the same */
  EN_DK_TALLY_ENOUGH = 30,      /* of: a person's number, in the order of their first talk; n: 0 speaks no row, 1 has no recording of 5 to 15 s, 2 one to four,
                                   3 five or more */
  /* The sounds that nobody hears (DataPiler DP65), and those packed so thinly that they might be such. n, of each: sounds,
   * banks with an event that plays one, rows of the talk sheet with a voice that does. */
  EN_DK_TALLY_MADE = 31,        /* sounds that are made as they play; of: the number of what makes them (LIKELY 101 for
                                   silence), how many bytes it is told, 1 when these stand in an entry of their own, how long
                                   it lasts as EN_DK_TALLY_LENGTH */
  EN_DK_TALLY_PACKED = 32,      /* Vorbis recordings; of: bytes a second (0 up to 250, 1 to 500, 2 to 1,000, 3 to 2,000, 4 to 4,000, 5
                                   more), the largest packet (0 up to 4 bytes, 1 to 32, 2 to 128, 3 to 512, 4 more), the length as
                                   EN_DK_TALLY_LENGTH */
  EN_DK_TALLY_SILENT = 33,      /* made as silence, or with no packet above 4 bytes; of: 0 any length, 1 of 3 s or more, 2 of 5, 3 of
                                   15, 4 of 30; n[3]: people asked after with one in a bank that has a voice of theirs, n[4]: of
                                   the banks, those that go by no number, LIKELY always there */
  EN_DK_TALLY_LEARNT = 34,      /* n: of the rows' voices with more than nine digits, those whose event is found by a beginning that the
                                   banks show; EN_DK_TALLY_WAY and _ENOUGH are without these */

  /* en_dk_count_models */
  EN_DK_TALLY_MODELS = 40, /* n: characters with a model's binder, opened, of them unread, without a model, with several, sets
                              of triangles for afar or for a blur */
  EN_DK_TALLY_SHAPE = 41,  /* n: corners, triangles, the most corners of one, the most triangles, the largest binder's KiB */
  EN_DK_TALLY_SIZE = 42,   /* of: 0 up to 10,000 triangles, 1 to 50,000, 2 to 200,000, 3 to a million, 4 more; n: models */
  EN_DK_TALLY_FAULT = 43,  /* of: 0 a character's, 1 a piece's, then the EN_DK_ number; n: how many */
  EN_DK_TALLY_PIECES = 44, /* n: pieces, the most of one, broken, with joints for each corner, on one joint, neither */
  EN_DK_TALLY_JOINTS = 45, /* n: of the pieces on one joint: it is there, there is none, it isn't there, it lies elsewhere
                              than the model; joints, the most of one */

  /* en_dk_count_speakers. A voice is a number, each counted once, and it has a recording when there is one whose length can
   * be told. */
  EN_DK_TALLY_SPOKEN = 50,  /* of: a table of the talk texts; n: numbers, with a text, with a voice of that number, of them
                               with a recording, of these without a text */
  EN_DK_TALLY_SHEET = 51,   /* n: voices of the talk sheet, with an event, with a recording, of these found by the texts */
  EN_DK_TALLY_SPEAKERS = 52, /* n: speakers, their recordings, of them longer than 3 s and shorter than 10, those left out,
                               voices that the sheet doesn't have, speakers with a body on a map */
  EN_DK_TALLY_BODIES = 53,  /* n: different pairs of a talk and a character on the maps, those of a speaker, maps, unread */
  EN_DK_TALLY_ALIKE = 54,   /* of: a person's number, as EN_DK_TALLY_ENOUGH; n: voices with a recording that their rows have, those
                               that begin as one of their talks does, that share a digit more, different beginnings, speakers
                               that their talks lead to, these's recordings longer than 3 s and shorter than 10 */
  /* Whether the scripts tell whose a line is without the talk sheet: a row that a script names, and those that follow it up to
   * the next that any names, have LIKELY the voice of ten times their number. Only when people were asked after. */
  EN_DK_TALLY_TOLD = 48,    /* n: voices with a recording that no talk says so, that one does, that several do; pairs of a talk
                               and such a voice that the talk sheet has too, that the numbers alone have, and the sheet alone */
  EN_DK_TALLY_THEIRS = 49,  /* of: as EN_DK_TALLY_ALIKE; n: voices with a recording that one of their talks says so, that the
                               sheet gives them too, that a talk not theirs says as well, different beginnings, those that
                               begin as one of their talks does */
  EN_DK_TALLY_TOOK = 55,    /* n: milliseconds for the banks, the texts, the recordings' heads, the maps, the names */
  /* Why numbers have no voice. A set is a table of the talk texts, whose numbers with a text count, or 0 for the talk sheet's
   * voices; an event counts when it plays a recording. */
  EN_DK_TALLY_DIGITS = 56,  /* of: a set, how many digits a number has, the first of them; n: numbers with an event, without */
  EN_DK_TALLY_HELD = 57,    /* of: an archive; n: banks, events, of them those that a number of a set leads to, banks whose own
                               number is the first three digits of a number with an event, and of one without */
  EN_DK_TALLY_STANDS = 58,  /* of: how a row's number stands to its first voice's: 0 the same, 1 a tenth, 2 all its digits but
                               the last, 3 but the last of each, 4 the same three to begin with, 5 none of these; n: rows
                               whose voice has an event, others */
  EN_DK_TALLY_NAMED = 59,   /* of: 1, a set, what was taken off the events' hashes (en/dk/voice_name_count.hpp); n: numbers without an event, how many
                               agree upon one beginning, upon the next, which of our guesses that is, 0 for none
                               of: 2, a set, a letter behind "Play_"; n: numbers tried, how many have an event with one and the
                               same ending, with the next, the ending's length
                               of: 3, how many digits; n: beginnings of three digits, numbers with them that have an event as
                               "Play_v", how many chance would have, beginnings with far more, the numbers of these
                               of: 4, how many digits; n: the last again, and of these, how many share all but the last digit
                               with a number that has no event, but the last two, but the last three, and the last six */

  /* en_dk_count_colours: whether the pieces of the characters' models get to a picture with their colours, and what it is
   * (en/dk/colour_count.hpp). Pieces are counted with their triangles. */
  EN_DK_TALLY_BINDERS = 70,   /* of: which of the materials' binders, its EN_DK_ number; n: files, KiB */
  EN_DK_TALLY_MATERIALS = 71, /* n: files, unread, with a name that another has too, without a picture of colours, with more
                                 than one by its kind */
  EN_DK_TALLY_PICTURES = 72,  /* n: pictures that these files name, with a path, of colours by their kind, by their name, by
                                 both */
  EN_DK_TALLY_WEARERS = 73,   /* n: characters with a model's binder, opened, of them unread, without a model, pieces, broken */
  EN_DK_TALLY_WORN = 74,      /* n: materials in the models, broken, pictures that the models name themselves, with a path;
                                 pieces whose material has one picture by its kind and another by its name; KiB of the most
                                 packs that one model needed */
  EN_DK_TALLY_REFUSED = 75,   /* of: 0 a material's file, 1 a character's, then the EN_DK_ number; n: how many */
  EN_DK_TALLY_SPOTS = 76,     /* of: the form a corner's spot is stored in, 0 for none, 1 when it lies apart from the
                                 position, how many a corner has; n: pieces, triangles */
  EN_DK_TALLY_REACH = 77,     /* of: 0 up to half a picture, 1 to one, 2 to two, 3 to four, 4 to eight, 5 more; n: pieces
                                 whose spots go so far from nought, and pieces whose spots span so much */
  EN_DK_TALLY_ENDS = 78,      /* of: how far a piece gets: 0 to its colours, 1 it has no material, 2 no such file, 3 the file
                                 is broken, 4 no picture of colours, 5 one without a path, 6 no pack has it, 7 a pack is
                                 broken, 8 the picture can't be unpacked, 9 no spots; n: pieces, triangles, characters */
  EN_DK_TALLY_LAYERS = 79,    /* of: how many pictures of colours by their kind its material has, 3 for more; n: pieces,
                                 triangles */
  EN_DK_TALLY_HOMES = 80,     /* of: whose picture it is by its path: 0 a character's, 1 the bodies', 2 an asset's, 3 a map's,
                                 4 not told; and where it lies: 0 nowhere, 1 beside the model, 2 the own pack in high
                                 quality, 3 in low, 4 another character's, 5 in low, 6 the bodies', 7 an asset's, 8 one
                                 piece of clothing's; n: pieces, triangles */
  EN_DK_TALLY_COLOURS = 81,   /* of: EN_DK_ format, width, height, levels; n: pictures of colours */
  EN_DK_TALLY_CLEAR = 82,     /* of: format; how much of it is more than half clear: 0 nothing, 1 up to a tenth, 2 up to half,
                                 3 more, 4 it can't be unpacked; n: pictures */
  EN_DK_TALLY_TIMES = 83      /* n: milliseconds for the materials, for the characters */
};

/* A row of the talk sheet with its two voices, 0 or less for none. */
typedef struct en_dk_line {
  int32_t row, voices[2];
} en_dk_line;
/* One of a person's talks. */
typedef struct en_dk_person_talk {
  uint32_t person, talk; /* by the caller's own number, and the talk's */
} en_dk_person_talk;

enum { EN_DK_LINES_MOST = 65536, EN_DK_PEOPLE_MOST = 1024, EN_DK_CHARACTERS_MOST = 200 };
typedef struct en_dk_count_ask {
  const uint32_t* maps;           /* with talk scripts, as en_dk_there tells */
  const en_dk_line* lines;        /* the lowest row first, each once */
  const int32_t* texts;           /* the numbers of the texts that a talk's answers may have, likewise */
  const en_dk_person_talk* people;
  uint32_t map_count;    /* 1 to EN_DK_MAPS_MOST */
  uint32_t line_count;   /* 1 to EN_DK_LINES_MOST */
  uint32_t text_count;   /* up to EN_DK_LINES_MOST; `texts` may be NULL with 0 */
  uint32_t people_count; /* up to EN_DK_PEOPLE_MOST; `people` likewise */
} en_dk_count_ask;

/* A kind of step in the talk scripts, by its bank and its number there. */
typedef struct en_dk_step_kind {
  int32_t bank, kind;
} en_dk_step_kind;

/* A step of a kind that the caller named (DataPiler DP60), alike in every script that `scripts` counts. Which kinds of
 * question were asked last before it: a flag's is 15. */
enum { EN_DK_STEP_KINDS_MOST = 10, EN_DK_STEP_NUMBERS = 4, EN_DK_STEP_ASKS = 8 };
typedef struct en_dk_named_step {
  int32_t bank, kind;
  uint32_t mine;      /* 1: `person` is whose script it is; 0: it is none of the people's */
  uint32_t person;    /* by the caller's own number */
  uint32_t takes;     /* how many numbers it is given */
  uint32_t known;     /* of the first four a bit each: it stands in `numbers`, where 0 stands else */
  uint32_t held;      /* likewise: it is a row of the talk sheet or a text's number, and isn't told */
  int32_t numbers[EN_DK_STEP_NUMBERS];
  uint32_t own;       /* of `asks`, how many the step asks itself, as it is done only when they hold; they come first */
  uint32_t ask_count; /* all there are, and so perhaps more than stand in `asks` */
  int32_t asks[EN_DK_STEP_ASKS];
  uint32_t scripts, times; /* that have it, and how often in all of them */
} en_dk_named_step;

typedef struct en_dk_named_count {
  uint32_t scripts; /* that could be read */
  uint32_t with;    /* of them, those with such a step */
  uint32_t unread;  /* scripts, and maps' files of them, that can't be read */
  uint32_t cut_short;
} en_dk_named_count;

typedef int32_t (*en_dk_take_named_step)(void* context, const en_dk_named_step* step);

/* What is asked last on the ways to a step, in full (DataPiler DP61). */
enum { EN_DK_WAY_QUESTIONS_MOST = 3, EN_DK_WAY_ASKS = 24, EN_DK_WAY_FLAGS = 8 };
typedef struct en_dk_ways_ask {
  const en_dk_step_kind* kinds;  /* the steps to tell in the people's scripts */
  const en_dk_step_kind* behind; /* the steps to tell in every script where they come right behind one of `questions` */
  const int32_t* questions;      /* by their kind, and never a flag's, 15 */
  uint32_t kind_count;     /* up to EN_DK_STEP_KINDS_MOST; `kinds` may be NULL with 0 */
  uint32_t behind_count;   /* likewise */
  uint32_t question_count; /* up to EN_DK_WAY_QUESTIONS_MOST, likewise; one of the kinds or questions at least */
} en_dk_ways_ask;

enum {
  EN_DK_WAY_TAKEN = 1, /* the change of state that leads to the step asks it, and so it holds; but see `either` */
  EN_DK_WAY_BEFORE,    /* an earlier change of the same state does, and that wasn't taken */
  EN_DK_WAY_STEP       /* the step itself, which is done only when it holds */
};
enum {
  EN_DK_HOW_OTHERWISE = 0, /* reckoned with, or held against something that isn't a number */
  EN_DK_HOW_SAME,
  EN_DK_HOW_NOT_SAME,
  EN_DK_HOW_ABOVE,
  EN_DK_HOW_AT_LEAST,
  EN_DK_HOW_BELOW,
  EN_DK_HOW_AT_MOST,
  EN_DK_HOW_TOO_MANY /* more than EN_DK_WAY_FLAGS flags are asked: this stands for them all, and `with` counts them */
};
enum {
  EN_DK_WITH_NOT_KNOWN = 0,
  EN_DK_WITH_WHOLE,
  EN_DK_WITH_THOUSANDTHS, /* it has a part behind the point, and `with` is a thousand times as large */
  EN_DK_WITH_HELD_BACK    /* it is a row of the talk sheet or a text's number other than 0 and 1, and isn't told */
};
typedef struct en_dk_way_ask {
  uint32_t part;     /* EN_DK_WAY_ */
  int32_t question;  /* its kind */
  uint32_t flag;     /* of question 15, where its number is known; else 0 */
  uint32_t how;      /* EN_DK_HOW_ */
  uint32_t number;   /* EN_DK_WITH_ */
  int32_t with;
  uint32_t either;   /* 1: the words have an "or", and another that stands with this may hold instead */
} en_dk_way_ask;
typedef struct en_dk_talk_way {
  int32_t bank, kind; /* 0 and 0: a named question is asked, and none of the steps comes right behind it */
  uint32_t mine, person, takes, known, held; /* as in en_dk_named_step, and `numbers` too */
  int32_t numbers[EN_DK_STEP_NUMBERS];
  uint32_t said;      /* 1: a line is spoken between these questions and the step */
  uint32_t ask_count; /* how many stand in `asks`, in the order they are asked */
  uint32_t left_out;  /* how many more there are */
  uint32_t scripts, times;
  en_dk_way_ask asks[EN_DK_WAY_ASKS];
} en_dk_talk_way;

typedef struct en_dk_way_count {
  uint32_t scripts, with, unread, cut_short; /* as in en_dk_named_count */
  uint32_t others; /* steps of `kinds` in scripts that are none of the people's: they aren't told */
  uint32_t ways;   /* all there are, also those behind one at which the caller stopped */
} en_dk_way_count;

typedef int32_t (*en_dk_take_talk_way)(void* context, const en_dk_talk_way* way);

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
/* An open game once more, for another thread to use at the same time. It shares the archives, their keys and what was
 * opened of their indexes, so it is quick. On EN_DK_OK it is `*again`, to be closed with en_dk_close like the first; the
 * two may be closed in any order. EN_DK_NO_OODLE when `game` has the player's library and this one can't have it. It is
 * a call on `game`, which no other thread uses meanwhile. */
EN_DK_API int32_t en_dk_open_again(en_dk_game* game, en_dk_game** again);
/* A callback of the library's own, for every call but en_dk_text that hands records over, with an en_dk_room as the
 * context: it copies each record to the room's end, and goes on counting when the room is full. */
EN_DK_API int32_t en_dk_keep(void* room, const void* record);
/* NULL does nothing. */
EN_DK_API void en_dk_close(en_dk_game* game);

/* Hands over every number of every table of one of the text binders, table by table and the lowest number first.
 * `language` is the game's own five small letters for one, "engus" for English. `count` may be NULL; it is filled in
 * whatever the answer. */
EN_DK_API int32_t en_dk_text(en_dk_game* game, const char* language, uint32_t binder, uint32_t layer,
                             en_dk_take_text take, void* context, en_dk_text_count* count);

/* Which of the maps `maps` have a placement file (EN_DK_PLACEMENTS), an event script (EN_DK_SCRIPTS) or talk scripts
 * (EN_DK_TALKS): `there[i]` is 1
 * when maps[i] has one, or when an archive could not be asked, and 0 when there is none. For a caller that tries thousands
 * of numbers: those with a 1 are then read by a call of their own, which says what is wrong with one that can't be.
 * `map_count` is at most EN_DK_MAPS_MOST, and a map is as in en_dk_places, or for event scripts as in en_dk_fights. */
EN_DK_API int32_t en_dk_there(en_dk_game* game, uint32_t what, const uint32_t* maps, uint32_t map_count, uint8_t* there);

/* Hands over what stands in one map, in the file's order. `map` is the map's four numbers written as one, 60433900 for
 * m60_43_39_00. `types` asks for the kinds wanted: bit n for type n, so 1 << 2 for characters; a type above 31 is never
 * handed over. A map there is none of answers EN_DK_NOT_FOUND, and that takes about a millisecond. `count` as above.
 *
 * This reader was checked against files of the versions 73 and 74. One of another version is read like them when the
 * file itself bears the form out: read to its end, with models_amiss, parts_amiss and strange at 0. If not, the answer
 * is EN_DK_UNSUPPORTED, with the version in the count, and what could be read is handed over all the same: for finding
 * out whether it is right, and for nothing else. */
EN_DK_API int32_t en_dk_places(en_dk_game* game, uint32_t map, uint32_t types, en_dk_take_place take, void* context,
                               en_dk_place_count* count);

/* Hands over every place of every map sheet, sheet by sheet and in the file's order. `count` as above. */
EN_DK_API int32_t en_dk_masks(en_dk_game* game, en_dk_take_mask take, void* context, en_dk_mask_count* count);

/* One tile's picture, `shrink` times smaller each way (1, 2, 4 or 8): written to `pixels`, which has room for `room`
 * bytes, as red, green, blue and alpha, a byte each, row by row from the top. `picture` is filled in as soon as the
 * size is known. With too little room nothing is written, and the answer is EN_DK_TOO_LARGE; `pixels` may be NULL when
 * `room` is 0. A tile there is none of answers EN_DK_NOT_FOUND. The game reads the list of its tiles at the first call,
 * and keeps it. `what` is one of EN_DK_TILE_; where the map ends is known for the sheets and levels the game draws, and
 * EN_DK_TILE_MAP answers EN_DK_UNSUPPORTED for any other. */
EN_DK_API int32_t en_dk_tile(en_dk_game* game, uint32_t sheet, uint32_t level, uint32_t column, uint32_t row,
                             uint32_t pieces, uint32_t what, uint32_t shrink, uint8_t* pixels, uint32_t room,
                             en_dk_picture* picture);

/* How high the ground lies under a sheet of the map: whole decimetres, row by row from the north and each row from the
 * west. The samples of level 0 lie 4 m apart, those of level 1 and 2 twice and four times as far. Where nothing was read
 * the ground round it leads over evenly; without any at all every sample is EN_DK_HEIGHT_NO_GROUND. `whose`, when it is
 * not NULL, takes a byte for each sample, one of EN_DK_GROUND_: whose ground was read at its place.
 * The sheets 0 and 10 have the ground of their open world. `puts` adds `put_count` maps
 * outside it, whose floors, as en_dk_cave_floor finds them, show where they are the highest; it may be NULL when there
 * are none. Sheet 1, the underground's, has no ground but theirs, and without any the answer is EN_DK_UNSUPPORTED.
 * `floors`, when it is not NULL, takes what came of each of them: one that could not be read has no maps in its pieces,
 * the reason in their `why`, and the others are there all the same.
 * `room` is what `samples` holds, in bytes: with too little nothing is read, and the answer is EN_DK_TOO_LARGE with the
 * size and the sheet's place in `land`. `tiles`, when it is not NULL, takes the counts of every tile, 41 by 41 of them,
 * row by row from the north. A sheet's whole ground is read each time: some seconds. */
EN_DK_API int32_t en_dk_heights(en_dk_game* game, uint32_t sheet, uint32_t level, const en_dk_put* puts,
                                uint32_t put_count, int16_t* samples, uint32_t room, uint8_t* whose,
                                en_dk_tile_ground* tiles, en_dk_cave* floors, en_dk_land* land);

/* The floor of one map under the ground, by its four numbers written as one: of every cell the topmost floor that can be
 * reached on foot from where the map's characters stand. `room` is how many `cells` holds; with too little nothing is
 * written, and the answer is EN_DK_TOO_LARGE with their number in `cave`. */
EN_DK_API int32_t en_dk_cave_floor(en_dk_game* game, uint32_t map, en_dk_cell* cells, uint32_t room, en_dk_cave* cave);

/* Hands over the great fights' numbers of one map's event script, each once: `map` is its four numbers written as one, or
 * EN_DK_NO_MAP for the script that belongs to none. A map without a script answers EN_DK_NOT_FOUND. Which steps set a
 * flag is a lead, so any that looks like one is handed over with its kind: they are borne out when the flags of most
 * falls hold the character's own number, and a caller drops the kinds that never do. The events that every map shares
 * are read at the first call and kept. `count` as above. */
EN_DK_API int32_t en_dk_fights(en_dk_game* game, uint32_t map, en_dk_take_fight take, void* context,
                               en_dk_fight_count* count);

/* Hands over every place in one map's event script that sets one of the flags `wanted` or takes it back, each once, and
 * nothing of any other flag but the two ends of a range that holds one of them. `wanted_count` is 1 to EN_DK_FLAGS_MOST.
 * `map`, the answers and `count` as in en_dk_fights. A place's kind is a lead: those of a single flag are borne out as
 * en_dk_fights says, and those of a range when odd_ranges is 0 over all the scripts. Not seen: a flag that the game's
 * program itself sets, one that a character's talk script sets, and one that is changed as a bit of a counter. */
EN_DK_API int32_t en_dk_flags(en_dk_game* game, uint32_t map, const uint32_t* wanted, uint32_t wanted_count,
                              en_dk_take_flag take, void* context, en_dk_flag_count* count);

/* Hands over the bodies that one map holds for the characters whose rows are in `rows`, in the file's order, and nothing
 * of any other body. `row_count` is 1 to EN_DK_ROWS_MOST. `map`, the answers and `count` as in en_dk_places, but nothing
 * is handed over of a file whose form this reader doesn't know. That a body's groups stand where they are read is a lead:
 * it is borne out when scripts name such numbers, and cramped is 0. */
EN_DK_API int32_t en_dk_bodies(en_dk_game* game, uint32_t map, const int32_t* rows, uint32_t row_count,
                               en_dk_take_body take, void* context, en_dk_body_count* count);

/* Hands over every step in one map's event script that switches one of the bodies or groups `wanted` on or off, each once,
 * with the flags that the event asks before it, and nothing of any other body and nothing else that it asks.
 * `wanted_count` is 1 to EN_DK_BODIES_MOST. `map`, the answers and `count` as in en_dk_fights. How such steps, and those
 * that ask, wait and jump, are laid out is a lead: it is borne out when lost_jumps, unreached and passed_over are next to
 * nothing over all the scripts. Not seen: a body that the game's program itself or a character's talk script switches. */
EN_DK_API int32_t en_dk_switches(en_dk_game* game, uint32_t map, const uint32_t* wanted, uint32_t wanted_count,
                                 en_dk_take_switch take, void* context, en_dk_switch_count* count);

/* Hands over, for each of the movements `wanted` in that order, what the body of the character `character` has of it, and
 * nothing of any other movement: only how many there are. `wanted_count` is 1 to EN_DK_MOVEMENTS_MOST, `character` below
 * 10,000. EN_DK_NOT_FOUND when none of the character's binders is there. Where they lie, how a movement is named, how a
 * table is laid out and where a file says how long it lasts are leads: they are borne out when agree is next to files,
 * when unread, tables_amiss and silent are next to nothing, and when no entry is EN_DK_ENTRY_UNCLEAR. A body whose binders
 * can't all be read, or whose tables can't, may have more than is told. */
EN_DK_API int32_t en_dk_movements(en_dk_game* game, uint32_t character, const uint32_t* wanted, uint32_t wanted_count,
                                  en_dk_take_movement take, void* context, en_dk_movement_count* count);

/* Hands over what the body of the character `character` does as a whole in each of the movements `wanted`, in that order,
 * and then in every other of its movements that turns it on the spot, by their numbers. `wanted_count` is 0 to
 * EN_DK_MOVEMENTS_MOST, `character` and EN_DK_NOT_FOUND as in en_dk_movements. How a movement's file is laid out and where
 * the way stands in it are leads: they are borne out when agree is next to read, and other and unclear next to nothing.
 * Only a movement's own file is read: one that takes another's is told by en_dk_movements. */
EN_DK_API int32_t en_dk_turnings(en_dk_game* game, uint32_t character, const uint32_t* wanted, uint32_t wanted_count,
                                 en_dk_take_turning take, void* context, en_dk_turning_count* count);

/* Hands over every step in one map's event script that has one of the bodies or groups `wanted` play a movement or turn to
 * another, each once, and nothing of any other body. A step of another kind is handed over when it holds one of them and
 * one of `movements`: so that a wrong lead about the two kinds is seen. `wanted_count` is 1 to EN_DK_BODIES_MOST,
 * `movement_count` 1 to EN_DK_MOVEMENTS_MOST. `map`, the answers and `count` as in en_dk_fights. Not seen: what the game's
 * program itself or a character's talk script has a body play. */
EN_DK_API int32_t en_dk_plays(en_dk_game* game, uint32_t map, const uint32_t* wanted, uint32_t wanted_count,
                              const uint32_t* movements, uint32_t movement_count, en_dk_take_play take, void* context,
                              en_dk_play_count* count);

/* Hands over every step in one map's event script that sets one of the flags `wanted` or takes it back, each once, with
 * the flags that the event asks before it: those of `wanted`, and besides them EN_DK_ASKS_MOST others at most, else none.
 * `wanted_count` is 1 to EN_DK_FLAGS_MOST. `map`, the answers and `count` as in en_dk_switches, and what each half rests on
 * and doesn't see as in en_dk_flags and en_dk_switches. */
EN_DK_API int32_t en_dk_sets(en_dk_game* game, uint32_t map, const uint32_t* wanted, uint32_t wanted_count,
                             en_dk_take_set take, void* context, en_dk_switch_count* count);

/* Hands over every step in one map's talk scripts that sets one of the flags `wanted` or clears it, each once, with the
 * flags that are asked on the way there, and nothing else of a talk. Every talk that could be read is told by its number
 * first. `wanted_count` is 1 to EN_DK_FLAGS_MOST. More than EN_DK_ASKS_MOST flags asked are none told; with `besides` at 1
 * those of `wanted` don't count. `map`, the answers and `count` as in en_dk_places; most maps have no talks. How a talk is
 * laid out, and what its words and calls mean, is a lead: it is borne out when amiss, unreached, lost and odd are next to
 * nothing over all the talks. The way to a step is that of the first arrival, as a talk goes round in circles. Not seen: a
 * flag that is changed as a bit of a counter, and what a talk asks that isn't a flag. */
EN_DK_API int32_t en_dk_talks(en_dk_game* game, uint32_t map, const uint32_t* wanted, uint32_t wanted_count,
                              uint32_t besides, en_dk_take_talk take, void* context, en_dk_talk_count* count);

/* Hands over every flag that the talks `wanted` of one map set, clear or ask, each once for each of these, in the order of
 * the script and without what is asked on the way. Every talk that could be read is told by its number first, of the others
 * nothing else. `wanted_count` is 1 to EN_DK_TALKS_MOST. More than EN_DK_TALK_FLAGS_MOST flags of a talk count as
 * cut_short. `map`, the answers and `count` as in en_dk_talks; of `count`, what is gone through is that of the talks
 * `wanted`. */
EN_DK_API int32_t en_dk_talk_flags(en_dk_game* game, uint32_t map, const uint32_t* wanted, uint32_t wanted_count,
                                   en_dk_take_talk_flag take, void* context, en_dk_talk_count* count);

/* Counts the forms of one kind's images, the most frequent first: of `most` packs, 1 to EN_DK_PACKS_MOST, spread evenly over
 * all there are. Nothing is told of a pack or an image itself: no number, no name, no pixel. Where a kind's packs lie is a
 * lead, and packs none answers EN_DK_NOT_FOUND. A pack is unpacked whole: some seconds in all. */
EN_DK_API int32_t en_dk_forms(en_dk_game* game, uint32_t kind, uint32_t most, en_dk_take_form take, void* context,
                              en_dk_form_count* count);

/* Counts what the talk scripts of the maps are made of: their calls and questions, whose rows of the talk sheet are whose,
 * and how far a run gets that follows a script to its next lines. EN_DK_NOT_FOUND when none of the maps has a script that
 * can be read. LIKELY some seconds, at most a minute. What the numbers of the calls mean is a lead, which these counts
 * are to bear out (0013 §20.9). */
EN_DK_API int32_t en_dk_count_talks(en_dk_game* game, const en_dk_count_ask* ask, en_dk_take_tally take, void* context);

/* Hands over the steps of a few kinds in the maps' talk scripts: whose script each is in, the numbers it is given and
 * which kinds of question were asked before it, each once, in the order of the kinds and the people's first. Of `ask` the
 * lines and the texts are there to hold back their numbers. EN_DK_WRONG_CALL for a kind that speaks a line, offers an
 * answer or sets a flag, as far as the leads of en_dk_count_talks know; else as there. `count` may be NULL. */
EN_DK_API int32_t en_dk_named_steps(en_dk_game* game, const en_dk_count_ask* ask, const en_dk_step_kind* kinds,
                                    uint32_t kind_count, en_dk_take_named_step take, void* context,
                                    en_dk_named_count* count);

/* Hands over the ways to the steps of a few kinds: what each way asks last before it, what the answers are held against,
 * the flags among them, and whether a line is spoken in between. The steps of `kinds` in the people's scripts alone; for
 * `questions` in every script the steps of `behind` that come right behind one, or that none does. The people's come
 * first. EN_DK_WRONG_CALL as for en_dk_named_steps, and for a flag's question; else as there. `count` may be NULL. */
EN_DK_API int32_t en_dk_talk_ways(en_dk_game* game, const en_dk_count_ask* ask, const en_dk_ways_ask* ways,
                                  en_dk_take_talk_way take, void* context, en_dk_way_count* count);

/* Counts the voices' recordings: the banks, the packings, the lengths, how many can be read to the end, how many rows lead
 * to one, and whether each person has enough of them. Nothing is decoded, and there is no sound. It opens every bank and the head of every recording, LIKELY ten
 * thousand, so it takes up to some minutes. EN_DK_NOT_FOUND when there is no bank. */
EN_DK_API int32_t en_dk_count_voices(en_dk_game* game, const en_dk_count_ask* ask, en_dk_take_tally take, void* context);

/* Counts whether everybody's voices are found by the talk texts' numbers alone, whether a speaker's begin as their talks do,
 * and how long that takes. No text is read, and nothing is decoded. EN_DK_NOT_FOUND when there is no bank, no talk text or,
 * with people named, no talk script. */
EN_DK_API int32_t en_dk_count_speakers(en_dk_game* game, const en_dk_count_ask* ask, en_dk_take_tally take, void* context);

/* Counts over the models of `most` characters, 1 to EN_DK_CHARACTERS_MOST, spread evenly over all that there are: pieces,
 * corners, triangles, joints and faults. EN_DK_NOT_FOUND when there is none. */
EN_DK_API int32_t en_dk_count_models(en_dk_game* game, uint32_t most, en_dk_take_tally take, void* context);

/* Counts whether the pieces of the same characters' models get to a picture with their colours, by the material that each
 * names, and in which forms those pictures are. EN_DK_NOT_FOUND when there is no model. */
EN_DK_API int32_t en_dk_count_colours(en_dk_game* game, uint32_t most, en_dk_take_tally take, void* context);

#ifdef __cplusplus
}
#endif

#endif /* ELDENNET_DEVKIT_H */
