/* What light_track.c (the lines, their grammar and reading) and light_track_write.c (changing them) share; nothing else includes it. */
#ifndef TNFS_EDITOR_LIGHT_TRACK_INTERNAL_H
#define TNFS_EDITOR_LIGHT_TRACK_INTERNAL_H
#include "light_track.h"

enum { WORD = 48, MAX_WORDS = 20, K_TIME = LT_BAD + 1, K_TRACK };   /* kinds the panel does not edit but the file model must know */

typedef struct { char w[MAX_WORDS][WORD]; int n; } Words;

int light_track_fail(char *why, size_t cap, const char *text);
// the words of a line before its comment; 0 when there are more than MAX_WORDS or a word is longer than WORD - 1
int light_track_split(const char *text, Words *out);
int light_track_is_hex6(const char *s);
// a strip's words, or NULL when the mask is not one the file can say
const char *light_track_strip_text(unsigned mask, char *buf, size_t cap);
const char *light_track_parse_paint(const Words *w, unsigned nodes, LightTrackPaint *out);
// Sets kind, time and why of every line, with the rules of the game's parser. 1 when the memory was enough.
int light_track_classify(LightTrack *f);
int light_track_push_line(LightTrack *f, const char *text, size_t len);
int light_track_nth(const LightTrack *f, int time, int kind, int i);

#endif
