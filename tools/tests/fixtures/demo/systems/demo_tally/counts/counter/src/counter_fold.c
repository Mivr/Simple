#include "systems/demo_tally/counts/counter/src/counter_glue.h"

void counter_totals_on_added(counter_totals *state, const ev_head *head, const counts_added *event) {
    (void)head;
    if (event->counter == 0u || event->counter > COUNTS_COUNTERS) return;
    state->total[event->counter - 1u] = event->total;
    state->changes++;
}
