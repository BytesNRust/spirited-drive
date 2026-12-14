/* port (live view): the shared frame block and the named memory it lives in */
#include "live/live_frame.h"
#include "live/live_shm.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

enum { W = 8, H = 4, BYTES = W * H * 3 };

static void draw(void *block, int value)
{
    uint8_t *const p = live_frame_begin(block, W, H);
    CHECK(p != NULL);
    if (p != NULL) memset(p, value, BYTES);
}

static void frames_of(void *writer, const void *reader)
{
    uint8_t got[BYTES];
    uint32_t seen = 0;
    int w = 0, h = 0;
    live_frame_init(writer);
    CHECK_EQ_INT(live_frame_read(reader, &seen, got, sizeof got, &w, &h), 0);
    draw(writer, 1);
    CHECK_EQ_INT(live_frame_read(reader, &seen, got, sizeof got, &w, &h), 0);   /* not published */
    live_frame_publish(writer);
    CHECK_EQ_INT(live_frame_read(reader, &seen, got, sizeof got, &w, &h), 1);
    CHECK_EQ_INT(w, W);
    CHECK_EQ_INT(h, H);
    CHECK_EQ_INT(got[0], 1);
    CHECK_EQ_INT(got[BYTES - 1], 1);
    CHECK_EQ_INT(live_frame_read(reader, &seen, got, sizeof got, &w, &h), 0);   /* seen already */
    draw(writer, 2);
    memset(got, 0, sizeof got);
    seen = 0;   /* a reader late to the first frame still has it whole while the second is drawn */
    CHECK_EQ_INT(live_frame_read(reader, &seen, got, sizeof got, &w, &h), 1);
    CHECK_EQ_INT(got[BYTES - 1], 1);
    live_frame_publish(writer);
    CHECK_EQ_INT(live_frame_read(reader, &seen, got, sizeof got - 1, &w, &h), 0);   /* no room */
    CHECK_EQ_INT(live_frame_read(reader, &seen, got, sizeof got, &w, &h), 1);
    CHECK_EQ_INT(got[0], 2);
    CHECK(live_frame_begin(writer, 0, H) == NULL);
    CHECK(live_frame_begin(writer, LIVE_FRAME_W + 1, H) == NULL);
    CHECK(live_frame_begin(writer, W, LIVE_FRAME_H + 1) == NULL);
}

int main(void)
{
    char name[32];
    snprintf(name, sizeof name, "tnfs-test-%d", (int)getpid());
    LiveShm studio = { 0 }, game = { 0 }, other = { 0 };
    CHECK(live_frame_bytes() > (size_t)2 * LIVE_FRAME_W * LIVE_FRAME_H * 3);
    CHECK(!live_shm_open(&game, name, live_frame_bytes()));
    CHECK(live_shm_create(&studio, name, live_frame_bytes()));
    CHECK(!live_shm_create(&other, name, live_frame_bytes()));
    CHECK(live_shm_open(&game, name, live_frame_bytes()));
    if (studio.data != NULL && game.data != NULL) {
        CHECK(studio.data != game.data);
        frames_of(game.data, studio.data);
    }
    live_shm_close(&game);
    live_shm_close(&studio);
    CHECK(studio.data == NULL);
    CHECK(!live_shm_open(&game, name, live_frame_bytes()));
    return TEST_REPORT();
}
