/* port (live view): what a polygon of the track is, for the picking (game/viewer/view_pick.h). The draw paths set view_pick_id_now beside each polygon they draw and the aim keeps the one of the last polygon over it. */
#ifndef TNFS_VIEW_PICK_ID_H
#define TNFS_VIEW_PICK_ID_H

#include <stdint.h>

typedef enum { VIEW_PICK_ID_NONE, VIEW_PICK_ID_ROAD, VIEW_PICK_ID_FENCE, VIEW_PICK_ID_OBJECT } ViewPickIdKind;

typedef struct {
    ViewPickIdKind kind;
    int32_t node;     /* the road node whose row the polygon starts on; an object's node */
    int32_t column;   /* road and terrain: the strip, 0-9, the segment's texture slot; fence: the row point it stands on, 1-5 one side of the road, 6-10 the other; an object: 0 */
    int32_t object;   /* an object's scenery record; 0 otherwise */
} ViewPickId;

extern int view_pick_id_on;          /* view_pick_set's: off, no draw path works the id out */
extern ViewPickId view_pick_id_now;  /* the polygon about to be drawn; NONE between them */

#endif
