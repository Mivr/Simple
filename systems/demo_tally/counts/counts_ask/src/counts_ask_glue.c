#include <stddef.h>
#include <string.h>

#include "systems/demo_tally/counts/counts_ask/src/counts_ask_glue.h"

static void counts_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    counts_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit counts_ask_call_asked_emits[] = {
    {.kind = COUNTS_ASK_ADD, .most = 1, .entry = &counts_ask_add_entry},
    {.kind = COUNTS_ASK_SHOW, .most = 1, .entry = &counts_ask_show_entry},
    {.kind = COUNTS_ANSWERED, .most = 1, .entry = &counts_answered_entry},
};

static const ev_handler counts_ask_handlers[] = {
    {.kind = COUNTS_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = counts_ask_thunk_call_asked, .emits = counts_ask_call_asked_emits,
     .emit_count = sizeof counts_ask_call_asked_emits / sizeof counts_ask_call_asked_emits[0]},
};

const ev_module counts_ask_module = {
    .name = "counts.ask",
    .handlers = counts_ask_handlers,
    .handler_count = sizeof counts_ask_handlers / sizeof counts_ask_handlers[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(counts_ask_scratch),
};

bool counts_ask_emit_counts_ask_add(ev_out *out, const counts_ask_add *event) {
    unsigned char *payload = ev_reserve(out, COUNTS_ASK_ADD, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool counts_ask_emit_counts_ask_show(ev_out *out, const counts_ask_show *event) {
    unsigned char *payload = ev_reserve(out, COUNTS_ASK_SHOW, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *counts_ask_emit_counts_answered(ev_out *out, const counts_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, COUNTS_ANSWERED, COUNTS_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
