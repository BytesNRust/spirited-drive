/* port (online): Control Central's INVITE... button (central_invite.h). */
#include "game/frontend/central_invite.h"
#include "game/frontend/net_texts.h"

#include <stddef.h>

enum { LAST_BOX = 7, BOXES = 8, INVITE_STYLE = 1, LIT_COLOUR = 0x9f };   /* the last box's own colour (central_draw.c's PLAYER_COLOUR[7]) */

CentralInviteBox central_invite_box(int players)
{
    if (players < BOXES) {   /* the last box, as central_draw.c's player_boxes frames it */
        const CentralInviteBox box = { 482, (int16_t)((LAST_BOX / 4) * 0x1d), 639, (int16_t)((LAST_BOX / 4) * 0x1d + 0x1a) };
        return box;
    }
    const CentralInviteBox title = { 466, 64, 636, 90 };   /* right of CONTROL CENTRAL, above the opponent's card */
    return title;
}

int central_invite_shown(CentralRun *r)
{
    const ControlCentralOps *o = r->ops;
    return r->st->lost != 0 && o->invite != NULL && o->invite(o->ctx, 0) != 0;
}

int central_invite_hit(CentralRun *r)
{
    if (!central_invite_shown(r)) return 0;
    const CentralInviteBox b = central_invite_box(r->st->players);
    return r->ops->in_rect(r->ops->ctx, b.x0, b.x1, b.y0, b.y1) != 0;
}

void central_invite_draw(CentralRun *r)
{
    if (!central_invite_shown(r)) return;
    const ControlCentralOps *o = r->ops;
    const CentralInviteBox b = central_invite_box(r->st->players);
    const char *word = net_text_of(NET_TEXT_INVITE_BUTTON, r->st->german);
    o->text_select(o->ctx, INVITE_STYLE);
    const int32_t w = o->text_width(o->ctx, word);
    o->text_shadowed(o->ctx, word, (b.x0 + b.x1) / 2 - w / 2, b.y0 + 1);
    if (r->item == CC_INVITE) {
        o->frame_rect(o->ctx, b.x0, b.y0, b.x1, b.y1, LIT_COLOUR);
        o->frame_rect(o->ctx, b.x0 + 1, b.y0 + 1, b.x1 - 1, b.y1 - 1, LIT_COLOUR);
    }
}

void central_invite_open(CentralRun *r)
{
    const ControlCentralOps *o = r->ops;
    if (o->invite != NULL) o->invite(o->ctx, 1);
    r->redraw = 1;
    r->panel = 1;
}
