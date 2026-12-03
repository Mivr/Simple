#include <stddef.h>
#include <string.h>

#include "systems/demo_tally/counts/counts_view/src/counts_view_glue.h"

static void counts_view_thunk_counts_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                              ev_out *out) {
    counts_answered event;
    memcpy(&event, payload, sizeof event);
    counts_view_on_counts_answered(view, head, &event, out);
}

static const ev_emit counts_view_counts_answered_emits[] = {
    {.kind = COUNTS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler counts_view_handlers[] = {
    {.kind = COUNTS_ANSWERED, .least = sizeof(counts_answered), .entry = &counts_answered_entry,
     .handle = counts_view_thunk_counts_answered, .emits = counts_view_counts_answered_emits,
     .emit_count = sizeof counts_view_counts_answered_emits / sizeof counts_view_counts_answered_emits[0]},
};

const ev_module counts_view_module = {
    .name = "counts.view",
    .handlers = counts_view_handlers,
    .handler_count = sizeof counts_view_handlers / sizeof counts_view_handlers[0],
    .state_bytes = 0,
    .scratch_bytes = 0,
};

unsigned char *counts_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, COUNTS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
