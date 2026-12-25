/* The command line: options, usage, --race-off (split from main.c) */
#include "main_internal.h"
#include "app.h"
#include "ui.h"
#include "app_select.h"
#include "game_find.h"
#include "light_photo.h"
#include "path_expand.h"
#include "workspace.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef __APPLE__   /* Show in Finder runs `open -R` */
#include <sys/wait.h>
#include <spawn.h>

extern char **environ;
#endif

static int usage(void)
{
    fprintf(stderr, "usage: tnfs-track-editor [PROJECT] [--game PATH] [--user DIR] [--frames N] [--save] [--build] "
                    "[--install] [--select N] [--edit] [--set KEY=VALUE] [--ask quit|new|open|opencar] [--shot OUT.png]\n"
                    "       [--export-car FOLDER [--into PARENT]] [--cd DIR] [--port-data DIR] [--workspace DIR] [--pick FOLDER] [--convert-psd] [--psd-root DIR] [--race-photo [--photo-view] [--night] [--track STEM] [--race-png OUT.png] [--race-off reflections,car_colours,soft_shadow,texture_filter] [--race-scale 1|2] [--race-view follow|cockpit] [--gauge-light 0..5]]\n"
                    "       [--mask NAME] [--paint N] [--view day|night] [--lights head,side,brake,reverse,police] [--night-light PERCENT] [--night-tint R,G,B] [--preview-tex NAME] [--changes] [--card-backdrop FILE.png] [--add-photo FILE.png]... [--wide-dash FILE.png]\n"
                    "       [--engine-wav FILE.wav] [--engine-off-wav FILE.wav] [--shift-wav FILE.wav]\n"
                    "       [--test-drive [--race-off ...] [--race-scale 1|2] [--race-weather clear|fog|rain|storm]] [--wheels still|slow|fast] [--window WxH] [--reset-layout] [--light-dir DIR] [--art-dir DIR] [--ask light [--light TRACK:TIME:NODE] [--light-view 0..5] [--light-hud 0|1] [--compare off|before|four]] [--steps STEP,...]\n");
    return 0;
}

/* --race-off's comma list onto a look: 0 when a word is not a switch, or the list is too long to read whole */
int editor_race_off_apply(const char *list, RaceLook *look)
{
    char words[128];
    const int n = snprintf(words, sizeof words, "%s", list);
    if (n < 0 || (size_t)n >= sizeof words) {
        fprintf(stderr, "--race-off: the list is longer than %zu bytes\n", sizeof words - 1);
        return 0;
    }
    int ok = 1;
    for (char *w = strtok(words, ","); w != NULL; w = strtok(NULL, ",")) {
        if (strcmp(w, "reflections") == 0) look->reflections = 0;
        else if (strcmp(w, "car_colours") == 0) look->car_colours = 0;
        else if (strcmp(w, "soft_shadow") == 0) look->soft_shadow = 0;
        else if (strcmp(w, "texture_filter") == 0) look->texture_filter = 0;
        else {
            fprintf(stderr, "--race-off '%s': reflections, car_colours, soft_shadow or texture_filter (commas, no spaces)\n", w);
            ok = 0;
        }
    }
    return ok;
}

int editor_parse_args(int argc, char **argv, Options *o)
{
    memset(o, 0, sizeof *o);
    o->select = -1;
    o->light_view = -1;
    o->light_hud = -1;
    o->window_w = 0, o->window_h = 0;
    for (int i = 1; i < argc; ++i) {
        const int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--game") == 0 && has_value) o->game = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--user") == 0 && has_value) o->user = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--psd-root") == 0 && has_value) o->psd_root = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--shot") == 0 && has_value) o->shot = argv[++i];
        else if (strcmp(argv[i], "--window") == 0 && has_value) {
            char tail = '\0';
            if (sscanf(argv[++i], "%dx%d%c", &o->window_w, &o->window_h, &tail) != 2 || o->window_w < WINDOW_MIN_W || o->window_w > WINDOW_MAX_W ||
                o->window_h < WINDOW_MIN_H || o->window_h > WINDOW_MAX_H) {
                fprintf(stderr, "--window wants WxH, %d..%d by %d..%d: %s\n", WINDOW_MIN_W, WINDOW_MAX_W, WINDOW_MIN_H, WINDOW_MAX_H, argv[i]);
                return 0;
            }
        }
        else if (strcmp(argv[i], "--frames") == 0 && has_value) o->frames = atoi(argv[++i]);
        else if (strcmp(argv[i], "--select") == 0 && has_value) o->select = atoi(argv[++i]);
        else if (strcmp(argv[i], "--ask") == 0 && has_value) {
            const char *what = argv[++i];
            o->ask = strcmp(what, "quit") == 0 ? APP_ACT_QUIT : strcmp(what, "new") == 0 ? APP_ACT_NEW : strcmp(what, "open") == 0 ? APP_ACT_OPEN
                   : strcmp(what, "opencar") == 0 ? APP_ACT_OPEN_CAR : strcmp(what, "light") == 0 ? APP_ACT_OPEN_LIGHT : APP_ACT_NONE;
            if (o->ask == APP_ACT_NONE) return usage();
        } else if (strcmp(argv[i], "--export-car") == 0 && has_value) o->export_car = argv[++i];
        else if (strcmp(argv[i], "--into") == 0 && has_value) o->export_into = argv[++i];
        else if (strcmp(argv[i], "--pick") == 0 && has_value) o->pick = argv[++i];
        else if (strcmp(argv[i], "--convert-psd") == 0) o->convert_psd = 1;
        else if (strcmp(argv[i], "--race-photo") == 0) o->race_photo = 1;
        else if (strcmp(argv[i], "--photo-view") == 0) o->photo_view = 1;
        else if (strcmp(argv[i], "--night") == 0) o->night = 1;
        else if (strcmp(argv[i], "--orbit") == 0 && has_value) o->orbit = argv[++i];
        else if (strcmp(argv[i], "--big") == 0) o->big = 1;
        else if (strcmp(argv[i], "--render-scale") == 0 && has_value) o->render_scale = atoi(argv[++i]);
        else if (strcmp(argv[i], "--engine-wav") == 0 && has_value) o->sound_wav[APP_SOUND_ENGINE] = argv[++i];
        else if (strcmp(argv[i], "--engine-off-wav") == 0 && has_value) o->sound_wav[APP_SOUND_ENGINE_OFF] = argv[++i];
        else if (strcmp(argv[i], "--shift-wav") == 0 && has_value) o->sound_wav[APP_SOUND_SHIFT] = argv[++i];
        else if (strcmp(argv[i], "--own-dash") == 0 && has_value) o->own_picture[0] = argv[++i];
        else if (strcmp(argv[i], "--own-wheel") == 0 && has_value) o->own_picture[1] = argv[++i];
        else if (strcmp(argv[i], "--wide-dash") == 0 && has_value) o->wide_dash = argv[++i];
        else if (strcmp(argv[i], "--add-photo") == 0 && has_value && o->add_photo_count < 8) o->add_photo[o->add_photo_count++] = argv[++i];
        else if (strcmp(argv[i], "--card-backdrop") == 0 && has_value) o->card_backdrop = argv[++i];
        else if (strcmp(argv[i], "--shine") == 0 && has_value) o->shine = argv[++i];
        else if (strcmp(argv[i], "--soft") == 0 && has_value) o->soft = argv[++i];
        else if (strcmp(argv[i], "--model-shot") == 0 && has_value) o->model_shot = argv[++i];
        else if (strcmp(argv[i], "--wheels") == 0 && has_value) o->wheels = argv[++i];
        else if (strcmp(argv[i], "--track") == 0 && has_value) o->track = argv[++i];
        else if (strcmp(argv[i], "--race-png") == 0 && has_value) o->race_png = argv[++i];
        else if (strcmp(argv[i], "--race-off") == 0 && has_value) o->race_off = argv[++i];
        else if (strcmp(argv[i], "--race-scale") == 0 && has_value) {
            const char *v = argv[++i];
            if (strcmp(v, "1") != 0 && strcmp(v, "2") != 0) return usage();   /* 1 (640x480) or 2 (1280x960), nothing else */
            o->race_scale = v[0] - '0';
        }
        else if (strcmp(argv[i], "--race-weather") == 0 && has_value) {
            const char *v = argv[++i];
            for (int w = 0; w < RACE_WEATHERS && o->race_weather == 0; ++w)
                if (strcasecmp(v, car_race_weather_name(w)) == 0) o->race_weather = w + 1;
            if (o->race_weather == 0) return usage();   /* clear, fog, rain or storm */
        }
        else if (strcmp(argv[i], "--light-dir") == 0 && has_value) o->light_dir = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--art-dir") == 0 && has_value) o->art_dir = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--light") == 0 && has_value) o->light_pick = argv[++i];
        else if (strcmp(argv[i], "--light-hud") == 0 && has_value) {
            const char *v = argv[++i];
            if ((v[0] != '0' && v[0] != '1') || v[1] != '\0') return usage();
            o->light_hud = v[0] - '0';
        }
        else if (strcmp(argv[i], "--light-view") == 0 && has_value) {
            const char *v = argv[++i];
            if (v[0] < '0' || v[0] > '0' + LIGHT_VIEWS - 1 || v[1] != '\0') return usage();
            o->light_view = v[0] - '0';
        }
        else if (strcmp(argv[i], "--race-view") == 0 && has_value) {
            const char *v = argv[++i];
            if (strcmp(v, "follow") != 0 && strcmp(v, "cockpit") != 0) return usage();
            o->race_cockpit = strcmp(v, "cockpit") == 0;
        }
        else if (strcmp(argv[i], "--gauge-light") == 0 && has_value) {
            const char *v = argv[++i];
            if (v[0] < '0' || v[0] > '5' || v[1] != '\0') return usage();   /* 0..5: the game's gauge_light */
            o->gauge_light = v[0] - '0' + 1;
        }
        else if (strcmp(argv[i], "--compare") == 0 && has_value) {
            o->light_compare = argv[++i];
            if (strcmp(o->light_compare, "off") != 0 && strcmp(o->light_compare, "before") != 0 && strcmp(o->light_compare, "four") != 0) return usage();
        }
        else if (strcmp(argv[i], "--cd") == 0 && has_value) o->cd = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--port-data") == 0 && has_value) o->port_data = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--workspace") == 0 && has_value) o->workspace = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--set") == 0 && has_value && o->set_count < 8) o->set[o->set_count++] = argv[++i];
        else if (strcmp(argv[i], "--changes") == 0) o->changes = 1;
        else if (strcmp(argv[i], "--paint") == 0 && has_value) o->preview_paint = atoi(argv[++i]);
        else if (strcmp(argv[i], "--view") == 0 && has_value) o->view = argv[++i];
        else if (strcmp(argv[i], "--preview-tex") == 0 && has_value) o->preview_tex = argv[++i];
        else if (strcmp(argv[i], "--lights") == 0 && has_value) o->lights = argv[++i];
        else if (strcmp(argv[i], "--night-light") == 0 && has_value) o->night_light = atoi(argv[++i]);
        else if (strcmp(argv[i], "--night-tint") == 0 && has_value) o->night_tint = argv[++i];
        else if (strcmp(argv[i], "--mask") == 0 && has_value) o->mask = argv[++i];
        else if (strcmp(argv[i], "--reset-layout") == 0) o->reset_layout = 1;
        else if (strcmp(argv[i], "--edit") == 0) o->edit = 1;
        else if (strcmp(argv[i], "--steps") == 0 && has_value) o->steps = argv[++i];
        else if (strcmp(argv[i], "--save") == 0) o->save = 1;
        else if (strcmp(argv[i], "--build") == 0) o->build = 1;
        else if (strcmp(argv[i], "--install") == 0) o->install = 1;
        else if (strcmp(argv[i], "--test-drive") == 0) o->test_drive = 1;
        else if (argv[i][0] != '-' && o->dir == NULL) o->dir = argv[i];
        else return usage();
    }
    RaceLook check = car_race_look_default();
    if ((o->race_off != NULL || o->race_scale != 0 || o->race_weather != 0) && !o->race_photo && !o->test_drive) return usage();   /* the Race look is a Race photo's or a test drive's */
    if ((o->race_cockpit || o->gauge_light != 0) && !o->race_photo) return usage();   /* the dash view is a photo's: a test drive has its own camera */
    if (o->race_off != NULL && !editor_race_off_apply(o->race_off, &check)) return usage();
    if (o->wheels != NULL && strcmp(o->wheels, "still") != 0 && strcmp(o->wheels, "slow") != 0 && strcmp(o->wheels, "fast") != 0) return usage();   /* --wheels still|slow|fast */
    return 1;
}
