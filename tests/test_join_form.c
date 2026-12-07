/* Join a race's form (game/frontend/join_form.c): what each field shows when not typed, what the fields take, paste all or nothing,
 * CONNECT's checks and line, the last IP and port of each type kept between runs, and the key never written anywhere. */
#include "game/frontend/join_form.h"

#include "game/frontend/net_address_saved.h"
#include "game/platform/platform.h"
#include "tests/test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* in-memory user files in place of the platform's storage */
enum { FILES = 4 };
static struct {
    char name[64];
    uint8_t bytes[256];
    size_t size;
} files[FILES];
static int writes, fail_writes;

static int file_index(const char *name)
{
    for (int i = 0; i < FILES; i++)
        if (strcmp(files[i].name, name) == 0) return i;
    return -1;
}

uint8_t *platform_read_user_file(const char *name, size_t *size)
{
    const int i = file_index(name);
    if (i < 0) return NULL;
    uint8_t *copy = malloc(files[i].size + 1);
    memcpy(copy, files[i].bytes, files[i].size);
    *size = files[i].size;
    return copy;
}

bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    if (fail_writes || size > sizeof files[0].bytes) return false;
    int i = file_index(name);
    for (int j = 0; i < 0 && j < FILES; j++)
        if (files[j].name[0] == 0) i = j;
    if (i < 0) return false;
    snprintf(files[i].name, sizeof files[i].name, "%s", name);
    memcpy(files[i].bytes, data, size);
    files[i].size = size, writes++;
    return true;
}

void platform_free_file(uint8_t *data) { free(data); }

static void reset(void)
{
    memset(files, 0, sizeof files);
    writes = 0, fail_writes = 0;
}

static void put(const char *name, const char *text)
{
    platform_write_user_file(name, (const uint8_t *)text, strlen(text));
    writes = 0;
}

/* the file's text, "" when there is none */
static const char *file_text(const char *name)
{
    static char text[257];
    const int i = file_index(name);
    text[0] = 0;
    if (i >= 0) snprintf(text, sizeof text, "%.*s", (int)files[i].size, (const char *)files[i].bytes);
    return text;
}

static int set_ip(JoinForm *f, const char *s) { return join_form_set_ip(f, s, strlen(s)); }
static int set_port(JoinForm *f, const char *s) { return join_form_set_port(f, s, strlen(s)); }
static int set_key(JoinForm *f, const char *s) { return join_form_set_key(f, s, strlen(s)); }
static JoinError paste(JoinForm *f, const char *s) { return join_form_paste(f, s, strlen(s)); }

#define KEY "K7QM-2FXD-9RTA-HC4P"

static void test_untyped_fields_show_defaults(void)
{
    JoinForm f;
    join_form_init(&f);
    CHECK_EQ_INT(f.type, JOIN_LAN);
    char ip[JOIN_IP_MAX + 1], port[JOIN_PORT_MAX + 1], key[JOIN_KEY_MAX + 1];
    int dim = 0;
    join_form_ip_shown(&f, ip, &dim);
    CHECK(strcmp(ip, "0.0.0.0") == 0 && dim == 1);
    join_form_port_shown(&f, port, &dim);
    CHECK(strcmp(port, "9495") == 0 && dim == 1);
    CHECK_EQ_INT(join_form_port(&f), 9495);
    join_form_set_type(&f, JOIN_INTERNET);
    join_form_port_shown(&f, port, &dim);
    CHECK(strcmp(port, "9496") == 0 && dim == 1);
    CHECK_EQ_INT(join_form_port(&f), 9496);
    join_form_key_shown(&f, key);
    CHECK_EQ_INT(key[0], 0);

    CHECK_EQ_INT(set_ip(&f, "10.0.0.2"), 1);
    CHECK_EQ_INT(set_port(&f, "20000"), 1);
    join_form_ip_shown(&f, ip, &dim);
    CHECK(strcmp(ip, "10.0.0.2") == 0 && dim == 0);
    join_form_port_shown(&f, port, &dim);
    CHECK(strcmp(port, "20000") == 0 && dim == 0);
    CHECK_EQ_INT(join_form_port(&f), 20000);
    join_form_set_type(&f, JOIN_LAN);   /* each type keeps its own */
    join_form_ip_shown(&f, ip, &dim);
    CHECK(strcmp(ip, "0.0.0.0") == 0 && dim == 1);
    CHECK_EQ_INT(join_form_port(&f), 9495);
}

static void test_fields_take_only_their_characters(void)
{
    JoinForm f;
    join_form_init(&f);
    CHECK_EQ_INT(set_ip(&f, "192.168.1.20"), 1);
    CHECK_EQ_INT(set_ip(&f, "192.168.1.2a"), 0);
    CHECK_EQ_INT(set_ip(&f, "192.168.100.200.1"), 0);   /* 17: too long */
    CHECK_EQ_INT(set_ip(&f, "1.2.3.4:5"), 0);
    CHECK(strcmp(f.at[JOIN_LAN].ip, "192.168.1.20") == 0);
    CHECK_EQ_INT(set_ip(&f, ""), 1);
    CHECK_EQ_INT(f.at[JOIN_LAN].ip[0], 0);

    CHECK_EQ_INT(set_port(&f, "65535"), 1);
    CHECK_EQ_INT(set_port(&f, "655350"), 0);
    CHECK_EQ_INT(set_port(&f, "12a"), 0);
    CHECK(strcmp(f.at[JOIN_LAN].port, "65535") == 0);

    CHECK_EQ_INT(set_key(&f, "k7qm 2fxd-9rta hc4p"), 1);
    CHECK_EQ_INT(set_key(&f, "K7QM#"), 0);
    CHECK_EQ_INT(set_key(&f, "K7QM-2FXD-9RTA-HC4P-ABCDE"), 0);   /* 25: too long */
    CHECK(strcmp(f.key, "k7qm 2fxd-9rta hc4p") == 0);
    CHECK_EQ_INT(f.type, JOIN_LAN);   /* the key is Internet's, whatever the type */
}

static void test_key_shows_its_last_four(void)
{
    JoinForm f;
    join_form_init(&f);
    char key[JOIN_KEY_MAX + 1];
    set_key(&f, KEY);
    join_form_key_shown(&f, key);
    CHECK(strcmp(key, "....-....-....-HC4P") == 0);
    set_key(&f, "k7qm2fxd9rtahc4p");
    join_form_key_shown(&f, key);
    CHECK(strcmp(key, "............hc4p") == 0);
    set_key(&f, "K7QM-2FXD-9RTA-HC4-P");   /* the last four symbols, a hyphen among them */
    join_form_key_shown(&f, key);
    CHECK(strcmp(key, "....-....-....-HC4-P") == 0);
    set_key(&f, "ab");
    join_form_key_shown(&f, key);
    CHECK(strcmp(key, "ab") == 0);
}

static void test_connect_lan(void)
{
    JoinForm f;
    char out[NET_ADDRESS_TEXT];
    join_form_init(&f);
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_NO_IP);
    CHECK_EQ_INT(out[0], 0);
    set_ip(&f, "0.0.0.0");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_NO_IP);
    set_ip(&f, "1.2.3");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_BAD_IP);
    set_ip(&f, "0.1.2.3");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_BAD_IP);
    set_ip(&f, "256.1.1.1");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_BAD_IP);
    set_ip(&f, "192.168.1.20");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_OK);
    CHECK(strcmp(out, "192.168.1.20:9495") == 0);
    set_port(&f, "0");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_BAD_PORT);
    CHECK_EQ_INT(out[0], 0);
    CHECK_EQ_INT(join_form_port(&f), 0);
    set_port(&f, "65536");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_BAD_PORT);
    set_port(&f, "15000");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_OK);
    CHECK(strcmp(out, "192.168.1.20:15000") == 0);
    set_key(&f, KEY);   /* LAN takes no key */
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_OK);
    CHECK(strcmp(out, "192.168.1.20:15000") == 0);
    set_ip(&f, "");
    set_port(&f, "0");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_NO_IP);   /* the IP's error first */
}

static void test_connect_internet(void)
{
    JoinForm f;
    char out[NET_ADDRESS_TEXT];
    join_form_init(&f);
    join_form_set_type(&f, JOIN_INTERNET);
    set_ip(&f, "203.0.113.9");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_BAD_KEY);
    CHECK_EQ_INT(out[0], 0);
    set_key(&f, "K7QM-2FXD-9RTA");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_BAD_KEY);
    set_key(&f, "k7qm2fxd9rtahc4p");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_OK);
    CHECK(strcmp(out, "203.0.113.9:9496#" KEY) == 0);
    set_port(&f, "70000");
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_BAD_PORT);
}

static void test_paste_with_key(void)
{
    JoinForm f;
    char out[NET_ADDRESS_TEXT];
    join_form_init(&f);
    CHECK_EQ_INT(paste(&f, "  203.0.113.9:20000#k7qm2fxd9rtahc4p \r\n"), JOIN_OK);
    CHECK_EQ_INT(f.type, JOIN_INTERNET);
    CHECK(strcmp(f.at[JOIN_INTERNET].ip, "203.0.113.9") == 0);
    CHECK(strcmp(f.at[JOIN_INTERNET].port, "20000") == 0);
    CHECK_EQ_INT(f.at[JOIN_LAN].ip[0], 0);
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_OK);
    CHECK(strcmp(out, "203.0.113.9:20000#" KEY) == 0);

    join_form_init(&f);
    CHECK_EQ_INT(paste(&f, "203.0.113.9 # " KEY), JOIN_OK);   /* no port: the default, not typed */
    CHECK_EQ_INT(f.type, JOIN_INTERNET);
    CHECK_EQ_INT(f.at[JOIN_INTERNET].port[0], 0);
    CHECK_EQ_INT(join_form_connect(&f, out), JOIN_OK);
    CHECK(strcmp(out, "203.0.113.9:9496#" KEY) == 0);
}

static void test_paste_without_key(void)
{
    JoinForm f;
    join_form_init(&f);
    set_key(&f, KEY);
    CHECK_EQ_INT(paste(&f, "192.168.1.20:9000"), JOIN_OK);
    CHECK_EQ_INT(f.type, JOIN_LAN);
    CHECK(strcmp(f.at[JOIN_LAN].ip, "192.168.1.20") == 0);
    CHECK(strcmp(f.at[JOIN_LAN].port, "9000") == 0);
    CHECK(strcmp(f.key, KEY) == 0);
    CHECK_EQ_INT(paste(&f, "192.168.1.21"), JOIN_OK);   /* no port: not typed */
    CHECK_EQ_INT(f.at[JOIN_LAN].port[0], 0);

    join_form_set_type(&f, JOIN_INTERNET);
    CHECK_EQ_INT(paste(&f, "203.0.113.9:20000"), JOIN_OK);   /* the active type's */
    CHECK(strcmp(f.at[JOIN_INTERNET].ip, "203.0.113.9") == 0);
    CHECK(strcmp(f.at[JOIN_LAN].ip, "192.168.1.21") == 0);
    CHECK(strcmp(f.key, KEY) == 0);
}

static void test_paste_all_or_nothing(void)
{
    JoinForm f, before;
    join_form_init(&f);
    set_ip(&f, "192.168.1.20");
    set_port(&f, "9000");
    set_key(&f, "ab");
    before = f;
    CHECK_EQ_INT(paste(&f, "1.2.3.4:0"), JOIN_BAD_PORT);
    CHECK_EQ_INT(paste(&f, "1.2.3.4:65536"), JOIN_BAD_PORT);
    CHECK_EQ_INT(paste(&f, "1.2.3.4:"), JOIN_BAD_PORT);
    CHECK_EQ_INT(paste(&f, "1.2.3.4:20000#K7QM"), JOIN_BAD_KEY);
    CHECK_EQ_INT(paste(&f, "1.2.3.4:20000#" KEY "#"), JOIN_BAD_KEY);
    CHECK_EQ_INT(paste(&f, "1.2.3.4#"), JOIN_BAD_KEY);
    CHECK_EQ_INT(paste(&f, "host.example#" KEY), JOIN_BAD_IP);
    CHECK_EQ_INT(paste(&f, "1.2.3"), JOIN_BAD_IP);
    CHECK_EQ_INT(paste(&f, "0.0.0.0:9000"), JOIN_NO_IP);
    CHECK_EQ_INT(paste(&f, "   "), JOIN_NO_IP);
    CHECK_EQ_INT(paste(&f, "#" KEY), JOIN_NO_IP);
    CHECK(memcmp(&f, &before, sizeof f) == 0);
}

static void test_save_and_load(void)
{
    reset();
    JoinForm f;
    join_form_init(&f);
    set_ip(&f, "192.168.1.20");
    CHECK_EQ_INT(join_form_save(&f), 1);
    CHECK(strcmp(file_text(NET_ADDRESS_FILE), "192.168.1.20:9495\n") == 0);
    join_form_set_type(&f, JOIN_INTERNET);
    set_ip(&f, "203.0.113.9");
    set_port(&f, "20000");
    set_key(&f, KEY);
    CHECK_EQ_INT(join_form_save(&f), 1);
    CHECK(strcmp(file_text(JOIN_INTERNET_FILE), "203.0.113.9:20000\n") == 0);
    for (int i = 0; i < FILES; i++) {   /* the key is in no file */
        char text[257];
        snprintf(text, sizeof text, "%.*s", (int)files[i].size, (const char *)files[i].bytes);
        CHECK(strstr(text, "HC4P") == NULL && strchr(text, '#') == NULL);
    }

    JoinForm g;
    join_form_load(&g);
    CHECK_EQ_INT(g.type, JOIN_LAN);
    CHECK(strcmp(g.at[JOIN_LAN].ip, "192.168.1.20") == 0);
    CHECK_EQ_INT(g.at[JOIN_LAN].port[0], 0);   /* the default: not typed */
    CHECK(strcmp(g.at[JOIN_INTERNET].ip, "203.0.113.9") == 0);
    CHECK(strcmp(g.at[JOIN_INTERNET].port, "20000") == 0);
    CHECK_EQ_INT(g.key[0], 0);
}

static void test_save_refuses_and_load_ignores_bad(void)
{
    reset();
    JoinForm f;
    join_form_init(&f);
    CHECK_EQ_INT(join_form_save(&f), 0);   /* no IP */
    set_ip(&f, "192.168.1.20");
    set_port(&f, "0");
    CHECK_EQ_INT(join_form_save(&f), 0);
    join_form_set_type(&f, JOIN_INTERNET);
    set_ip(&f, "203.0.113.9");   /* no key: the address alone is still good to keep */
    CHECK_EQ_INT(join_form_save(&f), 1);
    fail_writes = 1;
    CHECK_EQ_INT(join_form_save(&f), 0);
    CHECK_EQ_INT(writes, 1);

    reset();
    put(NET_ADDRESS_FILE, "not an address\n");
    put(JOIN_INTERNET_FILE, "203.0.113.9:20000#" KEY "\n");   /* written by hand: a key is never taken from a file */
    JoinForm g;
    join_form_load(&g);
    CHECK_EQ_INT(g.at[JOIN_LAN].ip[0], 0);
    CHECK_EQ_INT(g.at[JOIN_INTERNET].ip[0], 0);
    CHECK_EQ_INT(g.key[0], 0);
}

static void test_clear_wipes(void)
{
    JoinForm f, empty;
    join_form_init(&empty);
    join_form_init(&f);
    paste(&f, "203.0.113.9:20000#" KEY);
    paste(&f, "203.0.113.10");
    join_form_set_type(&f, JOIN_LAN);
    set_ip(&f, "192.168.1.20");
    join_form_clear(&f);
    CHECK(memcmp(&f, &empty, sizeof f) == 0);
}

int main(void)
{
    test_untyped_fields_show_defaults();
    test_fields_take_only_their_characters();
    test_key_shows_its_last_four();
    test_connect_lan();
    test_connect_internet();
    test_paste_with_key();
    test_paste_without_key();
    test_paste_all_or_nothing();
    test_save_and_load();
    test_save_refuses_and_load_ignores_bad();
    test_clear_wipes();
    return TEST_REPORT();
}
