/* A car of a CFM drawn the way the race draws it, for the Studio's 3D view (dep59 car editor, step 2): the high bank's mesh and shapes opened,
 * its sections (inside, surface, outside, convex) kept, the wheels at rest, and a render into an 8-bit surface through the classic rasterizer
 * (object3d, quad, flat), turned and placed by an Orbit. The pixels are palette indices; car_scene_rgba turns them into colours with the
 * bank's own palette. No game code: this is core. */
#ifndef TNFS_CAR_SCENE_H
#define TNFS_CAR_SCENE_H

#include "formats/chunk.h"
#include "formats/fsh.h"
#include "formats/mesh.h"
#include "raster/object3d.h"
#include "raster/orbit.h"
#include "raster/shine_draw.h"

#include <stddef.h>
#include <stdint.h>

enum {
    CAR_SCENE_SECTIONS = 4, CAR_SCENE_CLEAR = 0xFF,
    CAR_SCENE_NEAR_Z = 30   /* close to the eye, a polygon with a corner this near or nearer is left out (the race's rule); the orbit's dist_min keeps the car beyond it */
};

typedef struct {
    Chunk file;
    Mesh mesh;
    Mesh own;   /* the CFM's, kept for car_scene_mesh(NULL) */
    Fsh bank;
    int has_bank;
    Object3D obj;
    Object3DList sections[CAR_SCENE_SECTIONS];   /* inside, surface, outside, convex: the order the race draws them */
    uint8_t palette[768];                        /* the bank's '!PAL', as 8-bit RGB */
    uint8_t quad[256 * 4];                       /* the same as the colour matcher reads it: B, G, R, 0 */
    uint8_t enabled[256];
    int32_t radius;                              /* the farthest vertex of the body from the model's origin */
    const EnvShine *shine;                       /* the body shine's tables and image (car_scene_shine), NULL: none */
} CarScene;

/* Opens the CFM `cfm` (kept: it must outlive the scene). 0 when it is not a car (nothing is left open). */
int car_scene_open(CarScene *s, const uint8_t *cfm, size_t size);
/* The wheels as the race frame `frame` has them (game/race/car_wheels.c): 0 still (tire1), 1 and 2 the slow pair (tire2, tire3: the race swaps them each call),
 * 3 the fast blur (tire4); both axles' tyre refs (frntires, rertires) are bound to that frame's texture. 1 when bound; 0 for a frame the race has not or a car
 * with no tyre refs, and nothing changes. */
int car_scene_wheels(CarScene *s, int frame);
/* The scene draws `mesh` over the same pictures (the car with drawn lids), NULL: the CFM's own again. `mesh` and its bytes must outlive the scene. 0 and the scene as it
 * was when it cannot be made. The wheels are at rest after it. */
int car_scene_mesh(CarScene *s, const Mesh *mesh);
/* The polygon the car shows at (x, y) of the last render: the nearest of the mesh's first `limit` ones that face the eye, -1 none. */
int car_scene_pick(const CarScene *s, int x, int y, uint32_t limit);
void car_scene_close(CarScene *s);

/* The car as `o` sees it into `pixels`, w x h bytes, which the caller has cleared (CAR_SCENE_CLEAR is what car_scene_rgba leaves transparent). Any shape: the
 * pixels are square and the scale is that of a square picture of the smaller side, in the middle; a wider or taller one shows more around it. */
void car_scene_render(CarScene *s, const Orbit *o, uint8_t *pixels, int w, int h);

/* Where a point of the car's model (16.16 metres: x right, y up, z forward) is on that w x h picture. 0 when it is too close to the eye. */
int car_scene_project(const Orbit *o, int w, int h, const int32_t model[3], int32_t screen[2]);

/* The same picture with the textures of the slots `layer` names (s->obj.texture_count of them, NULL for a slot kept) in place of the car's own, and every flat
 * polygon and line drawn in `flat`: a second plane of the same pixels, as the editor's night view takes the lamp texels from (a layer of their kinds). */
void car_scene_render_layer(CarScene *s, const Orbit *o, uint8_t *pixels, int w, int h, const FshEntry *const *layer, uint8_t flat);

/* The body shine as the race draws it (raster/shine_pass.h: the envmap pass over each textured polygon whose texture shine_class.h knows), with the
 * tables and image of `env` (kept by pointer; NULL turns it off). The car's up is the world's: the sky of the sphere map stays above the car however
 * the orbit turns it. 0 when the normals cannot be kept (the shine is then off). */
int car_scene_shine(CarScene *s, const EnvShine *env);

/* `n` indices as RGBA; the clear index is transparent */
void car_scene_rgba(const CarScene *s, const uint8_t *pixels, size_t n, uint8_t *rgba);

#endif
