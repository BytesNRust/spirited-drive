/* port: the frames between the race's fixed steps (drive_interp.h). */
#include "game/viewer/drive_interp.h"

#include <stdio.h>
#include <string.h>

static int32_t blend(int32_t a, int32_t b, int32_t alpha)
{
    return (int32_t)(a + (((int64_t)b - a) * alpha >> 16));
}

/* the short way round a 24-bit angle: the difference sign-extended from 24 bits */
static int32_t blend_angle(int32_t a, int32_t b, int32_t alpha)
{
    const int32_t d = (int32_t)((uint32_t)(b - a) << 8) >> 8;
    return (int32_t)(a + ((int64_t)d * alpha >> 16));
}

static int64_t gap(int32_t a, int32_t b)
{
    const int64_t d = (int64_t)b - a;
    return d < 0 ? -d : d;
}

static void car_get(DriveInterpPose *p, int i, const Car *c)
{
    p->pos[i][0] = c->x, p->pos[i][1] = c->y, p->pos[i][2] = c->z;
    p->ang[i][0] = c->draw_pitch, p->ang[i][1] = c->heading, p->ang[i][2] = c->draw_roll;
    p->ang[i][3] = c->tilt_x, p->ang[i][4] = c->tilt_z;
    p->steer[i] = c->steer;
    p->use_matrix[i] = c->use_matrix;
    memcpy(p->matrix[i], c->matrix, sizeof p->matrix[i]);
}

static void car_put(Car *c, const DriveInterpPose *p, int i)
{
    c->x = p->pos[i][0], c->y = p->pos[i][1], c->z = p->pos[i][2];
    c->draw_pitch = p->ang[i][0], c->heading = p->ang[i][1], c->draw_roll = p->ang[i][2];
    c->tilt_x = p->ang[i][3], c->tilt_z = p->ang[i][4];
    c->steer = p->steer[i];
    c->use_matrix = p->use_matrix[i];
    memcpy(c->matrix, p->matrix[i], sizeof c->matrix);
}

void drive_interp_capture(DriveInterpPose *p, const RaceSim *sim)
{
    memset(p, 0, sizeof *p);
    const RaceState *race = &sim->race;
    p->followed = -1;
    for (int i = 0; i < RACE_CARS; i++) {
        p->present[i] = race->cars[i] != NULL;
        if (p->present[i] && race->cars[i] == race->chase.car) p->followed = i;
        if (p->present[i]) car_get(p, i, race->cars[i]);
    }
    memcpy(p->eye, race->chase.position, sizeof p->eye);
    memcpy(p->eye_ang, race->chase.angles, sizeof p->eye_ang);
    p->eye_node = race->chase.node;
    p->chase_kind = race->chase.kind;
    p->tick = race->tick;
    p->valid = 1;
}

/* how far car i moved past a step of driving (16.16 metres), 0 when it did not; in both poses */
static int64_t car_jump(const DriveInterpPose *a, const DriveInterpPose *b, int i)
{
    int64_t far = 0;
    for (int k = 0; k < 3; k++)
        if (gap(a->pos[i][k], b->pos[i][k]) > far) far = gap(a->pos[i][k], b->pos[i][k]);
    return far > DRIVE_INTERP_CAR_JUMP ? far : 0;
}

/* why the whole step is shown as it is, into out ("" when it is not) */
static void snap_reason(const DriveInterpPose *a, const DriveInterpPose *b, char *out, size_t cap)
{
    out[0] = '\0';
    const int64_t ticks = (int64_t)b->tick - a->tick;
    int64_t eye = 0;
    for (int k = 0; k < 3; k++)
        if (gap(a->eye[k], b->eye[k]) > eye) eye = gap(a->eye[k], b->eye[k]);
    const int f = b->followed;
    if (!a->valid || !b->valid) snprintf(out, cap, "no pose");
    else if (a->chase_kind != b->chase_kind) snprintf(out, cap, "camera %d to %d", (int)a->chase_kind, (int)b->chase_kind);
    else if (ticks < 1 || ticks > 2) snprintf(out, cap, "%lld ticks", (long long)ticks);
    else if (f >= 0 && a->present[f] != b->present[f]) snprintf(out, cap, "followed car %d present changed", f);
    else if (f >= 0 && a->present[f] && car_jump(a, b, f) != 0)
        snprintf(out, cap, "followed car %d jumped %lld m", f, (long long)(car_jump(a, b, f) >> 16));
    else if (eye > DRIVE_INTERP_EYE_JUMP) snprintf(out, cap, "eye jumped %lld m", (long long)(eye >> 16));
}

int drive_interp_snap(const DriveInterpPose *a, const DriveInterpPose *b)
{
    char reason[64];
    snap_reason(a, b, reason, sizeof reason);
    return reason[0] != '\0';
}

int drive_interp_why(const DriveInterpPose *a, const DriveInterpPose *b, char *out, size_t cap)
{
    char reason[64], cars[128] = "";
    snap_reason(a, b, reason, sizeof reason);
    int skipped = 0;
    size_t n = 0;
    for (int i = 0; i < RACE_CARS && a->valid && b->valid; i++) {
        if (i == b->followed) continue;
        const int changed = a->present[i] != b->present[i];
        const int64_t far = !changed && a->present[i] ? car_jump(a, b, i) : 0;
        if (!changed && far == 0) continue;
        skipped++;
        if (n >= sizeof cars - 1) continue;
        if (changed) n += (size_t)snprintf(cars + n, sizeof cars - n, "%scar %d present changed", n ? ", " : "", i);
        else n += (size_t)snprintf(cars + n, sizeof cars - n, "%scar %d jumped %lld m", n ? ", " : "", i, (long long)(far >> 16));
    }
    int len = 0;
    if (reason[0] != '\0' && skipped == 0) len = snprintf(out, cap, "snapped: %s", reason);
    else if (skipped != 0)
        len = snprintf(out, cap, "%s%s%s%d car%s not blended (%s)", reason[0] ? "snapped: " : "", reason, reason[0] ? "; " : "",
                       skipped, skipped == 1 ? "" : "s", cars);
    return len;
}

void drive_interp_apply(RaceSim *sim, const DriveInterpPose *a, const DriveInterpPose *b, int32_t alpha,
                        DriveInterpPose *saved)
{
    drive_interp_capture(saved, sim);
    RaceState *race = &sim->race;
    for (int i = 0; i < RACE_CARS; i++) {
        if (race->cars[i] == NULL || !a->present[i] || !b->present[i]) continue;
        if (car_jump(a, b, i) != 0) continue;   /* moved by the road, not driven: as b has it */
        DriveInterpPose m;
        for (int k = 0; k < 3; k++) m.pos[i][k] = blend(a->pos[i][k], b->pos[i][k], alpha);
        for (int k = 0; k < 5; k++) m.ang[i][k] = blend_angle(a->ang[i][k], b->ang[i][k], alpha);
        m.steer[i] = blend(a->steer[i], b->steer[i], alpha);
        m.use_matrix[i] = b->use_matrix[i];
        for (int k = 0; k < 9; k++)
            m.matrix[i][k] = a->use_matrix[i] && b->use_matrix[i] ? blend(a->matrix[i][k], b->matrix[i][k], alpha)
                                                                   : b->matrix[i][k];
        car_put(race->cars[i], &m, i);
    }
    for (int k = 0; k < 3; k++) {
        race->chase.position[k] = blend(a->eye[k], b->eye[k], alpha);
        race->chase.angles[k] = blend_angle(a->eye_ang[k], b->eye_ang[k], alpha);
    }
    /* the older node at every alpha: the car rows of the step's first frame are flagged against it (ported_view's
     * ahead rows), and a frame that switched to the newer node would look them up one row off. Turbo's 3-tick gap
     * saturates alpha about 7 ms before its step, so such a frame comes. */
    race->chase.node = a->eye_node;
}

void drive_interp_restore(RaceSim *sim, const DriveInterpPose *saved)
{
    RaceState *race = &sim->race;
    for (int i = 0; i < RACE_CARS; i++)
        if (race->cars[i] != NULL && saved->present[i]) car_put(race->cars[i], saved, i);
    memcpy(race->chase.position, saved->eye, sizeof saved->eye);
    memcpy(race->chase.angles, saved->eye_ang, sizeof saved->eye_ang);
    race->chase.node = saved->eye_node;
}

int32_t drive_interp_alpha(uint64_t elapsed, uint64_t step)
{
    if (step == 0 || elapsed >= step) return DRIVE_INTERP_ONE;
    return (int32_t)((elapsed << 16) / step);
}
