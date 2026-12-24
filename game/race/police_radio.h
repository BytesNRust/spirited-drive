/* port (pursuit): what the police say on their radio about one racer's chase (rule 11): one notice for each event and, with nothing new, a
 * comment every fifteen seconds. It only watches the race: nothing in the race reads it, and it takes no random numbers. */
#ifndef TNFS_POLICE_RADIO_H
#define TNFS_POLICE_RADIO_H

#include "game/race/race_state.h"

typedef enum {   /* the later, the sooner it is said when several wait */
    RADIO_NOTHING,
    RADIO_COMMENT, RADIO_CHASE, RADIO_BACKUP, RADIO_HELICOPTER, RADIO_ROADBLOCK, RADIO_SPIKES, RADIO_FLAT, RADIO_LOST, RADIO_TICKET, RADIO_ARREST,
    RADIO_LINES
} RadioLine;

enum {
    RADIO_COMMENT_TICKS = 900,   /* race->tick goes two a step: fifteen seconds */
    RADIO_GAP_TICKS = 240,       /* from one line to the next: four seconds */
    RADIO_STALE_TICKS = 480      /* a notice that waited this long is not said any more */
};

typedef struct {
    int32_t tick;                       /* the last one watched */
    int32_t said;                       /* and of the last line */
    int32_t heard[RADIO_LINES];         /* when each notice came up; -1 none waits */
    int32_t racer;                      /* whose chase, -1 none yet */
    uint16_t chased, sent, across, strips;   /* as they were: the patrols by bits */
    uint8_t flat, flying, tickets, escapes, arrested;
} PoliceRadio;

void police_radio_reset(PoliceRadio *radio);
/* Once a frame: the line to say now about the racer, RADIO_NOTHING most of the time. A race that went back, and another racer, start afresh. */
RadioLine police_radio_step(PoliceRadio *radio, const RaceState *race, int32_t racer);

#endif
