/* The cockpit's view box covers the lowest row the dashboard's mask copies from the view, whatever car the box was set for. */
#include "race/race_view.h"

#include "test.h"

#include <string.h>

int main(void)
{
    static RaceViews v;
    memset(&v, 0, sizeof v);
    v.mode = 1;
    v.layouts[1][0].unknown_24 = 300, v.layouts[1][1].unknown_24 = 300, v.layouts[1][2].unknown_24 = 150;
    v.layouts[1][3].unknown_24 = 100;

    race_view_floor(&v, 280);   /* a dash that stops above the box: the car's own box */
    CHECK_EQ_INT(v.layouts[1][0].unknown_24, 300);
    CHECK_EQ_INT(v.layouts[1][2].unknown_24, 150);

    race_view_floor(&v, 371);   /* a side window lower than the box */
    CHECK_EQ_INT(v.layouts[1][0].unknown_24, 371);
    CHECK_EQ_INT(v.layouts[1][1].unknown_24, 371);
    CHECK_EQ_INT(v.layouts[1][2].unknown_24, 185);
    CHECK_EQ_INT(v.layouts[1][3].unknown_24, 100);  /* the outside views keep theirs */

    race_view_floor(&v, 0);     /* no dashboard */
    CHECK_EQ_INT(v.layouts[1][0].unknown_24, 371);
    return TEST_REPORT();
}
