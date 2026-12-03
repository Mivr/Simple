#include "lib/mod/endpoints/src/endpoints_glue.h"

void endpoints_table_on_row(endpoints_state *state, const ev_head *head, const declare_row *event, ev_bytes tail) {
    endpoints_decision decision;
    endpoints_input input = {.row = event, .tail = tail.bytes, .tail_bytes = tail.len};
    (void)head;
    if (!endpoints_decide(state, &input, &decision)) return;
    endpoints_apply(state, &decision);
}
