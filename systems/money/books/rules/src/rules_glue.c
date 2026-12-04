#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/rules/src/rules_glue.h"

static void rules_thunk_suggest(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_suggest event;
    memcpy(&event, payload, sizeof event);
    rules_on_suggest(view, head, &event, out);
}

static const ev_emit rules_suggest_emits[] = {
    {.kind = BOOKS_ANSWERED_MATCH, .most = 1, .entry = &books_answered_match_entry},
};

static const ev_handler rules_handlers[] = {
    {.kind = BOOKS_SUGGEST, .least = sizeof(books_suggest), .entry = &books_suggest_entry,
     .handle = rules_thunk_suggest, .emits = rules_suggest_emits,
     .emit_count = sizeof rules_suggest_emits / sizeof rules_suggest_emits[0]},
};

static const ev_read rules_reads[] = {
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
    {.selector = "books.matches", .bytes = sizeof(recon_matches)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
};

const ev_module rules_module = {
    .name = "books.rules",
    .handlers = rules_handlers,
    .handler_count = sizeof rules_handlers / sizeof rules_handlers[0],
    .reads = rules_reads,
    .read_count = sizeof rules_reads / sizeof rules_reads[0],
    .state_bytes = 0,
    .scratch_bytes = 0,
};

const bankbook_book *rules_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(bankbook_book));
}

const recon_matches *rules_read_matches(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(recon_matches));
}

const money_ledger_shared_ledger *rules_read_ledger(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_ledger_shared_ledger));
}

const money_invoices_slice *rules_read_invoices(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(money_invoices_slice));
}

const money_bank_bank *rules_read_bank(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(money_bank_bank));
}

unsigned char *rules_emit_answered_match(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_MATCH, RULES_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
