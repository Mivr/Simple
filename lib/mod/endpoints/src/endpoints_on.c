#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/endpoints/src/endpoints_glue.h"

static void answer(ev_out *out, const endpoints_decision *decision) {
    endpoints_verdict verdict;
    memset(&verdict, 0, sizeof verdict);
    verdict.address = decision->row.address;
    verdict.row_kind = decision->row.row_kind;
    verdict.verdict = decision->verdict;
    verdict.row = decision->row.row;
    verdict.generation = decision->generation;
    memcpy(verdict.hash, decision->row.hash, ENDPOINTS_HASH_BYTES);
    (void)endpoints_emit_verdict(out, &verdict);
}

void endpoints_on_row(const ev_view *view, const ev_head *head, const declare_row *event, ev_out *out) {
    const endpoints_state *state = endpoints_read_table(view);
    endpoints_decision decision;
    endpoints_input input = {.row = event};
    (void)head;
    if (state == NULL) return;
    input.tail = ev_view_tail(view, &input.tail_bytes);
    if (!endpoints_decide(state, &input, &decision) || !decision.answered) return;
    answer(out, &decision);
}
