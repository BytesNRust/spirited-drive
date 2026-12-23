/* See app.h: Export original track. */
#include "app.h"

#include "formats/mod_ini.h"
#include "library.h"
#include "original_track_trace.h"

#include <stdio.h>
#include <string.h>

int app_export_original_track(App *a, const char *stem, const char *name, const char *id)
{
    char made[MOD_INI_ID_MAX + 1], tracks[APP_PATH], text[APP_MSG];
    text[0] = '\0';
    if (a->workspace[0] == '\0') snprintf(text, sizeof text, "no workspace: the track is made in the workspace's tracks/ folder");
    else if (name == NULL || name[strspn(name, " ")] == '\0') snprintf(text, sizeof text, "give the track a name");
    else if (stem == NULL || stem[0] == '\0') snprintf(text, sizeof text, "choose the original track");
    else {
        if (id == NULL || id[0] == '\0') id = workspace_id_from_name(name, made, sizeof made, MOD_INI_ID_MAX) ? made : "";
        if (snprintf(tracks, sizeof tracks, "%s/tracks", a->workspace) >= (int)sizeof tracks) snprintf(text, sizeof text, "the workspace's path is too long");
        else (void)app_workspace_ready(a, text, sizeof text);
    }
    if (text[0] != '\0') {
        snprintf(a->export_track_error, sizeof a->export_track_error, "%s", text);
        snprintf(a->status, sizeof a->status, "%s", text);
        return 0;
    }
    AppCreate *const c = &a->create;
    snprintf(c->cd, sizeof c->cd, "%s", a->export_src.cd);
    snprintf(c->into, sizeof c->into, "%s", tracks);
    snprintf(c->word, sizeof c->word, "%s", stem);
    snprintf(c->source, sizeof c->source, "%s", a->generic);
    snprintf(c->name, sizeof c->name, "%s", name);
    snprintf(c->id, sizeof c->id, "%s", id);
    return app_create_run(a, APP_CREATE_EXPORT);
}
