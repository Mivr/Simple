#include <stddef.h>
#include <string.h>

#include "systems/outside/sync/sync_ask/src/sync_ask_glue.h"

static void sync_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    sync_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit sync_ask_call_asked_emits[] = {
    {.kind = SYNC_RUN_WANTED, .most = 3, .entry = &sync_run_wanted_entry},
    {.kind = SYNC_SIGNIN_FETCH_NOW, .most = 1, .entry = &signin_fetch_now_entry},
    {.kind = SYNC_ANSWERED, .most = 1, .entry = &sync_answered_entry},
};

static const ev_handler sync_ask_handlers[] = {
    {.kind = SYNC_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = sync_ask_thunk_call_asked, .emits = sync_ask_call_asked_emits,
     .emit_count = sizeof sync_ask_call_asked_emits / sizeof sync_ask_call_asked_emits[0]},
};

const ev_module sync_ask_module = {
    .name = "sync.ask",
    .handlers = sync_ask_handlers,
    .handler_count = sizeof sync_ask_handlers / sizeof sync_ask_handlers[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(sync_ask_scratch),
};

bool sync_ask_emit_sync_run_wanted(ev_out *out, const sync_run_wanted *event) {
    unsigned char *payload = ev_reserve(out, SYNC_RUN_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool sync_ask_emit_signin_fetch_now(ev_out *out, const signin_fetch_now *event) {
    unsigned char *payload = ev_reserve(out, SYNC_SIGNIN_FETCH_NOW, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *sync_ask_emit_sync_answered(ev_out *out, const sync_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SYNC_ANSWERED, SYNC_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
