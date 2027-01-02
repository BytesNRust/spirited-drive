/* Control Central's (00432ff4) frame, shared by its parts. */
#ifndef TNFS_CENTRAL_RUN_H
#define TNFS_CENTRAL_RUN_H

#include "game/frontend/central.h"

enum {
    CC_OPPONENT, CC_CAR, CC_TRACK, CC_RACE_TYPE, CC_RACE, CC_OPTIONS, CC_CHAT, CC_CANCEL, CC_NONE, CC_PLAYERS,
    CC_INVITE,   /* port (online): the INVITE... button (central_invite.h), the pointer's only */
    CC_ITEMS
};

/* the art banks' slots (004bafc0..) and the art's last values' (004bafb4..) */
enum { ART_TRACK, ART_RACE, ART_CAR, ART_OPPONENT, ART_CENTRAL, ART_ANI, ART_PANEL };
enum { WAS_OPPONENT, WAS_RACE, WAS_TRACK, WAS_CAR, WAS_M, WAS_R };

typedef struct CentralRun {
    ControlCentralState *st;
    const ControlCentralOps *ops;
    int16_t item;            /* esp+504 */
    int32_t sub;             /* esp+4f4: 1 the left arrow, 2 the right one */
    int32_t redraw;          /* esp+508 */
    int32_t banner_shown;    /* port: CHEATS ENABLED drawn on the frame (central_banner.h) */
    int32_t first;           /* esp+50c */
    int32_t panel;           /* esp+4fc: the players' panel drawn again */
    int32_t keys_armed;      /* esp+514 */
    int32_t buttons_armed;   /* esp+4f8 */
    int32_t done;            /* esp+4d4 */
    int16_t result;          /* esp+510 */
    int32_t changed;         /* esp+4e8 */
    int32_t blink_ticks;     /* esp+4cc */
    int32_t blink;           /* esp+4c8 */
    int32_t tick_sum;        /* esp+4d8 */
    int16_t track_was;       /* esp+4e4 */
    int16_t race_was;        /* esp+4e0 */
    int16_t players_was;     /* esp+4d0 */
    int32_t answer;          /* esp+500 */
    int16_t intro_key;       /* port: the first key down in the link game's opening animation, for the first turn (central_first_key) */
    const uint8_t *pal;      /* esp+4c0: central.qfs's !pal */
    uint8_t palette[0x300];  /* esp+0 */
} CentralRun;

/* port (dep59 step 4): the edition in use (ControlCentralState.edition), NULL for the standard one */
const Edition *central_edition_of(const ControlCentralState *st);

/* the pointer's places, by item (004baed0, 004baee4) */
extern const int16_t CENTRAL_X[CC_ITEMS], CENTRAL_Y[CC_ITEMS];
/* a tournament's car by track (004baef8) */
extern const int16_t CENTRAL_TOURNAMENT_CAR[10];

void central_move(CentralRun *r);                  /* the pointer to the item's place */
void central_load(CentralRun *r);                  /* central.inv, central.qfs, ani.qfs and the panel, !pal */
void central_palette(CentralRun *r);               /* 00463e08 with !pal */
void central_laps(CentralRun *r);                  /* the laps by difficulty and track */
void central_follow(CentralRun *r);                /* 00433301..00433ad9: the pointer picks the item */
void central_after_follow(CentralRun *r);          /* 00433ad9..00433cc6 */
void central_draw(CentralRun *r);                  /* 00433cd5..00434b54 */
/* the player's card and the rival card as central_draw draws them (port, dep59: an added car's from its pictures) */
void central_car_art(CentralRun *r);
/* the track card: the CD's picture for the track, or an added track's own (load_track_card), with the card's top corners */
void central_track_art(CentralRun *r);
void central_opponent_art(CentralRun *r);
void central_race_art(CentralRun *r);   /* the race type's card */
void central_changed(CentralRun *r);               /* 00434b69..00434c88 */
void central_cheats(CentralRun *r);                /* 00434cdf..00434ff8 */
int central_select(CentralRun *r);                 /* 00435120..004360bc; 1 to return the frame's result */
void central_keys(CentralRun *r, int16_t key);     /* 004360df..0043700e */
/* port: the link game's opening animation (about 1.5 s) read no key, and the net service pumps the events it waits on, so a key tapped and
 * let go in it was lost (an original bug, fixed in every mode). central_intro_key, on each wait of the animation, keeps the first key it
 * reads down; central_first_key gives the key read on the screen's turn, or the kept one when none is down then, and drops the kept one. */
void central_intro_key(CentralRun *r);
int16_t central_first_key(CentralRun *r, int16_t key);
/* Escape's and Cancel's question before leaving (a tournament's, or a link game's): 1 to leave */
int central_may_leave(CentralRun *r);
/* port: 1 when the tournament card is shown (ControlCentralState.cups) */
int central_cups_on(const ControlCentralState *st);
/* port: the track and the car brought into the card's entry, after anything that may have left them out of it */
int central_cups_lists(const CentralRun *r, int track);   /* 1 when the entry shown has `track` to select */
void central_cups_fit(CentralRun *r);
/* the card on one of the original's class tournaments takes the track's class (BYTES-1290) */
void central_cups_follow(CentralRun *r);
/* the car `direction` on among those the entry takes; 0: the one picked when it takes it */
void central_cups_car(CentralRun *r, int direction);
/* the track one on (`direction` 1) or back (-1): the entry's for a tournament of the port's, else the original's step (track_forward /
 * track_backward) */
void central_track_step(CentralRun *r, int direction);
void central_opponent_up(CentralRun *r, int mouse);
void central_opponent_down(CentralRun *r, int mouse);
void central_car_start(ControlCentralState *st);   /* 00432ff4's player car at the start: 11 goes to 0 */
void central_track_start(ControlCentralState *st);   /* port (dep59 step 4): an edition's track at the start: one it does not list, its first */
void central_car_up(CentralRun *r);
void central_car_down(CentralRun *r);

#endif
