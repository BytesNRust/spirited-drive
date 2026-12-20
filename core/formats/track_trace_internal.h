#ifndef TRACK_TRACE_INTERNAL_H
#define TRACK_TRACE_INTERNAL_H
/* What track_trace.c and track_trace_keys.c share. */
#include "formats/track_trace.h"

/* 1 when `s` is a surface a key can hold (inherit, verge or tarmac) */
int track_trace_surface_known(TraceSurface s);

#endif
