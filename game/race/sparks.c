#include "game/race/sparks.h"

#include <math.h>
#include <string.h>

enum { BURST = 28, LIFE_SHORTEST = 12, LIFE_SPREAD = 16 };   /* ticks: a fifth of a second to under half */
static const float SCRAPE_SLOWEST = 10.0f, PAST_BODY = 0.05f, TO_THE_WALL = 0.3f;   /* a rubbing side: metres a second, metres past the body, the most they drift out */
enum { SCRAPE_BURST = 4 };
static const float TAIL_AT = -1.55f, TAIL_SPREAD = 0.65f;   /* metres from the middle: a landing's burst, behind it */
static const float SLOWEST = 8.0f, GRAVITY = 9.8f, CARRIED = 0.7f, STREAK_SECONDS = 0.02f;

void sparks_clear(Sparks *s)
{
    memset(s, 0, sizeof *s);
}

/* the model's own randomness: a hash of the tick, the car and the spark's number, 0 to 1 */
static float chance(uint32_t tick, int car, int i, int which)
{
    uint32_t h = tick * 2654435761u ^ (uint32_t)(car * 977 + i * 131 + which) * 40503u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return (float)(h & 0xffff) / 65535.0f;
}

int sparks_emit(Sparks *s, const SparksEmit *e)
{
    if (e->car < 0 || e->car >= SPARKS_CARS) return 0;
    if (s->has_tick[e->car] && e->tick < s->last_tick[e->car]) sparks_clear(s);
    else if (s->has_tick[e->car] && e->tick == s->last_tick[e->car]) return 0;
    s->last_tick[e->car] = e->tick, s->has_tick[e->car] = 1;
    const int scraping = e->scrape != 0 && e->speed >= SCRAPE_SLOWEST;
    if (!(e->landed && e->speed >= SLOWEST) && !scraping) return 0;
    const int count = e->landed ? BURST : SCRAPE_BURST;
    for (int i = 0; i < count; i++) {
        const float across = chance(e->tick, e->car, i, 0) * 2.0f - 1.0f, along = chance(e->tick, e->car, i, 1) * 2.0f - 1.0f;
        const float forward = e->speed * CARRIED * (0.6f + 0.6f * chance(e->tick, e->car, i, 2)), side = across * 3.0f;
        Spark *p = &s->p[s->next];
        s->next = (s->next + 1) % SPARKS_MAX;
        const float back = TAIL_AT + along * TAIL_SPREAD;   /* a landing: under the tail, so none shows over the hood */
        p->x = e->at[0] + e->right[0] * across * 0.8f + e->forward[0] * back;
        p->z = e->at[2] + e->right[1] * across * 0.8f + e->forward[1] * back;
        p->y = e->at[1];
        p->vx = e->forward[0] * forward + e->right[0] * side;
        p->vz = e->forward[1] * forward + e->right[1] * side;
        p->vy = 0.6f + 2.4f * chance(e->tick, e->car, i, 3);
        if (!e->landed) {   /* a wall: between it and the body, along the body, left behind; never back into the car */
            const float off = (float)e->scrape * (e->half_width + PAST_BODY), out = (float)e->scrape * TO_THE_WALL * chance(e->tick, e->car, i, 5);
            p->x = e->at[0] + e->right[0] * off + e->forward[0] * along * 1.8f;
            p->z = e->at[2] + e->right[1] * off + e->forward[1] * along * 1.8f;
            p->y = e->at[1] + 0.2f + 0.3f * chance(e->tick, e->car, i, 6);
            p->vx = e->forward[0] * forward * 0.7f + e->right[0] * out;
            p->vz = e->forward[1] * forward * 0.7f + e->right[1] * out;
            p->vy = 0.2f + 1.2f * chance(e->tick, e->car, i, 3);   /* a low fan */
        }
        p->born = e->tick;
        p->node = e->node;
        p->life = (uint8_t)(LIFE_SHORTEST + (int)(chance(e->tick, e->car, i, 4) * (float)LIFE_SPREAD));
        p->live = 1;
    }
    return count;
}

/* where it is `seconds` after it was born; it does not go under the road */
static void place(const Spark *p, float seconds, float out[3])
{
    const float height = p->vy * seconds - 0.5f * GRAVITY * seconds * seconds;
    out[0] = p->x + p->vx * seconds;
    out[1] = p->y + (height > 0.0f ? height : 0.0f);
    out[2] = p->z + p->vz * seconds;
}

int sparks_look(const Spark *p, uint32_t tick, SparkLook *out)
{
    if (!p->live || tick < p->born || tick - p->born >= p->life) return 0;
    const float seconds = (float)(tick - p->born) / (float)SPARKS_TICKS_A_SECOND;
    if (p->vy * seconds - 0.5f * GRAVITY * seconds * seconds < 0.0f) return 0;
    place(p, seconds + STREAK_SECONDS, out->head);
    place(p, seconds, out->tail);
    out->heat = 1.0f - (float)(tick - p->born) / (float)p->life;
    return 1;
}
