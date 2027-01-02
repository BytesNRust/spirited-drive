/* A mod's card (dep59 n4): mod.ini at the root of its zip and of its folder. Lines `key=value` (spaces round both trimmed, CR LF or LF),
 * blank lines and lines starting with '#'. Keys: id (required; a-z, 0-9 and '-', not first; up to MOD_INI_ID_MAX; the folder's name, so
 * "legacy" is kept for the loose files moved there, and no name Windows keeps for a device: con, prn, aux, nul, com0-9, lpt0-9), name and version (required), author and description, licence (printable ASCII, up to 32: the mod's licence, mod_ini_licence), format (a whole number, 1 when not given: the zip's format,
 * docs/modding/mod-format.md; a card of a newer one than this game reads is refused); a key the game does not know is
 * left for a later version, whatever it holds, and is never said back; a key twice is refused. Values are UTF-8 text kept as it is, with
 * no control character (C0, DEL, C1) and no bidirectional mark that could change what the player reads.
 * port (dep59): what the piece is (notes/dep59-content-model-design.md). type: tweak (also when not given), car or track. A car's keys:
 * stem (its files' root, 1..8 of A-Z 0-9), short_name (text, up to 8), and sound_from, dash_from (an original car's word, 1..8 of
 * a-z 0-9; which words name a car is the registry's to say); ai_from is still read so that car_piece_check refuses it with its
 * replacement (3b), and ai_level (a word: car_ai.h says which are levels). Whether a car piece has what it needs is the loader's to say, not the card's.
 * port (dep59 step 3): a car's figures for its gallery, year, power and weight (text up to 16, shown as written: "1987", "478 hp"), and
 * paints=Name:rrggbb,Name:rrggbb, its Color choices: up to 16, a name 1..24 of text without ':' or ',', six hex digits in any case, no two
 * names alike in any case.
 * port (dep59, gallery and showcase plan section 1): card_name, on (the default) or off: whether the game draws the car's name over its
 * card.png and rival.png (off for pictures that show their own).
 * port (dep59 step 5): a track's keys, read as written and judged by track_piece_check (notes/dep59-step5-tracks-design.md): stem (as a car's),
 * kind, segments, road and edge (a word, a-z 0-9, up to 8), length (text up to 16: "14.2 km"), laps ("4,8,16") and times ("dawn,day,dusk,night",
 * up to 32), traits_from (a word, as kind), looks_like (a word, as kind), and traffic, police, ground, sound_gravel, sound_water and rally_dust (words),
 * start, run_off, splits and police_car (text: the ids of up to MOD_INI_POLICE_CARS added cars, after commas).
 * port (dep59 showcase, 2026-11-17): a car's category (text up to 16, shown as written: "B"), photos, the big pictures of its showcase
 * page in order (up to MOD_INI_PHOTOS_MAX file names, a-z 0-9 '-' '_' '.', ending ".png", up to MOD_INI_PHOTO_NAME_MAX, none of the names the game
 * gives its own pictures: card, rival, gallery) and photo_small, the one small picture. The files are the car piece's to judge. */
#ifndef TNFS_MOD_INI_H
#define TNFS_MOD_INI_H

#include "formats/car_pipes.h"
#include "formats/car_popup.h"
#include "formats/radar_box.h"
#include "formats/speed_digits.h"

#include <stddef.h>
#include <stdint.h>

enum {
    MOD_INI_MAX_SIZE = 4096,
    MOD_INI_POLICE_CARS = 4,   /* a track's police_car=: ids after commas */
    MOD_INI_POLICE_MAX = MOD_INI_POLICE_CARS * 33 - 1,
    MOD_INI_ID_MAX = 32,
    MOD_INI_NAME_MAX = 48,
    MOD_INI_VERSION_MAX = 16,
    MOD_INI_AUTHOR_MAX = 48,
    MOD_INI_DESCRIPTION_MAX = 400,
    MOD_INI_STEM_MAX = 8,
    MOD_INI_SHORT_MAX = 8,
    MOD_INI_FROM_MAX = 8,
    MOD_INI_FIGURE_MAX = 16,
    MOD_INI_PAINTS_MAX = 16,
    MOD_INI_PAINT_NAME_MAX = 24,
    MOD_INI_TIMES_MAX = 32,
    MOD_INI_TINT_MAX = 7,   /* "#RRGGBB" */
    MOD_INI_CATEGORY_MAX = 16,
    MOD_INI_MAKE_MAX = 32,   /* make=, model= and country= (text, up to 32) */
    MOD_INI_PHOTOS_MAX = 8,
    MOD_INI_PHOTO_NAME_MAX = 24,
    MOD_INI_LICENCE_MAX = 32
};

/* the zip formats this build reads (mod.ini's format=, 1 when not given; docs/modding/mod-format.md) */
enum { MOD_FORMAT_MIN = 1, MOD_FORMAT_MAX = 2 };

typedef struct {
    char name[MOD_INI_PAINT_NAME_MAX + 1];
    uint8_t rgb[3];
} ModPaint;

/* port (BYTES-685): an Edition and a tournament are mods too (their zip: the card and the recipe, mod_check.h) */
enum { MOD_TYPE_TWEAK = 0, MOD_TYPE_CAR = 1, MOD_TYPE_TRACK = 2, MOD_TYPE_EDITION = 3, MOD_TYPE_TOURNAMENT = 4 };

/* port (BYTES-685): needs=, the mods an edition or a tournament is made of: ids only (installing takes the latest of each). made_with=, the
 * versions they had when the file was made (id@version), is information: judged, never needed */
enum { MOD_INI_NEEDS_MAX = 128 };
typedef struct {
    int count;
    char id[MOD_INI_NEEDS_MAX][MOD_INI_ID_MAX + 1];
} ModNeeds;

typedef struct {
    char id[MOD_INI_ID_MAX + 1];
    char name[MOD_INI_NAME_MAX + 1];
    char version[MOD_INI_VERSION_MAX + 1];
    char author[MOD_INI_AUTHOR_MAX + 1];
    char description[MOD_INI_DESCRIPTION_MAX + 1];
    char licence[MOD_INI_LICENCE_MAX + 1];   /* licence= as written; "" when not given */
    int type;   /* MOD_TYPE_* */
    int format; /* format=, MOD_FORMAT_MIN..MOD_FORMAT_MAX */
    char stem[MOD_INI_STEM_MAX + 1];   /* "" when not given, as the ones below */
    char short_name[MOD_INI_SHORT_MAX + 1];
    char sound_from[MOD_INI_FROM_MAX + 1], ai_from[MOD_INI_FROM_MAX + 1], dash_from[MOD_INI_FROM_MAX + 1];
    char assist_abs[MOD_INI_FROM_MAX + 1], assist_traction[MOD_INI_FROM_MAX + 1];   /* port (dep78): abs= and traction=, yes or no as written (car_piece_assist); "" when not given: the PBS says */
    char ai_level[MOD_INI_FROM_MAX + 1];   /* port (dep59 3b): slow, medium, fast or top (car_ai.h); "": its own pace */
    /* the author's figures, as written; "" when not given */
    char year[MOD_INI_FIGURE_MAX + 1], power[MOD_INI_FIGURE_MAX + 1], weight[MOD_INI_FIGURE_MAX + 1];
    ModPaint paints[MOD_INI_PAINTS_MAX];   /* paints=, in its order */
    int paint_count;
    /* a track's keys as written; "" when not given */
    char kind[MOD_INI_FROM_MAX + 1], segments[MOD_INI_FROM_MAX + 1], road[MOD_INI_FROM_MAX + 1], edge[MOD_INI_FROM_MAX + 1];
    char traits_from[MOD_INI_FROM_MAX + 1];
    char looks_like[MOD_INI_FROM_MAX + 1];   /* a track's: the CD track it looks like (track_piece.h) */
    /* port (studio P2): a track's own traits keys, as written (words); "" when not given (track_piece_spec) */
    char traffic[MOD_INI_FROM_MAX + 1], police[MOD_INI_FROM_MAX + 1], ground[MOD_INI_FROM_MAX + 1];
    char sound_gravel[MOD_INI_FROM_MAX + 1], sound_water[MOD_INI_FROM_MAX + 1], rally_dust[MOD_INI_FROM_MAX + 1];
    char start[MOD_INI_FROM_MAX + 1], run_off[MOD_INI_FROM_MAX + 1], splits[MOD_INI_FIGURE_MAX + 1];   /* port (P12): an added track's lines (track_piece.h) */
    char length[MOD_INI_FIGURE_MAX + 1], laps[MOD_INI_FIGURE_MAX + 1], times[MOD_INI_TIMES_MAX + 1], weathers[MOD_INI_TIMES_MAX + 1];
    char category[MOD_INI_CATEGORY_MAX + 1];   /* "" when not given */
    char make[MOD_INI_MAKE_MAX + 1], model[MOD_INI_MAKE_MAX + 1], country[MOD_INI_MAKE_MAX + 1];   /* a car's make, model and country as written (2026-11-18: kept, not shown yet); "" when not given */
    char showcase_tint[MOD_INI_TINT_MAX + 1];   /* a track's showcase_tint=#RRGGBB as written (showcase_tint.h); "" when not given */
    char police_car[MOD_INI_POLICE_MAX + 1];   /* a track's police_car= as written: the added cars its police look like (track_piece.h) */
    char photo[MOD_INI_PHOTOS_MAX][MOD_INI_PHOTO_NAME_MAX + 1];   /* photos=, in order */
    int photo_count;
    char photo_small[MOD_INI_PHOTO_NAME_MAX + 1];   /* "" when not given */
    char popup[CAR_POPUP_TEXT_MAX];   /* a car's popup= as written (car_popup.h judges it); "" when not given */
    char pipes[CAR_PIPES_TEXT_MAX];   /* a car's pipes= as written (car_pipes.h judges it); "" when not given */
    char speed_digits[SPEED_DIGITS_TEXT_MAX];   /* a car's speed_digits= as written (speed_digits.h judges it); "" when not given */
    char rpm_bar[SPEED_DIGITS_TEXT_MAX];        /* a car's rpm_bar= likewise */
    char radar_detector[RADAR_TEXT_MAX];   /* a car's radar_detector= as written (radar_box.h judges it); "" when not given */
    int card_name_off;   /* card_name=off: the game draws no name over card.png and rival.png (the picture shows its own); on by default */
} ModInfo;

/* 1 and `out` filled when the card is good; 0 with the reason in `why` (English, for the player) otherwise. A card of a format newer than
 * MOD_FORMAT_MAX is refused whatever else it says, with `out->format` set to it (0 after any other refusal). */
int mod_ini_parse(const uint8_t *text, size_t size, ModInfo *out, char *why, size_t why_cap);

/* port (BYTES-685): the needs= of a card mod_ini_parse takes, into `out`; how many (0 when it has no line or the card is refused) */
int mod_ini_needs(const uint8_t *text, size_t size, ModNeeds *out);

/* port (dep59 showcase): 1 when `name` is a photo's file name (the rule above: photos=, photo_small=) */
int mod_ini_photo_name_ok(const char *name);

/* port (newcomer pains): the lines of a card `text` whose keys a generator does not write (every key but id, name, version, type, stem,
 * kind, segments, road, edge, author and description), each as "key=value\n" into `out` (`cap` bytes, NUL terminated), comments and blank
 * lines left out. The generated keys of a rewritten card come from the generator; these come from the hand-written one. 0 when they do not fit. */
int mod_ini_others(const uint8_t *text, size_t size, char *out, size_t cap, size_t *len);

/* port (newcomer pains): the author and description lines of a card: "author=TEXT" and "description=TEXT" when given, else a comment
 * "# author=" that shows the key (the game refuses an empty value). 1 when they fit in `out` (`cap` bytes, NUL terminated). */
int mod_ini_text_keys(const char *author, const char *description, char *out, size_t cap);

/* port (dep59 car editor 1c): `text` (`size` bytes) with one key set, into `out` (`cap` bytes, NUL terminated; `*len` its length). The card
 * has no sections: it is flat key=value lines, so the design's mod_ini_set(text, key, value). Every byte but the changed line stays: comments,
 * order, blank lines, a line's spaces before its '=' and after it, and CRLF when the card uses it.
 *  - the key's first line (keys trimmed as the parser does; a commented "# key=" is not one) takes `value`;
 *  - `value` NULL or "" REMOVES that line (the parser refuses an empty value, so "not given" is a missing line);
 *  - a missing key is appended as the last line, with the card's own line end (a card with no lines or LF only gets LF);
 *  - a key given twice: the first is the one changed and *duplicate (when not NULL) is set to 1, else 0; the parser refuses such a card, which is the
 *    author's to fix.
 * 0 with the reason in `why` (English) and `out` untouched when: the key is not a-z, 0-9 and '_' (1..32), the value holds '\n' or '\r'
 * (a second key could ride in it) or a space or tab at its ends (the parser trims them: it would not read back as written), the card
 * or the result is over MOD_INI_MAX_SIZE, or `out` is too small. Whether the value suits its key is mod_ini_parse's to say, not this. */
int mod_ini_set(const char *text, size_t size, const char *key, const char *value, char *out, size_t cap, size_t *len, int *duplicate,
                char *why, size_t why_cap);

/* port (dep59 car editor 1c): the value of paints= for `count` paints (1..MOD_INI_PAINTS_MAX), "Name:rrggbb,Name:rrggbb" with the hex in lower case,
 * into `out` (`cap` bytes). 0 with `why` when the parser would refuse what it writes: no paint or too many, a name that is empty, over
 * MOD_INI_PAINT_NAME_MAX, not printable ASCII, holding ':' or ',', with a space at its ends, or the same as another in any case. */
int mod_ini_paints_format(const ModPaint *paints, int count, char *out, size_t cap, char *why, size_t why_cap);

/* port (dep59 car editor 1c): the value of a paints= line (as it stands after the '=') into `paints` (room for MOD_INI_PAINTS_MAX) and `*count`;
 * the parser's own rules and words in `why`. parse(format(x)) == x. */
int mod_ini_paints_parse(const char *value, ModPaint *paints, int *count, char *why, size_t why_cap);

/* port (M8): the licences the catalogue takes, by their SPDX identifiers; mod_ini_licence(i) is the i-th, NULL past the last. A card may name any other (licence=
 * is only kept, never refused for it): the list is what a shared mod needs */
const char *mod_ini_licence(int i);
int mod_ini_licence_listed(const char *licence);
/* what a person reads for `licence`: itself, or for LicenseRef-third-party (somebody else's content) that its owner gave no licence */
const char *mod_ini_licence_label(const char *licence);

/* 1 when `id` is a usable mod id (the rule above) */
int mod_ini_id_ok(const char *id);

/* 0 when the `n` bytes are not UTF-8, or hold a control character or a bidirectional mark: what a card's value (and the catalogue's) refuses. */
int mod_ini_text_clean(const unsigned char *s, size_t n);

#endif
