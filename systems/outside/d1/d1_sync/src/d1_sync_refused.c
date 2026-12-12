#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

static const d1_sync_sent *sent_record(const d1_sync_sync *sync, uint64_t origin_seq) {
    for (uint32_t index = 0; index < D1_SYNC_BOOK_CAP; index++) {
        const d1_sync_sent *sent = &sync->book[index];
        if (sent->open != 0 && sent->seq == origin_seq) return sent;
    }
    return NULL;
}

void d1_sync_refused_decide(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const d1_sync_sync *sync = d1_sync_read_sync(view);
    const d1_sync_sent *sent;
    d1_unsure unsure;
    (void)head;
    if (sync == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return;
    sent = sent_record(sync, event->origin_seq);
    if (sent == NULL) return;
    memset(&unsure, 0, sizeof unsure);
    unsure.change = sent->change;
    if (d1_sync_emit_unsure(out, &unsure)) d1_sync_after_unsure(out, &unsure);
}

void d1_sync_book_forward(d1_sync_sync *sync, const ev_head *head, uint32_t change) {
    d1_sync_sent *sent = &sync->book[sync->book_next % D1_SYNC_BOOK_CAP];
    d1_arg_change arg;
    if (!d1_sync_is_change(sync->operation)) return;
    memcpy(&arg, sync->arg, sizeof arg);
    if (change != arg.change) return;
    memset(sent, 0, sizeof *sent);
    sent->seq = head->seq;
    sent->change = change;
    sent->operation = sync->operation;
    sent->rounds = arg.rounds;
    sent->open = 1;
    sync->book_next = (sync->book_next % D1_SYNC_BOOK_CAP + 1u) % D1_SYNC_BOOK_CAP;
}
