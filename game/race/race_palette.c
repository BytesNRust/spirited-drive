/* The race's screen palette (race_palette.h). */
#include "game/race/race_palette.h"

#include "formats/palette_tint.h"
#include "game/gfx/inverse_map.h"
#include "game/sys/fixed_math.h"
#include "game/sys/palette.h"
#include "game/sys/shape_bank.h"
#include "game/race/car_registry.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum {
    CAR_COLOURS = 0xfa,          /* 0048f220(0, 0xfa, ...): the rest stay as they are */
    TRACK_COLOURS = 0xff,        /* 00446fd0: 0..0xfe matched, 0xff itself */
    LIGHTS_FIRST = 0xfa,         /* the police lights, 0xfa..0xfd */
    LIGHTS = 4,
    OWN_COLOUR = 0xfe,
    MESH_SLOTS = 2,              /* 004574ec: the slots whose mesh colours are found again */
    BANK_COUNT = 8,              /* SHPI: shapes at +8, then name and offset pairs from +0x10 */
    BANK_DIRECTORY = 0x10,
    BANK_ENTRY = 8,
    SHAPE_WIDTH = 4,             /* words, signed */
    SHAPE_HEIGHT = 6,
    SHAPE_PIXELS = 0x10,
    HIDDEN_MARK = '!',
    PALETTE_SCREEN_BITS = 8,     /* 00476460: 004c6130 <= 8 */
    OPAQUE = 0xff,
    TINT_SHIFT_DIVIDE = 0x100,   /* the channel scales are 8.8 */
    SATURATION_MAX = 0x10000,
    CHANNEL_MAX = 0x3f,
    SLOT_TABLE = 10,             /* 004c56d0, 004c56f8, 004c5720: 10 dwords each */
    OWN_FLAGGED = 8,             /* car +0x174: no colours of its own */
    PLAYBACK_RACE_TYPE = 1,
    PLAYBACK_SKIPPED_SLOT = 2,
    POLICE_LIGHTS_FIRST = 0xfa,
    CARPAL_FIRST = 0x48,         /* 004c5748, 004c574c */
    CARPAL_COUNT = 0x48,
    FOLLOWED_FIRST = 0x30,
    FOLLOWED_COUNT = 0x18,
    FOLLOWED_OWN = 0x47,
    TINT_ALL = 0x100,
    RGB_PALETTE_TYPE = 0x24,     /* an 8-bit '!PAL': 004572e0 hangs on it */
    RACING_TYPE = 2,
    ENABLED_FILL = 0xff,         /* 00481ef0 over 0..0xfe; 0xff is cleared below anyway */
    SLOT1_OWN = 0x5f,
    OFF_FIRST = 0xfa
};

static const int32_t SLOT_FIRST[SLOT_TABLE] = { 0x30, 0x48, 0, 0x60, 0x68, 0x70, 0x78, 0x80, 0x88, 0x90 };  /* 004c56d0 */
static const int32_t SLOT_COUNT[SLOT_TABLE] = { 0x17, 0x17, 0, 8, 8, 8, 8, 8, 8, 8 };                      /* 004c56f8 */
static const uint8_t SLOT_OWN[SLOT_TABLE] = { 0x47, 0x5f, 0, 0, 0, 0, 0, 0, 0, 0 };                        /* 004c5720 */
/* 004c578c, the model lights: formats/car_brake_lamp.h car_brake_lamp_rows (Studio colours the brake lamp from the same table) */
/* 004c5610: the police lights' four colours, then (004c561c) the other phase of the flash */
const uint8_t race_palette_police_light[2 * 4 * 3] = { 63, 0, 32, 48, 0, 16, 32, 0, 63, 16, 0, 48,
                                                       32, 0, 63, 16, 0, 48, 63, 0, 32, 48, 0, 16 };
static const uint8_t PAL_NAME[4] = { '!', 'P', 'A', 'L' };                                                /* 004b1160 */

static uint32_t le32(const uint8_t *b)
{
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

static int32_t le16s(const uint8_t *b)
{
    return (int16_t)(uint16_t)((uint32_t)b[0] | (uint32_t)b[1] << 8);
}

void race_palette_table(RacePalette *p, int first, int count, const uint8_t *rgb)
{
    const PaletteMatch m = { p->inverse, p->screen, p->enabled };
    for (int i = first; i < first + count; i++, rgb += 3) {
        const uint32_t packed = (uint32_t)rgb[2] | (uint32_t)rgb[1] << 8 | (uint32_t)rgb[0] << 16;
        const int colour = palette_match_rgb(&m, packed);
        if (i >= 0 && i < RACE_PALETTE_COLOURS)
            p->table[i] = (uint8_t)colour;
    }
}

/* Every shape not named "!..." through the table, last shape first. */
static void remap_shapes(RacePalette *p, uint8_t *bank)
{
    for (uint32_t i = le32(bank + BANK_COUNT); i-- > 0;) {
        const uint8_t *entry = bank + BANK_DIRECTORY + BANK_ENTRY * i;
        if (entry[0] == HIDDEN_MARK)
            continue;
        uint8_t *shape = bank + le32(entry + 4);
        const uint32_t pixels = (uint32_t)le16s(shape + SHAPE_WIDTH) * (uint32_t)le16s(shape + SHAPE_HEIGHT);
        palette_remap_pixels(shape + SHAPE_PIXELS, p->table, pixels);
    }
}

void race_palette_remap_bank(RacePalette *p, uint8_t *bank, const uint8_t *palette6, int32_t slot, uint32_t police)
{
    uint8_t rgb[RACE_PALETTE_COLOURS * 3];
    palette_6_to_8(RACE_PALETTE_COLOURS, palette6, rgb);
    race_palette_table(p, 0, CAR_COLOURS, rgb);
    const uint8_t own = (uint32_t)slot < RACE_PALETTE_SLOTS ? p->slot_colours[slot] : 0;
    if (own != 0) {
        p->unknown_50ad2e[LIGHTS] = own;
        p->table[OWN_COLOUR] = own;
    }
    if (slot >= 0 && slot < 32 && (police >> slot & 1u))
        for (int k = 0; k < LIGHTS; k++) {
            p->unknown_50ad2e[k] = (uint8_t)(LIGHTS_FIRST + k);
            p->table[LIGHTS_FIRST + k] = (uint8_t)(LIGHTS_FIRST + k);
        }
    remap_shapes(p, bank);
}

void race_palette_bank_entries(const uint8_t *bank, uint8_t used[RACE_PALETTE_COLOURS])
{
    for (uint32_t i = le32(bank + BANK_COUNT); i-- > 0;) {
        const uint8_t *entry = bank + BANK_DIRECTORY + BANK_ENTRY * i;
        if (entry[0] == HIDDEN_MARK)
            continue;
        const uint8_t *shape = bank + le32(entry + 4);
        const uint32_t pixels = (uint32_t)le16s(shape + SHAPE_WIDTH) * (uint32_t)le16s(shape + SHAPE_HEIGHT);
        for (uint32_t k = 0; k < pixels; k++)
            used[shape[SHAPE_PIXELS + k]] = 1;
    }
}

int race_palette_bank_off(const RacePalette *p, const uint8_t *mapped, const uint8_t *own, const uint8_t *palette6)
{
    uint64_t sum = 0, count = 0;
    for (uint32_t i = le32(mapped + BANK_COUNT); i-- > 0;) {
        const uint8_t *entry = mapped + BANK_DIRECTORY + BANK_ENTRY * i;
        if (entry[0] == HIDDEN_MARK) continue;
        const uint32_t at = le32(entry + 4);
        const uint32_t pixels = (uint32_t)le16s(mapped + at + SHAPE_WIDTH) * (uint32_t)le16s(mapped + at + SHAPE_HEIGHT);
        for (uint32_t k = at + SHAPE_PIXELS; k < at + SHAPE_PIXELS + pixels; k++) {
            if (own[k] >= OFF_FIRST) continue;   /* the lamps' and the see-through: entries, not colours */
            uint8_t shown[3];
            race_palette_read(p, mapped[k], 1, shown);
            for (int c = 0; c < 3; c++) sum += (uint64_t)abs((int)shown[c] - (int)palette6[3 * own[k] + c]);
            count += 3;
        }
    }
    return count > 0 ? (int)(sum / count) : 0;
}

void race_palette_remap_track_bank(RacePalette *p, uint8_t *bank, const uint8_t *palette6)
{
    uint8_t rgb[RACE_PALETTE_COLOURS * 3];
    palette_6_to_8(RACE_PALETTE_COLOURS, palette6, rgb);
    race_palette_table(p, 0, TRACK_COLOURS, rgb);
    p->table[TRACK_COLOURS] = TRACK_COLOURS;
    remap_shapes(p, bank);
}

enum { GREY_TURN = 4, COLOURED_TURN = 8, GREY_REACH = 8 };   /* the most a grey's channels differ (a step of 6 bits), the least a coloured entry's do, and how far the grey entry may be (at 12 a
                                                                       * dark patch of Autumn Valley's asphalt took the grey of the road around it and was lost), */
enum { REACH_OF_TURN = 70 };   /* or this percent of the coloured entry's turn when that is more: a strong colour is worse than a grey farther off (Alpine 3 with the Diablo: 65 took (56, 56, 77), the greys 13 and 16 away) */

static int turn(const uint8_t *rgb)
{
    const int high = rgb[0] > rgb[1] ? rgb[0] : rgb[1], low = rgb[0] < rgb[1] ? rgb[0] : rgb[1];
    return (high > rgb[2] ? high : rgb[2]) - (low < rgb[2] ? low : rgb[2]);
}

/* the grey entry nearest `rgb` that a search may pick, -1 when none is within `reach` */
static int nearest_grey(const RacePalette *p, const uint8_t *rgb, int reach)
{
    int best = reach + 1, found = -1;
    for (int e = 0; e < TRACK_COLOURS; e++) {
        const uint8_t *c = p->screen_rgbx + 4 * e;
        const int d = abs((int)c[1] - (int)rgb[1]);
        if (p->enabled[e] && turn(c) <= GREY_TURN && d < best) best = d, found = e;
    }
    return found;
}

void race_palette_remap_world_bank(RacePalette *p, uint8_t *bank, const uint8_t *palette6, int greys)
{
    if (!greys) {
        race_palette_remap_track_bank(p, bank, palette6);
        return;
    }
    uint8_t rgb[RACE_PALETTE_COLOURS * 3];
    palette_6_to_8(RACE_PALETTE_COLOURS, palette6, rgb);
    race_palette_table(p, 0, TRACK_COLOURS, rgb);
    p->table[TRACK_COLOURS] = TRACK_COLOURS;
    for (int i = 0; i < OWN_COLOUR; i++) {   /* not the marks of the shadow and see-through texels */
        const int coloured = turn(p->screen_rgbx + 4 * p->table[i]), far = coloured * REACH_OF_TURN / 100;
        if (turn(rgb + 3 * i) > GREY_TURN || coloured < COLOURED_TURN) continue;
        const int grey = nearest_grey(p, rgb + 3 * i, far > GREY_REACH ? far : GREY_REACH);
        if (grey >= 0) p->table[i] = (uint8_t)grey;
    }
    remap_shapes(p, bank);
}

void race_palette_queue(RacePalette *p, int32_t first, int32_t count, const uint8_t *colours)
{
    if ((uint32_t)p->write_count >= RACE_PALETTE_WRITES)
        return;
    p->writes[p->write_count] = (RacePaletteWrite){ first, count, colours };
    p->write_count++;
}

void race_palette_set_tint(RacePalette *p, int32_t red, int32_t green, int32_t blue, int32_t saturation,
                           int32_t brightness)
{
    p->tint = (RacePaletteTint){ brightness, red, saturation, green, blue };
    p->tint_ready = 1;
}

void race_palette_queue_bank(RacePalette *p, uint8_t *bank, const uint8_t *palette, int32_t first, int32_t count)
{
    if ((uint32_t)p->bank_count >= RACE_PALETTE_BANKS)
        return;
    p->banks[p->bank_count] = (RacePaletteBank){ bank, palette, first, count };
    p->bank_count++;
}

static uint8_t to_8_bits(uint8_t v)
{
    return (uint8_t)(v << 2 | v >> 4);
}

void race_palette_write(RacePalette *p, int32_t first, int32_t count, const uint8_t *colours)
{
    for (int32_t i = first; i != (int32_t)((uint32_t)first + (uint32_t)count); i++, colours += 3) {
        const uint8_t r = to_8_bits(colours[0]), g = to_8_bits(colours[1]), b = to_8_bits(colours[2]);
        if (i < 0 || i >= RACE_PALETTE_COLOURS)
            continue;
        uint8_t *rgbx = p->screen_rgbx + 4 * i, *bgra = p->screen + 4 * i;
        rgbx[0] = r, rgbx[1] = g, rgbx[2] = b, rgbx[3] = 0;
        bgra[0] = b, bgra[1] = g, bgra[2] = r, bgra[3] = OPAQUE;
    }
    p->changed = 1;
    if (p->screen_bits <= PALETTE_SCREEN_BITS && (p->palette_device & 1) != 0) {
        p->handed++;
        p->changed = 0;
    }
}

void race_palette_apply(RacePalette *p)
{
    for (int32_t i = 0; i < p->write_count && i < RACE_PALETTE_WRITES; i++) {
        const RacePaletteWrite *w = &p->writes[i];
        if (w->colours != NULL)
            race_palette_write(p, w->first, w->count, w->colours);
    }
    p->write_count = 0;
}

void race_palette_tint(RacePalette *p, int32_t first, int32_t end, uint8_t *colours)
{
    if (p->tint_ready == 0)
        return;
    palette_tint_colours(&p->tint, first, end, colours);
}

void race_palette_tint_shape(RacePalette *p, uint8_t *shape)
{
    const int16_t width = (int16_t)(shape[4] | shape[5] << 8), height = (int16_t)(shape[6] | shape[7] << 8);
    race_palette_tint(p, 0, (int32_t)((uint32_t)width * (uint32_t)height) / 3, shape + 0x10);
}

/* every car from the one common block and the followed car's own: the 8-car race's way, and (port) More traffic's, whose cars are more
 * than the slot tables' ten rows hold */
static int common_colours(const RaceState *race) { return race->race_type >= RACING_TYPE || race->car_count > RACE_FIELD; }

static const uint8_t *model_light(const Car *car)
{
    const int32_t lamp = car != NULL ? car_registry_lamp_model(car->model) : -1;   /* port (dep59 3b): an added car's are the standard red */
    return lamp >= 0 && lamp < RACE_PALETTE_MODEL_LIGHTS ? car_brake_lamp_rows + 3 * lamp : NULL;
}

static void cars_each_own(RacePalette *p, const RaceState *race, const uint8_t *const own[RACE_CARS])
{
    for (int32_t i = 0; i < race->car_count && i < RACE_CARS && i < SLOT_TABLE; i++) {
        const Car *car = race->cars[i];
        if (car == NULL || (car->flags_174 & OWN_FLAGGED) != 0)
            continue;
        if (race->race_type == PLAYBACK_RACE_TYPE && race->playback != 0 && i == PLAYBACK_SKIPPED_SLOT)
            continue;
        race_palette_queue(p, SLOT_FIRST[i], SLOT_COUNT[i], own[i]);
        p->slot_colours[i] = SLOT_OWN[i];
        if (p->slot_colours[i] != 0)
            race_palette_queue(p, p->slot_colours[i], 1, model_light(race->cars[0]));
    }
    race_palette_queue(p, POLICE_LIGHTS_FIRST, 4, race_palette_police_light);
}

void race_palette_cars(RacePalette *p, const RaceState *race, const uint8_t *const own[RACE_CARS], uint8_t *carpal)
{
    if (!common_colours(race)) {
        cars_each_own(p, race, own);
        return;
    }
    p->carpal = carpal;
    uint8_t *pal = carpal != NULL ? shape_bank_find(carpal, PAL_NAME) : NULL;
    if (pal == NULL || (uint32_t)race->player >= RACE_PLAYERS)
        return;
    race_palette_tint(p, 0, TINT_ALL, pal + SHAPE_PIXELS);
    race_palette_queue(p, CARPAL_FIRST, CARPAL_COUNT, pal + SHAPE_PIXELS);
    race_palette_queue(p, FOLLOWED_FIRST, FOLLOWED_COUNT, own[race->player]);
    if (race->race_type < RACING_TYPE)   /* a head-to-head has its police car */
        race_palette_queue(p, POLICE_LIGHTS_FIRST, 4, race_palette_police_light);
    if (pal[0] == RGB_PALETTE_TYPE)
        return;
    for (int32_t i = 0; i < race->car_count && i < RACE_PALETTE_SLOTS; i++) {
        p->slot_colours[i] = i == race->player ? FOLLOWED_OWN : 0;
        if (p->slot_colours[i] != 0)
            race_palette_queue(p, p->slot_colours[i], 1, model_light(race->cars[race->player]));
    }
}

void race_palette_enabled_mask(const RacePalette *p, const RaceState *race, uint8_t out[RACE_PALETTE_COLOURS])
{
    for (int i = 0; i < ENABLED_FILL; i++)
        out[i] = 1;
    out[FOLLOWED_OWN] = 0;
    if (!common_colours(race))
        out[SLOT1_OWN] = 0;
    for (int i = OFF_FIRST; i < RACE_PALETTE_COLOURS; i++)
        out[i] = 0;
    for (int32_t i = 0; i < race->car_count && i < RACE_PALETTE_SLOTS; i++)
        if (p->slot_colours[i] != 0)
            out[p->slot_colours[i]] = 0;
}

void race_palette_enable(RacePalette *p, const RaceState *race)
{
    race_palette_enabled_mask(p, race, p->enabled);
    p->inverse = NULL;
    palette_usable_set(p->enabled);  /* 004c5ff8 is the menus' too: they search it after the race */
}

int race_palette_blocks(const RaceState *race, int have_carpal, RacePaletteBlock out[RACE_PALETTE_BLOCKS])
{
    int n = 0;
    if (common_colours(race)) {
        if (!have_carpal || (uint32_t)race->player >= RACE_PLAYERS)
            return 0;
        out[n++] = (RacePaletteBlock){ FOLLOWED_FIRST, FOLLOWED_COUNT - 1, race->player };   /* 0x47 is the model's light */
        out[n++] = (RacePaletteBlock){ CARPAL_FIRST, CARPAL_COUNT, -1 };
        return n;
    }
    for (int32_t i = 0; i < race->car_count && i < RACE_CARS && i < SLOT_TABLE; i++) {
        const Car *car = race->cars[i];
        if (car == NULL || (car->flags_174 & OWN_FLAGGED) != 0 || SLOT_COUNT[i] == 0)
            continue;
        if (race->race_type == PLAYBACK_RACE_TYPE && race->playback != 0 && i == PLAYBACK_SKIPPED_SLOT)
            continue;
        out[n++] = (RacePaletteBlock){ SLOT_FIRST[i], SLOT_COUNT[i], i };
    }
    return n;
}

int race_palette_inverse(RacePalette *p)
{
    p->inverse = NULL;
    memset(p->inverse_table, 0, sizeof p->inverse_table);  /* the original's block as 00474cdc gives it */
    if (!inverse_map_build(p->screen, p->enabled, p->inverse_table)) return 0;
    p->inverse = p->inverse_table;
    return 1;
}

/* 0049f380 */
static uint32_t lerp16(uint32_t a, uint32_t b, int32_t t)
{
    const int64_t product = (int64_t)(int32_t)(b - a) * t;
    return a + (uint32_t)(product >> 16) + (uint32_t)((product >> 15) & 1);
}

void race_palette_fade(const RacePalette *p, int32_t red, int32_t green, int32_t blue, const uint8_t *copy6,
                       uint8_t out[RACE_FADE_BYTES])
{
    const PaletteMatch m = { p->inverse, p->screen, p->enabled };
    const uint32_t target[3] = { (uint32_t)red, (uint32_t)green, (uint32_t)blue };
    out[0] = (uint8_t)palette_match_rgb(&m, target[0] << 16 | target[1] << 8 | target[2]);
    out[1] = (uint8_t)red, out[2] = (uint8_t)green, out[3] = (uint8_t)blue;
    uint8_t *o = out + 4;
    for (int level = 0; level < RACE_FADE_LEVELS; level++) {
        const int32_t t = ((level + 1) << 16) / RACE_FADE_LEVELS;
        for (int c = 0; c < RACE_PALETTE_COLOURS; c++) {
            uint32_t ch[3];
            for (int k = 0; k < 3; k++) ch[k] = lerp16((uint32_t)copy6[3 * c + k] << 2, target[k], t);
            *o++ = (uint8_t)palette_match_rgb(&m, ch[0] << 16 | ch[1] << 8 | ch[2]);
        }
    }
}

void race_palette_remap_car(RacePalette *p, int32_t slot, const RaceCarArt *a, uint32_t police)
{
    const PaletteMatch m = { p->inverse, p->screen, p->enabled };
    if (a->bank != NULL) race_palette_remap_bank(p, a->bank, a->palette, slot, police);
    if (a->bank2 != NULL) race_palette_remap_bank(p, a->bank2, a->palette2, slot, police);
    if (slot < MESH_SLOTS && a->mesh != NULL) object3d_match_colours(a->mesh, &m);
}

void race_palette_remap_cars(RacePalette *p, int32_t car_count, const RaceCarArt art[RACE_CARS], uint32_t police)
{
    for (int32_t slot = 0; slot < car_count && slot < RACE_CARS; slot++) race_palette_remap_car(p, slot, &art[slot], police);
}

void race_palette_read(const RacePalette *p, int32_t first, int32_t count, uint8_t *out)
{
    const uint8_t *e = p->screen + (ptrdiff_t)first * PALETTE_MATCH_ENTRY_BYTES;
    for (int32_t i = 0; i < count; i++, e += PALETTE_MATCH_ENTRY_BYTES, out += 3) {
        out[0] = e[2] >> 2;
        out[1] = e[1] >> 2;
        out[2] = e[0] >> 2;
    }
}

enum { NEAREST_ENTRIES = 0xff, NEAREST_START = 99999 };

static int32_t distance(int32_t a, int32_t b)
{
    const int32_t d = a - b;
    return d < 1 ? -d : d;
}

int32_t race_palette_nearest(RacePalette *p, int32_t red, int32_t green, int32_t blue)
{
    race_palette_read(p, 0, RACE_PALETTE_COLOURS, p->copy);
    int32_t best = NEAREST_START, found = 0;
    for (int32_t i = 0; i < NEAREST_ENTRIES; i++) {
        const uint8_t *c = p->copy + 3 * i;
        const int32_t d = distance(c[2], blue) + distance(c[0], red) + distance(c[1], green);
        if (d < best) best = d, found = i;
    }
    return found;
}

void race_palette_map_banks(RacePalette *p, void (*after)(void *ctx), void *ctx)
{
    for (int32_t i = 0; i < p->bank_count && i < RACE_PALETTE_BANKS; i++)  /* port guard: the queue's 100 rows */
        race_palette_remap_track_bank(p, p->banks[i].bank, p->banks[i].palette);
    p->bank_count = 0;
    after(ctx);
}

enum { LAST_ENTRY = 0xff, LAST_GREY = 0x14 };

void race_palette_last_grey(void (*write)(void *ctx, int32_t first, int32_t count, const uint8_t *colours), void *ctx)
{
    const uint8_t grey[3] = { LAST_GREY, LAST_GREY, LAST_GREY };
    write(ctx, LAST_ENTRY, 1, grey);
}
