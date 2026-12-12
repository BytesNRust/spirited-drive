/* See app.h: Clone from My projects. */
#include "app.h"

#include "duplicate.h"
#include "wizard.h"

#include <stdio.h>

int app_clone_named(App *a, int type, const char *from, const char *name, const char *id)
{
    char source[APP_PATH], made[APP_PATH], text[APP_MSG];
    const int car = type == WIZARD_CAR;
    text[0] = '\0';
    if (a->workspace[0] == '\0') snprintf(text, sizeof text, "no workspace: a clone is made in the workspace");
    else if (!workspace_path(a->workspace, car ? WORKSPACE_KIND_CAR : WORKSPACE_KIND_TRACK, from, source, sizeof source)) snprintf(text, sizeof text, "the workspace's path is too long");
    else if (!project_clone(source, id, name, made, sizeof made, text, sizeof text) && text[0] == '\0') snprintf(text, sizeof text, "the clone was not made");
    if (text[0] != '\0') {
        snprintf(a->clone_error, sizeof a->clone_error, "%s", text);
        snprintf(a->status, sizeof a->status, "%s", text);
        return 0;
    }
    a->clone_error[0] = '\0';
    app_workspace_refresh(a);
    return car ? app_open_car(a, made) : app_open_project(a, made);
}
