#include <stddef.h>
#include <string.h>

#include "systems/money/money/view_money/src/view_money_glue.h"

static void view_money_thunk_answered_money(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    money_answered_money event;
    memcpy(&event, payload, sizeof event);
    view_money_on_answered_money(view, head, &event, out);
}

static const ev_emit view_money_answered_money_emits[] = {
    {.kind = MONEY_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_money_handlers[] = {
    {.kind = MONEY_ANSWERED_MONEY, .least = sizeof(money_answered_money), .entry = &money_answered_money_entry,
     .handle = view_money_thunk_answered_money, .emits = view_money_answered_money_emits,
     .emit_count = sizeof view_money_answered_money_emits / sizeof view_money_answered_money_emits[0]},
};

static const ev_read view_money_reads[] = {
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
    {.selector = "money.forecast", .bytes = sizeof(forecast_nights)},
};

const ev_module view_money_module = {
    .name = "money.view_money",
    .handlers = view_money_handlers,
    .handler_count = sizeof view_money_handlers / sizeof view_money_handlers[0],
    .reads = view_money_reads,
    .read_count = sizeof view_money_reads / sizeof view_money_reads[0],
    .state_bytes = 0,
    .scratch_bytes = 0,
};

unsigned char *view_money_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const money_sales_shared_sales *view_money_read_sales(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_sales_shared_sales));
}

const money_venue_venue *view_money_read_venue(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_venue_venue));
}

const forecast_nights *view_money_read_forecasts(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(forecast_nights));
}
