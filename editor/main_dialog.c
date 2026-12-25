/* The native folder and file dialogs, and Show in Finder (split from main.c) */
#include "app_dash_own.h"
#include "app_wide_dash.h"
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

/* The native folder dialog (SDL3's: the system's own) is asynchronous and its callback may come from another thread: it leaves the folder here,
 * and the main loop takes it. */
typedef struct {
    SDL_Mutex *lock;
    int open;                /* a dialog is on screen */
    int ready;               /* it was answered: `path` is the folder, "" when it was cancelled */
    AppAction kind;          /* APP_ACT_NEW, APP_ACT_OPEN, APP_ACT_OPEN_CAR, APP_ACT_LIGHT_PICK or APP_ACT_WORKSPACE_PICK (folders); APP_ACT_BACKDROP_PICK (a PNG file) */
    char path[APP_PATH];
} Dialog;

static Dialog g_dialog;

static void SDLCALL dialog_done(void *userdata, const char *const *list, int filter)
{
    Dialog *d = userdata;
    (void)filter;
    SDL_LockMutex(d->lock);
    snprintf(d->path, sizeof d->path, "%s", list != NULL && list[0] != NULL ? list[0] : "");
    d->ready = 1;
    d->open = 0;
    SDL_UnlockMutex(d->lock);
}

/* Shows the dialog for what `kind` asks, starting where the project that is open lives (its folder's parent). */
void editor_dialog_start(SDL_Window *win, App *a, AppAction kind)
{
    if (g_dialog.lock == NULL) g_dialog.lock = SDL_CreateMutex();
    if (g_dialog.lock == NULL || g_dialog.open) return;
    char where[APP_PATH];
    if (kind == APP_ACT_LIGHT_PICK) {   /* beside the light folder's own parent */
        snprintf(where, sizeof where, "%s", a->light_dir);
        char *slash = strrchr(where, '/');
        if (slash != NULL && slash != where) *slash = '\0';
    } else app_dialog_dir(a, kind, where, sizeof where);   /* the workspace's cars/ or tracks/, else the open project's parent, else "": the system's own place */
    g_dialog.open = 1;
    g_dialog.ready = 0;
    g_dialog.kind = kind;
    SDL_ShowOpenFolderDialog(dialog_done, &g_dialog, win, where[0] != '\0' ? where : NULL, false);
}

/* The file dialog for a PNG picture (the card photo's backdrop, or a showcase photo: `kind`), starting beside the picture already chosen, else where the open car lives */
void editor_file_dialog_start(SDL_Window *win, const App *a, const char *from, AppAction kind)
{
    if (g_dialog.lock == NULL) g_dialog.lock = SDL_CreateMutex();
    if (g_dialog.lock == NULL || g_dialog.open) return;
    static const SDL_DialogFileFilter PNG_FILES[] = { { "PNG pictures", "png" } }, WAV_FILES[] = { { "WAV sounds", "wav" } };
    char where[APP_PATH];
    snprintf(where, sizeof where, "%s", from[0] != '\0' ? from : a->dir);
    char *slash = strrchr(where, '/');
    if (from[0] != '\0' && slash != NULL && slash != where) *slash = '\0';
    g_dialog.open = 1;
    g_dialog.ready = 0;
    g_dialog.kind = kind;
    SDL_ShowOpenFileDialog(dialog_done, &g_dialog, win, app_act_picks_sound(kind) ? WAV_FILES : PNG_FILES, 1, where[0] != '\0' ? where : NULL, false);
}

/* The picker of Import a model: an OBJ file, or the textures folder (`kind` says which), starting beside the path already chosen */
void editor_import_dialog_start(SDL_Window *win, const char *from, AppAction kind)
{
    if (g_dialog.lock == NULL) g_dialog.lock = SDL_CreateMutex();
    if (g_dialog.lock == NULL || g_dialog.open) return;
    static const SDL_DialogFileFilter OBJ_FILES[] = { { "OBJ models", "obj" } }, PICTURES[] = { { "PNG pictures", "png" } };
    char where[APP_PATH];
    snprintf(where, sizeof where, "%s", from);
    char *slash = strrchr(where, '/');
    if (slash != NULL && slash != where) *slash = '\0';
    g_dialog.open = 1;
    g_dialog.ready = 0;
    g_dialog.kind = kind;
    if (kind == APP_ACT_IMPORT_TEXTURES_PICK) SDL_ShowOpenFolderDialog(dialog_done, &g_dialog, win, where[0] != '\0' ? where : NULL, false);
    else SDL_ShowOpenFileDialog(dialog_done, &g_dialog, win, kind == APP_ACT_IMPORT_PNG_PICK || kind == APP_ACT_IMPORT_WHEEL_PICK || kind == APP_ACT_IMPORT_GLASS_PICK ? PICTURES : OBJ_FILES, 1, where[0] != '\0' ? where : NULL, false);
}

/* the folder the dialog gave, when it did: the project is opened (or made) in it; a cancelled dialog changes nothing */
/* a->reveal in the Finder: a folder opened, a file shown selected in its folder (`open -R`, no shell; elsewhere its folder opened) */
void editor_reveal(App *a)
{
    char path[APP_PATH], url[APP_PATH * 3];
    snprintf(path, sizeof path, "%s", a->reveal);
    struct stat st;
    const int file = stat(path, &st) == 0 && S_ISREG(st.st_mode);
#ifdef __APPLE__
    if (file) {
        char *argv[] = {(char *)"open", (char *)"-R", path, NULL};
        pid_t pid;
        int status = 0;
        const int rc = posix_spawnp(&pid, "open", NULL, NULL, argv, environ);
        if (rc != 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
            snprintf(a->status, sizeof a->status, "cannot show %s in the Finder", path);
        return;
    }
#endif
    if (file) {
        char *slash = strrchr(path, '/');
        if (slash != NULL) *slash = '\0';
    }
    if (car_export_file_url(path, url, sizeof url) && !SDL_OpenURL(url)) snprintf(a->status, sizeof a->status, "cannot open %s: %s", path, SDL_GetError());
}

void editor_take_dialog(App *a)
{
    if (g_dialog.lock == NULL) return;
    char path[APP_PATH] = "";
    AppAction kind = APP_ACT_NONE;
    int answered = 0;
    SDL_LockMutex(g_dialog.lock);
    if (g_dialog.ready) {
        answered = 1;
        g_dialog.ready = 0;
        kind = g_dialog.kind;
        snprintf(path, sizeof path, "%s", g_dialog.path);
    }
    SDL_UnlockMutex(g_dialog.lock);
    if (path[0] == '\0') {
        if (answered) app_pick_cancelled(a);   /* a cancelled picker: the answer given before it is dropped */
        return;
    }
    if (kind == APP_ACT_PHOTO_PICK) {   /* a showcase photo: copied into the car's folder, named on the card (an undo step); no question */
        app_add_photo(a, path);
        return;
    }
    if (kind == APP_ACT_WIDE_PICK) {   /* the wide dashboard picture: written into the car's folder */
        app_wide_dash_apply(a, path);
        return;
    }
    if (kind == APP_ACT_OWN_SCREEN_PICK || kind == APP_ACT_OWN_WHEEL_PICK) {
        app_dash_own_picture(a, (int)(kind - APP_ACT_OWN_SCREEN_PICK), path);
        return;
    }
    if (app_act_picks_sound(kind)) {   /* a sound of the car's own: copied into its folder */
        app_engine_add(a, path, (int)(kind - APP_ACT_ENGINE_PICK));
        return;
    }
    if (kind == APP_ACT_SHOT_PICK) {   /* a catalogue picture's path */
        if (a->catalogue.picking > 0) snprintf(a->catalogue.shot[a->catalogue.picking - 1], sizeof a->catalogue.shot[0], "%s", path);
        return;
    }
    if (kind == APP_ACT_BACKDROP_PICK) {   /* a picture for the card photo: nothing in the project changes, no question */
        ui_card_backdrop_file(path);
        return;
    }
    if (kind == APP_ACT_IMPORT_OBJ_PICK || kind == APP_ACT_IMPORT_LOW_PICK || kind == APP_ACT_IMPORT_TEXTURES_PICK ||
        kind == APP_ACT_IMPORT_PNG_PICK || kind == APP_ACT_IMPORT_WHEEL_PICK || kind == APP_ACT_IMPORT_GLASS_PICK) {   /* a path for the fields of Import a model and the texture windows */
        char *to = kind == APP_ACT_IMPORT_OBJ_PICK ? a->import_obj : kind == APP_ACT_IMPORT_LOW_PICK ? a->import_low : kind == APP_ACT_IMPORT_PNG_PICK ? a->tex_png : kind == APP_ACT_IMPORT_WHEEL_PICK ? a->wheel_png : kind == APP_ACT_IMPORT_GLASS_PICK ? a->glass_png : a->import_textures;
        snprintf(to, sizeof a->import_obj, "%s", path);
        return;
    }
    if (kind == APP_ACT_KIT_OBJ_PICK) {   /* the path for the Edges and scenery step's field */
        snprintf(a->kit_obj, sizeof a->kit_obj, "%s", path);
        return;
    }
    if (kind == APP_ACT_REPO_PICK) {   /* a setting, no project: no question */
        app_repo_data_choose(a, path);
        return;
    }
    if (kind == APP_ACT_WORKSPACE_PICK) {   /* it changes no project: no question about unsaved changes */
        app_workspace_set(a, path);
        return;
    }
    app_ask(a, kind == APP_ACT_NEW ? APP_ACT_NEW_AT : kind == APP_ACT_OPEN_CAR ? APP_ACT_OPEN_CAR_AT
                : kind == APP_ACT_LIGHT_PICK ? APP_ACT_LIGHT_AT : APP_ACT_OPEN_AT, path);   /* through the same question: what is on screen may have changed while the dialog was up */
}
