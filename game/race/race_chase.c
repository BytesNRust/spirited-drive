/* The camera that follows a car (race_chase.h). */
#include "game/race/race_chase.h"

#include "game/race/car_draw.h"
#include "game/race/car_progress.h"
#include "game/race/race_camera.h"
#include "game/race/race_follow.h"
#include "game/sys/fixed_math.h"
#include "game/sys/rigid_math.h"

#include <string.h>

enum {
    SLOT2_FLAGS = 0x42400,      /* flags_174 bits 0043f8f8 looks for */
    NO_SECOND_CAR = 9,          /* entries[1].car: 0043f948 never true */
    KIND_NO_ROAD = 13,          /* the car does not face the road (00405de8) */
    KIND_STILL = 9,             /* the eye stays at the row's target */
    KIND_PASSED = 6,            /* the other player's car just behind */
    KIND_PASSED_COP = 7,        /* slot 2's car just behind */
    KIND_REPLAY = 10,
    KIND_ALT = 8,               /* takes alt_target whatever the last kind */
    STEADY_LIFT_STEPS = 8,      /* port (chase_steady): chase_height's lift reaches the eye an eighth a tick */
    CAMERA2 = 2,                /* 004b78e8 */
    LOOK_NODES = 12,            /* the road's direction from 12 nodes either side */
    NEAR_NODES = 0x10,          /* the eye jumps to the car beyond this many nodes */
    BLEND_FULL = 0x600,         /* car +0x39d >> 8 against the two node spans */
    HALF_TURN = 0x800000,       /* 24-bit angles */
    FULL_TURN = 0x1000000,
    HEADING_SCALE = 0x400,      /* node heading (0x4000 a turn) to 24 bits */
    VERGE_UNIT = 0x2000,        /* node verge and barrier bytes to 16.16 */
    GLIDE_NEAR = 0x1999,        /* a dividing glide ends this close in z */
    ROAD_CLEARANCE = 0x60000,   /* the eye stays this far above the road at physics 4 */
    PHYSICS_ROAD = 4,
    AIM_MASK = 0xfffc00
};

/* 004b6bb0 and 004b78a8 as the exe holds them */
static const ChaseKind KINDS[CHASE_KINDS] = {
    { 0, { -0x6666, 0xe666, 0 }, YAW_UNSET, 0x10000, 0, { 1, 1, 1, 0 }, 0, 0, 0, 1, 0, -1, 0, { 0, 0, 0 }, 0, NULL },
    { 1, { 0, 0xe666, 0 }, YAW_UNSET, 0x140000, 0, { 2, 2, 2, 0 }, 3, 0, 0, 0, 32, -1, 0, { 0, 0, 0 }, 0, NULL },
    { 1, { 0, 0x1b333, -0x40000 }, YAW_UNSET, 0x140000, 3, { 3, 3, 3, 1 }, 3, 0, 0, 0, 32, -1, 0, { 0, 0x14ccc, -0x2b333 }, 1, NULL },
    { 1, { 0, 0x2cccc, -0x63333 }, YAW_UNSET, 0x140000, 3, { 4, 4, 10, 0 }, 3, 0, 0, 0, 32, -1, 0, { 0, 0, 0 }, 0, NULL },
    { 1, { 0, 0x40000, -0x100000 }, YAW_UNSET, 0x140000, 1, { 5, 5, 10, 1 }, 5, 0, 0, 0, 32, -1, 0, { 0, 0, 0 }, 0, NULL },
    { 1, { 0, 0x3cccc, -0x80000 }, YAW_UNSET, 0xc0000, 1, { 11, 6, 10, 1 }, 5, 0, 0, 0, 32, -1, 0, { 0, 0, 0 }, 0, NULL },
    { 1, { 0, 0x3cccc, -0x80000 }, YAW_UNSET, 0x140000, 1, { 7, 7, 10, 1 }, 5, 0, 0, 0, 32, -1, 0, { 0, 0x18000, -0x30000 }, 1, NULL },
    { 1, { 0, 0x30000, -0x63333 }, YAW_UNSET, 0xc0000, 1, { 11, 10, 10, 1 }, 5, 0, 0, 0, 32, -1, 0, { 0, 0x18000, -0x30000 }, 1, NULL },
    { 1, { -0x6666, 0xe666, 0 }, YAW_UNSET, 0x140000, 4, { 1, 0, 0, 0 }, 5, 0, 0, 0, 90, 0, -0x38000, { 0, 0x90000, -0x260000 }, 1, NULL },
    { 1, { 0, 0x30000, -0xc0000 }, YAW_UNSET, 0x10000, 0, { 11, 10, 10, 0 }, 0, 0, 0, 1, 32, -1, 0, { 0, 0, 0 }, 0, NULL },
    { 1, { -0x6666, 0xe666, 0 }, YAW_UNSET, 0x140000, 3, { 1, 0, 0, 0 }, 4, 0, 0, 0, 40, 0, -0x38000, { 0, 0, 0 }, 0, NULL },
    { 1, { -0x6666, 0xe666, 0 }, YAW_UNSET, 0x140000, 3, { 1, 0, 0, 0 }, 4, 0, 0, 0, 40, 1, -0x38000, { 0, 0, 0 }, 0, NULL },
    { 1, { 0, 0x60000, -0x100000 }, YAW_UNSET, 0xc0000, 4, { 11, 10, 10, 1 }, 5, 0, 0, 0, 32, -1, 0, { 0, 0x18000, -0x30000 }, 1, NULL },
    { 1, { 0, 0x2cccc, -0xa0000 }, YAW_UNSET, 0xc0000, 4, { 11, 10, 10, 1 }, 4, 0, 0, 0, 40, -1, 0, { 0, 0, 0 }, 0, NULL },
};

static const RaceCamera CAMERAS[RACE_CAMERAS] = {
    { 85, 0x10000, 0, 0, 0, 0, NULL, NULL },
    { 96, 0x10000, 1, 1, 1, 0, NULL, NULL },
    { 70, 0x8000, 4, 4, 4, 0, NULL, NULL }
};

static int32_t sub(int32_t a, int32_t b)
{
    return (int32_t)((uint32_t)a - (uint32_t)b);
}

static int32_t add(int32_t a, int32_t b)
{
    return (int32_t)((uint32_t)a + (uint32_t)b);
}

static int32_t mul(int32_t a, int32_t b)
{
    return (int32_t)((uint32_t)a * (uint32_t)b);
}

void race_chase_glide(RaceChase *chase, const int32_t to[3], int32_t divide, int32_t ticks)
{
    if (ticks == 0) return;
    for (int i = 0; i < 3; i++) {
        const int32_t gap = sub(to[i], chase->target[i]);
        if (divide == 0) chase->step[i] = gap >> (ticks & 31);
        else if (ticks == -1 && gap == INT32_MIN) chase->step[i] = gap;  /* port guard: idiv faults there */
        else chase->step[i] = gap / ticks;
    }
}

int32_t race_chase_distance(const int32_t a[3], const int32_t b[3])
{
    const int32_t dx = sub(a[0], b[0]), dz = sub(a[2], b[2]);
    const int32_t sum = (int32_t)((uint32_t)fx_mul_round(dx, dx) + (uint32_t)fx_mul_round(dz, dz));
    return rm_sqrt(sum, 8, sum);
}

static int32_t neg(int32_t a)
{
    return (int32_t)(0u - (uint32_t)a);
}

void race_chase_unturn(const int32_t from[3], int32_t out[3], int32_t pitch, int32_t roll, int32_t yaw)
{
    int32_t x[9], z[9], y[9], xz[9], m[9];
    mat3_rotate_x(x, neg(pitch));
    mat3_rotate_z(z, neg(roll));
    mat3_rotate_y(y, neg(yaw));
    mat3_mul(x, z, xz);
    mat3_mul(xz, y, m);
    const int32_t v[3] = { from[0] >> 8, from[1] >> 8, from[2] >> 8 };
    mat3_apply(v, m, out);
    for (int i = 0; i < 3; i++) out[i] = (int32_t)((uint32_t)out[i] << 8);
}

/* port guard: a car slot outside the table or empty is none */
static const Car *slot_car(const RaceState *race, int32_t slot)
{
    return slot >= 0 && slot < RACE_CARS ? race->cars[slot] : NULL;
}

/* port: the police car the cameras go by: the one nearest the player */
static int32_t police_slot_near(const RaceState *race)
{
    const Car *car = slot_car(race, race->player);
    return race_police_nearest(race, car != NULL ? car->node : 0);
}

static int ahead_by(const RaceState *race, const Car *other, int32_t after, int32_t upto)
{
    const Car *car = slot_car(race, race->player);
    if (car == NULL || other == NULL) return 0;
    const int32_t gap = sub(car->node, other->node);
    return after < gap && gap <= upto;
}

int race_chase_ahead_of_police(const RaceState *race, int32_t after, int32_t upto)
{
    const Car *other = slot_car(race, police_slot_near(race));
    if (race->unknown_4fbab8 == 0 || other == NULL) return 0;
    /* the word at +0x174: flags_174..flags_176[1] */
    const uint32_t flags = (uint32_t)other->flags_174 | (uint32_t)other->flags_175 << 8 |
                           (uint32_t)other->flags_176[0] << 16 | (uint32_t)other->flags_176[1] << 24;
    if ((flags & SLOT2_FLAGS) == 0) return 0;
    return ahead_by(race, other, after, upto);
}

int race_chase_ahead_of_other(const RaceState *race, int32_t after, int32_t upto)
{
    if (race->entries[1].car == NO_SECOND_CAR) return 0;
    return ahead_by(race, slot_car(race, (int32_t)(1u - (uint32_t)race->player)), after, upto);
}

int32_t race_chase_road_height(const RaceState *race, int32_t node, const int32_t point[3])
{
    const TriNode here = race_node(race, node), next = race_node(race, (int32_t)((uint32_t)node + 1u));
    const int32_t at[3] = { here.position.x, here.position.y, here.position.z };
    const int32_t to[3] = { next.position.x, next.position.y, next.position.z };
    const int32_t side_at[3] = { at[0] + here.z_orientation * 2, at[1] + here.slant_b * 2, at[2] + here.x_orientation * 2 };
    int32_t along[3], side[3], normal[3];
    for (int i = 0; i < 3; i++) {
        along[i] = sub(to[i], at[i]);
        side[i] = sub(side_at[i], at[i]);
    }
    fx_cross(along, side, normal);
    const int32_t rise = (int32_t)(0u - (uint32_t)fx_mul_round(normal[2], sub(point[2], to[2])) -
                                   (uint32_t)fx_mul_round(normal[0], sub(point[0], to[0])));
    if (normal[1] == 0 || (normal[1] == -1 && rise == INT32_MIN)) return to[1];  /* port guard: idiv faults */
    return (int32_t)((uint32_t)fx_div(rise, normal[1]) + (uint32_t)to[1]);
}

void race_chase_init(RaceState *race)
{
    memcpy(race->chase_kinds, KINDS, sizeof KINDS);
    memcpy(race->cameras, CAMERAS, sizeof CAMERAS);
}

/* 0042ebbc(eax, edx) */
static int32_t angle_of(int32_t eax, int32_t edx)
{
    return (int32_t)((uint32_t)fx_atan2(edx, eax) << 8);
}

/* port guard: no car does not face the road */
static int faces_road(const RaceState *race, const Car *car)
{
    return car != NULL && camera_faces_road(car, race);
}

static int32_t node_heading(const RaceState *race, int32_t node)
{
    return race_node(race, node).orientation * HEADING_SCALE;
}

void race_chase_road_yaw(const RaceState *race, RaceChase *chase) { chase->yaw = node_heading(race, chase->node); }

int32_t race_chase_node_heading(const RaceState *race, int32_t node) { return node_heading(race, node); }

static int32_t magnitude(int32_t v)
{
    return v < 1 ? neg(v) : v;
}

static void place_eye(RaceChase *chase)
{
    const Car *base = chase->base;
    chase->eye[0] = add(base->x, chase->offset[0]);
    chase->eye[1] = add(base->y, chase->offset[1]);
    chase->eye[2] = add(base->z, chase->offset[2]);
}

static void take_view(RaceState *race, RaceChase *chase, int32_t kind, int record);

void race_chase_follow(RaceState *race, RaceChase *chase, Car *car, int32_t kind)
{
    if (car == NULL) return;
    /* 00404450 */
    chase->base = car;
    chase->eye[0] = car->x, chase->eye[1] = car->y, chase->eye[2] = car->z;
    chase->car_angles = car;
    chase->aim[0] = car->pitch, chase->aim[1] = car->yaw, chase->aim[2] = car->roll;
    memcpy(chase->angles, chase->aim, sizeof chase->angles);
    memset(chase->offset, 0, sizeof chase->offset);
    memset(chase->turn, 0, sizeof chase->turn);
    chase->node = car->node;
    chase->flags = 1;
    chase->unknown_08 = 0;
    chase->next_kind = kind;
    if (car != chase->car) chase->yaw = node_heading(race, car->node);
    chase->car = car;
    chase->port_follow_car = NULL;   /* port (port_follow_camera): a view change or a race start starts the yaw spring again at the car's heading, no sweep */
    take_view(race, chase, kind, 0);   /* port (last_camera): the race's own setup, not the player's choice */
}

enum { SETTLE_TICKS = 32 };

void race_chase_settled(const RaceState *race, Car *car, int32_t kind, RaceChase *out)
{
    static RaceState copy;
    copy = *race;
    copy.port_follow_camera = 0, copy.port_no_cockpit = 0, copy.port_last_camera = 0;
    copy.camera_hold = 1;       /* no view's sweep in from its other place */
    copy.select_view = NULL;    /* no layout of the race's changes */
    copy.chase.car = NULL;      /* the heading starts at the road's */
    race_chase_follow(&copy, &copy.chase, car, kind);
    /* the eye at its place and heading, not gliding in from the view before */
    memcpy(copy.chase.target, copy.chase_kinds[copy.chase.kind].target, sizeof copy.chase.target);
    copy.chase.yaw = car->yaw;
    for (int i = 0; i < SETTLE_TICKS; i++) race_chase_tick(&copy, &copy.chase);
    *out = copy.chase;
}

enum {
    KIND_OTHER = 6, KIND_POLICE = 7, KIND_ATTACHED = 5, KIND_LAST_OUTSIDE = 3, KIND_NEAR_A = 10, KIND_NEAR_B = 11,
    AHEAD_POLICE = -1, AHEAD_OTHER = -10, AHEAD_UPTO = 12, RACING = 1
};

/* 0040594c's choice of the next kind */
int32_t race_chase_pick(RaceState *race, const RaceChase *chase)
{
    const int32_t *cycle = race->chase_kinds[chase->kind].cycle;
    if (race->phase == RACING) {
        if (race->replay == 0 && race->viewed == race->player && race->unknown_513e6c == 0) {
            if (race->port_replay_cameras == 0) return cycle[CYCLE_OWN];
            /* port: the extra takes the replay's cycle, but from 5 (whose next, 11, is a fly-in that hands over to 1)
             * the own car's 10, the fly-in that ends in the dash; a press during 11's glide goes there too */
            if (chase->kind == KIND_ATTACHED || chase->kind == KIND_NEAR_B) return KIND_NEAR_A;
            if (chase->kind == KIND_NEAR_A) return cycle[CYCLE_OWN];
        }
        return cycle[CYCLE_RACING];
    }
    if (chase->kind != KIND_POLICE && race->cops != 0 && race_chase_ahead_of_police(race, AHEAD_POLICE, AHEAD_UPTO) &&
        race->chase_auto != 0) {
        race->chase_auto = 0;
        return KIND_POLICE;
    }
    if (chase->kind != KIND_OTHER && race_chase_ahead_of_other(race, AHEAD_OTHER, AHEAD_UPTO) && race->chase_auto != 0 &&
        chase->kind != KIND_NEAR_A) {
        race->chase_auto = 0;
        return KIND_OTHER;
    }
    if (cycle[CYCLE_IDLE] == KIND_POLICE && race->cops == 0) return race->cops;
    return cycle[CYCLE_IDLE];
}

static Car *cycle_car(RaceState *race, int32_t slot)
{
    return slot >= 0 && slot < RACE_CARS ? race->cars[slot] : NULL;  /* port guard */
}

void race_chase_cycle(RaceState *race, RaceChase *chase)
{
    const int32_t was = chase->next_kind;
    /* port guard: a table whose kinds lead back to a 6 or 7 not ahead runs on
     * for ever in the original; the exe's own table does not */
    for (int turns = 0; turns <= CHASE_KINDS; turns++) {
        if (chase->kind < 0 || chase->kind >= CHASE_KINDS) return;  /* port guard: the original indexes unchecked */
        chase->next_kind = race_chase_pick(race, chase);
        const int32_t kind = chase->next_kind;
        Car *car;
        if (kind == KIND_OTHER) {
            if (!race_chase_ahead_of_other(race, AHEAD_OTHER, AHEAD_UPTO)) {
                chase->kind = kind;
                continue;
            }
            car = cycle_car(race, race->player == 0);
        } else if (kind == KIND_POLICE && race->unknown_4fbab8 != 0) {
            if (!race_chase_ahead_of_police(race, AHEAD_POLICE, AHEAD_UPTO)) {
                chase->kind = kind;
                continue;
            }
            car = cycle_car(race, police_slot_near(race));
        } else {
            if ((kind == KIND_NEAR_A || kind == KIND_NEAR_B || kind <= KIND_LAST_OUTSIDE) && race->camera_hold != 0) {
                chase->next_kind = was;
                return;
            }
            car = cycle_car(race, race->viewed);
        }
        race_chase_follow(race, chase, car, kind);
        if (chase->next_kind == KIND_ATTACHED) race->chase_auto = 1;
        race_chase_take(race, chase, chase->next_kind);
        return;
    }
}

int32_t race_chase_start_kind(const RaceState *race, const ChaseKind *row, int32_t next)
{
    if (race->port_last_camera == 0 || race->port_start_camera <= 0 || race->replay != 0 || row != &race->chase_kinds[KIND_ALT]) return next;
    return race->port_start_camera - 1;
}

int race_chase_remembers(const RaceState *race, const RaceChase *chase, int32_t kind)
{
    return race->port_last_camera != 0 && race->phase == RACING && race->replay == 0 && kind >= 0 && kind <= KIND_ATTACHED &&
           race->player >= 0 && race->player < RACE_CARS && chase->car == race->cars[race->player];
}

/* record: the kind is the player's own choice (a view key, a menu), kept as the camera for the next race. race_chase_follow's takes (the race's start, the finish's
 * outside view, another car, a cut) are the race's own and are not: they would overwrite what the player chose. */
static void take_view(RaceState *race, RaceChase *chase, int32_t kind, int record)
{
    if (chase->car == NULL) return;  /* port guard: the original reads the car unchecked */
    if (kind == 0 && race->port_no_cockpit != 0) {   /* port (dep59 3b): no cockpit (an added car without dash_from): the first outside view, */
        chase->next_kind = 1;                        /* as a replay takes it below, and not kept as the next race's camera */
        kind = 1;
        record = 0;
    }
    if ((kind < 4 || kind == KIND_REPLAY || kind == KIND_REPLAY + 1) && !faces_road(race, chase->car)) {
        kind = KIND_NO_ROAD;
        chase->yaw = node_heading(race, chase->car->node);
    }
    if (race->replay != 0 || race->unknown_513e6c != 0) {
        if (kind == 0) {
            chase->next_kind = 1;
            kind = 1;
        } else if (kind == KIND_REPLAY) {
            chase->next_kind = KIND_REPLAY + 1;
            kind = KIND_REPLAY + 1;
        }
    }
    if (record && race_chase_remembers(race, chase, kind))
        race->port_start_camera = kind + 1;   /* port (last_camera): the player's own live view */
    const int32_t last = chase->kind;
    chase->kind = kind;
    chase->unknown_08 = 0;
    race->view_taken = 1;
    if (kind < 0 || kind >= CHASE_KINDS) return;  /* port guard: the original reads past 004b6bb0 */
    const ChaseKind *row = &race->chase_kinds[kind];
    if (row->camera < 0 || row->camera >= RACE_CAMERAS) return;  /* port guard: past 004b78a8 */
    chase->camera = &race->cameras[row->camera];
    chase->camera2 = &race->cameras[CAMERA2];
    chase->flags = 1;
    chase->unknown_68 = row->unknown_38;
    chase->gliding = row->glide_ticks;
    if (chase->gliding == 0) memcpy(chase->target, row->target, sizeof chase->target);
    if (row->alt_flag != 0 && kind != last && race->camera_hold == 0 &&
        faces_road(race, race->player >= 0 && race->player < RACE_CARS ? race->cars[race->player] : NULL) &&
        (last < 4 || kind == KIND_ALT))
        memcpy(chase->target, row->alt_target, sizeof chase->target);
    memset(chase->turn, 0, sizeof chase->turn);
    chase->port_height_held = 0;   /* port (chase_steady): the new view's eye starts where chase_height puts it */
    race_chase_tick(race, chase);
    if (chase->camera != NULL && chase->camera->view >= 0 && race->select_view != NULL)
        race->select_view(race->view_user, race->chase.camera, chase->camera->view, race->window_size);
}

void race_chase_take(RaceState *race, RaceChase *chase, int32_t kind)
{
    take_view(race, chase, kind, 1);
}

/* What the kind's +0x10 points at; road_yaw is 004046b0's local. */
static int32_t source_yaw(const ChaseKind *row, int32_t road_yaw)
{
    return row->yaw_source == YAW_ROAD ? road_yaw : row->yaw_car->yaw;
}

/* Kinds 0 and 1: the eye rides in the car. */
static void in_car(RaceState *race, RaceChase *chase, ChaseKind *row)
{
    const Car *car = chase->car;
    chase->turn[0] = sub(add(race->camera_pitch, mul(race->camera_tilt >> 8, car->tilt_x >> 8)),
                         car_suspension_wobble(car->suspension_x, car->suspension_x_index));
    chase->turn[2] = sub(mul(race->camera_tilt >> 9, car->tilt_z >> 8),
                         car_suspension_wobble(car->suspension_z, car->suspension_z_index));
    const Car *a = chase->car_angles;
    race_chase_unturn(chase->target, chase->offset, a->pitch, a->roll, a->yaw);
    place_eye(chase);
    if (car->node != race->chase.node) {
        race->chase.flags |= 1;
        race->chase.node = car->node;
    }
    row->yaw_source = YAW_CAR;
    row->yaw_car = car;
    chase->yaw = car->yaw;
    memcpy(chase->target, row->target, sizeof chase->target);
    /* port (look back, with the 360 camera): in the car the view is turned round at once, no spring */
    if (race->port_follow_camera) chase->turn[1] = chase->port_look_back != 0 ? HALF_TURN : 0;   /* (the exe's in-car turn[1] is 0 throughout) */
}

/* The eye jumps to the car when its node is more than 16 nodes off, round
 * the ring too. */
static void keep_near(const RaceState *race, RaceChase *chase, int32_t node)
{
    int32_t off = magnitude(sub(node, chase->node));
    if (off <= NEAR_NODES) return;
    const int32_t ring = (int32_t)((uint32_t)race->segments << 2);
    if (off > ring / 2) off = sub(off, ring);
    if (magnitude(off) <= NEAR_NODES) return;
    chase->node = node;
    chase->eye[0] = chase->car->x, chase->eye[1] = chase->car->y, chase->eye[2] = chase->car->z;
}

/* How far sideways the car is from where the road's middle runs, less half
 * the verges' difference; 0 on a node with slant_a >> 6 set. */
static int32_t sideways(const RaceState *race, const Car *car)
{
    const TriNode n = race_node(race, car->node);
    const int32_t angle = node_heading(race, car->node) >> 8;
    const int32_t s = fx_sin16(angle), c = fx_cos16(angle);
    int32_t off = sub(mul(sub(n.position.z, car->z) >> 8, s >> 8), mul(c >> 8, sub(n.position.x, car->x) >> 8));
    off = sub(off, ((int32_t)n.right_verge * VERGE_UNIT - (int32_t)n.left_verge * VERGE_UNIT) / 2);
    if ((n.slant_a * 1024) >> 16 != 0) off = 0;
    return off;
}

/* The row's mode moves its target or yaw source and starts a glide. */
static void start_glide(const RaceState *race, RaceChase *chase, ChaseKind *row)
{
    const int32_t off = sideways(race, chase->car);
    switch (row->mode) {
    case 1: {
        const int32_t v = add(off >> 1, off);
        row->target[0] = v;
        row->target[0] = neg(v);
        break;
    }
    case 2:
        row->target[0] = neg(off) >> 1;
        break;
    case 3:
        row->yaw_source = YAW_CAR;
        row->yaw_car = chase->car;
        break;
    case 4:
        row->yaw_source = YAW_ROAD;
        break;
    default:
        return;
    }
    race_chase_glide(chase, row->target, row->divide, row->shift);
    chase->gliding = 2;
}

/* The look back's eye height: the same height above the road at the eye's place (`road_eye`) as the flat chase eye (base car at `base_y`, `flat_y` above it, over
 * a road at `road_car`) has. */
int32_t race_chase_look_back_y(int32_t road_eye, int32_t road_car, int32_t base_y, int32_t flat_y)
{
    return add(road_eye, sub(add(base_y, flat_y), road_car));
}

/* The road's slope under the car, blended across its node and the next. The exe halves an uphill slope: its eye is behind the car, and the road behind
 * the car is lower, so the eye keeps most of its height. port: an eye AHEAD of the car (the 360 camera looking back) has the road rising under it, and
 * is lifted by the whole slope: with the half it sat inside the hill. */
int32_t race_chase_slope_lift(int32_t slope_a, int32_t slope_b, int32_t blend, int32_t rest, int32_t along)
{
    int32_t a = slope_a * HEADING_SCALE;
    if (a > HALF_TURN) a -= FULL_TURN;
    int32_t b = slope_b * HEADING_SCALE;
    if (b > HALF_TURN) b -= FULL_TURN;
    int32_t t = add(mul(a >> 8, rest), mul(b >> 8, blend)) >> 2;
    if (t > 0 && along <= 0) t /= 2;
    return mul(fx_sin16(t >> 8) >> 8, along >> 9);
}

static int32_t slope_lift(const RaceState *race, const RaceChase *chase, int32_t blend, int32_t rest, int32_t along)
{
    return race_chase_slope_lift(race_node(race, chase->car->node).slope, race_node(race, add(chase->car->node, 1)).slope, blend, rest, along);
}

/* port (chase_steady): chase_height's lift over the eye the exe would place, `wanted` this tick, as it reaches the eye: an
 * eighth of the way a tick (a quarter of a second), so the slope's change comes through and the car's bounce does not */
int32_t race_chase_steady_lift(RaceChase *chase, int32_t wanted)
{
    if (chase->port_height_held == 0) {
        chase->port_height_held = 1;
        chase->port_height_lift = wanted;
    } else {
        chase->port_height_lift = add(chase->port_height_lift, (int32_t)(((int64_t)wanted - chase->port_height_lift) / STEADY_LIFT_STEPS));
    }
    return chase->port_height_lift;
}

/* The eye is kept between the node's barriers. */
static void inside_barriers(const RaceState *race, RaceChase *chase)
{
    const TriNode n = race_node(race, chase->node);
    const int32_t dx = sub(chase->eye[0], n.position.x), dz = sub(chase->eye[2], n.position.z);
    const int32_t heading = neg(n.orientation * HEADING_SCALE), angle = heading >> 8;
    int32_t across = add(mul(dz >> 8, fx_sin16(angle)), mul(fx_cos16(angle), dx >> 8)) >> 8;
    const int32_t right = (int32_t)n.right_barrier * VERGE_UNIT, left = neg((int32_t)n.left_barrier * VERGE_UNIT);
    if (right < across) across = right;
    else if (left > across) across = left;
    else return;
    /* the original leaves the middle word as it was on the stack; with no
     * pitch or roll it does not reach x or z */
    const int32_t along = sub(mul(dz >> 8, fx_cos16(angle)), mul(fx_sin16(angle), dx >> 8)) >> 8;
    const int32_t local[3] = { across, 0, along };
    int32_t out[3];
    race_chase_unturn(local, out, 0, 0, n.orientation * HEADING_SCALE);
    chase->eye[0] = add(out[0], n.position.x);
    chase->eye[2] = add(out[2], n.position.z);
}

/* The rest of 004046b0: the eye behind the car looks at a point ahead along
 * the road. Returns 1 when the glide ended into the row's next kind. */
static int follow_road(RaceState *race, RaceChase *chase, ChaseKind *row)
{
    const Car *car = chase->car, *a = chase->car_angles;
    row->yaw_source = YAW_CAR;
    row->yaw_car = car;
    const int32_t blend = car->lateral >> 8, node = car->node, rest = sub(BLEND_FULL, blend);
    keep_near(race, chase, node);
    const TriNode ahead = race_node(race, add(node, LOOK_NODES)), behind = race_node(race, sub(node, LOOK_NODES));
    const TriNode ahead2 = race_node(race, add(node, LOOK_NODES + 1)), behind2 = race_node(race, sub(node, LOOK_NODES - 1));
    int32_t dir[3];
    dir[0] = add(mul(blend, sub(ahead2.position.x, behind2.position.x) >> 8),
                 mul(sub(ahead.position.x, behind.position.x) >> 8, rest)) / BLEND_FULL;
    dir[2] = add(mul(sub(ahead.position.z, behind.position.z) >> 8, rest),
                 mul(blend, sub(ahead2.position.z, behind2.position.z) >> 8)) / BLEND_FULL;
    int32_t road_yaw = angle_of(dir[2], dir[0]);
    const int32_t exe_yaw = road_yaw;
    if (race->port_follow_camera) {   /* port: the camera's heading is the car's, not the road's */
        road_yaw = race_follow_yaw(chase, car);
        race_follow_direction(road_yaw, dir);
    }
    dir[1] = 0;
    rm_unit_rounded(dir);
    const int32_t point[3] = { add(car->x, mul(dir[0] >> 8, row->scale) >> 8),
                               add(car->y, mul(dir[1] >> 8, row->scale) >> 8),
                               add(car->z, mul(row->scale, dir[2] >> 8) >> 8) };
    const int32_t aim_yaw = angle_of(sub(point[2], chase->eye[2]), sub(point[0], chase->eye[0]));
    int32_t pitch = neg(angle_of(race_chase_distance(point, chase->eye), sub(point[1], chase->eye[1])));
    if (row->mode != 0) start_glide(race, chase, row);
    if (chase->gliding != 0) {
        for (int i = 0; i < 3; i++) chase->target[i] = add(chase->target[i], chase->step[i]);
        int32_t d = sub(source_yaw(row, road_yaw), chase->yaw);
        while (d > HALF_TURN) d -= FULL_TURN;
        while (d < -HALF_TURN) d += FULL_TURN;
        chase->gliding = sub(chase->gliding, 1);
        chase->yaw = add(chase->yaw, d >> (row->shift & 31));
        if ((magnitude(sub(row->target[2], chase->target[2])) < GLIDE_NEAR && row->divide != 0) ||
            chase->kind == 0 || chase->kind == 1 || chase->target[2] >= row->z_limit || chase->gliding == 0) {
            memcpy(chase->target, row->target, sizeof chase->target);
            chase->yaw = source_yaw(row, road_yaw);
            chase->gliding = 0;
            if (row->next >= 0) {
                const int32_t next = race_chase_start_kind(race, row, row->next);   /* port (last_camera): the intro lands on the last camera used */
                chase->next_kind = next;
                race_chase_take(race, chase, next);
                return 1;
            }
        }
    }
    const int32_t yaw = (row->mode == 3 || row->mode == 4) && !race->port_follow_camera ? chase->yaw : road_yaw;
    if (row->mode == 3) race_chase_unturn(chase->target, chase->offset, a->pitch, a->roll, yaw);
    else if (chase->kind == KIND_NO_ROAD) race_chase_unturn(chase->target, chase->offset, pitch, 0, yaw);
    else race_chase_unturn(chase->target, chase->offset, 0, 0, yaw);
    chase->eye[0] = add(chase->base->x, chase->offset[0]);
    int32_t along = chase->target[2];   /* how far the eye is along the road from the car: behind it, the exe's; the 360 camera may be anywhere round it */
    if (race->port_follow_camera) {
        int32_t road[3];
        race_follow_direction(exe_yaw, road);
        along = (int32_t)(((int64_t)chase->offset[0] * road[0] + (int64_t)chase->offset[2] * road[2]) >> 16);
    }
    int32_t flat_y = chase->offset[1];
    if (race->port_follow_camera && chase->port_look_back == 0 && race->port_chase_height != 0) flat_y = chase->target[1];   /* port (chase_height): the nominal eye height; offset[1] is turned by the car's pitch, low on a climb, high on a descent */
    chase->offset[1] = add(chase->offset[1], slope_lift(race, chase, blend, rest, along));
    if (race->port_follow_camera && (chase->port_look_back != 0 || race->port_chase_height != 0)) {
        /* port (look back, 360 camera; chase_height: every chase eye): the eye keeps the height above the road the flat chase has, measured at the eye's own place: the slope's lift
         * left it low under a climbing road and high over a falling one (the road ahead is not the car's plane) */
        const int32_t at_eye[3] = { chase->eye[0], add(chase->base->y, flat_y), add(chase->base->z, chase->offset[2]) };
        const int32_t at_car[3] = { chase->base->x, chase->base->y, chase->base->z };
        int32_t eye_node = chase->node;
        point_find_node(at_eye, race, &eye_node);
        const int32_t eye_y = race_chase_look_back_y(race_chase_road_height(race, eye_node, at_eye), race_chase_road_height(race, car->node, at_car), chase->base->y, flat_y);
        if (race->port_chase_steady && chase->port_look_back == 0) {
            /* port (chase_steady): the lift over the exe's eye follows the slope, not every bump, and is turned with the car as the
             * exe's offset is, so the eye stays rigid with the car's pitch and roll and the car keeps its place in the picture */
            const int32_t lift[3] = { 0, race_chase_steady_lift(chase, sub(eye_y, add(chase->base->y, chase->offset[1]))), 0 };
            int32_t turned[3];
            race_chase_unturn(lift, turned, row->mode == 3 ? a->pitch : 0, row->mode == 3 ? a->roll : 0, yaw);
            for (int i = 0; i < 3; i++) chase->offset[i] = add(chase->offset[i], turned[i]);
            chase->eye[0] = add(chase->base->x, chase->offset[0]);
        } else {
            chase->port_height_held = 0;
            chase->offset[1] = sub(eye_y, chase->base->y);
        }
    } else {
        chase->port_height_held = 0;
    }
    chase->eye[1] = add(chase->base->y, chase->offset[1]);
    chase->eye[2] = add(chase->base->z, chase->offset[2]);
    const Car *held = race_car_by_handle(race, car->unknown_088);
    if (held != NULL && held->physics == PHYSICS_ROAD) {  /* port guard: no such car is not on the road model */
        const int32_t floor = add(race_chase_road_height(race, chase->node, chase->eye), ROAD_CLEARANCE);
        if (floor < chase->eye[1]) chase->eye[1] = floor;
    }
    chase->flags |= point_find_node(chase->eye, race, &chase->node);
    const int32_t unclamped[2] = { chase->eye[0], chase->eye[2] };
    inside_barriers(race, chase);
    if (race->port_follow_camera) {   /* port: the barrier slides the eye along it instead of dragging it across the car when the camera swings round */
        const int32_t car_xz[2] = { chase->base->x, chase->base->z };   /* the eye is the base car's plus an offset */
        int32_t clamped[2] = { chase->eye[0], chase->eye[2] };
        race_follow_keep_radius(car_xz, unclamped, clamped);
        chase->eye[0] = clamped[0], chase->eye[2] = clamped[1];
    }
    int32_t turn_yaw = aim_yaw;
    if (!race->port_follow_camera &&
        (row->mode == 3 || row->mode == 4 || chase->kind == KIND_REPLAY || chase->kind == KIND_NO_ROAD)) {
        turn_yaw = chase->yaw;
    }
    /* port (chase_steady): the chase rows keep the follow yaw as their heading, as the exe's keep theirs (the eye's own yaw), so the
     * camera turns with the eye it is set from; aimed at a point ahead it swung with every roll that moves the eye sideways */
    if (race->port_follow_camera && race->port_chase_steady && row->mode == 3) turn_yaw = road_yaw;
    /* the chase rows (mode 3) tilt with the car by a quarter more than it pitches, with or without the follow camera:
     * its look-at point at the car's height gave a different tilt on the crests and the dips (the camera sat lower) */
    if (row->mode == 3) pitch = mul(a->pitch, 5) / 4;
    chase->turn[1] = sub(turn_yaw, a->yaw);
    chase->turn[0] = sub(pitch, a->pitch);
    if (row->mode != 3) chase->turn[2] = neg(a->roll);
    return 0;
}

void race_chase_tick(RaceState *race, RaceChase *chase)
{
    if (chase->kind < 0 || chase->kind >= CHASE_KINDS || chase->car == NULL || chase->base == NULL ||
        chase->car_angles == NULL)
        return;  /* port guard: the original reads past 004b6bb0 or through NULL */
    ChaseKind *row = &race->chase_kinds[chase->kind];
    Car *car = chase->car;
    row->yaw_source = YAW_CAR;
    row->yaw_car = car;
    const Car *viewed = race->player >= 0 && race->player < RACE_CARS ? race->cars[race->player] : NULL;
    if (chase->kind == KIND_PASSED) {
        if (!race_chase_ahead_of_other(race, -10, 12) || !faces_road(race, race->cars[1])) {
            race_chase_follow(race, chase, (Car *)viewed, KIND_NO_ROAD);
            return;
        }
    } else if (chase->kind == KIND_PASSED_COP) {
        if (!race_chase_ahead_of_police(race, -1, 12) || !faces_road(race, race->cars[police_slot_near(race)])) {
            race_chase_follow(race, chase, (Car *)viewed, KIND_NO_ROAD);
            return;
        }
    }
    if (chase->kind == 0 || chase->kind == 1) {
        in_car(race, chase, row);
    } else if (chase->kind == KIND_STILL) {
        memcpy(chase->target, row->target, sizeof chase->target);
        memcpy(chase->offset, chase->target, sizeof chase->offset);
        place_eye(chase);
        chase->flags |= point_find_node(chase->eye, race, &chase->node);
    } else if (follow_road(race, chase, row)) {
        return;
    }
    const Car *a = chase->car_angles;
    chase->aim[0] = (int32_t)((uint32_t)add(a->pitch, chase->turn[0]) & AIM_MASK);
    chase->aim[2] = (int32_t)((uint32_t)add(a->roll, chase->turn[2]) & AIM_MASK);
    chase->aim[1] = (int32_t)((uint32_t)add(a->yaw, chase->turn[1]) & AIM_MASK);
    memcpy(chase->position, chase->eye, sizeof chase->position);
    memcpy(chase->angles, chase->aim, sizeof chase->angles);
    if (chase->kind > 1) chase->angles[2] = add(chase->angles[2], race->camera_roll_add);
}

enum { ROAD_NODE_BYTES = 36, ROAD_HEADING_AT = 0x16, HEADING_SHIFT = 10, FIRST_LAYOUT = 0, FRONT = 0 };

void race_chase_start_view(const RaceChaseStartOps *ops, RaceChase *chase, const uint8_t *nodes, int32_t mask)
{
    int32_t word;
    memcpy(&word, nodes + (size_t)(uint32_t)(chase->node & mask) * ROAD_NODE_BYTES + ROAD_HEADING_AT, sizeof word);
    chase->yaw = (int32_t)((uint32_t)(word >> 16) << HEADING_SHIFT);
    ops->views(ops->ctx);
    ops->layout(ops->ctx, chase->camera, FIRST_LAYOUT);
    ops->view(ops->ctx, FRONT);
}
