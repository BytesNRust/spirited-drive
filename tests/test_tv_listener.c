/* The replay's television listener (race_listener.h): how loud and from which side the race's sounds are when a television camera hears them, and that the
 * race's own camera hears as ever with it off. */
#include "game/race/car_walls.h"
#include "game/race/race_sound.h"
#include "test.h"

enum { M = 0x10000, VOICES_SEEN = 16, TURN_QUARTER = 0x400000 };

static RaceState race;
static Car cars[2];
static int32_t volume_of[VOICES_SEEN], pan_of[VOICES_SEEN];
static int32_t effect_distance, effect_calls;

static int32_t heard_at(int tv, int32_t metres)
{
    const RaceListener l = { .on = 1, .tv = tv };
    return race_sound_loudness(race_listener_distance(&l, metres * M, 32 * M));
}

static void curve(void)
{
    CHECK_EQ_INT(heard_at(1, 9), 126);    /* full up to 12 m */
    CHECK_EQ_INT(heard_at(1, 15), 101);   /* 12 / 15 */
    CHECK_EQ_INT(heard_at(1, 60), 25);    /* 12 / 60 */
    CHECK_EQ_INT(heard_at(1, 150), 10);
    CHECK_EQ_INT(heard_at(1, 175), 4);    /* half way through the fade */
    CHECK_EQ_INT(heard_at(1, 200), 0);
    CHECK_EQ_INT(heard_at(0, 60), 0);     /* an original view keeps the original's 32 m */
}

static void t_volume(void *u, int32_t voice, int32_t volume) { (void)u; if (voice >= 0 && voice < VOICES_SEEN) volume_of[voice] = volume; }
static void t_pan(void *u, int32_t voice, int32_t pan) { (void)u; if (voice >= 0 && voice < VOICES_SEEN) pan_of[voice] = pan; }
static void t_pitch(void *u, int32_t voice, int32_t pitch) { (void)u, (void)voice, (void)pitch; }
static int32_t t_stopped(void *u, int32_t voice) { (void)u, (void)voice; return 0; }
static void t_sound(void *u, int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f)
{
    (void)u, (void)a, (void)b, (void)c, (void)d, (void)f;
    effect_distance = e, effect_calls++;
}

/* a race of two cars, the viewed one at the origin, the chase camera 4 m behind it looking along +z */
static void scene(void)
{
    memset(&race, 0, sizeof race);
    memset(cars, 0, sizeof cars);
    race.cars[0] = &cars[0], race.cars[1] = &cars[1];
    race.car_count = 2, race.racers = 2, race.humans = 1;
    race.entries[0].sound_volume = 0x7f;
    cars[0].rpm = 3000, cars[0].throttle = 0x80, cars[0].speed = 40 * M, cars[1].index = 1;
    cars[1].flags_51a = 4;
    race.chase.position[2] = -4 * M, race.chase.kind = 2, race.chase.car = &cars[0];
    race.sounds.voice_volume = t_volume, race.sounds.voice_pan = t_pan, race.sounds.voice_pitch = t_pitch;
    race.sounds.voice_stopped = t_stopped, race.sounds.sound = t_sound;
    for (int i = 0; i < VOICES_SEEN; i++) race.voices[i].voice = i;
}

/* a television camera `metres` to the left of the viewed car (at -x), looking along +z: the car is heard from the right */
static void camera_left(int32_t metres)
{
    race.port_listener = (RaceListener){ .on = 1, .tv = 1, .position = { -metres * M, 0, 0 }, .kind = 2, .road_panned = race.port_listener.road_panned };
}

static void position(void)
{
    scene();
    int32_t angle, distance;
    const int32_t at[3] = { 0, 0, 0 };
    race_sound_position(&race, at, &angle, &distance);
    CHECK_EQ_INT(distance, 4 * M);
    CHECK_EQ_INT(race_sound_pan(angle), 0x40);   /* off: the chase camera, the car ahead */
    camera_left(60);
    race_sound_position(&race, at, &angle, &distance);
    CHECK_EQ_INT(race_sound_loudness(distance), 25);
    CHECK(race_sound_pan(angle) > 0x70);
}

/* the followed car: its engine and road noise by the camera's distance and side */
static void followed(void)
{
    static const CarSpecs specs = { .unknown_0ac = 4000 };
    int32_t near_engine, near_road;
    scene();
    race.engine_sound.throttle = 0x80;
    race_sound_follow(&race, &specs);
    const int32_t original_road = volume_of[5];   /* the chase camera, before any television shot */
    camera_left(9);
    race_sound_follow(&race, &specs);
    near_engine = volume_of[1], near_road = volume_of[5];
    CHECK(near_engine > 0 && near_road > 0);
    CHECK(pan_of[1] > 0x70 && pan_of[5] > 0x70);
    camera_left(60);
    race_sound_follow(&race, &specs);
    CHECK(volume_of[1] > 0 && volume_of[1] < near_engine / 3);
    CHECK(volume_of[5] > 0 && volume_of[5] < near_road / 3);
    race.port_listener.on = 0;   /* back to the original cameras: the road noise's voice is centred again, the loudness the original's */
    race_sound_follow(&race, &specs);
    CHECK_EQ_INT(pan_of[5], 0x40);
    CHECK_EQ_INT(volume_of[5], original_road);
}

/* another car's skid: the original hands its engine level where a distance goes (always full); on a television shot it is its distance */
static void skid(void)
{
    scene();
    cars[1].z = 60 * M, cars[1].velocity_z = 40 * M, cars[1].skid_rear = 0x201, cars[1].skid_front = 0x100;
    camera_left(1);
    race.port_listener.position[0] = 0;
    int32_t lights = 0;
    effect_calls = 0;
    race_sound_others(&race, &lights);
    CHECK_EQ_INT(effect_calls, 1);
    CHECK_EQ_INT(race_sound_loudness(effect_distance), 25);
}

int main(void)
{
    curve();
    position();
    followed();
    skid();
    return TEST_REPORT();
}
