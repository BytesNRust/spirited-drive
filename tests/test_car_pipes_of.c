/* The exhaust pipes of a race's car (game/sys/car_pipes_of.h): the CD's car from data/car_pipes, a mod's file over it. */
#include "game/sys/car_pipes_of.h"
#include "game/sys/data_path.h"
#include "game/sys/mod_set.h"
#include "test.h"

#include <stdio.h>
#include <sys/stat.h>

int main(void)
{
    const char *const top = "car_pipes_of_mod";   /* in the test's own folder */
    mkdir(top, 0700);
    char path[512];
    snprintf(path, sizeof path, "%s/car_pipes", top);
    CHECK(mkdir(path, 0700) == 0);
    snprintf(path, sizeof path, "%s/car_pipes/TSupra.txt", top);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    fputs("pipes=0.6,0.2,0.7;-0.6,0.2,0.7\n", f);
    fclose(f);
    CHECK_EQ_INT(car_pipes_of(0)->count, car_pipes_default().count);   /* no mod: the data's (or none found from here) */
    const char *dirs[] = { top };
    data_path_set_mods(dirs, 1);
    mod_set_generation_move();
    CHECK_EQ_INT(car_pipes_of(0)->count, 2);
    CHECK(car_pipes_of(0)->at[1][0] == -0.6f);
    remove(path);
    snprintf(path, sizeof path, "%s/car_pipes", top);
    remove(path);
    remove(top);
    return TEST_REPORT();
}
