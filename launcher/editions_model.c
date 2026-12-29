/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See editions_model.h. */
#include "launcher/editions_model.h"

#include "game/frontend/edition_rules.h"
#include "game/sys/edition_file.h"
#include "game/sys/edition_store.h"
#include "game/sys/tournament_file.h"

#include <stdio.h>
#include <string.h>

static int refuse(EditionsModel *m, const char *why)
{
    snprintf(m->why, sizeof m->why, "%s", why);
    return 0;
}

static void read_mods(EditionsModel *m)
{
    const int installed = mod_store_list(m->entries, EDITIONS_MODS_MAX);
    for (int i = 0; i < installed; i++) m->installed[i] = m->entries[i].info, m->backups[i] = m->entries[i].backups > 0;
    const int removed = mod_store_removed(m->entries, EDITIONS_MODS_MAX);
    for (int i = 0; i < removed; i++) m->removed[i] = m->entries[i].info;
    m->mods = (ContentMods){ m->installed, m->backups, installed, m->removed, removed, m->tournaments, 0, 0 };
}

/* the tournaments the Tournaments tab lists, in the game's order, each with whether the edition `e` can race it */
static void read_tournaments(EditionsModel *m, const Edition *e)
{
    static const char *const CLASS_NAME[] = { "The Need for Speed: Class A", "The Need for Speed: Class B", "The Need for Speed: Class C" };
    static char ids[EDITIONS_TOURNAMENTS_MAX][MOD_INI_ID_MAX + 1];
    static TournamentIni t;
    char why[EDITIONS_WHY_MAX];
    const int stock = e != NULL && edition_is_stock(e);
    int n = 0;
    for (int cls = 0; cls < 3; cls++, n++) {
        m->tournaments[n] = (ContentTournament){ .open = stock };
        snprintf(m->tournaments[n].id, sizeof m->tournaments[n].id, "%s", edition_original_class_id(cls));
        snprintf(m->tournaments[n].name, sizeof m->tournaments[n].name, "%s", CLASS_NAME[cls]);
    }
    const int count = tournament_list(ids, EDITIONS_TOURNAMENTS_MAX);
    for (int i = 0; i < count && n < EDITIONS_TOURNAMENTS_MAX; i++) {
        if (!tournament_load(ids[i], &t, why, sizeof why)) continue;
        m->tournaments[n] = (ContentTournament){ .own = !tournament_is_ours(ids[i]), .open = tournament_playable(&t, e, why, sizeof why) };
        snprintf(m->tournaments[n].id, sizeof m->tournaments[n].id, "%s", ids[i]);
        snprintf(m->tournaments[n].name, sizeof m->tournaments[n].name, "%.*s", MOD_INI_NAME_MAX, t.name);
        n++;
    }
    m->mods.tournament_count = n;
    m->mods.stock = stock;
}

/* the shown edition read and its rows built; one that cannot be read leaves the standard one shown */
static void show(EditionsModel *m)
{
    char why[EDITIONS_WHY_MAX];
    m->made[0] = '\0';
    if (m->selected > 0 && !edition_load(m->list[m->selected].id, &m->edition, why, sizeof why)) m->selected = 0, refuse(m, why);
    const Edition *const e = m->selected > 0 ? &m->edition : NULL;
    if (m->tab == CONTENT_TOURNAMENTS) read_tournaments(m, e);
    content_rows_build(&m->rows, e, m->tab, &m->mods);
}

/* the list read again, with the edition `id` shown (the standard one when it is not there) */
static void read_list(EditionsModel *m, const char *id)
{
    static char ids[EDITIONS_MAX - 1][EDITION_ID_MAX + 1];
    static Edition e;
    char why[EDITIONS_WHY_MAX];
    const int n = edition_list(ids, EDITIONS_MAX - 1);
    m->count = 1, m->selected = 0;
    m->revision++;
    m->list[0].id[0] = '\0';
    snprintf(m->list[0].name, sizeof m->list[0].name, "Standard");
    for (int i = 0; i < n; i++) {
        EditionEntry *const entry = &m->list[m->count];
        snprintf(entry->id, sizeof entry->id, "%s", ids[i]);
        /* one that cannot be read is listed by its id, so it can be deleted */
        snprintf(entry->name, sizeof entry->name, "%.*s", (int)sizeof entry->name - 1,
                 edition_load(ids[i], &e, why, sizeof why) ? e.name : ids[i]);
        if (strcmp(ids[i], id) == 0) m->selected = m->count;
        m->count++;
    }
    show(m);
}

void editions_model_load(EditionsModel *m)
{
    char id[EDITION_ID_MAX + 1] = "";
    if (m->selected > 0 && m->selected < m->count) snprintf(id, sizeof id, "%s", m->list[m->selected].id);
    m->why[0] = '\0';
    read_mods(m);
    read_list(m, id);
}

void editions_model_select(EditionsModel *m, int index)
{
    if (index < 0 || index >= m->count) return;
    m->selected = index, m->why[0] = '\0';
    show(m);
}

void editions_model_tab(EditionsModel *m, int tab)
{
    if (tab < 0 || tab >= CONTENT_TABS) return;
    m->tab = tab, m->why[0] = '\0';
    show(m);
}

/* `stem`, or `stem` with the first number that no edition has, cut to fit a name */
static void free_name(const EditionsModel *m, const char *stem, char out[EDITION_NAME_MAX + 1])
{
    for (int n = 1; n <= EDITIONS_MAX; n++) {
        char tail[8] = "";
        if (n > 1) snprintf(tail, sizeof tail, " %d", n);
        snprintf(out, EDITION_NAME_MAX + 1, "%.*s%s", EDITION_NAME_MAX - (int)strlen(tail), stem, tail);
        int taken = 0;
        for (int i = 0; i < m->count; i++) taken |= strcmp(m->list[i].name, out) == 0;
        if (!taken) return;
    }
}

int editions_model_new(EditionsModel *m)
{
    char name[EDITION_NAME_MAX + 1], id[EDITION_ID_MAX + 1];
    m->why[0] = '\0';
    if (m->count >= EDITIONS_MAX) return refuse(m, "There is no room for more editions");
    free_name(m, "Edition", name);
    if (!edition_store_create(name, id, m->why, sizeof m->why)) return 0;
    read_list(m, id);
    return 1;
}

int editions_model_duplicate(EditionsModel *m)
{
    if (m->selected == 0) return editions_model_new(m);   /* a new edition is a copy of the standard one */
    char name[EDITION_NAME_MAX + 1], id[EDITION_ID_MAX + 1];
    m->why[0] = '\0';
    if (m->count >= EDITIONS_MAX) return refuse(m, "There is no room for more editions");
    free_name(m, m->list[m->selected].name, name);
    if (!edition_store_duplicate(m->list[m->selected].id, name, id, m->why, sizeof m->why)) return 0;
    read_list(m, id);
    return 1;
}

int editions_model_rename(EditionsModel *m, const char *name)
{
    m->why[0] = '\0';
    if (m->selected == 0) return refuse(m, "The standard edition cannot be renamed");
    char id[EDITION_ID_MAX + 1];
    snprintf(id, sizeof id, "%s", m->list[m->selected].id);
    if (!edition_store_rename(id, name, m->why, sizeof m->why)) return 0;
    read_list(m, id);
    return 1;
}

int editions_model_delete(EditionsModel *m)
{
    m->why[0] = '\0';
    if (m->selected == 0) return refuse(m, "The standard edition cannot be deleted");
    if (!edition_store_delete(m->list[m->selected].id, m->why, sizeof m->why)) return 0;
    read_list(m, "");
    return 1;
}

int editions_model_export(EditionsModel *m, const char *id, const char *version, const char *author)
{
    m->why[0] = '\0', m->made[0] = '\0';
    if (m->selected == 0) return refuse(m, "The standard edition is the game itself: duplicate it first");
    const ModExportCard card = { id, version, author };
    return mod_export(MOD_TYPE_EDITION, m->list[m->selected].id, &card, m->made, m->why, sizeof m->why);
}

/* the changed edition written, unless it would be left with nothing to race */
static int save(EditionsModel *m, const Edition *e)
{
    const int lacks = content_rules_ok(e, &m->mods);
    if (lacks & CONTENT_RULES_NO_CAR) return refuse(m, "An edition needs at least one car");
    if (lacks & CONTENT_RULES_NO_TRACK) return refuse(m, "An edition needs at least one track");
    if (!edition_store_save(m->list[m->selected].id, e, m->why, sizeof m->why)) return 0;
    m->revision++;
    show(m);
    return 1;
}

int editions_model_switch(EditionsModel *m, int row)
{
    static Edition out;
    m->why[0] = '\0';
    if (m->selected == 0 || !content_rows_switch(&m->edition, &out, m->tab, &m->rows, row)) return 0;
    return save(m, &out);
}

int editions_model_switch_all(EditionsModel *m)
{
    static Edition out;
    m->why[0] = '\0';
    if (m->selected == 0 || !content_rows_switch_all(&m->edition, &out, m->tab, &m->rows)) return 0;
    return save(m, &out);
}

int editions_model_move(EditionsModel *m, int row, int step)
{
    static Edition out;
    m->why[0] = '\0';
    if (m->selected == 0 || !content_rows_move(&m->edition, &out, m->tab, &m->rows, row, step)) return 0;
    return save(m, &out);
}

int editions_model_add(EditionsModel *m, const char *edition_id, const char *mod_id)
{
    editions_model_load(m);
    if (edition_id[0] == '\0') {
        if (!editions_model_new(m)) return 0;
    } else {
        int at = 1;
        while (at < m->count && strcmp(m->list[at].id, edition_id) != 0) at++;
        if (at >= m->count) return refuse(m, "That edition is not there any more");
        editions_model_select(m, at);
    }
    for (int tab = 0; tab < CONTENT_TABS; tab++) {
        editions_model_tab(m, tab);
        for (int i = 0; i < m->rows.count; i++) {
            const ContentRow *const r = &m->rows.row[i];
            if (r->kind != CONTENT_ROW_MOD || strcmp(r->id, mod_id) != 0) continue;
            m->open_tab = tab + 1;
            return r->on || editions_model_switch(m, i);
        }
    }
    return refuse(m, "That mod is not installed");
}
