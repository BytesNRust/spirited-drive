/* See disc_list.h. */
#include "disc_list.h"

#include "car_new_kit.h"
#include "studio/gt2.h"
#include "studio/nfs2.h"
#include "studio/nfs3.h"
#include "studio/od1.h"

#include <SDL3/SDL_timer.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

int disc_list_open(int kind, const char *disc, DiscList *out, char *why, size_t why_cap)
{
    static DiscCar cars[DISC_LIST_CARS];
    ExchangeError err = { { 0 } };
    const int n = kind == DISC_OD1    ? od1_disc_cars(disc, cars, DISC_LIST_CARS, &err)
                  : kind == DISC_NFS2 ? nfs2_disc_cars(disc, cars, DISC_LIST_CARS, &err)
                  : kind == DISC_GT2  ? gt2_disc_cars(disc, cars, DISC_LIST_CARS, &err)
                                      : nfs3_disc_cars(disc, cars, DISC_LIST_CARS, &err);
    *out = (DiscList){ n > 0 ? calloc((size_t)n, sizeof *out->row) : NULL, 0, kind };
    if (out->row == NULL) {
        snprintf(why, why_cap, "%s", n > 0 ? "out of memory" : err.message);
        return 0;
    }
    out->count = n;
    for (int i = 0; i < n; i++) out->row[i].car = cars[i];
    return 1;
}

void disc_list_free(DiscList *list)
{
    free(list->row);
    *list = (DiscList){ NULL, 0, list->kind };
}

static int waits(const DiscRow *r) { return r->ticked && r->car.why[0] == '\0' && r->result[0] == '\0'; }

int disc_list_waiting(const DiscList *list)
{
    int n = 0;
    for (int i = 0; i < list->count; i++) n += waits(&list->row[i]);
    return n;
}

int disc_list_import_next(DiscList *list, const char *disc, const char *cd, const char *port, const char *cars_dir, const char *donor, int wheel_size,
                          const CarInterior *interior)
{
    for (int i = 0; i < list->count; i++) {
        DiscRow *r = &list->row[i];
        if (!waits(r)) continue;
        char id[sizeof r->car.code + 8], why[200] = "";
        static const char *const PREFIX[DISC_KINDS] = { "nfs3", "nfs2", "od1", "gt2" };
        snprintf(id, sizeof id, "%s-%s", PREFIX[list->kind], r->car.code);
        for (char *c = id; *c != '\0'; c++) *c = (char)tolower((unsigned char)*c);
        const char *const slow = getenv("TNFS_JOB_SLOW_MS");   /* a test's slow disk: the window must go on drawing meanwhile (tests/editor_import_od1.sh) */
        if (slow != NULL) SDL_Delay((Uint32)atoi(slow));
        const int made = list->kind == DISC_OD1    ? car_od1_kit(disc, r->car.code, cd, port, cars_dir, donor, id, why, sizeof why)
                         : list->kind == DISC_GT2  ? car_gt2_kit(disc, r->car.code, cd, port, cars_dir, donor, id, wheel_size, why, sizeof why)
                         : list->kind == DISC_NFS2 ? car_nfs2_kit(disc, r->car.code, cd, port, cars_dir, donor, id, wheel_size, why, sizeof why)
                                                   : car_nfs3_kit(disc, r->car.code, cd, port, cars_dir, donor, id, wheel_size, interior, why, sizeof why);
        if (made) snprintf(r->result, sizeof r->result, "imported as %s", id);
        else snprintf(r->result, sizeof r->result, "%s", why);
        return 1;
    }
    return 0;
}
