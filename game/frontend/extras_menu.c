/* port: see extras_menu.h. Customize Spirited Drive in two levels, as Controls Setup is: the main screen (the hub) lists five sub-screens, each
 * a row with a triangle, and three actions; a sub-screen holds the switches of one purpose, drawn with the game's text over the clean
 * configuration background. Which row is on which sub-screen is one table (EXTRAS_SCREEN), so the grouping is data.
 *
 * Keys: Up / Down walk a screen's rows, then its Done and Cancel, round to the first row. On the hub Return, Space or a click opens
 * the sub-screen (or runs the action); on a sub-screen Return, Space, Left or Right change the switch (Unlock and Start step
 * through their values) and Left / Right on Done and Cancel swap them. Escape on a sub-screen, and its Cancel, put its rows back as
 * they were when it opened and return to the hub; its Done keeps them and returns. On the hub Done saves and leaves, Cancel and
 * Escape leave with the input put back whole.
 *
 * port: the selection is the pointer's or the keys', never left over from the other. The screen opens with nothing
 * selected unless the pointer is on a row; while the pointer is on nothing nothing is selected, and a click acts on what is under
 * the pointer alone. The first key with nothing selected brings the selection to the first row and does nothing else, so a key
 * never changes a row the player could not see. */
#include "game/race/race_sim.h"
#include "game/sys/usage_counts.h"
#include "game/frontend/extras_menu.h"
#include <string.h>
#include "game/frontend/edition_rules.h"
#include "game/frontend/unlock_level.h"
#include "game/sys/port_log.h"
#include "game/sys/close_ask.h"
#include "game/sys/port_profile.h"
#include "game/frontend/ui_kit.h"
#include "game/race/car_registry.h"
#include "game/race/police_look.h"

#include <stdio.h>

/* the screen's own name, in the words the player clicked to open it */
static const char *const TITLE = "Customize Spirited Drive";   /* title case, as "Game Mode": the font makes the rest small capitals */

enum { ENTER = 0xd, ESCAPE = 0x1b, SPACE = 0x20, UP = 0x4800, LEFT = 0x4b00, RIGHT = 0x4d00, DOWN = 0x5000,
       PAGE_DOWN = 0x5100 };
enum { MOVED = 0x47, CHOSEN = 0x48, REST = 0x19, WIDE = 0x280, LEFT_BUTTON = 1, RIGHT_BUTTON = 2 };
/* port: the styles, as text.h's TextStyle: 0 cream, 1 yellow, 2 red. A row is yellow while the selection is on it and cream otherwise. */
enum { STYLE_CREAM = 0, STYLE_YELLOW = 1, STYLE_RED = 2, STYLE_DIM = 4 /* TEXT_DIM (text.h) */ };
enum { LABEL_X = 16, VALUE_RIGHT = 600 };
/* port: a sub-screen's rows go at the hub's pitch (24), from SCREEN_TOP: the title's band ends at 95 and the background's own
 * DONE/CANCEL (its CORNERS) start at 430. ROW_TALL, the selection and hit height, is no taller than the pitch, so a selected row's band
 * never reaches the next row. The fallback panel runs that band, 96..422. */
enum { SCREEN_TOP = 112, ROW_PITCH = 24, ROW_TALL = 24, HEADING_GAP = 8, HEADING_UP = 22 };   /* a block's heading: room above it, and its rows this far under it, as Controls Setup's */
enum { PANEL_X0 = 4, PANEL_Y0 = 96, PANEL_X1 = 635, PANEL_Y1 = 422 };
/* the hub's rows at the Controls hub's pitch: the five sub-screens, then a gap, then the three actions. The triangle sits a little right of
 * the values' edge (VALUE_RIGHT) as the Controls hub's does */
enum { HUB_TOP = 108, HUB_PITCH = 24, HUB_ACTIONS_TOP = 252, HUB_ARROW_GAP = 4, LETTERS_MIDDLE = 13 /* graver18's capitals' middle in a line */ };
/* port: the screen's own title where the originals' are: under the logo at the left, its letters' tops on Game
 * Mode's (y 65) -- config_bgnd.c patches the burnt-in one out of (0,60)-(124,94). The sub-screen's name is the subtitle, as on the
 * controls pages: on the line under the title, ending at the rows' right edge (the title, Customize Spirited Drive, is about 440 px wide, so beside it the subtitle would touch it) */
enum { TITLE_X = 8, TITLE_Y = 56, SUBTITLE_RIGHT = 600, SUBTITLE_Y = 92 };
enum { BUTTON_Y = 445, DONE_X = 40, CANCEL_RIGHT = 600, DONE_X1 = 0x141, CANCEL_X0 = 0x143, BUTTONS_Y0 = 432,
       BUTTONS_Y1 = 476 };

/* port: the row-to-screen table: which switch is on which sub-screen, in the order a screen shows them. Every row of extras_menu.h's list is
 * here once, but the three actions (Open the log folder, Star us on GitHub, Restore profile defaults), which are the hub's own */
const ExtrasScreen EXTRAS_SCREEN[EXTRAS_SCREENS] = {
    { "Cheats", 6, { ROW_EXPLODE, ROW_NITRO, ROW_TURBO, ROW_NO_TUMBLE, ROW_WARRIOR, ROW_LUNAR_GRAVITY } },
    { "Unlocks and mods", 6, { ROW_RIVAL, ROW_LUNAR, ROW_UNLOCK, ROW_EXTRA_LIVERY, ROW_BODY_SHINE, ROW_PARTICLES } },
    { "Driving", 8, { ROW_UNITS, ROW_ASSISTS, ROW_DIFFICULTY, ROW_GHOST, ROW_TRAFFIC, ROW_POLICE, ROW_POLICE_CAR, ROW_SINGLE_TRAFFIC } },
    { "Race screen", 11, { ROW_MIRRORS, ROW_BUMPER_MIRROR, ROW_BUMPER_RADAR, ROW_RADAR_BEEP, ROW_REPLAY, ROW_MARKERS, ROW_STATS, ROW_DASH_BOX, ROW_TACH, ROW_PEDALS, ROW_FOLLOW_CAMERA } },
    { "Miscellaneous", 8, { ROW_START, ROW_MOVIES, ROW_CARD_BADGES, ROW_PAD_KEYBOARD, ROW_REPLAY_VHS, ROW_REPLAY_VHS_DISPLAY, ROW_STATISTICS, ROW_USAGE_ID } },
};
/* the hub's rows past the sub-screens: the actions, by their rows */
static const int HUB_ACTION[EXTRAS_HUB_ACTIONS] = { ROW_LOG_FOLDER, ROW_STAR, ROW_RESET };
static const char *const SCREEN_MARK[EXTRAS_SCREENS] = { "extras_cheats", "extras_unlocks", "extras_driving", "extras_race", "extras_misc" };
/* what the usage counts say a visit opened: the hub and the first two sub-screens are what page 1 was, Driving and Race screen page 2,
 * Miscellaneous page 3, so the counts keep their meaning */
static const UsageScreen SCREEN_USAGE[EXTRAS_SCREENS] = { USAGE_SCREEN_CUSTOMIZE, USAGE_SCREEN_CUSTOMIZE, USAGE_SCREEN_CUSTOMIZE_2,
                                                           USAGE_SCREEN_CUSTOMIZE_2, USAGE_SCREEN_CUSTOMIZE_3 };

/* Open the log folder, Star us and Restore profile defaults, New usage ID: the rows that run something and have no value to change */
static int action_row(int row) { return row == ROW_LOG_FOLDER || row == ROW_STAR || row == ROW_RESET || row == ROW_USAGE_ID; }
static int sharing_of(const PortExtras *e) { return e->usage_data ? 2 : e->update_check ? 1 : 0; }
static int shows_kmh(const PortExtras *e) { return e->units == UNITS_KMH; }

/* port: the switches' words, in extras_menu.h's order */
static const char *const LABEL[EXTRAS_ROWS] = {
    "Explode mode", "Nitro mode", "Turbo mode", "No flip on crash", "Warrior Player Car", "Lunar Gravity",
    "Warrior Rival Car", "Lunar Springs Track",
    "Unlock Level", "Car Colours", "Body shine", "Particle effects",
    "Speed units", "No driving assists", "Dash view mirrors", "Bumper view mirror", "Exterior views police radar", "Police radar beep",
    "Replay cameras in race mode", "Rival car markers", "3D render stats", "Right panel", "Rev counter gauge", "Pedal and steering gauges", "360 Camera", "Ghost car", "Difficulty", "Traffic", "Police", "Police car", "Traffic",
    "Start Screen", "Intro video", "Card badges (track, car)", "On-screen keyboard", "VHS replay", "VHS replay display", "Open the log folder", "Star us on GitHub", "Restore profile defaults", "Statistics", "New usage ID"
};

/* the file key that says whether a row is free in the mode (port_profile_key_free); NULL: in every mode. Unlock Level is config.dat's, shared */
static const char *const ROW_KEY[EXTRAS_ROWS] = {
    "explode", "nitro", "turbo", "no_tumble", "warrior", "lunar_gravity",
    "warrior_rival", "lunar_springs",
    NULL, "extra_liveries", "paint_shine", "sparks",
    "units", "no_assists", "mirrors", "bumper_mirror", "bumper_radar", "no_radar_beep",
    "replay_cameras", "car_markers", "stats_overlay", "dash_box", "tach", "pedals_hud", "follow_camera", "ghost", "difficulty", "traffic_amount", "no_police", "police_car", "single_race_traffic",
    "start", "no_movies", "card_badges", "pad_keyboard", "replay_vhs", "replay_vhs_display", NULL, NULL, NULL, "update_check", NULL
};

/* a switch's field, NULL for the rows with more than two values and the actions */
static int *flag_of(PortExtras *e, int row)
{
    switch (row) {
    case ROW_EXPLODE: return &e->explode;
    case ROW_NITRO: return &e->nitro;
    case ROW_TURBO: return &e->turbo;
    case ROW_NO_TUMBLE: return &e->no_tumble;
    case ROW_SINGLE_TRAFFIC: return &e->single_race_traffic;
    case ROW_WARRIOR: return &e->warrior;
    case ROW_RIVAL: return &e->warrior_rival;
    case ROW_LUNAR: return &e->lunar_springs;
    case ROW_EXTRA_LIVERY: return &e->extra_liveries;
    case ROW_PARTICLES: return &e->particles;
    case ROW_ASSISTS: return &e->no_assists;
    case ROW_BUMPER_MIRROR: return &e->bumper_mirror;
    case ROW_BUMPER_RADAR: return &e->bumper_radar;
    case ROW_RADAR_BEEP: return &e->no_radar_beep;
    case ROW_REPLAY: return &e->replay_cameras;
    case ROW_MARKERS: return &e->car_markers;
    case ROW_STATS: return &e->stats_overlay;
    case ROW_PEDALS: return &e->pedals_hud;
    case ROW_FOLLOW_CAMERA: return &e->follow_camera;
    case ROW_GHOST: return &e->ghost;
    case ROW_MOVIES: return &e->no_movies;
    case ROW_CARD_BADGES: return &e->card_badges;
    case ROW_PAD_KEYBOARD: return &e->pad_keyboard;
    case ROW_REPLAY_VHS_DISPLAY: return &e->replay_vhs_display;
    default: return NULL;   /* Lunar Gravity, Unlock Level, Speed units, Dash box, Difficulty, Traffic, Police, Start Screen, Statistics: more values; the rest are actions */
    }
}

/* port: Unlock Level 1 or more gives the Warrior, as the exe does (extras_apply.c's settle), whatever the switch says:
 * the row shows that, dimmed and with its reason, instead of a switch that goes back by itself */
static int warrior_by_level(int16_t unlock, int row) { return unlock >= 1 && row == ROW_WARRIOR; }

/* port: Lunar Springs Track is level 2's (the rally's): below it the row is dimmed, Off, with its reason */
static int lunar_below_level(int16_t unlock, int row) { return unlock < 2 && row == ROW_LUNAR; }

/* port (dep59 step 4): an edition of the player's own decides the unlocks itself (edition_rules.h): the level (2), the Warrior as the
 * player's car and as the rival (by cars=), and Lunar Springs Track without rusty are held, dimmed with the reason; 1 and the value in
 * `out` (NULL: only the answer). The level holds nothing there. */
static int held_by_edition(const ExtrasMenuOps *o, int row, char out[16])
{
    char scratch[16];
    char *const v = out != NULL ? out : scratch;
    if (o->edition == NULL) return 0;
    if (row == ROW_UNLOCK) return snprintf(v, 16, "%d (edition)", UNLOCK_LEVEL_EDITION), 1;
    if (row == ROW_WARRIOR || row == ROW_RIVAL) return snprintf(v, 16, "%s (edition)", edition_unlocks(o->edition).warrior ? "On" : "Off"), 1;
    if (row == ROW_LUNAR) return snprintf(v, 16, "%s", edition_lunar_springs(o->edition) ? "On (edition)" : "Off (no Lunar)"), 1;
    return 0;
}

static int fixed_by_level(int16_t unlock, int row) { return warrior_by_level(unlock, row) || lunar_below_level(unlock, row); }

/* held by the edition or, in the standard one, by the level */
static int fixed_by_unlocks(const ExtrasMenuOps *o, int16_t unlock, int row)
{
    return o->edition != NULL ? held_by_edition(o, row, NULL) : fixed_by_level(unlock, row);
}

/* port (modes): the mode does not leave the row free: dimmed, its value the mode's */
static int fixed_by_mode(const ExtrasMenuOps *o, int row)
{
    const char *const key = ROW_KEY[row];
    return key != NULL && !port_profile_key_free((Profile)o->profile, key);
}

/* port (online): the host decides the row (it wins over the mode, the edition and the level) */
static int fixed_by_host(const ExtrasMenuOps *o, int row)
{
    if (!o->host_game) return 0;
    if (row == ROW_UNLOCK) return port_session_holds_key("unlock_level");
    if (row == ROW_RESET) return 1;   /* it would empty the player's own saved file of the host's mode */
    if (row == ROW_NO_TUMBLE) return 1;   /* off in network races */
    return ROW_KEY[row] != NULL && port_session_holds_key(ROW_KEY[row]);
}

/* the host's value of a row it decides, of the screens a guest can open (the cheats are all the host's, so theirs does not); "Host's" where its
 * rules do not say (and when none came) */
static void host_value(const ExtrasMenuOps *o, int row, char out[16])
{
    static const char *const DIFFICULTY[3] = { "Easy", "Original", "Hard" };
    const SessionRules *const h = o->host;
    const char *const key = ROW_KEY[row] != NULL ? ROW_KEY[row] : "";
    if (h != NULL && strcmp(key, "extra_liveries") == 0) snprintf(out, 16, "%s (host)", h->liveries ? "On" : "Off");
    else if (h != NULL && strcmp(key, "difficulty") == 0) snprintf(out, 16, "%s (host)", DIFFICULTY[(unsigned)h->difficulty % 3]);
    else snprintf(out, 16, "Host's");
}

/* port (2026-12-10): Start Screen's values go Single player, Multiplayer, Game Mode (the file's names are unchanged) */
static const StartScreen START_ORDER[3] = { START_CENTRAL, START_NETWORK, START_GAME_MODE };

static StartScreen start_stepped(StartScreen now, int step)
{
    int at = 0;
    while (at < 3 && START_ORDER[at] != now) at++;
    return START_ORDER[(at + step + 3) % 3];
}

/* port: the Police row: 0 Off (no_police), 1 Original */
static int police_of(const PortExtras *e) { return e->no_police ? 0 : 1; }

/* port: the installed police cars' numbers, lowest first; how many there are */
static int police_cars(int16_t out[CAR_ADDED_MAX])
{
    const int count = car_registry_cars(out, CAR_ADDED_MAX);
    int police = 0;
    for (int i = 0; i < count; i++)
        if (car_registry_police(out[i])) out[police++] = out[i];
    return police;
}

/* port: the Police car row has nothing to choose with no police car installed: held, Default */
static int fixed_by_cars(int row)
{
    int16_t cars[CAR_ADDED_MAX];
    return row == ROW_POLICE_CAR && police_cars(cars) == 0;
}

/* port: the Police car row's word: an installed car's short name, "Random", else "Default" (also for a car no longer installed, as the race reads it) */
static const char *police_car_word(const char *choice)
{
    if (strcmp(choice, POLICE_LOOK_RANDOM) == 0) return "Random";
    const int car = choice[0] != '\0' ? car_registry_find(choice) : -1;
    return car >= 0 && car_registry_police(car) ? car_registry_piece(car)->short_name : "Default";
}

/* port: Default, Random, then each installed police car, and round again */
static void police_car_stepped(PortExtras *e, int step)
{
    int16_t cars[CAR_ADDED_MAX];
    const int count = police_cars(cars), values = count + 2;
    int at = strcmp(e->police_car, POLICE_LOOK_RANDOM) == 0;
    for (int i = 0; i < count; i++)
        if (strcmp(e->police_car, car_registry_piece(cars[i])->id) == 0) at = i + 2;
    at = (at + step + values) % values;
    snprintf(e->police_car, sizeof e->police_car, "%s", at == 0 ? "" : at == 1 ? POLICE_LOOK_RANDOM : car_registry_piece(cars[at - 2])->id);
}

static void value(PortExtras *e, int16_t unlock, int row, char out[16])
{
    static const char *const START[3] = { "Game Mode", "Multiplayer", "Single player" };   /* by StartScreen; the row's order is START_ORDER */
    static const char *const MIRRORS[4] = { "Inside only", "Hidden", "No reflection", "All" };   /* MirrorsShown's order */
    static const char *const DASH_BOX[4] = { "Map", "Clear map", "Gear lever", "Hidden" };
    static const char *const PAINT_SHINE[3] = { "Off", "Soft", "Full" };   /* PAINT_SHINE_*'s order */
    static const char *const REPLAY_VHS[3] = { "Off", "Soft", "Full" };    /* VHS_*'s order */
    static const char *const DIFFICULTY[3] = { "Easy", "Original", "Hard" };
    static const char *const TRAFFIC[4] = { "Original", "Less", "None", "More" };   /* TRAFFIC_AMOUNT_*'s order */
    static const char *const POLICE[2] = { "Off", "Original" };   /* police_of's order */
    static const char *const GRAVITY[3] = { "Off", "Lunar Springs", "All Tracks" };   /* LunarGravity's order */
    static const char *const SHARING[3] = { "Off", "Only updates", "Usage data" };
    const int *const flag = flag_of(e, row);
    /* port: the movies and radar beep switches read the other way round ("Intro video" and "Police radar beep" On while
     * the mode's file's no_movies / no_radar_beep is 0), so the files keep their meaning */
    const int on = flag != NULL && (flag == &e->no_movies || flag == &e->no_radar_beep ? !*flag : *flag);
    if (warrior_by_level(unlock, row)) snprintf(out, 16, "On (level)");
    else if (lunar_below_level(unlock, row)) snprintf(out, 16, "Off (level 2)");
    else if (row == ROW_PARTICLES) snprintf(out, 16, "%s", on ? "Improved" : "Original");
    else if (row == ROW_REPLAY_VHS_DISPLAY) snprintf(out, 16, "%s", on ? "Fades" : "Always");
    else if (flag != NULL) snprintf(out, 16, "%s", on ? "On" : "Off");
    else if (row == ROW_UNITS) snprintf(out, 16, "%s", shows_kmh(e) ? "km/h" : "mph");
    else if (row == ROW_UNLOCK) snprintf(out, 16, "%d", unlock);
    else if (row == ROW_LUNAR_GRAVITY) snprintf(out, 16, "%s", GRAVITY[(unsigned)e->lunar_gravity % 3]);
    else if (row == ROW_MIRRORS) snprintf(out, 16, "%s", MIRRORS[(unsigned)e->mirrors % 4]);
    else if (row == ROW_TACH) snprintf(out, 16, "%s", e->tach == TACH_HIDDEN ? "Hidden" : "Dial");
    else if (row == ROW_DASH_BOX) snprintf(out, 16, "%s", DASH_BOX[(unsigned)e->dash_box % 4]);
    else if (row == ROW_DIFFICULTY) snprintf(out, 16, "%s", DIFFICULTY[(unsigned)e->difficulty % 3]);
    else if (row == ROW_TRAFFIC) snprintf(out, 16, "%s", TRAFFIC[(unsigned)e->traffic_amount % 4]);
    else if (row == ROW_POLICE) snprintf(out, 16, "%s", POLICE[police_of(e)]);
    else if (row == ROW_POLICE_CAR) snprintf(out, 16, "%s", police_car_word(e->police_car));
    else if (row == ROW_BODY_SHINE) snprintf(out, 16, "%s", PAINT_SHINE[(unsigned)e->paint_shine % 3]);
    else if (row == ROW_REPLAY_VHS) snprintf(out, 16, "%s", REPLAY_VHS[(unsigned)e->replay_vhs % 3]);
    else if (action_row(row)) out[0] = '\0';
    else if (row == ROW_STATISTICS) snprintf(out, 16, "%s", SHARING[sharing_of(e)]);
    else snprintf(out, 16, "%s", START[(unsigned)e->start % 3]);
}

/* port (2026-12-09): Miscellaneous has a small line under each of the two rows of Updates and statistics (the one under Statistics, the one
 * under New usage ID: the ID, or a warning), and (2026-12-12) a blank line under VHS replay parts the two groups. Each is a line of
 * the pitch left blank: only room on the screen, never a row: Up / Down step over them and the pointer finds no band there. */
static const char *heading_of(int row) { return row == ROW_GHOST ? "Time trial" : row == ROW_TRAFFIC ? "Head-to-head" : row == ROW_SINGLE_TRAFFIC ? "Single race" : NULL; }   /* the block a row of Driving starts */
static int before_heading(int row) { return row == ROW_DIFFICULTY || row == ROW_GHOST || row == ROW_POLICE_CAR; }   /* the last row of the block above one */
static int blank_after(int row) { return row == ROW_STATISTICS || row == ROW_REPLAY_VHS_DISPLAY || before_heading(row); }

enum { NONE = -1 };   /* port: no row selected */

typedef struct Page {
    int level;        /* 0 the hub, 1 a sub-screen */
    int screen;       /* the sub-screen open at level 1, and the hub row it came from */
    int16_t selected; /* a row of the level, or its Done or Cancel (done_of, cancel_of) */
    int redraw, armed;
    int released;     /* the buttons seen up since the last click */
    int back_down;    /* the right button is down: going back waits for it to come up */
    int palette_on;   /* the palette is on the display for the page shown; 0: the next draw goes there through black (the screen opening, a sub-screen's way in and back) */
    int32_t rest;
    int result;   /* 1 Done, 0 Cancel / Escape, -1 still running */
    int confirming;   /* port (modes): the Restore row asks for its second Return; moving off the row forgets it */
    PortExtras *e;   /* port: what a held row depends on, for held_row (the screen's own, set as it opens) */
    int16_t *unlock;
    PortExtras snap;   /* the rows as the open sub-screen found them: its Cancel and Escape put them back */
    int16_t snap_unlock;
    PortExtras *kept;   /* what the hub's Cancel puts back: the rows as the screen opened, or as a sub-screen's Done last saved them */
    int16_t *kept_unlock;
} Page;

/* how many rows a level has, which is where its Done sits: Cancel is the one past it */
static int count_of(const Page *p) { return p->level == 0 ? EXTRAS_HUB_ROWS : EXTRAS_SCREEN[p->screen].count; }
static int done_of(const Page *p) { return count_of(p); }
static int cancel_of(const Page *p) { return count_of(p) + 1; }
/* the switch (or action) a row of the level stands for; -1 for a hub row that opens a sub-screen */
static int row_of(const Page *p, int index)
{
    if (p->level == 1) return EXTRAS_SCREEN[p->screen].rows[index];
    return index < EXTRAS_SCREENS ? -1 : HUB_ACTION[index - EXTRAS_SCREENS];
}

/* where a row of the level is drawn: a sub-screen's at the pitch with its blank lines, the hub's apart */
static int y_of(const Page *p, int index)
{
    if (p->level == 0 && index >= EXTRAS_SCREENS) {   /* Restore stands apart: a blank row above it, as Controls Setup's */
        return HUB_ACTIONS_TOP + (index - EXTRAS_SCREENS + (HUB_ACTION[index - EXTRAS_SCREENS] == ROW_RESET)) * HUB_PITCH;
    }
    if (p->level == 0) return HUB_TOP + index * HUB_PITCH;
    int line = index, gap = 0;
    for (int i = 0; i < index; i++) {
        line += blank_after(EXTRAS_SCREEN[p->screen].rows[i]);
        gap += before_heading(EXTRAS_SCREEN[p->screen].rows[i]) ? HEADING_GAP : 0;
    }
    return SCREEN_TOP + line * ROW_PITCH + gap;
}
static int tall_of(const Page *p) { return p->level == 0 ? HUB_PITCH : ROW_TALL; }

/* port: the host, the edition or level, or the mode holds the row */
static int row_fixed(const ExtrasMenuOps *o, int16_t unlock, int row)
{
    return fixed_by_host(o, row) || fixed_by_unlocks(o, unlock, row) || fixed_by_mode(o, row) || fixed_by_cars(row);
}

/* port (2026-12-12): a sub-screen with every row held is held on the hub: it does not open */
static int screen_held(const ExtrasMenuOps *o, int16_t unlock, int screen)
{
    for (int i = 0; i < EXTRAS_SCREEN[screen].count; i++)
        if (!row_fixed(o, unlock, EXTRAS_SCREEN[screen].rows[i])) return 0;
    return 1;
}

/* the word a held screen's hub row says instead: the host's, the mode's or the edition's (no screen is held by the level alone: Unlock Level is not) */
static const char *held_reason(const ExtrasMenuOps *o, int screen)
{
    int host = 0, mode = 0;
    for (int i = 0; i < EXTRAS_SCREEN[screen].count; i++) {
        host += fixed_by_host(o, EXTRAS_SCREEN[screen].rows[i]);
        mode += fixed_by_mode(o, EXTRAS_SCREEN[screen].rows[i]);
    }
    if (host > 0) return "Host's";
    return mode == EXTRAS_SCREEN[screen].count ? "Restomod only" : "Edition";
}

/* port: a row that does nothing on Return or Left / Right: the host, the edition or level, or the mode holds it (it is drawn dimmed, with
 * its reason), or New usage ID has no ID to renew, or it is a sub-screen with every row held. The keys and the pointer go past it, so no row
 * is lit that cannot change */
static int held_row(const Page *p, const ExtrasMenuOps *o, int index)
{
    char id[33];
    const int row = row_of(p, index);
    if (row < 0) return p->level == 0 && index < EXTRAS_SCREENS && screen_held(o, *p->unlock, index);
    const int no_id = row == ROW_USAGE_ID && !(o->usage_id != NULL && o->usage_id(o->ctx, id));
    return row_fixed(o, *p->unlock, row) || no_id;
}

/* the first row of the level that is not held; Done when every one is */
static int first_free(const Page *p, const ExtrasMenuOps *o)
{
    int index = 0;
    while (index < count_of(p) && held_row(p, o, index)) index++;
    return index;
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
    enum { BUTTON_MID = (BUTTONS_Y0 + BUTTONS_Y1) / 2 };
    if (p->selected == done_of(p)) o->pointer_move_to(o->ctx, DONE_X + 20, BUTTON_MID);
    else if (p->selected == cancel_of(p)) o->pointer_move_to(o->ctx, CANCEL_RIGHT - 30, BUTTON_MID);
    else o->pointer_move_to(o->ctx, LABEL_X + 40, y_of(p, p->selected) + tall_of(p) / 2);
}

/* the level shown, in the headless walk's words (tools/menu_walk.sh waits for it) and the usage counts' */
static void arrive(const Page *p)
{
    port_log("mark:screen=%s\n", p->level == 0 ? "extras" : SCREEN_MARK[p->screen]);
    port_usage_screen(p->level == 0 ? USAGE_SCREEN_CUSTOMIZE : SCREEN_USAGE[p->screen]);
}

/* a sub-screen opens: its rows as they are now are kept for its Cancel, and the first row that can change is selected under the pointer */
static void open_screen(Page *p, int screen, const ExtrasMenuOps *o)
{
    p->snap = *p->e;
    p->snap_unlock = *p->unlock;
    p->level = 1;
    p->screen = screen;
    p->palette_on = 0;
    p->selected = (int16_t)first_free(p, o);
    p->confirming = 0;
    p->redraw = 1;
    arrive(p);
    o->sound(o->ctx, CHOSEN);
    pointer_to(p, o);
}

/* back to the hub, on the row that opened the sub-screen; `keep` 0 puts the sub-screen's rows back as they were when it opened */
static void leave_screen(Page *p, int keep, const ExtrasMenuOps *o)
{
    if (!keep) *p->e = p->snap, *p->unlock = p->snap_unlock;
    p->level = 0;
    p->palette_on = 0;   /* port (2026-12-13): the hub and its sub-screens change through black, as the menus do */
    p->selected = (int16_t)p->screen;
    p->confirming = 0;
    p->redraw = 1;
    arrive(p);
    o->sound(o->ctx, CHOSEN);
    pointer_to(p, o);
}

/* the row (or Done, or Cancel) under the pointer: the first band it is in; NONE on nothing */
static int row_at(const Page *p, const ExtrasMenuOps *o)
{
    for (int index = 0; index < count_of(p); index++) {
        const int top = y_of(p, index);
        if (o->pointer_in_rect(o->ctx, 0, WIDE, top, top + tall_of(p))) return held_row(p, o, index) ? NONE : index;   /* port: a held row lights nothing */
    }
    if (o->pointer_in_rect(o->ctx, 0, DONE_X1, BUTTONS_Y0, BUTTONS_Y1)) return done_of(p);
    if (o->pointer_in_rect(o->ctx, CANCEL_X0, WIDE, BUTTONS_Y0, BUTTONS_Y1)) return cancel_of(p);
    return NONE;
}

/* port: what is under the pointer is the selection, and nothing when it is on nothing. The keys take the pointer along (pointer_to), so
 * the row they select is the one under it. */
static void follow(Page *p, const ExtrasMenuOps *o) { select_row(p, row_at(p, o), o); }

/* port: the first key with nothing selected: the first row, and the pointer on it */
static void wake(Page *p, const ExtrasMenuOps *o)
{
    o->pointer_off(o->ctx);
    select_row(p, first_free(p, o), o);
    pointer_to(p, o);
}

/* port: the traffic choice a press leads to, rightwards more of it: None, Less, Original, More and round */
static int traffic_after(int amount, int step)
{
    static const int BY_AMOUNT[4] = { TRAFFIC_AMOUNT_NONE, TRAFFIC_AMOUNT_LESS, TRAFFIC_AMOUNT_ORIGINAL, TRAFFIC_AMOUNT_MORE };
    int at = 0;
    while (at < 3 && BY_AMOUNT[at] != amount) at++;
    return BY_AMOUNT[(at + step + 4) % 4];
}

/* port: the mirrors a press leads to, rightwards more of them: Hidden, Inside only and round (BYTES-829: with the hidden switch, No reflection and All after them) */
static MirrorsShown mirrors_after(MirrorsShown shown, int step)
{
    if (!port_door_mirrors_on()) return shown == MIRRORS_HIDDEN ? MIRRORS_INSIDE : MIRRORS_HIDDEN;
    static const MirrorsShown BY_AMOUNT[4] = { MIRRORS_HIDDEN, MIRRORS_INSIDE, MIRRORS_DOORS_PLAIN, MIRRORS_DOORS };
    int at = 0;
    while (at < 3 && BY_AMOUNT[at] != shown) at++;
    return BY_AMOUNT[(at + step + 4) % 4];
}

/* a switch row changed by `step` (+1 or -1): flags flip, Unlock and Start step through their three values */
static void change(Page *p, PortExtras *e, int16_t *unlock, int step, const ExtrasMenuOps *o)
{
    const int row = row_of(p, p->selected);
    int *const flag = flag_of(e, row);
    if (action_row(row)) return;   /* an action: only Return, Space or a click run it (choose) */
    if (fixed_by_host(o, row) || fixed_by_unlocks(o, *unlock, row) || fixed_by_mode(o, row) || fixed_by_cars(row)) {
        o->sound(o->ctx, MOVED);   /* the host, the level or the mode holds it: nothing to change */
        return;
    }
    if (flag != NULL) *flag = !*flag;
    else if (row == ROW_UNLOCK) *unlock = (int16_t)((*unlock + step + 3) % 3);
    else if (row == ROW_LUNAR_GRAVITY) e->lunar_gravity = (e->lunar_gravity + step + 3) % 3;
    else if (row == ROW_DASH_BOX) e->dash_box = (DashBox)((e->dash_box + step + 4) % 4);
    else if (row == ROW_MIRRORS) e->mirrors = mirrors_after(e->mirrors, step);
    else if (row == ROW_TACH) e->tach = e->tach == TACH_HIDDEN ? TACH_DIAL : TACH_HIDDEN;
    else if (row == ROW_DIFFICULTY) e->difficulty = (e->difficulty + step + 3) % 3;
    else if (row == ROW_TRAFFIC) e->traffic_amount = traffic_after(e->traffic_amount, step);
    else if (row == ROW_POLICE) {
        e->no_police = (police_of(e) + step + 2) % 2 == 0;
    }
    else if (row == ROW_POLICE_CAR) police_car_stepped(e, step);
    else if (row == ROW_BODY_SHINE) e->paint_shine = (e->paint_shine + step + 3) % 3;
    else if (row == ROW_REPLAY_VHS) e->replay_vhs = (e->replay_vhs + step + 3) % 3;
    else if (row == ROW_UNITS) e->units = shows_kmh(e) ? UNITS_MPH : UNITS_KMH;
    else if (row == ROW_STATISTICS) {
        const int to = (sharing_of(e) + step + 3) % 3;
        e->update_check = to > 0, e->usage_data = to == 2;
    } else e->start = start_stepped(e->start, step);
    p->redraw = 1;
    o->sound(o->ctx, CHOSEN);
}

/* a hub row chosen: a sub-screen opens, the log folder and the project's page open outside, Restore asks for its second Return */
static void choose_hub(Page *p, PortExtras *e, int index, const ExtrasMenuOps *o)
{
    const int row = row_of(p, index);
    if (row < 0) open_screen(p, index, o);
    else if (row == ROW_LOG_FOLDER) {   /* port: the log folder opens in the file browser */
        o->sound(o->ctx, CHOSEN);
        if (o->open_log_folder != NULL) o->open_log_folder(o->ctx);
    } else if (row == ROW_STAR) {   /* port: the project's page opens in the browser */
        o->sound(o->ctx, CHOSEN);
        if (o->open_repo != NULL) o->open_repo(o->ctx);
    } else if (row == ROW_RESET && !fixed_by_host(o, row)) {   /* port (modes): on the second Return, since it forgets what was changed in this mode */
        o->sound(o->ctx, CHOSEN);
        if (p->confirming && o->reset_profile != NULL) o->reset_profile(o->ctx, e);
        p->confirming = !p->confirming;
        p->redraw = 1;
    }
}

/* Space, Enter or the left button. A click acts on what is under the pointer and on nothing else. */
static void choose(Page *p, PortExtras *e, int16_t *unlock, int clicked, const ExtrasMenuOps *o)
{
    o->pointer_click(o->ctx);
    if (clicked) select_row(p, row_at(p, o), o);
    if (p->selected == NONE) {
        if (!clicked) wake(p, o);
    } else if (p->selected == done_of(p)) {
        if (p->level == 0) {
            o->sound(o->ctx, CHOSEN);
            o->extras_save(o->ctx, e, *unlock);
            p->result = 1;
        } else {   /* port (2026-12-12): saved at once, so that leaving the hub by Cancel or Escape keeps what was kept here */
            leave_screen(p, 1, o);
            o->extras_save(o->ctx, e, *unlock);
            *p->kept = *e, *p->kept_unlock = *unlock;
        }
    } else if (p->selected == cancel_of(p)) {
        if (p->level == 0) {
            o->sound(o->ctx, CHOSEN);
            p->result = 0;
        } else leave_screen(p, 0, o);
    } else if (p->level == 0) {
        choose_hub(p, e, p->selected, o);
    } else if (row_of(p, p->selected) == ROW_USAGE_ID) {   /* port: on the second Return, and only with an ID to leave behind */
        char id[33];
        o->sound(o->ctx, CHOSEN);
        if (o->usage_id != NULL && o->usage_new_id != NULL && o->usage_id(o->ctx, id)) {
            if (p->confirming) o->usage_new_id(o->ctx);
            p->confirming = !p->confirming;
            p->redraw = 1;
        }
    } else {
        change(p, e, unlock, 1, o);
    }
}

static void step(Page *p, uint16_t k, PortExtras *e, int16_t *unlock, const ExtrasMenuOps *o)
{
    const int done = done_of(p), cancel = cancel_of(p);
    if (k == ESCAPE) {   /* a sub-screen's Escape is its Cancel; the hub's leaves the visit */
        o->sound(o->ctx, CHOSEN);
        if (p->level == 1) leave_screen(p, 0, o);
        else p->result = 0;
    } else if (k == PAGE_DOWN) {
        return;   /* there are no pages */
    } else if (p->selected == NONE) {
        if (k == UP || k == DOWN || k == LEFT || k == RIGHT) wake(p, o);
    } else if (k == UP || k == DOWN) {
        o->pointer_off(o->ctx);
        /* port: a carousel (the menus' rule): Down runs the rows, then Done, then Cancel, then round to the first row, and Up climbs back
         * the same way. */
        const int stops = cancel + 1;
        int to = p->selected;
        to = k == DOWN ? (to + 1) % stops : (to + stops - 1) % stops;
        for (int tries = 0; tries < done && to < done && held_row(p, o, to); tries++)   /* port: past the held rows */
            to = k == DOWN ? (to + 1) % stops : (to + stops - 1) % stops;
        select_row(p, to, o);
        pointer_to(p, o);
    } else if ((k == LEFT || k == RIGHT) && p->selected >= done) {
        /* port: along the bottom the arrows swap Done and Cancel */
        o->pointer_off(o->ctx);
        select_row(p, p->selected == done ? cancel : done, o);
        pointer_to(p, o);
    } else if ((k == LEFT || k == RIGHT) && p->level == 1) {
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
        if (flag_of(e, row) != NULL && !action_row(row)) flags++, on += row == ROW_WARRIOR && warrior_by_level(unlock, row) ? 1 : row == ROW_RADAR_BEEP ? *flag_of(e, row) == 0 : *flag_of(e, row) != 0;   /* the beep reads On while muted is 0 */
    }
    if (screen == SCREEN_CHEATS) {
        on += e->lunar_gravity != 0;
        snprintf(out, 24, on == 0 ? "No cheats on" : on == 1 ? "1 cheat on" : "%d cheats on", on);
    } else if (screen == SCREEN_UNLOCKS) snprintf(out, 24, "Level %d", unlock);
    else if (screen == SCREEN_DRIVING) {
        static const char *const DIFFICULTY[3] = { "Easy", "Original", "Hard" };
        snprintf(out, 24, "%s, %s", shows_kmh(e) ? "km/h" : "mph", DIFFICULTY[(unsigned)e->difficulty % 3]);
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
    for (int index = 0; index < count_of(p); index++) {
        char v[24] = "";   /* a hub row's summary is longer than a value */
        const int row = row_of(p, index);
        const int lit = p->selected == index;
        const int y = y_of(p, index);
        if (heading_of(row) != NULL) block_heading(o, heading_of(row), y - HEADING_UP);   /* port: in the blank line */
        if (row < 0 && held_row(p, o, index)) {   /* a sub-screen with nothing to change: its reason, no triangle */
            ui_list_row(&list, EXTRAS_SCREEN[index].name, held_reason(o, index), LABEL_X, VALUE_RIGHT, y, UI_ROW_DIM);
            continue;
        }
        if (row < 0) {   /* a sub-screen's row on the hub */
            summary(e, unlock, index, v);
            ui_list_row(&list, EXTRAS_SCREEN[index].name, v, LABEL_X, VALUE_RIGHT, y, lit ? UI_ROW_LIT : UI_ROW_PLAIN);
            row_arrow(o, lit, y);
            continue;
        }
        if (fixed_by_host(o, row)) host_value(o, row, v);
        else if (!held_by_edition(o, row, v)) value(e, unlock, row, v);
        if ((row == ROW_RESET || row == ROW_USAGE_ID) && lit && p->confirming) snprintf(v, sizeof v, o->pad_last != NULL && o->pad_last(o->ctx) ? "A again" : "Return again");
        const int held = held_row(p, o, index);
        ui_list_row(&list, LABEL[row], v, LABEL_X, VALUE_RIGHT, y, lit ? UI_ROW_LIT : held ? UI_ROW_DIM : UI_ROW_PLAIN);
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
    for (int i = 0; i < count_of(p); i++) {
        if (row_of(p, i) == ROW_STATISTICS) control = i;
        if (row_of(p, i) == ROW_USAGE_ID) usage_id = i;
    }
    const int has = o->usage_id != NULL && o->usage_id(o->ctx, id);
    small_text(o, STYLE_DIM, SAYS[sharing_of(e)], LABEL_X, y_of(p, control) + ROW_PITCH);
    if (has || e->usage_data) {
        snprintf(line, sizeof line, "Usage ID: %s", has ? id : "none yet");
        text(o, STYLE_DIM, line, LABEL_X, y_of(p, usage_id) + ROW_PITCH);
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
    draw_rows(p, e, unlock, o);
    draw_usage(p, e, o);
    /* the bottom row's Done and Cancel: the exe's Options look, both always drawn (lit when selected, dark
     * otherwise) the way Options' rows paint their labels. The art replaces the flat panel and the words. Names are
     * capitalised as OPTIONS.QFS ships them -- shape_bank_find uses memcmp, so the lowercase spellings miss. */
    o->blit_own(o->ctx, o->shape(o->ctx, bank, p->selected == done_of(p) ? "Donl" : "Dond"));
    o->blit_own(o->ctx, o->shape(o->ctx, bank, p->selected == cancel_of(p) ? "Canl" : "Cand"));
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

/* the screen's edits against what Cancel would put back: a window close would lose the difference (only config.dat is saved on a close) */
static int extras_unsaved(const void *ctx)
{
    const Page *p = ctx;
    return memcmp(p->e, p->kept, sizeof *p->e) != 0 || *p->unlock != *p->kept_unlock;
}

int extras_menu_run(PortExtras *e, int16_t *unlock, int32_t bank, const ExtrasMenuOps *o)
{
    PortExtras input = *e;
    int16_t input_unlock = *unlock;
    /* port: nothing selected until the pointer is on a row or a key is pressed. Not released: the click that opened it
     * may still be down */
    static Page p;   /* the snapshot of a sub-screen's rows is a PortExtras: not on the stack, the web build's is 64 KB */
    memset(&p, 0, sizeof p);
    p.selected = NONE, p.redraw = 1, p.result = -1, p.e = e, p.unlock = unlock, p.kept = &input, p.kept_unlock = &input_unlock;
    input_close_unsaved(extras_unsaved, &p), input_close_backdrop(1);
    arrive(&p);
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
        /* port: the right button goes back, as on the other menus, on its release: the menu this screen returns to then finds it up */
        if (buttons == RIGHT_BUTTON && p.released) p.back_down = 1, p.released = 0;
        o->pointer_activate_if_moved(o->ctx);
        const uint16_t k = (uint16_t)o->key(o->ctx);
        const int clicked = buttons == LEFT_BUTTON && p.released;
        if (buttons == 0 && p.back_down) p.back_down = 0, step(&p, ESCAPE, e, unlock, o);
        else if ((k == SPACE || k == ENTER || clicked) && p.armed) choose(&p, e, unlock, clicked, o);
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
    input_close_unsaved(NULL, NULL), input_close_backdrop(0);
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
