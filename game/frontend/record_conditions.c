/* port: see record_conditions.h. */
#include "game/frontend/record_conditions.h"

#include "game/sys/extras_marks.h"

#include <stdio.h>
#include <string.h>

void record_conditions_lines(RecordMarks m, char *first, char *second, int size)
{
    static const char *const WEATHER[4] = { "CLR", "FOG", "RAIN", "STRM" };   /* four letters at most */
    static const char *const TIME[4] = { "DAY", "DAWN", "DUSK", "NGT" };
    static const char *const LEVEL[3] = { "ORIGINAL", "EASY", "HARD" };
    if (!(m.weather & RECORD_MARK_KNOWN)) {
        snprintf(first, (size_t)size, "-");
        snprintf(second, (size_t)size, "%s", "");
        return;
    }
    const int kind = m.weather & RECORD_WEATHER_KIND;
    const char *weather = m.weather & RECORD_WEATHER_SNOW ? "SNOW" : m.weather & RECORD_WEATHER_WET ? "WET" : kind < 4 ? WEATHER[kind] : "?";
    const int t = m.time & 0x0f;
    const int rivals = m.difficulty & 3, police = m.difficulty >> 2 & 3, traffic = m.difficulty >> 4 & 3;
    snprintf(first, (size_t)size, "%s %s", weather, t < 4 ? TIME[t] : "?");
    snprintf(second, (size_t)size, "%s", rivals == police && police == traffic && rivals < 3 ? LEVEL[rivals] : "MIXED");
}

/* the two lines (the second "" for one) at num/den: their block `wide`, the lines centred on each other from `left`, the block's letters
 * centred on those of the row of full-size text drawn at `row_y` */
static int32_t block_width(const char *first, const char *second, int32_t num, int32_t den, const ConditionsPen *pen)
{
    const int32_t w1 = pen->width(pen->ctx, first, num, den), w2 = second[0] != '\0' ? pen->width(pen->ctx, second, num, den) : 0;
    return w1 > w2 ? w1 : w2;
}

static void block_draw(const char *first, const char *second, int32_t left, int32_t row_y, int32_t num, int32_t den, const ConditionsPen *pen)
{
    const int two = second[0] != '\0';
    const int32_t w1 = pen->width(pen->ctx, first, num, den), w2 = two ? pen->width(pen->ctx, second, num, den) : 0;
    const int32_t wide = w1 > w2 ? w1 : w2;
    int32_t row_top, row_bottom, t1, b1, t2 = 0, b2 = 0;
    pen->ink(pen->ctx, "X", 1, 1, &row_top, &row_bottom);   /* the row's capitals */
    pen->ink(pen->ctx, first, num, den, &t1, &b1);
    if (two) pen->ink(pen->ctx, second, num, den, &t2, &b2);
    const int32_t height = (b1 - t1) + (two ? RECORD_CONDITIONS_GAP + (b2 - t2) : 0);
    const int32_t y1 = row_y + (row_top + row_bottom - height) / 2 - t1;   /* the block's letters on the middle of the row's */
    pen->text(pen->ctx, first, left + (wide - w1) / 2, y1, num, den);
    if (two) pen->text(pen->ctx, second, left + (wide - w2) / 2, y1 + b1 + RECORD_CONDITIONS_GAP - t2, num, den);
}

void record_conditions_draw(RecordMarks m, int32_t right, int32_t row_y, int32_t num, int32_t den, const ConditionsPen *pen)
{
    char first[16], second[16];
    record_conditions_lines(m, first, second, sizeof first);
    block_draw(first, second, right - block_width(first, second, num, den, pen), row_y, num, den, pen);
}

static const int32_t SIZES[][2] = { { 1, 2 }, { 2, 5 }, { 1, 3 } };
enum { SIZE_COUNT = sizeof SIZES / sizeof SIZES[0], TAGS_GAP = 6, WORDS = 24 };

static const struct {
    int mark;
    const char *word;
} CHEAT_WORDS[] = { { EXTRAS_MARK_NITRO, "NITRO" }, { EXTRAS_MARK_EXPLODE, "EXPLODE" }, { EXTRAS_MARK_TURBO, "TURBO" }, { EXTRAS_MARK_LUNAR, "LUNAR" }, { EXTRAS_MARK_NO_TUMBLE, "NO FLIP" } };

int record_cheat_lines(int cheats, char *first, char *second, int size)
{
    const char *on[5];
    int n = 0;
    for (size_t i = 0; i < sizeof CHEAT_WORDS / sizeof CHEAT_WORDS[0]; i++)
        if (cheats & CHEAT_WORDS[i].mark) on[n++] = CHEAT_WORDS[i].word;
    snprintf(first, (size_t)size, "%s%s%s", n > 0 ? on[0] : "", n > 1 ? " " : "", n > 1 ? on[1] : "");
    snprintf(second, (size_t)size, "%s%s%s%s%s", n > 2 ? on[2] : "", n > 3 ? " " : "", n > 3 ? on[3] : "", n > 4 ? " " : "", n > 4 ? on[4] : "");
    return n;
}

/* one or two blocks side by side (the second's lines "" for one block), centred on `centre`, at the largest size that fits `room` */
static void tags_fit(char one[2][WORDS], char two[2][WORDS], int32_t centre, int32_t room, int32_t row_y, const ConditionsPen *pen)
{
    const int beside = two[0][0] != '\0';
    int s = 0;
    int32_t w1, w2, wide;
    for (;;) {
        w1 = block_width(one[0], one[1], SIZES[s][0], SIZES[s][1], pen);
        w2 = beside ? block_width(two[0], two[1], SIZES[s][0], SIZES[s][1], pen) : 0;
        wide = w1 + (beside ? TAGS_GAP + w2 : 0);
        if (wide <= room || s + 1 == SIZE_COUNT) break;
        s++;
    }
    block_draw(one[0], one[1], centre - wide / 2, row_y, SIZES[s][0], SIZES[s][1], pen);
    if (beside) block_draw(two[0], two[1], centre - wide / 2 + w1 + TAGS_GAP, row_y, SIZES[s][0], SIZES[s][1], pen);
}

void record_cheat_draw(int cheats, int32_t centre, int32_t room, int32_t row_y, const ConditionsPen *pen)
{
    char words[2][WORDS], none[2][WORDS] = { "", "" };
    if (record_cheat_lines(cheats, words[0], words[1], sizeof words[0]) == 0) return;
    tags_fit(words, none, centre, room, row_y, pen);
}

void record_tags_draw(int cheats, RecordMarks m, int32_t centre, int32_t room, int32_t row_y, const ConditionsPen *pen)
{
    char words[2][WORDS], field[2][WORDS], none[2][WORDS] = { "", "" };
    const int cheated = record_cheat_lines(cheats, words[0], words[1], sizeof words[0]);
    if (record_field_lines(m, field[0], field[1], sizeof field[0]) == 0) record_cheat_draw(cheats, centre, room, row_y, pen);
    else if (cheated == 0) tags_fit(field, none, centre, room, row_y, pen);
    else tags_fit(words, field, centre, room, row_y, pen);
}

int32_t record_cheat_draw_before(int cheats, int32_t right, int32_t row_y, int32_t num, int32_t den, const ConditionsPen *pen)
{
    char first[WORDS], second[WORDS];
    if (record_cheat_lines(cheats, first, second, sizeof first) == 0) return right;
    const int32_t left = right - block_width(first, second, num, den, pen);
    block_draw(first, second, left, row_y, num, den, pen);
    return left;
}

int record_field_lines(RecordMarks m, char *first, char *second, int size)
{
    static const char *const POLICE[4] = { NULL, "NO COPS", "PURSUIT", NULL };
    static const char *const TRAFFIC[4] = { NULL, "LESS CARS", "NO CARS", "MORE CARS" };
    const int known = (m.weather & RECORD_MARK_KNOWN) != 0;
    const char *police = known ? POLICE[(m.weather & RECORD_WEATHER_POLICE) >> RECORD_WEATHER_POLICE_SHIFT] : NULL;
    const char *traffic = known ? TRAFFIC[(m.time & RECORD_TIME_TRAFFIC) >> RECORD_TIME_TRAFFIC_SHIFT] : NULL;
    snprintf(first, (size_t)size, "%s", police != NULL ? police : traffic != NULL ? traffic : "");
    snprintf(second, (size_t)size, "%s", police != NULL && traffic != NULL ? traffic : "");
    return (police != NULL) + (traffic != NULL);
}

int32_t record_row_tags_before(int cheats, RecordMarks m, int32_t right, int32_t row_y, const ConditionsPen *pen)
{
    enum { PLACES = 4, ITEMS = 7, LINE = 24 };
    char field[2][WORDS], words[2][WORDS];
    const int noted = record_field_lines(m, field[0], field[1], sizeof field[0]);
    const int cheated = record_cheat_lines(cheats, words[0], words[1], sizeof words[0]);
    if (noted == 0) return record_cheat_draw_before(cheats, right, row_y, 1, 2, pen);
    if (cheated == 0) {   /* the normal table: the police over the traffic */
        const int32_t left = right - block_width(field[0], field[1], 1, 2, pen);
        block_draw(field[0], field[1], left, row_y, 1, 2, pen);
        return left;
    }
    const char *item[ITEMS];
    int n = 0;
    for (int i = 0; i < noted; ++i) item[n++] = field[i];
    for (size_t i = 0; i < sizeof CHEAT_WORDS / sizeof CHEAT_WORDS[0]; ++i)
        if (cheats & CHEAT_WORDS[i].mark) item[n++] = CHEAT_WORDS[i].word;
    char more[8];
    if (n > PLACES) {
        snprintf(more, sizeof more, "+%d", n - (PLACES - 1));
        item[PLACES - 1] = more;
        n = PLACES;
    }
    char first[LINE], second[LINE];
    snprintf(first, sizeof first, "%s%s%s", item[0], n > 1 ? " " : "", n > 1 ? item[1] : "");
    snprintf(second, sizeof second, "%s%s%s", n > 2 ? item[2] : "", n > 3 ? " " : "", n > 3 ? item[3] : "");
    const int32_t widest = pen->width(pen->ctx, "NITRO EXPLODE", SIZES[0][0], SIZES[0][1]);
    int s = 0;
    while (s + 1 < SIZE_COUNT && block_width(first, second, SIZES[s][0], SIZES[s][1], pen) > widest) s++;
    const int32_t left = right - block_width(first, second, SIZES[s][0], SIZES[s][1], pen);
    block_draw(first, second, left, row_y, SIZES[s][0], SIZES[s][1], pen);
    return left;
}

void record_name_cut(const char *name, int32_t room, const ConditionsPen *pen, char *out, int size)
{
    snprintf(out, (size_t)size, "%s", name);
    for (size_t n = strlen(out); n > 0 && pen->width(pen->ctx, out, 1, 1) > room; n--) out[n - 1] = '\0';
}
