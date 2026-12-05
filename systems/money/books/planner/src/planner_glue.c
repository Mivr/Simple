#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/planner/src/planner_glue.h"

static void planner_thunk_apply(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_apply_suggestions event;
    memcpy(&event, payload, sizeof event);
    planner_on_apply(view, head, &event, out);
}

static void planner_thunk_match(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_match event;
    memcpy(&event, payload, sizeof event);
    planner_on_match(view, head, &event, out);
}

static void planner_thunk_unmatch(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                  ev_out *out) {
    books_unmatch event;
    memcpy(&event, payload, sizeof event);
    planner_on_unmatch(view, head, &event, out);
}

static void planner_thunk_void(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_void event;
    memcpy(&event, payload, sizeof event);
    planner_on_void(view, head, &event, out);
}

static const ev_emit planner_apply_emits[] = {
    {.kind = BOOKS_RECON_MEMBER_ADDED, .most = PLANNER_DRAFTED_MOST, .entry = &books_recon_member_added_entry},
    {.kind = BOOKS_RECON_REJECTED, .most = PLANNER_DRAFTED_MOST, .entry = &books_recon_rejected_entry},
    {.kind = INVOICES_SET_PAYMENT, .most = PLANNER_DRAFTED_MOST, .entry = &invoices_set_payment_entry},
    {.kind = BANK_PAYREQ_PAYMENT_MARKED, .most = PLANNER_DRAFTED_MOST, .entry = &bank_payreq_payment_marked_entry},
    {.kind = BANK_PAYREQ_REJECTED, .most = PLANNER_DRAFTED_MOST, .entry = &bank_payreq_rejected_entry},
    {.kind = BOOKS_ANSWERED_MATCH, .most = 1, .entry = &books_answered_match_entry},
};

static const ev_emit planner_match_emits[] = {
    {.kind = BOOKS_RECON_MEMBER_ADDED, .most = PLANNER_MATCH_MOST, .entry = &books_recon_member_added_entry},
    {.kind = BOOKS_RECON_REJECTED, .most = 1, .entry = &books_recon_rejected_entry},
    {.kind = INVOICES_SET_PAYMENT, .most = PLANNER_LINKS_MOST, .entry = &invoices_set_payment_entry},
    {.kind = BANK_PAYREQ_PAYMENT_MARKED, .most = PLANNER_LINKS_MOST, .entry = &bank_payreq_payment_marked_entry},
    {.kind = BANK_PAYREQ_REJECTED, .most = PLANNER_LINKS_MOST, .entry = &bank_payreq_rejected_entry},
    {.kind = BOOKS_ANSWERED_MATCH, .most = 1, .entry = &books_answered_match_entry},
};

static const ev_emit planner_unmatch_emits[] = {
    {.kind = BOOKS_RECON_DISSOLVED, .most = 1, .entry = &books_recon_dissolved_entry},
    {.kind = BOOKS_RECON_REJECTED, .most = 1, .entry = &books_recon_rejected_entry},
    {.kind = INVOICES_SET_PAYMENT, .most = PLANNER_LINKS_MOST, .entry = &invoices_set_payment_entry},
    {.kind = BOOKS_ANSWERED_MATCH, .most = 1, .entry = &books_answered_match_entry},
};

static const ev_emit planner_void_emits[] = {
    {.kind = BOOKS_BANKBOOK_VOIDED, .most = 1, .entry = &books_bankbook_voided_entry},
    {.kind = BOOKS_BANKBOOK_REJECTED, .most = 1, .entry = &books_bankbook_rejected_entry},
    {.kind = BOOKS_ANSWERED_MATCH, .most = 1, .entry = &books_answered_match_entry},
};

static const ev_handler planner_handlers[] = {
    {.kind = BOOKS_APPLY_SUGGESTIONS, .least = sizeof(books_apply_suggestions), .entry = &books_apply_suggestions_entry,
     .handle = planner_thunk_apply, .emits = planner_apply_emits,
     .emit_count = sizeof planner_apply_emits / sizeof planner_apply_emits[0]},
    {.kind = BOOKS_MATCH, .least = sizeof(books_match), .entry = &books_match_entry, .handle = planner_thunk_match,
     .emits = planner_match_emits, .emit_count = sizeof planner_match_emits / sizeof planner_match_emits[0]},
    {.kind = BOOKS_UNMATCH, .least = sizeof(books_unmatch), .entry = &books_unmatch_entry,
     .handle = planner_thunk_unmatch, .emits = planner_unmatch_emits,
     .emit_count = sizeof planner_unmatch_emits / sizeof planner_unmatch_emits[0]},
    {.kind = BOOKS_VOID, .least = sizeof(books_void), .entry = &books_void_entry, .handle = planner_thunk_void,
     .emits = planner_void_emits, .emit_count = sizeof planner_void_emits / sizeof planner_void_emits[0]},
};

static const ev_read planner_reads[] = {
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
    {.selector = "books.matches", .bytes = sizeof(recon_matches)},
    {.selector = "books.months", .bytes = sizeof(monthend_months)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
};

const ev_module planner_module = {
    .name = "books.planner",
    .handlers = planner_handlers,
    .handler_count = sizeof planner_handlers / sizeof planner_handlers[0],
    .reads = planner_reads,
    .read_count = sizeof planner_reads / sizeof planner_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(planner_scratch),
};

const bankbook_book *planner_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(bankbook_book));
}

const recon_matches *planner_read_matches(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(recon_matches));
}

const monthend_months *planner_read_months(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(monthend_months));
}

const money_ledger_shared_ledger *planner_read_ledger(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(money_ledger_shared_ledger));
}

const money_invoices_slice *planner_read_invoices(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(money_invoices_slice));
}

const money_bank_bank *planner_read_bank(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(money_bank_bank));
}

bool planner_emit_recon_rejected(ev_out *out, const books_recon_rejected *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_RECON_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool planner_emit_voided(ev_out *out, const books_bankbook_voided *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_BANKBOOK_VOIDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool planner_emit_bankbook_rejected(ev_out *out, const books_bankbook_rejected *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_BANKBOOK_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool planner_emit_payment_marked(ev_out *out, const bank_payreq_payment_marked *event) {
    unsigned char *payload = ev_reserve(out, BANK_PAYREQ_PAYMENT_MARKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool planner_emit_payreq_rejected(ev_out *out, const bank_payreq_rejected *event) {
    unsigned char *payload = ev_reserve(out, BANK_PAYREQ_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *planner_emit_member_added(ev_out *out, const books_recon_member_added *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_RECON_MEMBER_ADDED, PLANNER_MEMBER_ADDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *planner_emit_dissolved(ev_out *out, const books_recon_dissolved *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_RECON_DISSOLVED, PLANNER_DISSOLVED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *planner_emit_set_payment(ev_out *out, const invoices_set_payment *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_SET_PAYMENT, PLANNER_SET_PAYMENT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *planner_emit_answered_match(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_MATCH, PLANNER_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
