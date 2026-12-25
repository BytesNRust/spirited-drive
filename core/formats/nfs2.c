/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/nfs2.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { BIGF_COUNT = 8, BIGF_ENTRIES = 16, TEXT_ENTRY = 12, TEXT_OFFSET = 8, TEXT_FIRST_CAR = 93, NAME_MOST = 32 };

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }

/* the car menu's names are the file's strings from TEXT_FIRST_CAR on, in the order of these codes; the other cars' places are not known */
static const char *const MENU[] = { "mcf1", "ff50", "f355", "gt90", "idgo", "mach", "jagr", "lgt1", "espr", "nazc", "cala", "isde" };

/* the disc's traffic vehicles, by the names its program knows them; the disc names none in words, so these are ours */
static const struct { const char *code, *name; } TRAFFIC[] = {
    { "army", "NFS II Army Truck" }, { "bmw5", "NFS II BMW 5" }, { "bug", "NFS II Beetle" }, { "citr", "NFS II Citroen 2CV" },
    { "comc", "NFS II Pickup" }, { "land", "NFS II Land Cruiser" }, { "merc", "NFS II Mercedes" }, { "miat", "NFS II Miata" },
    { "quat", "NFS II Quattro" }, { "sbus", "NFS II School Bus" }, { "semi", "NFS II Semi Truck" }, { "snow", "NFS II Snow Truck" },
    { "vana", "NFS II Vanagon" }, { "volw", "NFS II Volvo Wagon" }, { "vwfb", "NFS II VW Fastback" }, { "yj", "NFS II Jeep" },
};

static const char *traffic_name(const char *code)
{
    for (size_t i = 0; i < sizeof TRAFFIC / sizeof TRAFFIC[0]; i++)
        if (strcasecmp(TRAFFIC[i].code, code) == 0) return TRAFFIC[i].name;
    return NULL;
}

/* Latin-1's 0xC0 to 0xFF as plain letters */
static const char FOLD[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";

static int by_code(const void *a, const void *b) { return strcmp(((const Nfs2Car *)a)->code, ((const Nfs2Car *)b)->code); }

/* the car `code` (the name before its last '.') when the member is `.ext` of it */
static int member_of(const char *name, size_t length, const char *ext, char code[NFS2_CODE])
{
    const size_t e = strlen(ext);
    if (length <= e + 1 || length - e - 1 >= NFS2_CODE || name[length - e - 1] != '.' || strncasecmp(name + length - e, ext, e) != 0) return 0;
    for (size_t i = 0; i + e + 1 < length; i++) code[i] = (char)tolower((unsigned char)name[i]);
    code[length - e - 1] = '\0';
    return 1;
}

int nfs2_viv_cars(const uint8_t *viv, size_t size, Nfs2Car *out, int cap, ExchangeError *err)
{
    if (size < BIGF_ENTRIES || memcmp(viv, "BIGF", 4) != 0) { exchange_fail(err, "not a BIGF archive"); return 0; }
    const uint32_t count = be32(viv + BIGF_COUNT);
    int n = 0;
    /* the .dat members first: they say which cars there are */
    size_t at = BIGF_ENTRIES;
    for (uint32_t i = 0; i < count; i++) {
        if (at + 8 > size) break;
        const uint32_t offset = be32(viv + at), span = be32(viv + at + 4);
        size_t end = at += 8;
        while (end < size && viv[end] != '\0') end++;
        if (end >= size) break;
        char code[NFS2_CODE];
        if (member_of((const char *)viv + at, end - at, "dat", code) && span == NFS2_DAT_BYTES && offset <= size && span <= size - offset) {
            int known = 0;
            for (int k = 0; k < n; k++) known |= strcmp(out[k].code, code) == 0;
            if (!known && n < cap) {
                memset(&out[n], 0, sizeof out[n]);
                memcpy(out[n].code, code, strlen(code) + 1);
                out[n].dat = viv + offset, out[n].dat_size = span;
                n++;
            }
        }
        at = end + 1;
    }
    /* then their meshes */
    at = BIGF_ENTRIES;
    for (uint32_t i = 0; i < count; i++) {
        if (at + 8 > size) break;
        const uint32_t offset = be32(viv + at), span = be32(viv + at + 4);
        size_t end = at += 8;
        while (end < size && viv[end] != '\0') end++;
        if (end >= size) break;
        char code[NFS2_CODE];
        if (member_of((const char *)viv + at, end - at, "geo", code) && offset <= size && span <= size - offset) {
            int known = 0;
            for (int k = 0; k < n; k++) known |= strcmp(out[k].code, code) == 0;
            if (!known && n < cap && traffic_name(code) != NULL) {
                memset(&out[n], 0, sizeof out[n]);
                memcpy(out[n++].code, code, strlen(code) + 1);
            }
            for (int k = 0; k < n; k++)
                if (strcmp(out[k].code, code) == 0 && out[k].geo == NULL) out[k].geo = viv + offset, out[k].geo_size = span;
        }
        at = end + 1;
    }
    if (n == 0) { exchange_fail(err, "no car in the archive"); return 0; }
    qsort(out, (size_t)n, sizeof out[0], by_code);
    return n;
}

int nfs2_menu_place(const char *code)
{
    for (size_t i = 0; i < sizeof MENU / sizeof MENU[0]; i++)
        if (strcasecmp(MENU[i], code) == 0) return (int)i;
    return -1;
}

int nfs2_car_name(const uint8_t *text, size_t len, const char *code, char *name, size_t cap)
{
    if (cap == 0) return 0;
    name[0] = '\0';
    const char *own = traffic_name(code);
    if (own != NULL) return snprintf(name, cap, "%s", own) > 0;
    const int place = nfs2_menu_place(code);
    if (place < 0 || len < TEXT_ENTRY) return 0;
    const uint32_t first = le32(text + TEXT_OFFSET);   /* the first string: where the index ends */
    const size_t entries = first / TEXT_ENTRY;
    const size_t index = (size_t)TEXT_FIRST_CAR + (size_t)place;
    if (first > len || first % TEXT_ENTRY != 0 || index >= entries) return 0;
    const uint32_t at = le32(text + index * TEXT_ENTRY + TEXT_OFFSET);
    if (at < first || at >= len) return 0;
    size_t n = 0;
    for (size_t i = at; i < len && text[i] != '\0' && n + 1 < cap && n < NAME_MOST; i++) {
        const uint8_t c = text[i];
        name[n++] = c >= 0xC0 ? FOLD[c - 0xC0] : c < 0x20 || c > 0x7e || c == ':' || c == ',' ? '?' : (char)c;   /* an accent goes: Latin-1's letters as their plain ones */
    }
    name[n] = '\0';
    return n > 0;
}
