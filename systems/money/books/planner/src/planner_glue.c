#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/planner/src/planner_glue.h"

enum {
    PLANNER_DRAFTED_MOST = PLANNER_RECORDS_MAX,
    PLANNER_MATCH_MOST = 2 * PLANNER_EACH_MAX,
    PLANNER_LINKS_MOST = RULES_PLAN_MAX
};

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

typedef struct {
    const void *fixed;
    uint32_t fixed_bytes;
    uint32_t reserved;
    core_str_t tail;
} planner_record;

static bool planner_put(ev_out *out, uint16_t kind, planner_record record) {
    uint32_t bytes = record.tail.ptr == NULL ? 0u : (uint32_t)record.tail.len;
    unsigned char *payload = ev_reserve(out, kind, record.fixed_bytes + bytes);
    if (payload == NULL) return false;
    memcpy(payload, record.fixed, record.fixed_bytes);
    if (bytes > 0u) memcpy(payload + record.fixed_bytes, record.tail.ptr, bytes);
    ev_commit(out);
    return true;
}

static planner_record planner_record_of(const void *fixed, uint32_t fixed_bytes, core_str_t tail) {
    planner_record record = {.fixed = fixed, .fixed_bytes = fixed_bytes, .reserved = 0, .tail = tail};
    return record;
}

static const core_str_t planner_no_tail = {NULL, 0};

bool planner_emit_member_added(ev_out *out, const books_recon_member_added *event, core_str_t note) {
    return planner_put(out, BOOKS_RECON_MEMBER_ADDED, planner_record_of(event, sizeof *event, note));
}

bool planner_emit_recon_rejected(ev_out *out, const books_recon_rejected *event) {
    return planner_put(out, BOOKS_RECON_REJECTED, planner_record_of(event, sizeof *event, planner_no_tail));
}

bool planner_emit_dissolved(ev_out *out, const books_recon_dissolved *event, core_str_t reason) {
    return planner_put(out, BOOKS_RECON_DISSOLVED, planner_record_of(event, sizeof *event, reason));
}

bool planner_emit_voided(ev_out *out, const books_bankbook_voided *event) {
    return planner_put(out, BOOKS_BANKBOOK_VOIDED, planner_record_of(event, sizeof *event, planner_no_tail));
}

bool planner_emit_bankbook_rejected(ev_out *out, const books_bankbook_rejected *event) {
    return planner_put(out, BOOKS_BANKBOOK_REJECTED, planner_record_of(event, sizeof *event, planner_no_tail));
}

bool planner_emit_set_payment(ev_out *out, const invoices_set_payment *event, core_str_t note) {
    return planner_put(out, INVOICES_SET_PAYMENT, planner_record_of(event, sizeof *event, note));
}

bool planner_emit_payment_marked(ev_out *out, const bank_payreq_payment_marked *event) {
    return planner_put(out, BANK_PAYREQ_PAYMENT_MARKED, planner_record_of(event, sizeof *event, planner_no_tail));
}

bool planner_emit_payreq_rejected(ev_out *out, const bank_payreq_rejected *event) {
    return planner_put(out, BANK_PAYREQ_REJECTED, planner_record_of(event, sizeof *event, planner_no_tail));
}

bool planner_emit_answered_match(ev_out *out, const books_answered *event, core_str_t text) {
    return planner_put(out, BOOKS_ANSWERED_MATCH, planner_record_of(event, sizeof *event, text));
}
