/* The race's heads-up display (00422598 from the frame draw 0044cc74): the
 * top row of times, position and lap over the view. */
#ifndef TNFS_HUD_H
#define TNFS_HUD_H

#include "game/gfx/quad.h"
#include "game/race/car.h"
#include "game/race/dash_art.h"
#include "game/race/race_state.h"

#include <stdint.h>

enum {
    HUD_START_TICKS = 300,  /* the clock counts from here (the countdown) */
    HUD_MAX_DIGITS = 10,    /* 0041e55c's buffer */
    HUD_SPEED_DIGITS = 3,
    HUD_BLANK = 10,         /* the blank digit shape, and "shown blank" */
    HUD_SPLITS = 6,
    HUD_GAP_UNSET = -99,
    HUD_LIGHTS = 5,
    HUD_BEEPS = 6           /* 00513e78..00513e82: green, then lights 3, 1, 0, 4, 2 */
};

/* 004f9a0c..004f9a14: the race clock 0041e48c splits. */
typedef struct {
    int32_t tenths;     /* 004f9a0c */
    int32_t seconds;    /* 004f9a10 */
    int32_t minutes;    /* 004f9a14 */
} HudClock;

/* 004f9a0c..004f9acf: the HUD's state, word for word. A *_shown word is
 * what is on screen now: a digit is drawn again only when it changes. */
typedef struct {
    HudClock clock;                     /* 004f9a0c */
    int32_t place;                      /* 004f9a18: the viewed car's place (0041f434) */
    int32_t mode;                       /* 004f9a1c: 0, 1, 2 pick the top row's layout */
    int32_t unknown_4f9a20[4];          /* 004f9a20..004f9a2c */
    int32_t gap_shown;                  /* 004f9a30: HUD_GAP_UNSET until the gap is first drawn */
    int32_t speed_shown[HUD_SPEED_DIGITS]; /* 004f9a34: red digits, HUD_BLANK for a blank */
    int32_t unknown_4f9a40;
    int32_t tenths_shown;               /* 004f9a44 */
    int32_t seconds_shown;              /* 004f9a48 */
    int32_t minutes_shown;              /* 004f9a4c */
    int32_t unknown_4f9a50[6];          /* 004f9a50..004f9a64 */
    int32_t place_shown;                /* 004f9a68 */
    int32_t distance_tens_shown;        /* 004f9a6c: HUD_GAP_UNSET until first drawn (and after the gap) */
    int32_t distance_ones_shown;        /* 004f9a70 */
    int32_t unknown_4f9a74;
    int32_t lap_shown;                  /* 004f9a78: HUD_GAP_UNSET until first drawn (and after the gap) */
    int32_t gear_shown;                 /* 004f9a7c */
    int32_t unknown_4f9a80[3];          /* 004f9a80..004f9a88 */
    int32_t lost;                       /* 004f9a8c: the 'lost' shape goes over the top row */
    int32_t redraw;                     /* 004f9a90 */
    int32_t lights_until;               /* 004f9a94: the tick the start lights were last drawn + 10 */
    int32_t waiting;                    /* 004f9a98: only the 'wait' shape is drawn */
    int32_t strip_dirty;                /* 004f9a9c: the top strip is cleared before the lights */
    int32_t split_shown[HUD_SPLITS];    /* 004f9aa0 */
    int32_t split[HUD_SPLITS];          /* 004f9ab8: 0..2 times in ticks, 3..5 counts */
    int32_t order;                      /* port: the viewed car's place among all cars, police and traffic too (car_places' count) */
} HudState;

/* 0041e48c: ticks (60 a second) past HUD_START_TICKS into minutes, seconds
 * and tenths; 0 before. */
void hud_clock_split(HudClock *clock, int32_t ticks);

/* 0041e364: 004f9a24 = 1, the view's box cleared on the next 00421160. */
void hud_clear_request(HudState *hud);

/* 0041e230: every *_shown word to HUD_GAP_UNSET (so all is drawn again),
 * 004f9a2c and the split_shown words 0, lights_until 0x7d000. */
void hud_reset(HudState *hud);

/* What 0041e3f4 reads besides the HUD's own. */
typedef struct {
    int32_t unknown_4c5390;         /* 1: the clip waits on 004f9a24 / 004f9a28 */
    int32_t high_res;               /* 004fa0c0 */
    int32_t width, height;          /* 0051201c, 00512020 */
    int32_t surface_w, surface_h;   /* 004c78b4, 004c78b8, for 0047383c */
} HudViewClipInputs;

/* 0041e3f4: with 004c5390 == 1, the screen (0, 0, width x height) when
 * 004f9a24 is set, else when 004f9a28 is set the box (0, 0x1c0 high / 0xb4
 * low, width x height) and 004f9a28 = 0, else nothing; otherwise the box
 * (0, 0, width x 0x1c0 high / 0xb4 low). All through 0044987c. */
void hud_view_clip(QuadTarget *t, HudState *hud, const HudViewClipInputs *in);

/* 0041e794: ticks (as hud_clock_split, into hud->clock) as mm:ss.t in the
 * grey digits (dash->grey_shown, 005138a4): minutes at x, seconds 2 steps
 * + space on, tenths 2 steps + space further. */
void hud_draw_time(const QuadTarget *t, HudState *hud, uint8_t *const *grey, int32_t ticks, int32_t x, int32_t y,
                   int32_t step, int32_t space);

/* 0041e55c: `value` in `digits` digits, the most significant first, each
 * shape digit_shapes[d] drawn opaque (00473764) at x + i * step, y. The
 * original overruns its buffer past 10 digits and reads before the table
 * for a negative value; the port draws nothing then. */
void hud_draw_number(const QuadTarget *t, uint8_t *const *digit_shapes, int32_t value, int32_t x, int32_t y,
                     int32_t step, int32_t digits);

/* 0041e5ec: as hud_draw_number, but leading zeros (not the last digit)
 * are drawn with digit_shapes[14] (the yellow blank, table + 0x38). */
void hud_draw_number_blank(const QuadTarget *t, uint8_t *const *digit_shapes, int32_t value, int32_t x, int32_t y,
                           int32_t step, int32_t digits);

/* Where a HUD number goes: its first digit and the step to the next. */
typedef struct {
    int32_t x, y, step;
} HudPlace;

/* 0041e8d0: ticks (0 past 1200) as seconds (two digits) and tenths (one)
 * with hud_draw_number_blank and the yellow digits, at `high` (004fa0c0
 * set; the tenths 8 pixels past the seconds) or `low` (2 pixels past). */
void hud_draw_seconds(const QuadTarget *t, uint8_t *const *yellow, int32_t ticks, int32_t high_res, HudPlace high,
                      HudPlace low);

/* 0041e9a0 (top row layout 2): each split that changed since shown,
 * redrawn: 0..2 as seconds and tenths (hud_draw_seconds), 3..5 in three
 * yellow digits, leading zeros blank (in the order 3, 5, 4). */
void hud_draw_splits(const QuadTarget *t, HudState *hud, uint8_t *const *yellow, int32_t high_res);

/* 0041f2a8: the gap to the rival (RaceSplits.gap, ticks) as m:ss.t in
 * yellow digits at x (minutes), x + step + space (seconds), then the
 * tenths a further 2 steps + space on. While hud->gap_shown is
 * HUD_GAP_UNSET the 'splt' shape and the sign are drawn first at their
 * own places (yellow 'mnus' for a gap >= 0, 'plus' below); the sign again
 * when it changes; the digits only when the gap changes. The clock words
 * are left holding the gap's minutes, seconds and tenths. */
void hud_draw_gap(const QuadTarget *t, HudState *hud, const DashArt *dash, int32_t gap, int32_t x, int32_t y,
                  int32_t step, int32_t space);

/* 0041f044 (a race without laps): the distance left, (loop_nodes - node)
 * x 0x30 (race_length.h) / 1600 (miles) or / 1000 (km) + 1 tenths, 0 at or past
 * the end, as tens at x and ones at x + 2 step + space ... (see hud.c);
 * the 'mile' shape first while the tens were never shown. */
void hud_draw_distance(const QuadTarget *t, HudState *hud, const DashArt *dash, const Car *car, const RaceState *race,
                       int16_t kmh, int32_t x, int32_t y, int32_t step, int32_t space);

/* 0041f1cc (a circuit): the car's lap (at most race->laps_setting) in one
 * digit after a blank or two at x, and race->laps at laps_x, laps_y; the
 * 'lap#' shape first while the lap was never shown. */
void hud_draw_lap(const QuadTarget *t, HudState *hud, const DashArt *dash, const Car *car, const RaceState *race,
                  int32_t x, int32_t y, int32_t step, int32_t laps_x, int32_t laps_y);

/* 0041ec88: the start lights, before the clock runs (00421e40 below tick
 * 0x168). The top strip first when hud->strip_dirty (flat fill of 320 x 16,
 * or 640 x 32 at high resolution, in `strip_colour`, 0050b7b4). Before tick
 * 300: three red then two yellow lights 0x41 (0x82) apart at y 0 (1), lit
 * up to tick / 60, else dark; from 300 five green. A light's beep word is
 * cleared when it is lit (the original's sound call 0044372c is empty).
 * hud->lights_until = tick + 10. */
void hud_draw_start_lights(const QuadTarget *t, HudState *hud, const DashArt *dash, int16_t beeps[HUD_BEEPS],
                           int32_t tick, int32_t high_res, uint32_t strip_colour);

/* port: the start lights are on the strip at `tick`: from their first draw (lights_until = tick + 10) until
 * hud_keys draws the labels over them, lights_until below the tick, ten ticks after the last draw. The speed and
 * time are drawn over them from tick 0x169, the lights stay until then. hud_reset's 0x7d000 is not. */
int hud_start_lights_drawn(const HudState *hud, int32_t tick);

/* 00420370: with hud->redraw set and past tick 0x167, the top row's fixed
 * shapes at their places and the record to beat: 'stat'; layout 1 'rtet',
 * the circuit record (race->records + 0xea + track x 0xa6b, + record_slot
 * x 0x186 on a circuit) as a grey time, 'splt' and the sign ('mnus' for a
 * gap below 0); layout 0 'segt', 'mile' / 'lap#' when no gap is showing
 * (gap_ticks < 1) else 'splt' and the sign, the stage record (records +
 * track x 0xa6b + track_variant x 0x27) or race->best_lap on a circuit;
 * layout 2 'acct' and the splits; below layout 2 'head' (race types 0, 1)
 * or 'sing'; then hud_reset and strip_dirty. Otherwise the top strip is
 * filled with strip_colour. */
void hud_draw_labels(const QuadTarget *t, HudState *hud, const DashArt *dash, const RaceState *race, int32_t gap,
                     int32_t gap_ticks, int32_t high_res, uint32_t strip_colour);

/* 0041e6bc: from race tick 0x186, the race time `ticks` (as
 * hud_clock_split) in yellow: minutes (2 digits) at x, seconds (2) 2 steps
 * + space on, tenths (1) 2 steps + space further, each only when it differs
 * from what is shown; then, when a best lap was set (race->best_lap_set,
 * cleared here), the labels again (hud->redraw = 1, hud_draw_labels). */
void hud_draw_race_time(const QuadTarget *t, HudState *hud, const DashArt *dash, RaceState *race, int32_t gap,
                        int32_t gap_ticks, int32_t high_res, uint32_t strip_colour, int32_t ticks, int32_t x,
                        int32_t y, int32_t step, int32_t space);

/* 00440ba4: where a car is in the race: 1 before the start (node < 12, or
 * lap < 1 on a circuit), 2 past the end (node > loop_nodes, lap > laps), 0
 * racing. */
int32_t hud_race_stage(const RaceState *race, const Car *car);

/* 0041f434: the viewed car's place (hud->place) in one yellow
 * digit at x, y when it changed (place_shown). Finished: 1 + the racers
 * that finished before it. Race type 0: 1 ahead of the rival (gap >= 1),
 * else 2. Otherwise from by_progress (last first): each slot's place into
 * car_places and the record one on (players[slot + 1] +0, as 00440c30;
 * the port skips slot 8's, past the records); type 1: 1 ahead of the other
 * human, else 2; other types the racers ahead + 1 (the police and the traffic
 * do not count; hud->order keeps car_count - index). The viewed
 * car's place goes to players[viewed + 1] +0 as well. */
void hud_draw_place(const QuadTarget *t, HudState *hud, const DashArt *dash, RaceState *race, int32_t gap, int32_t x,
                    int32_t y, int32_t step);

/* 00421e40: the top row for `car` (the followed car). With hud->waiting
 * only 'wait'. Before tick 0x168 the start lights; from 0x169 with
 * hud->redraw set, by hud->mode and resolution: speed, gear and place
 * (modes below 2), the race time (the tick; a finished stage's end, a lap's
 * end on a circuit or for 240 ticks the last lap's time; plus the earlier
 * stages' times in mode 1), then the gap (mode 1, or mode 0 while a gap is
 * showing), the distance or the lap (mode 0), the splits (mode 2); then
 * 'lost' when hud->lost. See hud.c for the places. */
void hud_draw_top_row(const QuadTarget *t, HudState *hud, const DashArt *dash, RaceState *race, const Car *car,
                      int16_t kmh, int32_t high_res, uint32_t strip_colour);

/* 0041ee8c: the followed car's speed in three red digits (dash->red) at
 * x + i * step, y, leading zeros blank (dash->red[HUD_BLANK]) but the last:
 * |forward speed| (+0x68 while race->viewed < race->humans, else the
 * computer speed +0x15c) x 2.24 (mph) or x 3.6 (km/h), rounded,
 * whole units. The original reads before the table for the most negative
 * speed; the port draws nothing then. */
void hud_draw_speed(const QuadTarget *t, HudState *hud, const DashArt *dash, const Car *car, const RaceState *race,
                    int16_t kmh, int32_t x, int32_t y, int32_t step);

/* 0041efb4: the gear in a yellow shape at x, y, drawn only when it differs
 * from hud->gear_shown: the car's gear (+0x3ed) while race->viewed <
 * race->humans, else how many of the PDN's speeds (+0x308, up to 6, in
 * turn) the computer speed (+0x15c) is past. 0.. 'yel1'.. (dash->yellow[1
 * + gear]), -1 'yeln', below 'yelr'. */
void hud_draw_gear(const QuadTarget *t, HudState *hud, const DashArt *dash, const Car *car, const RaceState *race,
                   int32_t x, int32_t y);

#endif
