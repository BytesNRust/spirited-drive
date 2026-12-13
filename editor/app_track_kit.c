/* See app.h: whole clones of a CD track, kept as track kits (track_kit_project.h). */
#include "app.h"

#include "formats/mod_ini.h"
#include "studio/track_kit.h"
#include "track_kit_project.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int app_new_track_kit(App *a, const char *from, const char *name, const char *id)
{
    char made[MOD_INI_ID_MAX + 1], tracks[APP_PATH], dir[APP_PATH], text[APP_MSG];
    text[0] = '\0';
    if (a->workspace[0] == '\0') snprintf(text, sizeof text, "no workspace: the track is made in the workspace's tracks/ folder");
    else if (from == NULL) snprintf(text, sizeof text, "choose the original track");
    else if (a->export_src.cd[0] == '\0') snprintf(text, sizeof text, "the game's files were not found (start the editor with --cd DIR)");
    else {
        if (id == NULL || id[0] == '\0') id = name != NULL && workspace_id_from_name(name, made, sizeof made, MOD_INI_ID_MAX) ? made : "";
        if (snprintf(tracks, sizeof tracks, "%s/tracks", a->workspace) >= (int)sizeof tracks) snprintf(text, sizeof text, "the workspace's path is too long");
        else if (app_workspace_ready(a, text, sizeof text) && !track_kit_new(a->export_src.cd, a->data_dir[0] != '\0' ? a->data_dir : a->export_src.cd, tracks, id, name, from, dir, sizeof dir, text, sizeof text) && text[0] == '\0')
            snprintf(text, sizeof text, "the track was not made");
    }
    if (text[0] != '\0') {
        snprintf(a->kit_error, sizeof a->kit_error, "%s", text);
        snprintf(a->status, sizeof a->status, "%s", text);
        return 0;
    }
    a->kit_error[0] = '\0';
    app_workspace_refresh(a);
    return app_open_project(a, dir);
}

/* dir/mod.ini into a->kit_info: 0 with why in the status */
static int read_card(App *a, const char *dir)
{
    char path[APP_PATH], why[160];
    size_t n = 0;
    FILE *f = snprintf(path, sizeof path, "%s/mod.ini", dir) < (int)sizeof path ? fopen(path, "rb") : NULL;
    char card[MOD_INI_MAX_SIZE];
    if (f != NULL) n = fread(card, 1, sizeof card, f), fclose(f);
    if (f == NULL || !mod_ini_parse((const uint8_t *)card, n, &a->kit_info, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "mod.ini: %s", f == NULL ? "cannot read it" : why);
        return 0;
    }
    return 1;
}

int app_kit_into(App *a, const char *dir)
{
    if (!read_card(a, dir)) return 0;
    snprintf(a->dir, sizeof a->dir, "%s", dir);
    a->kind = APP_KIND_KIT;
    app_keep_built_zip(a, a->kit_info.id);
    snprintf(a->status, sizeof a->status, "opened: a whole track; Drive builds it first");
    return 1;
}

int app_kit_build(App *a)
{
    ExchangeError err = { { 0 } };
    if (!track_kit_build_dir(a->dir, &err)) {
        snprintf(a->status, sizeof a->status, "build refused: %s", err.message);
        return 0;
    }
    if (!read_card(a, a->dir)) return 0;   /* the card the build took, should it have been edited outside since the open */
    snprintf(a->zip, sizeof a->zip, "%s/build/%s.zip", a->dir, a->kit_info.id);
    snprintf(a->status, sizeof a->status, "built %s.zip", a->kit_info.id);
    app_drive_refresh(a);
    return 1;
}
