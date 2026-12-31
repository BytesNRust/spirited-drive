/* `tnfs --drive`'s cars: the car files read and made up for their slot (livery, paint, lamps, shine), the specs, the rivals' colours and the player's dash paint. Split from track_viewer.c. */
#include "viewer/track_viewer.h"
#include "viewer/drive_session.h"
#include "viewer/shine_class.h"
#include "game/viewer/drive_replay.h"
#include "game/race/race_replay_police.h"
#include "game/race/police_look.h"
#include "game/race/car_model.h"
#include "game/race/car_registry.h"
#include "game/race/car_load.h"
#include "game/race/single_rival.h"
#include "game/race/race_chase.h"
#include "game/race/race_detail.h"
#include "game/race/race_draw_setup.h"
#include "game/sys/car_popup_of.h"
#include "game/sys/port_extras.h"
#include "game/sys/free_laps.h"
#include "game/race/track_wall.h"
#include "game/sys/reverse_track.h"
#include "game/race/race_schedule.h"
#include "game/sys/port_settings.h"
#include "game/sys/port_profile.h"
#include "game/race/car_livery.h"
#include "game/race/car_paint.h"
#include "viewer/drive_livery.h"
#include "viewer/drive_replay.h"
#include "viewer/drive_light.h"
#include "viewer/drive_lamps.h"
#include "viewer/drive_palette.h"
#include "game/race/weather.h"
#include "game/sys/bands.h"
#include "game/race/race_replay_image.h"
#include "viewer/drive_slide.h"
#include "viewer/drive_joy.h"
#include "viewer/drive_smoke.h"
#include "game/sys/port_log.h"
#include "game/race/lunar_springs.h"
#include "game/race/session_rules.h"
#include "game/sys/extras_marks.h"
#include "game/race/difficulty.h"
#include "game/race/rally_gravel.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include "game/viewer/scenery_dump.h"
#include "game/race/wet_zones.h"
#include "game/race/weather_snow.h"
#include "game/frontend/config.h"
#include "game/frontend/track_pick.h"
#include "game/frontend/unlock_level.h"
#include <string.h>
#include <time.h>
#include "viewer/track_viewer_cars.h"

int32_t le32_at(const uint8_t *p)
{
    return (int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24);
}

void car_stem(int model, char stem[16])
{
    memset(stem, 0, 16);
    const char *const name = car_registry_stem(model);   /* port (dep59): an added car's own; "" for no car */
    for (int i = 0; name != NULL && name[i] != '\0' && i < 15; i++)
        stem[i] = (char)toupper((unsigned char)name[i]);
}

/* A file the original names in mixed case ("TSupra.cfm"); the CD's are
 * upper case, so a case-sensitive file system gets a second try. */
static uint8_t *read_named(const char *path, size_t dir_length, size_t *size)
{
    uint8_t *file = platform_read_file(path, size);
    if (file != NULL) return file;
    char upper[CAR_LOAD_PATH];
    snprintf(upper, sizeof upper, "%s", path);
    for (size_t i = dir_length; upper[i] != '\0'; i++) upper[i] = (char)toupper((unsigned char)upper[i]);
    return platform_read_file(upper, size);
}

static int load_pdn(const char *path, size_t dir_length, CarPdn *pdn)
{
    size_t size = 0;
    uint8_t *file = read_named(path, dir_length, &size);
    const int ok = file != NULL && car_pdn_read(pdn, file, size);
    platform_free_file(file);
    if (!ok) port_log("track_viewer: no body %s\n", path);
    return ok;
}

/* RaceField.load: 00457d40 for the slot (the CFM its model names, read
 * here), its objects to the view, then its PDN. */
/* 004571e8's picture on the front end's screen */
void drive_slide(void *user, int32_t picture, int32_t car)
{
    (void)user;
    drive_slide_show(car, picture);
}

/* the draft's class of each texel of a body texture, kept by the address of the texels the car's object will read */
static void shine_register(void *user, int level, const char name[4], int width, int height, const uint8_t *pixels, const uint8_t *keep,
                           const uint8_t rgb[768])
{
    (void)level, (void)name, (void)rgb;
    shine_class_add(*(const int *)user, pixels, width, height, keep);
}

/* the folder of the masks an added car's skin brings (drive_skin's mask_dir), NULL for a car with none: the stock search by the stem */
static const char *skin_masks(int slot)
{
    return drive_cars.skin[slot].mask_dir[0] != '\0' ? drive_cars.skin[slot].mask_dir : NULL;
}

/* port (body shine): an added car's own masks (car_masks/<STEM> in its piece) are its body's whatever the liveries: with them off no skin or paint was chosen for the slot
 * (slot_colours), and the masks, which the shine and the lamps read, are the ones it comes with. */
static void added_masks(int slot, const char *stem)
{
    int16_t cars[CAR_ADDED_MAX];
    const int n = car_registry_cars(cars, CAR_ADDED_MAX);
    for (int i = 0; i < n && drive_cars.skin[slot].mask_dir[0] == '\0'; i++)
        if (strcmp(car_registry_stem(cars[i]), stem) == 0) drive_skin_look(cars[i], 0, NULL, &drive_cars.skin[slot]);
}

/* port: the slot's car file as the livery, paint and lamps masks leave it, before the loader reads it. */
static void drive_load_textures(const RaceState *race, int slot, const char *stem, size_t size, const CarPaint *traffic)
{
    shine_class_drop_slot(slot);
    added_masks(slot, stem);
    if (drive_cars.file[slot] != NULL && drive_cars.skin[slot].skin_dir[0] != '\0')   /* port (dep59): an added car's skin, before anything reads its colours */
        drive_skin_apply(drive_cars.skin[slot].skin_dir, drive_cars.file[slot], size);
    if (drive_cars.file[slot] != NULL && port_body_shine()) {   /* port (body shine): the paint texels, from the colours as the file has them */
        int owner = slot;
        drive_livery_draft_masks(stem, skin_masks(slot), drive_cars.file[slot], size, shine_register, &owner);   /* (the file's own stem: drive_cars.model is only set with extra_liveries) */
    }
    if (drive_cars.file[slot] != NULL && drive_cars.fixed_black[slot]) {   /* port: a mask's fixed black texels take the car's black, before any paint or livery */
        const CarPaint *black = car_paint_black_of(stem);
        const uint8_t added_black[3] = CAR_PAINT_ADDED_BLACK;
        const char *const masks = skin_masks(slot);
        if (black != NULL || car_registry_is_added(drive_cars.model[slot])) {   /* an added car has no catalogue black: the catalogue's usual one */
            const int n = drive_livery_black(stem, masks, drive_cars.file[slot], size, black != NULL ? black->rgb : added_black);
            if (n > 0) port_log_detail("car_paint: slot %d %s fixed black, %d texels\n", slot, stem, n);
        }
    }
    if (drive_cars.file[slot] != NULL && drive_cars.livery[slot]) {  /* port: the rival's console livery, in its own CFM */
        const int player = slot == race_slot(race->player);
        uint8_t main_rgb[3] = { 0 };
        const int count = drive_livery_car(drive_cars.psx_dir, stem, drive_cars.file[slot], size, player ? main_rgb : NULL);
        if (player && count > 0) memcpy(drive_cars.dash_rgb, main_rgb, 3), drive_cars.dash_rgb_on = 1;
        if (count > 0) port_log("extra_liveries: slot %d %s in the alternate livery (%d colours)\n", slot, stem, count);
    }
    if (drive_cars.file[slot] != NULL && drive_cars.paint_on[slot] && car_registry_stem(drive_cars.model[slot]) != NULL) {  /* port: a catalogue paint, in the body textures only */
        const char *const masks = skin_masks(slot);
        const int n = drive_livery_paint_masks(car_registry_stem(drive_cars.model[slot]), masks, drive_cars.file[slot], size, drive_cars.paint[slot]);
        port_log_detail("car_paint: slot %d %s painted %d,%d,%d (%d body texels)\n", slot, stem, drive_cars.paint[slot][0],
                 drive_cars.paint[slot][1], drive_cars.paint[slot][2], n);
        if (port_settings_load().profile == PROFILE_RESTOMOD) {   /* TEMPORARY, per car: flat body polygons with no texture (the F512TR's rear strip) follow the paint; Stock and Restored keep the original's */
            const int flat = drive_livery_flat_paint(car_registry_stem(drive_cars.model[slot]), drive_cars.file[slot], size, drive_cars.paint[slot]);
            if (flat > 0) port_log_detail("car_paint: slot %d %s: %d flat colour references take the paint\n", slot, stem, flat);
        }
    }
    if (drive_cars.file[slot] != NULL && traffic != NULL) {   /* port (traffic colours): a traffic car in its race's colour, the masks' fixed black as on an added car */
        const uint8_t black[3] = CAR_PAINT_ADDED_BLACK;
        drive_livery_black(stem, NULL, drive_cars.file[slot], size, black);
        const int n = drive_livery_paint(stem, drive_cars.file[slot], size, traffic->rgb);
        port_log_detail("traffic_paint: slot %d %s painted %d,%d,%d (%d body texels)\n", slot, stem, traffic->rgb[0], traffic->rgb[1], traffic->rgb[2], n);
    }
    if (drive_cars.file[slot] != NULL && port_settings_load().profile == PROFILE_RESTOMOD && port_emissive_lamps()) {   /* port (Restomod): a car with masks lights its brake lamps by the masks alone, not by palette entry 0xfe (Stock and Restored keep the exe's) */
        const int n = drive_livery_unlamp(stem, skin_masks(slot), drive_cars.file[slot], size);
        if (n > 0) port_log_detail("car_lamps: slot %d %s: %d texels of the exe's lamp entry are no brake light by its mask\n", slot, stem, n);
    }
    drive_lamps_clear(slot);   /* port (emissive lamps): the texels the masks mark as lamps, before the loader reads the file */
    if (drive_cars.file[slot] != NULL) drive_lamps_find_masks(slot, stem, skin_masks(slot), drive_cars.file[slot], size);
}

static char race_police[RACE_CARS][REPLAY_CARS_ID];   /* port (police_car): the added car each police car wears, written with its replay */

/* port (police_car): the added car the police car in `slot` looks like, -1 the original: a replay's as it recorded, else the mode's choice */
static int police_slot_look(int slot)
{
    const int car = replay_of != NULL ? (replay_of->police[slot][0] != '\0' ? car_registry_find(replay_of->police[slot]) : -1)
                                      : police_look_car(drive_cars.police_choice, drive_cars.police_track, drive_cars.police_seed, slot);
    const CarPiece *const piece = car >= 0 ? car_registry_piece(car) : NULL;
    if (piece == NULL) return -1;
    snprintf(race_police[slot], sizeof race_police[slot], "%s", piece->id);
    drive_replay_set_police(race_police);
    return car;
}

/* port (police_car): the police car's own size, from its file (`path`), which the look it wears must not change */
static void police_box(Car *car, RaceState *race, int slot, const char *path, size_t dir_length, int32_t box[3])
{
    size_t size = 0;
    uint8_t *file = read_named(path, dir_length, &size);
    if (file != NULL && car_load_setup(car, race, &drive_cars.tint, NULL, &drive_cars.load[slot], file, size, NULL) == CAR_LOAD_OK)
        box[0] = car->model_width, box[1] = car->model_height, box[2] = car->model_length;
    car_load_free(&drive_cars.load[slot]);
    platform_free_file(file);
}

enum { HUMANS_SET = 200 };   /* race_models.c's: the models from here on have tyres to bind (car_model.c) */

const CarPdn *drive_load(void *user, Car *car, RaceState *race)
{
    (void)user;
    const int slot = car->index;
    if (slot < 0 || slot >= RACE_CARS) return NULL;
    char dir[CAR_LOAD_PATH], path[CAR_LOAD_PATH], stem[16];
    snprintf(dir, sizeof dir, "%s/SIMDATA/CARFAMS/", drive_cars.data_root);
    const int police = car_load_is_police(race, slot);
    const int is_traffic = car_paint_is_traffic(race->models[slot]);   /* before car_load_path, which leaves the police's model in the traffic's range */
    if (!car_load_path(car, race, dir, path, stem)) return NULL;
    char sound_stem[16];
    snprintf(sound_stem, sizeof sound_stem, "%s", stem);
    int32_t box[3] = { 0, 0, 0 };
    const int look = police ? police_slot_look(slot) : -1;
    if (look >= 0) {   /* port (police_car): an added car's model and colours over the police car's size and sound */
        police_box(car, race, slot, path, strlen(dir), box);
        snprintf(stem, sizeof stem, "%s", car_registry_stem(look));
        snprintf(path, sizeof path, "%s%s.cfm", dir, stem);
        car->front_tyres = -1;
    }
    port_log("race car: slot %d is %s\n", slot, stem);   /* port: which car is in which slot (Studio's Test in race follows a slot to photograph a model) */
    size_t size = 0;
    drive_cars.file[slot] = read_named(path, strlen(dir), &size);
    if (drive_cars.colours.on && slot != drive_cars.colours.player_slot && slot < drive_cars.colours.racers) {   /* port: a rival's colours, by the car its file is */
        const int32_t m = race->models[slot];
        const int real = car_paint_race_car(m);
        if (real >= 0 && real < CAR_MODELS) slot_colours(slot, real);
    }
    const CarPaint *traffic = NULL;
    free(drive_cars.traffic[slot].file), drive_cars.traffic[slot].file = NULL;
    if (is_traffic && drive_cars.colours.on && port_settings_load().profile == PROFILE_RESTOMOD) {
        traffic = car_paint_traffic(drive_cars.colours.traffic_seed, slot, 0);
        if (drive_cars.file[slot] != NULL && (drive_cars.traffic[slot].file = malloc(size)) != NULL) {   /* as read, before anything colours it */
            memcpy(drive_cars.traffic[slot].file, drive_cars.file[slot], size);
            drive_cars.traffic[slot].size = size, drive_cars.traffic[slot].comeback = 0;
            snprintf(drive_cars.traffic[slot].stem, sizeof drive_cars.traffic[slot].stem, "%s", stem);
        }
    }
    drive_load_textures(race, slot, stem, size, traffic);
    drive_cars.dressed[slot] = look >= 0;
    const int32_t model = race->models[slot];
    if (look >= 0) race->models[slot] = HUMANS_SET;   /* port (police_car): the added car's tyres are bound as a racer's (the police car's file has its wheels painted on) */
    const CarLoadResult r = drive_cars.file[slot] == NULL ? CAR_LOAD_FILE
        : car_load_setup(car, race, &drive_cars.tint, NULL, &drive_cars.load[slot], drive_cars.file[slot], size,
                         car_popup_of(car->model));
    race->models[slot] = model;
    drive_cars.loaded[slot] = r == CAR_LOAD_OK;
    if (!drive_cars.loaded[slot]) {
        port_log("track_viewer: car %s not loaded (%d)\n", path, (int)r);
        return NULL;
    }
    if (look >= 0) {
        car->model_width = box[0], car->model_height = box[1], car->model_length = box[2];
        port_log_detail("race car: slot %d wheels %s\n", slot, car->front_tyres >= 0 ? "turn" : "none");
    }
    car->body_object = (uint32_t)slot;  /* bind_wheels' token for the slot's object */
    ported_view_set_car_objects(slot, &drive_cars.load[slot].object[0], &drive_cars.load[slot].object[1]);
    car_load_pdn_path(dir, sound_stem, path);
    return load_pdn(path, strlen(dir), &drive_cars.pdns[slot]) ? &drive_cars.pdns[slot] : NULL;
}

/* port (traffic colours): a traffic car put back onto the road since it was painted is another car: painted anew from its file as read. Its model, sizes and
 * wheels stay (the sim's car is not touched: the setup runs on a copy). */
void drive_traffic_recolour(void)
{
    RaceState *race = &drive_sim.race;
    for (int slot = 0; slot < RACE_CARS; slot++) {
        const int comeback = race->port_comebacks[slot];
        if (drive_cars.traffic[slot].file == NULL || !drive_cars.loaded[slot] || race->cars[race_slot(slot)] == NULL
            || drive_cars.traffic[slot].comeback == comeback) continue;
        drive_cars.traffic[slot].comeback = comeback;
        Car car = *race->cars[race_slot(slot)];
        car_load_free(&drive_cars.load[slot]);
        memcpy(drive_cars.file[slot], drive_cars.traffic[slot].file, drive_cars.traffic[slot].size);
        drive_load_textures(race, slot, drive_cars.traffic[slot].stem, drive_cars.traffic[slot].size,
                            car_paint_traffic(drive_cars.colours.traffic_seed, slot, comeback));
        drive_cars.loaded[slot] = car_load_setup(&car, race, &drive_cars.tint, NULL, &drive_cars.load[slot], drive_cars.file[slot],
                                                 drive_cars.traffic[slot].size, car_popup_of(car.model)) == CAR_LOAD_OK;
        if (drive_cars.loaded[slot]) {   /* the file is in its own colours' indices, as read: into the race palette, then its lamps' day texels read again */
            const int off = drive_palette_remap_car(race, slot, &drive_cars.load[slot]);
            drive_lamps_arm_slot(slot);
            port_log_detail("traffic_paint: slot %d %s mapped, off %d\n", slot, drive_cars.traffic[slot].stem, off);
        }
        ported_view_set_car_objects(slot, drive_cars.loaded[slot] ? &drive_cars.load[slot].object[0] : NULL,
                                    drive_cars.loaded[slot] ? &drive_cars.load[slot].object[1] : NULL);
    }
}

/* A car model's specs (its PBS) */
int load_specs(const char *data_root, int model, CarSpecs *specs)
{
    char stem[16];
    car_stem(model, stem);
    char path[512];
    snprintf(path, sizeof path, "%s/SIMDATA/CARSPECS/%s.PBS", data_root, stem);
    size_t size = 0;
    uint8_t *file = platform_read_file(path, &size);
    const int ok = file != NULL && car_specs_read(specs, file, size);
    platform_free_file(file);
    if (!ok) port_log("track_viewer: no specs %s\n", path);
    return ok;
}

/* 00440afc's 0041019c: a link player still on the start line is stood in */
void race_stand_in(void *user, int32_t player) { (void)user, drive_link_stand_in((int16_t)player); }

int32_t link_wait_ticks;  /* 004fbac8: 00410d80's, a link race's queue wait */

/* port (online): the extras this race runs under: the machine's own, but in a link game the host's rules (session_rules.h) where they decide the race or the cars' colours
 * (a guest without them, from an older host, keeps its own as before) */
PortExtras race_extras(void)
{
    PortExtras e = unlock_level_extras(config_current());
    e.lunar_springs = track_pick_lunar();   /* port (dep59 Lunar L2): the moon is the Lunar entry's (track_pick.h), not the switch's */
    const SessionRules *r = drive_link_on ? session_rules_active() : NULL;
    if (r == NULL) return e;
    e.difficulty = r->difficulty, e.lunar_springs = r->lunar_springs, e.lunar_gravity = r->lunar_gravity, e.rally_gravel = r->rally_gravel;
    e.extra_liveries = r->liveries, e.reverse = r->reverse;
    e.nitro = (r->cheats & EXTRAS_MARK_NITRO) != 0, e.explode = (r->cheats & EXTRAS_MARK_EXPLODE) != 0, e.turbo = (r->cheats & EXTRAS_MARK_TURBO) != 0;
    return e;
}

/* port: the car colours for this race (the mode's file extra_liveries, the CUSTOMIZE switch, and car_paint, the car showcase's Color box):
 * the player's car wears the paint the box picked, whether the console version livery (needs port.cfg's psx_dir files) or a catalogue paint
 * (car_paint.h); every rival draws its own from the race's seed, so a replay of the seed shows the same colours, and is never the
 * player's when it drives the same car. Off, nobody is repainted.
 * A rival's car is not the field's entry's: race_models.c picks the opponents' cars apart from the entries (a single race's are all the
 * first rival's, a pack's three by the player's), so its colours are decided when its file is read (drive_load, slot_colours) from the model
 * that file is, and its livery, paint and masks are that car's own. */
static int rival_paint_choice(uint32_t paint_seed, int slot, int car, int player_car, int player_paint, const char *psx_dir)
{
    uint16_t swatch[2];
    const int second = psx_dir[0] != '\0' && car >= 0 && car < CAR_PAINT_MODELS && drive_livery_swatch(psx_dir, car_model_names[car], swatch);
    return car_paint_pick(paint_seed, slot, car, player_car, player_paint, car_paint_count(car), second);
}

static uint8_t race_paint[RACE_PLAYERS];   /* port (replay colours): the paint each slot wears this race, written with its replay (drive_replay_set_paints) */
static ReplayLook race_look[RACE_PLAYERS];  /* port (dep59 step 3): the skin and paint each slot's added car wears, written with its Replay.rpx */

/* port (dep59 step 3): `slot`'s added car `car`'s skin and paint: `recorded` when not NULL, else the player's pick or a rival's as it comes; kept for the replay this race writes */
static void slot_skin(int slot, int car, int is_player, const CarLook *recorded)
{
    memset(&drive_cars.skin[slot], 0, sizeof drive_cars.skin[slot]);
    if (drive_skin_look(car, is_player, recorded, &drive_cars.skin[slot])) {
        drive_cars.livery[slot] = 0;
        drive_cars.paint_on[slot] = drive_cars.skin[slot].paint_on;
        memcpy(drive_cars.paint[slot], drive_cars.skin[slot].rgb, 3);
    }
    if (slot >= RACE_PLAYERS) return;
    memset(&race_look[slot], 0, sizeof race_look[slot]);
    snprintf(race_look[slot].skin, sizeof race_look[slot].skin, "%s", drive_cars.skin[slot].worn.skin);
    snprintf(race_look[slot].paint, sizeof race_look[slot].paint, "%s", drive_cars.skin[slot].worn.paint);
    drive_replay_set_looks(race_look);
}

/* a paint a file or another machine named for `car`, as this machine can show it (car_paint_replayed) */
static int saved_paint(int saved, int car)
{
    uint16_t swatch[2];
    const int second = drive_cars.psx_dir[0] != '\0' && car >= 0 && car < CAR_PAINT_MODELS && drive_livery_swatch(drive_cars.psx_dir, car_model_names[car], swatch);
    return car_paint_replayed(saved, car, second);
}

/* `slot`, which drives `car`, in `paint`: what its textures are then made with (drive_load_textures) */
static void slot_wears(int slot, int car, int paint)
{
    drive_cars.model[slot] = car;
    drive_cars.livery[slot] = paint == PAINT_SECOND;
    drive_cars.fixed_black[slot] = 1;
    drive_cars.paint_on[slot] = 0;
    if (paint >= PAINT_CATALOGUE && car_paint(car, paint - PAINT_CATALOGUE) != NULL) {
        memcpy(drive_cars.paint[slot], car_paint(car, paint - PAINT_CATALOGUE)->rgb, 3);
        drive_cars.paint_on[slot] = 1;
    }
}

/* the colours of `slot`, which drives `car` (a race model, car_model_names' order). In a replay whose file recorded them they are the race's own: the seed a stage set keeps, the player's choice
 * and the PS1 files may be other now, and a draw again would give other colours. */
void slot_colours(int slot, int car)
{
    const int is_player = slot == drive_cars.colours.player_slot;
    const int shared = drive_cars.colours.shared;
    int paint;
    if (is_player) {
        paint = drive_cars.colours.player_paint;
    } else if (shared && slot < drive_cars.colours.humans && slot < 8 && drive_cars.colours.paint[slot] != 0xff) {   /* port (online): a human's own pick, as its machine sent it */
        paint = saved_paint(drive_cars.colours.paint[slot], car);
    } else {   /* a rival: the race's draw; in a link game the one car it must differ from is the host's, the same on every machine */
        paint = rival_paint_choice(drive_cars.colours.seed, slot, car, shared ? drive_cars.colours.host_car : drive_cars.colours.player_car,
                                   shared ? drive_cars.colours.host_paint : drive_cars.colours.player_paint, drive_cars.psx_dir);
    }
    if (replay_of != NULL && replay_of->paint_known && slot < RACE_PLAYERS) {
        const int saved = saved_paint(replay_of->paint[slot], car);
        if (saved >= 0) paint = saved;
    }
    if (slot < RACE_PLAYERS) {
        race_paint[slot] = (uint8_t)paint;
        drive_replay_set_paints(race_paint);
    }
    slot_wears(slot, car, paint);
    CarLook recorded;
    const int replayed = replay_of != NULL && replay_of->looks_known && slot < RACE_PLAYERS;
    if (replayed) {
        snprintf(recorded.skin, sizeof recorded.skin, "%s", replay_of->looks[slot].skin);
        snprintf(recorded.paint, sizeof recorded.paint, "%s", replay_of->looks[slot].paint);
    }
    slot_skin(slot, car, is_player, replayed ? &recorded : NULL);   /* port (dep59): an added car's skin and paint */
    port_log_detail("car colours: slot %d (car %d) takes paint %d%s\n", slot, car, paint, is_player ? " (the player's)" : "");
}

/* the player's choice for `car` (the car showcase's Color box), its own colour when the files or the table no longer have it */
static int chosen_paint(const PortExtras *extras, int car)
{
    const int paint = car >= 0 && car < CAR_PAINT_SLOTS ? extras->car_paint[car] : PAINT_OWN;
    return (paint == PAINT_SECOND && drive_cars.psx_dir[0] == '\0') || paint >= PAINT_CATALOGUE + car_paint_count(car) ? PAINT_OWN : paint;
}

int slot_worn(int slot, CarLook *look)
{
    memset(look, 0, sizeof *look);
    if (!drive_cars.colours.on || slot < 0 || slot >= RACE_PLAYERS) return REPLAY_PAINT_NONE;
    *look = drive_cars.skin[slot].worn;
    return race_paint[slot];
}

void ghost_colours(int slot, int car, int paint, const CarLook *look)
{
    if (!drive_cars.colours.on || car < 0 || car >= CAR_MODELS) return;
    const int recorded = paint != REPLAY_PAINT_NONE;
    int wears = recorded ? saved_paint(paint, car) : -1;
    if (wears < 0) {
        const PortExtras extras = race_extras();
        wears = chosen_paint(&extras, car);
    }
    slot_wears(slot, car, wears);
    slot_skin(slot, car, 1, recorded ? look : NULL);
    port_log_detail("car colours: slot %d (car %d) takes paint %d (the ghost's%s)\n", slot, car, wears, recorded ? "" : ", as the player's now");
}

void rival_liveries(const RaceField *field, int player, const char *track, int replay)
{
    static CarPaintSeedKeep seed_keep;   /* port: the rivals' colours hold from one stage of a set to the next (car_paint_seed) */
    const uint32_t paint_seed = replay ? field->seed : car_paint_seed(&seed_keep, track, field->seed);
    const PortExtras extras = race_extras();
    const PortSettings settings = port_settings_load();
    memset(drive_cars.livery, 0, sizeof drive_cars.livery);
    memset(drive_cars.paint_on, 0, sizeof drive_cars.paint_on);
    memset(drive_cars.fixed_black, 0, sizeof drive_cars.fixed_black);
    memset(drive_cars.skin, 0, sizeof drive_cars.skin);   /* Car Colours off: an added car as it comes */
    memset(race_look, 0, sizeof race_look);
    drive_replay_set_looks(race_look);
    memset(&drive_cars.colours, 0, sizeof drive_cars.colours);
    memset(race_paint, REPLAY_PAINT_NONE, sizeof race_paint);
    drive_replay_set_paints(race_paint);   /* none until a slot's colours are decided (the colours off: none) */
    drive_cars.dash_rgb_on = 0;
    snprintf(drive_cars.police_choice, sizeof drive_cars.police_choice, "%s", replay || drive_link_on ? "" : extras.police_car);
    snprintf(drive_cars.police_track, sizeof drive_cars.police_track, "%s",
             replay || drive_link_on || settings.profile != PROFILE_RESTOMOD ? "" : track_police_of(track));
    drive_cars.police_seed = paint_seed;
    memset(race_police, 0, sizeof race_police);
    drive_replay_set_police(race_police);
    snprintf(drive_cars.psx_dir, sizeof drive_cars.psx_dir, "%s", settings.psx_dir);
    port_log_detail("car colours: flag %d, psx_dir \"%s\"\n", extras.extra_liveries, settings.psx_dir);
    if (!extras.extra_liveries) return;
    const int player_car = field->entries[player].car;
    const int player_paint = chosen_paint(&extras, player_car);
    drive_cars.colours.traffic_seed = field->seed;   /* the race's own: a replay recorded it, a link race shares it */
    drive_cars.colours.on = 1, drive_cars.colours.seed = paint_seed, drive_cars.colours.player_slot = player;
    drive_cars.colours.player_car = player_car, drive_cars.colours.player_paint = player_paint, drive_cars.colours.racers = field->racers;
    const SessionRules *host = drive_link_on ? session_rules_active() : NULL;
    if (host != NULL) {   /* port (online): every machine paints the same slots the same */
        drive_cars.colours.shared = 1, drive_cars.colours.humans = drive_link.humans;
        drive_cars.colours.host_car = field->entries[0].car, drive_cars.colours.host_paint = host->paint[0] != 0xff ? host->paint[0] : PAINT_OWN;
        memcpy(drive_cars.colours.paint, host->paint, sizeof drive_cars.colours.paint);
    }
    slot_colours(player, player_car);   /* the player's own is known now: the dash art asks for it before the cars are read */
}

/* port: the colour the player's car is painted with: its console livery's main colour, else the catalogue paint; 0 with neither */
int drive_cars_dash_paint(uint8_t rgb[3])
{
    const int slot = race_slot(drive_sim.race.player);
    if (slot < 0 || slot >= RACE_CARS || car_registry_stem(drive_cars.model[slot]) == NULL) return 0;
    if (drive_cars.livery[slot] && drive_cars.dash_rgb_on) return memcpy(rgb, drive_cars.dash_rgb, 3), 1;
    return drive_cars.paint_on[slot] ? (memcpy(rgb, drive_cars.paint[slot], 3), 1) : 0;
}

/* port: the player's livery or paint on the dash art's body, for the HUD's loads of the dash bank (drive_hud.dash_paint) */
int paint_dash(void *user, uint8_t *bank, size_t size)
{
    uint8_t rgb[3];
    if (user == NULL || !drive_cars_dash_paint(rgb)) return 0;
    /* port (dep59 3b): the bank is the loaded cockpit's (its dash_from's for an added car), and its name decides the glass's floor
     * (drive_livery_dash: ANSX's 72); the paint is the car's own */
    return drive_livery_dash(((const DriveHud *)user)->dash_stem, bank, size, rgb);
}
