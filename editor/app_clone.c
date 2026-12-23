/* See app.h: Clone from My projects. */
#include "app.h"

#include "wizard.h"

#include <stdio.h>

int app_clone_named(App *a, int type, const char *from, const char *name, const char *id)
{
    AppCreate *const c = &a->create;
    char text[APP_MSG];
    const int car = type == WIZARD_CAR;
    text[0] = '\0';
    if (a->workspace[0] == '\0') snprintf(text, sizeof text, "no workspace: a clone is made in the workspace");
    else if (!workspace_path(a->workspace, car ? WORKSPACE_KIND_CAR : WORKSPACE_KIND_TRACK, from, c->source, sizeof c->source)) snprintf(text, sizeof text, "the workspace's path is too long");
    if (text[0] != '\0') {
        snprintf(a->clone_error, sizeof a->clone_error, "%s", text);
        snprintf(a->status, sizeof a->status, "%s", text);
        return 0;
    }
    snprintf(c->name, sizeof c->name, "%s", name != NULL ? name : "");
    snprintf(c->id, sizeof c->id, "%s", id != NULL ? id : "");
    c->car = car;
    return app_create_run(a, APP_CREATE_CLONE);
}
