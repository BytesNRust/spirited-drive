/* The track screen of Control Central (004687d0). */
#ifndef TNFS_TRACK_SELECT_H
#define TNFS_TRACK_SELECT_H

#include "formats/edition_ini.h"
#include "game/frontend/palette_put.h"
#include "game/frontend/track_list.h"
#include "game/frontend/yes_no_box.h"

#include <stdint.h>

/* The calls 004687d0 makes. Shapes are 004732dd's; a palette argument is
 * one of the screen's 0x300-byte palettes. */
typedef struct TrackSelectOps {
    void (*flush)(void *ctx);                                  /* 00464a30 */
    void (*pointer_move_to)(void *ctx, int32_t x, int32_t y);  /* 00464038: eax, edx */
    int32_t (*load_bank)(void *ctx, const char *path, int32_t flags);  /* 00476268 (cdecl): the bank */
    int32_t (*load_inverse)(void *ctx, const char *name);      /* 00466c00: eax the name */
    void (*music_feed)(void *ctx);                             /* 004640d0 */
    const uint8_t *(*shape)(void *ctx, int32_t bank, const char *tag);  /* 004732dd (cdecl) */
    void (*palette_set)(void *ctx, int32_t first, int32_t count, const uint8_t *rgb);  /* 004763cc (cdecl) */
    void (*inverse_build)(void *ctx);                          /* 0047463c */
    void (*text_styles)(void *ctx);                            /* 0046376c */
    void (*pointer_poll)(void *ctx);                           /* [004c6194] */
    void (*pointer_hide)(void *ctx);                           /* [004c618c] */
    int32_t (*pointer_in_rect)(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1);  /* 00463f80 */
    void (*select)(void *ctx, int32_t picture);                /* 00473680 (cdecl) */
    void (*select_default)(void *ctx);                         /* 00473604 */
    void (*blit)(void *ctx, const uint8_t *shape);             /* 004737ec (cdecl): at its own place */
    void (*blit_masked)(void *ctx, const uint8_t *shape);      /* 00473ab4 (cdecl) */
    void (*blit_word)(void *ctx, int32_t shape);               /* 004737ec on a picture's +0x2c */
    void (*text_select)(void *ctx, int32_t style);             /* 004638c0 */
    void (*text_shadowed)(void *ctx, const char *text, int32_t x, int32_t y);  /* 00463cd8 */
    void (*lock)(void *ctx);                                   /* 00473578 */
    void (*unlock)(void *ctx);                                 /* 004733b0 */
    void (*flip)(void *ctx);                                   /* 004733ec */
    void (*pointer_show)(void *ctx);                           /* 00441798 */
    void (*pointer_mark)(void *ctx, DialogPointer *p);         /* 00441858: the marks = the pointer's low halves */
    int32_t (*pointer_buttons)(void *ctx);                     /* 004417f8 */
    void (*music_start)(void *ctx, const char *name);          /* 00464788: eax the music's file */
    void (*fade_in)(void *ctx, int32_t first, int32_t count, const uint8_t *rgb);  /* 00463e7c: eax, edx, ebx */
    void (*music_play)(void *ctx);                             /* 00464850 (ebx 0 to EA's 004925a8) */
    void (*delay)(void *ctx, int32_t time);                    /* 0047334f (cdecl) */
    void (*sound)(void *ctx, int32_t sound);                   /* 0046492c */
    int32_t (*ticks)(void *ctx);                               /* 00473334 */
    void (*pointer_activate_if_moved)(void *ctx);              /* 00464088 */
    int32_t (*key)(void *ctx);                                 /* 00464bd0 */
    void (*pointer_click)(void *ctx);                          /* 00441814 */
    void (*music_stop)(void *ctx);                             /* 0046486c */
    void (*music_free)(void *ctx);                             /* 004648a8 */
    void (*fade_out)(void *ctx, int32_t first, int32_t count); /* 00463ef0: eax, edx */
    void (*free)(void *ctx, int32_t bank);                     /* 00475260 (cdecl) */
    void (*free_inverse)(void *ctx);                           /* 00474558 */
    int32_t (*best_times)(void *ctx);                          /* 004676d8: its screen; non-zero ends this one */
    void (*car_flags)(void *ctx);                              /* 00465ec8 (race_settings_car_flags) */
    void (*pointer_off)(void *ctx);                            /* 00464060 */
    void (*music_service)(void *ctx);                          /* 0046417c */
    int32_t (*deadline_passed)(void *ctx);                     /* 0047336d */
    void (*music_fade_out)(void *ctx);                         /* 004644f0 */
    void (*music_end)(void *ctx);                              /* 00464568 */
    void *ctx;
} TrackSelectOps;

enum {
    /* the config image 00524df9 (0xac bytes; Escape puts it back as it was) and the shorts in it */
    TRACK_SELECT_CONFIG = 0xac,
    TRACK_SELECT_RACE_TYPE = 0x64,   /* 00524e5d */
    TRACK_SELECT_OPPONENT = 0x88,    /* 00524e81 */
    TRACK_SELECT_TRACK = 0x8c,       /* 00524e85 */
    TRACK_SELECT_CAR = 0x92,         /* 00524e8b */
    TRACK_SELECT_LAPS = 0xa8,        /* 00524ea1 */
    TRACK_SELECT_LAPS_CHOICE = 0xaa  /* 00524ea3: 0, 1, 2 the short, middle, long race (RaceSettings.difficulty) */
};

typedef struct TrackSelectInputs {
    const char *paths;   /* 00524328: the data path the qfs names start with */
    int kmh;             /* port: the track lengths in km (resource_kmh); the words stay with the language */
    int32_t variant_m;   /* 004fbad8 */
    int32_t variant_r;   /* 004fbadc */
    int32_t lost_vegas;  /* 004baf18 */
    int32_t screen;      /* 00524834 */
    int32_t screen_shape;  /* [00524834] + 0x2c */
    const Edition *edition;  /* port (dep59 step 4): the edition in use, whose tracks Prev and Next walk (track_list.h); NULL or no tracks: the
                              * standard edition, the original's 0..7 and Lost Vegas when it is on */
} TrackSelectInputs;

/* port: the race of a Restomod tournament run on a track: its number (from 1) of `races`, and its conditions (weather a WEATHER_*, light_time a
 * LIGHT_TIME_*, laps 0 on a stage) */
typedef struct {
    int number, races, laps, weather, light_time, mirror, rally, reverse;
} TrackSelectRace;

/* port: a Restomod tournament's conditions: the screen shows the race's, shaded; none turns, lights or is walked, and the caller's
 * weather, light_time and laps are left as they are (variant_m, variant_r and reverse are set to the race's). With `free` the weather and
 * the light_time turn as outside a tournament: the caller's are set to the race's when its track is shown, and left as the player turned them */
typedef struct {
    const char *name;                                                  /* the tournament's, in capitals */
    int (*race)(void *ctx, int track, TrackSelectRace *out);           /* 0: not a track of the tournament's */
    void *ctx;
    int free;
} TrackSelectCup;

/* port: a track's variants as entries of their own, right after it: Prev and Next step through the track, its mirror
 * (when `unlock_m`) and its rally (when `unlock_r`), setting the flags the race reads. Not in a tournament, and not
 * on Lost Vegas. */
typedef struct TrackSelectPlus {
    int unlock_m, unlock_r;           /* 004fbad8's and 004fbadc's variants offered (central's unlocks) */
    int32_t *variant_m, *variant_r;   /* 004fbad8, 004fbadc: the flags, as the cheats set them */
    int variant_time;                 /* the mode's file's: the time of day offered with a variant too */
    /* port_track_weather (0 is the exe's screen): the weather row, item 10, under the time of day on every track. */
    int port_track_weather;
    int *weather;                     /* the row's value, a WEATHER_* (weather.h): port.cfg's weather; with port_track_weather */
    /* With the light effects: non-NULL makes the time-of-day item a three-state toggle (day, dawn, dusk) on port.cfg's
     * light_time (LIGHT_TIME_*) that leaves the track's art at midday, so the console version tint is not laid over the CD's own evening;
     * NULL is the exe's morning/midday/evening toggle on the art. */
    int *light_time;
    /* port: non-NULL shows the Reverse row (item 11) on the circuits, outside a tournament: the value is 0 / 1, the way round the
     * race is run (reverse_track.h). It sits right of the weather row, or alone where the weather is off. */
    int *reverse;
    /* port (dep55): non-NULL (Restomod) makes the laps row's count settable: Left and Right on the row step it through the menu's
     * (0, the choice's count shown) and 1..99, round; Enter and the pointer go on cycling the choice, which puts it back to the menu's.
     * The value is port.cfg's laps (free_laps.h); a tournament keeps the exe's row. */
    int *laps;
    /* port (dep56): 1 (Restomod) makes the variants switches on this screen instead of entries of their own: Mirror (with
     * `unlock_m`), Inverse (the `reverse` value, where the Reverse row would be offered) and Rally (with `unlock_r`), rows over
     * the track's length; Prev and Next step the tracks alone, the switches kept (Lost Vegas has neither mirror nor rally, so
     * a step onto it clears them, and a step off it puts them back: kept_m, kept_r). 0 is the entries, as Stock and Restored have them. A tournament shows them too: they are
     * its variants (tournament_variants.h). */
    int variant_switches;
    /* port (dep56): 1 once a race of the tournament is run: the switch rows show the tournament's variants and do not turn */
    int variants_locked;
    /* port (dep65): with variant_switches, the mirror and rally the player chose, kept while Lost Vegas (which takes neither) is
     * up: a step onto it keeps the switches here and clears them, a step off puts them back (with their unlocks). The caller
     * sets them to the choice it keeps (the mode's file's) and reads them when the screen ends on Lost Vegas. */
    int kept_m, kept_r;
    /* port (dep59 Lunar L5): non-NULL where the list may offer Lunar Springs, the Lunar pick (track_pick.h): on Rusty with it the screen
     * is Lunar's (the moon's art, LUNAR_SELECT_FILE, and its line, LUNAR_SPEECH_NAME), with no Rally row, time of day or weather: it is
     * the rally, by day and clear. lunar_list is the list's (track_list.h's TRACK_LIST_LUNAR_*) the arrows walk with it. */
    int *lunar;
    int lunar_list;
    const TrackSelectCup *cup;   /* port: non-NULL in one of our tournaments */
    int weather_held;   /* port: 1 without the light effects (port_weather_held): the weather row reads Clear, shaded, and does not turn */
} TrackSelectPlus;

/* port (dep59 Lunar L5): the track screen's bank for Lunar Springs, "tracksel/<this>.qfs": no file, the moon's made art (lunar_art.h)
 * the caller's load_bank gives for that name (Rusty's when it cannot be made) */
extern const char LUNAR_SELECT_FILE[];
/* port (2026-11-18): the added track (track_registry.h) the screen's Previous / Next stepped on to, which ended the screen so
 * Central opens its page; -1 when it ended otherwise. Read once: it is cleared */
int track_select_handoff(void);
/* port (dep55): the next custom lap count for `direction` 1 or -1: 0 (the menu's), 1..99, round */
int track_select_laps_step(int laps, int direction);

enum { TRACK_SELECT_KEY_UP = 0x4800, TRACK_SELECT_KEY_LEFT = 0x4b00, TRACK_SELECT_KEY_RIGHT = 0x4d00,
       TRACK_SELECT_KEY_DOWN = 0x5000, TRACK_SELECT_WEATHER = 10,
       TRACK_SELECT_REVERSE = 11, TRACK_SELECT_MIRROR = 12, TRACK_SELECT_INVERSE = 13, TRACK_SELECT_RALLY = 14 };

/* port (dep56): the switch rows TrackSelectPlus.variant_switches shows, in their order on the screen (Mirror, Inverse, Rally): how
 * many, written to `rows` */
int track_select_switch_rows(const TrackSelectPlus *plus, int track, int rows[3]);

/* port: the next weather (WEATHER_*: clear, fog, rain) and console time (LIGHT_TIME_*: day, dawn, dusk) for `direction` 1 or -1,
 * round; the art index (0 morning, 1 midday, 2 evening) a console time lights on the time-of-day item. */
int track_select_weather_step(int weather, int direction);
int track_select_light_time_step(int light_time, int direction);
int track_select_light_time_art(int light_time);

/* port: the item an arrow `key` leads to from `item` when the weather row is there; `original` is the exe's answer.
 * The row sits between the time of day and Done. */
int track_select_arrow_plus(int key, int item, int original, int weather_on);

/* port: arrow_plus's answer `moved` for an arrow `key` from `item`, with the Reverse row there as well: right of the weather
 * (Left goes back to it, or to Best where the weather is off), Down to Done, Up where the weather's goes, entered as the weather
 * row is. `original` is the exe's answer. */
int track_select_arrow_reverse(int key, int item, int original, int moved, int weather_on, int reverse_on);

typedef struct TrackSelectState {
    uint8_t *config;          /* 00524df9, TRACK_SELECT_CONFIG bytes */
    int32_t *time_of_day;     /* 004fbae0: a dword per track, 0 morning, 1 midday, 2 evening */
    int32_t inverse;          /* 004c5ff4 */
    uint8_t *screen_palette;  /* 00520dd8 (palette_put) */
    TrackSelectPlus *plus;    /* port: NULL is the original screen exactly */
} TrackSelectState;

/* port: the entry `direction` (1 next, -1 previous) from a track and variant (0 normal, 1 mirror, 2 rally) round `tracks` (the
 * original's wrap for the standard edition's list, to Lost Vegas when it is on; an edition's own order, dep59 step 4): the track, then its
 * variants in that order where offered. */
/* port (dep59 Lunar L5): `track` may be the Lunar entry (10, track_pick.h), which has a mirror and no rally */
void track_select_entry(int track, int variant, int direction, const TrackList *tracks, int unlock_m, int unlock_r,
                        int *to_track, int *to_variant);

/* 004687d0: the track screen (tracksel/<track>sel.qfs and .inv): the
 * track's art, its time of day (not on Lost Vegas or with a variant), its
 * length (miles, or km in German; on the first three tracks a segment's,
 * picked by "ssg1".."ssg3") and the laps past them. The pointer or the
 * arrows pick one of Done, Prev, Next, Best, the three segments, the laps
 * and the time of day; Enter, space or the left button (once armed) act on
 * it: the track steps back or on (a tournament takes its car), the laps
 * choice steps (not in a tournament), the time of day toggles, Best runs
 * 004676d8. Escape restores the config image; Done, the timer and the
 * right button end. Returns 1. */
int track_select_screen(const TrackSelectInputs *in, TrackSelectState *st, DialogPointer *p,
                        const TrackSelectOps *ops);

#endif
