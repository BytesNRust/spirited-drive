/* See app.h: New car (dep102). */
#include "app.h"

#include "art.h"
#include "car_new_kit.h"
#include "formats/car_piece.h"
#include "formats/mod_ini.h"

#include <stdio.h>
#include <string.h>

int app_new_car_named(App *a, const char *name, const char *id, const char *template_word)
{
    char made[MOD_INI_ID_MAX + 1], cars[APP_PATH], text[APP_MSG], own[APP_PATH] = "";
    text[0] = '\0';
    const int empty = strcmp(template_word, CAR_NEW_EMPTY) == 0;   // the empty car is Studio's own; a clone's port files are the game's data/
    if (empty) art_empty_car_find(own, sizeof own);
    if (a->workspace[0] == '\0') snprintf(text, sizeof text, "no workspace: the car is made in the workspace's cars/ folder");
    else if (name == NULL || name[strspn(name, " ")] == '\0') snprintf(text, sizeof text, "give the car a name");
    else {
        if (id == NULL || id[0] == '\0') id = workspace_id_from_name(name, made, sizeof made, MOD_INI_ID_MAX) ? made : "";
        if (snprintf(cars, sizeof cars, "%s/cars", a->workspace) >= (int)sizeof cars) snprintf(text, sizeof text, "the workspace's path is too long");
        else (void)app_workspace_ready(a, text, sizeof text);
    }
    if (text[0] != '\0') {
        snprintf(a->new_car_error, sizeof a->new_car_error, "%s", text);
        snprintf(a->status, sizeof a->status, "%s", text);
        return 0;
    }
    AppCreate *const c = &a->create;
    snprintf(c->cd, sizeof c->cd, "%s", a->export_src.cd);
    snprintf(c->port, sizeof c->port, "%s", empty ? own : a->data_dir);
    snprintf(c->into, sizeof c->into, "%s", cars);
    snprintf(c->word, sizeof c->word, "%s", template_word);
    snprintf(c->name, sizeof c->name, "%s", name);
    snprintf(c->id, sizeof c->id, "%s", id);
    return app_create_run(a, APP_CREATE_CAR);
}
