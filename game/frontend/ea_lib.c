/* EA's picture and shape library over game/sys (ea_lib.h) */
#include "game/frontend/ea_lib.h"

#include "formats/fsh.h"
#include "game/gfx/flat.h"
#include "game/sys/palette.h"
#include "game/sys/pointer.h"
#include "game/sys/port_log.h"
#include "game/sys/resource.h"
#include "game/sys/shape_bank.h"
#include "game/sys/video.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BANKS = 32, PICTURES = 16, ENTRY_HEADER = 16, TYPE_BITMAP = 0x7b };
/* pictures are numbered from here, banks from 1, so one free (00475260) can take either */
enum { PICTURE_BASE = 0x80 };
/* a picture's shape handle: this bit and its slot; real shapes are pointers into a bank */
enum { PICTURE_SHAPE = 0x40000000 };

static uint8_t *banks[BANKS];
static uint8_t *pictures[PICTURES];  /* each a raw shape: the 16-byte header, then w x h pixels */
static int32_t screen;
static int32_t selected;  /* the picture drawing goes to, 0 the back buffer */

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static uint8_t *bank_of(int32_t bank) { return bank >= 1 && bank <= BANKS ? banks[bank - 1] : NULL; }
static uint8_t *picture_of(int32_t picture)
{
    return picture > PICTURE_BASE && picture <= PICTURE_BASE + PICTURES ? pictures[picture - PICTURE_BASE - 1] : NULL;
}

/* port: a bank the search and the menus cannot read within its bytes (shape_bank_valid: a damaged or hostile mod's) is refused as
 * a missing one is */
static int32_t bank_put(uint8_t *data, size_t size, const char *name)
{
    if (data != NULL && !shape_bank_valid(data, size)) {
        port_log("ea_bank_load: %s is not a shape bank the game can read\n", name);
        resource_free(data);
        return 0;
    }
    for (int i = 0; i < BANKS; i++) {
        if (banks[i] != NULL) continue;
        banks[i] = data;
        if (banks[i] == NULL) port_log("ea_bank_load: cannot read %s\n", name);
        return banks[i] != NULL ? i + 1 : 0;
    }
    port_log("ea_bank_load: no room for %s\n", name);
    resource_free(data);
    return 0;
}

int32_t ea_bank_load(const char *name)
{
    size_t size;
    uint8_t *const data = resource_load_art(name, &size);
    return bank_put(data, size, name);
}

int32_t ea_bank_put(uint8_t *data, size_t size, const char *name)
{
    return bank_put(data, size, name);   /* resource_free is free() */
}

int32_t ea_bank_load_path(const char *path)
{
    size_t size;
    uint8_t *const data = resource_load(path, &size);
    return bank_put(data, size, path);
}

void ea_bank_free(int32_t bank)
{
    uint8_t *const b = bank_of(bank);
    if (b == NULL) return;
    resource_free(b);
    banks[bank - 1] = NULL;
}

enum { GREY_TYPE = 0x22 };   /* a palette, 6 bits a channel */

/* port: the '!pal' of a menu whose bank is missing, refused (shape_bank_valid) or has none: a grey ramp, 6 bits a channel as the
 * CD's. Every menu reads its '!pal' as it is; the original aborts the game. */
static const uint8_t *grey_palette(void)
{
    static uint8_t shape[ENTRY_HEADER + PALETTE_BYTES];
    if (shape[0] == 0) {
        shape[0] = GREY_TYPE, shape[4] = 0, shape[5] = 1, shape[6] = 1;   /* 256 x 1 */
        for (int i = 0; i < PALETTE_BYTES; i++) shape[ENTRY_HEADER + i] = (uint8_t)(i / 3 >> 2);
    }
    return shape;
}

const uint8_t *ea_shape(int32_t bank, const char *tag)
{
    uint8_t *const b = bank_of(bank);
    const uint8_t *const s = b != NULL ? shape_bank_find(b, (const uint8_t *)tag) : NULL;
    if (s != NULL) return s;
    port_log("ea_shape: no %.4s\n", tag);
    return memcmp(tag, "!pal", 4) == 0 ? grey_palette() : NULL;
}

int32_t ea_picture_new(int32_t w, int32_t h)
{
    if (w <= 0 || h <= 0) return 0;
    for (int i = 0; i < PICTURES; i++) {
        if (pictures[i] != NULL) continue;
        uint8_t *const p = calloc(ENTRY_HEADER + (size_t)w * (size_t)h, 1);
        if (p == NULL) return 0;
        p[0] = TYPE_BITMAP;
        p[4] = (uint8_t)w, p[5] = (uint8_t)(w >> 8), p[6] = (uint8_t)h, p[7] = (uint8_t)(h >> 8);
        pictures[i] = p;
        return PICTURE_BASE + i + 1;
    }
    port_log("ea_picture_new: no room\n");
    return 0;
}

void ea_picture_free(int32_t picture)
{
    uint8_t *const p = picture_of(picture);
    if (p == NULL) return;
    if (picture == screen) screen = 0;
    if (picture == selected) ea_select_default();
    free(p);
    pictures[picture - PICTURE_BASE - 1] = NULL;
}

void ea_free(int32_t handle)
{
    if (handle > PICTURE_BASE) ea_picture_free(handle);
    else ea_bank_free(handle);
}

int32_t ea_picture_shape(int32_t picture)
{
    return picture_of(picture) != NULL ? PICTURE_SHAPE | picture : 0;
}

uint8_t *ea_picture_pixels(int32_t picture, int32_t *w, int32_t *h)
{
    uint8_t *const p = picture_of(picture);
    if (p == NULL) return NULL;
    *w = le16(p + 4), *h = le16(p + 6);
    return p + ENTRY_HEADER;
}

int32_t ea_screen(void)
{
    return *ea_screen_slot();
}

int32_t *ea_screen_slot(void)
{
    if (screen == 0) screen = ea_picture_new(VIDEO_WIDTH, VIDEO_HEIGHT);
    return &screen;
}

/* the screen picture freed if there is one, so the next ea_screen makes a new one: nothing is allocated here */
void ea_screen_release(void)
{
    if (screen != 0) ea_picture_free(screen);
}

void ea_select(int32_t picture)
{
    uint8_t *const p = picture_of(picture);
    if (p == NULL) {
        ea_select_default();
        return;
    }
    video_select_target(p + ENTRY_HEADER, le16(p + 4), le16(p + 6));
    selected = picture;
}

void ea_select_default(void)
{
    video_select_target(NULL, 0, 0);
    selected = 0;
}

/* a raw shape (a bank's entry or a picture's) as an FshEntry; 0 when it is none */
static int entry_of(const uint8_t *shape, FshEntry *e)
{
    const uintptr_t v = (uintptr_t)shape;
    if ((v & ~(uintptr_t)0xff) == PICTURE_SHAPE) shape = picture_of((int32_t)(v & 0xff));
    if (shape == NULL) return 0;
    memset(e, 0, sizeof *e);
    e->type = shape[0];
    e->width = le16(shape + 4);
    e->height = le16(shape + 6);
    for (int i = 0; i < 4; i++) e->misc[i] = (int16_t)le16(shape + 8 + 2 * i);
    e->payload = shape + ENTRY_HEADER;
    e->payload_size = (size_t)e->width * e->height;
    return e->type == TYPE_BITMAP;
}

void ea_blit_own(const uint8_t *shape)
{
    FshEntry e;
    if (entry_of(shape, &e)) video_blit_at_own_position(&e);
}

void ea_blit_masked(const uint8_t *shape)
{
    FshEntry e;
    if (entry_of(shape, &e)) video_blit_transparent_at_own_position(&e);
}

void ea_restore(int32_t shape, int32_t x, int32_t y)
{
    FshEntry e;
    if (entry_of((const uint8_t *)(intptr_t)shape, &e)) video_blit(&e, x, y);
}

void ea_blit_at(const uint8_t *shape, int32_t x, int32_t y)
{
    FshEntry e;
    if (entry_of(shape, &e)) video_blit(&e, x, y);
}

void ea_blit_masked_at(const uint8_t *shape, int32_t x, int32_t y)
{
    FshEntry e;
    if (entry_of(shape, &e)) video_blit_transparent(&e, x, y);
}

void ea_save(int32_t shape, int32_t x, int32_t y)
{
    FshEntry e;
    if (!entry_of((const uint8_t *)(intptr_t)shape, &e)) return;
    video_read_rect(x, y, e.width, e.height, (uint8_t *)(uintptr_t)e.payload);
}

static uint8_t *shade;  /* 004826f0's table */

void ea_shade_table(int32_t r, const uint8_t *pal, uint8_t *table)
{
    palette_shade_table(pal, palette_usable(), r, table);  /* 004c5ff8, as the last race start left it */
}

void ea_shade_set(uint8_t *table)
{
    shade = table;
}

/* the drawing's target, whole */
static QuadTarget quad_target(void)
{
    int w, h;
    uint8_t *const p = video_target(&w, &h);
    return (QuadTarget){ p, w, 0, 0, w, h };
}

void ea_shade_polygon(int32_t count, const int32_t *xy)
{
    if (shade == NULL) return;
    const QuadTarget t = quad_target();
    flat_polygon_shade(&t, shade, count, xy, 0);
}

int32_t ea_colour(int32_t rgb)
{
    uint8_t pal[PALETTE_BYTES];
    video_get_palette(pal);
    return palette_nearest(pal, palette_usable(), rgb >> 16 & 0xff, rgb >> 8 & 0xff, rgb & 0xff);
}

void ea_frame(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t colour)
{
    const QuadTarget t = quad_target();
    flat_frame_rect(&t, x0, y0, x1, y1, (uint32_t)colour);
}

void ea_fill(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t colour)
{
    const QuadTarget t = quad_target();
    flat_fill_rect(&t, x0, y0, x1 - x0, y1 - y0, (uint32_t)colour);
}

void ea_clip(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    pointer_range(x0, y0, x1, y1);
}
