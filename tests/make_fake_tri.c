/* Writes a synthetic TRI (tests/fake_tri.h) for the shell tests of the Studio that need a track's node count and no CD data. usage: make_fake_tri FILE SEGMENTS [SEGMENT:SLOT ...], the listed segments textured with SLOT */
#include "fake_tri.h"

int main(int argc, char **argv)
{
    if (argc < 3) return fprintf(stderr, "usage: make_fake_tri FILE SEGMENTS [SEGMENT:SLOT ...]\n"), 2;
    const int segments = atoi(argv[2]);
    uint8_t *slots = segments > 0 ? malloc((size_t)segments) : NULL;
    if (slots == NULL) return 1;
    memset(slots, 0x21, (size_t)segments);
    for (int i = 3; i < argc; i++) {
        int segment = -1, slot = 0;
        if (sscanf(argv[i], "%d:%d", &segment, &slot) == 2 && segment >= 0 && segment < segments) slots[segment] = (uint8_t)slot;
    }
    const int ok = fake_tri_write_slots(argv[1], segments, slots);
    free(slots);
    return ok ? 0 : 1;
}
