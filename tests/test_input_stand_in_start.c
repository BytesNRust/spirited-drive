/* input_stand_in_start (00410250): what a race's start does with the players stood in before it. Its link test says who is out: a guest the host gave up in an
 * earlier segment stays stood in (the block keeps it with its finish, the others get that block), and a guest whose link is up races again, also one that stood
 * itself in. */
#include "game/race/input_queue.h"
#include "game/race/race_state.h"

#include <stdio.h>
#include <string.h>

enum { HUMANS = 3, RACERS = 8, GAVE_UP = 999999 };

static int failures;

static void expect(const char *what, int ok)
{
    if (!ok) fprintf(stderr, "FAIL: %s\n", what), failures++;
}

typedef struct {
    int sends;
    int16_t sent[9];
} Sent;

static void send(void *ctx, int32_t to, const int16_t *words, int32_t size)
{
    Sent *s = ctx;
    (void)to;
    s->sends++;
    if (size == 0x12) memcpy(s->sent, words, sizeof s->sent);
}

typedef struct {
    const int16_t *lost;
    Sent *sent;
} World;

static void send_to(void *ctx, int32_t to, const int16_t *words, int32_t size) { send(((World *)ctx)->sent, to, words, size); }
/* the port's link test (drive_run.c run_linked): a guest the host gave up is down, the others are up whatever their stand-in word says */
static int32_t linked_in(void *ctx, int32_t player) { return !((World *)ctx)->lost[player]; }

static void start(int16_t *block, PlayerRecord *records, const int16_t *lost, Sent *sent)
{
    World world = { lost, sent };
    const InputStandInStartWords w = { 1, 1, RACERS, HUMANS };   /* the host, a link game */
    const InputStandInStartOps ops = { &world, send_to, linked_in };
    input_stand_in_start(block, records, &w, &ops);
}

static void lost_guest_stays_out(void)
{
    int16_t block[9] = { 0 };
    const int16_t lost[RACE_PLAYERS] = { 0, 1, 0 };   /* the guest in slot 1 was given up in the segment before */
    PlayerRecord records[RACE_PLAYERS];
    memset(records, 0, sizeof records);
    block[1 + 1] = 1;
    records[1].finish = GAVE_UP;
    Sent sent = { 0, { 0 } };
    start(block, records, lost, &sent);
    expect("lost: the guest given up stays stood in", block[1 + 1] == 1);
    expect("lost: and finished (gave up)", records[1].finish == GAVE_UP);
    expect("lost: the guest that is there races", block[1 + 2] == 0 && records[2].finish == 0);
    expect("lost: the others are sent the block with the lost one in it", sent.sends == 1 && sent.sent[1 + 1] == 1 && sent.sent[1 + 2] == 0);
}

/* a guest whose link is up that stood itself in (Shift+Keypad 1, or reversing behind the start line) is in the next segment again */
static void self_stood_in_guest_returns(void)
{
    int16_t block[9] = { 0 };
    const int16_t lost[RACE_PLAYERS] = { 0 };
    PlayerRecord records[RACE_PLAYERS];
    memset(records, 0, sizeof records);
    block[1 + 2] = 1;   /* the guest in slot 2 stood itself in during the segment before */
    records[2].finish = GAVE_UP;
    Sent sent = { 0, { 0 } };
    start(block, records, lost, &sent);
    expect("self: the guest that stood itself in is back", block[1 + 2] == 0 && records[2].finish == 0);
    expect("self: the others are told", sent.sends == 1 && sent.sent[1 + 2] == 0);
}

int main(void)
{
    lost_guest_stays_out();
    self_stood_in_guest_returns();
    if (failures == 0) puts("input_stand_in_start: ok");
    return failures != 0;
}
