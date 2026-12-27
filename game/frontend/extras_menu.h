/* The CUSTOMIZE SPIRITED DRIVE screen, reached from Game Mode (where the Modem row's art shows the "EXTRAS" label)
 * and from Options (a new last entry). A hub of five sub-screens (and three actions), the switches grouped by purpose,
 * painted with the game's text routine (plus_text / plus_panel / plus_text_width) over a darkened panel of the
 * live screen. The net effect of Done is to save the mode's file and the unlock level into config.dat. Cancel and
 * Escape leave both untouched (the caller copies them back). */
#ifndef TNFS_EXTRAS_MENU_H
#define TNFS_EXTRAS_MENU_H

#include "game/race/session_rules.h"
#include "game/frontend/page_arrows.h"
#include "formats/edition_ini.h"
#include "game/sys/port_extras.h"

#include <stdint.h>

/* the clean background's size, as config_bgnd.h's CONFIG_BGND_W and _H */
enum { EXTRAS_BGND_W = 640, EXTRAS_BGND_H = 480 };

/* port: the switches' list, by their old pages and the groups we named (EXTRAS_SCREEN below says where each is now):
 *
 *   page 1  Cheats             Explode mode, Nitro mode, Turbo mode, No flip on crash, Warrior Player Car,
 *                               Lunar Gravity (Lunar Springs / All Tracks / Off)
 *            Unlocks & mods     Warrior Rival Car, Lunar Springs Track, Unlock Level, Car Colours, Body shine (Off / Soft / Full)
 *   page 2  In-race options    Speed units, No driving assists, Bumper view mirror, Exterior views police radar,
 *                               Replay cameras in race mode, Rival car markers (F6), 3D render stats (F12),
 *                               Right panel (Map / Clear map / Gear lever / Hidden), Rev counter, 360 Camera, Ghost car,
 *                               Difficulty (Easy / Original / Hard)
 *  page 3  Miscellaneous      Start Screen, Intro video, Card badges, Open the log folder and Star us on GitHub (actions, no value), Restore profile defaults (an
 *                              action too, since it forgets what was changed)
 *           Updates and          Statistics (Off / Only updates / Usage data: update_check and usage_data as one control), a small line under it
 *           statistics           saying what the value sends, New usage ID (an action) and the ID under it
 *
 * Page 2 has one group, so one header; pages 1 and 3 have two.
 *
 * (Rival car markers and 3D render stats are the race's switches: the mode's file's car_markers and stats_overlay. Page 1
 * is nine rows and two headers, eleven lines: Mirror, Rally and Lost Vegas are no rows, they come from the Unlock Level as
 * in the exe. Lunar Springs Track is the level's too: it changes only at level 2, dimmed below it. Lunar Gravity is a Cheat:
 * it changes how a race runs, and a race run with it is filed apart from the normal records.)
 *
 * The rows below are that list in order, page 1's first, so a page is the first ROWS_P1 of them and page 2 the rest,
 * and a group is a range of them. The list is the switches only: Done and Cancel are the clean background's own words,
 * and the title and the page indicator are the screen's, so none of those is a row to walk. Explode, Nitro and Turbo
 * are Cheats (they change how a race runs) and No Movies is Miscellaneous' "Intro video" (On while no_movies is 0).
 * Modern 3D, Texture Filter and Fog are not here at all: they are on the port's own Graphics screen (graphics_own.c)
 * and edited in port.cfg from there. */
enum {
    ROW_EXPLODE = 0, ROW_NITRO, ROW_TURBO, ROW_NO_TUMBLE, ROW_WARRIOR, ROW_LUNAR_GRAVITY,                   /* Cheats */
    ROW_RIVAL, ROW_LUNAR, ROW_UNLOCK,                                                        /* Unlocks & mods */
    ROW_EXTRA_LIVERY,                                /* port: Unlocks & mods, the car colours: the console version liveries and the catalogue paints (port_extras.h) */
    ROW_BODY_SHINE,                                  /* port: Unlocks & mods, Off / Soft / Full (port_extras.h's paint_shine) */
    ROW_PARTICLES,                                   /* port: Unlocks & mods' last, Particle effects, Original / Improved (port.cfg's sparks and exhaust_vapour) */
    ROW_UNITS, ROW_ASSISTS, ROW_MIRRORS, ROW_BUMPER_MIRROR, ROW_BUMPER_RADAR, ROW_RADAR_BEEP, ROW_REPLAY, ROW_MARKERS,   /* In-race options */
    ROW_STATS,                                     /* port: In-race options' last, the race's F12 switch */
    ROW_DASH_BOX,                                  /* port: In-race options' the dash's map box (port_extras.h) */
    ROW_TACH,                                      /* port (#417): the outside views' rev counter, Dial / Hidden */
    ROW_PEDALS,                                    /* port: Pedal and steering gauges, the race's readout of the input (port_extras.h's pedals_hud) */
    ROW_FOLLOW_CAMERA,                             /* port: In-race options' 360 camera (port_extras.h's follow_camera) */
    ROW_GHOST,                                     /* port: the time trial's ghost car, On / Off (port.cfg's ghost, the race's G) */
    ROW_DIFFICULTY,                                /* port: In-race options' last, Easy / Original / Hard (port_extras.h's difficulty, difficulty.h) */
    ROW_TRAFFIC,                                   /* port: the head-to-head's traffic, None / Less / Original (port_extras.h's traffic_amount) */
    ROW_POLICE, ROW_POLICE_CAR,                                    /* port: the head-to-head's police, Off / Original (port_extras.h's no_police) */
    ROW_SINGLE_TRAFFIC,                            /* port: the single race's traffic, Off / On (port_extras.h's single_race_traffic) */
    ROW_START, ROW_MOVIES,                                                                   /* Miscellaneous */
    ROW_CARD_BADGES,                               /* port (2026-12-06): Miscellaneous' Card badges: the track card's words and the car card's badges in Restomod's Control Central (port_extras.h's card_badges) */
    ROW_PAD_KEYBOARD,                              /* port: Miscellaneous' On-screen keyboard: the pad's keyboard under the name box, the chat and the address boxes (port_extras.h's pad_keyboard) */
    ROW_REPLAY_VHS,                                /* port: Miscellaneous' VHS replay, Off / Soft / Full (port_extras.h's replay_vhs); Restomod only */
    ROW_REPLAY_VHS_DISPLAY,                        /* port: Miscellaneous' VHS replay display, Always / Fades (port_extras.h's replay_vhs_display); Restomod only */
    ROW_LOG_FOLDER,                                /* port: Miscellaneous', Open the log folder: an action row (ExtrasMenuOps.open_log_folder), for bug reports */
    ROW_STAR,                                      /* port: Star us on GitHub: an action row (ExtrasMenuOps.open_repo), the project's page in the browser */
    ROW_RESET,                                     /* port (modes): Miscellaneous' last, Restore profile defaults: an action row (ExtrasMenuOps.reset_profile) */
    ROW_STATISTICS,                                /* port: Updates and statistics: Off, Only updates (the update check and the anonymous counters,
                                                    * port_extras.h's update_check) or Usage data (usage_data too, port_usage.h): the machine's, no mode's */
    ROW_USAGE_ID,                                  /* port: New usage ID, an action on the second Return (ExtrasMenuOps.usage_new_id) */
    EXTRAS_ROWS                                    /* every switch on both pages, in the order above */
};
/* port: the screen is a hub (levels, as Controls Setup): five sub-screens and three actions. EXTRAS_SCREEN says which row is on which
 * sub-screen, in the order it shows them; the three actions (log folder, Star us, Restore profile defaults) are the hub's own. */
enum { EXTRAS_SCREENS = 5, EXTRAS_HUB_ACTIONS = 3, EXTRAS_HUB_ROWS = EXTRAS_SCREENS + EXTRAS_HUB_ACTIONS, EXTRAS_SCREEN_MAX = 11 };
enum { SCREEN_CHEATS = 0, SCREEN_UNLOCKS, SCREEN_DRIVING, SCREEN_RACE, SCREEN_MISC };
typedef struct ExtrasScreen {
    const char *name;
    int count;
    int rows[EXTRAS_SCREEN_MAX];
} ExtrasScreen;
extern const ExtrasScreen EXTRAS_SCREEN[EXTRAS_SCREENS];

typedef struct ExtrasMenuOps {
    void (*pointer_move_to)(void *ctx, int32_t x, int32_t y);
    int32_t (*load_art)(void *ctx, const char *name);
    const uint8_t *(*shape)(void *ctx, int32_t bank, const char *tag);
    void (*palette_set)(void *ctx, uint8_t *rgb, int32_t first, int32_t count, const uint8_t *src, int32_t mode);
    int32_t (*pointer_in_rect)(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1);
    void (*select)(void *ctx, int32_t picture);
    void (*blit_own)(void *ctx, const uint8_t *shape);
    int32_t (*picture_shape)(void *ctx, int32_t picture);
    void (*select_default)(void *ctx);
    void (*pointer_hide)(void *ctx);
    void (*flip)(void *ctx);
    void (*pointer_show)(void *ctx);
    int32_t (*pointer_buttons)(void *ctx);
    /* port: build the text styles for the caller's palette. The screen asks for it once as it opens (for its own
     * palette) and once as it closes, so whatever is drawn next is drawn the way its caller means. */
    void (*text_styles)(void *ctx);
    void (*fade_in)(void *ctx, int32_t first, int32_t count, const uint8_t *rgb);
    /* port: the display faded out as the screen closes, the way 00423d28's close_screen does, so the menu that opened
     * it comes back up in its own palette instead of reading this screen's. May be NULL for a screen whose caller
     * fades out before opening it. */
    void (*fade_out)(void *ctx, int32_t first, int32_t count);
    void (*deadline_set)(void *ctx, int32_t time);
    int32_t (*deadline_passed)(void *ctx);
    void (*sound)(void *ctx, int32_t sound);
    int32_t (*ticks)(void *ctx);
    void (*pointer_activate_if_moved)(void *ctx);
    int32_t (*key)(void *ctx);
    void (*pointer_click)(void *ctx);
    void (*pointer_off)(void *ctx);
    void (*music)(void *ctx);
    /* port: the game's text routine (0046376c's styles, the name box's shade and frame). The same ones
     * graphics_plus.c borrows from the Options glue. style 0 cream, 1 yellow, 2 red. */
    void (*plus_text)(void *ctx, int32_t style_id, const char *text, int32_t x, int32_t y);
    int32_t (*plus_text_width)(void *ctx, const char *text);
    void (*plus_panel)(void *ctx, const uint8_t *rgb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t framed);
    /* port: the configuration screens' clean background, so the screen is not drawn over the caller's picture.
     * `plus_bgnd` composes it into the screen's own buffers, asked for once as it opens (config_bgnd_load takes
     * about half a second), and says 0 when there is none; `plus_bgnd_shape` then puts it on with its palette.
     * Both may be NULL, which leaves the caller's picture behind the panel. */
    int32_t (*plus_bgnd)(void *ctx, uint8_t pixels[EXTRAS_BGND_W * EXTRAS_BGND_H], uint8_t palette[768]);
    int32_t (*plus_bgnd_shape)(void *ctx, const uint8_t pixels[EXTRAS_BGND_W * EXTRAS_BGND_H],
                               const uint8_t palette[768]);
    /* port: the smooth text, the same draw Options' rows and the Graphics screen's use: the background put back
     * under the letters before they are written, then the letters themselves at 1/1. This screen repaints its
     * whole page on each redraw -- it blits the clean background whole and then writes over it -- so every word it
     * draws needs this, or a row the pointer moved past leaves its old edges behind. NULL falls back to
     * plus_text. */
    void (*plus_text_smooth)(void *ctx, int32_t style_id, const char *text, int32_t x, int32_t y);
    /* port: the screen's title in the original screens' look (their red, at their items' size); NULL draws it as a
     * row */
    void (*plus_title)(void *ctx, const char *text, int32_t x, int32_t y);
    /* port: a group's header as the credits draw theirs (tan capitals, underlined `width` pixels long); NULL draws it
     * as a red row */
    void (*plus_header)(void *ctx, const char *text, int32_t x, int32_t y, int32_t width);
    /* port: persist the on-screen state — the mode's file from `e` and the unlock level. The caller decides the files. */
    void (*extras_save)(void *ctx, const PortExtras *e, int16_t unlock);
    void *ctx;
    /* port: the page indicator's triangles (page_arrows.h): a mask's size, 0 when the CD gives none, and one drawn in
     * a style's colours (lit yellow, else cream). Both NULL keeps the text "1/2 >". */
    int32_t (*plus_arrow_size)(void *ctx, int32_t right, int32_t *w, int32_t *h);
    void (*plus_arrow)(void *ctx, int32_t right, int32_t lit, int32_t x, int32_t y);
    /* port: the Open the log folder row's action, run on Return, Space or a click on it (not on the arrows); the platform's file browser on the folder that holds spirited-drive.log.
     * NULL: the row does nothing. */
    void (*open_log_folder)(void *ctx);
    /* port (modes): the Profile in use: a row its mode does not leave free is dimmed, shows the mode's value and does not change */
    int profile;
    /* port (modes): the Restore row's action, on the second Return: the mode's file emptied and `e` set to what it now reads. NULL: the row does nothing */
    void (*reset_profile)(void *ctx, PortExtras *e);
    /* port: the Star us on GitHub row's action, run as the log folder's is (Return, Space or a click, not the arrows): the project's page in the player's
     * browser. NULL: the row does nothing. */
    void (*open_repo)(void *ctx);
    /* port (dep59 step 4): the edition in use, NULL the standard one: its rows the edition decides are held, dimmed with the reason
     * (edition_rules.h) */
    const Edition *edition;
    /* port: the page indicator's count at the CD buttons' size (page_arrows.h); all NULL keeps it at 1/1 */
    PageNavText plus_nav_text;
    /* port: usage statistics v2. 1 and `out` filled when this install has an ID (NULL: never one); and the New usage ID row's action, on the second
     * Return. Last, so a positional initializer that stops before them leaves them NULL. */
    int (*usage_id)(void *ctx, char out[33]);
    void (*usage_new_id)(void *ctx);
    /* port: the small letters of the lines that explain and warn under a row; NULL draws them as the rows are */
    void (*plus_text_small)(void *ctx, int32_t style_id, const char *text, int32_t x, int32_t y);
    /* port (online): a guest in a host's game: the rows the host decides (port_session_holds_key, and Unlock Level) are dimmed, show the host's value and do not
     * change; `host` is the host's rules (lobby_rules.h), NULL when none came */
    int host_game;
    const SessionRules *host;
    /* port (pad-only play): 1 when the last input was a pad's, so the hints name the pad's buttons (A) and not the keys (Return); NULL: keys */
    int (*pad_last)(void *ctx);
    /* port: the sub-screen's name, on the title's line (as the controls pages'); NULL: plain text */
    void (*plus_subtitle)(void *ctx, const char *text, int32_t x, int32_t y);
} ExtrasMenuOps;

/* The hub and its sub-screens, run sequentially over the screen's live picture. 1 on Done (extras_save was called),
 * 0 on Cancel/Escape (the input PortExtras and unlock level are unchanged). `bank` is the Options' option/options.qfs
 * bank id, used for the Done/Cancel art (donl/canl/dond/cand) so the bottom row matches the exe's Options look. */
int extras_menu_run(PortExtras *e, int16_t *unlock, int32_t bank, const ExtrasMenuOps *o);

#endif
