#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/invoices/src/invoices_glue.h"

static void invoices_thunk_submit_file(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    invoices_submit_file event;
    memcpy(&event, payload, sizeof event);
    invoices_on_submit_file(view, head, &event, out);
}

static void invoices_thunk_submit_reading(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    invoices_submit_reading event;
    memcpy(&event, payload, sizeof event);
    invoices_on_submit_reading(view, head, &event, out);
}

static void invoices_thunk_correct(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    invoices_correct event;
    memcpy(&event, payload, sizeof event);
    invoices_on_correct(view, head, &event, out);
}

static void invoices_thunk_link_payment(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    invoices_link_payment event;
    memcpy(&event, payload, sizeof event);
    invoices_on_link_payment(view, head, &event, out);
}

static void invoices_thunk_unlink_payment(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    invoices_unlink_payment event;
    memcpy(&event, payload, sizeof event);
    invoices_on_unlink_payment(view, head, &event, out);
}

static void invoices_thunk_mark_not_invoice(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    invoices_mark_not_invoice event;
    memcpy(&event, payload, sizeof event);
    invoices_on_mark_not_invoice(view, head, &event, out);
}

static void invoices_thunk_set_payment(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    invoices_set_payment event;
    memcpy(&event, payload, sizeof event);
    invoices_on_set_payment(view, head, &event, out);
}

static const ev_emit invoices_submit_file_emits[] = {
    {.kind = INVOICES_FILE_ADDED, .most = 1, .entry = &invoices_file_added_entry},
    {.kind = INVOICES_TEXT_SET, .most = 2, .entry = &invoices_text_set_entry},
    {.kind = INVOICES_REJECTED, .most = 1, .entry = &invoices_rejected_entry},
    {.kind = INVOICES_ANSWERED_FILES, .most = 1, .entry = &invoices_answered_files_entry},
};

static const ev_emit invoices_submit_reading_emits[] = {
    {.kind = INVOICES_READING_SET, .most = 1, .entry = &invoices_reading_set_entry},
    {.kind = INVOICES_REJECTED, .most = 1, .entry = &invoices_rejected_entry},
    {.kind = INVOICES_ANSWERED_FILES, .most = 1, .entry = &invoices_answered_files_entry},
};

static const ev_emit invoices_correct_emits[] = {
    {.kind = INVOICES_CORRECTED, .most = 1, .entry = &invoices_corrected_entry},
    {.kind = INVOICES_REJECTED, .most = 1, .entry = &invoices_rejected_entry},
    {.kind = INVOICES_ANSWERED_LIST, .most = 1, .entry = &invoices_answered_list_entry},
};

static const ev_emit invoices_link_payment_emits[] = {
    {.kind = INVOICES_PAYMENT_SET, .most = 1, .entry = &invoices_payment_set_entry},
    {.kind = INVOICES_REJECTED, .most = 1, .entry = &invoices_rejected_entry},
    {.kind = INVOICES_ANSWERED_LIST, .most = 1, .entry = &invoices_answered_list_entry},
};

static const ev_emit invoices_unlink_payment_emits[] = {
    {.kind = INVOICES_PAYMENT_SET, .most = 1, .entry = &invoices_payment_set_entry},
    {.kind = INVOICES_REJECTED, .most = 1, .entry = &invoices_rejected_entry},
    {.kind = INVOICES_ANSWERED_LIST, .most = 1, .entry = &invoices_answered_list_entry},
};

static const ev_emit invoices_mark_not_invoice_emits[] = {
    {.kind = INVOICES_MARKED, .most = 1, .entry = &invoices_marked_entry},
    {.kind = INVOICES_REJECTED, .most = 1, .entry = &invoices_rejected_entry},
    {.kind = INVOICES_ANSWERED_LIST, .most = 1, .entry = &invoices_answered_list_entry},
};

static const ev_emit invoices_set_payment_emits[] = {
    {.kind = INVOICES_PAYMENT_SET, .most = 1, .entry = &invoices_payment_set_entry},
    {.kind = INVOICES_REJECTED, .most = 1, .entry = &invoices_rejected_entry},
};

static const ev_handler invoices_handlers[] = {
    {.kind = INVOICES_SUBMIT_FILE, .least = sizeof(invoices_submit_file), .entry = &invoices_submit_file_entry,
     .handle = invoices_thunk_submit_file, .emits = invoices_submit_file_emits,
     .emit_count = sizeof invoices_submit_file_emits / sizeof invoices_submit_file_emits[0]},
    {.kind = INVOICES_SUBMIT_READING, .least = sizeof(invoices_submit_reading), .entry = &invoices_submit_reading_entry,
     .handle = invoices_thunk_submit_reading, .emits = invoices_submit_reading_emits,
     .emit_count = sizeof invoices_submit_reading_emits / sizeof invoices_submit_reading_emits[0]},
    {.kind = INVOICES_CORRECT, .least = sizeof(invoices_correct), .entry = &invoices_correct_entry,
     .handle = invoices_thunk_correct, .emits = invoices_correct_emits,
     .emit_count = sizeof invoices_correct_emits / sizeof invoices_correct_emits[0]},
    {.kind = INVOICES_LINK_PAYMENT, .least = sizeof(invoices_link_payment), .entry = &invoices_link_payment_entry,
     .handle = invoices_thunk_link_payment, .emits = invoices_link_payment_emits,
     .emit_count = sizeof invoices_link_payment_emits / sizeof invoices_link_payment_emits[0]},
    {.kind = INVOICES_UNLINK_PAYMENT, .least = sizeof(invoices_unlink_payment), .entry = &invoices_unlink_payment_entry,
     .handle = invoices_thunk_unlink_payment, .emits = invoices_unlink_payment_emits,
     .emit_count = sizeof invoices_unlink_payment_emits / sizeof invoices_unlink_payment_emits[0]},
    {.kind = INVOICES_MARK_NOT_INVOICE, .least = sizeof(invoices_mark_not_invoice), .entry = &invoices_mark_not_invoice_entry,
     .handle = invoices_thunk_mark_not_invoice, .emits = invoices_mark_not_invoice_emits,
     .emit_count = sizeof invoices_mark_not_invoice_emits / sizeof invoices_mark_not_invoice_emits[0]},
    {.kind = INVOICES_SET_PAYMENT, .least = sizeof(invoices_set_payment), .entry = &invoices_set_payment_entry,
     .handle = invoices_thunk_set_payment, .emits = invoices_set_payment_emits,
     .emit_count = sizeof invoices_set_payment_emits / sizeof invoices_set_payment_emits[0]},
};

static const ev_read invoices_reads[] = {
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
};

const ev_module invoices_module = {
    .name = "invoices.invoices",
    .handlers = invoices_handlers,
    .handler_count = sizeof invoices_handlers / sizeof invoices_handlers[0],
    .reads = invoices_reads,
    .read_count = sizeof invoices_reads / sizeof invoices_reads[0],
    .state_bytes = 0,
};

const money_invoices_slice *invoices_read_invoices(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_invoices_slice));
}

const money_ledger_shared_ledger *invoices_read_ledger(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_ledger_shared_ledger));
}

const money_bank_bank *invoices_read_bank(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_bank_bank));
}

unsigned char *invoices_emit_file_added(ev_out *out, const invoices_file_added *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_FILE_ADDED, INVOICES_FIXED_FILE_ADDED + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *invoices_emit_reading_set(ev_out *out, const invoices_reading_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_READING_SET, INVOICES_FIXED_READING_SET + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *invoices_emit_corrected(ev_out *out, const invoices_corrected *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_CORRECTED, INVOICES_FIXED_CORRECTED + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *invoices_emit_text_set(ev_out *out, const invoices_text_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_TEXT_SET, INVOICES_FIXED_TEXT_SET + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *invoices_emit_marked(ev_out *out, const invoices_marked *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_MARKED, INVOICES_FIXED_MARKED + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *invoices_emit_payment_set(ev_out *out, const invoices_payment_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_PAYMENT_SET, INVOICES_FIXED_PAYMENT_SET + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *invoices_emit_answered_files(ev_out *out, const invoices_answered_files *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_ANSWERED_FILES, INVOICES_FIXED_ANSWERED_FILES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool invoices_emit_rejected(ev_out *out, const invoices_rejected *event) {
    unsigned char *payload = ev_reserve(out, INVOICES_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool invoices_emit_answered_list(ev_out *out, const invoices_answered_list *event) {
    unsigned char *payload = ev_reserve(out, INVOICES_ANSWERED_LIST, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
