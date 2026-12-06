#include <stddef.h>
#include <string.h>

#include "systems/money/bank/view_requests/src/view_requests_glue.h"

static void view_requests_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_answered_requests event;
    memcpy(&event, payload, sizeof event);
    view_requests_on_answered(view, head, &event, out);
}

static const ev_emit view_requests_answered_emits[] = {
    {.kind = BANK_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_requests_handlers[] = {
    {.kind = BANK_ANSWERED_REQUESTS, .least = sizeof(bank_answered_requests), .entry = &bank_answered_requests_entry,
     .handle = view_requests_thunk_answered, .emits = view_requests_answered_emits,
     .emit_count = sizeof view_requests_answered_emits / sizeof view_requests_answered_emits[0]},
};

static const ev_read view_requests_reads[] = {
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
    {.selector = "bank.wallet", .bytes = sizeof(wallet_book)},
    {.selector = "bank.payreq_reasons", .bytes = sizeof(payreq_reasons)},
};

const ev_module view_requests_module = {
    .name = "bank.view_requests",
    .handlers = view_requests_handlers,
    .handler_count = sizeof view_requests_handlers / sizeof view_requests_handlers[0],
    .reads = view_requests_reads,
    .read_count = sizeof view_requests_reads / sizeof view_requests_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_requests_scratch),
};

unsigned char *view_requests_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BANK_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const money_bank_bank *view_requests_read_bank(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_bank_bank));
}

const money_invoices_slice *view_requests_read_invoices(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_invoices_slice));
}

const money_venue_venue *view_requests_read_venue(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_venue_venue));
}

const wallet_book *view_requests_read_wallet(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(wallet_book));
}

const payreq_reasons *view_requests_read_reasons(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(payreq_reasons));
}
