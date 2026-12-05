#include <stddef.h>
#include <string.h>

#include "systems/money/books/view_status/src/view_status_glue.h"

static void view_status_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_answered event;
    memcpy(&event, payload, sizeof event);
    view_status_on_answered(view, head, &event, out);
}

static const ev_emit view_status_answered_emits[] = {
    {.kind = BOOKS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_status_handlers[] = {
    {.kind = BOOKS_ANSWERED_STATUS, .least = sizeof(books_answered), .entry = &books_answered_status_entry,
     .handle = view_status_thunk_answered, .emits = view_status_answered_emits,
     .emit_count = sizeof view_status_answered_emits / sizeof view_status_answered_emits[0]},
};

static const ev_read view_status_reads[] = {
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
    {.selector = "books.months", .bytes = sizeof(monthend_months)},
    {.selector = "books.matches", .bytes = sizeof(recon_matches)},
    {.selector = "books.fiscal", .bytes = sizeof(fiscal_book)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
};

const ev_module view_status_module = {
    .name = "books.view_status",
    .handlers = view_status_handlers,
    .handler_count = sizeof view_status_handlers / sizeof view_status_handlers[0],
    .reads = view_status_reads,
    .read_count = sizeof view_status_reads / sizeof view_status_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_status_scratch),
};

unsigned char *view_status_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const bankbook_book *view_status_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(bankbook_book));
}

const monthend_months *view_status_read_months(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(monthend_months));
}

const recon_matches *view_status_read_matches(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(recon_matches));
}

const fiscal_book *view_status_read_fiscal(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(fiscal_book));
}

const money_ledger_shared_ledger *view_status_read_ledger(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(money_ledger_shared_ledger));
}

const money_invoices_slice *view_status_read_invoices(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(money_invoices_slice));
}

const money_sales_shared_sales *view_status_read_sales(const ev_view *view) {
    return ev_view_state(view, 6, sizeof(money_sales_shared_sales));
}

const money_venue_venue *view_status_read_venue(const ev_view *view) {
    return ev_view_state(view, 7, sizeof(money_venue_venue));
}
