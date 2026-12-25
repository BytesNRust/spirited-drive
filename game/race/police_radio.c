#include "game/race/police_radio.h"

#include "game/race/pursuit.h"

#include <stdio.h>
#include <string.h>

enum { ARRESTED = UINT16_MAX };   /* pursuit.stopped of a racer taken away */

void police_radio_reset(PoliceRadio *radio)
{
    *radio = (PoliceRadio){ 0 };
}

/* the race as it is, of the racer's: the patrols by bits */
static PoliceRadio watched(const RaceState *race, int32_t racer)
{
    PoliceRadio now = { .tick = race->tick, .racer = racer + 1 };
    for (int i = 0; i < RACE_CARS; i++) {
        const uint16_t bit = (uint16_t)(1u << i);
        if (race->pursuit.target[i] == racer + 1) now.chased |= bit;
        if (race->pursuit.sent[i] != racer + 1) continue;
        now.sent |= bit;
        if (race->pursuit.block[i] == BLOCK_ACROSS) now.across |= bit;
        if (race->pursuit.strips[i].laid) now.strips |= bit;
    }
    now.flat = race->pursuit.flat[racer];
    now.flying = race->pursuit.helicopter.flying && race->pursuit.helicopter.racer == racer + 1;
    now.tickets = race->pursuit.tickets[racer];
    now.escapes = race->pursuit.escapes[racer];
    now.arrested = race->pursuit.stopped[racer] == ARRESTED;
    return now;
}

static void forget(PoliceRadio *radio) { memset(radio->heard, 0xff, sizeof radio->heard); }

static void hear(PoliceRadio *radio, const PoliceRadio *was)
{
    const int32_t tick = radio->tick;
    if (radio->escapes != was->escapes || radio->tickets != was->tickets || radio->arrested != was->arrested) forget(radio);   /* what waited is over */
    if (radio->chased && !was->chased) radio->heard[RADIO_CHASE] = tick;
    if (radio->sent & ~was->sent) radio->heard[RADIO_BACKUP] = tick;
    if (radio->flying && !was->flying) radio->heard[RADIO_HELICOPTER] = tick;
    if (radio->across && !was->across) radio->heard[RADIO_ROADBLOCK] = tick, radio->heard[RADIO_BACKUP] = -1;   /* they are the ones called */
    if (radio->strips & ~was->strips) radio->heard[RADIO_SPIKES] = tick, radio->heard[RADIO_BACKUP] = -1;
    if (radio->flat & ~was->flat) radio->heard[RADIO_FLAT] = tick;
    if (radio->escapes > was->escapes) radio->heard[RADIO_LOST] = tick;
    if (radio->tickets > was->tickets) radio->heard[radio->arrested ? RADIO_ARREST : RADIO_TICKET] = tick;
}

static RadioLine say(PoliceRadio *radio, RadioLine line)
{
    radio->said = radio->tick;
    radio->heard[line] = -1;
    return line;
}

RadioLine police_radio_step(PoliceRadio *radio, const RaceState *race, int32_t racer)
{
    if (race->cops <= 1 || racer < 0 || racer >= RACE_CARS) {
        police_radio_reset(radio);
        return RADIO_NOTHING;
    }
    const PoliceRadio was = *radio;
    *radio = watched(race, racer);
    memcpy(radio->take, was.take, sizeof radio->take);
    if (was.racer != racer + 1 || race->tick < was.tick) {
        forget(radio);
        radio->said = race->tick;
        if (was.racer != racer + 1) radio->said -= RADIO_GAP_TICKS;   /* the first notice need not wait */
        return RADIO_NOTHING;
    }
    radio->said = was.said;
    memcpy(radio->heard, was.heard, sizeof radio->heard);
    hear(radio, &was);

    for (int i = RADIO_NOTHING; i < RADIO_LINES; i++)
        if (radio->heard[i] >= 0 && race->tick - radio->heard[i] >= RADIO_STALE_TICKS) radio->heard[i] = -1;
    if (race->tick - radio->said < RADIO_GAP_TICKS) return RADIO_NOTHING;
    for (int i = RADIO_LINES - 1; i > RADIO_COMMENT; i--)
        if (radio->heard[i] >= 0) return say(radio, (RadioLine)i);
    const int comment = radio->chased && !radio->arrested && race->pursuit.stopped[racer] == 0 && race->tick - radio->said >= RADIO_COMMENT_TICKS;
    return comment ? say(radio, RADIO_COMMENT) : RADIO_NOTHING;
}

static const struct { const char *name; int takes; } lines[RADIO_LINES] = {
    [RADIO_COMMENT] = { "comment", 6 }, [RADIO_CHASE] = { "chase", 3 }, [RADIO_BACKUP] = { "backup", 3 }, [RADIO_HELICOPTER] = { "helicopter", 2 },
    [RADIO_ROADBLOCK] = { "roadblock", 2 }, [RADIO_SPIKES] = { "spikes", 2 }, [RADIO_FLAT] = { "flat", 2 }, [RADIO_LOST] = { "lost", 2 },
    [RADIO_TICKET] = { "ticket", 2 }, [RADIO_ARREST] = { "arrest", 2 }
};

int police_radio_takes(RadioLine line)
{
    return line > RADIO_NOTHING && line < RADIO_LINES ? lines[line].takes : 0;
}

int police_radio_take(PoliceRadio *radio, RadioLine line)
{
    const int n = police_radio_takes(line);
    if (n == 0) return 0;
    const int before = radio->take[line] != 0 ? radio->take[line] : radio->tick > 0 ? radio->tick / 2 % n : 0;
    return radio->take[line] = (uint8_t)(before % n + 1);
}

int police_radio_file(RadioLine line, int take, char path[RADIO_FILE_MAX])
{
    path[0] = '\0';
    if (take < 1 || take > police_radio_takes(line)) return 0;
    snprintf(path, RADIO_FILE_MAX, "sounds/radio_%s_%d.wav", lines[line].name, take);
    return 1;
}
