/* The real usage POST (game/platform/sdl3/update_sdl3.c) against a server on this machine: built with TNFS_USAGE_TEST, which reaches 127.0.0.1 only and
 * never our API. Run by tests/usage_send.py, which is that server: usage_send BODY prints the answer. */
#include "game/platform/sdl3/process_pipe.h"
#include "game/platform/update.h"
#include "game/sys/port_log.h"

#include <stdio.h>
#include <string.h>

ProcessPipe *process_pipe_open(const char *command_line) { (void)command_line; return NULL; }
size_t process_pipe_read(ProcessPipe *pipe, void *buf, size_t cap) { (void)pipe, (void)buf, (void)cap; return 0; }
int process_pipe_close(ProcessPipe *pipe) { (void)pipe; return 0; }
void port_log(const char *format, ...) { (void)format; }

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    uint8_t a[16] = { 0 }, b[16] = { 0 };
    if (!platform_usage_random(a) || !platform_usage_random(b) || memcmp(a, b, 16) == 0) return 3;
    platform_usage_post(argv[1]);
    platform_usage_wait(15000);
    printf("answer %d\n", platform_usage_answer());
    return 0;
}
