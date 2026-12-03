#include <stddef.h>
#include <string.h>

#include "systems/front/notify/notify_ask/src/notify_ask_glue.h"

static void notify_ask_thunk_call_request(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    notify_ask_on_call_request(view, head, &event, out);
}

static const ev_emit notify_ask_call_request_emits[] = {
    {.kind = NOTIFY_MARK_DONE, .most = 1, .entry = &notify_mark_done_entry},
    {.kind = NOTIFY_ANSWERED, .most = 1, .entry = &notify_answered_entry},
};

static const ev_handler notify_ask_handlers[] = {
    {.kind = MCP_CALL_REQUEST_4, .least = sizeof(call_request), .entry = &call_request_4_entry,
     .handle = notify_ask_thunk_call_request, .emits = notify_ask_call_request_emits,
     .emit_count = sizeof notify_ask_call_request_emits / sizeof notify_ask_call_request_emits[0]},
};

static const ev_read notify_ask_reads[] = {
    {.selector = "notify.list", .bytes = sizeof(alerts_list)},
};

const ev_module notify_ask_module = {
    .name = "notify.ask",
    .handlers = notify_ask_handlers,
    .handler_count = sizeof notify_ask_handlers / sizeof notify_ask_handlers[0],
    .reads = notify_ask_reads,
    .read_count = sizeof notify_ask_reads / sizeof notify_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(notify_ask_scratch),
};

unsigned char *notify_ask_emit_notify_mark_done(ev_out *out, const notify_mark_done *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, NOTIFY_MARK_DONE, NOTIFY_MARK_DONE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *notify_ask_emit_notify_answered(ev_out *out, const notify_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, NOTIFY_ANSWERED, NOTIFY_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const alerts_list *notify_ask_read_list(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(alerts_list));
}
