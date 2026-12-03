#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/mcpserve/reply/src/reply_glue.h"

static void reply_thunk_call_reply(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_reply event;
    memcpy(&event, payload, sizeof event);
    reply_on_call_reply(view, head, &event, out);
}

static void reply_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    reply_on_tick(view, head, &event, out);
}

static const ev_entry *const reply_slots[] = {&call_reply_entry, &clock_tick_entry, &http_send_entry};

static const ev_emit reply_call_reply_emits[] = {
    {.kind = REPLY_SLOT_SEND, .most = REPLY_PARTS_MAX, .entry = &http_send_entry},
};

static const ev_emit reply_tick_emits[] = {
    {.kind = REPLY_SLOT_SEND, .most = REPLY_CALLS_MAX, .entry = &http_send_entry},
};

static const ev_handler reply_handlers[] = {
    {.kind = REPLY_SLOT_CALL_REPLY, .least = sizeof(call_reply), .entry = &call_reply_entry,
     .handle = reply_thunk_call_reply, .emits = reply_call_reply_emits,
     .emit_count = sizeof reply_call_reply_emits / sizeof reply_call_reply_emits[0]},
    {.kind = REPLY_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = reply_thunk_tick, .emits = reply_tick_emits,
     .emit_count = sizeof reply_tick_emits / sizeof reply_tick_emits[0]},
};

static const ev_read reply_reads[] = {
    {.selector = "endpoints.table", .bytes = sizeof(endpoints_state)},
    {.selector = "mcpserve.calls", .bytes = sizeof(reply_calls)},
};

const ev_module reply_module = {
    .name = "mcpserve.reply",
    .handlers = reply_handlers,
    .handler_count = sizeof reply_handlers / sizeof reply_handlers[0],
    .reads = reply_reads,
    .read_count = sizeof reply_reads / sizeof reply_reads[0],
    .slots = reply_slots,
    .slot_count = sizeof reply_slots / sizeof reply_slots[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(reply_scratch),
};

const endpoints_state *reply_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(endpoints_state));
}

const reply_calls *reply_read_calls(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(reply_calls));
}

unsigned char *reply_emit_send(ev_out *out, const http_send *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, REPLY_SLOT_SEND, HTTP_SEND_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
