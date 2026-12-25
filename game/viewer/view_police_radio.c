#include "game/viewer/view_police_radio.h"

#include "game/race/police_radio.h"
#include "game/sys/port_log.h"
#include "game/viewer/drive_audio.h"
#include "viewer/view_shared.h"

void view_police_radio_frame(void)
{
    static PoliceRadio radio;
    const Car *const car = shadow_race != NULL ? followed_car() : NULL;
    if (car == NULL || car->index >= shadow_race->racers) {   /* no race, or the camera is on a car nobody chases */
        police_radio_reset(&radio);
        return;
    }
    const RadioLine line = police_radio_step(&radio, shadow_race, car->index);
    char path[RADIO_FILE_MAX];
    if (line == RADIO_NOTHING || !police_radio_file(line, police_radio_take(&radio, line), path)) return;
    port_log("police radio: tick %d car %d %s\n", shadow_race->tick, car->index, path);
    drive_audio_police_radio(path);
}
