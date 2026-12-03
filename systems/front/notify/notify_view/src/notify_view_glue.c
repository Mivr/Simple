#include <stddef.h>
#include <string.h>

#include "systems/front/notify/notify_view/src/notify_view_glue.h"

static void notify_view_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    notify_answered event;
    memcpy(&event, payload, sizeof event);
    notify_view_on_answered(view, head, &event, out);
}

static const ev_emit notify_view_answered_emits[] = {
    {.kind = MCP_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler notify_view_handlers[] = {
    {.kind = NOTIFY_ANSWERED, .least = sizeof(notify_answered), .entry = &notify_answered_entry,
     .handle = notify_view_thunk_answered, .emits = notify_view_answered_emits,
     .emit_count = sizeof notify_view_answered_emits / sizeof notify_view_answered_emits[0]},
};

static const ev_read notify_view_reads[] = {
    {.selector = "notify.list", .bytes = sizeof(alerts_list)},
    {.selector = "front.people", .bytes = sizeof(front_people_people)},
};

const ev_module notify_view_module = {
    .name = "notify.view",
    .handlers = notify_view_handlers,
    .handler_count = sizeof notify_view_handlers / sizeof notify_view_handlers[0],
    .reads = notify_view_reads,
    .read_count = sizeof notify_view_reads / sizeof notify_view_reads[0],
    .state_bytes = 0,
    .scratch_bytes = 0,
};

unsigned char *notify_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MCP_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const alerts_list *notify_view_read_list(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(alerts_list));
}

const front_people_people *notify_view_read_people(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(front_people_people));
}
