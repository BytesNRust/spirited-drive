/* The internet host's port (game/frontend/host_port.c): 9496 until the player types another, kept between runs in the player's folder,
 * written only when it changes; the field takes digits only, and a port it cannot use leaves the one before. */
#include "game/frontend/host_port.h"

#include "game/platform/platform.h"
#include "tests/test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* two in-memory user files (the LAN's port, the internet's) in place of the platform's storage */
typedef struct {
    char name[64];
    uint8_t bytes[256];
    size_t size;
    int present;
} File;
static File files[2];
static int writes, fail_writes;
static char file_name[64];   /* the last one written */

static File *named(const char *name, int make)
{
    for (int i = 0; i < 2; i++)
        if (files[i].present && strcmp(files[i].name, name) == 0) return &files[i];
    if (!make) return NULL;
    for (int i = 0; i < 2; i++)
        if (!files[i].present) return snprintf(files[i].name, sizeof files[i].name, "%s", name), &files[i];
    return NULL;
}

uint8_t *platform_read_user_file(const char *name, size_t *size)
{
    const File *const f = named(name, 0);
    if (f == NULL) return NULL;
    uint8_t *copy = malloc(f->size + 1);
    memcpy(copy, f->bytes, f->size);
    *size = f->size;
    return copy;
}

bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    File *const f = fail_writes || size > sizeof files[0].bytes ? NULL : named(name, 1);
    if (f == NULL) return false;
    snprintf(file_name, sizeof file_name, "%s", name);
    memcpy(f->bytes, data, size);
    f->size = size, f->present = 1, writes++;
    return true;
}

void platform_free_file(uint8_t *data) { free(data); }

static void put_in(const char *name, const char *text)
{
    File *const f = named(name, 1);
    f->size = strlen(text), f->present = 1;
    memcpy(f->bytes, text, f->size);
}

static void put(const char *text) { put_in(HOST_PORT_FILE, text); }

static void reset(void)
{
    memset(files, 0, sizeof files);
    writes = 0, fail_writes = 0, file_name[0] = 0;
}

static void test_parse(void)
{
    CHECK_EQ_INT(host_port_parse("9496", 4), 9496);
    CHECK_EQ_INT(host_port_parse("1024", 4), 1024);
    CHECK_EQ_INT(host_port_parse("65535", 5), 65535);
    CHECK_EQ_INT(host_port_parse("9496\n", 5), 9496);   /* the file's line end */
    CHECK_EQ_INT(host_port_parse("1023", 4), 0);   /* the system's ports */
    CHECK_EQ_INT(host_port_parse("65536", 5), 0);
    CHECK_EQ_INT(host_port_parse("", 0), 0);
    CHECK_EQ_INT(host_port_parse("94a6", 4), 0);
    CHECK_EQ_INT(host_port_parse("-9496", 5), 0);
    CHECK_EQ_INT(host_port_parse("000009496", 9), 0);   /* more digits than a port has */
}

static void test_default_without_a_file(void)
{
    reset();
    CHECK_EQ_INT(host_port_saved(1), HOST_PORT_INTERNET);
    CHECK_EQ_INT(HOST_PORT_INTERNET, 9496);
}

static void test_saved_round_trip(void)
{
    reset();
    CHECK_EQ_INT(host_port_save(1, 20000), 1);
    CHECK_EQ_INT(writes, 1);
    CHECK_EQ_INT(host_port_saved(1), 20000);
    CHECK(strcmp(file_name, HOST_PORT_FILE) == 0);
    CHECK_EQ_INT(host_port_save(1, 20000), 1);   /* unchanged: not written again */
    CHECK_EQ_INT(writes, 1);
    CHECK_EQ_INT(host_port_save(1, 9496), 1);   /* back to the default: written, so the next run has it too */
    CHECK_EQ_INT(writes, 2);
    CHECK_EQ_INT(host_port_saved(1), 9496);
}

static void test_default_not_written_without_a_change(void)
{
    reset();
    CHECK_EQ_INT(host_port_save(1, HOST_PORT_INTERNET), 1);   /* no file and the default: nothing changed */
    CHECK_EQ_INT(writes, 0);
}

static void test_bad_file_is_the_default(void)
{
    reset();
    put("80\n");
    CHECK_EQ_INT(host_port_saved(1), HOST_PORT_INTERNET);
    put("hello");
    CHECK_EQ_INT(host_port_saved(1), HOST_PORT_INTERNET);
    put("30000\r\n");   /* edited by hand on Windows */
    CHECK_EQ_INT(host_port_saved(1), 30000);
}

static void test_bad_port_not_saved(void)
{
    reset();
    CHECK_EQ_INT(host_port_save(1, 80), 0);
    CHECK_EQ_INT(host_port_save(1, 70000), 0);
    CHECK_EQ_INT(writes, 0);
}

static void test_write_fails(void)
{
    reset();
    fail_writes = 1;
    CHECK_EQ_INT(host_port_save(1, 20000), 0);
    CHECK_EQ_INT(host_port_saved(1), HOST_PORT_INTERNET);
}

static void test_lan_port_kept_apart(void)
{
    reset();
    CHECK_EQ_INT(host_port_saved(0), HOST_PORT_LAN);
    CHECK_EQ_INT(HOST_PORT_LAN, 9495);
    CHECK_EQ_INT(host_port_save(0, HOST_PORT_LAN), 1);   /* the default, no file: nothing written */
    CHECK_EQ_INT(writes, 0);
    CHECK_EQ_INT(host_port_save(0, 20001), 1);
    CHECK(strcmp(file_name, HOST_PORT_LAN_FILE) == 0);
    CHECK_EQ_INT(host_port_saved(0), 20001);
    CHECK_EQ_INT(host_port_saved(1), HOST_PORT_INTERNET);   /* each type its own */
    CHECK_EQ_INT(host_port_save(1, 30001), 1);
    CHECK_EQ_INT(host_port_saved(0), 20001);
    CHECK_EQ_INT(host_port_saved(1), 30001);
    put_in(HOST_PORT_LAN_FILE, "80\n");
    CHECK_EQ_INT(host_port_saved(0), HOST_PORT_LAN);   /* below 1024: the default */
}

int main(void)
{
    test_parse();
    test_default_without_a_file();
    test_saved_round_trip();
    test_default_not_written_without_a_change();
    test_bad_file_is_the_default();
    test_bad_port_not_saved();
    test_lan_port_kept_apart();
    test_write_fails();
    return TEST_REPORT();
}
