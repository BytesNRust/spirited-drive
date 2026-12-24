/* The radar detector's beep (race_sound_pulse): the original's at the entry's volume, or with "Police radar beep" Off the same pulse at volume 0, so
 * the race's own state goes on as before. No game data. */
#include "test.h"
#include "game/race/race_sound.h"

#include <stdlib.h>

typedef struct {
    int calls, loudest;
} Heard;

static int32_t start(void *user, int32_t sound, int32_t pan, uint8_t volume, uint8_t pitch)
{
    Heard *h = user;
    (void)sound, (void)pan, (void)pitch;
    h->calls++;
    if (volume > h->loudest) h->loudest = volume;
    return 0;
}

static Heard pulses(int mute)
{
    RaceState *race = calloc(1, sizeof *race);
    Heard h = { 0, 0 };
    CHECK(race != NULL);
    if (race == NULL) return h;
    race->sounds.user = &h;
    race->sounds.voice_start = start;
    race->entries[0].sound_volume = 100;
    race->unknown_4b92d4 = 3;   /* a police car in range */
    race->port_no_radar_beep = mute;
    for (int i = 0; i < 200; i++) race_sound_pulse(race);
    free(race);
    return h;
}

int main(void)
{
    const Heard on = pulses(0), off = pulses(1);
    CHECK(on.calls > 1);
    CHECK_EQ_INT(on.loudest, 100);
    CHECK_EQ_INT(off.calls, on.calls);
    CHECK_EQ_INT(off.loudest, 0);
    return TEST_REPORT();
}
