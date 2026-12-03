#include "systems/demo_tally/counts/counter/src/counter_glue.h"

void counter_totals_on_added(counter_totals *state, const ev_head *head, const counts_added *event) {
    (void)head;
    if (event->counter == 0u || event->counter > COUNTS_COUNTERS) return;
    state->total[event->counter - 1u] = event->total;
    state->changes++;
}

void counter_totals_on_answered(counter_totals *state, const ev_head *head, const counts_answered *event) {
    (void)head;
    if (event->outcome != COUNTS_OUTCOME_ADDED || !counter_total_fits(event->total)) return;
    if (event->counter == 0u || event->counter > COUNTS_COUNTERS) return;
    state->total[event->counter - 1u] = event->total;
    state->changes++;
}
