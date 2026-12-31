#include "game/frontend/track_select.h"
#include "game/frontend/tournament_car.h"
#include "game/frontend/ui_kit.h"
#include "formats/stock_content.h"
#include "game/audio/lunar_speech.h"
#include "game/race/track_fam.h"
#include "game/race/psx_lgs.h"
#include "game/race/weather.h"
#include "game/sys/port_settings.h"
#include "game/sys/text.h"
#include "game/sys/track_registry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    SHAPE_HEADER = 0x10, TRANSPARENT = 0xff,   /* a bank entry's header; the masked blit's skipped texel */
    TRACKS = 9, ITEMS = 15, DONE = 0, PREV = 1, NEXT = 2, BEST = 3, SEGMENT_1 = 4, LAPS = 7, NOTHING = 8,
    TIME_OF_DAY = 9, LOST_VEGAS = 8, TOURNAMENT = 3, OPPONENT_TOURNAMENT = 10, SOUND_MOVE = 0x47,
    SOUND_SELECT = 0x48, WAIT = 0x2ee0, KEY_SPACE = 0x20, KEY_ENTER = 0xd, KEY_ESCAPE = 0x1b, KEY_UP = TRACK_SELECT_KEY_UP,
    KEY_LEFT = TRACK_SELECT_KEY_LEFT, KEY_RIGHT = TRACK_SELECT_KEY_RIGHT, KEY_DOWN = TRACK_SELECT_KEY_DOWN, PATH = 0x100, TEXT = 0x28, VARIANT_X = 0xc8,
    VARIANT_Y = 0x13c, CUP_NAME_ROOM = 18, CUP_X = 6, CUP_Y = 0x3e, WEATHER_X = 6, WEATHER_VALUE_X = 0xc3, WEATHER_Y = 0x19c,
    REVERSE_X = 0x150, REVERSE_VALUE_X = 0x1f0, CIRCUIT = 3,
    /* port (dep56): the switch rows, in the column over the track's length (the map takes the right half): Rally where the
     * variant's name was, Inverse and Mirror a row above each; the value left of the stages' segment boxes (213) */
    SWITCH_X = 6, SWITCH_VALUE_X = 0x82, SWITCH_HIT_X1 = 0xd0, SWITCH_PITCH = 0x18
};

const char LUNAR_SELECT_FILE[] = "lunarsel";

#include "game/frontend/track_select_data.h"

static int16_t g16(const uint8_t *config, int at)
{
    return (int16_t)(uint16_t)(config[at] | config[at + 1] << 8);
}

static void p16(uint8_t *config, int at, int v)
{
    config[at] = (uint8_t)v, config[at + 1] = (uint8_t)((unsigned)v >> 8);
}

static int track_of(const TrackSelectState *st)
{
    return g16(st->config, TRACK_SELECT_TRACK);
}

/* port (dep59 Lunar L5): 1 when the screen is Lunar Springs' (Rusty with the Lunar pick) */
static int lunar_on(const TrackSelectState *st)
{
    return st->plus && st->plus->lunar != NULL && *st->plus->lunar && track_of(st) == CIRCUIT;
}

/* the entry shown: the track, or the Lunar entry (10) */
static int entry_of(const TrackSelectState *st) { return lunar_on(st) ? STOCK_TRACK_LUNAR : track_of(st); }

/* the list the arrows walk: Lunar in it as the caller offers (TrackSelectPlus.lunar_list), never without a pick to keep */
static int lunar_list(const TrackSelectState *st)
{
    return st->plus && st->plus->lunar != NULL ? st->plus->lunar_list : TRACK_LIST_LUNAR_NEVER;
}

int track_select_weather_step(int weather, int direction)
{
    return (weather + direction + WEATHER_COUNT) % WEATHER_COUNT;
}

/* LIGHT_TIME_DAY 0, DAWN 1, DUSK 2, NIGHT 3 (port_settings.h): the toggle's order is day, dawn, dusk, night */
int track_select_light_time_step(int light_time, int direction)
{
    return (light_time + direction + 4) % 4;
}

int track_select_light_time_art(int light_time)
{
    return light_time == 1 ? 0 : light_time == 2 || light_time == 3 ? 2 : 1;
}

int track_select_arrow_plus(int key, int item, int original, int weather_on)
{
    if (!weather_on) return original;
    if (item == TRACK_SELECT_WEATHER) {
        if (key == KEY_LEFT || key == KEY_RIGHT) return key == KEY_LEFT ? BEST : NEXT;
        if (key == KEY_DOWN) return DONE;
        return original;   /* up: the arrow() tables lead to the time of day, or what stands in for it */
    }
    if (key == KEY_DOWN && original == DONE && item != NOTHING && item != DONE) return TRACK_SELECT_WEATHER;
    if (key == KEY_UP && (item == DONE || (item >= PREV && item <= BEST))) return TRACK_SELECT_WEATHER;   /* the pagination steps up as Done does */
    return original;
}

int track_select_arrow_reverse(int key, int item, int original, int moved, int weather_on, int reverse_on)
{
    if (!reverse_on) return moved;
    (void)original;
    if (item == TRACK_SELECT_REVERSE) {
        if (key == KEY_LEFT) return weather_on ? TRACK_SELECT_WEATHER : BEST;
        if (key == KEY_RIGHT) return NEXT;
        if (key == KEY_DOWN) return DONE;
        return moved;   /* up: the exe's table's (the time of day, or what stands in for it) */
    }
    if (weather_on) return item == TRACK_SELECT_WEATHER && key == KEY_RIGHT ? TRACK_SELECT_REVERSE : moved;
    if (key == KEY_DOWN && moved == DONE && item != NOTHING && item != DONE) return TRACK_SELECT_REVERSE;
    if (key == KEY_UP && (item == DONE || (item >= PREV && item <= BEST))) return TRACK_SELECT_REVERSE;
    return moved;
}

/* the laps for the choice: tracks 4..7 are the short ones */
static void set_laps(TrackSelectState *st, int choice)
{
    const int track = track_of(st), short_track = track >= 4 && track <= 7;
    p16(st->config, TRACK_SELECT_LAPS, choice == 0 ? (short_track ? 2 : 4)
                                       : choice == 1 ? (short_track ? 6 : 8) : (short_track ? 0xc : 0x10));
}

static void cup_variants(TrackSelectState *st);
static void cup_conditions(TrackSelectState *st);

static int32_t load_track(const TrackSelectInputs *in, TrackSelectState *st, uint8_t *pal, int feed,
                          const TrackSelectOps *ops)
{
    cup_variants(st);
    char path[PATH];
    const char *file = TRACK_FILE[track_of(st)];
    snprintf(path, sizeof path, "%stracksel/%s.qfs", in->paths, lunar_on(st) ? LUNAR_SELECT_FILE : file);   /* the moon's: Rusty's map */
    const int32_t bank = ops->load_bank(ops->ctx, path, 0);
    snprintf(path, sizeof path, "tracksel/%s.inv", file);
    st->inverse = ops->load_inverse(ops->ctx, path);
    if (feed) ops->music_feed(ops->ctx);
    const uint8_t *pal_shape = ops->shape(ops->ctx, bank, "!pal");
    palette_put(pal, 0, 0x100, pal_shape + 0x10, pal_shape[0], st->screen_palette);
    ops->flush(ops->ctx);
    ops->palette_set(ops->ctx, 0, 0x100, pal);
    ops->inverse_build(ops->ctx);
    ops->text_styles(ops->ctx);
    return bank;
}

/* port: the variants on offer, and the one the flags name (0 normal, 1 mirror, 2 rally) */
static int offered(const TrackSelectState *st, int track)
{
    return st->plus && track != LOST_VEGAS && g16(st->config, TRACK_SELECT_RACE_TYPE) != TOURNAMENT;
}

static int variant_of(const TrackSelectState *st)
{
    return !st->plus ? 0 : *st->plus->variant_r ? 2 : *st->plus->variant_m ? 1 : 0;
}

/* port: one of our tournaments' race on the shown track; 0 outside one (or off its tracks) */
static int cup_race(const TrackSelectState *st, TrackSelectRace *out)
{
    const TrackSelectCup *const cup = st->plus ? st->plus->cup : NULL;
    return cup != NULL && cup->race(cup->ctx, track_of(st), out);
}

static int is_switch(int item);

/* port: the tournament leaves the weather and the time to the player */
static int cup_free(const TrackSelectState *st) { return st->plus && st->plus->cup && st->plus->cup->free; }

/* port: a row of the race's conditions: fixed in one of our tournaments, but the weather and the time of one with free conditions */
static int fixed_row(const TrackSelectState *st, int item)
{
    if (item == TRACK_SELECT_WEATHER && st->plus && st->plus->weather_held) return 1;   /* port: no light effects, no weather to pick */
    if (cup_free(st) && (item == TRACK_SELECT_WEATHER || (item == TIME_OF_DAY && st->plus->light_time))) return 0;
    return st->plus && st->plus->cup &&
           (item == LAPS || item == TIME_OF_DAY || item == TRACK_SELECT_WEATHER || item == TRACK_SELECT_REVERSE || is_switch(item));
}

/* port: the race's way round on the flags the screen draws and Central reads */
static void cup_variants(TrackSelectState *st)
{
    TrackSelectRace r;
    if (!cup_race(st, &r)) return;
    *st->plus->variant_m = r.mirror, *st->plus->variant_r = r.rally;
    if (st->plus->reverse) *st->plus->reverse = r.reverse;
}

/* port: a tournament's free conditions start at the race's */
static void cup_conditions(TrackSelectState *st)
{
    TrackSelectRace r;
    if (!cup_free(st) || !cup_race(st, &r)) return;
    if (st->plus->weather) *st->plus->weather = r.weather;
    if (st->plus->light_time) *st->plus->light_time = r.light_time;
}

/* port: the console version time shown, a LIGHT_TIME_*: a tournament's race's, else the player's; -1 without the light effects */
static int light_time_shown(const TrackSelectState *st)
{
    TrackSelectRace r;
    if (!(cup_free(st) && st->plus->light_time) && cup_race(st, &r)) return r.light_time;
    return st->plus && st->plus->light_time ? *st->plus->light_time : -1;
}

static int no_time_of_day(const TrackSelectInputs *in, const TrackSelectState *st, int track)
{
    if (lunar_on(st)) return 1;   /* port (dep59 Lunar L5): the moon by day */
    if (st->plus && (st->plus->light_time || st->plus->cup)) return track == LOST_VEGAS;   /* port: the console version time follows a variant too */
    if (st->plus)
        return !track_fam_time_offered(track, *st->plus->variant_m, *st->plus->variant_r, st->plus->variant_time);
    return track == LOST_VEGAS || in->variant_m || in->variant_r;
}

/* the time-of-day art lit: the console version time's (the art itself stays midday), else the exe's per-track value */
static int time_art(const TrackSelectState *st, int track)
{
    const int shown = light_time_shown(st);
    return shown >= 0 ? track_select_light_time_art(shown) : st->time_of_day[track];
}

static void masked(int32_t bank, const char *tag, const TrackSelectOps *ops);

/* port: the night's label. It has no art of its own: the evening's strip is blitted with its word wiped (the strip is opaque and also covers the midday the
 * screen's background carries), then "Night" is written over it in the text font, lit or dim. The word is the strip's bright texels (on the screen's palette) and
 * a margin for its shadow; they take the strip's own texels from its left end, where there is no word, so the grain goes on. */
static void word_label(const uint8_t *shape, const char *word, int style, const TrackSelectState *st, const TrackSelectOps *ops)
{
    if (shape == NULL) return;   /* the strip missing from the bank (a mod's) */
    const int width = shape[4] | shape[5] << 8, height = shape[6] | shape[7] << 8;
    uint8_t *copy = st->screen_palette ? malloc(SHAPE_HEADER + (size_t)width * (size_t)height) : NULL;
    if (copy != NULL) {
        memcpy(copy, shape, SHAPE_HEADER + (size_t)width * (size_t)height);
        uint8_t *px = copy + SHAPE_HEADER;
        int x0 = width, x1 = -1, y0 = height, y1 = -1;
        for (int j = 0; j < height; j++)
            for (int i = 0; i < width; i++) {
                const uint8_t *c = st->screen_palette + 3 * px[j * width + i];
                if (px[j * width + i] != TRANSPARENT && c[0] + c[1] + c[2] > NIGHT_WORD_LIGHT) {
                    if (i < x0) x0 = i;
                    if (i > x1) x1 = i;
                    if (j < y0) y0 = j;
                    if (j > y1) y1 = j;
                }
            }
        if (x1 >= 0 && x0 - NIGHT_MARGIN >= NIGHT_GRAIN) {
            x0 -= NIGHT_MARGIN, x1 += NIGHT_SHADOW, y1 += NIGHT_SHADOW;   /* the shadow falls right and down */
            for (int j = y0 < 0 ? 0 : y0; j <= y1 && j < height; j++)
                for (int i = x0 < NIGHT_GRAIN ? NIGHT_GRAIN : x0; i <= x1 && i < width; i++)
                    px[j * width + i] = px[j * width + i % NIGHT_GRAIN];
        }
        ops->blit_masked(ops->ctx, copy);
        free(copy);
    }
    ops->text_select(ops->ctx, style);
    ops->text_shadowed(ops->ctx, word, NIGHT_LABEL_X, NIGHT_LABEL_Y);
}

/* port: the time-of-day item's art for the state's time: the exe's, or at the night the label above */
static void time_masked(int32_t bank, const char *const tags[3], const TrackSelectState *st, int track, const TrackSelectOps *ops)
{
    static const char *const WORD[3] = { "Morning", "Midday", "Evening" };   /* the art's, by time_art */
    const int art = time_art(st, track);
    const char *const tag = tags[art];
    TrackSelectRace race;
    if (!(cup_free(st) && st->plus->light_time) && cup_race(st, &race)) {   /* port: held: the art's word wiped and written shaded */
        word_label(ops->shape(ops->ctx, bank, tag), race.light_time == LIGHT_TIME_NIGHT ? NIGHT_LABEL : WORD[art], TEXT_DIM, st, ops);
        return;
    }
    if (light_time_shown(st) != LIGHT_TIME_NIGHT) {
        masked(bank, tag, ops);
        return;
    }
    word_label(ops->shape(ops->ctx, bank, tag), NIGHT_LABEL, tags == TIME_LIT, st, ops);
}

static int weather_on(const TrackSelectState *st)
{
    return st->plus && st->plus->port_track_weather && st->plus->weather && !lunar_on(st);   /* port (dep59 Lunar): the moon is clear */
}

static int reverse_on(const TrackSelectState *st)
{
    return st->plus && st->plus->reverse && track_of(st) >= CIRCUIT && g16(st->config, TRACK_SELECT_RACE_TYPE) != TOURNAMENT;
}

/* port (dep56): the switch rows (TrackSelectPlus.variant_switches) */
int track_select_switch_rows(const TrackSelectPlus *plus, int track, int rows[3])
{
    int n = 0;
    if (plus == NULL || !plus->variant_switches) return 0;   /* a tournament's too: its variants, chosen before its first race */
    if (track != LOST_VEGAS && plus->unlock_m) rows[n++] = TRACK_SELECT_MIRROR;
    if (plus->reverse != NULL && track >= CIRCUIT) rows[n++] = TRACK_SELECT_INVERSE;
    const int lunar = plus->lunar != NULL && *plus->lunar && track == CIRCUIT;   /* port (dep59 Lunar L5): Lunar is the rally, no row */
    if (track != LOST_VEGAS && plus->unlock_r && !lunar) rows[n++] = TRACK_SELECT_RALLY;
    return n;
}

static int switches_on(const TrackSelectState *st) { return st->plus && st->plus->variant_switches; }

static int switch_rows(const TrackSelectState *st, int rows[3])
{
    return track_select_switch_rows(st->plus, track_of(st), rows);
}

static int is_switch(int item) { return item >= TRACK_SELECT_MIRROR && item <= TRACK_SELECT_RALLY; }

static int switch_shown(const TrackSelectState *st, int item)
{
    int rows[3];
    const int n = switch_rows(st, rows);
    for (int i = 0; i < n; i++)
        if (rows[i] == item) return 1;
    return 0;
}

/* the rows stack up from where the variant's name was, the last shown lowest, so a missing one leaves no gap */
static int switch_y(const TrackSelectState *st, int item)
{
    int rows[3];
    const int n = switch_rows(st, rows);
    int at = n - 1;
    while (at > 0 && rows[at] != item) at--;
    return VARIANT_Y - (n - 1 - at) * SWITCH_PITCH;
}

/* where the keys take the pointer for `item`: the table's, or a switch row's own line */
static void pointer_to_item(const TrackSelectState *st, int item, const TrackSelectOps *ops)
{
    if (is_switch(item)) ops->pointer_move_to(ops->ctx, POINTER_X[item], switch_y(st, item) + 8);
    else ops->pointer_move_to(ops->ctx, POINTER_X[item], POINTER_Y[item]);
}

static int switch_value(const TrackSelectState *st, int item)
{
    return item == TRACK_SELECT_MIRROR ? *st->plus->variant_m != 0 : item == TRACK_SELECT_RALLY ? *st->plus->variant_r != 0
                                                                                                   : *st->plus->reverse != 0;
}

/* a switch row that turns: shown, and not a tournament's once its first race is run */
static int switch_turns(const TrackSelectState *st, int item) { return switch_shown(st, item) && !st->plus->variants_locked; }

static void switch_toggle(TrackSelectState *st, int item)
{
    if (item == TRACK_SELECT_MIRROR) *st->plus->variant_m = !*st->plus->variant_m;
    else if (item == TRACK_SELECT_RALLY) *st->plus->variant_r = !*st->plus->variant_r;
    else *st->plus->reverse = !*st->plus->reverse;
}

/* the Reverse row right of the weather: the entries' screens; with the switches it is the Inverse row */
static int reverse_row(const TrackSelectState *st) { return reverse_on(st) && !switches_on(st); }

static const char *weather_text(int weather)
{
    return weather == WEATHER_FOG ? "Fog" : weather == WEATHER_RAIN ? "Rain" : weather == WEATHER_STORM ? "Storm" : "Clear";
}

/* port (dep59 step 4): the edition whose tracks the arrows walk, NULL for the standard one */
static const Edition *edition_of(const TrackSelectInputs *in) { return in->edition != NULL && in->edition->tracks > 0 ? in->edition : NULL; }

static int has_variant(const TrackSelectPlus *plus, int track, int variant)
{
    if (track == STOCK_TRACK_LUNAR && variant == 2) return 0;   /* port (dep59 Lunar L5): no Lunar Rally entry, the moon is one */
    return variant == 0 || (track != LOST_VEGAS && (variant == 1 ? plus->unlock_m : plus->unlock_r));
}

void track_select_entry(int track, int variant, int direction, const TrackList *tracks, int unlock_m, int unlock_r,
                        int *to_track, int *to_variant)
{
    const TrackSelectPlus plus = { unlock_m, unlock_r, NULL, NULL, 0, 0, NULL, NULL, NULL, NULL, 0, 0, 0, 0, NULL, 0, NULL, 0 };
    for (int v = variant + direction; v >= 0 && v <= 2; v += direction)
        if (has_variant(&plus, track, v)) {
            *to_track = track, *to_variant = v;
            return;
        }
    const int to = track_list_step(tracks, (int16_t)track, direction);
    *to_track = to;
    *to_variant = 0;
    if (direction < 0)
        for (int v = 2; v > 0; v--)
            if (has_variant(&plus, to, v)) {
                *to_variant = v;
                break;
            }
}

static void masked(int32_t bank, const char *tag, const TrackSelectOps *ops)
{
    ops->blit_masked(ops->ctx, ops->shape(ops->ctx, bank, tag));
}

static void plain(int32_t bank, const char *tag, const TrackSelectOps *ops)
{
    ops->blit(ops->ctx, ops->shape(ops->ctx, bank, tag));
}

int track_select_laps_step(int laps, int direction)
{
    enum { COUNTS = 100 };   /* 0 the menu's, 1..99 */
    return ((laps + direction) % COUNTS + COUNTS) % COUNTS;
}

/* port (dep55): the laps row's own count is on: Restomod, outside a tournament */
static int laps_on(const TrackSelectState *st)
{
    return st->plus && st->plus->laps && g16(st->config, TRACK_SELECT_RACE_TYPE) != TOURNAMENT;
}

/* the laps row's value: the custom count when one is set, else the choice's */
static int laps_shown(const TrackSelectState *st)
{
    TrackSelectRace r;
    if (cup_race(st, &r)) return r.laps;
    return laps_on(st) && *st->plus->laps > 0 ? *st->plus->laps : g16(st->config, TRACK_SELECT_LAPS);
}

/* the kit's row (ui_kit.h E7) on this screen's text routine: `ctx` is the screen's ops */
static void row_select(void *ctx, int style)
{
    const TrackSelectOps *const o = ctx;
    o->text_select(o->ctx, style);
}
static void row_text(void *ctx, const char *text, int x, int y)
{
    const TrackSelectOps *const o = ctx;
    o->text_shadowed(o->ctx, text, x, y);
}
/* the length, the laps and the segment's art */
static void draw_texts(const TrackSelectInputs *in, const TrackSelectState *st, int32_t bank, int item,
                       int segment, const TrackSelectOps *ops)
{
    const int track = track_of(st);
    char text[TEXT];
    ops->text_select(ops->ctx, 0);
    if (track > 2) {
        ops->text_shadowed(ops->ctx, (in->kmh ? KM : MILES)[track - 3], 0xc8, 0x153);
        if (item == LAPS) ops->text_select(ops->ctx, 1);
        if (st->plus && st->plus->cup) ops->text_select(ops->ctx, TEXT_DIM);
        snprintf(text, sizeof text, "%d", laps_shown(st));
        ops->text_shadowed(ops->ctx, text, 0xdc, 0x16b);
        if (st->plus && st->plus->cup) ops->text_select(ops->ctx, 0);
    } else {
        const char *const *lengths = in->kmh ? KM_SEGMENTED : MILES_SEGMENTED;
        ops->text_shadowed(ops->ctx, lengths[4 * track + segment], 0xc8, 0x153);
        ops->text_shadowed(ops->ctx, lengths[4 * track], 0xaf, 0x16a);
    }
    if (st->plus && variant_of(st) != 0 && !switches_on(st))   /* port: the variant's name, with the game's text routine */
        ops->text_shadowed(ops->ctx, variant_of(st) == 1 ? "Mirror" : "Rally", VARIANT_X, VARIANT_Y);
    TrackSelectRace race;
    const int in_cup = cup_race(st, &race);
    if (in_cup) {   /* port: why the rows below are fixed */
        char line[64];
        const char *const before = strlen(st->plus->cup->name) <= CUP_NAME_ROOM ? "TOURNAMENT - " : "";   /* a long name has no room for both */
        snprintf(line, sizeof line, "%s%s: RACE %d OF %d", before, st->plus->cup->name, race.number, race.races);
        ops->text_select(ops->ctx, 1);
        ops->text_shadowed(ops->ctx, line, CUP_X, CUP_Y);
        ops->text_select(ops->ctx, 0);
    }
    const UiRowOps row = { (void *)ops, row_select, row_text };
    if (weather_on(st)) {   /* port: the weather row, in the game's text like the laps */
        if (st->plus->weather_held) ui_label_value_held_row(&row, "Weather", weather_text(0), WEATHER_X, WEATHER_VALUE_X, WEATHER_Y);
        else if (in_cup && !cup_free(st)) ui_label_value_held_row(&row, "Weather", weather_text(race.weather), WEATHER_X, WEATHER_VALUE_X, WEATHER_Y);
        else ui_label_value_row(&row, "Weather", weather_text(*st->plus->weather), WEATHER_X, WEATHER_VALUE_X, WEATHER_Y, item == TRACK_SELECT_WEATHER);
    }
    int rows[3];
    const int switches = switch_rows(st, rows);
    static const char *const SWITCH_NAME[3] = { "Mirror", "Reverse", "Rally" };
    for (int i = 0; i < switches; i++) {   /* port (dep56): the variants as switches, in the game's text like the weather */
        const char *const name = SWITCH_NAME[rows[i] - TRACK_SELECT_MIRROR], *const value = switch_value(st, rows[i]) ? "On" : "Off";
        if (in_cup) ui_label_value_held_row(&row, name, value, SWITCH_X, SWITCH_VALUE_X, switch_y(st, rows[i]));
        else ui_label_value_row(&row, name, value, SWITCH_X, SWITCH_VALUE_X, switch_y(st, rows[i]), item == rows[i] && !st->plus->variants_locked);   /* fixed: never lit */
    }
    if (reverse_row(st)) {   /* port: the way round, in the game's text like the weather */
        ui_label_value_row(&row, "Reverse", *st->plus->reverse ? "On" : "Off", REVERSE_X, REVERSE_VALUE_X, WEATHER_Y, item == TRACK_SELECT_REVERSE);
    }
    if (track < 3) {
        snprintf(text, sizeof text, "bsg%d", segment);
        plain(bank, text, ops);
        snprintf(text, sizeof text, "ssg%d", segment);
        plain(bank, text, ops);
    }
}

static void draw_screen(const TrackSelectInputs *in, const TrackSelectState *st, int32_t bank, int item,
                        int segment, const TrackSelectOps *ops)
{
    const int track = track_of(st);
    ops->select(ops->ctx, in->screen);
    plain(bank, "bgnd", ops);
    if (!no_time_of_day(in, st, track)) time_masked(bank, TIME_DIM, st, track, ops);
    draw_texts(in, st, bank, item, segment, ops);
    if (item < 8) {
        masked(bank, LIT[item], ops);
    } else if (item == TIME_OF_DAY && track != LOST_VEGAS) {
        masked(bank, "timl", ops);
        time_masked(bank, TIME_LIT, st, track, ops);
    }
}

/* a change of item: the old one dimmed, the new one lit (no flip until the redraw) */
static void draw_change(const TrackSelectInputs *in, const TrackSelectState *st, int32_t bank, int was, int item,
                        const TrackSelectOps *ops)
{
    const int track = track_of(st);
    char text[TEXT];
    ops->select(ops->ctx, in->screen);
    ops->sound(ops->ctx, SOUND_MOVE);
    ops->pointer_hide(ops->ctx);
    ops->lock(ops->ctx);
    ops->text_select(ops->ctx, 0);
    if (was < BEST) {
        plain(bank, DIM[was], ops);
    } else if (was == BEST) {
        masked(bank, DIM[was], ops);
    } else if (was == LAPS) {
        masked(bank, "lapd", ops);
        snprintf(text, sizeof text, "%d", g16(st->config, TRACK_SELECT_LAPS));  /* and never drawn */
    } else if (was == TIME_OF_DAY && track != LOST_VEGAS) {
        masked(bank, "timd", ops);
        time_masked(bank, TIME_DIM, st, track, ops);
    }
    ops->text_select(ops->ctx, 1);
    if (item < BEST) {
        plain(bank, LIT[item], ops);
    } else if (item < 8) {
        masked(bank, LIT[item], ops);
        if (item == LAPS) snprintf(text, sizeof text, "%d", g16(st->config, TRACK_SELECT_LAPS));
    } else if (item == TIME_OF_DAY && track != LOST_VEGAS) {
        masked(bank, "timl", ops);
        time_masked(bank, TIME_LIT, st, track, ops);
    }
}

/* the item under the pointer */
static int under_pointer(const TrackSelectInputs *in, const TrackSelectState *st, const TrackSelectOps *ops)
{
    const int track = track_of(st);
    if (ops->pointer_in_rect(ops->ctx, 0, 0x82, 0x1b3, 0x1e0)) return DONE;
    if (ops->pointer_in_rect(ops->ctx, 0xc8, 0xfa, 0x1b3, 0x1e0)) return PREV;
    if (ops->pointer_in_rect(ops->ctx, 0x172, 0x1a4, 0x1b3, 0x1e0)) return NEXT;
    if (ops->pointer_in_rect(ops->ctx, 0x1e0, 0x280, 0x1b3, 0x1df)) return BEST;
    for (int k = 0; k < 3; k++) {
        if (ops->pointer_in_rect(ops->ctx, SEGMENT_X0[track], SEGMENT_X1[track], SEGMENT_Y0[3 * track + k],
                                 SEGMENT_Y1[3 * track + k]))
            return SEGMENT_1 + k;
    }
    if (ops->pointer_in_rect(ops->ctx, 0, 0x140, 0x15e, 0x183) && track > 2) return LAPS;
    if (ops->pointer_in_rect(ops->ctx, 0, 0x140, 0x184, 0x1a0) && !no_time_of_day(in, st, track)) return TIME_OF_DAY;
    if (weather_on(st) && ops->pointer_in_rect(ops->ctx, 0, 0x140, 0x1a1, 0x1b2)) return TRACK_SELECT_WEATHER;
    if (reverse_row(st) && ops->pointer_in_rect(ops->ctx, 0x140, 0x280, 0x1a1, 0x1b2)) return TRACK_SELECT_REVERSE;
    for (int item = TRACK_SELECT_MIRROR; item <= TRACK_SELECT_RALLY; item++)   /* port (dep56) */
        if (switch_shown(st, item) && ops->pointer_in_rect(ops->ctx, 0, SWITCH_HIT_X1, switch_y(st, item) - 2, switch_y(st, item) + SWITCH_PITCH - 3))
            return item;
    return NOTHING;
}

static int pointed(const TrackSelectInputs *in, const TrackSelectState *st, const TrackSelectOps *ops)
{
    const int item = under_pointer(in, st, ops);
    return fixed_row(st, item) ? NOTHING : item;
}

/* a new track: a tournament's car, the laps for the choice, the screen loaded again */
static int32_t change_track(const TrackSelectInputs *in, TrackSelectState *st, int32_t bank, int track,
                            uint8_t *pal, const TrackSelectOps *ops)
{
    p16(st->config, TRACK_SELECT_TRACK, track);
    cup_conditions(st);
    if (g16(st->config, TRACK_SELECT_RACE_TYPE) == TOURNAMENT) {
        p16(st->config, TRACK_SELECT_OPPONENT, OPPONENT_TOURNAMENT);
        p16(st->config, TRACK_SELECT_CAR, TOURNAMENT_CAR_OF(TOURNAMENT_CAR, track_of(st)));
        ops->car_flags(ops->ctx);
    }
    set_laps(st, g16(st->config, TRACK_SELECT_LAPS_CHOICE));
    ops->music_stop(ops->ctx);
    ops->music_free(ops->ctx);
    ops->fade_out(ops->ctx, 0, 0x100);
    ops->pointer_hide(ops->ctx);
    ops->music_feed(ops->ctx);
    ops->free(ops->ctx, bank);
    ops->free_inverse(ops->ctx);
    return load_track(in, st, pal, 1, ops);
}

/* port (dep56, dep65): a step between tracks with the switches: onto Lost Vegas the mirror and rally are kept and cleared (it takes
 * neither), off it they come back as kept, with their unlocks */
static void lost_vegas_step(TrackSelectPlus *plus, int from, int to)
{
    if (to == LOST_VEGAS && from != LOST_VEGAS) {
        plus->kept_m = *plus->variant_m != 0, plus->kept_r = *plus->variant_r != 0;
        *plus->variant_m = 0, *plus->variant_r = 0;
    } else if (from == LOST_VEGAS && to != LOST_VEGAS) {
        *plus->variant_m = plus->kept_m && plus->unlock_m, *plus->variant_r = plus->kept_r && plus->unlock_r;
    }
}

/* port (2026-11-18): the track the step went on to when it is an added one, whose page Central opens (track_select_handoff) */
static int handoff_track = -1;
int track_select_handoff(void)
{
    const int to = handoff_track;
    handoff_track = -1;
    return to;
}
static int hand_off(int to)
{
    handoff_track = to;
    return 1;   /* this screen is done */
}

/* the item lit acted on: 0 when the screen goes on, else 1 (Done, or Best's screen said so) */
static int act(const TrackSelectInputs *in, TrackSelectState *st, DialogPointer *p, int32_t *bank, int item,
               int *segment, int16_t *best, uint8_t *pal, int *redraw, int *changed, const TrackSelectOps *ops)
{
    const int track = track_of(st);
    if (item == DONE) return 1;
    if ((item == PREV || item == NEXT) && offered(st, track) && !switches_on(st)) {   /* port: the track's variants are entries too */
        int to, variant;
        const int entry = entry_of(st);   /* port (dep59 Lunar L5): Lunar's own, its mirror the one variant */
        TrackList l;
        track_list_build(&l, edition_of(in), in->lost_vegas, lunar_list(st));
        track_select_entry(entry, entry == STOCK_TRACK_LUNAR ? *st->plus->variant_m != 0 : variant_of(st), item == PREV ? -1 : 1, &l,
                           st->plus->unlock_m, st->plus->unlock_r, &to, &variant);
        if (to >= TRACK_ADDED_FIRST) return hand_off(to);   /* port (2026-11-18): the step went on to an added track: its page */
        *st->plus->variant_m = variant == 1, *st->plus->variant_r = variant == 2 || to == STOCK_TRACK_LUNAR;
        if (st->plus->lunar != NULL) *st->plus->lunar = to == STOCK_TRACK_LUNAR;
        if (to == entry) {   /* the same entry: its art stays, the screen is drawn again */
            *redraw = 1;
            return 0;
        }
        *bank = change_track(in, st, *bank, to == STOCK_TRACK_LUNAR ? CIRCUIT : to, pal, ops);
        *redraw = 1;
        return -1;
    }
    if (item == PREV || item == NEXT) {
        TrackList l;   /* port (dep59 step 4): the edition's tracks; the standard edition's are the original's walk */
        track_list_build(&l, edition_of(in), in->lost_vegas, lunar_list(st));
        const int entry = entry_of(st);
        const int to = track_list_step(&l, (int16_t)entry, item == PREV ? -1 : 1);
        if (to >= TRACK_ADDED_FIRST) return hand_off(to);   /* port (2026-11-18): an added track has its own page */
        const int to_track = to == STOCK_TRACK_LUNAR ? CIRCUIT : to;
        if (switches_on(st)) lost_vegas_step(st->plus, track, to_track);   /* port (dep56, dep65): it has neither; the choice comes back after it */
        if (st->plus != NULL && st->plus->lunar != NULL) {   /* port (dep59 Lunar L5): onto the moon its rally, off it the choice's */
            if (to == STOCK_TRACK_LUNAR && entry != STOCK_TRACK_LUNAR && track != LOST_VEGAS) st->plus->kept_r = *st->plus->variant_r != 0;
            if (to == STOCK_TRACK_LUNAR) *st->plus->variant_r = 1;
            else if (entry == STOCK_TRACK_LUNAR && to_track != LOST_VEGAS) *st->plus->variant_r = st->plus->kept_r && st->plus->unlock_r;
            *st->plus->lunar = to == STOCK_TRACK_LUNAR;
        }
        *bank = change_track(in, st, *bank, to_track, pal, ops);
        *redraw = 1;
        return -1;
    }
    if (item == BEST) {
        ops->music_stop(ops->ctx);
        ops->music_free(ops->ctx);
        ops->free_inverse(ops->ctx);
        ops->free(ops->ctx, *bank);
        ops->fade_out(ops->ctx, 0, 0x100);
        ops->music_feed(ops->ctx);
        *best = (int16_t)ops->best_times(ops->ctx);
        if (*best) return 1;
        *bank = load_track(in, st, pal, 1, ops);
        if (!p->active) ops->pointer_move_to(ops->ctx, POINTER_X[item], POINTER_Y[item]);
        *redraw = 1;
        return -1;
    }
    if (item >= SEGMENT_1 && item < LAPS) {
        *segment = item - SEGMENT_1 + 1;
        *changed = 1;
    } else if (item == LAPS) {
        if (g16(st->config, TRACK_SELECT_RACE_TYPE) != TOURNAMENT) {
            const int choice = (g16(st->config, TRACK_SELECT_LAPS_CHOICE) + 1) % 3;
            p16(st->config, TRACK_SELECT_LAPS_CHOICE, choice);
            set_laps(st, (int16_t)choice);
            if (laps_on(st)) *st->plus->laps = 0;   /* port (dep55): the choice's count again */
        }
        *changed = 1;
    } else if (item == TRACK_SELECT_WEATHER && weather_on(st)) {
        *st->plus->weather = track_select_weather_step(*st->plus->weather, 1);
        *changed = 1;
    } else if (item == TRACK_SELECT_REVERSE && reverse_row(st)) {
        *st->plus->reverse = !*st->plus->reverse;
        *changed = 1;
    } else if (is_switch(item) && switch_turns(st, item)) {   /* port (dep56) */
        switch_toggle(st, item);
        *redraw = 1;
    } else if (item == TIME_OF_DAY && track != LOST_VEGAS && st->plus && st->plus->light_time) {
        *st->plus->light_time = track_select_light_time_step(*st->plus->light_time, 1);
        *changed = 1;
    } else if (item == TIME_OF_DAY && track != LOST_VEGAS) {
        int32_t *t = &st->time_of_day[track];
        *t = *t == 1 ? TIME_OTHER[track] : 1;
        *changed = 1;
    }
    return 0;
}

static int arrow_items(const TrackSelectInputs *in, const TrackSelectState *st, int key, int item);

/* port (dep56): the switch rows sit over the column's first item: Down from Done goes to the first of them and on to the
 * exe's first, Up from that back through them to Done. Left and Right on a row turn it (the key loop), not here. */
static int arrow_any(const TrackSelectInputs *in, const TrackSelectState *st, int key, int item)
{
    int rows[3];
    const int n = switch_rows(st, rows);
    if (n == 0) return arrow_items(in, st, key, item);
    /* the walk, top to bottom: the segments (a stretch's), the switch rows, the laps (a circuit's), the time of day, the weather, Done.
     * `below` is what stands right under the rows: a circuit's Laps; a stretch's time of day, or what its Down leads to without it */
    const int stretch = track_of(st) <= 2;
    const int below = stretch ? arrow_items(in, st, KEY_DOWN, SEGMENT_1) : arrow_items(in, st, KEY_DOWN, DONE);
    if (is_switch(item)) {
        int at = 0;
        while (at < n - 1 && rows[at] != item) at++;
        if (key == KEY_UP) return at > 0 ? rows[at - 1] : stretch ? SEGMENT_1 : DONE;
        if (key == KEY_DOWN) return at == n - 1 ? below : rows[at + 1];
        return item;
    }
    if (stretch) {
        if (key == KEY_DOWN && item == SEGMENT_1) return rows[0];
        if (key == KEY_UP && item != SEGMENT_1 && item != SEGMENT_1 + 1 && item != SEGMENT_1 + 2 && arrow_items(in, st, KEY_UP, item) == SEGMENT_1)
            return rows[n - 1];
        return arrow_items(in, st, key, item);
    }
    if (key == KEY_DOWN && item == DONE) return rows[0];
    if (key == KEY_UP && item == below && arrow_items(in, st, KEY_UP, item) == DONE) return rows[n - 1];
    return arrow_items(in, st, key, item);
}

/* port: the keys walk over a tournament's fixed rows */
static int arrow(const TrackSelectInputs *in, const TrackSelectState *st, int key, int item)
{
    int to = arrow_any(in, st, key, item);
    for (int steps = 0; fixed_row(st, to) && steps < 16; steps++) to = arrow_any(in, st, key, to);
    return fixed_row(st, to) ? item : to;
}

/* an arrow: the item it leads to (9, the time of day, skipped where there is none) */
static int arrow_items(const TrackSelectInputs *in, const TrackSelectState *st, int key, int item)
{
    const int track = track_of(st), low = track <= 2;
    int to;
    const int rev = reverse_row(st);
    if (key == KEY_LEFT) return track_select_arrow_reverse(key, item, LEFT[low][item], track_select_arrow_plus(key, item, LEFT[low][item], weather_on(st)), weather_on(st), rev);
    if (key == KEY_RIGHT) return track_select_arrow_reverse(key, item, RIGHT[low][item], track_select_arrow_plus(key, item, RIGHT[low][item], weather_on(st)), weather_on(st), rev);
    if (key == KEY_UP) {
        to = UP[low][item];
        if (to == TIME_OF_DAY && no_time_of_day(in, st, track)) to = low ? SEGMENT_1 : LAPS;
    } else {
        to = DOWN[low][item];
        if (to == TIME_OF_DAY && no_time_of_day(in, st, track)) to = DONE;
    }
    return track_select_arrow_reverse(key, item, to, track_select_arrow_plus(key, item, to, weather_on(st)), weather_on(st), rev);
}

int track_select_screen(const TrackSelectInputs *in, TrackSelectState *st, DialogPointer *p,
                        const TrackSelectOps *ops)
{
    uint8_t saved[TRACK_SELECT_CONFIG], pal[PALETTE_PUT_BYTES], black[PALETTE_PUT_BYTES];
    memcpy(saved, st->config, sizeof saved);
    const int32_t saved_m = st->plus ? *st->plus->variant_m : 0, saved_r = st->plus ? *st->plus->variant_r : 0;
    cup_conditions(st);
    const int saved_weather = weather_on(st) ? *st->plus->weather : 0;
    const int saved_reverse = st->plus && st->plus->reverse ? *st->plus->reverse : 0;
    const int saved_light_time = st->plus && st->plus->light_time ? *st->plus->light_time : 0;
    const int saved_laps = laps_on(st) ? *st->plus->laps : 0;   /* port (dep55) */
    if (st->plus && st->plus->light_time)   /* port: the art is midday whatever the exe's toggle was left at */
        for (int t = 0; t < TRACKS; t++) st->time_of_day[t] = 1;
    int quit = 0, refresh = 1, redraw = 1, changed = 0, was = 0, item = DONE, keys_armed = 1, buttons_armed = 1;
    int segment = 1;
    int16_t best = 0;
    uint32_t waited = 0;  /* the ticks summed, compared as a short */
    if (!p->active) ops->pointer_move_to(ops->ctx, POINTER_X[item], POINTER_Y[item]);
    int32_t bank = load_track(in, st, pal, 0, ops);
    if (p->active) ops->pointer_poll(ops->ctx);
    ops->pointer_mark(ops->ctx, p);
    while (!quit) {
        const int now = pointed(in, st, ops);
        if (now != item) was = item, item = now, changed = 1;
        if (redraw) {
            draw_screen(in, st, bank, item, segment, ops);
            if (refresh) {
                palette_put_clear(black);
                ops->palette_set(ops->ctx, 0, 0x100, black);
            }
            ops->select_default(ops->ctx);
            ops->pointer_hide(ops->ctx);
            ops->lock(ops->ctx);
            ops->blit_word(ops->ctx, in->screen_shape);
            ops->unlock(ops->ctx);
            ops->flip(ops->ctx);
            ops->select(ops->ctx, in->screen);
            ops->pointer_show(ops->ctx);
            if (refresh) {
                ops->pointer_mark(ops->ctx, p);
                if (p->active) ops->pointer_buttons(ops->ctx);
                ops->music_start(ops->ctx, lunar_on(st) ? LUNAR_SPEECH_NAME : MUSIC[track_of(st)]);
                ops->fade_in(ops->ctx, 0, 0x100, pal);
                ops->text_styles(ops->ctx);
                ops->music_play(ops->ctx);
                refresh = 0;
            }
            ops->delay(ops->ctx, WAIT);
            redraw = 0, changed = 0;
        }
        if (changed) {
            redraw = 1;
            draw_change(in, st, bank, was, item, ops);
            changed = 0;
        }
        if (!keys_armed) {
            waited += (uint32_t)ops->ticks(ops->ctx);
            if ((int16_t)(uint16_t)waited > 0x19) keys_armed = 1;
        }
        if (p->active) p->buttons = (int16_t)ops->pointer_buttons(ops->ctx);
        if (!p->buttons) buttons_armed = 1;
        ops->pointer_activate_if_moved(ops->ctx);
        const uint16_t key = (uint16_t)ops->key(ops->ctx);
        if (key == KEY_SPACE || key == KEY_ENTER || (p->buttons == 1 && buttons_armed)) {
            const int armed = keys_armed;
            ops->pointer_click(ops->ctx);
            if (armed) {
                ops->sound(ops->ctx, SOUND_SELECT);
                const int r = act(in, st, p, &bank, item, &segment, &best, pal, &redraw, &changed, ops);
                if (r > 0) quit = 1;
                if (r < 0) refresh = 1;
            }
            buttons_armed = 0, keys_armed = 0, waited = 0;
            ops->ticks(ops->ctx);
            ops->delay(ops->ctx, WAIT);
        } else if (key != 0 && keys_armed) {
            if (key == KEY_ESCAPE) {
                memcpy(st->config, saved, sizeof saved);
                if (st->plus) *st->plus->variant_m = saved_m, *st->plus->variant_r = saved_r;   /* port */
                if (weather_on(st)) *st->plus->weather = saved_weather;
                if (st->plus && st->plus->reverse) *st->plus->reverse = saved_reverse;
                if (st->plus && st->plus->light_time) *st->plus->light_time = saved_light_time;
                if (laps_on(st)) *st->plus->laps = saved_laps;   /* port (dep55): the custom count as it came */
                ops->sound(ops->ctx, SOUND_SELECT);
                quit = 1;
            } else if (item == LAPS && laps_on(st) && (key == KEY_LEFT || key == KEY_RIGHT)) {   /* port (dep55): the custom count */
                *st->plus->laps = track_select_laps_step(*st->plus->laps, key == KEY_LEFT ? -1 : 1);
                ops->sound(ops->ctx, SOUND_MOVE);
                redraw = 1;
            } else if (is_switch(item) && switch_turns(st, item) && (key == KEY_LEFT || key == KEY_RIGHT)) {   /* port (dep56) */
                switch_toggle(st, item);
                ops->sound(ops->ctx, SOUND_MOVE);
                redraw = 1;
            } else if (key == KEY_LEFT || key == KEY_RIGHT || key == KEY_UP || key == KEY_DOWN) {
                ops->pointer_off(ops->ctx);
                was = item;
                item = arrow(in, st, key, item);
                changed = 1;
                pointer_to_item(st, item, ops);
            }
            keys_armed = 0, waited = 0;
            ops->ticks(ops->ctx);
        } else if (key == 0) {
            keys_armed = 1;
        }
        ops->music_service(ops->ctx);
        if (!refresh && (ops->deadline_passed(ops->ctx) || (p->buttons == 2 && buttons_armed))) {
            ops->sound(ops->ctx, SOUND_SELECT);
            quit = 1;
        }
    }
    if (!best) {
        ops->music_stop(ops->ctx);
        ops->music_free(ops->ctx);
        ops->music_fade_out(ops->ctx);
        ops->fade_out(ops->ctx, 0, 0x100);
        ops->music_end(ops->ctx);
        ops->free_inverse(ops->ctx);
        ops->free(ops->ctx, bank);
    }
    ops->pointer_mark(ops->ctx, p);
    return quit;
}
