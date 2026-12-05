#include <stddef.h>
#include <string.h>

#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

static void invoices_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    invoices_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit invoices_ask_call_asked_emits[] = {
    {.kind = INVOICES_SUBMIT_FILE, .most = 1, .entry = &invoices_submit_file_entry},
    {.kind = INVOICES_SUBMIT_READING, .most = 1, .entry = &invoices_submit_reading_entry},
    {.kind = INVOICES_CORRECT, .most = 1, .entry = &invoices_correct_entry},
    {.kind = INVOICES_LINK_PAYMENT, .most = 1, .entry = &invoices_link_payment_entry},
    {.kind = INVOICES_UNLINK_PAYMENT, .most = 1, .entry = &invoices_unlink_payment_entry},
    {.kind = INVOICES_MARK_NOT_INVOICE, .most = 1, .entry = &invoices_mark_not_invoice_entry},
    {.kind = INVOICES_ANSWERED_FILES, .most = 1, .entry = &invoices_answered_files_entry},
    {.kind = INVOICES_ANSWERED_LIST, .most = 1, .entry = &invoices_answered_list_entry},
};

static const ev_handler invoices_ask_handlers[] = {
    {.kind = INVOICES_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = invoices_ask_thunk_call_asked, .emits = invoices_ask_call_asked_emits,
     .emit_count = sizeof invoices_ask_call_asked_emits / sizeof invoices_ask_call_asked_emits[0]},
};

static const ev_read invoices_ask_reads[] = {
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
};

const ev_module invoices_ask_module = {
    .name = "invoices.ask",
    .handlers = invoices_ask_handlers,
    .handler_count = sizeof invoices_ask_handlers / sizeof invoices_ask_handlers[0],
    .reads = invoices_ask_reads,
    .read_count = sizeof invoices_ask_reads / sizeof invoices_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(invoices_ask_scratch),
};

unsigned char *invoices_ask_emit_invoices_submit_file(ev_out *out, const invoices_submit_file *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_SUBMIT_FILE, INVOICES_ASK_FIXED_SUBMIT_FILE + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *invoices_ask_emit_invoices_submit_reading(ev_out *out, const invoices_submit_reading *event,
                                                         uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_SUBMIT_READING, INVOICES_ASK_FIXED_SUBMIT_READING + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *invoices_ask_emit_invoices_correct(ev_out *out, const invoices_correct *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_CORRECT, INVOICES_ASK_FIXED_CORRECT + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *invoices_ask_emit_invoices_link_payment(ev_out *out, const invoices_link_payment *event,
                                                       uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_LINK_PAYMENT, INVOICES_ASK_FIXED_LINK_PAYMENT + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool invoices_ask_emit_invoices_unlink_payment(ev_out *out, const invoices_unlink_payment *event) {
    unsigned char *payload = ev_reserve(out, INVOICES_UNLINK_PAYMENT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *invoices_ask_emit_invoices_mark_not_invoice(ev_out *out, const invoices_mark_not_invoice *event,
                                                           uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_MARK_NOT_INVOICE, INVOICES_ASK_FIXED_MARK_NOT_INVOICE + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *invoices_ask_emit_invoices_answered_files(ev_out *out, const invoices_answered_files *event,
                                                         uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_ANSWERED_FILES, INVOICES_ASK_FIXED_ANSWERED_FILES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *invoices_ask_emit_invoices_answered_list(ev_out *out, const invoices_answered_list *event,
                                                        uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_ANSWERED_LIST, INVOICES_ASK_FIXED_ANSWERED_LIST + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const money_invoices_slice *invoices_ask_read_invoices(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_invoices_slice));
}

const money_ledger_shared_ledger *invoices_ask_read_ledger(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_ledger_shared_ledger));
}
