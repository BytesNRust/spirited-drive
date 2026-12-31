/* port: see series_game.h */
#include "game/sys/series_game.h"

#include "game/platform/platform.h"
#include "game/sys/tournament_progress.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SECTION_MAX = TOURNAMENT_PROGRESS_TEXT_MAX + MOD_INI_ID_MAX + 8, FILE_MAX = 512 * SECTION_MAX };

/* 1 when there is something to keep */
static int kept(const TournamentProgress *p) { return p->done > 0 || p->best > 0; }

int series_game_in_play(const char *const *ids, int n)
{
    for (int i = 0; i < n; i++) {
        const TournamentProgress p = tournament_progress_load(ids[i]);
        if (kept(&p)) return 1;
    }
    return 0;
}

int series_game_save(const char *name, const char *const *ids, int n)
{
    if (n <= 0) return 0;
    char *const text = malloc((size_t)n * SECTION_MAX);
    if (text == NULL) return 0;
    size_t at = 0;
    for (int i = 0; i < n; i++) {
        const TournamentProgress p = tournament_progress_load(ids[i]);
        if (!kept(&p)) continue;
        at += (size_t)snprintf(text + at, SECTION_MAX, "[%s]\n", ids[i]);
        char body[TOURNAMENT_PROGRESS_TEXT_MAX];
        const size_t size = tournament_progress_text(&p, body);
        memcpy(text + at, body, size);
        at += size;
    }
    const int ok = at > 0 && platform_write_user_file(name, (const uint8_t *)text, at);
    free(text);
    return ok;
}

/* one `[id]` section of a saved game */
typedef struct {
    char id[MOD_INI_ID_MAX + 1];
    TournamentProgress p;
} Section;

/* the sections of `name`, to free(); NULL when it is not a good saved game */
static Section *read_game(const char *name, int *count)
{
    size_t size = 0;
    uint8_t *const data = platform_read_user_file(name, &size);
    *count = 0;
    if (data == NULL) return NULL;
    const char *const text = (const char *)data;
    int sections = 0;
    for (size_t i = 0; i < size; i++) sections += text[i] == '[' && (i == 0 || text[i - 1] == '\n');
    Section *out = size > 0 && size <= FILE_MAX && text[0] == '[' ? malloc((size_t)sections * sizeof *out) : NULL;
    for (size_t at = 0; out != NULL && at < size;) {
        const char *const head = text + at + 1;
        const char *const close = memchr(head, ']', size - at - 1);
        const size_t len = close != NULL ? (size_t)(close - head) : 0;
        Section *const s = &out[*count];
        int ok = len > 0 && len <= MOD_INI_ID_MAX && (size_t)(close - text) + 1 < size && close[1] == '\n';
        size_t end = ok ? (size_t)(close - text) + 2 : size;
        const size_t body = end;
        while (end < size && !(text[end] == '[' && text[end - 1] == '\n')) end++;
        if (ok) {
            memcpy(s->id, head, len), s->id[len] = '\0';
            ok = mod_ini_id_ok(s->id) && tournament_progress_parse(text + body, end - body, &s->p);
        }
        if (ok)
            (*count)++;
        else
            free(out), out = NULL;
        at = end;
    }
    platform_free_file(data);
    return out;
}

int series_game_load(const char *name, const char *const *ids, int n)
{
    int count = 0;
    Section *const s = read_game(name, &count);
    if (s == NULL) return 0;
    int ok = 1;
    for (int i = 0; i < n; i++) {
        TournamentProgress p;
        tournament_progress_parse("", 0, &p);
        for (int j = 0; j < count; j++)
            if (strcmp(s[j].id, ids[i]) == 0) p = s[j].p;
        const TournamentProgress now = tournament_progress_load(ids[i]);
        if (kept(&p) || kept(&now)) ok &= tournament_progress_save(ids[i], &p);
    }
    free(s);
    return ok;
}

int series_game_summary(const char *name, int *series, int *finished)
{
    int count = 0;
    Section *const s = read_game(name, &count);
    if (s == NULL) return 0;
    *series = count;
    *finished = 0;
    for (int i = 0; i < count; i++) *finished += s[i].p.best > 0;
    free(s);
    return 1;
}
