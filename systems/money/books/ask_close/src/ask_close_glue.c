#include <stddef.h>
#include <string.h>

#include "systems/money/books/ask_close/src/ask_close_glue.h"

static void ask_close_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    ask_close_on_call_asked(view, head, &event, out);
}

static const ev_emit ask_close_call_asked_emits[] = {
    {.kind = BOOKS_MONTHEND_CONFIRM, .most = 1, .entry = &books_monthend_confirm_entry},
    {.kind = BOOKS_MONTHEND_SET_DEVICE, .most = 1, .entry = &books_monthend_set_device_entry},
    {.kind = BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT, .most = 1, .entry = &books_monthend_submit_fiscal_report_entry},
    {.kind = BOOKS_MONTHEND_SET_SUPPLIER_CLASS, .most = 1, .entry = &books_monthend_set_supplier_class_entry},
    {.kind = BOOKS_MONTHEND_CLOSE, .most = 1, .entry = &books_monthend_close_entry},
    {.kind = BOOKS_MONTHEND_REOPEN, .most = 1, .entry = &books_monthend_reopen_entry},
    {.kind = BOOKS_ANSWERED_STATUS, .most = 1, .entry = &books_answered_status_entry},
    {.kind = BOOKS_ANSWERED_PNL, .most = 1, .entry = &books_answered_pnl_entry},
    {.kind = BOOKS_ANSWERED_DEVICES, .most = 1, .entry = &books_answered_devices_entry},
    {.kind = BOOKS_ANSWERED_EXPORT, .most = 1, .entry = &books_answered_export_entry},
};

static const ev_handler ask_close_handlers[] = {
    {.kind = BOOKS_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = ask_close_thunk_call_asked, .emits = ask_close_call_asked_emits,
     .emit_count = sizeof ask_close_call_asked_emits / sizeof ask_close_call_asked_emits[0]},
};

static const ev_read ask_close_reads[] = {
    {.selector = "books.months", .bytes = sizeof(monthend_months)},
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
    {.selector = "books.fiscal", .bytes = sizeof(fiscal_book)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
};

const ev_module ask_close_module = {
    .name = "books.ask_close",
    .handlers = ask_close_handlers,
    .handler_count = sizeof ask_close_handlers / sizeof ask_close_handlers[0],
    .reads = ask_close_reads,
    .read_count = sizeof ask_close_reads / sizeof ask_close_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(ask_close_scratch),
};

const monthend_months *ask_close_read_months(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(monthend_months));
}

const bankbook_book *ask_close_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(bankbook_book));
}

const fiscal_book *ask_close_read_fiscal(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(fiscal_book));
}

const money_invoices_slice *ask_close_read_invoices(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(money_invoices_slice));
}

bool ask_close_emit_books_monthend_confirm(ev_out *out, const books_monthend_confirm *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_CONFIRM, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool ask_close_emit_books_monthend_set_device(ev_out *out, const books_monthend_set_device *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_SET_DEVICE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool ask_close_emit_books_monthend_submit_fiscal_report(ev_out *out, const books_monthend_submit_fiscal_report *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool ask_close_emit_books_monthend_set_supplier_class(ev_out *out, const books_monthend_set_supplier_class *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_SET_SUPPLIER_CLASS, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool ask_close_emit_books_monthend_close(ev_out *out, const books_monthend_close *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_CLOSE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool ask_close_emit_books_monthend_reopen(ev_out *out, const books_monthend_reopen *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_REOPEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *ask_close_emit_books_answered_status(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_STATUS, ASK_CLOSE_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_close_emit_books_answered_pnl(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_PNL, ASK_CLOSE_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_close_emit_books_answered_devices(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_DEVICES, ASK_CLOSE_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_close_emit_books_answered_export(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_EXPORT, ASK_CLOSE_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
