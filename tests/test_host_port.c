/* The internet host's port (game/frontend/host_port.c): 9496 until the player types another, kept between runs in the player's folder,
 * written only when it changes; the field takes digits only, and a port it cannot use leaves the one before. */
#include "game/frontend/host_port.h"

#include "game/platform/platform.h"
#include "tests/test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* one in-memory user file in place of the platform's storage */
static char file_name[64];
static uint8_t file_bytes[256];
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
    snprintf(file_name, sizeof file_name, "%s", HOST_PORT_FILE);
    file_size = strlen(text), file_present = 1;
    memcpy(file_bytes, text, file_size);
}

static void reset(void)
{
    file_present = 0, file_size = 0, writes = 0, fail_writes = 0, file_name[0] = 0;
}

static void type(HostPortField *f, const char *text)
{
    for (const char *c = text; *c; c++) host_port_field_type(f, *c);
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
    CHECK_EQ_INT(host_port_saved(), HOST_PORT_INTERNET);
    CHECK_EQ_INT(HOST_PORT_INTERNET, 9496);
}

static void test_saved_round_trip(void)
{
    reset();
    CHECK_EQ_INT(host_port_save(20000), 1);
    CHECK_EQ_INT(writes, 1);
    CHECK_EQ_INT(host_port_saved(), 20000);
    CHECK(strcmp(file_name, HOST_PORT_FILE) == 0);
    CHECK_EQ_INT(host_port_save(20000), 1);   /* unchanged: not written again */
    CHECK_EQ_INT(writes, 1);
    CHECK_EQ_INT(host_port_save(9496), 1);   /* back to the default: written, so the next run has it too */
    CHECK_EQ_INT(writes, 2);
    CHECK_EQ_INT(host_port_saved(), 9496);
}

static void test_default_not_written_without_a_change(void)
{
    reset();
    CHECK_EQ_INT(host_port_save(HOST_PORT_INTERNET), 1);   /* no file and the default: nothing changed */
    CHECK_EQ_INT(writes, 0);
}

static void test_bad_file_is_the_default(void)
{
    reset();
    put("80\n");
    CHECK_EQ_INT(host_port_saved(), HOST_PORT_INTERNET);
    put("hello");
    CHECK_EQ_INT(host_port_saved(), HOST_PORT_INTERNET);
    put("30000\r\n");   /* edited by hand on Windows */
    CHECK_EQ_INT(host_port_saved(), 30000);
}

static void test_bad_port_not_saved(void)
{
    reset();
    CHECK_EQ_INT(host_port_save(80), 0);
    CHECK_EQ_INT(host_port_save(70000), 0);
    CHECK_EQ_INT(writes, 0);
}

static void test_write_fails(void)
{
    reset();
    fail_writes = 1;
    CHECK_EQ_INT(host_port_save(20000), 0);
    CHECK_EQ_INT(host_port_saved(), HOST_PORT_INTERNET);
}

static void test_field_starts_with_the_saved_port(void)
{
    HostPortField f;
    reset();
    put("12345\n");
    host_port_field_init(&f);
    CHECK(strcmp(host_port_field_text(&f), "12345") == 0);
}

static void test_field_digits_only_five_at_most(void)
{
    HostPortField f;
    reset();
    host_port_field_init(&f);
    host_port_field_clear(&f);
    type(&f, "2a0.0 0-01");
    CHECK(strcmp(host_port_field_text(&f), "20000") == 0);   /* letters, dots, spaces dropped; a sixth digit too */
    host_port_field_backspace(&f);
    CHECK(strcmp(host_port_field_text(&f), "2000") == 0);
}

static void test_field_commit_saves_a_change(void)
{
    HostPortField f;
    reset();
    host_port_field_init(&f);
    host_port_field_clear(&f);
    type(&f, "20000");
    CHECK_EQ_INT(host_port_field_commit(&f), 20000);
    CHECK_EQ_INT(writes, 1);
    CHECK_EQ_INT(host_port_saved(), 20000);
    CHECK_EQ_INT(host_port_field_commit(&f), 20000);   /* committed again unchanged: no write */
    CHECK_EQ_INT(writes, 1);
}

static void test_field_commit_bad_port_keeps_the_saved(void)
{
    HostPortField f;
    reset();
    put("20000\n");
    host_port_field_init(&f);
    host_port_field_clear(&f);
    type(&f, "80");
    CHECK_EQ_INT(host_port_field_commit(&f), 20000);
    CHECK(strcmp(host_port_field_text(&f), "20000") == 0);   /* the field shows the port the race uses */
    CHECK_EQ_INT(writes, 0);
    host_port_field_clear(&f);
    CHECK_EQ_INT(host_port_field_commit(&f), 20000);   /* empty: the saved one */
}

static void test_field_commit_when_the_write_fails(void)
{
    HostPortField f;
    reset();
    host_port_field_init(&f);
    host_port_field_clear(&f);
    type(&f, "20000");
    fail_writes = 1;
    CHECK_EQ_INT(host_port_field_commit(&f), 20000);   /* this race still uses it; the next run has the old one */
    CHECK_EQ_INT(host_port_saved(), HOST_PORT_INTERNET);
}

int main(void)
{
    test_parse();
    test_default_without_a_file();
    test_saved_round_trip();
    test_default_not_written_without_a_change();
    test_bad_file_is_the_default();
    test_bad_port_not_saved();
    test_write_fails();
    test_field_starts_with_the_saved_port();
    test_field_digits_only_five_at_most();
    test_field_commit_saves_a_change();
    test_field_commit_bad_port_keeps_the_saved();
    test_field_commit_when_the_write_fails();
    return TEST_REPORT();
}
