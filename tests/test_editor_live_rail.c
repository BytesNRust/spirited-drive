// The Live view's rail (app_live_rail): Shift and the wheel move along the road's middle, a node a notch.
#include "app.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

/* a whole track's view running on a road of `nodes` nodes, standing at `node` */
static void whole(App *a, int nodes, int node)
{
    memset(a, 0, sizeof *a);
    a->kind = APP_KIND_KIT;
    a->live.state = LIVE_VIEW_RUNNING;
    a->live.client.nodes = nodes;
    a->live_along = node;
}

static void stage(App *a)
{
    whole(a, 10, 4);
    app_live_rail(a, 1.0f);
    CHECK_EQ_INT(a->live_along, 5);   /* up: forward */
    app_live_rail(a, -2.0f);
    CHECK_EQ_INT(a->live_along, 3);
    app_live_rail(a, 20.0f);
    CHECK_EQ_INT(a->live_along, 9);   /* a stage stops at its ends */
    app_live_rail(a, -20.0f);
    CHECK_EQ_INT(a->live_along, 0);
}

static void trackpad(App *a)
{
    whole(a, 10, 4);
    for (int i = 0; i < 3; ++i) app_live_rail(a, 0.3f);
    CHECK_EQ_INT(a->live_along, 4);
    app_live_rail(a, 0.3f);
    CHECK_EQ_INT(a->live_along, 5);
}

static void from_the_free_camera(App *a)
{
    whole(a, 10, 4);
    a->live_free = 1;
    a->live_node = 4;
    a->live_across = 3.0f, a->live_turn = 90.0f;
    app_live_rail(a, 1.0f);
    CHECK_EQ_INT(a->live_free, 0);
    CHECK_EQ_INT(a->live_node, -1);   /* the chase is sent again */
    CHECK_EQ_INT(a->live_along, 5);
    CHECK(a->live_across == 0.0f && a->live_turn == 0.0f);

    whole(a, 10, 4);   /* part of a notch leaves the camera where it is */
    a->live_free = 1;
    app_live_rail(a, 0.25f);
    CHECK_EQ_INT(a->live_free, 1);
}

static void not_running(App *a)
{
    whole(a, 10, 4);
    a->live.state = LIVE_VIEW_OFF;
    app_live_rail(a, 1.0f);
    CHECK_EQ_INT(a->live_along, 4);
}

static void circuit_retouch(App *a)
{
    whole(a, 10, 9);
    a->kind = APP_KIND_LIGHT;
    a->light.open = 1;
    snprintf(a->original_dir, sizeof a->original_dir, "tr1");
    a->light.session.has_file = 1;
    a->light.session.nodes = 10;
    a->light.node = 9;
    snprintf(a->light.session.track, sizeof a->light.session.track, "TR1");
    app_live_rail(a, 1.0f);
    CHECK_EQ_INT(a->light.node, 0);   /* a circuit goes round */
    CHECK_EQ_INT(a->live_along, 0);
    app_live_rail(a, -1.0f);
    CHECK_EQ_INT(a->light.node, 9);

    snprintf(a->light.session.track, sizeof a->light.session.track, "AL1");
    app_live_rail(a, 1.0f);
    CHECK_EQ_INT(a->light.node, 9);
}

static void drawn_track(App *a, int closed)
{
    memset(a, 0, sizeof *a);
    a->kind = APP_KIND_TRACK;
    a->live.state = LIVE_VIEW_RUNNING;
    a->road_made = 1;
    a->node_count = 10;
    a->nodes = calloc(10, sizeof *a->nodes);
    a->trace.closed = closed;
    a->node = 9;
    app_live_rail(a, 1.0f);
    CHECK_EQ_INT(a->node, closed ? 0 : 9);
    app_live_rail(a, -1.0f);
    CHECK_EQ_INT(a->node, closed ? 9 : 8);
    free(a->nodes);
}

int main(void)
{
    App *const a = malloc(sizeof *a);
    stage(a);
    trackpad(a);
    from_the_free_camera(a);
    not_running(a);
    circuit_retouch(a);
    drawn_track(a, 0);
    drawn_track(a, 1);
    free(a);
    return TEST_REPORT();
}
