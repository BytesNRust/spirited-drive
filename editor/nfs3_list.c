/* See nfs3_list.h. */
#include "nfs3_list.h"

#include "car_new_kit.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

int nfs3_list_open(const char *disc, Nfs3List *out, char *why, size_t why_cap)
{
    static Nfs3Entry cars[NFS3_LIST_CARS];
    ExchangeError err = { { 0 } };
    const int n = nfs3_disc_cars(disc, cars, NFS3_LIST_CARS, &err);
    *out = (Nfs3List){ n > 0 ? calloc((size_t)n, sizeof *out->row) : NULL, 0 };
    if (out->row == NULL) {
        snprintf(why, why_cap, "%s", n > 0 ? "out of memory" : err.message);
        return 0;
    }
    out->count = n;
    for (int i = 0; i < n; i++) out->row[i].car = cars[i];
    return 1;
}

void nfs3_list_free(Nfs3List *list)
{
    free(list->row);
    *list = (Nfs3List){ NULL, 0 };
}

static int waits(const Nfs3Row *r) { return r->ticked && r->car.why[0] == '\0' && r->result[0] == '\0'; }

int nfs3_list_waiting(const Nfs3List *list)
{
    int n = 0;
    for (int i = 0; i < list->count; i++) n += waits(&list->row[i]);
    return n;
}

int nfs3_list_import_next(Nfs3List *list, const char *disc, const char *cd, const char *port, const char *cars_dir, const char *donor, int wheel_size)
{
    for (int i = 0; i < list->count; i++) {
        Nfs3Row *r = &list->row[i];
        if (!waits(r)) continue;
        char id[sizeof r->car.code + 8], why[200] = "";
        snprintf(id, sizeof id, "nfs3-%s", r->car.code);
        for (char *c = id; *c != '\0'; c++) *c = (char)tolower((unsigned char)*c);
        if (car_nfs3_kit(disc, r->car.code, cd, port, cars_dir, donor, id, wheel_size, why, sizeof why)) snprintf(r->result, sizeof r->result, "imported as %s", id);
        else snprintf(r->result, sizeof r->result, "%s", why);
        return 1;
    }
    return 0;
}
