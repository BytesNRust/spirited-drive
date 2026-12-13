/* See car_handling.h. */
#include "car_handling.h"

#include "car_physics_from.h"
#include "studio/fsio.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RACE_CARS = 8, PATH = 1024 };

typedef struct {
    size_t at, len;       /* the value's cell in the text */
    long long lo, hi;     /* what the row's type holds */
    char type[8];
} Cell;

/* the row types with a number: record_exchange.h's, without the byte rows */
static const struct { const char *name; long long lo, hi; } TYPES[] = {
    { "i32", INT32_MIN, INT32_MAX }, { "u32", 0, UINT32_MAX }, { "i16", INT16_MIN, INT16_MAX },
    { "u16", 0, UINT16_MAX },        { "i8", INT8_MIN, INT8_MAX }, { "u8", 0, UINT8_MAX },
};

/* the end of the cell at `p`: the next tab, or `end` */
static const char *cell_end(const char *p, const char *end)
{
    const char *t = memchr(p, '\t', (size_t)(end - p));
    return t != NULL ? t : end;
}

/* the `index`th value of the row called `name`; 0 when there is no such row or place, or the row holds bytes */
static int find_cell(const char *text, size_t size, const char *name, int index, Cell *out)
{
    const char *end = text + size;
    for (const char *p = text; p < end;) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        const char *stop = nl != NULL ? nl : end, *next = nl != NULL ? nl + 1 : end;
        while (stop > p && stop[-1] == '\r') --stop;
        const char *off_end = *p != '#' ? cell_end(p, stop) : stop;
        const char *cell = off_end < stop ? off_end + 1 : stop;
        const char *name_end = cell_end(cell, stop);
        if ((size_t)(name_end - cell) != strlen(name) || memcmp(cell, name, strlen(name)) != 0) {
            p = next;
            continue;
        }
        const char *type = name_end < stop ? name_end + 1 : stop, *type_end = cell_end(type, stop);
        size_t t = 0;
        while (t < sizeof TYPES / sizeof TYPES[0] && (strlen(TYPES[t].name) != (size_t)(type_end - type) || memcmp(TYPES[t].name, type, (size_t)(type_end - type)) != 0)) ++t;
        if (t == sizeof TYPES / sizeof TYPES[0] || index < 0) return 0;
        const char *v = type_end;
        for (int i = 0; i <= index; ++i) {
            if (v >= stop) return 0;
            const char *value = v + 1, *value_end = cell_end(value, stop);
            if (i == index) {
                out->at = (size_t)(value - text), out->len = (size_t)(value_end - value);
                out->lo = TYPES[t].lo, out->hi = TYPES[t].hi;
                snprintf(out->type, sizeof out->type, "%s", TYPES[t].name);
                return out->len > 0;
            }
            v = value_end;
        }
        return 0;
    }
    return 0;
}

static int number(const char *text, const Cell *c, long long *value)
{
    char word[32], *end = NULL;
    if (c->len >= sizeof word) return 0;
    memcpy(word, text + c->at, c->len);
    word[c->len] = '\0';
    *value = strtoll(word, &end, 0);
    return *end == '\0';
}

static void table_path(char *out, size_t cap, const char *kit, int pdn) { snprintf(out, cap, "%s/specs/%s.tsv", kit, pdn ? "pdn" : "specs"); }

int car_handling_get(const char *kit, int pdn, const char *name, int index, long long *value)
{
    char path[PATH];
    table_path(path, sizeof path, kit, pdn);
    ExchangeError err = { { 0 } };
    size_t size = 0;
    char *text = (char *)fsio_read_file(path, &size, &err);
    Cell c;
    const int ok = text != NULL && find_cell(text, size, name, index, &c) && number(text, &c, value);
    free(text);
    return ok;
}

/* `text` with the cell replaced by `value`, over `path` through "<path>.new" */
static int replace(const char *path, const char *text, size_t size, const Cell *c, long long value, char *why, size_t cap)
{
    char word[32], tmp[PATH + 8];
    const size_t n = (size_t)snprintf(word, sizeof word, "%lld", value), used = size - c->len + n;
    char *out = malloc(used + 1);
    if (out == NULL) return snprintf(why, cap, "out of memory"), 0;
    memcpy(out, text, c->at);
    memcpy(out + c->at, word, n);
    memcpy(out + c->at + n, text + c->at + c->len, size - c->at - c->len);
    ExchangeError err = { { 0 } };
    snprintf(tmp, sizeof tmp, "%s.new", path);
    int ok = fsio_write_file(tmp, (const uint8_t *)out, used, 1, &err);
    free(out);
    if (!ok) snprintf(why, cap, "cannot write: %s", err.message);
    else if (rename(tmp, path) != 0) ok = 0, snprintf(why, cap, "cannot replace: %s", path);
    if (!ok) remove(tmp);
    return ok;
}

int car_handling_set(const char *kit, int pdn, const char *name, int index, long long value, char *why, size_t why_cap)
{
    why[0] = '\0';
    char path[PATH];
    table_path(path, sizeof path, kit, pdn);
    ExchangeError err = { { 0 } };
    size_t size = 0;
    char *text = (char *)fsio_read_file(path, &size, &err);
    if (text == NULL) return snprintf(why, why_cap, "this kit has no such file (a kit without it keeps the game's own): %s", path), 0;
    Cell c;
    int ok = 0;
    if (!find_cell(text, size, name, index, &c)) snprintf(why, why_cap, "%s has no number called %s there", pdn ? "pdn.tsv" : "specs.tsv", name);
    else if (value < c.lo || value > c.hi) snprintf(why, why_cap, "%s is %s: %lld does not fit", name, c.type, value);
    else ok = replace(path, text, size, &c, value, why, why_cap);
    free(text);
    return ok;
}

int car_handling_range(const char *cd, int pdn, const char *name, int index, long long *lo, long long *hi)
{
    const char *words[CAR_PHYSICS_WORDS];
    const int n = car_physics_words(words, CAR_PHYSICS_WORDS);
    int found = 0;
    for (int m = 0; m < n && m < RACE_CARS; ++m) {   /* the eight you drive: the Warrior, last, is a traffic car */
        char why[300];
        size_t size = 0;
        char *text = car_physics_table(cd, car_physics_stem(words[m]), pdn, &size, why, sizeof why);
        Cell c;
        long long v;
        if (text != NULL && find_cell(text, size, name, index, &c) && number(text, &c, &v)) {
            if (!found || v < *lo) *lo = v;
            if (!found || v > *hi) *hi = v;
            found = 1;
        }
        free(text);
    }
    return found;
}
