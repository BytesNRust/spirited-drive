#include "game/sys/close_ask.h"
#include <stddef.h>

/* port: what a screen tells the window-close question (see close_ask.h); apart from input.c so the screens that tell it link without the window layer */
static int (*unsaved_fn)(const void *);
static const void *unsaved_ctx;
void input_close_unsaved(int (*fn)(const void *ctx), const void *ctx) { unsaved_fn = fn, unsaved_ctx = ctx; }
int input_close_unsaved_now(void) { return unsaved_fn != NULL && unsaved_fn(unsaved_ctx) != 0; }

static int backdrop;
void input_close_backdrop(int on) { backdrop = on != 0; }
int input_close_backdrop_now(void) { return backdrop; }
