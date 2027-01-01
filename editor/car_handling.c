/* See car_handling.h. */
#include "car_handling.h"

#include "car_physics_from.h"
#include "edit_seq.h"
#include "studio/car_kit.h"
#include "studio/fsio.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RACE_CARS = 8, PATH = 1024, STEPS = 64, GRIP_BYTES_MAX = 512 };

/* how a setting reads its cell(s): a plain number, /65536, the same but negative in the file (reverse), /256, a share in percent, percent of the opened value, the gear count,
 * every forward gear's shift point, one gear's, a grip table's scale in percent */
typedef enum { K_INT, K_Q16, K_Q16_NEG, K_Q8, K_SHARE, K_PERCENT, K_GEARS, K_SHIFT_ALL, K_SHIFT, K_GRIP, K_WEIGHT } Kind;

typedef struct {
    const char *row;
    int index;   /* the row's place; for K_SHIFT the gear, 0 based */
    int gear;    /* the forward gear (1 based) a setting belongs to, 0 for none */
    Kind kind;
    CarHandlingInfo info;
} Setting;

#define REV "How fast the revs move. "
#define RATIO "Forward gear ratio: the higher, the stronger and shorter the gear."
#define DRIVE "A multiplier of this gear's drive force."
#define UP "Revs at which the automatic box changes up from this gear. It changes down below 15/16 of the gear under it."

static const Setting SETTINGS[CH_COUNT] = {
    [CH_POWER] = { "power", 0, 0, K_PERCENT, { CH_GROUP_ENGINE, "Power", "Scales the torque curve, as a percentage of what the car had when it was opened. It multiplies with the car's mass, so it is not comparable between cars. The game changes it in arcade mode and with the automatic box.", 50, 200, 0 } },
    [CH_IDLE_RPM] = { "idle_rpm", 0, 0, K_INT, { CH_GROUP_ENGINE, "Idle rpm", "The revs with the foot off.", 300, 3000, 0 } },
    [CH_RPM_FALL] = { "rpm_fall", 0, 0, K_INT, { CH_GROUP_ENGINE, "Revs fall", REV "Revs lost per tick off the throttle.", 50, 2000, 0 } },
    [CH_RPM_RISE] = { "rpm_rise", 0, 0, K_INT, { CH_GROUP_ENGINE, "Revs rise", REV "Revs gained in neutral per throttle step (in 256ths).", 50, 2000, 0 } },
    [CH_RPM_DROP] = { "rpm_drop", 0, 0, K_INT, { CH_GROUP_ENGINE, "Revs drop", REV "Revs lost per tick above the target.", 50, 2000, 0 } },
    [CH_RPM_CATCH_UP] = { "rpm_catch_up", 0, 0, K_INT, { CH_GROUP_ENGINE, "Revs catch up", REV "Revs gained per tick below the target.", 50, 2000, 0 } },
    [CH_ENGINE_BRAKE] = { "engine_brake", 0, 0, K_INT, { CH_GROUP_ENGINE, "Engine braking", "How hard the engine slows the car off the throttle.", 0, 100, 0 } },
    [CH_GEARS] = { "gear_limit", 0, 0, K_GEARS, { CH_GROUP_GEARBOX, "Forward gears", "5 or 6. A sixth gear starts a step above the fifth.", 5, 6, 0 } },
    [CH_FINAL_DRIVE] = { "wheel_rpm", 0, 0, K_PERCENT, { CH_GROUP_GEARBOX, "Final drive", "Engine revs for the wheels' speed, as a percentage of what the car had when it was opened.", 50, 200, 0 } },
    [CH_SHIFT_TICKS] = { "shift_ticks", 0, 0, K_INT, { CH_GROUP_GEARBOX, "Gear change time", "Ticks the throttle is cut for a change.", 1, 10, 0 } },
    [CH_SHIFT_RPM] = { "shift_rpm", 0, 0, K_SHIFT_ALL, { CH_GROUP_GEARBOX, "Change up at", "Revs at which the automatic box changes up, all gears at once.", 2000, 15000, 0 } },
    [CH_RATIO_R] = { "gear_ratio", 0, 0, K_Q16_NEG, { CH_GROUP_GEARBOX, "Reverse", "Reverse gear ratio.", 0.2, 6, 2 } },
    [CH_RATIO_1] = { "gear_ratio", 2, 1, K_Q16, { CH_GROUP_GEARBOX, "1st", RATIO, 0.2, 6, 2 } },
    [CH_RATIO_2] = { "gear_ratio", 3, 2, K_Q16, { CH_GROUP_GEARBOX, "2nd", RATIO, 0.2, 6, 2 } },
    [CH_RATIO_3] = { "gear_ratio", 4, 3, K_Q16, { CH_GROUP_GEARBOX, "3rd", RATIO, 0.2, 6, 2 } },
    [CH_RATIO_4] = { "gear_ratio", 5, 4, K_Q16, { CH_GROUP_GEARBOX, "4th", RATIO, 0.2, 6, 2 } },
    [CH_RATIO_5] = { "gear_ratio", 6, 5, K_Q16, { CH_GROUP_GEARBOX, "5th", RATIO, 0.2, 6, 2 } },
    [CH_RATIO_6] = { "gear_ratio", 7, 6, K_Q16, { CH_GROUP_GEARBOX, "6th", RATIO, 0.2, 6, 2 } },
    [CH_DRIVE_1] = { "drive_ratio", 0, 1, K_Q8, { CH_GROUP_GEARBOX, "1st drive", DRIVE, 0.2, 2, 2 } },
    [CH_DRIVE_2] = { "drive_ratio", 1, 2, K_Q8, { CH_GROUP_GEARBOX, "2nd drive", DRIVE, 0.2, 2, 2 } },
    [CH_DRIVE_3] = { "drive_ratio", 2, 3, K_Q8, { CH_GROUP_GEARBOX, "3rd drive", DRIVE, 0.2, 2, 2 } },
    [CH_DRIVE_4] = { "drive_ratio", 3, 4, K_Q8, { CH_GROUP_GEARBOX, "4th drive", DRIVE, 0.2, 2, 2 } },
    [CH_DRIVE_5] = { "drive_ratio", 4, 5, K_Q8, { CH_GROUP_GEARBOX, "5th drive", DRIVE, 0.2, 2, 2 } },
    [CH_DRIVE_6] = { "drive_ratio", 5, 6, K_Q8, { CH_GROUP_GEARBOX, "6th drive", DRIVE, 0.2, 2, 2 } },
    [CH_SHIFT_1] = { "shift_rpm", 0, 2, K_SHIFT, { CH_GROUP_GEARBOX, "Up from 1st", UP, 2000, 15000, 0 } },
    [CH_SHIFT_2] = { "shift_rpm", 1, 3, K_SHIFT, { CH_GROUP_GEARBOX, "Up from 2nd", UP, 2000, 15000, 0 } },
    [CH_SHIFT_3] = { "shift_rpm", 2, 4, K_SHIFT, { CH_GROUP_GEARBOX, "Up from 3rd", UP, 2000, 15000, 0 } },
    [CH_SHIFT_4] = { "shift_rpm", 3, 5, K_SHIFT, { CH_GROUP_GEARBOX, "Up from 4th", UP, 2000, 15000, 0 } },
    [CH_SHIFT_5] = { "shift_rpm", 4, 6, K_SHIFT, { CH_GROUP_GEARBOX, "Up from 5th", UP, 2000, 15000, 0 } },
    [CH_FRONT_DRIVE] = { "front_drive_share", 0, 0, K_SHARE, { CH_GROUP_DRIVE, "Drive to the front %", "0 is rear-wheel drive. 100 is front-wheel drive, which no car of the game has: untested.", 0, 100, 0 } },
    [CH_FRONT_BRAKE] = { "front_brake_share", 0, 0, K_SHARE, { CH_GROUP_DRIVE, "Braking to the front %", "The brake balance.", 0, 100, 0 } },
    [CH_MASS] = { "0x008", 0, 0, K_WEIGHT, { CH_GROUP_BODY, "Weight", "The car's mass in kg, split front and rear as it was. A heavier car gets less from the engine and loses less to the drag.", 500, 3000, 0 } },
    [CH_DRAG] = { "drag", 0, 0, K_INT, { CH_GROUP_BODY, "Drag", "Air and rolling resistance.", 0, 100000, 0 } },
    [CH_GRIP_FRONT] = { "grip_front", 0, 0, K_GRIP, { CH_GROUP_BODY, "Front grip", "Scales the front tyres' grip table from what the car had when it was opened. The game has no springs or dampers.", 50, 150, 0 } },
    [CH_GRIP_REAR] = { "grip_rear", 0, 0, K_GRIP, { CH_GROUP_BODY, "Rear grip", "Scales the rear tyres' grip table from what the car had when it was opened. Arcade mode uses the front table for both.", 50, 150, 0 } },
};

typedef struct {
    char *text;
    size_t size;
    double grip[2];   /* the percent last asked for, front and rear: the table itself is held at 255 */
    unsigned long seq;
} Snapshot;

struct CarHandling {
    char path[PATH];
    char *opened;
    size_t opened_size;
    Snapshot now;
    Snapshot undo[STEPS], redo[STEPS];
    int undos, redos;
    char *base;   /* the specs.tsv of the car this one was cloned from; NULL without one */
    size_t base_size;
    char base_name[16];
};

const CarHandlingInfo *car_handling_info(int id) { return id >= 0 && id < CH_COUNT ? &SETTINGS[id].info : NULL; }

const char *car_handling_group_name(int group)
{
    static const char *const NAMES[CH_GROUPS] = { "Engine", "Gearbox", "Drive and brakes", "Body and grip" };
    return group >= 0 && group < CH_GROUPS ? NAMES[group] : "";
}

/* the end of the cell at `p`: the next tab, or `end` */
static const char *cell_end(const char *p, const char *end)
{
    const char *t = memchr(p, '\t', (size_t)(end - p));
    return t != NULL ? t : end;
}

/* the `index`th value cell of the row called `name` in `text`: its offset and length. A row is "offset, name, type, values...".
 * A `name` that starts with "0x" is the row's offset: for the rows that older kits call by another name. */
static int find_cell(const char *text, size_t size, const char *name, int index, size_t *at, size_t *len)
{
    const char *end = text + size;
    for (const char *p = text; p < end;) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        const char *stop = nl != NULL ? nl : end, *next = nl != NULL ? nl + 1 : end;
        while (stop > p && stop[-1] == '\r') --stop;
        const char *cell = *p != '#' ? cell_end(p, stop) : stop;
        cell = cell < stop ? cell + 1 : stop;
        if (*p != '#' && strncmp(name, "0x", 2) == 0) {          /* by offset: the key is the first cell, and the name follows it */
            if ((size_t)(cell_end(p, stop) - p) != strlen(name) || memcmp(p, name, strlen(name)) != 0) {
                p = next;
                continue;
            }
        } else if ((size_t)(cell_end(cell, stop) - cell) != strlen(name) || memcmp(cell, name, strlen(name)) != 0) {
            p = next;
            continue;
        }
        const char *v = cell_end(cell, stop);                    /* the tab after the name */
        v = v < stop ? cell_end(v + 1, stop) : stop;             /* the tab after the type */
        for (int i = 0; v < stop; ++i) {
            const char *value = v + 1, *value_end = cell_end(value, stop);
            if (i == index) return *at = (size_t)(value - text), *len = (size_t)(value_end - value), *len > 0;
            v = value_end;
        }
        return 0;
    }
    return 0;
}

static int number(const char *text, size_t size, const char *row, int index, long long *value)
{
    size_t at, len;
    char word[32], *end = NULL;
    if (!find_cell(text, size, row, index, &at, &len) || len >= sizeof word) return 0;
    memcpy(word, text + at, len);
    word[len] = '\0';
    *value = strtoll(word, &end, 0);
    return *end == '\0';
}

/* `*text` with the cell at (at, len) made `word`; 0 on no memory */
static int splice(char **text, size_t *size, size_t at, size_t len, const char *word)
{
    const size_t n = strlen(word), used = *size - len + n;
    char *out = malloc(used + 1);
    if (out == NULL) return 0;
    memcpy(out, *text, at);
    memcpy(out + at, word, n);
    memcpy(out + at + n, *text + at + len, *size - at - len);
    out[used] = '\0';   /* sscanf reads the cell as a string */
    free(*text);
    *text = out, *size = used;
    return 1;
}

static int put_number(char **text, size_t *size, const char *row, int index, long long value)
{
    size_t at, len;
    char word[32];
    snprintf(word, sizeof word, "%lld", value);
    return find_cell(*text, *size, row, index, &at, &len) && splice(text, size, at, len, word);
}

/* the bytes of a grip table's hex cell, their count; 0 when it is not hex */
static int grip_bytes(const char *text, size_t size, const char *row, uint8_t *out)
{
    size_t at, len;
    if (!find_cell(text, size, row, 0, &at, &len) || len % 2 != 0 || len / 2 > GRIP_BYTES_MAX) return 0;
    for (size_t i = 0; i < len / 2; ++i) {
        unsigned v;
        if (sscanf(text + at + 2 * i, "%2x", &v) != 1) return 0;
        out[i] = (uint8_t)v;
    }
    return (int)(len / 2);
}

static double grip_percent(const char *now, size_t size, const char *opened, size_t opened_size, const char *row)
{
    uint8_t a[GRIP_BYTES_MAX], b[GRIP_BYTES_MAX];
    const int n = grip_bytes(now, size, row, a), m = grip_bytes(opened, opened_size, row, b);
    long sum = 0, was = 0;
    for (int i = 0; i < n && i < m; ++i) sum += a[i], was += b[i];
    return was > 0 ? floor(100.0 * (double)sum / (double)was + 0.5) : 100;
}

/* the forward gears: gear_limit is the top gear + 3 and the gears count from 0 */
static int gear_count(const char *text, size_t size)
{
    long long limit;
    return number(text, size, "gear_limit", 0, &limit) && limit >= 3 && limit <= 9 ? (int)limit - 2 : 0;
}

/* a setting of `text` in its own unit; `opened` is what the percents count from, `grip` the percents last asked for (NULL: from the tables) */
static int read_setting(const char *text, size_t size, const char *opened, size_t opened_size, const double *grip, int id, double *value)
{
    if (id < 0 || id >= CH_COUNT) return 0;
    const Setting *s = &SETTINGS[id];
    if (s->gear > gear_count(text, size)) return 0;
    long long v = 0, was = 0;
    if (s->kind == K_GRIP) {
        uint8_t bytes[GRIP_BYTES_MAX];
        if (grip_bytes(text, size, s->row, bytes) == 0) return 0;
        *value = grip != NULL ? grip[id == CH_GRIP_REAR] : grip_percent(text, size, opened, opened_size, s->row);
        return 1;
    }
    const int index = s->kind == K_SHIFT ? 3 + s->index : s->kind == K_SHIFT_ALL ? 3 : s->index;   /* the forward gears' shift points start at slot 3 */
    if (!number(text, size, s->row, index, &v)) return 0;
    switch (s->kind) {
    case K_Q16: *value = (double)v / 65536; return 1;
    case K_Q16_NEG: *value = -(double)v / 65536; return 1;
    case K_Q8: *value = (double)v / 256; return 1;
    case K_WEIGHT: *value = round((double)v / 65536); return 1;
    case K_SHARE: *value = 100.0 * (double)v / 65536; return 1;
    case K_GEARS: *value = (double)v - 2; return 1;
    case K_PERCENT:
        if (!number(opened, opened_size, s->row, index, &was) || was == 0) return 0;
        *value = 100.0 * (double)v / (double)was;
        return 1;
    default: *value = (double)v; return 1;
    }
}

int car_handling_get(const CarHandling *h, int id, double *value) { return read_setting(h->now.text, h->now.size, h->opened, h->opened_size, h->now.grip, id, value); }

static int scale_grip(const CarHandling *h, char **text, size_t *size, const char *row, double percent)
{
    uint8_t was[GRIP_BYTES_MAX];
    const int n = grip_bytes(h->opened, h->opened_size, row, was);
    size_t at, len;
    if (n == 0 || !find_cell(*text, *size, row, 0, &at, &len)) return 0;
    char hex[2 * GRIP_BYTES_MAX + 1];
    for (int i = 0; i < n; ++i) {
        const int v = (int)floor(was[i] * percent / 100 + 0.5);
        snprintf(hex + 2 * i, 3, "%02x", v > 255 ? 255 : v);
    }
    return splice(text, size, at, len, hex);
}

/* a sixth gear's slots hold what the file had there, often junk: give them numbers that drive when they are not usable ones */
static int seed_sixth(char **text, size_t *size)
{
    long long fifth = 0, sixth = 0, drive = 0, drive6 = 0, up = 0, up5 = 0;
    int ok = 1;
    if (number(*text, *size, "gear_ratio", 6, &fifth) && number(*text, *size, "gear_ratio", 7, &sixth) && (sixth <= 0 || sixth >= fifth))
        ok = put_number(text, size, "gear_ratio", 7, (fifth * 85 + 50) / 100);
    if (ok && number(*text, *size, "drive_ratio", 4, &drive) && number(*text, *size, "drive_ratio", 5, &drive6) && (drive6 < 100 || drive6 > 600)) ok = put_number(text, size, "drive_ratio", 5, drive);
    if (ok && number(*text, *size, "shift_rpm", 6, &up) && number(*text, *size, "shift_rpm", 7, &up5) && (up5 < 1000 || up5 > 20000)) ok = put_number(text, size, "shift_rpm", 7, up);
    return ok;
}

/* the mass rows, all 16.16: the front's, the rear's and the total's kg, then their inverses in the same order; the torque and
 * the drag are multiplied by the last */
static const char *const MASSES[3] = { "0x000", "0x004", "0x008" }, *const INVERSES[3] = { "0x00c", "0x010", "0x014" };

/* a total of `kg`, the front and rear in the shares they had */
static int put_weight(char **text, size_t *size, double kg)
{
    long long total = 0;
    if (!number(*text, *size, MASSES[2], 0, &total) || total <= 0) return 0;
    const double factor = kg * 65536 / (double)total;
    for (int i = 0; i < 3; ++i) {
        long long was = 0;
        if (!number(*text, *size, MASSES[i], 0, &was)) return 0;
        const long long now = llround((double)was * factor);
        if (now <= 0 || !put_number(text, size, MASSES[i], 0, now) || !put_number(text, size, INVERSES[i], 0, llround(65536.0 * 65536 / (double)now))) return 0;
    }
    return 1;
}

/* `value` into a copy of the text; 0 when the car has no such setting */
static int write_setting(const CarHandling *h, char **text, size_t *size, double *grip, int id, double value)
{
    const Setting *s = &SETTINGS[id];
    double have;
    if (!read_setting(*text, *size, h->opened, h->opened_size, grip, id, &have)) return 0;
    long long raw = llround(value), was = 0;
    switch (s->kind) {
    case K_GRIP: grip[id == CH_GRIP_REAR] = value; return scale_grip(h, text, size, s->row, value);
    case K_Q16: raw = llround(value * 65536); break;
    case K_Q16_NEG: raw = -llround(value * 65536); break;
    case K_Q8: raw = llround(value * 256); break;
    case K_SHARE: raw = llround(value * 65536 / 100); break;
    case K_WEIGHT: return put_weight(text, size, value);
    case K_GEARS: return put_number(text, size, s->row, 0, raw + 2) && (raw < 6 || seed_sixth(text, size));
    case K_PERCENT:
        if (!number(h->opened, h->opened_size, s->row, 0, &was)) return 0;
        raw = llround((double)was * value / 100);
        break;
    case K_SHIFT: return put_number(text, size, s->row, 3 + s->index, raw);
    case K_SHIFT_ALL:
        for (int i = 0, n = gear_count(*text, *size); i < n - 1; ++i)   /* the top gear has nowhere to change up to */
            if (!put_number(text, size, s->row, 3 + i, raw)) return 0;
        return 1;
    default: break;
    }
    return put_number(text, size, s->row, s->index, raw);
}

static char *copy(const char *text, size_t size)
{
    char *out = malloc(size + 1);
    if (out != NULL) memcpy(out, text, size), out[size] = '\0';
    return out;
}

/* the file, through "<path>.new" */
static int write_file(const char *path, const char *text, size_t size, char *why, size_t cap)
{
    char tmp[PATH + 8];
    ExchangeError err = { { 0 } };
    snprintf(tmp, sizeof tmp, "%s.new", path);
    if (!fsio_write_file(tmp, (const uint8_t *)text, size, 1, &err)) return snprintf(why, cap, "cannot write: %s", err.message), 0;
    if (rename(tmp, path) == 0) return 1;
    remove(tmp);
    return snprintf(why, cap, "cannot replace: %s", path), 0;
}

static void clear(Snapshot *list, int *n)
{
    while (*n > 0) free(list[--*n].text);
}

static void push(Snapshot *list, int *n, Snapshot step)
{
    if (*n == STEPS) free(list[0].text), memmove(list, list + 1, (STEPS - 1) * sizeof *list), --*n;
    list[(*n)++] = step;
}

/* `next` as what is on disk and on screen, the old one a step to undo; `next` is owned either way. 0 when nothing differs or the write fails */
static int commit(CarHandling *h, Snapshot next, char *why, size_t cap)
{
    if (next.size == h->now.size && memcmp(next.text, h->now.text, next.size) == 0) {
        h->now.grip[0] = next.grip[0], h->now.grip[1] = next.grip[1];
        free(next.text);
        return 0;
    }
    if (!write_file(h->path, next.text, next.size, why, cap)) return free(next.text), 0;
    Snapshot old = h->now;
    old.seq = edit_seq_next();
    push(h->undo, &h->undos, old);
    clear(h->redo, &h->redos);
    h->now = next;
    return 1;
}

/* the file changed by something else (Physics from, a text editor) is taken as it is, and the steps made on the old text are dropped: they would write over it */
static void follow_disk(CarHandling *h)
{
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *bytes = fsio_read_file(h->path, &size, &err);
    if (bytes == NULL || (size == h->now.size && memcmp(bytes, h->now.text, size) == 0)) {
        free(bytes);
        return;
    }
    char *text = copy((const char *)bytes, size);
    free(bytes);
    if (text == NULL) return;
    free(h->now.text);
    h->now.text = text, h->now.size = size;
    h->now.grip[0] = grip_percent(text, size, h->opened, h->opened_size, "grip_front");
    h->now.grip[1] = grip_percent(text, size, h->opened, h->opened_size, "grip_rear");
    clear(h->undo, &h->undos);
    clear(h->redo, &h->redos);
}

int car_handling_set(CarHandling *h, int id, double value, char *why, size_t why_cap)
{
    why[0] = '\0';
    follow_disk(h);
    const CarHandlingInfo *info = car_handling_info(id);
    double have;
    if (info == NULL || !car_handling_get(h, id, &have)) return snprintf(why, why_cap, "this car has no such setting"), 0;
    value = value < info->min ? info->min : value > info->max ? info->max : value;
    Snapshot next = h->now;
    next.text = copy(h->now.text, h->now.size);
    if (next.text == NULL) return snprintf(why, why_cap, "out of memory"), 0;
    if (!write_setting(h, &next.text, &next.size, next.grip, id, value)) return free(next.text), snprintf(why, why_cap, "%s cannot be written in this file", info->label), 0;
    return commit(h, next, why, why_cap);
}

/* The curve is 8 bytes a point from 0x0b8: the first 30 are torque_curve's cells (torque, rpm), the rest go on in the bytes of pad_1a8, little-endian.
 * Where point `i`'s torque is in pad_1a8's hex cell; 0 when the row is short */
enum { CURVE_CELLS = 30 };

static int curve_bytes(const char *text, size_t size, int i, size_t *at)
{
    size_t len;
    const size_t skip = (size_t)(i - CURVE_CELLS) * 16;   /* 8 bytes, two hex digits each */
    if (!find_cell(text, size, "pad_1a8", 0, at, &len) || len < skip + 8) return 0;
    *at += skip;
    return 1;
}

static int torque_at(const char *text, size_t size, int i, int *torque)
{
    if (i < CURVE_CELLS) {
        long long v;
        if (!number(text, size, "torque_curve", 2 * i, &v)) return 0;
        *torque = (int)v;
        return 1;
    }
    size_t at;
    unsigned b[4];
    if (!curve_bytes(text, size, i, &at) || sscanf(text + at, "%2x%2x%2x%2x", &b[0], &b[1], &b[2], &b[3]) != 4) return 0;
    *torque = (int)(b[0] | b[1] << 8 | b[2] << 16 | (unsigned)b[3] << 24);
    return 1;
}

/* the torques of a table's curve, how many: torque_points of them, 0 when the table has no whole curve */
static int curve_of(const char *text, size_t size, int *torque, int max)
{
    long long points = 0;
    if (!number(text, size, "torque_points", 0, &points) || points < 1 || points > CAR_HANDLING_CURVE || points > max) return 0;
    for (int i = 0; i < points; ++i)
        if (!torque_at(text, size, i, &torque[i])) return 0;
    return (int)points;
}

static int put_curve(char **text, size_t *size, const int *torque, int count)
{
    for (int i = 0; i < count; ++i) {
        if (i < CURVE_CELLS) {
            if (!put_number(text, size, "torque_curve", 2 * i, torque[i])) return 0;
            continue;
        }
        size_t at;
        char hex[9];
        const unsigned v = (unsigned)torque[i];
        if (!curve_bytes(*text, *size, i, &at)) return 0;
        snprintf(hex, sizeof hex, "%02x%02x%02x%02x", v & 255, v >> 8 & 255, v >> 16 & 255, v >> 24);
        memcpy(*text + at, hex, 8);
    }
    return 1;
}

int car_handling_curve(const CarHandling *h, int *torque, int max, int *start_rpm)
{
    long long start = 1000;
    number(h->now.text, h->now.size, "torque_start_rpm", 0, &start);
    *start_rpm = (int)start;
    return curve_of(h->now.text, h->now.size, torque, max);
}

int car_handling_set_curve(CarHandling *h, const int *torque, int count, char *why, size_t why_cap)
{
    why[0] = '\0';
    follow_disk(h);
    int have[CAR_HANDLING_CURVE], held[CAR_HANDLING_CURVE];
    if (count != curve_of(h->now.text, h->now.size, have, CAR_HANDLING_CURVE) || count == 0) return snprintf(why, why_cap, "this car's torque curve has other points"), 0;
    for (int i = 0; i < count; ++i) held[i] = torque[i] < 1 ? 1 : torque[i] > CAR_HANDLING_TORQUE_MAX ? CAR_HANDLING_TORQUE_MAX : torque[i];
    Snapshot next = h->now;
    next.text = copy(h->now.text, h->now.size);
    if (next.text == NULL) return snprintf(why, why_cap, "out of memory"), 0;
    if (!put_curve(&next.text, &next.size, held, count)) return free(next.text), snprintf(why, why_cap, "out of memory"), 0;
    return commit(h, next, why, why_cap);
}

/* the cells a group owns: every other one of its rows stays (shift_rpm's outer slots are not gears, gear_ratio's second is neutral) */
static const struct { int group; const char *row; int from, to; } OWNED[] = {
    { CH_GROUP_ENGINE, "power", 0, 0 },        { CH_GROUP_ENGINE, "idle_rpm", 0, 0 },     { CH_GROUP_ENGINE, "rpm_fall", 0, 0 },
    { CH_GROUP_ENGINE, "rpm_rise", 0, 0 },     { CH_GROUP_ENGINE, "rpm_drop", 0, 0 },     { CH_GROUP_ENGINE, "rpm_catch_up", 0, 0 },
    { CH_GROUP_ENGINE, "engine_brake", 0, 0 }, { CH_GROUP_GEARBOX, "gear_limit", 0, 0 },  { CH_GROUP_GEARBOX, "wheel_rpm", 0, 0 },
    { CH_GROUP_GEARBOX, "shift_ticks", 0, 0 }, { CH_GROUP_GEARBOX, "shift_rpm", 3, 7 },   { CH_GROUP_GEARBOX, "gear_ratio", 0, 0 },
    { CH_GROUP_GEARBOX, "gear_ratio", 2, 7 },  { CH_GROUP_GEARBOX, "drive_ratio", 0, 5 }, { CH_GROUP_DRIVE, "front_drive_share", 0, 0 },
    { CH_GROUP_DRIVE, "front_brake_share", 0, 0 }, { CH_GROUP_BODY, "0x000", 0, 0 },     { CH_GROUP_BODY, "0x004", 0, 0 },     { CH_GROUP_BODY, "0x008", 0, 0 },
    { CH_GROUP_BODY, "0x00c", 0, 0 },     { CH_GROUP_BODY, "0x010", 0, 0 },     { CH_GROUP_BODY, "0x014", 0, 0 },     { CH_GROUP_BODY, "drag", 0, 0 },
    { CH_GROUP_BODY, "grip_front", 0, 0 },     { CH_GROUP_BODY, "grip_rear", 0, 0 },
};

/* `specs`' curve into `next`, whose points stay as many: a shorter curve goes on flat. 0 when out of memory */
static int take_curve(Snapshot *next, const char *specs, size_t size)
{
    int from[CAR_HANDLING_CURVE], now[CAR_HANDLING_CURVE];
    const int m = curve_of(specs, size, from, CAR_HANDLING_CURVE), n = curve_of(next->text, next->size, now, CAR_HANDLING_CURVE);
    for (int i = 0; m > 0 && i < n; ++i) now[i] = from[i < m ? i : m - 1];
    return m <= 0 || put_curve(&next->text, &next->size, now, n);
}

/* cell `k` of `row` as `specs` has it, byte for byte; a row either file has not got is left. 0 when out of memory */
static int take_cell(Snapshot *next, const char *specs, size_t size, const char *row, int k, int from_k)
{
    size_t at, len, src, src_len;
    if (!find_cell(specs, size, row, from_k, &src, &src_len) || !find_cell(next->text, next->size, row, k, &at, &len)) return 1;
    char *word = copy(specs + src, src_len);
    const int ok = word != NULL && splice(&next->text, &next->size, at, len, word);
    free(word);
    return ok;
}

int car_handling_reset_group(CarHandling *h, int group, const char *specs, size_t size, char *why, size_t why_cap)
{
    why[0] = '\0';
    follow_disk(h);
    Snapshot next = h->now;
    next.text = copy(h->now.text, h->now.size);
    if (next.text == NULL) return snprintf(why, why_cap, "out of memory"), 0;
    for (size_t i = 0; i < sizeof OWNED / sizeof *OWNED; ++i) {
        if (OWNED[i].group != group) continue;
        for (int k = OWNED[i].from; k <= OWNED[i].to; ++k)
            if (!take_cell(&next, specs, size, OWNED[i].row, k, k)) return free(next.text), snprintf(why, why_cap, "out of memory"), 0;
    }
    if (group == CH_GROUP_ENGINE && !take_curve(&next, specs, size)) return free(next.text), snprintf(why, why_cap, "out of memory"), 0;
    if (group == CH_GROUP_BODY) {
        next.grip[0] = grip_percent(next.text, next.size, h->opened, h->opened_size, "grip_front");
        next.grip[1] = grip_percent(next.text, next.size, h->opened, h->opened_size, "grip_rear");
    }
    return commit(h, next, why, why_cap);
}

int car_handling_set_base(CarHandling *h, const char *name, const char *specs, size_t size)
{
    char *text = copy(specs, size);
    if (text == NULL) return 0;
    free(h->base);
    h->base = text, h->base_size = size;
    snprintf(h->base_name, sizeof h->base_name, "%s", name);
    return 1;
}

int car_handling_load_base(CarHandling *h, const char *kit, const char *cd)
{
    char stem[32];
    if (cd[0] == '\0' || !car_kit_base(kit, stem, sizeof stem)) return 0;
    const char *words[CAR_PHYSICS_WORDS];
    const int n = car_physics_words(words, CAR_PHYSICS_WORDS);
    for (int m = 0; m < n; ++m) {
        if (strcmp(car_physics_stem(words[m]), stem) != 0) continue;
        char why[300];
        size_t size = 0;
        char *text = car_physics_table(cd, stem, 0, &size, why, sizeof why);
        const int ok = text != NULL && car_handling_set_base(h, words[m], text, size);
        free(text);
        return ok;
    }
    return 0;
}

const char *car_handling_base(const CarHandling *h) { return h->base != NULL ? h->base_name : NULL; }

int car_handling_base_get(const CarHandling *h, int id, double *value)
{
    return h->base != NULL && read_setting(h->base, h->base_size, h->opened, h->opened_size, NULL, id, value);
}

int car_handling_base_curve(const CarHandling *h, int *torque, int max) { return h->base != NULL ? curve_of(h->base, h->base_size, torque, max) : 0; }

/* a copy of what is on disk to take the base's cells into */
static int from_base(CarHandling *h, Snapshot *next, char *why, size_t why_cap)
{
    why[0] = '\0';
    follow_disk(h);
    if (h->base == NULL) return snprintf(why, why_cap, "no base car to go back to"), 0;
    *next = h->now;
    next->text = copy(h->now.text, h->now.size);
    return next->text != NULL ? 1 : (snprintf(why, why_cap, "out of memory"), 0);
}

/* the base's cells of setting `id` into `next`: 0 when out of memory */
static int take_setting(const CarHandling *h, Snapshot *next, int id, double value)
{
    const Setting *s = &SETTINGS[id];
    int ok = 1;
    if (s->kind == K_SHIFT_ALL) {   /* every gear that changes up takes the base's, the last one it has when this box is longer */
        const int top = gear_count(h->base, h->base_size) - 1;
        for (int i = 0; ok && i < gear_count(next->text, next->size) - 1; ++i) ok = take_cell(next, h->base, h->base_size, s->row, 3 + i, 3 + (i < top ? i : top - 1));
    } else if (s->kind == K_WEIGHT) {
        for (int i = 0; ok && i < 3; ++i)
            ok = take_cell(next, h->base, h->base_size, MASSES[i], 0, 0) && take_cell(next, h->base, h->base_size, INVERSES[i], 0, 0);
    } else {
        const int k = s->kind == K_SHIFT ? 3 + s->index : s->index;
        ok = take_cell(next, h->base, h->base_size, s->row, k, k);
    }
    return ok && s->kind == K_GEARS && value >= 6 ? seed_sixth(&next->text, &next->size) : ok;
}

int car_handling_at_base(const CarHandling *h, int id)
{
    double value;
    if (!car_handling_base_get(h, id, &value)) return 0;
    Snapshot next = h->now;
    next.text = copy(h->now.text, h->now.size);
    const int same = next.text != NULL && take_setting(h, &next, id, value) && next.size == h->now.size && memcmp(next.text, h->now.text, next.size) == 0;
    free(next.text);
    return same;
}

int car_handling_to_base(CarHandling *h, int id, char *why, size_t why_cap)
{
    Snapshot next;
    double value;
    if (!from_base(h, &next, why, why_cap)) return 0;
    if (!car_handling_base_get(h, id, &value)) return free(next.text), 0;
    if (!take_setting(h, &next, id, value)) return free(next.text), snprintf(why, why_cap, "out of memory"), 0;
    if (SETTINGS[id].kind == K_GRIP) next.grip[id == CH_GRIP_REAR] = value;
    return commit(h, next, why, why_cap);
}

int car_handling_curve_to_base(CarHandling *h, char *why, size_t why_cap)
{
    Snapshot next;
    if (!from_base(h, &next, why, why_cap)) return 0;
    if (!take_curve(&next, h->base, h->base_size)) return free(next.text), snprintf(why, why_cap, "out of memory"), 0;
    return commit(h, next, why, why_cap);
}

/* the top of `from` becomes what is on disk; what was goes to `to` under the same step's number */
static int move(CarHandling *h, Snapshot *from, int *from_n, Snapshot *to, int *to_n)
{
    char why[PATH + 64];
    follow_disk(h);
    if (*from_n == 0 || !write_file(h->path, from[*from_n - 1].text, from[*from_n - 1].size, why, sizeof why)) return 0;
    Snapshot next = from[--*from_n], old = h->now;
    old.seq = next.seq;
    push(to, to_n, old);
    h->now = next;
    return 1;
}

int car_handling_undo(CarHandling *h) { return move(h, h->undo, &h->undos, h->redo, &h->redos); }
int car_handling_redo(CarHandling *h) { return move(h, h->redo, &h->redos, h->undo, &h->undos); }
void car_handling_drop_redo(CarHandling *h) { clear(h->redo, &h->redos); }
unsigned long car_handling_undo_seq(const CarHandling *h) { return h->undos > 0 ? h->undo[h->undos - 1].seq : 0; }
unsigned long car_handling_redo_seq(const CarHandling *h) { return h->redos > 0 ? h->redo[h->redos - 1].seq : 0; }

CarHandling *car_handling_open(const char *kit, char *why, size_t why_cap)
{
    why[0] = '\0';
    CarHandling *h = calloc(1, sizeof *h);
    if (h == NULL) return snprintf(why, why_cap, "out of memory"), NULL;
    snprintf(h->path, sizeof h->path, "%s/specs/specs.tsv", kit);
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *bytes = fsio_read_file(h->path, &size, &err);
    if (bytes != NULL) {
        h->opened = copy((const char *)bytes, size), h->now.text = copy((const char *)bytes, size);
        h->opened_size = h->now.size = size;
        h->now.grip[0] = h->now.grip[1] = 100;
    }
    free(bytes);
    if (h->opened != NULL && h->now.text != NULL) return h;
    snprintf(why, why_cap, "this kit has no specs/specs.tsv to edit (it keeps the game's own file)");
    car_handling_free(h);
    return NULL;
}

void car_handling_free(CarHandling *h)
{
    if (h == NULL) return;
    clear(h->undo, &h->undos), clear(h->redo, &h->redos);
    free(h->opened), free(h->now.text), free(h->base), free(h);
}

int car_handling_range(const char *cd, int id, double *lo, double *hi)
{
    if (id < 0 || id >= CH_COUNT || SETTINGS[id].kind == K_PERCENT || SETTINGS[id].kind == K_GRIP) return 0;   /* percents count from each car's own */
    const char *words[CAR_PHYSICS_WORDS];
    const int n = car_physics_words(words, CAR_PHYSICS_WORDS);
    int found = 0;
    for (int m = 0; m < n && m < RACE_CARS; ++m) {   /* the eight you drive: the Warrior, last, is a traffic car */
        char why[300];
        size_t size = 0;
        char *text = car_physics_table(cd, car_physics_stem(words[m]), 0, &size, why, sizeof why);
        double v;
        if (text != NULL && read_setting(text, size, text, size, NULL, id, &v)) {
            if (!found || v < *lo) *lo = v;
            if (!found || v > *hi) *hi = v;
            found = 1;
        }
        free(text);
    }
    return found;
}

int car_handling_curve_range(const char *cd, int *lo, int *hi, int max)
{
    const char *words[CAR_PHYSICS_WORDS];
    const int n = car_physics_words(words, CAR_PHYSICS_WORDS);
    int count = 0;
    for (int m = 0; m < n && m < RACE_CARS; ++m) {
        char why[300];
        size_t size = 0;
        char *text = car_physics_table(cd, car_physics_stem(words[m]), 0, &size, why, sizeof why);
        int t[CAR_HANDLING_CURVE];
        const int points = text != NULL ? curve_of(text, size, t, CAR_HANDLING_CURVE) : 0;
        for (int i = 0; i < points && i < max; ++i) {
            if (i >= count || t[i] < lo[i]) lo[i] = t[i];
            if (i >= count || t[i] > hi[i]) hi[i] = t[i];
        }
        if (points > count) count = points < max ? points : max;
        free(text);
    }
    return count;
}
