/* port: see extras_menu.h. Two pages of switches drawn with the game's text over the clean configuration background,
 * grouped under the four headers the owner named. Up / Down walk a page's rows, its Done, the page indicator and Cancel
 * (Cancel rounds back to the first row; Left / Right on the indicator turn the page, Return the next one);
 * Enter, Space, Left or Right change a switch (Unlock and Start step through their values); Left / Right
 * swap Done and Cancel, Right on Cancel turns to the next page and Left on Done back to the one before; a click on the
 * page indicator's left triangle turns back a page and on its right one on a page, and PageDown turns to the next,
 * round to the first. Done saves; Cancel and Escape put the input back.
 *
 * port: the selection is the pointer's or the keys', never left over from the other. The screen opens with nothing
 * selected unless the pointer is on a row; while the pointer is on nothing (or on the page indicator) nothing is
 * selected, and a click acts on what is under the pointer alone. The first key with nothing selected brings the
 * selection to the page's first row and does nothing else, so a key never changes a row the player could not see. */
#include "game/sys/usage_counts.h"
#include "game/frontend/extras_menu.h"
#include <string.h>
#include "game/sys/extras_marks.h"
#include "game/frontend/edition_rules.h"
#include "game/frontend/page_arrows.h"
#include "game/frontend/unlock_level.h"
#include "game/sys/port_log.h"
#include "game/sys/port_profile.h"

#include <stdio.h>

/* the screen's own name, in the words the player clicked to open it */
static const char *const TITLE = "Customize Game";   /* title case, as "Game Mode": the font makes the rest small capitals */

enum { ENTER = 0xd, ESCAPE = 0x1b, SPACE = 0x20, UP = 0x4800, LEFT = 0x4b00, RIGHT = 0x4d00, DOWN = 0x5000,
       PAGE_DOWN = 0x5100 };
enum { MOVED = 0x47, CHOSEN = 0x48, REST = 0x19, WIDE = 0x280, LEFT_BUTTON = 1 };
/* port: the styles, as text.h's TextStyle: 0 cream, 1 yellow, 2 red. A header names its group and is never a row, so
 * it is always red; a row is yellow while the selection is on it and cream otherwise. */
enum { STYLE_CREAM = 0, STYLE_YELLOW = 1, STYLE_RED = 2, STYLE_DIM = 4 /* TEXT_DIM (text.h) */ };
enum { LABEL_X = 16, VALUE_RIGHT = 600 };
/* port: the one layout both pages share, which is what makes their headers sit in the same place. A page is a list of
 * lines -- one line per header, one per row -- and every line moves by the same pitch, so a header lands where a row
 * would have gone and both pages' headers line up whatever each page's rows are. The second header's line and
 * everything under it carry GROUP_GAP as well, which is the owner's "shorter than a row" on screen: a header takes
 * less height than a row, and the room it leaves reads as a gap rather than as another row.
 *
 * The pitch is 20, set when page 1 was fifteen lines (thirteen rows and two headers) and had
 * to fit between the title's band (config_bgnd.c's BANDS[0], bottom 95) and the background's own DONE/CANCEL (its
 * CORNERS, top 430). At 22 its last line would sit at 422 and end at 444, on the buttons; at 20 it sits at 394 and ends
 * at 414. Page 1 is eleven lines now (nine rows, two headers; dep56 took Mirror, Rally and Lost Vegas off) and keeps the
 * pitch, so its rows stay where the player knows them. ROW_TALL, the selection and hit height, is no taller than the pitch, so a selected row's band never reaches
 * the next row.
 *
 * The fallback panel runs that band, 96..422, so it never reaches the words it did not draw. */
enum { ROW_TOP = 100, ROW_PITCH = 20, ROW_TALL = 20, GROUP_GAP = 14 };
enum { PANEL_X0 = 4, PANEL_Y0 = 96, PANEL_X1 = 635, PANEL_Y1 = 422 };
/* port: the screen's own title where the originals' are: under the logo at the left, its letters' tops on Game
 * Mode's (y 65) -- config_bgnd.c patches the burnt-in one out of (0,60)-(124,94) */
enum { TITLE_X = 8, TITLE_Y = 56 };
enum { BUTTON_Y = 445, DONE_X = 40, CANCEL_RIGHT = 600, DONE_X1 = 0x141, CANCEL_X0 = 0x143, BUTTONS_Y0 = 432,
       BUTTONS_Y1 = 476 };


/* the two headers of each page, in the owner's words */
static const char *const HEADERS[EXTRAS_PAGES][EXTRAS_GROUPS] = { { "Cheats", "Unlocks & mods" },
                                                                 { "In-race options", NULL },
                                                                 { "Miscellaneous", "Updates and statistics" } };   /* NULL: the page has one group */

/* where each page's second group begins, as a row of that page: extras_menu.h's order already has each page's first
 * group first, so the second is the first row under its header (Warrior Rival Car on page 1, Start Screen on page 2) */
static const int SECOND_GROUP[EXTRAS_PAGES] = { ROW_RIVAL - ROW_EXPLODE, ROWS_P2, ROW_STATISTICS - ROW_FIRST_P3 };   /* page 2 has no second group: it would begin past its last row */

/* the first switch of each page, in extras_menu.h's flat list */
static int first_of(int page) { return page == 0 ? ROW_EXPLODE : page == 1 ? ROW_FIRST_P2 : ROW_FIRST_P3; }
/* how many switches a page shows, which is where its Done sits: Cancel is the one past it */
static int rows_of(int page) { return page == 0 ? ROWS_P1 : page == 1 ? ROWS_P2 : ROWS_P3; }
static int done_of(int page) { return rows_of(page); }
static int cancel_of(int page) { return rows_of(page) + 1; }
/* Unlock Level and Lunar Gravity are the rows on page 1 with three values rather than two */
static int unlock_row(void) { return ROW_UNLOCK - ROW_EXPLODE; }
static int gravity_row(void) { return ROW_LUNAR_GRAVITY - ROW_EXPLODE; }
/* Dash box is the other with three values on page 2: Map, Gear lever, None */
static int dash_box_row(void) { return ROW_DASH_BOX - ROW_FIRST_P2; }
/* Speed units is the other, with its own values: mph (until chosen) and km/h. It sits
 * on page 2, the first row. */
static int units_row(void) { return ROW_UNITS - ROW_FIRST_P2; }
/* Difficulty is the last with three values on page 2: Easy, Original, Hard (the mode's file's difficulty 0, 1, 2) */
static int difficulty_row(void) { return ROW_DIFFICULTY - ROW_FIRST_P2; }
/* Open the log folder is an action row: no value, Return runs it */
static int log_row(void) { return ROW_LOG_FOLDER - ROW_FIRST_P3; }
/* Star us on GitHub too */
static int star_row(void) { return ROW_STAR - ROW_FIRST_P3; }
/* Restore profile defaults too */
static int reset_row(void) { return ROW_RESET - ROW_FIRST_P3; }
/* and New usage ID */
static int new_id_row(void) { return ROW_USAGE_ID - ROW_FIRST_P3; }
/* Updates and statistics, three values over two switches: 0 Off, 1 Only updates, 2 Usage data */
static int statistics_row(void) { return ROW_STATISTICS - ROW_FIRST_P3; }
static int sharing_of(const PortExtras *e) { return e->usage_data ? 2 : e->update_check ? 1 : 0; }
static int action_row(int row) { return row == log_row() || row == star_row() || row == reset_row() || row == new_id_row(); }
static int shows_kmh(const PortExtras *e) { return e->units == UNITS_KMH; }

/* port: the switches' words, in extras_menu.h's order, which is the owner's order: page 1 is the first ROWS_P1 of
 * them and page 2 the rest, so a group's rows are a range and a group's header is the one over it. */
static const char *const LABEL[EXTRAS_ROWS] = {
    "Explode mode", "Nitro mode", "Turbo mode", "Warrior Player Car", "Lunar Gravity",
    "Warrior Rival Car", "Lunar Springs Track",
    "Unlock Level", "Car Colours",
    "Speed units", "No driving assists", "Bumper view mirror", "Exterior views police radar",
    "Replay cameras in race mode", "Rival car markers", "3D render stats", "Dash box", "360 Camera", "Difficulty",
    "Start Screen", "Intro video", "Card badges (track, car)", "On-screen keyboard", "Open the log folder", "Star us on GitHub", "Restore profile defaults", "Statistics", "New usage ID"
};

/* the file key that says whether a row is free in the mode (port_profile_key_free); NULL: in every mode. Unlock Level is config.dat's, shared */
static const char *const ROW_KEY[EXTRAS_ROWS] = {
    "explode", "nitro", "turbo", "warrior", "lunar_gravity",
    "warrior_rival", "lunar_springs",
    NULL, "extra_liveries",
    "units", "no_assists", "bumper_mirror", "bumper_radar",
    "replay_cameras", "car_markers", "stats_overlay", "dash_box", "follow_camera", "difficulty",
    "start", "no_movies", "card_badges", "pad_keyboard", NULL, NULL, NULL, "update_check", NULL
};

/* a switch's field, NULL for the rows with more than two values (Unlock, Start) */
static int *flag_of(PortExtras *e, int page, int row)
{
    if (page == 0) {
        int *const p1[ROWS_P1] = { &e->explode, &e->nitro, &e->turbo, &e->warrior, NULL /* Lunar Gravity: three values */,
                                  &e->warrior_rival, &e->lunar_springs,
                                  NULL /* Unlock Level */, &e->extra_liveries };
        return p1[row];
    }
    int *const p2[ROWS_P2] = { NULL /* Speed units */, &e->no_assists, &e->bumper_mirror, &e->bumper_radar,
                               &e->replay_cameras, &e->car_markers, &e->stats_overlay, NULL /* Dash box */, &e->follow_camera, NULL /* Difficulty */ };
    if (page == 1) return p2[row];
    int *const p3[ROWS_P3] = { NULL /* Start Screen */, &e->no_movies, &e->card_badges, &e->pad_keyboard, NULL /* Open the log folder: an action */, NULL /* Star us: an action */,
                               NULL /* Restore: an action */, NULL /* Statistics: three values */, NULL /* New usage ID: an action */ };
    return p3[row];
}

/* port: Unlock Level 1 or more gives the Warrior, as the exe does (extras_apply.c's settle), whatever the switch says:
 * the row shows that, dimmed and with its reason, instead of a switch that goes back by itself */
static int warrior_by_level(PortExtras *e, int16_t unlock, int page, int row)
{
    return page == 0 && unlock >= 1 && flag_of(e, page, row) == &e->warrior;
}

/* port: Lunar Springs Track is level 2's (the rally's): below it the row is dimmed, Off, with its reason */
static int lunar_below_level(PortExtras *e, int16_t unlock, int page, int row)
{
    return page == 0 && unlock < 2 && flag_of(e, page, row) == &e->lunar_springs;
}

/* port (dep59 step 4): an edition of the player's own decides the unlocks itself (edition_rules.h): the level (2), the Warrior as the
 * player's car and as the rival (by cars=), and Lunar Springs Track without rusty are held, dimmed with the reason; 1 and the value in
 * `out` (NULL: only the answer). The level holds nothing there. */
static int held_by_edition(const ExtrasMenuOps *o, int page, int row, char out[16])
{
    char scratch[16];
    char *const v = out != NULL ? out : scratch;
    if (o->edition == NULL || page != 0) return 0;
    if (row == ROW_UNLOCK) return snprintf(v, 16, "%d (edition)", UNLOCK_LEVEL_EDITION), 1;
    if (row == ROW_WARRIOR || row == ROW_RIVAL) return snprintf(v, 16, "%s (edition)", edition_unlocks(o->edition).warrior ? "On" : "Off"), 1;
    if (row == ROW_LUNAR) return snprintf(v, 16, "%s", edition_lunar_springs(o->edition) ? "On (edition)" : "Off (no Lunar)"), 1;
    return 0;
}

static int fixed_by_level(PortExtras *e, int16_t unlock, int page, int row)
{
    return warrior_by_level(e, unlock, page, row) || lunar_below_level(e, unlock, page, row);
}

/* held by the edition or, in the standard one, by the level */
static int fixed_by_unlocks(const ExtrasMenuOps *o, PortExtras *e, int16_t unlock, int page, int row)
{
    return o->edition != NULL ? held_by_edition(o, page, row, NULL) : fixed_by_level(e, unlock, page, row);
}

/* port (modes): the mode does not leave the row free: dimmed, its value the mode's */
static int fixed_by_mode(const ExtrasMenuOps *o, int page, int row)
{
    const char *const key = ROW_KEY[first_of(page) + row];
    return key != NULL && !port_profile_key_free((Profile)o->profile, key);
}

/* port (online): the host decides the row (it wins over the mode, the edition and the level) */
static int fixed_by_host(const ExtrasMenuOps *o, int page, int row)
{
    if (!o->host_game) return 0;
    const char *const key = ROW_KEY[first_of(page) + row];
    if (page == 0 && row == unlock_row()) return port_session_holds_key("unlock_level");
    if (page == 2 && row == reset_row()) return 1;   /* it would empty the player's own saved file of the host's mode */
    return key != NULL && port_session_holds_key(key);
}

/* the host's value of a row it decides; "Host's" where its rules do not say (and when none came) */
static void host_value(const ExtrasMenuOps *o, int page, int row, char out[16])
{
    static const char *const DIFFICULTY[3] = { "Easy", "Original", "Hard" };
    static const char *const GRAVITY[3] = { "Off", "Lunar", "All" };   /* LunarGravity's order, short: the value column */
    const SessionRules *const h = o->host;
    const char *const key = ROW_KEY[first_of(page) + row] != NULL ? ROW_KEY[first_of(page) + row] : "";
    const int mark = strcmp(key, "explode") == 0 ? EXTRAS_MARK_EXPLODE : strcmp(key, "nitro") == 0 ? EXTRAS_MARK_NITRO : strcmp(key, "turbo") == 0 ? EXTRAS_MARK_TURBO : 0;
    if (h != NULL && mark != 0) snprintf(out, 16, "%s (host)", (h->cheats & mark) != 0 ? "On" : "Off");
    else if (h != NULL && strcmp(key, "lunar_gravity") == 0) snprintf(out, 16, "%s (host)", GRAVITY[(unsigned)h->lunar_gravity % 3]);
    else if (h != NULL && strcmp(key, "extra_liveries") == 0) snprintf(out, 16, "%s (host)", h->liveries ? "On" : "Off");
    else if (h != NULL && h->warrior_sent && strcmp(key, "warrior") == 0) snprintf(out, 16, "%s (host)", h->warrior ? "On" : "Off");
    else if (h != NULL && strcmp(key, "difficulty") == 0) snprintf(out, 16, "%s (host)", DIFFICULTY[(unsigned)h->difficulty % 3]);
    else snprintf(out, 16, "Host's");
}

/* port (owner 2026-12-10): Start Screen's values go Single player, Multiplayer, Game Mode (the file's names are unchanged) */
static const StartScreen START_ORDER[3] = { START_CENTRAL, START_NETWORK, START_GAME_MODE };

static StartScreen start_stepped(StartScreen now, int step)
{
    int at = 0;
    while (at < 3 && START_ORDER[at] != now) at++;
    return START_ORDER[(at + step + 3) % 3];
}

static void value(PortExtras *e, int16_t unlock, int page, int row, char out[16])
{
    static const char *const START[3] = { "Game Mode", "Multiplayer", "Single player" };   /* by StartScreen; the row's order is START_ORDER */
    static const char *const DASH_BOX[3] = { "Map", "Gear lever", "Hidden" };
    static const char *const DIFFICULTY[3] = { "Easy", "Original", "Hard" };
    static const char *const GRAVITY[3] = { "Off", "Lunar Springs", "All Tracks" };   /* LunarGravity's order */
    static const char *const SHARING[3] = { "Off", "Only updates", "Usage data" };
    const int *const flag = flag_of(e, page, row);
    /* port: the movies switch reads the other way round, "Intro video" On while the mode's file's no_movies is 0, so the
     * file keeps its meaning */
    const int on = flag != NULL && (flag == &e->no_movies ? !*flag : *flag);
    if (warrior_by_level(e, unlock, page, row)) snprintf(out, 16, "On (level)");
    else if (lunar_below_level(e, unlock, page, row)) snprintf(out, 16, "Off (level 2)");
    else if (flag != NULL) snprintf(out, 16, "%s", on ? "On" : "Off");
    else if (page == 1 && row == units_row()) snprintf(out, 16, "%s", shows_kmh(e) ? "km/h" : "mph");
    else if (page == 0 && row == unlock_row()) snprintf(out, 16, "%d", unlock);
    else if (page == 0 && row == gravity_row()) snprintf(out, 16, "%s", GRAVITY[(unsigned)e->lunar_gravity % 3]);
    else if (page == 1 && row == dash_box_row()) snprintf(out, 16, "%s", DASH_BOX[(unsigned)e->dash_box % 3]);
    else if (page == 1 && row == difficulty_row()) snprintf(out, 16, "%s", DIFFICULTY[(unsigned)e->difficulty % 3]);
    else if (page == 2 && action_row(row)) out[0] = '\0';
    else if (page == 2 && row == statistics_row()) snprintf(out, 16, "%s", SHARING[sharing_of(e)]);
    else snprintf(out, 16, "%s", START[(unsigned)e->start % 3]);
}

/* port (owner 2026-12-09): page 3's Miscellaneous is three groups, Start Screen / Intro video / Card badges / On-screen keyboard, then Open the log folder / Star us on
 * GitHub, then Restore profile defaults; "Updates and statistics" has a small line under each of its two rows (the one under Statistics, the one
 * under New usage ID: the ID, or a warning). Each is a line of the pitch left blank: only room on the screen, never a row: Up / Down step over
 * them and the pointer finds no band there. -1: none. */
enum { BLANKS = 4 };
static const int BLANK_AFTER[EXTRAS_PAGES][BLANKS] = {
    { -1, -1, -1, -1 }, { -1, -1, -1, -1 },
    { ROW_PAD_KEYBOARD - ROW_FIRST_P3, ROW_STAR - ROW_FIRST_P3, ROW_STATISTICS - ROW_FIRST_P3, ROW_USAGE_ID - ROW_FIRST_P3 } };
static int blanks_before(int page, int row)
{
    int n = 0;
    for (int i = 0; i < BLANKS; i++)
        if (BLANK_AFTER[page][i] >= 0 && row > BLANK_AFTER[page][i]) n++;
    return n;
}
/* the header of a group sits on the line before its first row; the first group keeps line 0 for its header */
static int header_line(int page, int group) { return group == 0 ? 0 : SECOND_GROUP[page] + 1 + blanks_before(page, SECOND_GROUP[page]); }

/* port: where a line of a page goes. Line 0 is the first group's header, and every line from the second header's own
 * line down carries the extra GROUP_GAP; a page with one header has none. */
static int line_y(int page, int line)
{
    return ROW_TOP + line * ROW_PITCH + (HEADERS[page][1] != NULL && line >= header_line(page, 1) ? GROUP_GAP : 0);
}

static int line_of(int page, int row)
{
    return (row < SECOND_GROUP[page] ? row + 1 : row + 2) + blanks_before(page, row);
}

enum { NONE = -1, NAV_PREV = 100, NAV_NEXT = 101 };   /* port: no row selected; the page indicator's two triangles, stops between Done and Cancel */

static int on_nav(int selected) { return selected == NAV_PREV || selected == NAV_NEXT; }

typedef struct Page {
    int page;
    int16_t selected;
    int redraw, armed;
    int released;     /* the buttons seen up since the last click */
    int palette_on;   /* the palette put on the display, once: it is the same one on every redraw */
    int32_t rest;
    int result;   /* 1 Done, 0 Cancel / Escape, -1 still running */
    int nav_lit;  /* port: the page indicator's triangle the pointer is on (page_arrows.h), 0 none */
    int confirming;   /* port (modes): the Restore row asks for its second Return; moving off the row forgets it */
    PortExtras *e;   /* port: what a held row depends on, for held_row (the screen's own, set as it opens) */
    const int16_t *unlock;
} Page;

/* port: a row that does nothing on Return or Left / Right: the host, the edition or level, or the mode holds it (it is drawn dimmed, with
 * its reason), or New usage ID has no ID to renew. The keys and the pointer go past it, so no row is lit that cannot change */
static int held_row(const Page *p, const ExtrasMenuOps *o, int page, int row)
{
    char id[33];
    const int no_id = page == 2 && row == new_id_row() && !(o->usage_id != NULL && o->usage_id(o->ctx, id));
    return fixed_by_host(o, page, row) || fixed_by_unlocks(o, p->e, *p->unlock, page, row) || fixed_by_mode(o, page, row) || no_id;
}

/* the first row of `page` that is not held; Done when every one is */
static int first_free(const Page *p, const ExtrasMenuOps *o, int page)
{
    int row = 0;
    while (row < rows_of(page) && held_row(p, o, page, row)) row++;
    return row;
}


static void select_row(Page *p, int row, const ExtrasMenuOps *o)
{
    if (p->selected == row) return;
    p->selected = (int16_t)row;
    p->confirming = 0;
    p->redraw = 1;
    if (row != NONE) o->sound(o->ctx, MOVED);
}

/* the keys take the pointer along to the row they select, so the pointer's band keeps it (as Options' move_to) */
static void pointer_to(const Page *p, const ExtrasMenuOps *o)
{
    enum { HALF_ROW = ROW_TALL / 2, BUTTON_MID = (BUTTONS_Y0 + BUTTONS_Y1) / 2 };
    if (on_nav(p->selected))   /* the triangle's half of the indicator's box */
        o->pointer_move_to(o->ctx, p->selected == NAV_PREV ? (PAGE_NAV_X0 + PAGE_NAV_CENTRE) / 2 : (PAGE_NAV_CENTRE + PAGE_NAV_X1) / 2,
                           (EXTRAS_NAV_Y0 + EXTRAS_NAV_Y1) / 2);
    else if (p->selected == done_of(p->page)) o->pointer_move_to(o->ctx, DONE_X + 20, BUTTON_MID);
    else if (p->selected == cancel_of(p->page)) o->pointer_move_to(o->ctx, CANCEL_RIGHT - 30, BUTTON_MID);
    else o->pointer_move_to(o->ctx, LABEL_X + 40, line_y(p->page, line_of(p->page, p->selected)) + HALF_ROW);
}

/* the keys turn the page onto `row` and take the pointer there; a click on the indicator turns it with NONE, the
 * pointer left on the triangle it clicked */
static void turn(Page *p, int page, int row, const ExtrasMenuOps *o)
{
    p->page = page;
    if (row == 0) row = first_free(p, o, page);   /* port: the first row that can change, not a held one */
    port_log("mark:screen=extras_p%d\n", page + 1);   /* port: the headless walk (tools/menu_walk.sh) waits for it */
    p->selected = (int16_t)row;
    p->confirming = 0;
    p->redraw = 1;
    o->sound(o->ctx, CHOSEN);
    if (row != NONE) pointer_to(p, o);
}

/* port: the page indicator on this screen's text and triangles */
static PageNavOps nav_ops(const ExtrasMenuOps *o)
{
    const PageNavOps n = { o->ctx, o->plus_text_smooth != NULL ? o->plus_text_smooth : o->plus_text,
                           o->plus_text_width, o->pointer_in_rect, o->plus_arrow_size, o->plus_arrow, o->plus_nav_text,
                           o->plus_text_smooth != NULL };
    return n;
}

/* the row (or Done, or Cancel) under the pointer: the first band it is in; NONE on the page indicator or on nothing */
static int row_at(const Page *p, const ExtrasMenuOps *o)
{
    if (o->pointer_in_rect(o->ctx, EXTRAS_NAV_X0, EXTRAS_NAV_X1, EXTRAS_NAV_Y0, EXTRAS_NAV_Y1)) return NONE;
    for (int row = 0; row < rows_of(p->page); row++) {
        const int top = line_y(p->page, line_of(p->page, row));
        if (o->pointer_in_rect(o->ctx, 0, WIDE, top, top + ROW_TALL)) return held_row(p, o, p->page, row) ? NONE : row;   /* port: a held row lights nothing */
    }
    if (o->pointer_in_rect(o->ctx, 0, DONE_X1, BUTTONS_Y0, BUTTONS_Y1)) return done_of(p->page);
    if (o->pointer_in_rect(o->ctx, CANCEL_X0, WIDE, BUTTONS_Y0, BUTTONS_Y1)) return cancel_of(p->page);
    return NONE;
}

/* port: what is under the pointer is the selection, and nothing when it is on nothing: the page indicator lights
 * the triangle the pointer is on and leaves no row lit beside it. The keys take the pointer along (pointer_to), so
 * the row they select is the one under it. */
static void follow(Page *p, const ExtrasMenuOps *o)
{
    const PageNavOps nav = nav_ops(o);
    const int lit = page_nav_lit(&nav, p->page, EXTRAS_PAGES);
    if (lit != p->nav_lit) p->nav_lit = lit, p->redraw = 1;
    const int at = row_at(p, o);
    /* port: the keys' stops on the page indicator keep the pointer in its box without losing the selection */
    if (at == NONE && on_nav(p->selected) && o->pointer_in_rect(o->ctx, EXTRAS_NAV_X0, EXTRAS_NAV_X1, EXTRAS_NAV_Y0, EXTRAS_NAV_Y1)) {
        select_row(p, lit == 1 ? NAV_PREV : NAV_NEXT, o);   /* the triangle the pointer went to */
        return;
    }
    select_row(p, at, o);
}

/* port: the first key with nothing selected: the page's first row, and the pointer on it */
static void wake(Page *p, const ExtrasMenuOps *o)
{
    o->pointer_off(o->ctx);
    select_row(p, first_free(p, o, p->page), o);
    pointer_to(p, o);
}

/* a switch row changed by `step` (+1 or -1): flags flip, Unlock and Start step through their three values */
static void change(Page *p, PortExtras *e, int16_t *unlock, int step, const ExtrasMenuOps *o)
{
    int *const flag = flag_of(e, p->page, p->selected);
    if (p->page == 2 && action_row(p->selected)) return;   /* an action: only Return, Space or a click run it (choose) */
    if (fixed_by_host(o, p->page, p->selected) || fixed_by_unlocks(o, e, *unlock, p->page, p->selected) || fixed_by_mode(o, p->page, p->selected)) {
        o->sound(o->ctx, MOVED);   /* the host, the level or the mode holds it: nothing to change */
        return;
    }
    if (flag != NULL) {
        *flag = !*flag;
    } else if (p->page == 0 && p->selected == unlock_row()) {
        *unlock = (int16_t)((*unlock + step + 3) % 3);
    } else if (p->page == 0 && p->selected == gravity_row()) {
        e->lunar_gravity = (e->lunar_gravity + step + 3) % 3;
    } else if (p->page == 1 && p->selected == dash_box_row()) {
        e->dash_box = (DashBox)((e->dash_box + step + 3) % 3);
    } else if (p->page == 1 && p->selected == difficulty_row()) {
        e->difficulty = (e->difficulty + step + 3) % 3;
    } else if (p->page == 1 && p->selected == units_row()) {
        e->units = shows_kmh(e) ? UNITS_MPH : UNITS_KMH;
    } else if (p->page == 2 && p->selected == statistics_row()) {
        const int to = (sharing_of(e) + step + 3) % 3;
        e->update_check = to > 0, e->usage_data = to == 2;
    } else {
        e->start = start_stepped(e->start, step);
    }
    p->redraw = 1;
    o->sound(o->ctx, CHOSEN);
}

/* Space, Enter or the left button. A click acts on what is under the pointer and on nothing else: on a triangle of
 * the page indicator it turns the page that way, on nothing it does nothing. */
static void choose(Page *p, PortExtras *e, int16_t *unlock, int clicked, const ExtrasMenuOps *o)
{
    o->pointer_click(o->ctx);
    const PageNavOps nav = nav_ops(o);
    const int lit = page_nav_lit(&nav, p->page, EXTRAS_PAGES);
    if (on_nav(p->selected) && !clicked) {   /* Return on a triangle the keys are on: the page that way, the keys left on it */
        turn(p, (p->page + (p->selected == NAV_PREV ? EXTRAS_PAGES - 1 : 1)) % EXTRAS_PAGES, p->selected, o);
        return;
    }
    if (lit != 0) {
        turn(p, (p->page + (lit == 1 ? EXTRAS_PAGES - 1 : 1)) % EXTRAS_PAGES, NONE, o);
        return;
    }
    if (clicked) select_row(p, row_at(p, o), o);
    if (p->selected == NONE) {
        if (!clicked) wake(p, o);
    } else if (p->selected == done_of(p->page)) {
        o->sound(o->ctx, CHOSEN);
        o->extras_save(o->ctx, e, *unlock);
        p->result = 1;
    } else if (p->selected == cancel_of(p->page)) {
        o->sound(o->ctx, CHOSEN);
        p->result = 0;
    } else if (p->page == 2 && p->selected == new_id_row()) {   /* port: on the second Return, and only with an ID to leave behind */
        char id[33];
        o->sound(o->ctx, CHOSEN);
        if (o->usage_id != NULL && o->usage_new_id != NULL && o->usage_id(o->ctx, id)) {
            if (p->confirming) o->usage_new_id(o->ctx);
            p->confirming = !p->confirming;
            p->redraw = 1;
        }
    } else if (p->page == 2 && p->selected == log_row()) {   /* port: the log folder opens in the file browser */
        o->sound(o->ctx, CHOSEN);
        if (o->open_log_folder != NULL) o->open_log_folder(o->ctx);
    } else if (p->page == 2 && p->selected == star_row()) {   /* port: the project's page opens in the browser */
        o->sound(o->ctx, CHOSEN);
        if (o->open_repo != NULL) o->open_repo(o->ctx);
    } else if (p->page == 2 && p->selected == reset_row() && !fixed_by_host(o, p->page, p->selected)) {   /* port (modes): on the second Return, since it forgets what was changed in this mode */
        o->sound(o->ctx, CHOSEN);
        if (p->confirming && o->reset_profile != NULL) o->reset_profile(o->ctx, e);
        p->confirming = !p->confirming;
        p->redraw = 1;
    } else {
        change(p, e, unlock, 1, o);
    }
}

/* a key other than the choosing ones */
/* the carousel's stops in order: switches 0..done-1, Done, the indicator's left triangle, its right one, Cancel; `selected` of a stop and back */
static int stop_sel(const Page *p, int stop)
{
    const int done = done_of(p->page);
    return stop == done + 1 ? NAV_PREV : stop == done + 2 ? NAV_NEXT : stop == done + 3 ? cancel_of(p->page) : stop;
}
static int stop_of(const Page *p, int sel)
{
    const int done = done_of(p->page);
    return sel == NAV_PREV ? done + 1 : sel == NAV_NEXT ? done + 2 : sel == cancel_of(p->page) ? done + 3 : sel;
}

static void step(Page *p, uint16_t k, PortExtras *e, int16_t *unlock, const ExtrasMenuOps *o)
{
    const int done = done_of(p->page), cancel = cancel_of(p->page);
    if (k == ESCAPE) {
        o->sound(o->ctx, CHOSEN);
        p->result = 0;
    } else if (k == PAGE_DOWN) {
        turn(p, (p->page + 1) % EXTRAS_PAGES, 0, o);
    } else if (p->selected == NONE) {
        if (k == UP || k == DOWN || k == LEFT || k == RIGHT) wake(p, o);
    } else if (k == UP || k == DOWN) {
        o->pointer_off(o->ctx);
        /* port: a carousel (the menus' rule): Down runs the page's switches, then Done, then Cancel, then round to the first
         * switch, and Up climbs back the same way. The exe's walk stopped at Done and left Cancel to Left / Right, which
         * still move between the two buttons and across the pages. */
        /* the stops: the rows 0..done-1, Done, the two triangles, Cancel (the triangles are not row numbers: Cancel is done + 1) */
        const int stops = cancel + 3;
        int to = stop_of(p, p->selected);
        to = k == DOWN ? (to + 1) % stops : (to + stops - 1) % stops;
        for (int tries = 0; tries < done && to < done && held_row(p, o, p->page, to); tries++)   /* port: past the held rows */
            to = k == DOWN ? (to + 1) % stops : (to + stops - 1) % stops;
        select_row(p, stop_sel(p, to), o);
        pointer_to(p, o);
    } else if ((k == LEFT || k == RIGHT) && (p->selected >= done || on_nav(p->selected))) {
        /* port (owner): along the bottom the arrows walk Done, the left triangle, the right one and Cancel, one lit at a time, and round
         * from Cancel to Done (the pages turn with Return on a triangle, Page Down or a click) */
        o->pointer_off(o->ctx);
        const int to = done + (stop_of(p, p->selected) - done + (k == RIGHT ? 1 : 3)) % 4;
        select_row(p, stop_sel(p, to), o);
        pointer_to(p, o);
    } else if (k == LEFT || k == RIGHT) {
        change(p, e, unlock, k == RIGHT ? 1 : -1, o);
    }
}

/* port: the configuration screens' clean background (config_bgnd.c), composed once as the screen opens and kept for
 * as long as it may be up -- 300 KB, so it is not on the frame. Without it the screen runs over the caller's picture,
 * as it did before. */
typedef struct Bgnd {
    int ready;
    uint8_t pixels[EXTRAS_BGND_W * EXTRAS_BGND_H];
    uint8_t palette[768];
} Bgnd;

static void background(Bgnd *b, const ExtrasMenuOps *o)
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

static void text_right(const ExtrasMenuOps *o, int lit, const char *word, int right, int y)
{
    text(o, lit ? STYLE_YELLOW : STYLE_CREAM, word, right - o->plus_text_width(o->ctx, word), y);
}

/* the clean background is a picture of the screen, so it is blitted whole and the words go straight onto it, as on
 * the Graphics screen. Without it (no CD screens to compose it from) the caller's picture is behind, and a dark panel
 * keeps the words readable over it. */
/* the page's headers and its rows: label at the left, value at the right, the selection lit */
static void draw_rows(Page *p, PortExtras *e, int16_t unlock, const ExtrasMenuOps *o)
{
    /* the page's two headers: they name the group under them and are never the selection. Underlined across the
     * rows, as the credits head and close off their sections */
    for (int group = 0; group < EXTRAS_GROUPS; group++) {
        if (HEADERS[p->page][group] == NULL) continue;
        const int y = line_y(p->page, header_line(p->page, group));
        if (o->plus_header != NULL) o->plus_header(o->ctx, HEADERS[p->page][group], LABEL_X, y, VALUE_RIGHT - LABEL_X);
        else text(o, STYLE_RED, HEADERS[p->page][group], LABEL_X, y);
    }
    for (int row = 0; row < rows_of(p->page); row++) {
        char v[16];
        const int lit = p->selected == row;
        const int hosts = fixed_by_host(o, p->page, row);
        if (hosts) host_value(o, p->page, row, v);
        else if (!held_by_edition(o, p->page, row, v)) value(e, unlock, p->page, row, v);
        if (p->page == 2 && (row == reset_row() || row == new_id_row()) && lit && p->confirming) snprintf(v, sizeof v, o->pad_last != NULL && o->pad_last(o->ctx) ? "A again" : "Return again");
        const int y = line_y(p->page, line_of(p->page, row));
        const int held = held_row(p, o, p->page, row);
        text(o, lit ? STYLE_YELLOW : held ? STYLE_DIM : STYLE_CREAM, LABEL[first_of(p->page) + row], LABEL_X, y);
        if (held) text(o, lit ? STYLE_YELLOW : STYLE_DIM, v, VALUE_RIGHT - o->plus_text_width(o->ctx, v), y);
        else text_right(o, lit, v, VALUE_RIGHT, y);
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
    if (p->page != 2) return;
    char id[33] = "", line[48];
    const int has = o->usage_id != NULL && o->usage_id(o->ctx, id);
    const int under_control = line_y(2, line_of(2, statistics_row()) + 1), under_id = line_y(2, line_of(2, new_id_row()) + 1);
    small_text(o, STYLE_DIM, SAYS[sharing_of(e)], LABEL_X, under_control);
    if (has || e->usage_data) {
        snprintf(line, sizeof line, "Usage ID: %s", has ? id : "none yet");
        text(o, STYLE_DIM, line, LABEL_X, under_id);
    }
}

static void draw_page(Page *p, PortExtras *e, int16_t unlock, int32_t bank, const Bgnd *b, const ExtrasMenuOps *o)
{
    o->select(o->ctx, 0);   /* the caller's picture behind */
    if (b->ready) {
        o->plus_bgnd_shape(o->ctx, b->pixels, b->palette);
    } else {
        o->plus_panel(o->ctx, NULL, PANEL_X0, PANEL_Y0, PANEL_X1, PANEL_Y1, 1);
    }
    port_usage_screen((UsageScreen)(USAGE_SCREEN_CUSTOMIZE + p->page));
    draw_rows(p, e, unlock, o);
    draw_usage(p, e, o);
    /* the bottom row's Done and Cancel: the exe's Options look, both always drawn (lit when selected, dark
     * otherwise) the way Options' rows paint their labels. The art replaces the flat panel and the words. Names are
     * capitalised as OPTIONS.QFS ships them -- shape_bank_find uses memcmp, so the lowercase spellings miss. */
    o->blit_own(o->ctx, o->shape(o->ctx, bank, p->selected == done_of(p->page) ? "Donl" : "Dond"));
    o->blit_own(o->ctx, o->shape(o->ctx, bank, p->selected == cancel_of(p->page) ? "Canl" : "Cand"));
    const PageNavOps nav = nav_ops(o);
    page_nav_draw(&nav, p->page, EXTRAS_PAGES, p->selected == NAV_PREV ? 1 : p->selected == NAV_NEXT ? 2 : p->nav_lit);   /* the keys' triangle */
    if (o->plus_title != NULL) o->plus_title(o->ctx, TITLE, TITLE_X, TITLE_Y);
    else text(o, STYLE_CREAM, TITLE, TITLE_X, TITLE_Y);
    o->select_default(o->ctx);
    /* port: the palette that goes with the page, once, and only once the whole page is drawn -- palette_set fills the
     * screen's own palette and never the display, and Options does not fade the display out before it opens this one,
     * so without this the page is drawn on black. Fading it in any earlier paints the menu that opened this screen in
     * this screen's palette for the frames between the two, and the Game Mode art comes out pale for a moment. */
    if (!p->palette_on && b->ready) {
        /* the caller's picture out in its own palette, the page put up on the black display, then faded in: fade_in
         * ramps whatever is showing, so before the flip it would ramp the caller's picture up again first */
        if (o->fade_out != NULL) o->fade_out(o->ctx, 0, 0x100);
        o->flip(o->ctx);
        o->fade_in(o->ctx, 0, 0x100, b->palette);
        /* the styles are a ramp matched to the palette on the display, so they can only be built now that it is on */
        o->text_styles(o->ctx);
        p->palette_on = 1;
        p->redraw = 0;
        return;
    }
    o->flip(o->ctx);
    p->redraw = 0;
}

int extras_menu_run(PortExtras *e, int16_t *unlock, int32_t bank, const ExtrasMenuOps *o)
{
    port_log("mark:screen=extras_p1\n");   /* port: the headless walk (tools/menu_walk.sh) waits for it */
    const PortExtras input = *e;
    const int16_t input_unlock = *unlock;
    /* port: nothing selected until the pointer is on a row or a key is pressed. Not released: the click that opened it
     * may still be down */
    Page p = { 0, NONE, 1, 0, 0, 0, 0, -1, 0, 0, e, unlock };
    static Bgnd bgnd;   /* 300 KB: not on the stack, the web build's is 64 KB */
    bgnd.ready = 0;
    background(&bgnd, o);
    /* port: the styles are a ramp matched to the palette on the display, so they are not asked for here: the screen's
     * own palette has not gone on yet (draw_page does both, once the page is drawn). What is asked for is the way out
     * -- the display is faded out, and the caller's palette with it, so whatever its menu draws next is drawn with a
     * ramp built from that menu's own palette. Options fades this screen's picture out behind it when its palette goes
     * up again; Game Mode does not fade at all, so without this its next frame is drawn in the palette this screen
     * just put there. */
    while (p.result < 0) {
        follow(&p, o);
        if (p.redraw) draw_page(&p, e, *unlock, bank, &bgnd, o);
        if (!p.armed) {
            p.rest += o->ticks(o->ctx);
            if ((int16_t)p.rest > REST) p.armed = 1;
        }
        const int32_t buttons = o->pointer_buttons(o->ctx);
        if (buttons == 0) p.released = 1;
        o->pointer_activate_if_moved(o->ctx);
        const uint16_t k = (uint16_t)o->key(o->ctx);
        const int clicked = buttons == LEFT_BUTTON && p.released;
        if ((k == SPACE || k == ENTER || clicked) && p.armed) choose(&p, e, unlock, clicked, o);
        else if (k != 0 && p.armed) step(&p, k, e, unlock, o);
        /* port: a key let go arms the screen again (Options does): a press is a press however soon after the last, only a held
         * key waits out REST. Without it, taps closer than REST (a quarter second) were dropped and the focus seemed stuck. */
        else if (k == 0 && !clicked) p.armed = 1;
        if (clicked) p.released = 0;
        /* port: the time asked for is dropped with the key. `ticks` is read only while the screen is not armed, so what
         * it counts is everything since the last time it was asked -- the whole wait before this key -- and the next
         * loop would arm the screen again at once, with the key still down: one press taken twice, two rows or two
         * pages. The other menus' steps ask it here too. */
        if (k != 0 || clicked) o->ticks(o->ctx), p.armed = 0, p.rest = 0;
        o->music(o->ctx);
    }
    if (p.result != 1) *e = input, *unlock = input_unlock;
    /* port: the display faded out as this leaves, the way 00423d28's close_screen does, after the last thing drawn --
     * a fade_out earlier would black the screen out while it was still up. Only with a clean background: without one
     * the screen never put a palette of its own on the display, so there is nothing here but the caller's picture to
     * fade, and fading it out would hand the caller back a black screen. */
    if (bgnd.ready) {
        if (o->fade_out != NULL) o->fade_out(o->ctx, 0, 0x100);
        o->text_styles(o->ctx);
    }
    return p.result;
}
