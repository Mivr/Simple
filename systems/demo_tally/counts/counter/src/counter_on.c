#include <stdbool.h>
#include <stdint.h>

#include "systems/demo_tally/counts/counter/src/counter_glue.h"

static void refuse(ev_out *out, const counts_add *event, uint16_t reason) {
    counts_refused refused = {.ticket = event->ticket, .counter = event->counter, .reason = reason};
    (void)counter_emit_refused(out, &refused);
}

static void confirm(ev_out *out, const counts_add *event, int64_t total) {
    counts_added added = {.ticket = event->ticket, .total = total, .counter = event->counter};
    (void)counter_emit_added(out, &added);
}

bool counter_total_fits(int64_t total) {
    return total >= -COUNTS_TOTAL_LIMIT && total <= COUNTS_TOTAL_LIMIT;
}

void counter_on_add(const ev_view *view, const ev_head *head, const counts_add *event, ev_out *out) {
    const counter_totals *totals = counter_read_totals(view);
    int64_t held;
    (void)head;
    if (totals == NULL) return;
    if (event->counter == 0u || event->counter > COUNTS_COUNTERS) {
        refuse(out, event, COUNTS_REFUSED_UNKNOWN);
        return;
    }
    held = totals->total[event->counter - 1u];
    if (!counter_total_fits(held) || !counter_total_fits(held + event->amount)) {
        refuse(out, event, COUNTS_REFUSED_FULL);
        return;
    }
    confirm(out, event, held + event->amount);
}
