/* port: see net_random.h. The system's source is net_sock_entropy (net_sock_os.c): getentropy on macOS and Linux, BCryptGenRandom on Windows. */
#include "game/net/net_random.h"

#include "game/net/net_sock.h"

int net_random_fill(uint8_t *out, size_t n) { return net_sock_entropy(out, n); }
