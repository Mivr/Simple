#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/reply/src/reply_internal.h"
#include "lib/view/rows/rows.h"

static const char unknown_outcome[] =
    "The server did not finish this call in time. Whether it took effect is unknown; check before trying again.";
static const char empty_text[] = "";

static const reply_verdict internal_failure = {{empty_text, 0}, 1u, 1u, {0}};

static bool rendered(const ev_view *view, const call_reply *event, core_buf_t *render) {
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &bytes);
    if (event->is_error > 1u || event->overflow != 0u || event->bytes != bytes || bytes > CALL_REPLY_MAX) return false;
    if (tail == NULL || bytes == 0u) return false;
    return rows_render(tail, bytes, render) == ROWS_RENDERED;
}

void reply_on_call_reply(const ev_view *view, const ev_head *head, const call_reply *event, ev_out *out) {
    reply_work work;
    core_buf_t render;
    reply_verdict verdict = internal_failure;
    uint32_t index = REPLY_CALLS_MAX;
    (void)head;
    if (!reply_work_open(&work, view, out)) return;
    index = reply_call_of(work.calls, event->conn);
    if (index >= REPLY_CALLS_MAX || !reply_call_sent(&work.calls->calls[index])) return;
    if (!core_buf_init(&render, work.scratch->answer, REPLY_TEXT_BYTES)) return;
    if (rendered(view, event, &render)) verdict = (reply_verdict){core_buf_str(&render), event->is_error, 0u, {0}};
    (void)reply_answer_call(&work, &work.calls->calls[index], &verdict);
}

void reply_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    reply_work work;
    const reply_verdict unknown = {core_str_from_cstr(unknown_outcome), 1u, 0u, {0}};
    (void)head;
    if (!reply_work_open(&work, view, out)) return;
    for (uint32_t index = 0; index < REPLY_CALLS_MAX; index++) {
        const reply_call *call = &work.calls->calls[index];
        if (!reply_call_due(call, event)) continue;
        if (!reply_answer_call(&work, call, call->refused != 0u ? &internal_failure : &unknown)) return;
    }
}
