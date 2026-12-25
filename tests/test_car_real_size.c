/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real sizes of the imported cars (core/formats/car_real_size.h): a listed car gives its factors across, up and along, for a
 * mesh of 128 units a metre; a car the list leaves out gives none. */
#include "formats/car_real_size.h"

#include "test.h"

#include <math.h>

/* the list's factors were measured on meshes of 130 units a metre */
static int near(double got, double measured) { return fabs(got - measured * 130 / 128) < 1e-6; }

int main(void)
{
    double k[3];
    CHECK(car_real_size("nfs2-f355", k));
    CHECK(near(k[0], 0.976) && near(k[1], 1.013) && near(k[2], 0.984));
    CHECK(car_real_size("nfs3-corv", k));
    CHECK(near(k[0], 0.868) && near(k[1], 0.862) && near(k[2], 0.979));
    CHECK(car_real_size("hs-t100", k) && k[2] > 3);      /* a bus is as long as a bus */
    CHECK(!car_real_size("hs-t105", k));                 /* probably taken for the wrong vehicle */
    CHECK(!car_real_size("hs-bmw5", k));                 /* left as it is */
    CHECK(!car_real_size("nfs3-none", k));
    return TEST_REPORT();
}
