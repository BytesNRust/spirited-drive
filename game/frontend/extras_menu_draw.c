/* port: Customize Spirited Drive's page (extras_menu.h), drawn: the background, the rows, the usage lines and the bottom row. */
#include "game/frontend/extras_menu.h"
#include "game/frontend/extras_menu_private.h"
#include "game/frontend/ui_kit.h"
#include "game/sys/port_log.h"

#include <stdio.h>
#include <string.h>

/* the screen's own name, in the words the player clicked to open it */
static const char *const TITLE = "Customize Spirited Drive";   /* title case, as "Game Mode": the font makes the rest small capitals */

void extras_background(Bgnd *b, const ExtrasMenuOps *o)
{
    if (o->plus_bgnd == NULL || o->plus_bgnd_shape == NULL) return;
    if (!o->plus_bgnd(o->ctx, b->pixels, b->palette)) {
        port_log("customize: no clean configuration background, the caller's picture stays\n");
        return;
    }
    b->ready = 1;
}

/* port: every word on the page goes through the draw that puts the background back under it, the one Options' rows
 * and the Graphics screen already use. The screen repaints its whole page on each redraw -- it blits the clean
 * background whole and then writes over it -- so a word drawn straight onto the picture leaves its old edges behind
 * when the pointer moves a row past it. A screen wired without that op falls back to the plain draw. */
static void text(const ExtrasMenuOps *o, int32_t style, const char *word, int32_t x, int32_t y)
{
    if (o->plus_text_smooth != NULL)
        o->plus_text_smooth(o->ctx, style, word, x, y);
    else
        o->plus_text(o->ctx, style, word, x, y);
}

/* the rows are the UI kit's ui_list_row, written through the draw above */
static void list_text(void *ctx, int32_t style, const char *word, int32_t x, int32_t y) { text(ctx, style, word, x, y); }

static int32_t list_width(void *ctx, const char *word)
{
    const ExtrasMenuOps *const o = ctx;
    return o->plus_text_width(o->ctx, word);
}

/* a small triangle to the right of a hub row that opens a sub-screen; ">" when the screen has no art for it */
static void row_arrow(const ExtrasMenuOps *o, int lit, int y)
{
    int32_t w = 0, h = 0;
    if (o->plus_arrow != NULL && o->plus_arrow_size != NULL && o->plus_arrow_size(o->ctx, 1, &w, &h))
        o->plus_arrow(o->ctx, 1, lit, VALUE_RIGHT + HUB_ARROW_GAP, y + LETTERS_MIDDLE - h / 2);   /* level with the row's letters, not with its top */
    else
        text(o, lit ? STYLE_YELLOW : STYLE_CREAM, ">", VALUE_RIGHT + HUB_ARROW_GAP, y);
}

/* the hub row's one line on what is set on its screen (the values that are on); none for Miscellaneous (2026-12-12) */
static void summary(PortExtras *e, int16_t unlock, int screen, char out[24])
{
    const ExtrasScreen *const sc = &EXTRAS_SCREEN[screen];
    int on = 0, flags = 0;
    for (int i = 0; i < sc->count; i++) {
        const int row = sc->rows[i];
        if (extras_flag_of(e, row) != NULL && !extras_action_row(row)) flags++, on += row == ROW_WARRIOR && extras_warrior_by_level(unlock, row) ? 1 : row == ROW_RADAR_BEEP ? *extras_flag_of(e, row) == 0 : *extras_flag_of(e, row) != 0;   /* the beep reads On while muted is 0 */
    }
    if (screen == SCREEN_CHEATS) {
        on += e->lunar_gravity != 0;
        snprintf(out, 24, on == 0 ? "No cheats on" : on == 1 ? "1 cheat on" : "%d cheats on", on);
    } else if (screen == SCREEN_UNLOCKS) snprintf(out, 24, "Level %d", unlock);
    else if (screen == SCREEN_DRIVING) {
        static const char *const DIFFICULTY[3] = { "Easy", "Original", "Hard" };
        snprintf(out, 24, "%s, %s", extras_shows_kmh(e) ? "km/h" : "mph", DIFFICULTY[(unsigned)e->difficulty % 3]);
    } else if (screen == SCREEN_RACE) snprintf(out, 24, "%d of %d on", on, flags);
    else out[0] = '\0';
}

/* port: a block's heading in the page's group-header style, as Setup and Controls draw theirs */
static void block_heading(const ExtrasMenuOps *o, const char *words, int y)
{
    if (o->plus_header != NULL) o->plus_header(o->ctx, words, LABEL_X, y, VALUE_RIGHT - LABEL_X);
    else text(o, STYLE_RED, words, LABEL_X, y);
}

/* the level's rows: label at the left, value at the right (the hub's sub-screens a triangle), the selection lit */
static void draw_rows(Page *p, PortExtras *e, int16_t unlock, const ExtrasMenuOps *o)
{
    const UiListOps list = { (void *)(uintptr_t)o, list_text, list_width };
    for (int index = 0; index < extras_count_of(p); index++) {
        char v[24] = "";   /* a hub row's summary is longer than a value */
        const int row = extras_row_of(p, index);
        const int lit = p->selected == index;
        const int y = extras_y_of(p, index);
        if (extras_heading_of(row) != NULL) block_heading(o, extras_heading_of(row), y - HEADING_UP);   /* port: in the blank line */
        if (row < 0 && extras_held_row(p, o, index)) {   /* a sub-screen with nothing to change: its reason, no triangle */
            ui_list_row(&list, EXTRAS_SCREEN[index].name, extras_held_reason(o, index), LABEL_X, VALUE_RIGHT, y, UI_ROW_DIM);
            continue;
        }
        if (row < 0) {   /* a sub-screen's row on the hub */
            summary(e, unlock, index, v);
            ui_list_row(&list, EXTRAS_SCREEN[index].name, v, LABEL_X, VALUE_RIGHT, y, lit ? UI_ROW_LIT : UI_ROW_PLAIN);
            row_arrow(o, lit, y);
            continue;
        }
        if (extras_fixed_by_host(o, row)) extras_host_value(o, row, v);
        else if (!extras_held_by_edition(o, row, v)) extras_value(e, unlock, row, v);
        if ((row == ROW_RESET || row == ROW_USAGE_ID) && lit && p->confirming) snprintf(v, sizeof v, o->pad_last != NULL && o->pad_last(o->ctx) ? "A again" : "Return again");
        const int held = extras_held_row(p, o, index);
        ui_list_row(&list, EXTRAS_LABEL[row], v, LABEL_X, VALUE_RIGHT, y, lit ? UI_ROW_LIT : held ? UI_ROW_DIM : UI_ROW_PLAIN);
    }
}

static void small_text(const ExtrasMenuOps *o, int32_t style, const char *word, int32_t x, int32_t y)
{
    if (o->plus_text_small != NULL) o->plus_text_small(o->ctx, style, word, x, y);
    else text(o, style, word, x, y);
}

/* port: the lines of "Updates and statistics": under the control, what its value sends; under New usage ID, the ID
 * (to ask for the data under it) */
static void draw_usage(const Page *p, const PortExtras *e, const ExtrasMenuOps *o)
{
    static const char *const SAYS[3] = { "Nothing is sent", "Checks for new versions, anonymous counts", "Also sessions and races, with a random ID" };
    if (p->level != 1 || p->screen != SCREEN_MISC) return;
    char id[33] = "", line[48];
    int control = 0, usage_id = 0;
    for (int i = 0; i < extras_count_of(p); i++) {
        if (extras_row_of(p, i) == ROW_STATISTICS) control = i;
        if (extras_row_of(p, i) == ROW_USAGE_ID) usage_id = i;
    }
    const int has = o->usage_id != NULL && o->usage_id(o->ctx, id);
    small_text(o, STYLE_DIM, SAYS[extras_sharing_of(e)], LABEL_X, extras_y_of(p, control) + ROW_PITCH);
    if (has || e->usage_data) {
        snprintf(line, sizeof line, "Usage ID: %s", has ? id : "none yet");
        text(o, STYLE_DIM, line, LABEL_X, extras_y_of(p, usage_id) + ROW_PITCH);
    }
}

void extras_draw_page(Page *p, PortExtras *e, int16_t unlock, int32_t bank, const Bgnd *b, const ExtrasMenuOps *o)
{
    o->select(o->ctx, 0);   /* the caller's picture behind */
    if (b->ready) {
        o->plus_bgnd_shape(o->ctx, b->pixels, b->palette);
    } else {
        o->plus_panel(o->ctx, NULL, PANEL_X0, PANEL_Y0, PANEL_X1, PANEL_Y1, 1);
    }
    draw_rows(p, e, unlock, o);
    draw_usage(p, e, o);
    /* the bottom row's Done and Cancel: the exe's Options look, both always drawn (lit when selected, dark
     * otherwise) the way Options' rows paint their labels. The art replaces the flat panel and the words. Names are
     * capitalised as OPTIONS.QFS ships them -- shape_bank_find uses memcmp, so the lowercase spellings miss. */
    o->blit_own(o->ctx, o->shape(o->ctx, bank, p->selected == extras_done_of(p) ? "Donl" : "Dond"));
    o->blit_own(o->ctx, o->shape(o->ctx, bank, p->selected == extras_cancel_of(p) ? "Canl" : "Cand"));
    if (o->plus_title != NULL) o->plus_title(o->ctx, TITLE, TITLE_X, TITLE_Y);
    else text(o, STYLE_CREAM, TITLE, TITLE_X, TITLE_Y);
    if (p->level == 1) {   /* the sub-screen's name, on the title's line */
        const char *const name = EXTRAS_SCREEN[p->screen].name;
        const int x = SUBTITLE_RIGHT - o->plus_text_width(o->ctx, name);
        if (o->plus_subtitle != NULL) o->plus_subtitle(o->ctx, name, x, SUBTITLE_Y);
        else text(o, STYLE_RED, name, x, SUBTITLE_Y);
    }
    o->select_default(o->ctx);
    /* port: the palette that goes with the page, and only once the whole page is drawn -- palette_set fills the
     * screen's own palette and never the display, and Options does not fade the display out before it opens this one,
     * so without this the page is drawn on black. Fading it in any earlier paints the menu that opened this screen in
     * this screen's palette for the frames between the two, and the Game Mode art comes out pale for a moment. */
    if (!p->palette_on && b->ready) {
        /* the picture on the display (the caller's, or the page before this one) out in its own palette, the page put up on the black display, then faded in: fade_in
         * ramps whatever is showing, so before the flip it would ramp the caller's picture up again first */
        if (o->fade_out != NULL) o->fade_out(o->ctx, 0, 0x100);
        o->flip(o->ctx);
        o->fade_in(o->ctx, 0, 0x100, b->palette);
        /* the styles are a ramp matched to the palette on the display, so they can only be built now that it is on */
        o->text_styles(o->ctx);
        o->ticks(o->ctx), p->rest = 0;   /* the fades' own time does not arm the keys again: a key still down is one press */
        p->palette_on = 1;
        p->redraw = 0;
        return;
    }
    o->flip(o->ctx);
    p->redraw = 0;
}
