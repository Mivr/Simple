#include <stddef.h>
#include <string.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static void view_match_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_answered event;
    memcpy(&event, payload, sizeof event);
    view_match_on_answered(view, head, &event, out);
}

static const ev_emit view_match_answered_emits[] = {
    {.kind = BOOKS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_match_handlers[] = {
    {.kind = BOOKS_ANSWERED_MATCH, .least = sizeof(books_answered), .entry = &books_answered_match_entry,
     .handle = view_match_thunk_answered, .emits = view_match_answered_emits,
     .emit_count = sizeof view_match_answered_emits / sizeof view_match_answered_emits[0]},
};

static const ev_read view_match_reads_table[] = {
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
    {.selector = "books.matches", .bytes = sizeof(recon_matches)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
};

const ev_module view_match_module = {
    .name = "books.view_match",
    .handlers = view_match_handlers,
    .handler_count = sizeof view_match_handlers / sizeof view_match_handlers[0],
    .reads = view_match_reads_table,
    .read_count = sizeof view_match_reads_table / sizeof view_match_reads_table[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_match_scratch),
};

unsigned char *view_match_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const bankbook_book *view_match_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(bankbook_book));
}

const recon_matches *view_match_read_matches(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(recon_matches));
}

const money_ledger_shared_ledger *view_match_read_ledger(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_ledger_shared_ledger));
}

const money_invoices_slice *view_match_read_invoices(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(money_invoices_slice));
}

const money_bank_bank *view_match_read_bank(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(money_bank_bank));
}

const money_venue_venue *view_match_read_venue(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(money_venue_venue));
}
