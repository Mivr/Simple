#include <string.h>

#include "systems/money/pos/items/src/items_glue.h"

pos_rejected items_refusal(const items_reply *reply, uint8_t reason) {
    pos_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = reply->command;
    rejected.reason = reason;
    return rejected;
}

void items_refuse(const items_reply *reply, const pos_rejected *rejected) {
    (void)items_emit_rejected(reply->out, rejected);
}

static bool gone_candidate(const items_item *item, uint32_t above, uint32_t through) {
    unsigned state = item->flags & (POS_FLAG_PULLED | POS_FLAG_GONE | POS_FLAG_LOCAL);
    return item->key != 0 && state == POS_FLAG_PULLED && item->pos_id > above && item->pos_id <= through;
}

static uint32_t next_gone(const items_menu *menu, uint32_t above, uint32_t through) {
    uint32_t best = ITEMS_MISSING;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const items_item *item = &menu->items[slot];
        if (!gone_candidate(item, above, through)) continue;
        if (best == ITEMS_MISSING || item->pos_id < menu->items[best].pos_id) best = slot;
    }
    return best;
}

void items_emit_gone_run(const items_reply *reply, uint32_t above, uint32_t through, unsigned most) {
    for (unsigned count = 0; count < most; count++) {
        uint32_t slot = next_gone(reply->menu, above, through);
        if (slot == ITEMS_MISSING) return;
        pos_key gone = {.key = reply->menu->items[slot].key};
        (void)items_emit_item_gone(reply->out, &gone);
        above = reply->menu->items[slot].pos_id;
    }
}

void items_name_known(const items_reply *reply, const pos_put_name *put, const items_item *item) {
    if (memcmp(item->name, put->name, POS_NAME_BYTES) == 0 && (item->flags & POS_FLAG_NAME_CUT) == put->flags) return;
    bool outside = item->name[0] != 0 && (item->flags & POS_FLAG_LOCAL) == 0 &&
                   !items_waiting_covers(reply->menu, item->key, POS_FIELD_NAME);
    pos_item_named named;
    memset(&named, 0, sizeof named);
    named.key = item->key;
    named.flags = (uint8_t)(put->flags | (outside ? POS_FLAG_OUTSIDE : 0));
    memcpy(named.name, put->name, sizeof named.name);
    (void)items_emit_item_named(reply->out, &named);
}

void items_pull_complete(const items_reply *reply, const pos_pull_complete *done) {
    if (done->count == 0) return;
    items_emit_gone_run(reply, done->last_pos_id, UINT32_MAX, ITEMS_GONE_PER_PULL);
}
