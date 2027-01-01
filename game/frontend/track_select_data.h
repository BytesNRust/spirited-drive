/* The track select screen's tables: files, music, texts, item neighbours and boxes. Included once, by track_select.c, after its enum (TRACKS, ITEMS):
 * split out of track_select.c, no change. */
#pragma once

/* the tracks' files (0046751c) and music (00467540) */
static const char *const TRACK_FILE[TRACKS] = { "citysel", "coastsel", "alpsel", "rustsel", "autsel",
                                               "brunsel", "vertsel", "tropsel", "lostsel" };
static const char *const MUSIC[TRACKS] = { "city.eas", "coastal.eas", "alpine.eas", "loop1.eas", "loop2.eas",
                                          "goldrash.eas", "loop3.eas", "industri.eas", "loopx.eas" };
/* the time of day past midday per track (00467594) */
static const int32_t TIME_OTHER[TRACKS] = { 0, 2, 2, 2, 0, 2, 2, 2, 2 };
/* where the pointer goes per item (004674f4, 00467508) */
static const int16_t POINTER_X[ITEMS] = { 38, 231, 390, 568, 256, 256, 256, 80, 0, 80, 80, 340, 60, 60, 60 };
static const int16_t POINTER_Y[ITEMS] = { 455, 455, 455, 455, 275, 205, 119, 380, 0, 404, 428, 428, 0, 0, 0 };   /* the switch rows': switch_y */
/* the arrows' moves per item, past the first three tracks and on them */
static const int16_t UP[2][ITEMS] = { { 9, 9, 9, 9, 9, 9, 9, 0, 0, 7, 9, 9, 0, 0, 0 }, { 9, 9, 9, 9, 5, 6, 0, 0, 0, 4, 9, 9, 0, 0, 0 } };
static const int16_t DOWN[2][ITEMS] = { { 7, 7, 7, 7, 9, 9, 9, 9, 0, 0, 0, 0, 0, 0, 0 }, { 6, 6, 6, 6, 9, 4, 5, 0, 0, 0, 0, 0, 0, 0, 0 } };
static const int16_t LEFT[2][ITEMS] = { { 3, 0, 1, 2, 9, 9, 9, 3, 0, 3, 3, 3, 0, 0, 0 }, { 3, 0, 1, 2, 0, 0, 0, 0, 0, 3, 3, 3, 0, 0, 0 } };
static const int16_t RIGHT[2][ITEMS] = { { 1, 2, 3, 0, 9, 9, 9, 2, 0, 2, 2, 2, 0, 0, 0 }, { 1, 2, 3, 0, 2, 2, 2, 0, 0, 2, 2, 2, 0, 0, 0 } };
/* the segments' boxes per track: x (00467684, 00467696), y from and to (00467618, 0046764e) */
static const int16_t SEGMENT_X0[TRACKS] = { 228, 213, 212, 213, 213, 213, 213, 213, 213 };
static const int16_t SEGMENT_X1[TRACKS] = { 301, 301, 300, 301, 301, 301, 301, 301, 301 };
static const int16_t SEGMENT_Y0[3 * TRACKS] = { 209, 142, 67, 245, 164, 78, 211, 121, 32, 500, 500, 500, 500, 500,
                                                500, 500, 500, 500, 500, 500, 500, 500, 500, 500, 500, 500, 500 };
static const int16_t SEGMENT_Y1[3 * TRACKS] = { 288, 208, 141, 323, 244, 163, 313, 210, 120, 520, 520, 520, 520,
                                                520, 520, 520, 520, 520, 520, 520, 520, 520, 520, 520, 520, 520,
                                                520 };
/* 004baef8: a tournament's car per track */
static const int16_t TOURNAMENT_CAR[TRACKS] = { 0, 3, 6, 0, 3, 3, 6, 6, 7 };
