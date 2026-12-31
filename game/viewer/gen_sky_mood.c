#include "viewer/gen_sky.h"

#include <stddef.h>
#include <string.h>

/* sRGB; each hour: the sky at the horizon and at the top, its thin and thick clouds, the cover's gain and floor, the share of stars */

/* Coastal: the CD's long banks low over the sea, clear above */
static const GenSkyMood COAST = { 1.0f, 0, { NULL, NULL, NULL, NULL }, 0.0f };

/* City: the noon near white (CITY in gen_sky.c); at dawn and dusk scattered light grey clouds, the sky a third of the way to grey */
static const GenSkyHourMood CITY_DAWN = { { { 222, 187, 170 }, { 91, 108, 149 } }, { { 192, 178, 178 }, { 154, 142, 148 } }, 1.2f, 0.0f, 0.0f };
static const GenSkyHourMood CITY_DUSK = { { { 212, 122, 71 }, { 74, 61, 101 } }, { { 196, 170, 156 }, { 158, 134, 130 } }, 1.2f, 0.0f, 0.0f };
static const GenSkyMood CITY = { 0.0f, 1, { &CITY_DAWN, NULL, &CITY_DUSK, NULL }, 0.0f };

/* Vertigo Ridge: its picture's hills stand in mist: grey violet with lighter gaps at every hour */
static const GenSkyHourMood RIDGE_DAWN = { { { 176, 166, 172 }, { 134, 126, 142 } }, { { 196, 182, 184 }, { 146, 136, 150 } }, 1.3f, 0.25f, 0.0f };
static const GenSkyHourMood RIDGE_DAY = { { { 182, 186, 198 }, { 153, 157, 178 } }, { { 202, 206, 214 }, { 140, 145, 168 } }, 1.3f, 0.25f, 0.0f };
static const GenSkyHourMood RIDGE_DUSK = { { { 178, 158, 146 }, { 124, 112, 122 } }, { { 200, 172, 156 }, { 136, 118, 122 } }, 1.3f, 0.25f, 0.0f };
static const GenSkyHourMood RIDGE_NIGHT = { { { 40, 44, 56 }, { 16, 18, 26 } }, { { 56, 60, 74 }, { 30, 32, 42 } }, 1.3f, 0.25f, 0.0f };
static const GenSkyMood RIDGE = { 0.0f, 0, { &RIDGE_DAWN, &RIDGE_DAY, &RIDGE_DUSK, &RIDGE_NIGHT }, 0.85f };

/* Lost Vegas: at night more and darker clouds, a sky near black, few stars */
static const GenSkyHourMood VEGAS_NIGHT = { { { 20, 24, 36 }, { 2, 3, 8 } }, { { 40, 44, 52 }, { 24, 28, 32 } }, 1.6f, 0.2f, 0.25f };
static const GenSkyMood VEGAS = { 0.0f, 0, { NULL, NULL, NULL, &VEGAS_NIGHT }, 0.0f };

/* Burnt Sienna: mostly covered, long grey clouds with a little blue between */
static const GenSkyHourMood SIENNA_DAWN = { { { 208, 176, 170 }, { 112, 118, 150 } }, { { 190, 172, 172 }, { 140, 130, 150 } }, 1.2f, 0.2f, 0.0f };
static const GenSkyHourMood SIENNA_DAY = { { { 214, 210, 214 }, { 140, 170, 212 } }, { { 194, 198, 204 }, { 162, 166, 190 } }, 1.2f, 0.18f, 0.0f };
static const GenSkyHourMood SIENNA_DUSK = { { { 216, 150, 112 }, { 104, 92, 122 } }, { { 196, 152, 132 }, { 140, 112, 124 } }, 1.2f, 0.2f, 0.0f };
static const GenSkyMood SIENNA = { 0.0f, 0, { &SIENNA_DAWN, &SIENNA_DAY, &SIENNA_DUSK, NULL }, 0.0f };

/* Industrial: dirty blue grey with light breaks, dull at dawn and dusk */
static const GenSkyHourMood SMOG_DAWN = { { { 140, 130, 130 }, { 86, 82, 96 } }, { { 166, 152, 150 }, { 104, 96, 108 } }, 1.4f, 0.3f, 0.0f };
static const GenSkyHourMood SMOG_DAY = { { { 133, 141, 153 }, { 89, 93, 105 } }, { { 174, 178, 186 }, { 109, 117, 133 } }, 1.4f, 0.3f, 0.0f };
static const GenSkyHourMood SMOG_DUSK = { { { 142, 122, 110 }, { 86, 76, 84 } }, { { 166, 142, 126 }, { 108, 92, 96 } }, 1.4f, 0.3f, 0.0f };
static const GenSkyHourMood SMOG_NIGHT = { { { 42, 40, 44 }, { 12, 12, 18 } }, { { 60, 56, 60 }, { 34, 32, 38 } }, 1.4f, 0.3f, 0.0f };
static const GenSkyMood SMOG = { 0.0f, 0, { &SMOG_DAWN, &SMOG_DAY, &SMOG_DUSK, &SMOG_NIGHT }, 0.75f };

const GenSkyMood *gen_sky_mood(const char *track)
{
    static const struct { const char *track; const GenSkyMood *mood; } MOODS[] = {
        { "CL1", &COAST }, { "CL2", &COAST }, { "CL3", &COAST }, { "CY1", &CITY }, { "CY2", &CITY }, { "CY3", &CITY },
        { "TR3", &RIDGE }, { "TR4", &VEGAS }, { "TR6", &SIENNA }, { "TR7", &SMOG },
    };
    for (size_t i = 0; i < sizeof MOODS / sizeof *MOODS; i++) {
        const char *a = track, *b = MOODS[i].track;
        while (*b != '\0' && (*a | 32) == (*b | 32)) a++, b++;
        if (*a == '\0' && *b == '\0') return MOODS[i].mood;
    }
    return NULL;
}
