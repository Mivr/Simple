#include <stddef.h>
#include <string.h>

#include "systems/outside/sync/sync_view/src/sync_view_glue.h"

static void sync_view_thunk_sync_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    sync_answered event;
    memcpy(&event, payload, sizeof event);
    sync_view_on_sync_answered(view, head, &event, out);
}

static const ev_emit sync_view_sync_answered_emits[] = {
    {.kind = SYNC_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler sync_view_handlers[] = {
    {.kind = SYNC_ANSWERED, .least = sizeof(sync_answered), .entry = &sync_answered_entry,
     .handle = sync_view_thunk_sync_answered, .emits = sync_view_sync_answered_emits,
     .emit_count = sizeof sync_view_sync_answered_emits / sizeof sync_view_sync_answered_emits[0]},
};

static const ev_read sync_view_reads[] = {
    {.selector = "outside.status", .bytes = sizeof(outside_status_status)},
    {.selector = "outside.venue", .bytes = sizeof(outside_venue_venue)},
    {.selector = "outside.money", .bytes = sizeof(outside_money_money)},
};

const ev_module sync_view_module = {
    .name = "sync.view",
    .handlers = sync_view_handlers,
    .handler_count = sizeof sync_view_handlers / sizeof sync_view_handlers[0],
    .reads = sync_view_reads,
    .read_count = sizeof sync_view_reads / sizeof sync_view_reads[0],
    .state_bytes = 0,
    .scratch_bytes = 0,
};

unsigned char *sync_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SYNC_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const outside_status_status *sync_view_read_status(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(outside_status_status));
}

const outside_venue_venue *sync_view_read_venue(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(outside_venue_venue));
}

const outside_money_money *sync_view_read_money(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(outside_money_money));
}
