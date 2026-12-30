/* port: the port's own extras (the mode's file): the cheat codes as switches that last, and the handful of
 * things the original never offered as options. Kept apart from config.dat, which the game owns. */
#ifndef TNFS_PORT_EXTRAS_H
#define TNFS_PORT_EXTRAS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum { START_GAME_MODE = 0, START_NETWORK = 1, START_CENTRAL = 2 } StartScreen;

/* The speed's units, and the distances (miles or km) and the cockpit's dial with them: the player's choice, mph until it is made (the port has no
 * languages, so the exe's German km/h is not a default; an older file's `units=language` reads as mph). */
typedef enum { UNITS_MPH = 0, UNITS_KMH = 1 } SpeedUnits;

/* The dash's box under the right vent, where the exe puts the map (M hides it) and, with the map hidden, the gear
 * lever for a gear change. DASH_BOX_MAP is the exe's; DASH_BOX_CLEAR (#417) is its map with no box in the outside views; DASH_BOX_LEVER keeps the lever in the box all the time and shows
 * the gear (no map); DASH_BOX_HIDDEN is the dash unbroken, the box only while changing gear. M shows the map from
 * either and goes back to the chosen mode. */
typedef enum { DASH_BOX_MAP = 0, DASH_BOX_CLEAR = 1, DASH_BOX_LEVER = 2, DASH_BOX_HIDDEN = 3 } DashBox;
/* #417, Restomod's Race screen: the outside views' rev counter shown or left out */
typedef enum { TACH_DIAL = 0, TACH_HIDDEN = 1 } TachStyle;
/* the mirrors in the race: the inside one alone (the original's), none at all, or with the door mirrors of a car whose wide dash art has them, their glass plain or reflecting */
typedef enum { MIRRORS_INSIDE = 0, MIRRORS_HIDDEN = 1, MIRRORS_DOORS_PLAIN = 2, MIRRORS_DOORS = 3 } MirrorsShown;
/* BYTES-829: the door mirrors (the two DOORS values) are offered to nobody while one car has their art; TNFS_DOOR_MIRRORS=1 brings them back to try them */
int port_door_mirrors_on(void);

/* port: Customize Spirited Drive's Lunar Gravity: where the moon's pull applies (lunar_springs.h's lunar_gravity_active) */
typedef enum { LUNAR_GRAVITY_OFF = 0, LUNAR_GRAVITY_SPRINGS = 1, LUNAR_GRAVITY_ALL = 2 } LunarGravity;

enum { CAR_PAINT_SLOTS = 12, PAINT_OWN = 0, PAINT_SECOND = 1, PAINT_CATALOGUE = 2 };   /* cars 0..11 (11 the Warrior) */

enum { PAINT_SHINE_OFF, PAINT_SHINE_SOFT, PAINT_SHINE_FULL };
/* replay_vhs: a video tape's look and sound over a replay (viewer/replay_vhs.h) */
enum { VHS_OFF, VHS_LIGHT, VHS_STRONG };

typedef struct {
    int warrior, explode, nitro, turbo;   /* 0/1: CONCEPTCAR, ...; mirror, rally and Lost Vegas come from the unlock level
                                           * (unlock_level.h), as in the exe: an older file's mirror/rally/vegas keys are not read */
    int replay_cameras, warrior_rival, no_movies, no_assists;   /* 0/1 */
    int bumper_mirror, bumper_radar;   /* 0/1: the rear-view mirror and the radar detector in the bumper view, under
                                        * the scoreboard (F1 / F2 turn them over in a race) */
    int variant_time; /* 0/1: the time of day offered with Mirror or Rally (fam_mirror.h), which the original hides */
    int stats_overlay;  /* 0/1: the race's stats overlay (F12 turns it in a race); off */
    int car_markers;    /* 0/1: the coloured triangles over the rival cars (F6 turns them in a race); On, the exe's */
    StartScreen start;                                          /* START_GAME_MODE */
    SpeedUnits units;                                           /* UNITS_MPH */
    int lunar_springs;  /* 0/1: the rally on Rusty Springs runs the cut moon track's textures and picture (lunar_springs.h).
                         * Last, so the positional initialisers above keep their meaning. */
    DashBox dash_box;   /* DASH_BOX_MAP */
    TachStyle tach;     /* TACH_DIAL */
    MirrorsShown mirrors;   /* MIRRORS_INSIDE */
    int movies_wide;    /* 0/1: on a wide screen a movie fills its width (the picture scaled up, its top and bottom cropped, tgv_wide.h);
                         * 0 the exe's look, the 4:3 frame in the middle. On. Last, as above. */
    int follow_camera;  /* 0/1: every camera follows the car's heading, the road behind drawn (race_follow.h); 0 the exe's.
                         * Off. Last, as above. */
    int extra_liveries;   /* 0/1: the car colours (the CUSTOMIZE switch; the key keeps its old name): every car offers its catalogue paints
                         * (car_paint.h) and, with the port.cfg psx_dir's files, the console version game's second livery (car_livery.h); the
                         * player's pick is car_paint, the rivals' are drawn from the race's seed; off, the exe's colours. Last, as dash_box. */
    uint8_t car_paint[CAR_PAINT_SLOTS];   /* the player's paint per car (the car showcase's Color box): PAINT_OWN 0 the car's own colour,
                                           * PAINT_SECOND 1 the console version livery, PAINT_CATALOGUE + k the k-th catalogue paint
                                           * (car_paint.h). Written as car_paint=<one hex digit a car>. */
    int reverse;        /* 0/1: a circuit driven the other way round (tri_reverse.h: the file's nodes run backwards at load);
                         * 0 the exe's. Off. Last, as car_paint. */
    int lunar_gravity;  /* LunarGravity: a third of the pull and two thirds of the grip (track_gravity.h) on the moon's race alone
                         * (lunar_springs.h) or on every track; LUNAR_GRAVITY_OFF the exe's gravity and grip, the default in every mode.
                         * An older file's 1 meant the moon's race alone, and still does. Last, after reverse. */
    int difficulty;     /* 0 Easy, 1 Original, 2 Hard (difficulty.h): the rivals', the police's and the traffic's together; 1 the exe's. Last,
                         * after lunar_gravity. */
    int rally_gravel;   /* 0/1: the rally rolls on gravel (rally_gravel.h): a gravel noise all along, and dust from the desert's tyres; 0 the
                         * exe's. Off. Last, after lunar_gravity. */
    int unlock_level;   /* 0..2: Restomod's own unlock level (unlock_level.h), 2 its default; the other modes keep config.dat's, as the exe,
                         * and never read this. Last, after update_check. */
    int usage_data;     /* 0/1: usage statistics v2's switch as the Customize Spirited Drive screen holds it while open; NOT in the mode's files: it is the machine's,
                         * kept in usage.cfg (port_usage.h), read before the screen and written on Done */
    int update_check;   /* 0/1: THE switch for the update check (one request to our API at start, platform/update.h) and the three anonymous one-shot counters (port_stats.h); On; the EXTRAS row reads "Updates and statistics". Last, after rally_gravel. */
    int card_badges;    /* 0/1: Restomod's cards in Control Central carry what the player set (the track card's words, the car card's ABS / TC /
                         * colour badges); Customize Spirited Drive's Card badges. On. Last, after update_check. */
    int pad_keyboard;   /* 0/1: the on-screen keyboard (the name box's, the chat's, the address boxes') opens when the last input was a pad's; Customize Spirited Drive's
                         * On-screen keyboard. On. Off: no keyboard shows, the typed keys and the pad's menu-button fallback work as before. Last, after card_badges. */
    int pedals_hud;     /* 0/1: the race shows what the game gets from the pedals and the wheel (pedals_hud.h). Off; Restomod's own. */
    int paint_shine;    /* PAINT_SHINE_*: Customize Spirited Drive's Body shine, the envmap's strength on the cars' paint (body_shine 4); glass and lamps as they are.
                         * Restomod's own, Off in the other modes. Full. Last, after pad_keyboard. */
    int replay_vhs_display;   /* Customize's VHS replay display: 0 Always, 1 Fades (the tape's label and time go a few seconds into playing). Restomod's own, Always. */
    int replay_vhs;     /* VHS_*: Customize Spirited Drive's VHS replay (Off / Soft / Full). Off. Restomod's own, Off in the other modes; replays only. */
    int no_police;      /* 0/1: the head-to-head without its police car (race_field_settings). Restomod's own. Last, after paint_shine. */
    int pursuit;        /* 0/1: the head-to-head with five police cars (race_field_pursuit). Restomod's own. */
    int traffic_amount; /* TRAFFIC_AMOUNT_*: the head-to-head's traffic, Original (the default), Less, None or More. Restomod's own. */
    int single_race_traffic; /* 0/1: a single race on a stage track takes traffic, and its police; 0 the exe's. Restomod's own. */
    char police_car[33];   /* MOD_INI_ID_MAX + 1 bytes: the added car the police look like: "" Default (the original's), "random", or its id (police_look.h). Restomod's own. Last. */
    int no_radar_beep;  /* 0/1: the radar detector's beep left out, its lights as before; 0 the exe's. Restomod's own. After police_car. */
    int no_tumble;      /* 0/1: a cheat, the player's car takes every hit as a soft one and never tumbles (car_walls.c, car_collide.c); free in every
                         * mode, off in a network race. Last. */
    int particles;      /* 0/1: Customize Spirited Drive's Particle effects as the screen holds it while open (Original / Improved); NOT this file's: it is
                         * port.cfg's sparks and exhaust_vapour together, which the screen's glue reads and writes. */
    int ghost;          /* 0/1: PortSettings' ghost as the Customize Spirited Drive screen holds it while open; NOT written by port_extras_save */
} PortExtras;

/* the player's paint choice for `car` as the mode's file has it (PAINT_OWN for a car without a slot), and its write back: false
 * when the file does not take it */
int port_extras_car_paint(int car);
bool port_extras_set_car_paint(int car, int paint);

/* A record filed under these marks is not the normal one; the marks are what a race is tagged with. */
#include "game/sys/extras_marks.h"  /* EXTRAS_MARK_NITRO 1, _EXPLODE 2, _TURBO 4 */

PortExtras port_extras_defaults(void);
/* "key=value" per line; unknown keys and out-of-range values are ignored (the default stays). */
PortExtras port_extras_parse(const char *text, size_t size);
/* Writes the text form, NUL-terminated; returns its length, or 0 when it does not fit. */
size_t port_extras_format(const PortExtras *e, char *out, size_t size);
/* The extras of the mode in use: its table's values, with what its file says for what is free in it. */
/* one key=value over a PortExtras */
void port_extras_take(void *to, const char *key, const char *value);
PortExtras port_extras_load(void);
/* mode `profile`'s, whichever mode is in use (port_settings_of_profile's twin) */
PortExtras port_extras_of_profile(int profile);
/* in the file of the mode in use, what differs from its values and is free in it */
bool port_extras_save(const PortExtras *e);
enum { PORT_EXTRAS_TEXT_MAX = 1024 };
/* The cheats that make a race's time an advantage one: NITRO 1, EXPLODE 2, TURBO 4. */
uint32_t port_extras_cheat_marks(const PortExtras *e);
/* port: the two switches a race turns with a key (F12 the stats overlay, F6 the car markers). A race starts with the
 * saved value, and a key in the race writes the new one back to the mode's file. */
typedef enum { RACE_SWITCH_STATS = 0, RACE_SWITCH_MARKERS = 1 } RaceSwitch;
/* port: the dash box's mode a race starts with, as the mode's file has it */
DashBox port_extras_dash_box(void);
TachStyle port_extras_tach(void);
int port_extras_race_on(RaceSwitch which);                      /* 0/1 as the mode's file has it */
bool port_extras_set_race_switch(RaceSwitch which, int on);     /* the file as it is, that switch set */
/* 1 when the speeds, distances and the cockpit's dial are in km/h: the player's choice. */
/* Particle effects: the screen's one switch over port.cfg's picture keys (sparks, exhaust_vapour, spray_v4, rally_spray). On only with all of them; set writes all of them. */
struct PortSettings;
int port_particles_on(const struct PortSettings *s);
void port_particles_set(struct PortSettings *s, int on);

int speed_units_kmh(SpeedUnits units);

#endif
