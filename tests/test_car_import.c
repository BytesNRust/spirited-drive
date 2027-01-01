/* dep59 tools B2, Task 5: a car's meshes, banks and body size made from an OBJ and a donor (formats/car_import.h), the Viper the
 * donor. An OBJ the test writes (a body, a seat inside, four wheels of 8 sides; no point, no light) gives the groups, the steered
 * wheels, the points and lights made and noted; the CFM passes car_piece_check with no finding; the same input, the same bytes.
 * Raw mode gives the Viper back from its own export, takes an export with a quad added, and refuses an export with no lists.tsv.
 * The refusals of the plan's Review Focus. Skipped without the CD. */
#include "car_import_test.h"

int main(void)
{
    size_t n = 0;
    uint8_t *donor = read_cd("SIMDATA/CARFAMS/DVIPER.CFM", &n);
    if (donor == NULL) {
        fprintf(stderr, "car_import: no CD in original/, skipped\n");
        return TEST_REPORT();
    }
    FileSet pngs;
    fileset_init(&pngs);
    add_png(&pngs, "paint.png", 16, 8, 200, 30, 30, 255);
    add_png(&pngs, "seat.png", 8, 8, 60, 60, 60, 0);   /* one clear texel */
    test_obj(donor, n, &pngs);
    test_uvs_inside(donor, n, &pngs);
    test_popup(donor, n, &pngs);
    test_own_palette(donor, n, &pngs);
    test_own_palette_wild_donor(donor, n, &pngs);
    /* donors whose !xxx is typed as a bitmap: 256x3 (P911) and 256x1 (WARRIOR) */
    static const char *const BITMAP_XXX[] = { "SIMDATA/CARFAMS/P911.CFM", "SIMDATA/CARFAMS/WARRIOR.CFM" };
    for (size_t i = 0; i < 2; i++) {
        size_t other_len = 0;
        uint8_t *other = read_cd(BITMAP_XXX[i], &other_len);
        CHECK(other != NULL);
        if (other != NULL) test_own_palette(other, other_len, &pngs);
        free(other);
    }
    test_wheel_picture(donor, n, &pngs);
    test_stretch(donor, n, &pngs);
    test_wheel_backs_black(donor, n, &pngs);
    refused_obj(donor, n, &pngs, 1, 0, "wheel_fl");
    refused_obj(donor, n, &pngs, 0, 1, "wheel_fr");
    test_twins(donor, n, &pngs);
    test_raw(donor, n);
    test_blender(donor, n);
    test_raw_keeps_the_banks(donor, n);
    test_raw_keeps_a_resize(donor, n);
    test_raw_takes_an_added_bitmap(donor, n);
    fileset_free(&pngs);
    free(donor);
    car_import_fixtures_tally(&test_checks, &test_failures);
    car_import_obj_tally(&test_checks, &test_failures);
    car_import_raw_tally(&test_checks, &test_failures);
    car_import_paint_tally(&test_checks, &test_failures);
    return TEST_REPORT();
}
