/* The scratch player folder of a run (car_race.h): the look's settings files, what is taken from the player's own folder, and the folder itself. */
#include "car_race.h"
#include "car_race_internal.h"
#include "formats/car_paint.h"
#include "studio/fsio.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CAR_PAINT_DIGITS 12   /* the game's CAR_PAINT_SLOTS (game/sys/port_extras.h): Studio links no game header */

static const char *const WEATHER_NAMES[RACE_WEATHERS] = { "Clear", "Fog", "Rain", "Storm" };   /* as the Look shows them */

const char RACE_LOOK_ON[] = "body_shine=4\ncar_colours=1\ncar_soft_shadow=1\ntexture_filter=1\nlight_effects=1\nlamp_flares=1\nperspective=1\nfog=1\nfog_sample=1\n"
                           "sky_fill=1\nsky_fill_below=1\npolice_glow=1\ntraffic_halo=1\n";

RaceLook car_race_look_default(void)
{
    const RaceLook look = { 1, 1, 1, 1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    return look;
}

const char *car_race_weather_name(int weather)
{
    return weather >= 0 && weather < RACE_WEATHERS ? WEATHER_NAMES[weather] : NULL;
}

void car_race_look_off(const RaceLook *look, char *out, size_t cap)
{
    if (cap == 0) return;
    out[0] = '\0';
    const char *const names[4] = { "Reflections", "Car colours", "Soft shadow", "Texture filter" };
    const int on[4] = { look->reflections, look->car_colours, look->soft_shadow, look->texture_filter };
    size_t at = 0;
    for (int i = 0; i < 4; ++i) {
        if (on[i]) continue;
        const int n = snprintf(out + at, cap - at, "%s%s", at > 0 ? ", " : "", names[i]);
        if (n < 0 || (size_t)n >= cap - at) return;   /* cut: what fits is said */
        at += (size_t)n;
    }
    int n = snprintf(out + at, cap - at, "%s%s", at > 0 ? " off" : "", look->scale == 1 ? (at > 0 ? ", 640x480" : "640x480") : "");
    if (n < 0 || (size_t)n >= cap - at) return;   /* a cut text still ends within cap */
    at += (size_t)n;
    if (look->weather > 0 && car_race_weather_name(look->weather) != NULL) n = snprintf(out + at, cap - at, "%s%s", at > 0 ? ", " : "", car_race_weather_name(look->weather));
    (void)n;
}

/* the look's lines of restomod.cfg: RACE_LOOK_ON with the four switches as `look` has them, then the render scale */
static int look_lines(const RaceLook *look, char *out, size_t cap)
{
    const int n = snprintf(out, cap, "%s", RACE_LOOK_ON);
    if (n < 0 || (size_t)n >= cap) return 0;
    struct { const char *key; int on, value; } sw[4] = { { "body_shine=", look->reflections, 4 }, { "car_colours=", look->car_colours, 1 },
                                                        { "car_soft_shadow=", look->soft_shadow, 1 }, { "texture_filter=", look->texture_filter, 1 } };
    for (int i = 0; i < 4; ++i) {   /* the key's line is in RACE_LOOK_ON at its on value: written over with 0 when the switch is off (same length: one digit) */
        char *line = strstr(out, sw[i].key);
        if (line != NULL && !sw[i].on) line[strlen(sw[i].key)] = '0';
    }
    const size_t used = strlen(out);
    const int m = snprintf(out + used, cap - used, "render_scale=%d\nfullscreen=0\n", look->scale == 1 ? 1 : 2);   /* every run the Studio starts is in a window, never full screen over the Studio (the profile's default is full screen) */
    return m > 0 && (size_t)m < cap - used;
}

int car_race_paint_digit(const ExportCar *car, const uint8_t *rgb)
{
    if (car == NULL || rgb == NULL || car->model < 0 || car->model >= CAR_PAINT_DIGITS) return 0;
    for (int k = 0; k < car_paint_count(car->model) && 2 + k <= 15; ++k) {
        const CarPaint *p = car_paint(car->model, k);
        if (p != NULL && memcmp(p->rgb, rgb, 3) == 0) return 2 + k;
    }
    return 0;
}

int car_race_user_files(const char *user, int night, const RaceLook *look, char *why, size_t why_cap)
{
    char path[EXPORT_PATH + 32], mode[1024], lines[640];
    static const char PORT[] = "profile=restomod\nfullscreen=0\n";   /* a window, never full screen over the Studio: the key is free in every mode, so the game reads it from either file; both say it */
    const RaceLook fallback = car_race_look_default();
    if (!look_lines(look != NULL ? look : &fallback, lines, sizeof lines)) return refuse(why, why_cap, "the look's settings are too long");
    const RaceLook *l = look != NULL ? look : &fallback;
    if (l->format == 1 || l->format == 2) {
        const size_t used = strlen(lines);
        snprintf(lines + used, sizeof lines - used, "format=%s\n", l->format == 1 ? "16:9" : "21:9");
    }
    char paint[CAR_PAINT_DIGITS + 16] = "";   /* Preview's colour: the game honours car_paint only with extra_liveries on */
    if (l->paint > 0) {
        if (l->paint_model < 0 || l->paint_model >= CAR_PAINT_DIGITS || l->paint > 15) return refuse(why, why_cap, "the paint %d of car %d is not one the game has", l->paint, l->paint_model);
        memset(paint, '0', (size_t)l->paint_model + 1);
        paint[l->paint_model] = "0123456789abcdef"[l->paint];
        snprintf(paint + l->paint_model + 1, sizeof paint - (size_t)l->paint_model - 1, "\n");
    }
    const int n = l->paint > 0 ? snprintf(mode, sizeof mode, "%sextra_liveries=1\ncar_paint=%slight_time=%s\n", lines, paint, night ? "night" : "day")
                               : snprintf(mode, sizeof mode, "%sextra_liveries=0\nlight_time=%s\n", lines, night ? "night" : "day");
    if (n < 0 || (size_t)n >= sizeof mode) return refuse(why, why_cap, "the look's settings are too long");
    const char *const parts[2] = { PORT, mode };
    const char *const names[2] = { "port.cfg", "restomod.cfg" };
    for (int i = 0; i < 2; ++i) {
        if (snprintf(path, sizeof path, "%s/%s", user, names[i]) >= (int)sizeof path) return refuse(why, why_cap, "the path is too long: %s", user);
        FILE *f = fopen(path, "wb");
        const size_t n = strlen(parts[i]);
        const int ok = f != NULL && fwrite(parts[i], 1, n, f) == n;
        if (f != NULL && fclose(f) != 0) return refuse(why, why_cap, "cannot write %s: %s", path, strerror(errno));
        if (!ok) return refuse(why, why_cap, "cannot write %s: %s", path, strerror(errno));
    }
    return 1;
}

static char player_dir[EXPORT_PATH];
static char *slurp(const char *path, size_t *size);

void car_race_set_player(const char *dir)
{
    snprintf(player_dir, sizeof player_dir, "%s", dir != NULL ? dir : "");
}

int car_race_player_dir(const char *user, const char *pref, char *out, size_t cap)
{
    const char *pick = user != NULL && user[0] != '\0' ? user : pref != NULL ? pref : "";
    size_t n = strlen(pick);
    while (n > 1 && pick[n - 1] == '/') --n;
    if (cap == 0) return 0;
    if (n == 0 || n >= cap) return out[0] = '\0', 0;
    memcpy(out, pick, n);
    out[n] = '\0';
    return 1;
}

static const char *const PLAYER_KEYS[] = { "format", "refresh_hz", "scale", "fov_adjust", "view_ultra", "perspective", "texture_filter", "fog", "f3_ultra", "render_scale", "render_bands",
                                           "light_effects", "car_soft_shadow", "fog_sample", "sky_fill", "sky_fill_below", "body_shine", "shine_soft", "lamp_flares", "lamp_halos", NULL };

/* the last line of `key=N` (a digit) in the player's port.cfg and restomod.cfg, `def` when there is none or no player folder */
static int player_digit(const char *key, int def)
{
    static const char *const NAMES[] = { "port.cfg", "restomod.cfg" };
    const size_t klen = strlen(key);
    int value = def;
    if (player_dir[0] == '\0') return def;
    for (int i = 0; i < 2; ++i) {
        char path[EXPORT_PATH + 32];
        size_t size = 0;
        if (snprintf(path, sizeof path, "%s/%s", player_dir, NAMES[i]) >= (int)sizeof path) continue;
        char *text = slurp(path, &size);
        if (text == NULL) continue;
        for (const char *at = text; (at = strstr(at, key)) != NULL; at += klen)
            if ((at == text || at[-1] == '\n') && at[klen] == '=' && at[klen + 1] >= '0' && at[klen + 1] <= '9') value = at[klen + 1] - '0';   /* the last line wins */
        free(text);
    }
    return value;
}

int car_race_player_shine_soft(void)
{
    return player_digit("shine_soft", 1) == 1;   /* Restomod's default is on; a line in the player's files says otherwise */
}

int car_race_player_light_engine(void)
{
    const int engine = player_digit("light_engine", 0);
    return engine == 1 || engine == 2 ? engine : 0;
}

int car_race_player_render_scale(void)
{
    const int scale = player_digit("render_scale", 2);   /* Restomod's default; the setting is 1..3 */
    return scale < 1 ? 1 : scale > 3 ? 3 : scale;
}

static int player_key(const char *line, size_t len)
{
    const char *eq = memchr(line, '=', len);
    if (eq == NULL) return 0;
    for (const char *const *k = PLAYER_KEYS; *k != NULL; ++k)
        if (strlen(*k) == (size_t)(eq - line) && memcmp(*k, line, (size_t)(eq - line)) == 0) return 1;
    return 0;
}

static char *slurp(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    rewind(f);
    char *text = n >= 0 && n < (1 << 20) ? malloc((size_t)n + 1) : NULL;
    if (text != NULL && fread(text, 1, (size_t)n, f) != (size_t)n) free(text), text = NULL;
    fclose(f);
    if (text != NULL) text[n] = '\0', *size = (size_t)n;
    return text;
}

/* `from`'s lines whose key is a player option (keep = 1) or all the others (keep = 0), appended to `out` */
static size_t pick_lines(const char *from, size_t size, int keep, char *out, size_t at)
{
    for (size_t pos = 0; pos < size;) {
        const char *line = from + pos;
        const char *end = memchr(line, '\n', size - pos);
        size_t len = end != NULL ? (size_t)(end - line) : size - pos;
        pos += len + 1;
        if (len > 0 && line[len - 1] == '\r') len--;
        if (len == 0 || player_key(line, len) != keep) continue;
        memcpy(out + at, line, len), at += len;
        out[at++] = '\n';
    }
    return at;
}

/* the graphics keys of `dir`'s port.cfg and restomod.cfg in place of the ones the scratch `user` has */
static int graphics_from(const char *dir, const char *user, char *why, size_t why_cap)
{
    static const char *const NAMES[] = { "port.cfg", "restomod.cfg" };
    if (dir[0] == '\0') return 1;
    for (int i = 0; i < 2; ++i) {
        char path[EXPORT_PATH + 32];
        size_t psize = 0, ssize = 0;
        if (snprintf(path, sizeof path, "%s/%s", dir, NAMES[i]) >= (int)sizeof path) continue;
        char *mine = slurp(path, &psize);
        if (mine == NULL) continue;
        if (snprintf(path, sizeof path, "%s/%s", user, NAMES[i]) >= (int)sizeof path) {
            free(mine);
            return refuse(why, why_cap, "the path is too long: %s", user);
        }
        char *scratch = slurp(path, &ssize);
        char *out = malloc(psize + ssize + 2);
        int ok = out != NULL;
        if (ok) {
            size_t at = scratch != NULL ? pick_lines(scratch, ssize, 0, out, 0) : 0;
            at = pick_lines(mine, psize, 1, out, at);
            FILE *f = fopen(path, "wb");
            ok = f != NULL && fwrite(out, 1, at, f) == at;
            if (f != NULL && fclose(f) != 0) ok = 0;
        }
        free(out), free(scratch), free(mine);
        if (!ok) return refuse(why, why_cap, "cannot write %s: %s", path, strerror(errno));
    }
    return 1;
}

/* 1 when `text` (size bytes) has a line `key=...` for the key of `line` (len bytes, no newline) */
static int text_has_key(const char *text, size_t size, const char *line, size_t len)
{
    const char *eq = memchr(line, '=', len);
    if (eq == NULL) return 0;
    const size_t key = (size_t)(eq - line);
    for (size_t pos = 0; pos < size;) {
        const char *at = text + pos, *end = memchr(at, '\n', size - pos);
        const size_t n = end != NULL ? (size_t)(end - at) : size - pos;
        pos += n + 1;
        if (n > key && memcmp(at, line, key) == 0 && at[key] == '=') return 1;
    }
    return 0;
}

/* the controllers' files: at most this many, each "controls/<model>.controls" under BANK_NAME */
enum { BANKS_MAX = 32, BANK_NAME = 300 };

/* a copy of `dir`'s `name` file into `user`, as it is (not there: nothing) */
static int copy_file_from(const char *dir, const char *user, const char *name, char *why, size_t why_cap)
{
    char path[EXPORT_PATH + BANK_NAME];
    size_t size = 0;
    if (dir[0] == '\0' || snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) return 1;
    char *text = slurp(path, &size);
    if (text == NULL) return 1;
    int ok = snprintf(path, sizeof path, "%s/%s", user, name) < (int)sizeof path;
    FILE *f = ok ? fopen(path, "wb") : NULL;
    ok = f != NULL && fwrite(text, 1, size, f) == size;
    if (f != NULL && fclose(f) != 0) ok = 0;
    free(text);
    return ok ? 1 : refuse(why, why_cap, "cannot write %s/%s: %s", user, name, strerror(errno));
}

/* `dir`'s `name` text merged into the scratch's file of the same name: the scratch's own lines first, then every key=value line of the player's whose key they do not set (not there: nothing) */
static int merge_file_from(const char *dir, const char *user, const char *name, char *why, size_t why_cap)
{
    char path[EXPORT_PATH + 32];
    size_t psize = 0, ssize = 0;
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) return 1;
    char *mine = slurp(path, &psize);
    if (mine == NULL) return 1;
    if (snprintf(path, sizeof path, "%s/%s", user, name) >= (int)sizeof path) {
        free(mine);
        return refuse(why, why_cap, "the path is too long: %s", user);
    }
    char *scratch = slurp(path, &ssize);
    char *out = malloc(psize + ssize + 2);
    int ok = out != NULL;
    if (ok) {
        size_t at = 0;
        if (scratch != NULL) memcpy(out, scratch, ssize), at = ssize;
        if (at > 0 && out[at - 1] != '\n') out[at++] = '\n';
        for (size_t pos = 0; pos < psize;) {
            const char *line = mine + pos, *end = memchr(line, '\n', psize - pos);
            size_t len = end != NULL ? (size_t)(end - line) : psize - pos;
            pos += len + 1;
            if (len > 0 && line[len - 1] == '\r') len--;
            if (len == 0 || text_has_key(out, at, line, len) || memchr(line, '=', len) == NULL) continue;
            if (len > 8 && memcmp(line, "profile=", 8) == 0) continue;   /* the run fixes the mode, in port.cfg */
            memcpy(out + at, line, len), at += len;
            out[at++] = '\n';
        }
        FILE *f = fopen(path, "wb");
        ok = f != NULL && fwrite(out, 1, at, f) == at;
        if (f != NULL && fclose(f) != 0) ok = 0;
    }
    free(out), free(scratch), free(mine);
    return ok ? 1 : refuse(why, why_cap, "cannot write %s: %s", path, strerror(errno));
}

/* port: each controller model's own file (game/sys/control_banks.h), in a settings folder's controls/: they go wherever controls.cfg goes */
/* `dir`'s files, as "controls/<model>.controls"; returns how many, 0 with no folder */
static int banks_of(const char *dir, char (*names)[BANK_NAME])
{
    static const char EXT[] = ".controls";
    char path[EXPORT_PATH + 32];
    if (dir[0] == '\0' || snprintf(path, sizeof path, "%s/controls", dir) >= (int)sizeof path) return 0;
    DIR *d = opendir(path);
    int n = 0;
    for (struct dirent *e = d != NULL ? readdir(d) : NULL; e != NULL && n < BANKS_MAX; e = readdir(d)) {
        const size_t len = strlen(e->d_name);
        if (len > sizeof EXT - 1 && len + 10 < BANK_NAME && strcmp(e->d_name + len - (sizeof EXT - 1), EXT) == 0)
            snprintf(names[n++], BANK_NAME, "controls/%s", e->d_name);
    }
    if (d != NULL) closedir(d);
    return n;
}

/* `dir`'s controls/, made if missing (its parent is there) */
static void banks_folder(const char *dir)
{
    char path[EXPORT_PATH + 32];
    if (snprintf(path, sizeof path, "%s/controls", dir) < (int)sizeof path) mkdir(path, 0777);
}

static int copy_banks(const char *from, const char *user, char *why, size_t why_cap)
{
    char names[BANKS_MAX][BANK_NAME];
    const int n = banks_of(from, names);
    if (n > 0) banks_folder(user);
    for (int i = 0; i < n; ++i)
        if (!copy_file_from(from, user, names[i], why, why_cap)) return 0;
    return 1;
}

int car_race_player_whole(const char *user, char *why, size_t why_cap)
{
    static const char *const COPIED[] = { "config.dat", "controls.cfg" };   /* as they are: the exe's transmission and units, the pad's and keyboard's map */
    static const char *const MERGED[] = { "port.cfg", "restomod.cfg" };      /* the scratch's keys win (profile, window, the look); the player's other keys come along */
    if (player_dir[0] == '\0') {
        fprintf(stderr, "drive: no player folder known, the drive runs with the game's defaults\n");
        return 1;
    }
    for (size_t i = 0; i < sizeof COPIED / sizeof COPIED[0]; i++) {
        char path[EXPORT_PATH + 32];
        const int there = snprintf(path, sizeof path, "%s/%s", player_dir, COPIED[i]) < (int)sizeof path && access(path, R_OK) == 0;
        if (!copy_file_from(player_dir, user, COPIED[i], why, why_cap)) return 0;
        fprintf(stderr, "drive: player folder %s: %s %s\n", player_dir, COPIED[i], there ? "copied" : "not there");
    }
    for (size_t i = 0; i < sizeof MERGED / sizeof MERGED[0]; i++) {
        if (!merge_file_from(player_dir, user, MERGED[i], why, why_cap)) return 0;
        fprintf(stderr, "drive: player folder %s: %s merged\n", player_dir, MERGED[i]);
    }
    return copy_banks(player_dir, user, why, why_cap);
}

/* the keys the Track light drive fixes, each at the value it is shown at; its render scale is the player's (car_race_player_render_scale), written in front of these */
static const char MAX_LOOK[] = "format=16:9\nfullscreen=0\nlamp_halos=1\nshine_soft=1\nreflectors=1\nheadlight_beams=1\nsun_shadow=1\n"
                               "body_shine=4\ncar_colours=1\ncar_soft_shadow=1\ntexture_filter=1\nlight_effects=1\nlamp_flares=1\nperspective=1\nfog=1\nfog_sample=1\n"
                               "sky_fill=1\nsky_fill_below=1\npolice_glow=1\ntraffic_halo=1\n";

/* 1 when the line `line` (len bytes, no newline) sets a key of `forced` (lines of key=value, each ending in a newline) */
static int forced_key(const char *forced, const char *line, size_t len)
{
    const char *eq = memchr(line, '=', len);
    if (eq == NULL) return 0;
    const size_t key = (size_t)(eq - line);
    for (const char *at = forced; *at != '\0'; at = strchr(at, '\n') + 1)
        if (strncmp(at, line, key) == 0 && at[key] == '=') return 1;
    return 0;
}

/* the lines of `forced` the game reads from port.cfg alone (its mode: in a mode file it is not read, and without it the game opens in Stock); into `out`, their length */
static size_t machine_lines(const char *forced, char *out)
{
    size_t at = 0;
    for (const char *line = forced; *line != '\0'; line = strchr(line, '\n') + 1)
        if (strncmp(line, "profile=", 8) == 0) {
            const size_t len = (size_t)(strchr(line, '\n') + 1 - line);
            memcpy(out + at, line, len), at += len;
        }
    return at;
}

int car_race_force_max_look(const char *user, char *why, size_t why_cap)
{
    char lines[sizeof MAX_LOOK + 32];
    snprintf(lines, sizeof lines, "render_scale=%d\n%s", car_race_player_render_scale(), MAX_LOOK);
    return car_race_force_lines(user, lines, why, why_cap);
}

int car_race_force_light(const char *user, char *why, size_t why_cap)
{
    return car_race_force_lines(user, "lamp_halos=1\nshine_soft=1\nreflectors=1\nheadlight_beams=1\nsun_shadow=1\n", why, why_cap);
}

int car_race_force_lines(const char *user, const char *forced, char *why, size_t why_cap)
{
    static const char *const NAMES[] = { "port.cfg", "restomod.cfg" };
    for (int i = 0; i < 2; ++i) {
        char path[EXPORT_PATH + 32];
        size_t size = 0;
        if (snprintf(path, sizeof path, "%s/%s", user, NAMES[i]) >= (int)sizeof path) return refuse(why, why_cap, "the path is too long: %s", user);
        char *text = slurp(path, &size);
        char *out = malloc(size + strlen(forced) + 2);
        if (out == NULL) {
            free(text);
            return refuse(why, why_cap, "cannot write %s: out of memory", path);
        }
        size_t at = 0;
        for (size_t pos = 0; text != NULL && pos < size;) {
            const char *line = text + pos;
            const char *end = memchr(line, '\n', size - pos);
            const size_t len = end != NULL ? (size_t)(end - line) : size - pos;
            pos += len + 1;
            if (len == 0 || forced_key(forced, line, len)) continue;
            memcpy(out + at, line, len), at += len;
            out[at++] = '\n';
        }
        if (i == 1) memcpy(out + at, forced, strlen(forced)), at += strlen(forced);
        else at += machine_lines(forced, out + at);
        FILE *f = fopen(path, "wb");
        const int ok = f != NULL && fwrite(out, 1, at, f) == at;
        const int closed = f == NULL || fclose(f) == 0;
        free(out), free(text);
        if (!ok || !closed) return refuse(why, why_cap, "cannot write %s: %s", path, strerror(errno));
    }
    return 1;
}

int car_race_temp(char *temp, size_t temp_cap, char *user, size_t user_cap, char *why, size_t why_cap)
{
    char path[EXPORT_PATH];
    const int n = snprintf(path, sizeof path, "%s/studio-race-XXXXXX", fsio_temp_dir());
    if (n < 0 || (size_t)n >= sizeof path || mkdtemp(path) == NULL) return refuse(why, why_cap, "cannot make a scratch folder: %s", strerror(errno));
    if (snprintf(temp, temp_cap, "%s", path) >= (int)temp_cap || snprintf(user, user_cap, "%s/user", path) >= (int)user_cap || mkdir(user, 0777) != 0) {
        const int err = errno;
        rmdir(path);
        return refuse(why, why_cap, "cannot make a scratch folder: %s", strerror(err != 0 ? err : ENAMETOOLONG));
    }
    return 1;
}

int car_race_temp_remove(const char *temp)
{
    const char *slash = temp != NULL ? strrchr(temp, '/') : NULL;
    if (slash == NULL || strncmp(slash + 1, "studio-race-", 12) != 0) return 0;   /* only what car_race_temp made */
    struct stat st;
    if (lstat(temp, &st) != 0 || !S_ISDIR(st.st_mode)) return lstat(temp, &st) != 0;
    return fsio_remove_tree(temp);
}


static char studio_dir[EXPORT_PATH];

void car_race_set_studio(const char *dir)
{
    snprintf(studio_dir, sizeof studio_dir, "%s", dir != NULL ? dir : "");
}

/* what a drive keeps: the first COPIED_N go back to the game as they are, the last two are merged under what the run sets */
static const char *const STUDIO_FILES[] = { "config.dat", "controls.cfg", "stock.cfg", "restored.cfg", "port.cfg", "restomod.cfg" };
enum { STUDIO_FILES_N = 6, COPIED_N = 4 };

const char *car_race_studio_dir(void) { return studio_dir; }

int car_race_studio_window(char *why, size_t why_cap)
{
    char path[EXPORT_PATH + 32];
    if (studio_dir[0] == '\0' || snprintf(path, sizeof path, "%s/port.cfg", studio_dir) >= (int)sizeof path) return refuse(why, why_cap, "Studio has no settings folder in this run");
    ExchangeError err = { 0 };
    if (access(path, F_OK) != 0 && !fsio_write_atomic(path, (const uint8_t *)"", 0, &err)) return refuse(why, why_cap, "cannot write %s", path);
    return car_race_force_lines(studio_dir, "profile=restomod\nfullscreen=0\n", why, why_cap);
}

int car_race_studio_own(void)
{
    char path[EXPORT_PATH + 32];
    for (int i = 0; i < STUDIO_FILES_N && studio_dir[0] != '\0'; ++i)
        if (snprintf(path, sizeof path, "%s/%s", studio_dir, STUDIO_FILES[i]) < (int)sizeof path && access(path, F_OK) == 0) return 1;
    char names[BANKS_MAX][BANK_NAME];
    return banks_of(studio_dir, names) > 0;
}

int car_race_studio_reset(char *why, size_t why_cap)
{
    char path[EXPORT_PATH + 32];
    for (int i = 0; i < STUDIO_FILES_N && studio_dir[0] != '\0'; ++i)
        if (snprintf(path, sizeof path, "%s/%s", studio_dir, STUDIO_FILES[i]) < (int)sizeof path && remove(path) != 0 && errno != ENOENT)
            return refuse(why, why_cap, "cannot remove %s: %s", path, strerror(errno));
    char names[BANKS_MAX][BANK_NAME], bank[EXPORT_PATH + BANK_NAME];
    for (int i = 0, n = banks_of(studio_dir, names); i < n; ++i)
        if (snprintf(bank, sizeof bank, "%s/%s", studio_dir, names[i]) < (int)sizeof bank && remove(bank) != 0 && errno != ENOENT)
            return refuse(why, why_cap, "cannot remove %s: %s", bank, strerror(errno));
    return 1;
}

/* <from dir>/<name> kept as Studio's <as>; not there: nothing */
static int studio_take(const char *dir, const char *name, const char *as, int *taken, char *why, size_t why_cap)
{
    char from[EXPORT_PATH + BANK_NAME], to[EXPORT_PATH + BANK_NAME];
    if (snprintf(from, sizeof from, "%s/%s", dir, name) >= (int)sizeof from || snprintf(to, sizeof to, "%s/%s", studio_dir, as) >= (int)sizeof to) return refuse(why, why_cap, "the path is too long: %s", dir);
    size_t size = 0;
    char *text = slurp(from, &size);
    if (text == NULL) return 1;
    ExchangeError err = { 0 };
    const int ok = fsio_write_atomic(to, (const uint8_t *)text, size, &err);
    free(text);
    if (!ok) return refuse(why, why_cap, "cannot keep %s in %s", as, studio_dir);
    ++*taken;
    return 1;
}

int car_race_studio_copy(int mode, char *why, size_t why_cap)
{
    static const char *const MODE_FILES[] = { "stock.cfg", "restored.cfg", "restomod.cfg" };
    static const char *const AS_THEY_ARE[] = { "config.dat", "controls.cfg", "port.cfg" };
    int taken = 0;
    if (studio_dir[0] == '\0') return refuse(why, why_cap, "Studio has no settings folder in this run");
    if (player_dir[0] == '\0') return refuse(why, why_cap, "the installed game's settings are not found");
    if (!car_race_studio_reset(why, why_cap)) return 0;
    for (size_t i = 0; i < sizeof AS_THEY_ARE / sizeof AS_THEY_ARE[0]; ++i)
        if (!studio_take(player_dir, AS_THEY_ARE[i], AS_THEY_ARE[i], &taken, why, why_cap)) return 0;
    if (!studio_take(player_dir, MODE_FILES[mode], "restomod.cfg", &taken, why, why_cap)) return 0;
    char names[BANKS_MAX][BANK_NAME];
    const int banks = banks_of(player_dir, names);
    if (banks > 0) banks_folder(studio_dir);
    for (int i = 0; i < banks; ++i)
        if (!studio_take(player_dir, names[i], names[i], &taken, why, why_cap)) return 0;
    return taken > 0 ? 1 : refuse(why, why_cap, "the installed game has no settings yet: %s", player_dir);
}

/* the edition= line is the run's own (Test drive names its pieces with it): never a change, never kept */
static int edition_line(const char *line, size_t len) { return len >= 8 && memcmp(line, "edition=", 8) == 0; }

static size_t without_edition(char *text, size_t size)
{
    size_t out = 0;
    for (size_t at = 0; at < size;) {
        const char *end = memchr(text + at, '\n', size - at);
        const size_t n = end != NULL ? (size_t)(end - (text + at)) + 1 : size - at;
        if (!edition_line(text + at, n)) memmove(text + out, text + at, n), out += n;
        at += n;
    }
    return out;
}

static int copy_as(const char *from, const char *to, char *why, size_t why_cap)
{
    size_t size = 0;
    char *text = slurp(from, &size);
    if (text == NULL) return 1;
    ExchangeError err = { 0 };
    const int ok = fsio_write_atomic(to, (const uint8_t *)text, size, &err);
    free(text);
    return ok ? 1 : refuse(why, why_cap, "cannot write %s", to);
}

#define CONFIG_BASE "config.base"

/* what the scratch folder held when the last run started, to tell a change made in it from what was put there */
static char *before[STUDIO_FILES_N];
static size_t before_size[STUDIO_FILES_N];
static char before_bank_name[BANKS_MAX][BANK_NAME];
static char *before_bank[BANKS_MAX];
static int before_banks;

static void remember(const char *user)
{
    for (int i = 0; i < STUDIO_FILES_N; ++i) {
        char path[EXPORT_PATH + 32];
        free(before[i]);
        before[i] = NULL, before_size[i] = 0;
        if (snprintf(path, sizeof path, "%s/%s", user, STUDIO_FILES[i]) < (int)sizeof path) before[i] = slurp(path, &before_size[i]);
    }
    for (int i = 0; i < before_banks; ++i) free(before_bank[i]), before_bank[i] = NULL;
    before_banks = banks_of(user, before_bank_name);
    for (int i = 0; i < before_banks; ++i) {
        char path[EXPORT_PATH + BANK_NAME];
        size_t size = 0;
        if (snprintf(path, sizeof path, "%s/%s", user, before_bank_name[i]) < (int)sizeof path) before_bank[i] = slurp(path, &size);
    }
}

/* `line` is a whole line of one of the settings files the run started with */
static int was_there(const char *line, size_t len)
{
    for (int i = 0; i < STUDIO_FILES_N; ++i) {
        for (const char *at = before[i]; at != NULL && *at != '\0';) {
            const size_t n = strcspn(at, "\n");
            if (n == len && memcmp(at, line, len) == 0) return 1;
            at += n + (at[n] == '\n');
        }
    }
    return 0;
}

/* a controller's file the run made (the game moving an old controls.cfg into it: all its lines were there) or changed */
static int bank_changed(const char *user)
{
    char names[BANKS_MAX][BANK_NAME];
    int changed = 0;
    for (int i = 0, n = banks_of(user, names); i < n && !changed; ++i) {
        char path[EXPORT_PATH + BANK_NAME];
        size_t size = 0;
        if (snprintf(path, sizeof path, "%s/%s", user, names[i]) >= (int)sizeof path) continue;
        char *text = slurp(path, &size);
        if (text == NULL) continue;
        int b = 0;
        while (b < before_banks && strcmp(before_bank_name[b], names[i]) != 0) ++b;
        if (b < before_banks) changed = before_bank[b] == NULL || strcmp(text, before_bank[b]) != 0;
        else
            for (const char *at = text; *at != '\0' && !changed;) {
                const size_t len = strcspn(at, "\n");
                changed = len > 0 && !was_there(at, len);
                at += len + (at[len] == '\n');
            }
        free(text);
    }
    return changed;
}

/* the person changed something in the run: config.dat differs, or a settings line is new. The lines the game writes by itself are no change; nor is a config.dat where
 * there was none (the game makes it from the CD's). */
static int changed_in(const char *user)
{
    static const char *const BY_ITSELF[] = { "camera_kind=0", "psx_dir=" };
    int changed = 0;
    for (int i = 0; i < STUDIO_FILES_N && !changed; ++i) {
        char path[EXPORT_PATH + 32];
        size_t size = 0;
        if (snprintf(path, sizeof path, "%s/%s", user, STUDIO_FILES[i]) >= (int)sizeof path) continue;
        char *text = slurp(path, &size);
        if (text == NULL) continue;
        if (strcmp(STUDIO_FILES[i], "config.dat") == 0) changed = before[i] != NULL && (size != before_size[i] || memcmp(text, before[i], size) != 0);
        else
            for (const char *at = text; *at != '\0' && !changed;) {
                const size_t n = strcspn(at, "\n");
                int by_itself = n == 0 || edition_line(at, n);
                for (size_t k = 0; k < sizeof BY_ITSELF / sizeof BY_ITSELF[0]; ++k) by_itself |= n == strlen(BY_ITSELF[k]) && memcmp(at, BY_ITSELF[k], n) == 0;
                changed = !by_itself && !was_there(at, n);
                at += n + (at[n] == '\n');
            }
        free(text);
    }
    return changed;
}

static int settings_in(const char *user, char *why, size_t why_cap)
{
    const char *const from = car_race_studio_own() ? studio_dir : player_dir;
    if (from[0] == '\0') return 1;
    if (!graphics_from(from, user, why, why_cap)) return 0;
    for (int i = 0; i < STUDIO_FILES_N; ++i)
        if (!(i < COPIED_N ? copy_file_from : merge_file_from)(from, user, STUDIO_FILES[i], why, why_cap)) return 0;
    return copy_banks(from, user, why, why_cap);
}

int car_race_studio_settings(const char *user, char *why, size_t why_cap)
{
    if (studio_dir[0] == '\0') return 1;
    int ok = settings_in(user, why, why_cap);
    /* no config.dat from anywhere (no game installed): the one an earlier drive's game made, so that a change in it can be told */
    char path[EXPORT_PATH + 32], base[EXPORT_PATH + 32];
    if (ok && snprintf(path, sizeof path, "%s/config.dat", user) < (int)sizeof path && access(path, F_OK) != 0 && snprintf(base, sizeof base, "%s/%s", studio_dir, CONFIG_BASE) < (int)sizeof base && access(base, F_OK) == 0)
        ok = copy_as(base, path, why, why_cap);
    remember(user);
    return ok;
}

int car_race_studio_keep(const char *user, char *why, size_t why_cap)
{
    if (studio_dir[0] == '\0') return 1;
    if (before[0] == NULL) {   /* STUDIO_FILES[0] is config.dat */
        char made[EXPORT_PATH + 32], base[EXPORT_PATH + 32];
        if (snprintf(made, sizeof made, "%s/config.dat", user) < (int)sizeof made && access(made, F_OK) == 0 && snprintf(base, sizeof base, "%s/%s", studio_dir, CONFIG_BASE) < (int)sizeof base &&
            !copy_as(made, base, why, why_cap))
            return 0;
    }
    if (!changed_in(user) && !bank_changed(user)) return 1;
    for (int i = 0; i < STUDIO_FILES_N; ++i) {
        char from[EXPORT_PATH + 32], to[EXPORT_PATH + 32];
        if (snprintf(from, sizeof from, "%s/%s", user, STUDIO_FILES[i]) >= (int)sizeof from || snprintf(to, sizeof to, "%s/%s", studio_dir, STUDIO_FILES[i]) >= (int)sizeof to)
            return refuse(why, why_cap, "the path is too long: %s", studio_dir);
        size_t size = 0;
        char *text = slurp(from, &size);
        if (text == NULL) {
            if (strcmp(STUDIO_FILES[i], "port.cfg") == 0) (void)remove(to);   /* the game moved it into the mode's file: an old one would come back over it */
            continue;
        }
        if (strcmp(STUDIO_FILES[i], "config.dat") != 0) size = without_edition(text, size);
        ExchangeError err = { 0 };
        const int ok = fsio_write_atomic(to, (const uint8_t *)text, size, &err);
        free(text);
        if (!ok) return refuse(why, why_cap, "cannot keep %s in %s", STUDIO_FILES[i], studio_dir);
    }
    char names[BANKS_MAX][BANK_NAME];
    const int banks = banks_of(user, names);
    if (banks > 0) banks_folder(studio_dir);
    for (int i = 0; i < banks; ++i) {
        int taken = 0;
        if (!studio_take(user, names[i], names[i], &taken, why, why_cap)) return 0;
    }
    return 1;
}
