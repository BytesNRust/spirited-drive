/* The track screen (track_select.h), drawn: the art, the texts, the rows and a change of item. */
#include "game/frontend/track_select.h"
#include "game/frontend/track_select_private.h"
#include "game/frontend/ui_kit.h"
#include "game/race/psx_lgs.h"
#include "game/race/weather.h"
#include "game/sys/port_settings.h"
#include "game/sys/text.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the first three tracks' lengths, whole then by segment (00467564, 004675d0), the others' (004675b8, 00467600) */
static const char *const MILES_SEGMENTED[12] = { "16.0 miles", "5.2 miles", "4.7 miles", "6.1 miles",
                                                 "15.2 miles", "5.2 miles", "5.0 miles", "5.0 miles",
                                                 "18.1 miles", "5.7 miles", "6.4 miles", "6.0 miles" };
static const char *const KM_SEGMENTED[12] = { "25.5 km", "8.3 km", "7.5 km", "9.7 km", "24.1 km", "8.3 km",
                                              "7.9 km", "7.9 km", "28.8 km", "9.1 km", "10.2 km", "9.5 km" };
static const char *const MILES[6] = { "1.5 miles", "3.0 miles", "3.0 miles", "3.0 miles", "3.0 miles",
                                      "3.0 miles" };
static const char *const KM[6] = { "2.4 km", "4.9 km", "4.9 km", "4.9 km", "4.9 km", "4.9 km" };
/* the time of day lit (0046743c) and not (00467448) */
static const char *const TIME_LIT[3] = { "morl", "midl", "evel" };
static const char *const TIME_DIM[3] = { "mord", "midd", "eved" };
/* the night's label, in the text font: where the weather's value stands (0xc3), on the time row (0x184 is its top) */
#define NIGHT_LABEL "Night"
enum { NIGHT_LABEL_X = 0xc3, NIGHT_LABEL_Y = 0x185, NIGHT_WORD_LIGHT = 420, NIGHT_MARGIN = 3, NIGHT_SHADOW = 7, NIGHT_GRAIN = 24 };   /* a word texel: r+g+b above this */
/* the items lit and not */
static const char *const LIT[8] = { "donl", "prel", "nexl", "besl", "ssg1", "ssg2", "ssg3", "lapl" };
static const char *const DIM[4] = { "dond", "pred", "nexd", "besd" };

/* the time-of-day art lit: the console version time's (the art itself stays midday), else the exe's per-track value */
static int time_art(const TrackSelectState *st, int track)
{
    const int shown = ts_light_time_shown(st);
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
    if (!(ts_cup_free(st) && st->plus->light_time) && ts_cup_race(st, &race)) {   /* port: held: the art's word wiped and written shaded */
        word_label(ops->shape(ops->ctx, bank, tag), race.light_time == LIGHT_TIME_NIGHT ? NIGHT_LABEL : WORD[art], TEXT_DIM, st, ops);
        return;
    }
    if (ts_light_time_shown(st) != LIGHT_TIME_NIGHT) {
        masked(bank, tag, ops);
        return;
    }
    word_label(ops->shape(ops->ctx, bank, tag), NIGHT_LABEL, tags == TIME_LIT, st, ops);
}

static void masked(int32_t bank, const char *tag, const TrackSelectOps *ops)
{
    ops->blit_masked(ops->ctx, ops->shape(ops->ctx, bank, tag));
}

static void plain(int32_t bank, const char *tag, const TrackSelectOps *ops)
{
    ops->blit(ops->ctx, ops->shape(ops->ctx, bank, tag));
}

/* the laps row's value: the custom count when one is set, else the choice's */
static int laps_shown(const TrackSelectState *st)
{
    TrackSelectRace r;
    if (ts_cup_race(st, &r)) return r.laps;
    return ts_laps_on(st) && *st->plus->laps > 0 ? *st->plus->laps : ts_g16(st->config, TRACK_SELECT_LAPS);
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
    const int track = ts_track_of(st);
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
    if (st->plus && ts_variant_of(st) != 0 && !ts_switches_on(st))   /* port: the variant's name, with the game's text routine */
        ops->text_shadowed(ops->ctx, ts_variant_of(st) == 1 ? "Mirror" : "Rally", VARIANT_X, VARIANT_Y);
    TrackSelectRace race;
    const int in_cup = ts_cup_race(st, &race);
    if (in_cup) {   /* port: why the rows below are fixed */
        char line[64];
        const char *const before = strlen(st->plus->cup->name) <= CUP_NAME_ROOM ? "TOURNAMENT - " : "";   /* a long name has no room for both */
        snprintf(line, sizeof line, "%s%s: RACE %d OF %d", before, st->plus->cup->name, race.number, race.races);
        ops->text_select(ops->ctx, 1);
        ops->text_shadowed(ops->ctx, line, CUP_X, CUP_Y);
        ops->text_select(ops->ctx, 0);
    }
    const UiRowOps row = { (void *)ops, row_select, row_text };
    if (ts_weather_on(st)) {   /* port: the weather row, in the game's text like the laps */
        if (st->plus->weather_held) ui_label_value_held_row(&row, "Weather", ts_weather_text(0), WEATHER_X, WEATHER_VALUE_X, WEATHER_Y);
        else if (in_cup && !ts_cup_free(st)) ui_label_value_held_row(&row, "Weather", ts_weather_text(race.weather), WEATHER_X, WEATHER_VALUE_X, WEATHER_Y);
        else ui_label_value_row(&row, "Weather", ts_weather_text(*st->plus->weather), WEATHER_X, WEATHER_VALUE_X, WEATHER_Y, item == TRACK_SELECT_WEATHER);
    }
    int rows[3];
    const int switches = ts_switch_rows(st, rows);
    static const char *const SWITCH_NAME[3] = { "Mirror", "Reverse", "Rally" };
    for (int i = 0; i < switches; i++) {   /* port (dep56): the variants as switches, in the game's text like the weather */
        const char *const name = SWITCH_NAME[rows[i] - TRACK_SELECT_MIRROR], *const value = ts_switch_value(st, rows[i]) ? "On" : "Off";
        if (in_cup) ui_label_value_held_row(&row, name, value, SWITCH_X, SWITCH_VALUE_X, ts_switch_y(st, rows[i]));
        else ui_label_value_row(&row, name, value, SWITCH_X, SWITCH_VALUE_X, ts_switch_y(st, rows[i]), item == rows[i] && !st->plus->variants_locked);   /* fixed: never lit */
    }
    if (ts_reverse_row(st)) {   /* port: the way round, in the game's text like the weather */
        ui_label_value_row(&row, "Reverse", *st->plus->reverse ? "On" : "Off", REVERSE_X, REVERSE_VALUE_X, WEATHER_Y, item == TRACK_SELECT_REVERSE);
    }
    if (track < 3) {
        snprintf(text, sizeof text, "bsg%d", segment);
        plain(bank, text, ops);
        snprintf(text, sizeof text, "ssg%d", segment);
        plain(bank, text, ops);
    }
}

void ts_draw_screen(const TrackSelectInputs *in, const TrackSelectState *st, int32_t bank, int item,
                        int segment, const TrackSelectOps *ops)
{
    const int track = ts_track_of(st);
    ops->select(ops->ctx, in->screen);
    plain(bank, "bgnd", ops);
    if (!ts_no_time_of_day(in, st, track)) time_masked(bank, TIME_DIM, st, track, ops);
    draw_texts(in, st, bank, item, segment, ops);
    if (item < 8) {
        masked(bank, LIT[item], ops);
    } else if (item == TIME_OF_DAY && track != LOST_VEGAS) {
        masked(bank, "timl", ops);
        time_masked(bank, TIME_LIT, st, track, ops);
    }
}

/* a change of item: the old one dimmed, the new one lit (no flip until the redraw) */
void ts_draw_change(const TrackSelectInputs *in, const TrackSelectState *st, int32_t bank, int was, int item,
                        const TrackSelectOps *ops)
{
    const int track = ts_track_of(st);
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
        snprintf(text, sizeof text, "%d", ts_g16(st->config, TRACK_SELECT_LAPS));  /* and never drawn */
    } else if (was == TIME_OF_DAY && track != LOST_VEGAS) {
        masked(bank, "timd", ops);
        time_masked(bank, TIME_DIM, st, track, ops);
    }
    ops->text_select(ops->ctx, 1);
    if (item < BEST) {
        plain(bank, LIT[item], ops);
    } else if (item < 8) {
        masked(bank, LIT[item], ops);
        if (item == LAPS) snprintf(text, sizeof text, "%d", ts_g16(st->config, TRACK_SELECT_LAPS));
    } else if (item == TIME_OF_DAY && track != LOST_VEGAS) {
        masked(bank, "timl", ops);
        time_masked(bank, TIME_LIT, st, track, ops);
    }
}
