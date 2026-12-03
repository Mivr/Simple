#include <stddef.h>
#include <string.h>

#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

static void view_cash_write_thunk_answered_cash_write(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    money_answered_cash_write event;
    memcpy(&event, payload, sizeof event);
    view_cash_write_on_answered_cash_write(view, head, &event, out);
}

static const ev_emit view_cash_write_answered_emits[] = {
    {.kind = MONEY_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_cash_write_handlers[] = {
    {.kind = MONEY_ANSWERED_CASH_WRITE, .least = sizeof(money_answered_cash_write),
     .entry = &money_answered_cash_write_entry, .handle = view_cash_write_thunk_answered_cash_write,
     .emits = view_cash_write_answered_emits,
     .emit_count = sizeof view_cash_write_answered_emits / sizeof view_cash_write_answered_emits[0]},
};

static const ev_read view_cash_write_reads[] = {
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
};

const ev_module view_cash_write_module = {
    .name = "money.view_cash_write",
    .handlers = view_cash_write_handlers,
    .handler_count = sizeof view_cash_write_handlers / sizeof view_cash_write_handlers[0],
    .reads = view_cash_write_reads,
    .read_count = sizeof view_cash_write_reads / sizeof view_cash_write_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_cash_write_scratch),
};

unsigned char *view_cash_write_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const money_ledger_shared_ledger *view_cash_write_read_ledger_shared(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_ledger_shared_ledger));
}

const money_sales_shared_sales *view_cash_write_read_sales_shared(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_sales_shared_sales));
}

const money_venue_venue *view_cash_write_read_venue(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_venue_venue));
}
