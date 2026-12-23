/* A wheel's fine steering in a link race (input_queue.h): each machine's value goes with its word to the host, the host's round carries every
 * human's, and the machines take the same value for the same word. With no wheel the messages are the exe's, byte for byte in size. */
#include "tests/test.h"

#include "game/race/input_queue.h"

#include <string.h>

enum { HUMANS = 3 };

typedef struct {
    InputQueue queues[RACE_PLAYERS];
    InputWords w;
    uint8_t sent[64];
    int32_t size;
    uint16_t fine;    /* this machine's wheel, coded (0 none) */
    uint16_t word;
} Machine;

static void machine_start(Machine *m, int player, int host)
{
    memset(m, 0, sizeof *m);
    m->w = (InputWords){ 1, 0, host, player, 0, 0 };
    for (int i = 0; i < HUMANS; i++) m->queues[i].active = 1;
}

static uint32_t read_word(void *ctx) { return ((Machine *)ctx)->word; }
static uint16_t read_fine(void *ctx) { return ((Machine *)ctx)->fine; }
static void send(void *ctx, int32_t to, const int16_t *words, int32_t size)
{
    Machine *m = ctx;
    (void)to;
    m->size = size;
    for (int i = 0; i < size / 2; i++) m->sent[2 * i] = (uint8_t)words[i], m->sent[2 * i + 1] = (uint8_t)((uint16_t)words[i] >> 8);
}
static void put(void *ctx, int32_t player, int32_t word) { Machine *m = ctx; input_put(&m->queues[player], (int16_t)word, &m->w); }
static void put_fine(void *ctx, int32_t player, uint16_t code) { input_fine_put(&((Machine *)ctx)->queues[player], code); }
static void no_store(void *ctx) { (void)ctx; }
static void no_lock(void *ctx, uint32_t lock) { (void)ctx, (void)lock; }
static int16_t first_guest(void *ctx, uint32_t link) { (void)ctx, (void)link; return 1; }

static void poll(Machine *m)
{
    const InputPollOps ops = { m, read_word, send, put, no_store, read_fine, put_fine };
    InputPollWords pw = { 0, 1, m->w.player, m->w.w4fbb0c, 0, 0 };
    input_poll(&ops, &pw);
}

static void receive(Machine *to, const Machine *from)
{
    const InputMessageOps ops = { to, no_lock, no_lock, first_guest };
    InputMessageWords m = { 0, to->w, 0, 0, 0, HUMANS, from->size };
    input_on_message(&ops, to->queues, &m, 7, from->sent);
}

static void store(Machine *host, int32_t *clock)
{
    const InputSendOps ops = { host, send };
    const int16_t stand_in[HUMANS] = { 0, 0, 0 };
    input_store(host->queues, clock, HUMANS, stand_in, &ops);
}

/* a guest's wheel and the host's, through the host, arrive on both machines in the same slot */
static void test_both_machines_take_the_same(void)
{
    Machine host, guest;
    machine_start(&host, 0, 1), machine_start(&guest, 1, 0);
    int32_t clock = 0;
    guest.word = 0x0123, guest.fine = 40000;
    poll(&guest);
    CHECK_EQ_INT(guest.size, 6);
    host.word = 0x0456, host.fine = 100;
    poll(&host);
    receive(&host, &guest);
    store(&host, &clock);
    CHECK_EQ_INT(host.size, 34);
    receive(&guest, &host);
    for (int i = 0; i < HUMANS; i++) CHECK_EQ_INT(guest.queues[i].fine[0], host.queues[i].fine[0]);
    CHECK_EQ_INT(guest.queues[0].fine[0], 100);
    CHECK_EQ_INT(guest.queues[1].fine[0], 40000);
    CHECK_EQ_INT(guest.queues[2].fine[0], 0);
}

/* a word that does not come in is repeated, its wheel with it; with no wheel anywhere the messages keep their sizes */
static void test_repeat_and_no_wheel(void)
{
    Machine host, guest;
    machine_start(&host, 0, 1), machine_start(&guest, 1, 0);
    int32_t clock = 0;
    guest.fine = 40000;
    poll(&guest), receive(&host, &guest);
    store(&host, &clock);
    store(&host, &clock);   /* nothing new from anyone */
    CHECK_EQ_INT(host.queues[1].fine[1], 40000);

    machine_start(&host, 0, 1), machine_start(&guest, 1, 0);
    clock = 0;
    poll(&guest);
    CHECK_EQ_INT(guest.size, 4);
    receive(&host, &guest), poll(&host);
    store(&host, &clock);
    CHECK_EQ_INT(host.size, 18);
}

/* a player stood in or given up steers by the word alone */
static void test_stand_in_has_none(void)
{
    Machine host;
    machine_start(&host, 0, 1);
    int32_t clock = 0;
    host.queues[1].fine[63] = 40000;   /* the slot before the first */
    const InputSendOps ops = { &host, send };
    const int16_t stand_in[HUMANS] = { 0, 1, 0 };
    host.queues[2].gave_up = 1, host.queues[2].fine[0] = 500;
    input_store(host.queues, &clock, HUMANS, stand_in, &ops);
    CHECK_EQ_INT(host.queues[1].fine[0], 0);
    CHECK_EQ_INT(host.queues[2].fine[0], 0);
}

int main(void)
{
    test_both_machines_take_the_same();
    test_repeat_and_no_wheel();
    test_stand_in_has_none();
    return TEST_REPORT_GATE("net_fine");
}
