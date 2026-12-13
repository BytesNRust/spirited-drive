/* The Track light's photo as the game plays it: AL1 at Day has the midday sky the menus' race draws, not the orange morning/evening horizon of the _T01 art.
 * The Studio's own job, the built game and the player's CD files: skipped (77) without them.
 * usage: test_editor_light_photo_day GAME CD */
#include "light_photo.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    static const char FILE_TEXT[] = "# Track light: nothing retouched\n";
    if (argc != 3) return 2;
    char cfm[1200], why[LIGHT_PHOTO_WHY] = "";
    snprintf(cfm, sizeof cfm, "%s/SIMDATA/NTRACKFM/AL1_T01.FAM", argv[2]);
    if (access(cfm, R_OK) != 0) return puts("skip: no original/"), 77;
    static LightPhotoJob job;
    if (!light_photo_start(&job, argv[1], argv[2], "AL1", 'B', 1585, 0, 0, 1, FILE_TEXT, strlen(FILE_TEXT), why, sizeof why))
        return fprintf(stderr, "FAIL: the photo did not start: %s\n", why), 1;
    for (int i = 0; i < 12000 && light_photo_poll(&job); ++i) usleep(10000);
    if (job.state != LIGHT_PHOTO_DONE) return fprintf(stderr, "FAIL: no photo: %s\n", job.why), 1;
    long blue = 0, orange = 0;
    for (int y = job.h / 12; y < job.h / 5; ++y)   // the sky, above the mountains
        for (int x = 0; x < job.w; ++x) {
            const unsigned char *const p = job.rgba + 4 * ((size_t)y * (size_t)job.w + (size_t)x);
            blue += p[2] > p[0] + 20;
            orange += p[0] > p[2] + 20;
        }
    light_photo_free(&job);
    printf("sky: %ld blue, %ld orange\n", blue, orange);
    if (blue <= 4 * orange) return fprintf(stderr, "FAIL: the Day photo's sky is not the day's\n"), 1;
    puts("editor_light_photo_day: ok");
    return 0;
}
