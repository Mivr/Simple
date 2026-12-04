#include <stddef.h>
#include <string.h>

#include "systems/money/bank/bank_ask/src/bank_ask_glue.h"

static void bank_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    bank_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit bank_ask_call_asked_emits[] = {
    {.kind = BANK_PAYREQ_REQUEST, .most = 1, .entry = &bank_payreq_request_entry},
    {.kind = BANK_PAYREQ_MARK_PAID, .most = 1, .entry = &bank_payreq_mark_paid_entry},
    {.kind = BANK_PAYREQ_CANCEL, .most = 1, .entry = &bank_payreq_cancel_entry},
    {.kind = BANK_ANSWERED_CARD, .most = 1, .entry = &bank_answered_card_entry},
    {.kind = BANK_ANSWERED_REQUESTS, .most = 1, .entry = &bank_answered_requests_entry},
};

static const ev_handler bank_ask_handlers[] = {
    {.kind = BANK_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = bank_ask_thunk_call_asked, .emits = bank_ask_call_asked_emits,
     .emit_count = sizeof bank_ask_call_asked_emits / sizeof bank_ask_call_asked_emits[0]},
};

static const ev_read bank_ask_reads[] = {
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "bank.wallet", .bytes = sizeof(wallet_book)},
};

const ev_module bank_ask_module = {
    .name = "bank.ask",
    .handlers = bank_ask_handlers,
    .handler_count = sizeof bank_ask_handlers / sizeof bank_ask_handlers[0],
    .reads = bank_ask_reads,
    .read_count = sizeof bank_ask_reads / sizeof bank_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(bank_ask_scratch),
};

const money_bank_bank *bank_ask_read_bank(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_bank_bank));
}

const money_invoices_slice *bank_ask_read_invoices(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_invoices_slice));
}

const money_ledger_shared_ledger *bank_ask_read_ledger(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_ledger_shared_ledger));
}

const wallet_book *bank_ask_read_wallet(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(wallet_book));
}

unsigned char *bank_ask_emit_bank_answered_card(ev_out *out, const bank_answered_card *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BANK_ANSWERED_CARD, BANK_ASK_CARD_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *bank_ask_emit_bank_answered_requests(ev_out *out, const bank_answered_requests *event,
                                                    uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BANK_ANSWERED_REQUESTS, BANK_ASK_REQUESTS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *bank_ask_emit_bank_payreq_request(ev_out *out, const bank_payreq_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BANK_PAYREQ_REQUEST, BANK_ASK_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool bank_ask_emit_bank_payreq_mark_paid(ev_out *out, const bank_payreq_mark_paid *event) {
    unsigned char *payload = ev_reserve(out, BANK_PAYREQ_MARK_PAID, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool bank_ask_emit_bank_payreq_cancel(ev_out *out, const bank_payreq_cancel *event) {
    unsigned char *payload = ev_reserve(out, BANK_PAYREQ_CANCEL, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
