#include <stdbool.h>
#include <stdint.h>

#include "systems/demo_tally/counts/counts_view/src/counts_view_glue.h"

enum { COUNTS_VIEW_OUTCOME_SLOTS = COUNTS_OUTCOME_BROKEN + 1 };

static const rows_fill_fn counts_view_fills[COUNTS_VIEW_OUTCOME_SLOTS] = {
    [0] = counts_view_fill_broken,
    [COUNTS_OUTCOME_ADDED] = counts_view_fill_added,
    [COUNTS_OUTCOME_SHOWN] = counts_view_fill_shown,
    [COUNTS_OUTCOME_FULL] = counts_view_fill_full,
    [COUNTS_OUTCOME_BAD_ARGUMENTS] = counts_view_fill_bad_arguments,
    [COUNTS_OUTCOME_BROKEN] = counts_view_fill_broken,
};

static rows_fill_fn counts_view_fill_for(const counts_answered *event, uint32_t tail_bytes) {
    if (event->outcome >= COUNTS_VIEW_OUTCOME_SLOTS || event->text_bytes != tail_bytes) return counts_view_fill_broken;
    return counts_view_fills[event->outcome];
}

static uint8_t counts_view_is_error(rows_fill_fn fill) {
    return fill == counts_view_fill_added || fill == counts_view_fill_shown ? 0 : 1;
}

void counts_view_on_counts_answered(const ev_view *view, const ev_head *head, const counts_answered *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    rows_fill_fn fill = counts_view_fill_for(event, tail_bytes);
    counts_view_subject subject = {.answered = event, .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    rows_reply reply = {.fill = fill, .subject = &subject, .is_error = counts_view_is_error(fill)};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = counts_view_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
