/* What track_select.c (the state and the keys) and track_select_draw.c (the page) share. */
#ifndef TNFS_TRACK_SELECT_PRIVATE_H
#define TNFS_TRACK_SELECT_PRIVATE_H

#include "game/frontend/track_select.h"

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

int16_t ts_g16(const uint8_t *config, int at);
int ts_track_of(const TrackSelectState *st);
int ts_variant_of(const TrackSelectState *st);
int ts_cup_race(const TrackSelectState *st, TrackSelectRace *out);
int ts_cup_free(const TrackSelectState *st);
int ts_light_time_shown(const TrackSelectState *st);
int ts_one_time(int track);
int ts_no_time_of_day(const TrackSelectInputs *in, const TrackSelectState *st, int track);
int ts_weather_on(const TrackSelectState *st);
int ts_switches_on(const TrackSelectState *st);
int ts_switch_rows(const TrackSelectState *st, int rows[3]);
int ts_switch_y(const TrackSelectState *st, int item);
int ts_switch_value(const TrackSelectState *st, int item);
int ts_reverse_row(const TrackSelectState *st);
const char *ts_weather_text(int weather);
int ts_laps_on(const TrackSelectState *st);
void ts_draw_screen(const TrackSelectInputs *in, const TrackSelectState *st, int32_t bank, int item,
                    int segment, const TrackSelectOps *ops);
void ts_draw_change(const TrackSelectInputs *in, const TrackSelectState *st, int32_t bank, int was, int item,
                    const TrackSelectOps *ops);

#endif
