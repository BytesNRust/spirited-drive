/* The horn of a car: its sound by slot and its pitch by kind come from a ten-row table; a slot past it (traffic with a full field) is a car as the last row, not the
 * first one, which is a rival's. */
#include "game/race/race_sound.h"
#include "test.h"

#include <string.h>

static RaceState race;
static Car car;
static int32_t played_sound, played_pitch;

static int32_t start(void *user, int32_t sound, int32_t pan, uint8_t volume, uint8_t pitch)
{
    (void)user, (void)pan, (void)volume;
    played_sound = sound, played_pitch = pitch;
    return 1;
}

static void horn(int32_t slot)
{
    memset(&race, 0, sizeof race);
    memset(&car, 0, sizeof car);
    for (int i = 0; i < RACE_VOICES; i++) race.voices[i].voice = -1, race.voices[i].sound = -1;
    race.sounds.voice_start = start;
    race.entries[0].sound_volume = 0x7f;
    race.cars[slot] = &car;
    race.car_sound_slot = slot, race.car_sound_kind = slot, race.car_sound_ticks = 2;
    played_sound = played_pitch = -1;
    race_sound_held_car(&race);
}

int main(void)
{
    horn(9);
    const int32_t sound = played_sound, pitch = played_pitch;
    CHECK(sound >= 0 && pitch >= 0);
    horn(11);
    CHECK_EQ_INT(played_sound, sound);
    CHECK_EQ_INT(played_pitch, pitch);
    return TEST_REPORT();
}
