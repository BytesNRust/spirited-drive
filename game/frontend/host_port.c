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
static int file_port(int internet)
{
    size_t size = 0;
    uint8_t *data = platform_read_user_file(internet ? HOST_PORT_FILE : HOST_PORT_LAN_FILE, &size);
    if (data == NULL) return 0;
    const int port = host_port_parse((const char *)data, size);
    platform_free_file(data);
    return port;
}

int host_port_saved(int internet)
{
    const int port = file_port(internet);
    return port != 0 ? port : internet ? HOST_PORT_INTERNET : HOST_PORT_LAN;
}

int host_port_save(int internet, int port)
{
    if (port < HOST_PORT_MIN || port > HOST_PORT_MAX) return 0;
    if (port == host_port_saved(internet)) return 1;
    char line[HOST_PORT_DIGITS + 2];
    const int len = snprintf(line, sizeof line, "%d\n", port);
    return platform_write_user_file(internet ? HOST_PORT_FILE : HOST_PORT_LAN_FILE, (const uint8_t *)line, (size_t)len);
}
