/* port: lamp_boards.h */
#include "game/race/lamp_boards.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { GAP = 3, PATCHES_MAX = 16, LINES_MAX = 64, CORE = 5, RIM = 10, TRANSPARENT = 255 };

typedef struct {
    int scenery, x, y, core, rim, around, day, taken;
} Line;

typedef struct {
    int x0, y0, x1, y1;
} Patch;

static int parse(const char *text, Line *lines)
{
    int n = 0;
    while (text != NULL && *text != '\0' && n < LINES_MAX) {
        const char *end = strchr(text, '\n');
        const size_t len = end != NULL ? (size_t)(end - text) : strlen(text);
        char row[128];
        snprintf(row, sizeof row, "%.*s", (int)(len < sizeof row ? len : sizeof row - 1), text);
        Line l = { 0 };
        if (row[0] != '#' && sscanf(row, "%d %d %d %d %d", &l.scenery, &l.x, &l.y, &l.core, &l.rim) == 5) {
            l.around = strstr(row, "around") != NULL;
            l.day = strstr(row, "day") != NULL;
            lines[n++] = l;
        }
        text = end != NULL ? end + 1 : NULL;
    }
    return n;
}

/* the patches of the marked texels, texels GAP or less apart in one patch, ordered left to right */
static int patches(const uint8_t *plane, int w, int h, Patch *out)
{
    uint8_t *seen = calloc((size_t)w, (size_t)h);
    int *stack = malloc((size_t)w * (size_t)h * sizeof *stack);
    int n = 0;
    for (int i = 0; seen != NULL && stack != NULL && i < w * h && n < PATCHES_MAX; i++) {
        if (!plane[i] || seen[i]) continue;
        Patch p = { w, h, -1, -1 };
        int top = 0;
        stack[top++] = i, seen[i] = 1;
        while (top > 0) {
            const int at = stack[--top], x = at % w, y = at / w;
            p.x0 = x < p.x0 ? x : p.x0, p.y0 = y < p.y0 ? y : p.y0, p.x1 = x > p.x1 ? x : p.x1, p.y1 = y > p.y1 ? y : p.y1;
            for (int ny = y - GAP; ny <= y + GAP; ny++)
                for (int nx = x - GAP; nx <= x + GAP; nx++)
                    if (nx >= 0 && nx < w && ny >= 0 && ny < h && plane[ny * w + nx] && !seen[ny * w + nx]) stack[top++] = ny * w + nx, seen[ny * w + nx] = 1;
        }
        int k = n++;
        for (; k > 0 && out[k - 1].x0 > p.x0; k--) out[k] = out[k - 1];
        out[k] = p;
    }
    free(seen), free(stack);
    return n;
}

/* the board's unused line whose glow is nearest to the patch; NULL when none is left */
static Line *nearest(Line *lines, int count, int scenery, const Patch *p)
{
    Line *best = NULL;
    long score = 0;
    for (int i = 0; i < count; i++) {
        if (lines[i].taken || lines[i].scenery != scenery) continue;
        const long dx = lines[i].x - (p->x0 + p->x1) / 2, dy = lines[i].y - p->y1, d = dx * dx + dy * dy;
        if (best == NULL || d < score) best = &lines[i], score = d;
    }
    return best;
}

static void glow(StreetLamp *lamp, const Line *l)
{
    lamp->halo_x = l->x, lamp->halo_y = l->y, lamp->core = l->core, lamp->rim = l->rim, lamp->halo_around = l->around, lamp->day = l->day;
}

int lamp_boards_build(const char *text, const LampPlane *boards, int board_count, StreetLamp *out, int max)
{
    Line lines[LINES_MAX];
    const int line_count = parse(text, lines);
    int n = 0;
    for (int b = 0; boards != NULL && out != NULL && b < board_count; b++) {
        const LampPlane *const board = &boards[b];
        Patch patch[PATCHES_MAX];
        const int count = board->plane != NULL ? patches(board->plane, board->width, board->height, patch) : 0;
        const StreetLamp base = { .scenery = board->scenery, .width = board->width, .height = board->height, .transparent = TRANSPARENT, .core = CORE, .rim = RIM };
        for (int i = 0; i < count && n < max; i++) {
            const Patch *const p = &patch[i];
            StreetLamp *const lamp = &out[n++];
            *lamp = base, lamp->lens = board->plane;
            lamp->lens_rect[0] = p->x0, lamp->lens_rect[1] = p->y0, lamp->lens_rect[2] = p->x1, lamp->lens_rect[3] = p->y1;
            Line *const l = nearest(lines, line_count, board->scenery, p);
            if (l != NULL) glow(lamp, l), l->taken = 1;
            else lamp->halo_x = (p->x0 + p->x1) / 2, lamp->halo_y = p->y1 + 1;
        }
        for (int i = 0; count == 0 && i < line_count && n < max; i++) {
            if (lines[i].scenery != board->scenery) continue;
            StreetLamp *const lamp = &out[n++];
            *lamp = base, lamp->lens_rect[3] = -1;
            glow(lamp, &lines[i]);
        }
    }
    return n;
}
