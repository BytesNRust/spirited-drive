/* kit_sky.h. */
#include "kit_unsaved.h"
#include "kit_sky.h"

#include "studio/fsio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { DATA_LINES = 29, RING_LINE = 10, FINAL_LINE = 28, NUMBER_MAX = 16, PATH_MAX_LEN = 600 };

/* each field's data line (game/race/track_info.h's order), and its range */
static const struct { int line, low, high; } FIELDS[KIT_SKY_FIELDS] = {
    { 11, -500, 500 }, { 12, 0, 1000 }, { RING_LINE, 0, 1 }, { 7, 0, 1000 }, { 5, 0, 1000 }, { 1, -500, 500 }, { 3, -500, 500 },
    { 18, 0, 512 }, { 19, 0, 512 }, { 20, 0, 512 }, { 21, -256, 256 }, { 22, 0, 512 },
};

typedef struct {
    size_t at, len;   /* a data line's value, without its line ending */
} Line;

void kit_sky_range(KitSkyField field, int *low, int *high) { *low = FIELDS[field].low, *high = FIELDS[field].high; }

/* the data lines, as the game's reader takes them: not beginning with '#' and not empty */
static int data_lines(const char *text, size_t size, Line out[DATA_LINES])
{
    int n = 0;
    for (size_t at = 0; at < size && n < DATA_LINES;) {
        size_t end = at;
        while (end < size && text[end] != '\n') ++end;
        size_t len = end - at;
        if (len > 0 && text[at + len - 1] == '\r') --len;
        if (len > 0 && text[at] != '#') out[n++] = (Line){ at, len };
        at = end + 1;
    }
    return n;
}

static int number(const char *text, const Line *line)
{
    char s[NUMBER_MAX] = { 0 };
    memcpy(s, text + line->at, line->len < sizeof s - 1 ? line->len : sizeof s - 1);
    return (int)strtol(s, NULL, 10);
}

static int info_path(const char *kit, int stage, char *out, size_t cap)
{
    return snprintf(out, cap, "%s/stage%d/info.txt", kit, stage) < (int)cap;
}

/* `sky`'s values from its text; 0 when the file is short of a line */
static int values(KitSky *sky, Line lines[DATA_LINES])
{
    if (data_lines(sky->text, sky->size, lines) < DATA_LINES) return 0;
    for (int f = 0; f < KIT_SKY_FIELDS; ++f) sky->value[f] = number(sky->text, &lines[FIELDS[f].line]);
    sky->value[KIT_SKY_RING] = sky->value[KIT_SKY_RING] != 0 || number(sky->text, &lines[FINAL_LINE]) != 0;
    return 1;
}

int kit_sky_read(const char *kit, int stage, KitSky *out, char *why, size_t why_cap)
{
    memset(out, 0, sizeof *out);
    char path[PATH_MAX_LEN];
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *data = info_path(kit, stage, path, sizeof path) ? fsio_read_file(path, &size, &err) : NULL;
    if (data == NULL) {
        snprintf(why, why_cap, "cannot read stage%d/info.txt: %s", stage, err.message);
        return 0;
    }
    int ok = size < sizeof out->text;
    if (ok) {
        memcpy(out->text, data, size);
        out->size = size;
    }
    free(data);
    Line lines[DATA_LINES];
    ok = ok && values(out, lines);
    if (!ok) snprintf(why, why_cap, "stage%d/info.txt is not a sky file of %d value lines", stage, DATA_LINES);
    return ok;
}

int kit_sky_put_back(const char *kit, int stage, const char *text, size_t size, char *why, size_t why_cap)
{
    char path[PATH_MAX_LEN];
    ExchangeError err = { { 0 } };
    if (info_path(kit, stage, path, sizeof path) && kit_unsaved_write(path, (const uint8_t *)text, size, 1, &err)) return 1;
    snprintf(why, why_cap, "cannot write stage%d/info.txt: %s", stage, err.message);
    return 0;
}

/* `sky`'s text with the value of data line `line` replaced by `value` */
static int put(KitSky *sky, int line, int value)
{
    Line lines[DATA_LINES];
    if (data_lines(sky->text, sky->size, lines) < DATA_LINES) return 0;
    char s[NUMBER_MAX];
    const size_t n = (size_t)snprintf(s, sizeof s, "%d", value);
    const Line *const l = &lines[line];
    if (sky->size - l->len + n >= sizeof sky->text) return 0;
    memmove(sky->text + l->at + n, sky->text + l->at + l->len, sky->size - l->at - l->len);
    memcpy(sky->text + l->at, s, n);
    sky->size = sky->size - l->len + n;
    return 1;
}

int kit_sky_set(const char *kit, int stage, KitSkyField field, int value, KitSky *sky, char *why, size_t why_cap)
{
    if (field >= KIT_SKY_FIELDS || !kit_sky_read(kit, stage, sky, why, why_cap)) return 0;
    int low = 0, high = 0;
    kit_sky_range(field, &low, &high);
    value = value < low ? low : value > high ? high : value;
    int ok = put(sky, FIELDS[field].line, value);
    if (field == KIT_SKY_RING && value == 0) ok = ok && put(sky, FINAL_LINE, 0);
    if (!ok) {
        snprintf(why, why_cap, "stage%d/info.txt has no room for the value", stage);
        return 0;
    }
    return kit_sky_put_back(kit, stage, sky->text, sky->size, why, why_cap) && kit_sky_read(kit, stage, sky, why, why_cap);
}
