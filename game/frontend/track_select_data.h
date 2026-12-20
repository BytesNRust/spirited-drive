/* The track select screen's tables: files, music, texts, item neighbours and boxes. Included once, by track_select.c, after its enum (TRACKS, ITEMS):
 * split out of track_select.c, no change. */
#pragma once

/* the tracks' files (0046751c) and music (00467540) */
static const char *const TRACK_FILE[TRACKS] = { "citysel", "coastsel", "alpsel", "rustsel", "autsel",
                                               "brunsel", "vertsel", "tropsel", "lostsel" };
static const char *const MUSIC[TRACKS] = { "city.eas", "coastal.eas", "alpine.eas", "loop1.eas", "loop2.eas",
                                          "goldrash.eas", "loop3.eas", "industri.eas", "loopx.eas" };
/* the first three tracks' lengths, whole then by segment (00467564, 004675d0), the others' (004675b8, 00467600) */
static const char *const MILES_SEGMENTED[12] = { "16.0 miles", "5.2 miles", "4.7 miles", "6.1 miles",
                                                 "15.2 miles", "5.2 miles", "5.0 miles", "5.0 miles",
                                                 "18.1 miles", "5.7 miles", "6.4 miles", "6.0 miles" };
static const char *const KM_SEGMENTED[12] = { "25.5 km", "8.3 km", "7.5 km", "9.7 km", "24.1 km", "8.3 km",
                                              "7.9 km", "7.9 km", "28.8 km", "9.1 km", "10.2 km", "9.5 km" };
static const char *const MILES[6] = { "1.5 miles", "3.0 miles", "3.0 miles", "3.0 miles", "3.0 miles",
                                      "3.0 miles" };
static const char *const KM[6] = { "2.4 km", "4.9 km", "4.9 km", "4.9 km", "4.9 km", "4.9 km" };
/* the time of day lit (0046743c) and not (00467448); the one past midday per track (00467594) */
static const char *const TIME_LIT[3] = { "morl", "midl", "evel" };
static const char *const TIME_DIM[3] = { "mord", "midd", "eved" };
/* the night's label, in the text font: where the weather's value stands (0xc3), on the time row (0x184 is its top) */
#define NIGHT_LABEL "Night"
enum { NIGHT_LABEL_X = 0xc3, NIGHT_LABEL_Y = 0x185, NIGHT_WORD_LIGHT = 420, NIGHT_MARGIN = 3, NIGHT_SHADOW = 7, NIGHT_GRAIN = 24 };   /* a word texel: r+g+b above this */
static const int32_t TIME_OTHER[TRACKS] = { 0, 2, 2, 2, 0, 2, 2, 2, 2 };
/* the items lit and not */
static const char *const LIT[8] = { "donl", "prel", "nexl", "besl", "ssg1", "ssg2", "ssg3", "lapl" };
static const char *const DIM[4] = { "dond", "pred", "nexd", "besd" };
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
