#include <stddef.h>
#include <string.h>

#include "systems/money/books/view_pnl/src/view_pnl_glue.h"

static void view_pnl_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_answered event;
    memcpy(&event, payload, sizeof event);
    view_pnl_on_answered(view, head, &event, out);
}

static const ev_emit view_pnl_answered_emits[] = {
    {.kind = BOOKS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_pnl_handlers[] = {
    {.kind = BOOKS_ANSWERED_PNL, .least = sizeof(books_answered), .entry = &books_answered_pnl_entry,
     .handle = view_pnl_thunk_answered, .emits = view_pnl_answered_emits,
     .emit_count = sizeof view_pnl_answered_emits / sizeof view_pnl_answered_emits[0]},
};

static const ev_read view_pnl_reads[] = {
    {.selector = "books.months", .bytes = sizeof(monthend_months)},
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
    {.selector = "books.matches", .bytes = sizeof(recon_matches)},
    {.selector = "books.fiscal", .bytes = sizeof(fiscal_book)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
};

const ev_module view_pnl_module = {
    .name = "books.view_pnl",
    .handlers = view_pnl_handlers,
    .handler_count = sizeof view_pnl_handlers / sizeof view_pnl_handlers[0],
    .reads = view_pnl_reads,
    .read_count = sizeof view_pnl_reads / sizeof view_pnl_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_pnl_scratch),
};

unsigned char *view_pnl_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const monthend_months *view_pnl_read_months(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(monthend_months));
}

const bankbook_book *view_pnl_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(bankbook_book));
}

const recon_matches *view_pnl_read_matches(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(recon_matches));
}

const fiscal_book *view_pnl_read_fiscal(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(fiscal_book));
}

const money_ledger_shared_ledger *view_pnl_read_ledger(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(money_ledger_shared_ledger));
}

const money_invoices_slice *view_pnl_read_invoices(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(money_invoices_slice));
}

const money_sales_shared_sales *view_pnl_read_sales(const ev_view *view) {
    return ev_view_state(view, 6, sizeof(money_sales_shared_sales));
}

const money_venue_venue *view_pnl_read_venue(const ev_view *view) {
    return ev_view_state(view, 7, sizeof(money_venue_venue));
}

const money_bank_bank *view_pnl_read_bank(const ev_view *view) {
    return ev_view_state(view, 8, sizeof(money_bank_bank));
}
