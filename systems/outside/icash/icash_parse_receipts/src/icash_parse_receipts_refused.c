#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

static void extend(icash_parse_receipts_receipts *state, const ev_head *head) {
    icash_parse_receipts_range *range = &state->current;
    if (head->seq == 0) return;
    if (range->used == 0) {
        memset(range, 0, sizeof *range);
        range->low_seq = head->seq;
        range->high_seq = head->seq;
        range->used = 1;
    }
    if (head->seq < range->low_seq) range->low_seq = head->seq;
    if (head->seq > range->high_seq) range->high_seq = head->seq;
    if (state->walk.open != 0 && range->operation == 0) {
        range->operation = state->walk.operation;
        memcpy(range->arg, state->walk.arg, sizeof range->arg);
    }
}

void icash_parse_receipts_receipts_on_put_receipt(icash_parse_receipts_receipts *state, const ev_head *head,
                                                  const money_sales_receipt *event) {
    (void)event;
    extend(state, head);
}

void icash_parse_receipts_receipts_on_put_taken_up_to(icash_parse_receipts_receipts *state, const ev_head *head,
                                                      const money_sales_mark *event) {
    (void)event;
    extend(state, head);
}

static bool holds(const icash_parse_receipts_range *range, uint64_t seq) {
    return range->used != 0 && range->low_seq <= seq && seq <= range->high_seq;
}

static const icash_parse_receipts_range *range_of(const icash_parse_receipts_receipts *receipts, uint64_t seq) {
    if (holds(&receipts->current, seq)) return &receipts->current;
    if (holds(&receipts->last, seq)) return &receipts->last;
    return NULL;
}

void icash_parse_receipts_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event,
                                          ev_out *out) {
    const icash_parse_receipts_receipts *receipts = icash_parse_receipts_read_receipts(view);
    const icash_parse_receipts_range *range;
    icash_pull_again again;
    (void)head;
    if (receipts == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return;
    range = range_of(receipts, event->origin_seq);
    if (range == NULL || range->again != 0 || !icash_parse_receipts_is_mine(range->operation)) return;
    memset(&again, 0, sizeof again);
    again.operation = range->operation;
    memcpy(again.arg, range->arg, sizeof again.arg);
    (void)icash_parse_receipts_emit_pull_again(out, &again);
}
