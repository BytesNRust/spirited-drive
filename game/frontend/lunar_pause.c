/* port (dep59 Lunar, 0.15.1): see lunar_pause.h. */
#include "game/frontend/lunar_pause.h"

#include "formats/fsh.h"

#include <string.h>

enum { COLOURS = 256, PALETTE_BYTES = COLOURS * 3, TOP = 63 };   /* the art's palette: 6-bit VGA values */

/* the bank's shape named `name` as an entry, when the bank reads */
static int entry_named(const uint8_t *bank, size_t size, const char name[4], FshEntry *e)
{
    Fsh fsh;
    uint32_t at = 0;
    return bank != NULL && fsh_open(&fsh, bank, size) == FSH_OK && fsh_find(&fsh, name, &at) == FSH_OK && fsh_entry(&fsh, at, e) == FSH_OK;
}

static int bitmap(const FshEntry *e) { return e->type == FSH_TYPE_BITMAP && (uint64_t)e->width * e->height <= e->payload_size; }

/* the entries the pause art's pictures use; 0 when one of them is not a bitmap that reads */
static int used_by_art(const uint8_t *bank, size_t size, uint8_t used[COLOURS])
{
    Fsh fsh;
    memset(used, 0, COLOURS);
    if (fsh_open(&fsh, bank, size) != FSH_OK) return 0;
    for (uint32_t i = 0; i < fsh.count; i++) {
        FshEntry e;
        if (fsh_entry(&fsh, i, &e) != FSH_OK) return 0;
        if (e.name[0] == '!') continue;   /* the palette */
        if (!bitmap(&e)) return 0;
        for (size_t p = 0; p < (size_t)e.width * e.height; p++) used[e.payload[p]] = 1;
    }
    return 1;
}

/* the racing line's red: a red with little else */
static int red(const uint8_t *c) { return c[0] >= TOP * 3 / 4 && c[1] * 4 <= c[0] && c[2] * 4 <= c[0]; }

/* a colour's brightness, 0..TOP */
static int brightness(const uint8_t *c) { return (c[0] * 299 + c[1] * 587 + c[2] * 114 + 500) / 1000; }

int lunar_pause_grey(uint8_t *pause, size_t pause_size, uint8_t *map, size_t map_size)
{
    FshEntry pal, pic;
    uint8_t used[COLOURS];
    if (!entry_named(pause, pause_size, "!pal", &pal) || pal.payload_size < PALETTE_BYTES || !entry_named(map, map_size, "0000", &pic) ||
        !bitmap(&pic) || !used_by_art(pause, pause_size, used))
        return 0;
    uint8_t ramp[COLOURS];
    int greys = 0;
    for (int i = 0; i < COLOURS; i++)
        if (!used[i]) ramp[greys++] = (uint8_t)i;
    if (greys < LUNAR_PAUSE_MIN_GREYS) return 0;
    if (greys > TOP + 1) greys = TOP + 1;   /* a level each */
    uint8_t *const rgb = pause + (pal.payload - pause);
    uint8_t *const px = map + (pic.payload - map);
    uint8_t shade[COLOURS];   /* what each of the map's entries becomes: worked out on the palette as it was, before the ramp */
    for (int i = 0; i < COLOURS; i++) {
        const uint8_t *c = rgb + 3 * i;
        shade[i] = used[i] && red(c) ? (uint8_t)i : ramp[(brightness(c) * (greys - 1) + TOP / 2) / TOP];
    }
    for (int k = 0; k < greys; k++) memset(rgb + 3 * ramp[k], (TOP * k + (greys - 1) / 2) / (greys - 1), 3);
    for (size_t p = 0; p < (size_t)pic.width * pic.height; p++) px[p] = shade[px[p]];
    return 1;
}
