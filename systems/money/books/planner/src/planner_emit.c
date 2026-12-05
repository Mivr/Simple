#include <stdint.h>
#include <string.h>

#include "systems/money/books/planner/src/planner_glue.h"

static bool planner_put_tail(ev_out *out, unsigned char *tail, core_str_t text) {
    if (tail == NULL) return false;
    if (text.ptr != NULL && text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
    return true;
}

static uint32_t planner_tail_bytes(core_str_t text) {
    return text.ptr == NULL ? 0u : (uint32_t)text.len;
}

bool planner_put_member_added(ev_out *out, const books_recon_member_added *event, core_str_t note) {
    return planner_put_tail(out, planner_emit_member_added(out, event, planner_tail_bytes(note)), note);
}

bool planner_put_dissolved(ev_out *out, const books_recon_dissolved *event, core_str_t reason) {
    return planner_put_tail(out, planner_emit_dissolved(out, event, planner_tail_bytes(reason)), reason);
}

bool planner_put_set_payment(ev_out *out, const invoices_set_payment *event, core_str_t note) {
    return planner_put_tail(out, planner_emit_set_payment(out, event, planner_tail_bytes(note)), note);
}

bool planner_put_answered_match(ev_out *out, const books_answered *event, core_str_t text) {
    return planner_put_tail(out, planner_emit_answered_match(out, event, planner_tail_bytes(text)), text);
}
