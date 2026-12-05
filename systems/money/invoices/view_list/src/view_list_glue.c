#include <stddef.h>
#include <string.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

static void view_list_thunk_answered_list(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    invoices_answered_list event;
    memcpy(&event, payload, sizeof event);
    view_list_on_answered_list(view, head, &event, out);
}

static const ev_emit view_list_answered_list_emits[] = {
    {.kind = INVOICES_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_list_handlers[] = {
    {.kind = INVOICES_ANSWERED_LIST, .least = sizeof(invoices_answered_list), .entry = &invoices_answered_list_entry,
     .handle = view_list_thunk_answered_list, .emits = view_list_answered_list_emits,
     .emit_count = sizeof view_list_answered_list_emits / sizeof view_list_answered_list_emits[0]},
};

static const ev_read view_list_reads[] = {
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
};

const ev_module view_list_module = {
    .name = "invoices.view_list",
    .handlers = view_list_handlers,
    .handler_count = sizeof view_list_handlers / sizeof view_list_handlers[0],
    .reads = view_list_reads,
    .read_count = sizeof view_list_reads / sizeof view_list_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_list_scratch),
};

unsigned char *view_list_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const money_invoices_slice *view_list_read_invoices(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_invoices_slice));
}

const money_ledger_shared_ledger *view_list_read_ledger(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_ledger_shared_ledger));
}

const money_bank_bank *view_list_read_bank(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_bank_bank));
}

const money_venue_venue *view_list_read_venue(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(money_venue_venue));
}
