#include "live/live_frame.h"

#include <string.h>

/* `frames` counts the published ones: the last is in slot (frames - 1) & 1 and the next one is drawn in slot frames & 1 */
typedef struct {
    uint32_t frames;
    uint32_t w[2], h[2];
} Head;

enum { HEAD = 64, SLOT = LIVE_FRAME_W * LIVE_FRAME_H * 3 };

static uint8_t *slot(const void *block, uint32_t i) { return (uint8_t *)block + HEAD + (size_t)SLOT * i; }

size_t live_frame_bytes(void) { return HEAD + (size_t)SLOT * 2; }

void live_frame_init(void *block) { memset(block, 0, sizeof(Head)); }

uint8_t *live_frame_begin(void *block, int w, int h)
{
    if (w <= 0 || h <= 0 || w > LIVE_FRAME_W || h > LIVE_FRAME_H) return NULL;
    Head *const head = block;
    const uint32_t i = head->frames & 1;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);   /* the last publish is seen before any of these pixels */
    head->w[i] = (uint32_t)w, head->h[i] = (uint32_t)h;
    return slot(block, i);
}

void live_frame_publish(void *block)
{
    Head *const head = block;
    __atomic_store_n(&head->frames, head->frames + 1, __ATOMIC_RELEASE);
}

int live_frame_read(const void *block, uint32_t *seen, uint8_t *rgb, size_t cap, int *w, int *h)
{
    const Head *const head = block;
    const uint32_t frames = __atomic_load_n(&head->frames, __ATOMIC_ACQUIRE);
    if (frames == 0 || frames == *seen) return 0;
    const uint32_t i = (frames - 1) & 1, width = head->w[i], height = head->h[i];
    if (width > LIVE_FRAME_W || height > LIVE_FRAME_H || (size_t)width * height * 3 > cap) return 0;
    memcpy(rgb, slot(block, i), (size_t)width * height * 3);
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if (__atomic_load_n(&head->frames, __ATOMIC_RELAXED) != frames) return 0;   /* the writer may be in this slot by now */
    *seen = frames, *w = (int)width, *h = (int)height;
    return 1;
}
