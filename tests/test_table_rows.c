/* port: the tables made again for only some entries (modern_tables_rows_only): the rows asked for are made as a full rebuild makes them, the others stay as they were.
 * A palette whose only change is an entry the searches cannot pick (the exe's brake lamp) is then a patch of that entry's row, not a rebuild. */
#include "tests/test.h"

#include "game/sys/palette.h"
#include "viewer/modern_road.h"

#include <string.h>

enum { LAMP = 71 };

typedef uint8_t Table[MODERN_FOG_LEVELS][256];

static uint8_t pal_a[768], pal_b[768], rows[256];

static void make_palettes(void)
{
    for (int i = 0; i < 256; i++) pal_a[3 * i] = (uint8_t)i, pal_a[3 * i + 1] = (uint8_t)(255 - i), pal_a[3 * i + 2] = (uint8_t)(i * 3);
    pal_a[3 * LAMP] = 60, pal_a[3 * LAMP + 1] = 12, pal_a[3 * LAMP + 2] = 12;
    memcpy(pal_b, pal_a, sizeof pal_b);
    pal_b[3 * LAMP] = 251, pal_b[3 * LAMP + 1] = 20, pal_b[3 * LAMP + 2] = 20;
    rows[LAMP] = 1;
}

static void check_patch(void (*make)(const uint8_t *palette, Table out))
{
    static Table full_a, full_b, patched;
    make(pal_a, full_a), make(pal_b, full_b);
    CHECK(memcmp(full_a, full_b, sizeof full_a) != 0);   /* the flip moves the lamp's row */
    memcpy(patched, full_a, sizeof patched);
    modern_tables_rows_only(rows);
    make(pal_b, patched);
    modern_tables_rows_only(NULL);
    CHECK(memcmp(patched, full_b, sizeof patched) == 0);
    memcpy(patched, full_a, sizeof patched);
    modern_tables_rows_only(rows);
    make(pal_a, patched);
    modern_tables_rows_only(NULL);
    CHECK(memcmp(patched, full_a, sizeof patched) == 0);   /* the same palette: nothing moved */
    uint8_t pal_c[768];   /* another entry moved too: its row is not asked for, so it stays as it was */
    static Table full_c;
    memcpy(pal_c, pal_b, sizeof pal_c);
    pal_c[3 * 5] ^= 0x80, pal_c[3 * 5 + 1] ^= 0x80, pal_c[3 * 5 + 2] ^= 0x80;
    make(pal_c, full_c);
    memcpy(patched, full_a, sizeof patched);
    modern_tables_rows_only(rows);
    make(pal_c, patched);
    modern_tables_rows_only(NULL);
    int other_rows_kept = 1, lamp_row_made = 1;
    for (int l = 0; l < MODERN_FOG_LEVELS; l++) {
        if (patched[l][5] != full_a[l][5]) other_rows_kept = 0;
        if (patched[l][LAMP] != full_c[l][LAMP]) lamp_row_made = 0;
    }
    CHECK(other_rows_kept && lamp_row_made);
    CHECK(memcmp(full_a, full_c, sizeof full_a) != 0);
}

static const float tint[3] = { 0.8f, 0.7f, 0.6f }, cast[3] = { 1.0f, 0.9f, 0.7f }, add[3] = { 30, 20, 10 }, fogc[3] = { 150, 160, 170 };
static const uint8_t fogu[3] = { 150, 160, 170 };

static void make_light(const uint8_t *p, Table o) { modern_light_tables(p, tint, o); }
static void make_cast(const uint8_t *p, Table o) { modern_light_tables_cast(p, tint, cast, o); }
static void make_add(const uint8_t *p, Table o) { modern_light_tables_add(p, tint, add, o); }
static void make_add_hue(const uint8_t *p, Table o) { modern_light_tables_add_hue(p, tint, add, o); }
static void make_tunnel(const uint8_t *p, Table o) { modern_tunnel_tables(p, tint, cast, 0.2f, o); }
static void make_tunnel_add(const uint8_t *p, Table o) { modern_tunnel_tables_add(p, tint, cast, 0.2f, add, o); }
static void make_tunnel_add_hue(const uint8_t *p, Table o) { modern_tunnel_tables_add_hue(p, tint, cast, 0.2f, add, o); }
static void make_fog(const uint8_t *p, Table o) { modern_fog_tables(p, fogu, o); }

int main(void)
{
    (void)fogc;
    uint8_t usable[256];
    memset(usable, 1, sizeof usable);
    usable[LAMP] = 0, usable[0xfe] = usable[0xff] = 0;
    palette_usable_set(usable);   /* the brake lamp's entry: not one a search picks */
    make_palettes();
    check_patch(make_light), check_patch(make_cast), check_patch(make_add), check_patch(make_add_hue);
    check_patch(make_tunnel), check_patch(make_tunnel_add), check_patch(make_tunnel_add_hue), check_patch(make_fog);
    return TEST_REPORT();
}
