/* A link race's input exchange (004394dc's poll, 00439b24's store, 004397f4's take and the transport's wait;
 * 004395cc's rounds and 004109e4's schedule as they come in): what the drive does with the link each tick, with no
 * window, no clock of its own and no state of its own (the caller's, by pointer), so a test can run it once per machine. */
#ifndef TNFS_RACE_LINK_H
#define TNFS_RACE_LINK_H

#include "game/race/hud.h"
#include "game/race/input_queue.h"
#include "game/race/race_schedule.h"
#include "game/race/race_state.h"

#include <stdint.h>

/* A link game's race (the front end's glue): the humans race each other's
 * cars, this machine at its slot, the inputs going round as the original
 * sends them (00445e00) and coming in through track_viewer_drive_message.
 * Set before a track_viewer_drive, which takes it once; none races alone. */
typedef struct TrackViewerLink {
    int32_t humans;                     /* 004fb7e0 (004f81d2): the machines' cars, first in the field */
    int32_t slot;                       /* 004fbb08: this machine's car */
    int32_t host;                       /* 004fbb0c */
    /* 004275f8's link start: 00410c18(2), 00410d80 (004fbac8, the queue's wait, to *wait_ticks), then 004273d0:
     * this machine's entry (its name filled in) to the host, and the host's setup back: each slot's entry at
     * 004fb7fa + 0x4b x slot (a RaceEntry apart), the humans' names to `names` (0052ad44, NULL: none kept);
     * *seed is 004fb7f4 and *flags 004fb7d8, written to the setup before (this machine's) and read back after
     * (the host's) */
    const uint8_t *(*exchange)(const RaceEntry *own, uint8_t *names, int32_t *wait_ticks, uint32_t *seed,
                               uint32_t *flags);
    void (*send)(int32_t to, const int16_t *words, int32_t size);  /* 00445e00 */
    void (*service)(void);              /* 00475c14(0): the transport's */
    int32_t (*wait)(int32_t stage);     /* 00410c18: nonzero when all came */
    int16_t (*slot_of)(uint32_t link);  /* 0044659c */
    void (*sync)(void);                 /* 004104d0 */
    void (*host_ready)(void);           /* 00446284 */
    void (*deadline)(int32_t ticks);    /* 00410b7c */
    int16_t (*any_ready)(void);         /* 004109b4 */
    void (*chat)(void);                 /* 0040a5d8 */
    int16_t *stage_flag;                /* 0050a5b6, the link's: the stage the host sent */
    int16_t *lost;                      /* 0052b314, the link's: the game dropped */
    int16_t *stand_ins;                 /* 004f829e, the link's: the kind word, then each player's stand-in */
    void (*drop)(int16_t player);       /* 004463ec */
    /* While the race runs: its queues (004faa7c), records (0051cc54) and 0041019c, for the link's own handlers
     * (004460cc's lost link, 004463ec, kind 10); all NULL after */
    void (*racing)(InputQueue *queues, PlayerRecord *records, void (*stand_in)(int16_t player));
    const int16_t *lost_guests;         /* port: per player, 1 for a guest the host gave up: not stood back in by the next segment's start (NULL: none) */
} TrackViewerLink;

/* A link race's tick, the drive's words it reads and writes (drive_input.h's DriveInput, drive_run.c's run) */
typedef struct {
    InputQueue *queues;                /* 004faa7c */
    int16_t *stand_in_block;           /* 004f829e: the kind word, then each player's stand-in (the link's) */
    const TrackViewerLink *link;
    int32_t *ticks;                    /* the tick's clock (004bb8e0's role): twice the ticks taken */
    int32_t *store_clock;              /* 004fb7a0: the host's store steps it */
    int32_t *late;                     /* 004fb790: a client's polls sent */
    int32_t *timer;                    /* 004bb8d8 */
    HudState *hud;                     /* 004f9a8c / 004f9a94 / 004f9a98: the network notices */
    int32_t *notice_on, *notice_until; /* 004fb7a8, 004fb7a4 */
    void *ctx;                         /* read_word's */
    uint32_t (*read_word)(void *ctx);  /* 0043915c: this machine's word for the tick */
    int32_t (*read_fine)(void *ctx);   /* port (wheel fine steering): the wheel's value for that word, or FINE_NONE (NULL: none) */
    uint32_t (*now_ms)(void);          /* the wait's clock */
    void (*sleep_ms)(uint32_t ms);     /* the wait's sleep */
} RaceLinkTick;

/* One tick's word for this machine (in->link->slot) from read_word, polled
 * into the queue: to the host, or on the host into its queue and round to the
 * others with every human's (00439b24). Each human's word is taken, waiting on
 * the transport for one not in yet; the others' go to race->inputs. */
uint32_t race_link_tick(const RaceLinkTick *in, RaceState *race);

/* The words a link race's messages write (drive_run.c's run) */
typedef struct {
    const TrackViewerLink *link;
    InputQueue *queues;                /* 004faa7c */
    int32_t *late;                     /* 004fb790 */
    int32_t *w4fb78c;                  /* 004fb78c */
    int32_t *replay_due;               /* 004c5598 */
    RaceScheduled *sched;              /* 004f8100: RACE_SCHEDULE_SLOTS */
} RaceLinkMessage;

/* A message of a running link race: kind 2 a round of inputs (004395cc), kind 3 the schedule (004109e4) */
void race_link_message(const RaceLinkMessage *m, const RaceState *race, int16_t kind, uint32_t from, const uint8_t *data,
                       int32_t size);

#endif
