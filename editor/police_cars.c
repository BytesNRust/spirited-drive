#include "police_cars.h"

#include "studio/fsio.h"
#include "library.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int police_cars_scan(const char *workspace, PoliceCarRow *rows, int cap)
{
    if (workspace == NULL || workspace[0] == '\0') return 0;
    LibraryRow *const all = malloc(LIBRARY_MAX * sizeof *all);
    if (all == NULL) return 0;
    const int total = library_scan(workspace, all, LIBRARY_MAX);
    int count = 0;
    for (int i = 0; i < total && count < cap; i++) {   /* the Library's order: by name */
        char path[LIBRARY_PATH + 16], why[160];
        ExchangeError err;
        memset(&err, 0, sizeof err);
        size_t size = 0;
        if (all[i].kind != LIBRARY_KIND_CAR || snprintf(path, sizeof path, "%s/mod.ini", all[i].dir) >= (int)sizeof path) continue;
        uint8_t *card = fsio_read_file(path, &size, &err);
        ModInfo info;
        if (card != NULL && mod_ini_parse(card, size, &info, why, sizeof why) && strcmp(info.police, "yes") == 0) {
            snprintf(rows[count].id, sizeof rows[count].id, "%s", info.id);
            snprintf(rows[count].name, sizeof rows[count].name, "%s", info.name);
            count++;
        }
        free(card);
    }
    free(all);
    return count;
}

int police_list_count(const char *list)
{
    int count = list[0] != '\0';
    for (const char *at = list; *at != '\0'; at++) count += *at == ',';
    return count;
}

/* where `id` begins in `list`, or NULL */
static const char *found(const char *list, const char *id)
{
    const size_t length = strlen(id);
    for (const char *at = list; *at != '\0';) {
        const size_t n = strcspn(at, ",");
        if (n == length && memcmp(at, id, n) == 0) return at;
        at += n;
        if (*at == ',') at++;
    }
    return NULL;
}

int police_list_has(const char *list, const char *id) { return found(list, id) != NULL; }

int police_list_set(char *list, size_t cap, const char *id, int on)
{
    const char *const at = found(list, id);
    if (on) {
        if (at != NULL) return 1;
        const size_t used = strlen(list);
        if (police_list_count(list) >= MOD_INI_POLICE_CARS || used + 1 + strlen(id) >= cap) return 0;
        snprintf(list + used, cap - used, "%s%s", used > 0 ? "," : "", id);
        return 1;
    }
    if (at == NULL) return 1;
    size_t from = (size_t)(at - list), end = from + strlen(id);
    if (list[end] == ',') end++;
    else if (from > 0) from--;
    memmove(list + from, list + end, strlen(list + end) + 1);
    return 1;
}
