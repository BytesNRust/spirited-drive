/* port: see net_address_saved.h */
#include "game/frontend/net_address_saved.h"

#include "game/platform/platform.h"

#include <string.h>

int net_address_saved_get(char out[NET_ADDRESS_TEXT])
{
    out[0] = 0;
    size_t size = 0;
    uint8_t *data = platform_read_user_file(NET_ADDRESS_FILE, &size);
    if (data == NULL) return 0;
    int ok = size <= NET_ADDRESS_MAX_TEXT && net_address_parse((const char *)data, size, out);
    platform_free_file(data);
    if (ok && strchr(out, '#') != NULL) ok = 0;   /* an invite key is never kept on disk: a line with one is not used */
    if (!ok) out[0] = 0;
    return ok;
}

int net_address_saved_set(const char *text)
{
    char line[NET_ADDRESS_TEXT + 1];
    const size_t n = strlen(text);
    if (n > NET_ADDRESS_MAX_TEXT) return 0;
    if (net_address_parse(text, n, line)) {
        if (strchr(line, '#') != NULL) return 1;   /* an invite line is used for this run only: its key is not written, the address kept stays */
        const size_t len = strlen(line);
        line[len] = '\n';
        return platform_write_user_file(NET_ADDRESS_FILE, (const uint8_t *)line, len + 1);
    }
    for (size_t i = 0; i < n; i++)
        if (text[i] != ' ' && text[i] != '\t' && text[i] != '\r' && text[i] != '\n') return 0;
    return platform_write_user_file(NET_ADDRESS_FILE, (const uint8_t *)"", 0);   /* blank: forget it */
}
