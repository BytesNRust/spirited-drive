#include "live/live_shm.h"

#include <stdint.h>

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static int map(LiveShm *m, HANDLE handle, size_t size)
{
    void *const data = handle != NULL ? MapViewOfFile(handle, FILE_MAP_ALL_ACCESS, 0, 0, size) : NULL;
    if (data == NULL) {
        if (handle != NULL) CloseHandle(handle);
        return 0;
    }
    m->data = data, m->size = size, m->handle = handle;
    return 1;
}

int live_shm_create(LiveShm *m, const char *name, size_t size)
{
    *m = (LiveShm){ 0 };
    HANDLE handle = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, (DWORD)((uint64_t)size >> 32), (DWORD)size, name);
    if (handle != NULL && GetLastError() == ERROR_ALREADY_EXISTS) CloseHandle(handle), handle = NULL;
    return map(m, handle, size);
}

int live_shm_open(LiveShm *m, const char *name, size_t size)
{
    *m = (LiveShm){ 0 };
    return map(m, OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name), size);
}

void live_shm_close(LiveShm *m)
{
    if (m->data != NULL) UnmapViewOfFile(m->data), CloseHandle(m->handle);
    *m = (LiveShm){ 0 };
}
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static int map(LiveShm *m, int fd, size_t size)
{
    void *const data = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (data == MAP_FAILED) return 0;
    m->data = data, m->size = size;
    return 1;
}

static int path_of(char *path, size_t cap, const char *name)
{
    const int n = snprintf(path, cap, "/%s", name);
    return n > 1 && (size_t)n < cap;
}

int live_shm_create(LiveShm *m, const char *name, size_t size)
{
    *m = (LiveShm){ 0 };
    char path[sizeof m->name];
    if (!path_of(path, sizeof path, name)) return 0;
    const int fd = shm_open(path, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd < 0) return 0;
    if (ftruncate(fd, (off_t)size) != 0) {
        close(fd);
        shm_unlink(path);
        return 0;
    }
    if (!map(m, fd, size)) {
        shm_unlink(path);
        return 0;
    }
    memcpy(m->name, path, sizeof path);
    return 1;
}

int live_shm_open(LiveShm *m, const char *name, size_t size)
{
    *m = (LiveShm){ 0 };
    char path[sizeof m->name];
    if (!path_of(path, sizeof path, name)) return 0;
    const int fd = shm_open(path, O_RDWR, 0);
    if (fd < 0) return 0;
    struct stat st;
    if (fstat(fd, &st) != 0 || (size_t)st.st_size < size) {
        close(fd);
        return 0;
    }
    return map(m, fd, size);
}

void live_shm_close(LiveShm *m)
{
    if (m->data != NULL) munmap(m->data, m->size);
    if (m->name[0] != '\0') shm_unlink(m->name);
    *m = (LiveShm){ 0 };
}
#endif
