/* The one address the player joins by, kept between runs (game/frontend/net_address_saved.c): what is read back is always a good address,
 * whatever the file holds, and saving an empty line forgets it. */
#include "game/frontend/net_address_saved.h"

#include "game/platform/platform.h"
#include "tests/test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* one in-memory user file in place of the platform's storage */
static char file_name[64];
static uint8_t file_bytes[1024];
static size_t file_size;
static int file_present, writes, fail_writes;

uint8_t *platform_read_user_file(const char *name, size_t *size)
{
    if (!file_present || strcmp(name, file_name) != 0) return NULL;
    uint8_t *copy = malloc(file_size + 1);
    memcpy(copy, file_bytes, file_size);
    *size = file_size;
    return copy;
}

bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    if (fail_writes || size > sizeof file_bytes) return false;
    snprintf(file_name, sizeof file_name, "%s", name);
    memcpy(file_bytes, data, size);
    file_size = size, file_present = 1, writes++;
    return true;
}

void platform_free_file(uint8_t *data) { free(data); }

static void put(const char *text)
{
    snprintf(file_name, sizeof file_name, "%s", NET_ADDRESS_FILE);
    file_size = strlen(text), file_present = 1;
    memcpy(file_bytes, text, file_size);
}

static void reset(void)
{
    file_present = 0, file_size = 0, writes = 0, fail_writes = 0, file_name[0] = 0;
}

static void test_none_at_first(void)
{
    char out[NET_ADDRESS_TEXT] = "junk";
    reset();
    CHECK_EQ_INT(net_address_saved_get(out), 0);
    CHECK_EQ_INT(out[0], 0);
}

static void test_round_trip(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    CHECK_EQ_INT(net_address_saved_set("  203.0.113.7  \n"), 1);   /* saved as the canonical line, with the game's port */
    CHECK_EQ_INT(net_address_saved_get(out), 1);
    CHECK(strcmp(out, "203.0.113.7:15000") == 0);
    CHECK_EQ_INT(net_address_saved_set("10.0.0.5:4000"), 1);      /* a second one replaces the first: there is one */
    CHECK_EQ_INT(net_address_saved_get(out), 1);
    CHECK(strcmp(out, "10.0.0.5:4000") == 0);
}

static void test_bad_text_keeps_the_saved_one(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    CHECK_EQ_INT(net_address_saved_set("10.0.0.5:4000"), 1);
    const int before = writes;
    CHECK_EQ_INT(net_address_saved_set("example.com"), 0);
    CHECK_EQ_INT(net_address_saved_set("1.2.3"), 0);
    CHECK_EQ_INT(writes, before);
    CHECK_EQ_INT(net_address_saved_get(out), 1);
    CHECK(strcmp(out, "10.0.0.5:4000") == 0);
}

static void test_forget(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    CHECK_EQ_INT(net_address_saved_set("10.0.0.5:4000"), 1);
    CHECK_EQ_INT(net_address_saved_set(""), 1);        /* an empty line forgets it */
    CHECK_EQ_INT(net_address_saved_get(out), 0);
    CHECK_EQ_INT(net_address_saved_set("10.0.0.5"), 1);
    CHECK_EQ_INT(net_address_saved_set("   \n"), 1);   /* so does a blank one */
    CHECK_EQ_INT(net_address_saved_get(out), 0);
}

static void test_file_by_hand(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    put("203.0.113.7:15001\r\n");                       /* a line end of either kind */
    CHECK_EQ_INT(net_address_saved_get(out), 1);
    CHECK(strcmp(out, "203.0.113.7:15001") == 0);
    put("# my host\n203.0.113.7\n");                    /* only the file's one line is the address: a comment is garbage */
    CHECK_EQ_INT(net_address_saved_get(out), 0);
    put("example.com:15000\n");
    CHECK_EQ_INT(net_address_saved_get(out), 0);
    CHECK_EQ_INT(out[0], 0);
    put("0.0.0.0:1\n");
    CHECK_EQ_INT(net_address_saved_get(out), 0);
    put("");
    CHECK_EQ_INT(net_address_saved_get(out), 0);
    char big[900];
    memset(big, '9', sizeof big - 1), big[sizeof big - 1] = 0;
    put(big);
    CHECK_EQ_INT(net_address_saved_get(out), 0);        /* a file far past any address is not read whole into the line */
}

static void test_write_fails(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    CHECK_EQ_INT(net_address_saved_set("10.0.0.5:4000"), 1);
    fail_writes = 1;
    CHECK_EQ_INT(net_address_saved_set("10.0.0.6:4000"), 0);   /* said so: the box can tell the player */
    fail_writes = 0;
    CHECK_EQ_INT(net_address_saved_get(out), 1);
    CHECK(strcmp(out, "10.0.0.5:4000") == 0);
}

static void test_a_key_is_never_kept(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    CHECK_EQ_INT(net_address_saved_set("203.0.113.7:15000"), 1);
    const int before = writes;
    CHECK_EQ_INT(net_address_saved_set("10.0.0.5:4000#K7QM-2FXD-9RTA-HC4P"), 1);   /* used for this run, not written: the one kept stays */
    CHECK_EQ_INT(writes, before);
    CHECK_EQ_INT(net_address_saved_get(out), 1);
    CHECK(strcmp(out, "203.0.113.7:15000") == 0);
    reset();
    put("10.0.0.5:4000#K7QM-2FXD-9RTA-HC4P\n");   /* a file edited by hand with a key in it is not used */
    CHECK_EQ_INT(net_address_saved_get(out), 0);
    CHECK_EQ_INT(out[0], 0);
}

int main(void)
{
    test_a_key_is_never_kept();
    test_none_at_first();
    test_round_trip();
    test_bad_text_keeps_the_saved_one();
    test_forget();
    test_file_by_hand();
    test_write_fails();
    return TEST_REPORT();
}
