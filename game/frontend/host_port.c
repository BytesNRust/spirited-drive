/* port: see host_port.h */
#include "game/frontend/host_port.h"

#include "game/platform/platform.h"

#include <stdio.h>
#include <string.h>

int host_port_parse(const char *text, size_t n)
{
    while (n > 0 && (text[n - 1] == '\n' || text[n - 1] == '\r')) n--;
    if (n == 0 || n > HOST_PORT_DIGITS) return 0;
    int port = 0;
    for (size_t i = 0; i < n; i++) {
        if (text[i] < '0' || text[i] > '9') return 0;
        port = port * 10 + (text[i] - '0');
    }
    return port >= HOST_PORT_MIN && port <= HOST_PORT_MAX ? port : 0;
}

/* the file's port, or 0 when there is none or it holds no good port */
static int file_port(void)
{
    size_t size = 0;
    uint8_t *data = platform_read_user_file(HOST_PORT_FILE, &size);
    if (data == NULL) return 0;
    const int port = host_port_parse((const char *)data, size);
    platform_free_file(data);
    return port;
}

int host_port_saved(void)
{
    const int port = file_port();
    return port != 0 ? port : HOST_PORT_INTERNET;
}

int host_port_save(int port)
{
    if (port < HOST_PORT_MIN || port > HOST_PORT_MAX) return 0;
    if (port == host_port_saved()) return 1;
    char line[HOST_PORT_DIGITS + 2];
    const int len = snprintf(line, sizeof line, "%d\n", port);
    return platform_write_user_file(HOST_PORT_FILE, (const uint8_t *)line, (size_t)len);
}

static void field_set(HostPortField *f, int port)
{
    f->len = snprintf(f->text, sizeof f->text, "%d", port);
}

void host_port_field_init(HostPortField *f) { field_set(f, host_port_saved()); }

void host_port_field_clear(HostPortField *f) { f->text[0] = 0, f->len = 0; }

void host_port_field_type(HostPortField *f, int ch)
{
    if (ch < '0' || ch > '9' || f->len >= HOST_PORT_DIGITS) return;
    f->text[f->len++] = (char)ch;
    f->text[f->len] = 0;
}

void host_port_field_backspace(HostPortField *f)
{
    if (f->len > 0) f->text[--f->len] = 0;
}

const char *host_port_field_text(const HostPortField *f) { return f->text; }

int host_port_field_commit(HostPortField *f)
{
    const int port = host_port_parse(f->text, (size_t)f->len);
    if (port == 0) {
        field_set(f, host_port_saved());
        return host_port_saved();
    }
    (void)host_port_save(port);   /* a failed write: this race still uses it, the next run has the one before */
    field_set(f, port);
    return port;
}
