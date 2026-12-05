#include <stddef.h>
#include <string.h>

#include "systems/money/books/ask_match/src/ask_match_glue.h"

static void ask_match_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    ask_match_on_call_asked(view, head, &event, out);
}

static const ev_emit ask_match_call_asked_emits[] = {
    {.kind = BOOKS_SUGGEST, .most = 1, .entry = &books_suggest_entry},
    {.kind = BOOKS_APPLY_SUGGESTIONS, .most = 1, .entry = &books_apply_suggestions_entry},
    {.kind = BOOKS_MATCH, .most = 1, .entry = &books_match_entry},
    {.kind = BOOKS_UNMATCH, .most = 1, .entry = &books_unmatch_entry},
    {.kind = BOOKS_VOID, .most = 1, .entry = &books_void_entry},
    {.kind = BOOKS_ANSWERED_MATCH, .most = 1, .entry = &books_answered_match_entry},
};

static const ev_handler ask_match_handlers[] = {
    {.kind = BOOKS_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = ask_match_thunk_call_asked, .emits = ask_match_call_asked_emits,
     .emit_count = sizeof ask_match_call_asked_emits / sizeof ask_match_call_asked_emits[0]},
};

static const ev_read ask_match_reads[] = {
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
    {.selector = "books.matches", .bytes = sizeof(recon_matches)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
};

const ev_module ask_match_module = {
    .name = "books.ask_match",
    .handlers = ask_match_handlers,
    .handler_count = sizeof ask_match_handlers / sizeof ask_match_handlers[0],
    .reads = ask_match_reads,
    .read_count = sizeof ask_match_reads / sizeof ask_match_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(ask_match_scratch),
};

bool ask_match_emit_books_suggest(ev_out *out, const books_suggest *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_SUGGEST, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool ask_match_emit_books_apply_suggestions(ev_out *out, const books_apply_suggestions *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_APPLY_SUGGESTIONS, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *ask_match_emit_books_match(ev_out *out, const books_match *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_MATCH, ASK_MATCH_FIXED_MATCH + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_match_emit_books_unmatch(ev_out *out, const books_unmatch *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_UNMATCH, ASK_MATCH_FIXED_UNMATCH + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool ask_match_emit_books_void(ev_out *out, const books_void *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_VOID, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *ask_match_emit_books_answered_match(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_MATCH, ASK_MATCH_FIXED_ANSWERED + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const bankbook_book *ask_match_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(bankbook_book));
}

const recon_matches *ask_match_read_matches(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(recon_matches));
}

const money_ledger_shared_ledger *ask_match_read_ledger(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_ledger_shared_ledger));
}

const money_invoices_slice *ask_match_read_invoices(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(money_invoices_slice));
}

const money_bank_bank *ask_match_read_bank(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(money_bank_bank));
}

const money_venue_venue *ask_match_read_venue(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(money_venue_venue));
}
