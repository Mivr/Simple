#include <stddef.h>
#include <string.h>

#include "systems/money/money/ask_money/src/ask_money_glue.h"

static void ask_money_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    ask_money_on_call_asked(view, head, &event, out);
}

static const ev_emit ask_money_call_asked_emits[] = {
    {.kind = MONEY_FORECAST_PUT, .most = 1, .entry = &money_forecast_put_entry},
    {.kind = MONEY_ANSWERED_MONEY, .most = 1, .entry = &money_answered_money_entry},
};

static const ev_handler ask_money_handlers[] = {
    {.kind = MONEY_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = ask_money_thunk_call_asked, .emits = ask_money_call_asked_emits,
     .emit_count = sizeof ask_money_call_asked_emits / sizeof ask_money_call_asked_emits[0]},
};

static const ev_read ask_money_reads[] = {
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
};

const ev_module ask_money_module = {
    .name = "money.ask_money",
    .handlers = ask_money_handlers,
    .handler_count = sizeof ask_money_handlers / sizeof ask_money_handlers[0],
    .reads = ask_money_reads,
    .read_count = sizeof ask_money_reads / sizeof ask_money_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(ask_money_scratch),
};

unsigned char *ask_money_emit_money_answered_money(ev_out *out, const money_answered_money *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_ANSWERED_MONEY, MONEY_ANSWERED_MONEY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool ask_money_emit_money_forecast_put(ev_out *out, const money_forecast_put *event) {
    unsigned char *payload = ev_reserve(out, MONEY_FORECAST_PUT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

const money_venue_venue *ask_money_read_venue(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_venue_venue));
}
