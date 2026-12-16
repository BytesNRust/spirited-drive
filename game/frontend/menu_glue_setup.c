/* port (dep59 showcase, PR C): the SETUP tile and panel of the CD showcase pages (showcase.h ShowcasePlus), in the Color tile's place as the
 * CD's own tile. The CD pages' palette is the art's 256 colours, fixed: everything here is drawn in the nearest of them to the colour it
 * wants (2026-11-18, style (c): no dither, the stone and the Supra's engine approximated to the page's palette). The panel is a modal
 * over General: Color (the car's variants), Transmission, ABS and Traction control, Options' own settings kept at once; it opens and closes
 * with the stone shutter of the CD's lists (added_gallery_setup.h) and its sound. The style (the tile's picture, the panel's ground, the
 * shutter) is made in art_make: one place to change it. */
#include "game/frontend/menu_glue_private.h"

#include "game/frontend/added_gallery.h"
#include "game/frontend/added_gallery_setup.h"
#include "game/frontend/car_records_screen.h"
#include "formats/stock_content.h"
#include "game/frontend/cg_setup.h"
#include "game/race/car_paint.h"
#include "game/frontend/gallery_label.h"
#include "game/frontend/net_setup.h"
#include "game/frontend/gallery_layout.h"
#include "game/race/car_variant.h"
#include "game/sys/palette.h"

#include <string.h>

enum {
    BORDER = 2, LIT_COLOUR = 0xe8b800, DARK_COLOUR = 0x141414, SHADOW_KEPT = 30, CREAM_RGB = 0xe8d3b7, YELLOW_RGB = 0xffce06,
    TRIANGLE_HALF = 8, TRIANGLE_COLOUR = 0xbfac98, TRIANGLE_OUTLINE = 0x141414, TRANSPARENT = 0xff, SHUTTER_TICKS = 9, SHUTTER_SOUND = 0x49, MOVED_SOUND = 0x47,
    ROWS = 4, ROW_COLOUR = 0, ROW_TRANSMISSION = 1, ROW_ABS = 2, ROW_TRACTION = 3, NOT_OFFERED = 2, RELEASE_FRAMES = 300
};

static struct {
    SetupArt art;
    uint8_t tile[GL_COL_W * GL_COL_H];
    uint8_t pal[768];     /* the palette the art was made for */
    int made, tile_ok;
    uint8_t *bank_tile;   /* FRONTEND/SHOW/SUPRA.QFS, read once */
    size_t bank_tile_size;
    uint8_t flag[SHOWCASE_TILE_W * SHOWCASE_TILE_H];   /* RECORDS' tile: the chequered flag of FRONTEND/ART/WINNER.QFS on the page's palette */
    int flag_ok;
    uint8_t *bank_flag;
    size_t bank_flag_size;
} setup;

static int variant_model(int car) { return race_head_to_head_model((int16_t)car); }

/* the art for `palette` (8 bits a channel): made again when the palette is not the one it was made for */
static void art_make(const uint8_t *palette)
{
    if (setup.made && memcmp(setup.pal, palette, sizeof setup.pal) == 0) return;
    uint8_t usable[256], pointer[256] = { 0 };
    pointer_colours_used(pointer);
    for (int i = 0; i < 256; i++) usable[i] = !pointer[i] && i != TRANSPARENT;
    memcpy(setup.pal, palette, sizeof setup.pal);
    size_t size = 0;
    uint8_t *file = resource_load_art("option/loadanim.qfs", &size);
    if (file == NULL || !added_gallery_setup_art(&setup.art, file, size, palette, usable)) port_log("showcase setup: the panel's stone was not made\n");
    resource_free(file);
    if (setup.bank_tile == NULL) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%ssupra.qfs", resource_root(), resource_german() ? "frontend/gshow/" : "frontend/show/");
        setup.bank_tile = resource_load(path, &setup.bank_tile_size);
    }
    setup.tile_ok = setup.bank_tile != NULL && added_gallery_setup_tile(setup.tile, setup.bank_tile, setup.bank_tile_size, palette, usable);
    if (setup.bank_flag == NULL) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%swinner.qfs", resource_root(), resource_german() ? "frontend/gart/" : "frontend/art/");
        setup.bank_flag = resource_load(path, &setup.bank_flag_size);
    }
    uint8_t rgb[GL_VID_W * GL_VID_H * 3];   /* the flag at the added page's tile; this tile has a few more rows: each takes its nearest */
    setup.flag_ok = setup.bank_flag != NULL && added_gallery_flag_rgb(rgb, setup.bank_flag, setup.bank_flag_size);
    for (int y = 0; setup.flag_ok && y < SHOWCASE_TILE_H; y++)
        for (int x = 0; x < SHOWCASE_TILE_W; x++) {
            const uint8_t *c = rgb + 3 * ((y * GL_VID_H / SHOWCASE_TILE_H) * GL_VID_W + x * GL_VID_W / SHOWCASE_TILE_W);
            setup.flag[y * SHOWCASE_TILE_W + x] = (uint8_t)palette_nearest(palette, usable, c[0], c[1], c[2]);
        }
    setup.made = 1;
}

/* --- drawing on the screen's picture --- */

typedef struct {
    uint8_t *to;
    int w, h;
} Target;

static int target_get(Target *t)
{
    int32_t w = 0, h = 0;
    t->to = ea_picture_pixels(ea_screen(), &w, &h);
    t->w = w, t->h = h;
    return t->to != NULL;
}

static void fill(const Target *t, int x0, int y0, int x1, int y1, int index)
{
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < t->h; y++)
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < t->w; x++) t->to[y * t->w + x] = (uint8_t)index;
}

static void edge(const Target *t, int x0, int y0, int x1, int y1, int index)
{
    fill(t, x0, y0, x1, y0, index), fill(t, x0, y1, x1, y1, index), fill(t, x0, y0, x0, y1, index), fill(t, x1, y0, x1, y1, index);
}

/* an arrow GL_ARROW_W x GL_ARROW_H pointing left or right, its top left at (x, y), over a black one a pixel down and right */
static void arrow(const Target *t, int x, int y, int left, int index, int black)
{
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i <= GL_ARROW_H; i++) {
            const int half = i <= GL_ARROW_H / 2 ? i : GL_ARROW_H - i, span = half * GL_ARROW_W / (GL_ARROW_H / 2);
            const int d = pass == 0 ? 1 : 0, x0 = left ? x + GL_ARROW_W - span : x;
            fill(t, x0 + d, y + i + d, x0 + span + d, y + i + d, pass == 0 ? black : index);
        }
}

/* --- the tile --- */

/* a tile's shadow strip: what is under it at SHADOW_KEPT percent, so the page's gradient shows through as it does through the CD's tiles (about 70% black,
 * measured; the page is drawn afresh before the tile, so a strip is never darkened twice) */
static void shade(const Target *t, const uint8_t *palette, int x0, int y0, int x1, int y1)
{
    uint8_t usable[256], pointer[256] = { 0 }, lut[256];
    pointer_colours_used(pointer);
    for (int i = 0; i < 256; i++) usable[i] = !pointer[i] && i != TRANSPARENT;
    gallery_shade_table(palette, usable, SHADOW_KEPT, lut);
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < t->h; y++)
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < t->w; x++) t->to[y * t->w + x] = lut[t->to[y * t->w + x]];
}


static void setup_draw(void *ctx, int car, int lit, const uint8_t *palette)
{
    (void)ctx, (void)car;
    Target t;
    if (!target_get(&t)) return;
    art_make(palette);
    const int black = ea_colour(0x000000), yellow = ea_colour(YELLOW_RGB);
    /* the photos' look, measured on the CD's own tiles (dep83): the shadow GL_SHADOW px right and down, black, the frame itself unchanged lit
     * or not; it stops at the gap to General (its frame, which a lit General has yellow, is drawn before and not blacked out by it) */
    const int shadow_end = GL_GEN_Y - GL_FRAME - 1;
    const int shadow_bottom = VARIANT_BOTTOM + GL_SHADOW < shadow_end ? VARIANT_BOTTOM + GL_SHADOW : shadow_end;
    shade(&t, palette, VARIANT_RIGHT + 1, VARIANT_TOP + GL_SHADOW, VARIANT_RIGHT + GL_SHADOW, shadow_bottom);
    shade(&t, palette, VARIANT_LEFT + GL_SHADOW, VARIANT_BOTTOM + 1, VARIANT_RIGHT, shadow_bottom);
    fill(&t, VARIANT_LEFT, VARIANT_TOP, VARIANT_RIGHT, VARIANT_BOTTOM, ea_colour(lit ? LIT_COLOUR : DARK_COLOUR));
    for (int y = 0; y < GL_COL_H; y++)
        for (int x = 0; x < GL_COL_W; x++)
            if (GL_COL_X + x < t.w && GL_COL_Y + y < t.h) t.to[(GL_COL_Y + y) * t.w + GL_COL_X + x] = setup.tile_ok ? setup.tile[y * GL_COL_W + x] : (uint8_t)ea_colour(DARK_COLOUR);
    for (int k = 0; k < BORDER; k++)   /* the art's two-pixel frame, as RECORDS' and the photos': yellow when lit, black otherwise */
        edge(&t, VARIANT_LEFT + k, VARIANT_TOP + k, VARIANT_RIGHT - k, VARIANT_BOTTOM - k, lit ? yellow : black);
    gallery_label_tile(t.to, t.w, t.h, palette, "SETUP", GL_COL_X, GL_COL_Y, GL_COL_H, black, yellow, lit);   /* the CD labels' margins (gallery_label.h) */
}

/* --- RECORDS: the tile in Video's place, and its screen --- */

/* RECORDS' face of the tile (the flag, its frame and its label) drawn into the picture's tile rectangle */
static void records_face(const Target *t, int lit)
{
    const int black = ea_colour(0x000000), yellow = ea_colour(YELLOW_RGB);
    uint8_t live[768];
    video_get_palette(live);   /* ea_colour's palette */
    for (int y = 0; y < SHOWCASE_TILE_H; y++)
        for (int x = 0; x < SHOWCASE_TILE_W; x++)
            if (SHOWCASE_TILE_X + x < t->w && SHOWCASE_TILE_Y + y < t->h) t->to[(SHOWCASE_TILE_Y + y) * t->w + SHOWCASE_TILE_X + x] = setup.flag_ok ? setup.flag[y * SHOWCASE_TILE_W + x] : (uint8_t)ea_colour(DARK_COLOUR);
    for (int k = 0; k < 2; k++)   /* the art's two-pixel frame: yellow when lit, black as the others' */
        edge(t, SHOWCASE_TILE_X + k, SHOWCASE_TILE_Y + k, SHOWCASE_TILE_X + SHOWCASE_TILE_W - 1 - k, SHOWCASE_TILE_Y + SHOWCASE_TILE_H - 1 - k, lit ? yellow : ea_colour(0x000000));
    gallery_label_tile(t->to, t->w, t->h, live, "RECORDS", SHOWCASE_TILE_X, SHOWCASE_TILE_Y, SHOWCASE_TILE_H, black, yellow, lit);
}

/* the tile's rectangle: the video's art as it stands and RECORDS' face side by side, moved `shift` pixels to the left, the arrows over them */
static void tile(void *ctx, int car, int lit, int shift, int arrows, const uint8_t *palette)
{
    (void)ctx, (void)car;
    Target t;
    if (!target_get(&t) || SHOWCASE_TILE_X + SHOWCASE_TILE_W > t.w || SHOWCASE_TILE_Y + SHOWCASE_TILE_H > t.h) return;
    art_make(palette);
    uint8_t video[SHOWCASE_TILE_W * SHOWCASE_TILE_H], records[SHOWCASE_TILE_W * SHOWCASE_TILE_H];
    for (int y = 0; y < SHOWCASE_TILE_H; y++) memcpy(&video[y * SHOWCASE_TILE_W], &t.to[(SHOWCASE_TILE_Y + y) * t.w + SHOWCASE_TILE_X], SHOWCASE_TILE_W);
    records_face(&t, lit);
    for (int y = 0; y < SHOWCASE_TILE_H; y++) memcpy(&records[y * SHOWCASE_TILE_W], &t.to[(SHOWCASE_TILE_Y + y) * t.w + SHOWCASE_TILE_X], SHOWCASE_TILE_W);
    if (shift < 0) shift = 0;
    if (shift > SHOWCASE_TILE_W) shift = SHOWCASE_TILE_W;
    for (int y = 0; y < SHOWCASE_TILE_H; y++)
        for (int x = 0; x < SHOWCASE_TILE_W; x++) {
            const int at = x + shift;
            t.to[(SHOWCASE_TILE_Y + y) * t.w + SHOWCASE_TILE_X + x] = at < SHOWCASE_TILE_W ? video[y * SHOWCASE_TILE_W + at] : records[y * SHOWCASE_TILE_W + at - SHOWCASE_TILE_W];
        }
    const int mid = SHOWCASE_TILE_Y + (SHOWCASE_TILE_H - GL_ARROW_H) / 2, black = ea_colour(0x000000), colour = lit ? ea_colour(YELLOW_RGB) : ea_colour(TRIANGLE_COLOUR);
    if (arrows & 1) arrow(&t, SHOWCASE_TILE_X + 6, mid, 1, colour, black);
    if (arrows & 2) arrow(&t, SHOWCASE_TILE_X + SHOWCASE_TILE_W - 6 - GL_ARROW_W, mid, 0, colour, black);
}

/* the page's tone: the mean colour of two stretches of its background no tile covers (the right of the History tile's foot, the left of the Mechanical's),
 * its brightest channel made 72, the sepia's (showcase_tint.h): the menus' background then comes out as bright as the page's own */
static void page_tone(const Target *t, const uint8_t *palette, uint8_t tint[3])
{
    static const int AREA[2][4] = { { 470, 372, 636, 425 }, { 4, 330, 78, 420 } };
    long sum[3] = { 0, 0, 0 }, n = 0;
    for (int a = 0; a < 2; a++)
        for (int y = AREA[a][1]; y <= AREA[a][3] && y < t->h; y++)
            for (int x = AREA[a][0]; x <= AREA[a][2] && x < t->w; x++, n++)
                for (int c = 0; c < 3; c++) sum[c] += palette[3 * t->to[y * t->w + x] + c];
    int mx = 1;
    for (int c = 0; c < 3; c++) {
        tint[c] = (uint8_t)(n > 0 ? sum[c] / n : 0);
        if (tint[c] > mx) mx = tint[c];
    }
    for (int c = 0; c < 3; c++) tint[c] = (uint8_t)(tint[c] * 72 / mx);
}

/* the car's RECORDS screen (car_records_screen.h) for the stock car `car`, on this page's palette: its title band as it is, below it the menus'
 * background in the page's tone (its colour at the right edge); the showcase draws the page again after it */
static void records_open(void *ctx, int car, const uint8_t *palette)
{
    (void)ctx;
    Target t;
    const char *const id = stock_car_id(car);
    if (id == NULL || !target_get(&t) || t.w != GL_W || t.h != GL_H) return;
    uint8_t *ground = malloc((size_t)t.w * t.h), usable[256], pointer[256] = { 0 }, tint[3];
    if (ground == NULL) return;
    pointer_colours_used(pointer);
    for (int i = 0; i < 256; i++) usable[i] = !pointer[i] && i != TRANSPARENT;
    memcpy(ground, t.to, (size_t)t.w * t.h);
    page_tone(&t, palette, tint);
    car_records_ground(ground, palette, usable, tint, 100);
    const CarRecordsLook look = { palette, ground, NULL, NULL };
    car_records_screen(id, &look);
    free(ground);
}

/* --- the panel's state --- */

typedef struct {
    int car, model, choices;
    int transmission, abs, traction;
    int row;
    int colours_held;   /* a link game's host plays without car colours (net_setup.h) */
    int colour;         /* the variant chosen as the panel opened */
} Panel;

static int row_on(const Panel *p, int row)
{
    switch (row) {
    case ROW_COLOUR: return p->choices > 1 && !p->colours_held;
    case ROW_TRANSMISSION: return 1;
    case ROW_ABS: return p->abs != NOT_OFFERED;
    default: return p->traction != NOT_OFFERED;
    }
}

static int row_step(const Panel *p, int step)
{
    unsigned on = 0;
    for (int row = 0; row < ROWS; row++) on |= (unsigned)row_on(p, row) << row;
    return gallery_setup_next(p->row, step, on);
}

/* the row's value stepped: Color's choice through the variants (the model's), a switch toggled */
static void value_step(Panel *p, int step)
{
    if (p->row >= GALLERY_SETUP_ROWS) {   /* the foot: from one button to the other */
        p->row = GALLERY_SETUP_DONE + GALLERY_SETUP_CANCEL - p->row;
        menu_audio_sound(MOVED_SOUND);   /* as the pointer moving between them */
        return;
    }
    if (!row_on(p, p->row)) return;
    switch (p->row) {
    case ROW_COLOUR: car_variant_step(showcase_variants, showcase_variant_count, p->model, step, 1); break;
    case ROW_TRANSMISSION: p->transmission ^= 1; break;
    case ROW_ABS: p->abs ^= 1; break;
    default: p->traction ^= 1; break;
    }
    menu_audio_sound(0x48);   /* Options' click: the sound of a row chosen (2026-11-19) */
    if (p->row != ROW_COLOUR) cg_setup_put(p->transmission, p->abs, p->traction);   /* Options' settings kept at once */
}

/* Cancel: the colour and Options' settings as the panel found them */
static void put_back(Panel *p, const Panel *opened)
{
    const int colour = car_variant_current(showcase_variants, showcase_variant_count, opened->model);
    for (int i = colour; i != opened->colour; i += i < opened->colour ? 1 : -1)
        car_variant_step(showcase_variants, showcase_variant_count, opened->model, i < opened->colour ? 1 : -1, 0);
    if (p->transmission != opened->transmission || p->abs != opened->abs || p->traction != opened->traction)
        cg_setup_put(opened->transmission, opened->abs, opened->traction);
}

static const char *variant_name(const Panel *p, int k) { return showcase_variant_name(p->model, k); }

static void value_text(const Panel *p, int row, char *out, int size)
{
    switch (row) {
    case ROW_COLOUR: snprintf(out, (size_t)size, "%s", p->colours_held ? "Host: off" : variant_name(p, car_variant_current(showcase_variants, showcase_variant_count, p->model))); break;
    case ROW_TRANSMISSION: snprintf(out, (size_t)size, "%s", p->transmission == 0 ? "Automatic" : "Manual"); break;
    case ROW_ABS: snprintf(out, (size_t)size, "%s", p->abs == NOT_OFFERED ? "n/a" : p->abs == 0 ? "On" : "Off"); break;
    default: snprintf(out, (size_t)size, "%s", p->traction == NOT_OFFERED ? "n/a" : p->traction == 0 ? "On" : "Off"); break;
    }
}

static void preview_fill(void *ctx, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t rgb)
{
    fill(ctx, x0, y0, x1, y1, ea_colour(rgb));
}

/* the panel at `frame` (0 .. SETUP_FRAMES - 1 the stone opening, SETUP_FRAMES the panel open with its words) over the picture as it is */
static void panel_draw(const Panel *p, int frame)
{
    static const char *const LABEL[ROWS] = { "Color", "Transmission", "ABS", "Traction control" };
    Target t;
    if (!target_get(&t) || !setup.art.ok) return;
    for (int y = 0; y < GL_SETUP_H; y++)
        for (int x = 0; x < GL_SETUP_W; x++) {
            const int at = y * GL_SETUP_W + x, px = GL_SETUP_X + x, py = GL_SETUP_Y + y;
            if (px < t.w && py < t.h) t.to[py * t.w + px] = frame < SETUP_FRAMES && setup.art.stone[frame][at] ? setup.art.slab[at] : setup.art.body[at];
        }
    if (frame < SETUP_FRAMES) return;
    const int black = ea_colour(0x000000), cream = ea_colour(CREAM_RGB), yellow = ea_colour(YELLOW_RGB);
    for (int k = 0; k < BORDER; k++)   /* in focus: the frame of a lit tile, yellow and two pixels */
        edge(&t, GL_SETUP_X + k, GL_SETUP_Y + k, GL_SETUP_X + GL_SETUP_W - 1 - k, GL_SETUP_Y + GL_SETUP_H - 1 - k, yellow);
    text_select(TEXT_RED);
    text_draw_smooth("Car Setup", GL_SETUP_X + GL_SETUP_LABEL_X, GL_SETUP_Y + 8, GL_SETUP_TITLE_NUM, GL_SETUP_TITLE_DEN);
    int ink_top, ink_bottom;
    text_ink_scaled("H", GL_SETUP_FONT_NUM, GL_SETUP_FONT_DEN, &ink_top, &ink_bottom);
    for (int row = 0; row < ROWS; row++) {
        const int y = GL_SETUP_Y + GL_SETUP_ROW0 + row * GL_SETUP_STEP, on = row_on(p, row), lit = p->row == row;
        const int mid = y + (ink_top + ink_bottom) / 2;
        SetupChoice c;
        gallery_setup_choice(&c);   /* the second column: < box   name   >, the box next to the left arrow, the name centred between it and the right arrow */
        char value[64];
        value_text(p, row, value, sizeof value);
        text_select(!on ? TEXT_DIM : lit ? TEXT_YELLOW : TEXT_CREAM);
        text_draw_smooth(LABEL[row], GL_SETUP_X + GL_SETUP_LABEL_X, y, GL_SETUP_FONT_NUM, GL_SETUP_FONT_DEN);
        text_select(!on ? TEXT_DIM : lit ? TEXT_YELLOW : TEXT_WHITE);
        if (row != ROW_COLOUR || !on) {   /* a switch's value (or Color while it is off): at the right edge of the second column, as in Options (2026-11-19) */
            text_draw_smooth(value, c.right + GL_ARROW_W - text_width_scaled(value, GL_SETUP_FONT_NUM, GL_SETUP_FONT_DEN), y, GL_SETUP_FONT_NUM, GL_SETUP_FONT_DEN);
            continue;
        }
        const int box = c.preview;
        arrow(&t, c.left, mid - GL_ARROW_H / 2, 1, lit ? yellow : cream, black);
        arrow(&t, c.right, mid - GL_ARROW_H / 2, 0, lit ? yellow : cream, black);
        fill(&t, box, mid - GL_SETUP_PREVIEW_H / 2, box + GL_SETUP_PREVIEW_W - 1, mid - GL_SETUP_PREVIEW_H / 2 + GL_SETUP_PREVIEW_H - 1, black);
        const CarVariantCanvas canvas = { &t, preview_fill, box + 1, mid - GL_SETUP_PREVIEW_H / 2 + 1, box + GL_SETUP_PREVIEW_W - 2,
                                          mid - GL_SETUP_PREVIEW_H / 2 + GL_SETUP_PREVIEW_H - 2 };
        car_variant_draw(showcase_variants, showcase_variant_count, p->model, &canvas);
        text_draw_smooth(value, c.name_x0 + (c.name_x1 - c.name_x0 - text_width_scaled(value, GL_SETUP_FONT_NUM, GL_SETUP_FONT_DEN)) / 2, y, GL_SETUP_FONT_NUM, GL_SETUP_FONT_DEN);   /* every name at the row's size: the span is the widest name's */
    }
    for (int b = GALLERY_SETUP_DONE; b <= GALLERY_SETUP_CANCEL; b++) {
        const char *const word = b == GALLERY_SETUP_DONE ? "Done" : "Cancel";
        text_select(p->row == b ? TEXT_YELLOW : TEXT_CREAM);
        text_draw_smooth(word, gallery_setup_foot_x(b) - text_width_scaled(word, GL_SETUP_FONT_NUM, GL_SETUP_FONT_DEN) / 2, GL_SETUP_Y + GL_SETUP_FOOT, GL_SETUP_FONT_NUM, GL_SETUP_FONT_DEN);
    }
}

/* the picture on screen: as showcase.c's draw puts it, the pointer back on */
static void present(void)
{
    ea_select_default();
    ea_blit_own((const uint8_t *)(intptr_t)ea_picture_shape(ea_screen()));
    video_flip();
    ea_select(ea_screen());
    pointer_show();
}

/* the row under (x, y) and the step a click means (Color: left or right half of its value; a switch: anywhere on its row, as Options); -1 outside */
static int panel_hit(int x, int y, int *step)
{
    *step = 0;
    if (x < GL_SETUP_X || x >= GL_SETUP_X + GL_SETUP_W) return -1;
    const int foot = gallery_setup_hit(x, y, step);
    if (foot >= GALLERY_SETUP_ROWS) return foot;
    *step = 0;
    const int row = gallery_setup_row_at(y);
    if (row < 0 || row >= ROWS) return -1;
    *step = row != ROW_COLOUR ? 1 : gallery_setup_choice_step(x);
    return row;
}

/* a link game's panel (net_setup.h): the link served once a frame; once it takes the panel away it stays taken */
static const SetupPanelLink *panel_link;
static int panel_taken;

static int wait_frame(void)
{
    menu_audio_music_service();
    video_wait_vblank();
    if (panel_link != NULL && !panel_taken) panel_taken = panel_link->leave(panel_link->ctx);
    return panel_taken;
}

static void shutter(const Panel *p, const uint8_t *snap, size_t bytes, int opening)
{
    Target t;
    if (!setup.art.ok || !target_get(&t)) return;
    menu_audio_sound(SHUTTER_SOUND);
    for (int k = 0; k < SETUP_FRAMES && !panel_taken; k++) {
        memcpy(t.to, snap, bytes);
        panel_draw(p, opening ? k : SETUP_FRAMES - 1 - k);
        present();
        for (int w = 0; w < SHUTTER_TICKS; w++) wait_frame();
    }
    memcpy(t.to, snap, bytes);
}

static void panel_redraw(const Panel *p, const uint8_t *snap, size_t bytes)
{
    Target t;
    if (!target_get(&t)) return;
    memcpy(t.to, snap, bytes);
    if (setup.art.ok) panel_draw(p, SETUP_FRAMES);
    present();
}

/* the keys and the button let go (or RELEASE_FRAMES gone) before the screen goes on: a press it acted on is not taken again by it */
static void let_go(void)
{
    for (int i = 0; i < RELEASE_FRAMES; i++) {
        const int key = input_get_key();
        if (key == 0 && (pointer_read_buttons() & POINTER_BUTTON_SELECT) == 0) return;
        if (wait_frame()) return;
    }
}

static void panel_run(int car, const uint8_t *palette, const SetupPanelLink *link)
{
    panel_link = link, panel_taken = 0;
    Target t;
    if (!target_get(&t)) return;
    art_make(palette);
    if (!text_small_init()) port_log("showcase setup: the small font is not loaded\n");
    Panel p = { car, variant_model(car), car_variant_choices(showcase_variants, showcase_variant_count, variant_model(car)), 0, 0, 0, ROW_TRANSMISSION,
                link != NULL && link->colours_held, 0 };
    p.colour = car_variant_current(showcase_variants, showcase_variant_count, p.model);
    cg_setup_get_for(car, &p.transmission, &p.abs, &p.traction);   /* by the page's car, not the one the player had chosen (2026-11-19) */
    p.row = row_on(&p, ROW_COLOUR) ? ROW_COLOUR : ROW_TRANSMISSION;
    const Panel opened = p;
    const size_t bytes = (size_t)t.w * t.h;
    uint8_t *snap = malloc(bytes);
    if (snap == NULL) return;
    memcpy(snap, t.to, bytes);
    ea_select(ea_screen());
    shutter(&p, snap, bytes, 1);
    if (!panel_taken) panel_redraw(&p, snap, bytes);
    port_log("mark:setup_panel=open\n");   /* the panel is up (tests/showcase_setup_tile.sh waits on it, and on its close below) */
    int last_key = input_get_key(), last_buttons = pointer_read_buttons(), close = 0;   /* what opened it is still held: not a press */
    int last_x, last_y;
    pointer_position(&last_x, &last_y);
    int keep = 0;   /* left by Done; else what was changed is put back */
    while (!close && !panel_taken) {
        const int key = input_get_key(), buttons = pointer_read_buttons();
        int press = key != last_key && key != 0 ? key : 0, changed = 0;
        if (buttons != last_buttons) {
            if (buttons & POINTER_BUTTON_SELECT) {
                int x, y, step;
                pointer_position(&x, &y);
                const int row = panel_hit(x, y, &step);
                if (row < 0) close = !gallery_setup_inside(x, y);
                else if (row >= GALLERY_SETUP_ROWS) close = 1, keep = row == GALLERY_SETUP_DONE;
                else {
                    if (row_on(&p, row)) p.row = row, changed = 1;
                    if (step != 0) value_step(&p, step), changed = 1;
                }
            } else if (buttons & POINTER_BUTTON_BACK) close = 1;
        }
        last_key = key, last_buttons = buttons;
        int hx, hy, hstep;
        pointer_position(&hx, &hy);
        if (hx != last_x || hy != last_y) {   /* the pointer over a row that takes a key lights it and sounds as a tile lit does (dep83 F4) */
            const int row = panel_hit(hx, hy, &hstep);
            if (row >= 0 && row != p.row && (row >= GALLERY_SETUP_ROWS || row_on(&p, row))) {
                p.row = row, changed = 1;
                menu_audio_sound(MOVED_SOUND);
            }
        }
        last_x = hx, last_y = hy;
        switch (press) {
        case GALLERY_KEY_ESCAPE: close = 1; break;
        case GALLERY_KEY_UP:
        case GALLERY_KEY_DOWN: {   /* a row lit by a key or the pad sounds as one lit by the pointer */
            const int was = p.row;
            p.row = row_step(&p, press == GALLERY_KEY_UP ? -1 : 1), changed = 1;
            if (p.row != was) menu_audio_sound(MOVED_SOUND);
            break;
        }
        case GALLERY_KEY_LEFT: value_step(&p, -1), changed = 1; break;
        case GALLERY_KEY_RIGHT: value_step(&p, 1), changed = 1; break;
        case KEY_SPACE:   /* the pad's accept button */
        case GALLERY_KEY_ENTER:
            if (p.row >= GALLERY_SETUP_ROWS) close = 1, keep = p.row == GALLERY_SETUP_DONE;
            else value_step(&p, 1), changed = 1;
            break;
        default: break;
        }
        if (changed && !close) panel_redraw(&p, snap, bytes);
        wait_frame();
    }
    if (!keep && !panel_taken) put_back(&p, &opened);
    shutter(&p, snap, bytes, 0);
    if (panel_taken) memcpy(t.to, snap, bytes);   /* taken away: gone at once, no shutter */
    present();
    free(snap);
    let_go();
    panel_link = NULL, panel_taken = 0;
    port_log("mark:setup_panel=closed\n");
}

static void setup_open(void *ctx, int car, const uint8_t *palette)
{
    (void)ctx;
    panel_run(car, palette, NULL);
}

void glue_setup_panel(int car, const uint8_t *palette, const SetupPanelLink *link)
{
    showcase_variants_reset();   /* as the showcase's start: a changed switch is seen */
    panel_run(car, palette, link);
}

const ShowcasePlus *glue_setup_plus(void)
{
    static const ShowcasePlus plus = { setup_draw, setup_open, tile, records_open, NULL };
    return &plus;
}
