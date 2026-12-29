/* See catalogue_index.h. */
#include "catalogue/catalogue_index.h"
#include "formats/zip.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int refuse(char *why, size_t cap, const char *format, ...) __attribute__((format(printf, 3, 4)));
static int refuse(char *why, size_t cap, const char *format, ...)
{
    if (why != NULL && cap > 0) {
        va_list ap;
        va_start(ap, format);
        vsnprintf(why, cap, format, ap);
        va_end(ap);
    }
    return 0;
}

enum { KIND_TEXT, KIND_ID, KIND_TYPE, KIND_FORMAT, KIND_LICENCE, KIND_YESNO, KIND_URL, KIND_SIZE, KIND_THUMB_SIZE, KIND_SHA, KIND_SERIAL, KIND_DATE, KIND_INDEX_FORMAT };

typedef struct {
    const char *key;
    size_t offset, cap;   /* the field in the section's struct, and its size (a text's: with the NUL) */
    int kind, required;
} Field;

#define FIELD(type, member, kind, required) { #member, offsetof(type, member), sizeof ((type *)0)->member, kind, required }

typedef struct {
    int format;
    uint64_t serial;
    char date[CATALOGUE_DATE_LEN + 1];
} Header;

static const Field HEADER[] = {
    FIELD(Header, format, KIND_INDEX_FORMAT, 1),
    FIELD(Header, serial, KIND_SERIAL, 1),
    FIELD(Header, date, KIND_DATE, 1),
};

static const Field ENTRY[] = {
    FIELD(CatalogueEntry, id, KIND_ID, 1),
    FIELD(CatalogueEntry, name, KIND_TEXT, 1),
    FIELD(CatalogueEntry, type, KIND_TYPE, 1),
    FIELD(CatalogueEntry, version, KIND_TEXT, 1),
    FIELD(CatalogueEntry, format, KIND_FORMAT, 0),
    FIELD(CatalogueEntry, author, KIND_TEXT, 1),
    FIELD(CatalogueEntry, licence, KIND_LICENCE, 1),
    FIELD(CatalogueEntry, description, KIND_TEXT, 0),
    FIELD(CatalogueEntry, requires_cd, KIND_YESNO, 0),
    FIELD(CatalogueEntry, url, KIND_URL, 1),
    FIELD(CatalogueEntry, size, KIND_SIZE, 1),
    FIELD(CatalogueEntry, sha256, KIND_SHA, 1),
    FIELD(CatalogueEntry, thumb_url, KIND_URL, 0),
    FIELD(CatalogueEntry, thumb_size, KIND_THUMB_SIZE, 0),
    FIELD(CatalogueEntry, thumb_sha256, KIND_SHA, 0),
};

static const Field WITHDRAWN[] = {
    FIELD(CatalogueWithdrawn, id, KIND_ID, 1),
    FIELD(CatalogueWithdrawn, sha256, KIND_SHA, 1),
    FIELD(CatalogueWithdrawn, reason, KIND_TEXT, 1),
};

#define COUNT(a) (sizeof(a) / sizeof(a)[0])
enum { THUMB_URL = 12, THUMB_SHA = 14 };   /* ENTRY's: the three come together or not at all */

typedef struct {
    const Field *fields;
    size_t count;
    void *record;          /* NULL before the first section: the header */
    uint32_t seen;         /* the fields given, by their place in the table */
    const char *name;
} Section;

/* a whole number of digits only, from 1 to `max` */
static int number(const char *s, uint64_t max, uint64_t *out)
{
    uint64_t v = 0;
    if (*s == '\0') return 0;
    for (; *s != '\0'; s++) {
        const uint64_t d = (uint64_t)(*s - '0');   /* of a character below '0' a huge one */
        if (*s < '0' || *s > '9' || d > max || v > (max - d) / 10) return 0;
        v = v * 10 + d;
    }
    *out = v;
    return v >= 1;
}

static int digit_of(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static int sha_value(const char *s, uint8_t out[32])
{
    if (strlen(s) != 64) return 0;
    for (size_t i = 0; i < 32; i++) {
        const int hi = digit_of(s[2 * i]), lo = digit_of(s[2 * i + 1]);
        if (hi < 0 || lo < 0) return 0;
        out[i] = (uint8_t)(hi << 4 | lo);
    }
    return 1;
}

static int name_char(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-'; }

/* a name of the address or of the URL at `p`: its length, 0 when there is none or it is "." or ".." (which would leave the path once curl joined it) */
static size_t name_length(const char *p)
{
    size_t n = 0;
    while (name_char(p[n])) n++;
    return n > 0 && p[0] == '.' && (n == 1 || (n == 2 && p[1] == '.')) ? 0 : n;
}

/* the length of the releases address `s` starts with, 0 when it starts with none */
static size_t address_length(const char *s)
{
    static const char HOST[] = "https://github.com/", TAIL[] = "/releases/download/";
    if (strncmp(s, HOST, sizeof HOST - 1) != 0) return 0;
    const char *p = s + sizeof HOST - 1;
    size_t n = name_length(p);
    if (n == 0 || p[n] != '/') return 0;
    p += n + 1;
    n = name_length(p);
    if (n == 0 || strncmp(p + n, TAIL, sizeof TAIL - 1) != 0) return 0;
    return (size_t)(p + n + sizeof TAIL - 1 - s);
}

int catalogue_address_ok(const char *address)
{
    const size_t n = address_length(address);
    return n > 0 && n <= CATALOGUE_ADDRESS_MAX && address[n] == '\0';
}

static const char *past_space(const char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    return p;
}

int catalogue_address_parse(const char *json, char *out, size_t cap)
{
    if (cap > 0) out[0] = '\0';
    const char *p = strstr(json, "\"url\"");
    if (p == NULL) return 0;
    p = past_space(p + 5);
    if (*p != ':') return 0;
    p = past_space(p + 1);
    if (*p++ != '"') return 0;
    const char *const end = strchr(p, '"');
    if (end == NULL || (size_t)(end - p) >= cap) return 0;
    memcpy(out, p, (size_t)(end - p));
    out[end - p] = '\0';
    if (catalogue_address_ok(out)) return 1;
    out[0] = '\0';
    return 0;
}

/* <address><tag>/<file> and nothing else */
static int url_ok(const char *s, const char *address)
{
    const size_t prefix = address == NULL ? address_length(s) : strlen(address);
    if (strlen(s) > CATALOGUE_URL_MAX || prefix == 0 || (address != NULL && strncmp(s, address, prefix) != 0)) return 0;
    const char *p = s + prefix;
    for (int part = 0; part < 2; part++) {
        const size_t n = name_length(p);
        if (n == 0) return 0;
        p += n;
        if (part == 0 && *p++ != '/') return 0;
    }
    return *p == '\0';
}

static int date_ok(const char *s)
{
    if (strlen(s) != CATALOGUE_DATE_LEN) return 0;
    for (size_t i = 0; i < CATALOGUE_DATE_LEN; i++)
        if (i == 4 || i == 7 ? s[i] != '-' : s[i] < '0' || s[i] > '9') return 0;
    return 1;
}

static int set(const Field *f, void *record, const char *v, const char *address)
{
    char *const at = (char *)record + f->offset;
    uint64_t n = 0;
    switch (f->kind) {
    case KIND_ID:
        if (!mod_ini_id_ok(v)) return 0;
        break;
    case KIND_TEXT:
        if (*v == '\0') return 0;
        break;
    case KIND_LICENCE:
        for (const char *p = v; *p != '\0'; p++)
            if (!name_char(*p) && *p != '+') return 0;
        if (*v == '\0') return 0;
        break;
    case KIND_URL:
        if (!url_ok(v, address)) return 0;
        break;
    case KIND_DATE:
        if (!date_ok(v)) return 0;
        break;
    case KIND_TYPE:
        if (strcmp(v, "tweak") == 0) n = MOD_TYPE_TWEAK;
        else if (strcmp(v, "car") == 0) n = MOD_TYPE_CAR;
        else if (strcmp(v, "track") == 0) n = MOD_TYPE_TRACK;
        else if (strcmp(v, "edition") == 0) n = MOD_TYPE_EDITION;   /* port (BYTES-685): recipes of other mods */
        else if (strcmp(v, "tournament") == 0) n = MOD_TYPE_TOURNAMENT;
        else return 0;
        break;
    case KIND_YESNO:
        if (strcmp(v, "yes") == 0) n = 1;
        else if (strcmp(v, "no") != 0) return 0;
        break;
    case KIND_FORMAT:
        if (!number(v, 99, &n)) return 0;
        break;
    case KIND_INDEX_FORMAT:
        if (!number(v, CATALOGUE_FORMAT, &n)) return 0;
        break;
    case KIND_SIZE:
        if (!number(v, ZIP_MAX_SIZE, &n)) return 0;
        break;
    case KIND_THUMB_SIZE:
        if (!number(v, CATALOGUE_THUMB_MAX, &n)) return 0;
        break;
    case KIND_SERIAL:
        if (!number(v, UINT64_MAX, &n)) return 0;
        break;
    case KIND_SHA:
        return sha_value(v, (uint8_t *)at);
    }
    switch (f->kind) {
    case KIND_ID:
    case KIND_TEXT:
    case KIND_LICENCE:
    case KIND_URL:
    case KIND_DATE: {
        const size_t len = strlen(v);
        if (len >= f->cap) return 0;
        memcpy(at, v, len + 1);
        break;
    }
    case KIND_SIZE:
    case KIND_THUMB_SIZE: {
        const uint32_t u = (uint32_t)n;
        memcpy(at, &u, sizeof u);
        break;
    }
    case KIND_SERIAL:
        memcpy(at, &n, sizeof n);
        break;
    default: {
        const int i = (int)n;
        memcpy(at, &i, sizeof i);
        break;
    }
    }
    return 1;
}

/* the section's required keys are there */
static int finish(const Section *s, char *why, size_t cap)
{
    for (size_t i = 0; i < s->count; i++)
        if (s->fields[i].required && !(s->seen & 1u << i)) return refuse(why, cap, "%s has no %s=", s->name, s->fields[i].key);
    if (s->fields == ENTRY) {
        const uint32_t thumb = s->seen >> THUMB_URL & 7u;
        if (thumb != 0 && thumb != 7) return refuse(why, cap, "a thumbnail needs thumb_url=, thumb_size= and thumb_sha256=");
    }
    return 1;
}

/* `array` (of `count` records of `size` bytes) with room for one more, zeroed; NULL when out of memory, and then `array` is as it was */
static void *grown(void *array, size_t count, size_t size)
{
    if ((count & (count - 1)) == 0) {   /* full at each power of two */
        array = realloc(array, (count == 0 ? 1 : count * 2) * size);
        if (array == NULL) return NULL;
    }
    memset((char *)array + count * size, 0, size);
    return array;
}

static int open_section(Catalogue *out, Section *s, const char *name, char *why, size_t cap)
{
    if (strcmp(name, "[entry]") == 0) {
        if (out->entries == CATALOGUE_ENTRIES_MAX) return refuse(why, cap, "more than %d entries", CATALOGUE_ENTRIES_MAX);
        CatalogueEntry *all = grown(out->entry, out->entries, sizeof *all);
        if (all == NULL) return refuse(why, cap, "out of memory");
        out->entry = all;
        CatalogueEntry *e = &all[out->entries++];
        e->format = 1;
        *s = (Section){ ENTRY, COUNT(ENTRY), e, 0, "an entry" };
    } else if (strcmp(name, "[withdrawn]") == 0) {
        if (out->withdrawals == CATALOGUE_WITHDRAWN_MAX) return refuse(why, cap, "more than %d withdrawn", CATALOGUE_WITHDRAWN_MAX);
        CatalogueWithdrawn *all = grown(out->withdrawn, out->withdrawals, sizeof *all);
        if (all == NULL) return refuse(why, cap, "out of memory");
        out->withdrawn = all;
        CatalogueWithdrawn *w = &all[out->withdrawals++];
        *s = (Section){ WITHDRAWN, COUNT(WITHDRAWN), w, 0, "a withdrawn piece" };
    } else
        return refuse(why, cap, "an unknown section");
    return 1;
}

static int read_line(Catalogue *out, Header *header, Section *s, char *line, const char *address, char *why, size_t cap)
{
    while (*line == ' ' || *line == '\t') line++;
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == ' ' || line[n - 1] == '\t' || line[n - 1] == '\r')) line[--n] = '\0';
    if (n == 0 || line[0] == '#') return 1;
    if (!mod_ini_text_clean((const unsigned char *)line, n)) return refuse(why, cap, "a line holds what is not text");
    if (line[0] == '[') return finish(s, why, cap) && open_section(out, s, line, why, cap);

    char *eq = strchr(line, '=');
    if (eq == NULL) return refuse(why, cap, "a line has no =");
    char *value = eq + 1;
    while (eq > line && (eq[-1] == ' ' || eq[-1] == '\t')) eq--;
    *eq = '\0';
    while (*value == ' ' || *value == '\t') value++;
    for (size_t i = 0; i < s->count; i++) {
        if (strcmp(s->fields[i].key, line) != 0) continue;
        if (s->seen & 1u << i) return refuse(why, cap, "%s= is there twice", line);
        s->seen |= 1u << i;
        if (!set(&s->fields[i], s->record != NULL ? s->record : (void *)header, value, address)) return refuse(why, cap, "the value of %s= is not one", line);
        return 1;
    }
    return 1;   /* a key of a later version */
}

static int read_all(char *text, const char *address, Catalogue *out, char *why, size_t cap)
{
    Header header = { 0 };
    Section s = { HEADER, COUNT(HEADER), NULL, 0, "the index" };
    for (char *line = text, *next; line != NULL; line = next) {
        next = strchr(line, '\n');
        if (next != NULL) *next++ = '\0';
        if (!read_line(out, &header, &s, line, address, why, cap)) return 0;   /* a section's opening checks the one before, the header first */
    }
    if (!finish(&s, why, cap)) return 0;
    out->serial = header.serial;
    memcpy(out->date, header.date, sizeof out->date);
    for (size_t i = 0; i < out->entries; i++)
        for (size_t k = 0; k < i; k++)
            if (strcmp(out->entry[i].id, out->entry[k].id) == 0) return refuse(why, cap, "%s is there twice", out->entry[i].id);
    return 1;
}

int catalogue_parse(const uint8_t *data, size_t size, const char *address, Catalogue *out, char *why, size_t why_cap)
{
    memset(out, 0, sizeof *out);
    if (size > CATALOGUE_MAX_SIZE) return refuse(why, why_cap, "the index is over %d bytes", CATALOGUE_MAX_SIZE);
    if (size > 0 && memchr(data, '\0', size) != NULL) return refuse(why, why_cap, "the index is not a text file");
    char *text = malloc(size + 1);
    if (text == NULL) return refuse(why, why_cap, "out of memory");
    memcpy(text, data, size);
    text[size] = '\0';
    const int ok = read_all(text, address, out, why, why_cap);
    free(text);
    if (!ok) catalogue_free(out);
    return ok;
}

void catalogue_free(Catalogue *c)
{
    free(c->entry);
    free(c->withdrawn);
    memset(c, 0, sizeof *c);
}
