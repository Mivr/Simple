#include <string.h>

#include "systems/club/icash/icashsync/src/icashsync_internal.h"

static bool listed_ok(const icash_listed_t *listed) {
    uint32_t index;
    if (listed->pass != ICASH_PASS_COMPLETED && listed->pass != ICASH_PASS_OPEN) return false;
    if (listed->n > ICASH_LISTED_IDS || listed->reserved != 0) return false;
    if ((listed->flags & ~(ICASH_LISTED_END | ICASH_LISTED_UNSORTED)) != 0) return false;
    for (index = 0; index < ICASH_LISTED_IDS; index++) {
        if ((index < listed->n) != (listed->ids[index] != 0)) return false;
    }
    return true;
}

static bool in_queued(const icash_queued_t *queued, uint32_t receipt) {
    uint32_t index;
    for (index = 0; index < queued->n; index++) {
        if (queued->ids[index] == receipt) return true;
    }
    return false;
}

static void offer(icash_queued_t *queued, uint32_t room, uint32_t receipt) {
    if (in_queued(queued, receipt)) return;
    if (queued->n >= ICASH_LISTED_IDS || queued->n >= room) {
        queued->overflow = 1;
        return;
    }
    queued->ids[queued->n++] = receipt;
}

static void emit_queued(const icash_queued_t *queued, const ev_t *input, rx_emit_t *out) {
    if (queued->n == 0 && queued->overflow == 0) return;
    icash_emit(out, input, ICASH_QUEUED, queued, sizeof *queued);
}

static void queue_completed(const icash_slice_t *s, const sales_slice_t *sales, const icash_listed_t *listed,
                            icash_queued_t *queued) {
    uint32_t room = ICASH_QUEUE_CAP - icash_queue_len(s);
    uint32_t index;
    for (index = 0; index < listed->n; index++) {
        if (icash_needs_fetch(s, sales, listed->ids[index], SALES_STATUS_COMPLETE)) offer(queued, room, listed->ids[index]);
    }
}

static bool left_open(const icash_listed_t *listed, uint32_t receipt) {
    uint32_t low = listed->prev_id;
    uint32_t index;
    for (index = 0; index < listed->n; index++) {
        if (receipt == listed->ids[index]) return false;
        if (receipt > low && receipt < listed->ids[index]) return true;
        low = listed->ids[index];
    }
    return (listed->flags & ICASH_LISTED_END) != 0 && receipt > low;
}

static void queue_left_open(const icash_slice_t *s, const sales_slice_t *sales, const icash_listed_t *listed,
                            icash_queued_t *queued) {
    uint32_t open[ICASH_OPEN_SCAN_FRAME];
    uint32_t room = ICASH_QUEUE_CAP - icash_queue_len(s);
    size_t count = sales_open_receipts(sales, open, ICASH_OPEN_SCAN_FRAME);
    size_t index;
    for (index = 0; index < count; index++) {
        if (!left_open(listed, open[index])) continue;
        if (icash_needs_fetch(s, sales, open[index], SALES_STATUS_OPEN)) offer(queued, room, open[index]);
    }
}

static void reject(const ev_t *input, rx_emit_t *out) {
    icash_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = ICASH_LISTED;
    rejected.reason = ICASH_REJECT_BAD_COMMAND;
    icash_emit(out, input, ICASH_REJECTED, &rejected, sizeof rejected);
}

void icash_react_listed(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    const icash_slice_t *s = slices[ICASH_READ_SYNC];
    icash_listed_t listed;
    icash_queued_t queued;
    if (!ev_get(event, icash_type(ICASH_LISTED), &listed, sizeof listed)) return;
    if (!listed_ok(&listed)) {
        reject(event, out);
        return;
    }
    memset(&queued, 0, sizeof queued);
    queued.pass = listed.pass;
    if (listed.pass == ICASH_PASS_COMPLETED) {
        queue_completed(s, slices[ICASH_READ_SALES], &listed, &queued);
    } else if ((listed.flags & ICASH_LISTED_UNSORTED) == 0) {
        queue_left_open(s, slices[ICASH_READ_SALES], &listed, &queued);
    }
    emit_queued(&queued, event, out);
}
