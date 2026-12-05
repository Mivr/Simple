#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/viva/viva_request/src/viva_request_glue.h"

static void viva_request_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    viva_request_on_go(view, head, &event, out);
}

static const ev_emit viva_request_go_emits[] = {
    {.kind = VIVA_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = VIVA_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_handler viva_request_handlers[] = {
    {.kind = VIVA_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .handle = viva_request_thunk_go,
     .emits = viva_request_go_emits, .emit_count = sizeof viva_request_go_emits / sizeof viva_request_go_emits[0]},
};

static const ev_read viva_request_reads[] = {
    {.selector = "viva.config", .bytes = sizeof(viva_parse_config)},
};

const ev_module viva_request_module = {
    .name = "viva.request",
    .handlers = viva_request_handlers,
    .handler_count = sizeof viva_request_handlers / sizeof viva_request_handlers[0],
    .reads = viva_request_reads,
    .read_count = sizeof viva_request_reads / sizeof viva_request_reads[0],
    .scratch_bytes = sizeof(viva_request_work),
};

const viva_parse_config *viva_request_read_config(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(viva_parse_config));
}

unsigned char *viva_request_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, VIVA_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool viva_request_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, VIVA_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
