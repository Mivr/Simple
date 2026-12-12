#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static const icash_sync_sent *sent_record(const icash_sync_sync *sync, uint64_t origin_seq) {
    for (uint32_t index = 0; index < ICASH_SYNC_BOOK_CAP; index++) {
        const icash_sync_sent *sent = &sync->book[index];
        if (sent->open != 0 && sent->seq == origin_seq) return sent;
    }
    return NULL;
}

void icash_sync_refused_decide(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const icash_sync_sync *sync = icash_sync_read_sync(view);
    const icash_sync_sent *sent;
    icash_unsure unsure;
    (void)head;
    if (sync == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return;
    sent = sent_record(sync, event->origin_seq);
    if (sent == NULL || !icash_sync_is_write(sent->operation)) return;
    memset(&unsure, 0, sizeof unsure);
    unsure.change = sent->change;
    unsure.operation = sent->operation;
    if (icash_sync_emit_unsure(out, &unsure)) icash_sync_after_unsure(out, &unsure);
}

void icash_sync_book_forward(icash_sync_sync *sync, const ev_head *head, uint32_t change, uint16_t kind) {
    icash_sync_sent *sent = &sync->book[sync->book_next % ICASH_SYNC_BOOK_CAP];
    bool change_kind = kind == OUTSIDE_FOREIGN_POS_CHANGE_DONE || kind == OUTSIDE_FOREIGN_POS_CHANGE_REFUSED;
    if (!icash_sync_operation_known(sync->operation) || change != sync->arg.item_id) return;
    if (change_kind != icash_sync_is_change_write(sync->operation)) return;
    if (!change_kind && !icash_sync_is_group_write(sync->operation)) return;
    memset(sent, 0, sizeof *sent);
    sent->seq = head->seq;
    sent->change = change;
    sent->operation = sync->operation;
    sent->open = 1;
    sync->book_next = (sync->book_next % ICASH_SYNC_BOOK_CAP + 1u) % ICASH_SYNC_BOOK_CAP;
}
