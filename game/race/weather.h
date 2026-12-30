/* port: the weather. Pure functions of the setting and the tick: no RNG of the game's, no clock,
 * so a replay or a screenshot at the same tick draws the same weather. */
#ifndef TNFS_WEATHER_H
#define TNFS_WEATHER_H

#include <stdint.h>

enum { WEATHER_CLEAR = 0, WEATHER_FOG = 1, WEATHER_RAIN = 2, WEATHER_STORM = 3, WEATHER_COUNT = 4 };   /* the storm: the rain, heavier (WEATHER_STORM_DROPS), with lightning (weather_rain_flash) */
enum { WEATHER_STORM_DROPS = 3 };   /* how many times the rain's streaks */

/* port (rain_v2): the streaks' share of the base count, in percent: v2 0 the rain's 100 and the storm's WEATHER_STORM_DROPS x 100 as before; v2 1 the rain half and the storm a quarter over the old rain. */
enum { WEATHER_RAIN_V2_PERCENT = 50, WEATHER_STORM_V2_PERCENT = 125 };
int weather_rain_percent(int storm, int v2);
/* how many streaks of a count the base gives, as the percent says */
int weather_rain_scaled(int base, int storm, int v2);

/* 1 for what falls as rain: the rain and the storm, with the wet road, the haze and the rain's grip. */
int weather_wet(int weather);

/* The weather a name stands for ("clear", "fog", "rain", "storm", any case), or -1. */
int weather_named(const char *name);
const char *weather_name(int weather);   /* "clear" for a value out of range */

/* The colours the weather moves the view to, in the palette's scale. `base` is the track's horizon-foot fog colour. */
void weather_fog_colour(int weather, const uint8_t base[3], uint8_t out[3]);   /* the land's far end */
void weather_sky_colour(int weather, const uint8_t fog[3], uint8_t out[3]);    /* the sky's, at WEATHER_SKY_LEVEL */
void weather_rain_colour(uint8_t out[3]);                                      /* a streak's */

/* port (weather_fog, our wish from Colin McRae): with snow (`snow` is a SNOW_* level of weather_snow.h, 0 none) and in the rain storm the fog is not the rain's dark grey haze. `variant` is the
 * setting: 0 the same as the functions above (the rain's fog in all of rain, storm, snow and snow storm); 1 the snow's fog a snow white, closer, with the fog weather's exponential curve, the snow storm's
 * closer still, the rain storm's closer than the rain's, and no dark mood over the snow (the caller's: weather_fog_snow_mood). Clear and fog weather are never changed. */
typedef struct { float start, end, exp, cap; } WeatherFogShape;   /* ModernStyle's fog_start, fog_end, fog_exp (0: the line to fog_end), fog_cap */
void weather_fog_shape(int weather, int snow, int variant, WeatherFogShape *out);
void weather_fog_colour_for(int weather, int snow, int variant, const uint8_t base[3], uint8_t out[3]);
void weather_sky_colour_for(int weather, int snow, int variant, const uint8_t fog[3], uint8_t out[3]);
int weather_sky_is_wet_dark(int weather, int snow, int variant);   /* 1: the sky is the rain's dark colour at WEATHER_RAIN_SKY_LEVEL, 0: the fog's colour fading to the horizon */
int weather_fog_snow_mood(int snow, int variant);                  /* 1: the rain's dark grey mood is laid over the picture; 0 the snow's is left white (variant 1) */

/* The fog table a sky pixel (x, y) goes through: the sky's own `low` high above the horizon, `high` at it and below, a
 * dither of the two between, so that what the fog has made whole (land and cars past the fog's end) meets the sky without
 * an edge. `up` is the world's up in camera space (x right, y up, z ahead), the view's centre cx, cy and focal in pixels;
 * the horizon is where a ray is level, whatever the pitch or roll. */
int weather_sky_level(int32_t x, int32_t y, int32_t cx, int32_t cy, float focal, const float up[3], int low, int high);

/* The fog's curve: 1 an exponential that takes the same level at 2500 (about 8 of 15) as the line and goes on toward
 * WEATHER_FOG_EXP_CAP of the way without reaching the whole, so the far cars keep a trace of shading (our decision, the
 * default); 0 the line from WEATHER_FOG_START to WEATHER_FOG_END (the fog is whole from there on: a plateau, the cars past it flat),
 * for comparison: TNFS_FOG_CURVE=line. */
int weather_fog_curve(void);

/* With the baked light's time of day the 3D's pixels go through the tinted palette whole, which turns the fog into a saturated soup. The fog
 * is made at half the tint instead (as the dash is, our decision): its colour is set so that after the tint it is the day's one with
 * half the tint. */
/* `fog` for a palette that will be multiplied by `tint` (per channel): fog x (1 + tint) / 2 / tint, at most 255 a channel (a tint far
 * under a half cannot be made up for). `out` may be `fog`. */
void weather_fog_for_tint(const uint8_t fog[3], const float tint[3], uint8_t out[3]);
enum { WEATHER_FOG_EXP_SCALE = 2380, WEATHER_FOG_EXP_CAP_PERCENT = 93 };

enum {
    WEATHER_SKY_FADE_TAN = 20,     /* a hundredth of the ray's rise (over its run) where the sky is whole its own: 0.20 */
    WEATHER_SKY_LEVEL = 11,        /* of MODERN_FOG_LEVELS - 1 = 15: how far the sky goes to its colour */
    WEATHER_RAIN_SKY_LEVEL = 8,
    WEATHER_FOG_END = 4200,        /* the camera depth where the fog is whole (the track's: about 780 a segment drawn) */
    WEATHER_FOG_START = 250,
    WEATHER_RAIN_FOG_END = 12000,  /* rain's haze, only where Modern 3D is on */
    WEATHER_RAIN_FOG_START = 1500
};

/* How many streaks a view box_w x box_h (pixels) has, and their width at a render scale. The box is in the pixels of the buffer drawn, so at a render scale
 * the same drop is the same fraction of the box and its length grows with the box; only its width is `scale` pixels. */
int weather_rain_count_fx(int32_t box_w, int32_t box_h);
/* BYTES-789: how much of a drop's tone there is at `t` of its length (0 the tail, 1 the head): faded at both tips */
float weather_rain_tip(float t);
/* BYTES-789: the drops' colour in this scene: its sky's, lighter */
void weather_rain_ramp_colour(const uint8_t sky[3], uint8_t out[3]);

/* BYTES-789: the same rain at every render scale. The box is in the buffer's pixels, `scale` times the view's each way, so the streaks (and the lens's drops) are counted by
 * the view's own pixels: at x2 and x3 their length and width grow with the scale, their number does not. */
int weather_rain_drops(int32_t box_w, int32_t box_h, int scale, int storm, int v2);
int weather_lens_drops(int32_t box_w, int32_t box_h, int scale);

/* BYTES-789: a drop's own depth at x2 and x3, the same for its whole life: `*width` in pixels (three quarters to one and three quarters of the scale), `*length` and `*alpha` as shares of the
 * streak's length and tone. Most drops are far (thin, short, faint), few near (thick, long, bright). */
void weather_rain_drop_look(int drop, int scale, float *width, float *length, float *alpha);

/* BYTES-789: the fog level (of the 16) a drop of brightness `level` is drawn at: weather_rain_level_fog, but at night the unlit drop (level 0) is almost gone. */
int weather_rain_drop_fog(int level, int night);

/* port (rain_fx): the streaks follow the car. A drop's streak at `tick` for a car at `speed` (16.16 metres a second, signed) in a box_w x box_h box whose vanishing point
 * is (vx, vy) (box pixels) and whose lens has `focal` pixels: a standing car's is a falling streak; as the car goes faster it turns to a spoke that leaves the
 * vanishing point outward (all the way at WEATHER_SPOKE_FULL metres a second), longer the faster and the nearer the edge. `out` is tail (x0, y0) .. head (x1, y1)
 * as weather_rain_streak's. A pure function of its arguments: the drop's own numbers do not depend on the speed, so it changes smoothly as the speed does.
 * The streak's brightness `*level` (0 dark .. WEATHER_RAIN_LEVELS - 1 white): by day WEATHER_RAIN_DAY_LEVEL (the phase 1 colour); at night (`night`) by how much of the
 * headlight cone the drop is in (weather_rain_cone_weight at the place the drop is taken to be). */
enum { WEATHER_SPOKE_FULL = 40, WEATHER_SPOKE_TURNED = 12, WEATHER_RAIN_LEVELS = 4, WEATHER_RAIN_DAY_LEVEL = 1 };
float weather_rain_blend(int32_t speed);   /* 0 a standing car's falling streak .. 1 a spoke (smooth in the speed, 16.16 m/s); the drawing fades the streaks in near the vanishing point by it */

/* port (rain_fx): the slope the car is heading along, rise over run of its velocity (16.16 m/s in the world's x, y up, z), for the rain's vanishing point: the streaks come from where
 * the car is going, which on a climb or a descent is not the horizon. The sign is of the car's FORWARD (fx, fz: a direction in any scale), so reversing up a hill reads as the descent
 * its front looks down; sliding across the heading it goes through 0 smoothly (half the speed along the heading either way is the full sign), never a flip. 0 under a metre a second along the ground (the heading is not known), capped at WEATHER_RAIN_SLOPE_MAX either way (a wall or a jump). */
enum { WEATHER_RAIN_SLOPE_EASE_PERCENT = 15 };
#define WEATHER_RAIN_SLOPE_MAX 1.0f
float weather_rain_slope(int32_t vx, int32_t vy, int32_t vz, int32_t fx, int32_t fz);
/* The slope for a car as the race holds it: `yaw` its 24-bit heading, the velocity in the physics' frame, whose x runs the other way from the heading's (the car's position moves by -vx). */
float weather_rain_slope_of_car(int32_t yaw, int32_t vx, int32_t vy, int32_t vz);
/* The slope eased: the first frame (`known` 0) takes `slope` as it is, then each frame goes WEATHER_RAIN_SLOPE_EASE_PERCENT % of the way to it from `eased`. */
float weather_rain_slope_eased(int known, float eased, float slope);
void weather_rain_spoke(int drop, uint32_t tick, int32_t speed, int32_t box_w, int32_t box_h, int32_t vx, int32_t vy, float focal, int night, int32_t out[4], int *level);

/* port (rain_fx, rain v3): drops on the lens: a drop lands, grows over a few frames, stays and slides a little (down when the car stands, out from the vanishing point as it goes), then
 * shrinks and fades. WEATHER_LENS_PER_640x480 of them in a 640 x 480 view, each with a life of its own and a place of its own every life. weather_lens_drop gives drop `i` at `tick`: 1 and
 * `out` { x, y, radius (pixels), keep (0..16: how much of it is left, a dither) } in the box, or 0 when it is not there now. A pure function of its arguments. */
enum { WEATHER_LENS_PER_640x480 = 7, WEATHER_LENS_MAX = 40 };
int weather_lens_count(int32_t box_w, int32_t box_h);
int weather_lens_drop(int drop, uint32_t tick, int32_t speed, int32_t box_w, int32_t box_h, int32_t vx, int32_t vy, int32_t out[4]);

/* port (wipers): weather_lens_drop with the wipers' passes (wiper.h, in the box's pixels): a drop that a blade crossed during its life (since it landed) is gone, and the glass stays
 * clear there until its next life; every other drop is as it was. `wipers` NULL: weather_lens_drop's. */
struct WiperPass;
int weather_lens_drop_wiped(int drop, uint32_t tick, int32_t speed, int32_t box_w, int32_t box_h, int32_t vx, int32_t vy, int32_t out[4], const struct WiperPass *wipers);

/* port (rain_fx): the spray a car at `speed` (16.16 m/s) throws from each rear wheel: WEATHER_SPRAY_PUFFS puffs per wheel strung out behind it, a plume that hangs in the
 * air behind the car as it goes (not left where they were dropped: a chase camera would drive through them). Puff `k` of the wheel on `side` (-1 left, 1 right) at `tick`:
 * `out` its place relative to the wheel in 16.16 metres { behind, to the side (outward), up } and `*size` (0x100 a standard puff, 0 none). It has none below 8 m/s, on the
 * shoulder or in the air (`wet_road` 0). The plume lengthens with the speed and thins out along its length; the same arguments give the same puff. */
enum { WEATHER_SPRAY_PUFFS = 22 };
#define WEATHER_SPRAY_CAP 1.5f   /* a puff grows as it goes from the wheel up to this many times the standard size */
int weather_rain_spray_puff(int k, int side, uint32_t tick, int32_t speed, int wet_road, int32_t out[3], int32_t *size);

/* port (WEATHER_STORM): the storm's clock. The lightning's brightness at `tick` (60 a second), 0 (none) .. WEATHER_FLASH_PEAK (the whole sky white): full on the
 * strike's first tick, then decaying over WEATHER_FLASH_TICKS. A pure function of the tick and the race's seed (weather_storm_seed), so a replay or a screenshot at the same tick flashes the same. Every WEATHER_STORM_SLOT ticks
 * (15 s) three slots in four have a strike at a place of its own in the slot, one in three flashing a second, weaker time WEATHER_STORM_DOUBLE ticks after the first; none in the first 5
 * seconds. The sky is painted white by it, and the palette goes toward full bright by it (drive_light_set_flash). */
enum { WEATHER_STORM_SLOT = 15 * 60, WEATHER_STORM_DOUBLE = 36, WEATHER_FLASH_TICKS = 20, WEATHER_FLASH_PEAK = 15, WEATHER_STORM_QUIET = 5 * 60 };   /* a flash lasts a third of a second; none in the first WEATHER_STORM_QUIET ticks */
/* the race's random seed places the strikes (and by their ticks the thunder's delay and the bolt): set as a race starts, so its replay and every player of a link race see the same */
void weather_storm_seed(uint32_t seed);
int weather_rain_flash(uint32_t tick);
void weather_flash_colour(uint8_t out[3]);

/* port (rain_v2): the thunder after each lightning. weather_thunder_strike is 1 at the tick a strike begins (the flash rises: the first of a double too). The thunder follows
 * weather_thunder_delay(strike tick) ticks later, WEATHER_THUNDER_MIN_TICKS..WEATHER_THUNDER_MAX_TICKS (0.5 to 4 s at 60 a second), a pure function of the strike's tick so a replay sounds the same,
 * at weather_thunder_volume(delay) percent: full at the shortest delay, WEATHER_THUNDER_FAR_PERCENT at the longest. */
enum { WEATHER_THUNDER_MIN_TICKS = 30, WEATHER_THUNDER_MAX_TICKS = 240, WEATHER_THUNDER_FAR_PERCENT = 35 };
int weather_thunder_strike(uint32_t tick);
/* the ticks since the flash at `tick` began, -1 with no flash; `*strike` (left alone then) is the strike's own tick, the same for both flashes of a double */
int weather_strike_age(uint32_t tick, uint32_t *strike);
int weather_thunder_delay(uint32_t tick);
int weather_thunder_volume(int delay);   /* (below, weather_thunder_inside) */

/* port (weather_zones): how much of the weather there is at the eye, `open` 0..16 (16 in the open, 0 inside a closed zone, in between over the mouth). weather_open_for_distance:
 * `nearest` is how many nodes away the nearest closed node is (negative: none within WEATHER_MOUTH_NODES). weather_flash_open: the lightning's level (0..15) seen from there.
 * weather_thunder_inside: a clap's volume (percent) muffled to WEATHER_THUNDER_INSIDE_PERCENT inside. weather_fog_open: the fog's end and cap for the openness; 0 when there is no fog at all. */
enum { WEATHER_MOUTH_NODES = 6, WEATHER_THUNDER_INSIDE_PERCENT = 40 };
int weather_open_for_distance(int nearest);
int weather_flash_open(int level, int open);
int weather_thunder_inside(int volume, int open);
int weather_fog_open(int open, float start, float *end, float *cap);
/* port (tunnel_dry): the openness of every node of a ring of `nodes` from which nodes are closed (`closed`, 0/1 a node): 0 on a closed node and 16 farther than WEATHER_MOUTH_NODES from one, in between over
 * the mouth (weather_open_for_distance). Pure: it depends on the nodes alone, so every machine and every car gets the same. A ring with no closed node is open everywhere. */
void weather_open_nodes(const uint8_t *closed, uint32_t nodes, uint8_t *open_out);
/* the grip of a car at openness `open` (0..16): `dry` inside a closed zone, `wet` in the open, in between at a mouth (integer arithmetic) */
int32_t weather_wet_grip(int32_t dry, int32_t wet, int open);   /* the lightning's: a cold white-blue */

/* The brightness level (0..WEATHER_RAIN_LEVELS - 1) a spray puff is drawn at: by day white, at night a mid level (it lies behind the car, outside the headlights' cone). */
int weather_rain_spray_level(int night);

/* A channel of the exhaust vapour's colour, from the fog's: by day nearly white. `shaded` (Restomod) dims it with the scene's light: dim at night and under a roof (`open` 0..16, weather_open_for_distance),
 * between over a tunnel's mouth; an open day is the same either way. Not shaded, night is only a grey and a tunnel is the day's. */
int weather_vapour_level(int fog, int night, int open, int shaded);

/* The fog level (of the 16) of each brightness level's table, from dark to white. */
int weather_rain_level_fog(int level);

/* The headlight cone's weight 0..256 at a point `ahead` of the eye, `lateral` to the right of it and `height` above the road, metres: headlight_cone_weight_local (headlight_pool.h)
 * at that point in the car's own frame (the eye taken EYE_FORWARD_M ahead of the car's centre): the drops are lit where the road is. */
int weather_rain_cone_weight(float ahead, float lateral, float height);

/* A lamp's reflection on a wet road, in percent (0..100): it shows only while the lamp faces the viewer and near it. `dot` is the car's forward vector with the car-to-camera one (> 0 the front
 * faces the camera, < 0 the rear): the weight is smooth in |dot| from 0.3 (none, a side view) to 0.7 (full), and `distance` (metres) is full to WEATHER_REFLECT_NEAR_M and none from WEATHER_REFLECT_FAR_M. */
enum { WEATHER_REFLECT_NEAR_M = 25, WEATHER_REFLECT_FAR_M = 75 };
int weather_reflection_weight(float dot, float distance);

/* port (rain_v2): whether a point `lateral` (16.16 m, negative left of the road's centre, as car_lateral has it) is on the carriageway: within the node's verge on its side
 * (`left_verge` / `right_verge` in 1/8 m, the node's own bytes). A node with no verge on that side counts as on it. */
int weather_on_carriageway(int32_t lateral, int left_verge, int right_verge);
/* port (rain_v2): the sideways distance (16.16 m, negative left, positive right: car_walls' `across`) of a point whose offset from the node is (dx, dz) (16.16), the road heading `angle` (the node's
 * orientation * 4, 0x10000 a turn) along (sin, cos) in (x, z). Not car_lateral's value, which is the distance along the road. */
int32_t weather_across_road(int32_t angle, int32_t dx, int32_t dz);

#endif
