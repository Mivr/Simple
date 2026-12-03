#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthcheck/src/monthcheck_glue.h"

static void monthcheck_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_tick(view, head, &event, out);
}

static void monthcheck_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_step_refused(view, head, &event, out);
}

static void monthcheck_bank_thunk_account_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_bankbook_account_set event;
    memcpy(&event, payload, sizeof event);
    monthcheck_bank_on_account_set(state, head, &event);
}

static void monthcheck_bank_thunk_statement_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_bankbook_statement_set event;
    memcpy(&event, payload, sizeof event);
    monthcheck_bank_on_statement_set(state, head, &event);
}

static void monthcheck_bank_thunk_line_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_bankbook_line_set event;
    memcpy(&event, payload, sizeof event);
    monthcheck_bank_on_line_set(state, head, &event);
}

static void monthcheck_bank_thunk_voided(void *state, const ev_head *head, const unsigned char *payload) {
    books_bankbook_voided event;
    memcpy(&event, payload, sizeof event);
    monthcheck_bank_on_voided(state, head, &event);
}

static void monthcheck_months_thunk_marked(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_marked event;
    memcpy(&event, payload, sizeof event);
    monthcheck_months_on_marked(state, head, &event);
}

static void monthcheck_months_thunk_closed(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_closed event;
    memcpy(&event, payload, sizeof event);
    monthcheck_months_on_closed(state, head, &event);
}

static void monthcheck_months_thunk_reopened(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_reopened event;
    memcpy(&event, payload, sizeof event);
    monthcheck_months_on_reopened(state, head, &event);
}

static void monthcheck_raises_thunk_raise(void *state, const ev_head *head, const unsigned char *payload) {
    notify_raise event;
    memcpy(&event, payload, sizeof event);
    monthcheck_raises_on_raise(state, head, &event);
}

static void monthcheck_raises_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    monthcheck_raises_on_opened(state, head, &event);
}

static void monthcheck_raises_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    monthcheck_raises_on_rejected(state, head, &event);
}

static void monthcheck_raises_thunk_raise_refused(void *state, const ev_head *head, const unsigned char *payload) {
    books_raise_refused event;
    memcpy(&event, payload, sizeof event);
    monthcheck_raises_on_raise_refused(state, head, &event);
}

static const ev_entry *const monthcheck_slots[] = {&notify_raise_entry, &notify_opened_entry, &notify_rejected_entry};

static const ev_emit monthcheck_tick_emits[] = {
    {.kind = MONTHCHECK_SLOT_NOTIFY_RAISE, .most = 1, .entry = &notify_raise_entry},
};

static const ev_emit monthcheck_step_refused_emits[] = {
    {.kind = BOOKS_RAISE_REFUSED, .most = 1, .entry = &books_raise_refused_entry},
};

static const ev_handler monthcheck_handlers[] = {
    {.kind = BOOKS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = monthcheck_thunk_tick,
     .emits = monthcheck_tick_emits, .emit_count = sizeof monthcheck_tick_emits / sizeof monthcheck_tick_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = monthcheck_thunk_step_refused, .emits = monthcheck_step_refused_emits,
     .emit_count = sizeof monthcheck_step_refused_emits / sizeof monthcheck_step_refused_emits[0]},
};

static const ev_fold monthcheck_bank_folds[] = {
    {.kind = BOOKS_BANKBOOK_ACCOUNT_SET, .least = sizeof(books_bankbook_account_set), .entry = &books_bankbook_account_set_entry,
     .fold = monthcheck_bank_thunk_account_set},
    {.kind = BOOKS_BANKBOOK_STATEMENT_SET, .least = sizeof(books_bankbook_statement_set), .entry = &books_bankbook_statement_set_entry,
     .fold = monthcheck_bank_thunk_statement_set},
    {.kind = BOOKS_BANKBOOK_LINE_SET, .least = sizeof(books_bankbook_line_set), .entry = &books_bankbook_line_set_entry,
     .fold = monthcheck_bank_thunk_line_set},
    {.kind = BOOKS_BANKBOOK_VOIDED, .least = sizeof(books_bankbook_voided), .entry = &books_bankbook_voided_entry,
     .fold = monthcheck_bank_thunk_voided},
};

static const ev_fold monthcheck_months_folds[] = {
    {.kind = BOOKS_MONTHEND_MARKED, .least = sizeof(books_monthend_marked), .entry = &books_monthend_marked_entry,
     .fold = monthcheck_months_thunk_marked},
    {.kind = BOOKS_MONTHEND_CLOSED, .least = sizeof(books_monthend_closed), .entry = &books_monthend_closed_entry,
     .fold = monthcheck_months_thunk_closed},
    {.kind = BOOKS_MONTHEND_REOPENED, .least = sizeof(books_monthend_reopened), .entry = &books_monthend_reopened_entry,
     .fold = monthcheck_months_thunk_reopened},
};

static const ev_fold monthcheck_raises_folds[] = {
    {.kind = MONTHCHECK_SLOT_NOTIFY_RAISE, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .fold = monthcheck_raises_thunk_raise},
    {.kind = MONTHCHECK_SLOT_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .fold = monthcheck_raises_thunk_opened},
    {.kind = MONTHCHECK_SLOT_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .fold = monthcheck_raises_thunk_rejected},
    {.kind = BOOKS_RAISE_REFUSED, .least = sizeof(books_raise_refused), .entry = &books_raise_refused_entry,
     .fold = monthcheck_raises_thunk_raise_refused},
};

static const ev_selector monthcheck_selectors[] = {
    {.name = "books.monthcheck_bank", .offset = offsetof(monthcheck_state, bank), .bytes = sizeof(monthcheck_bank),
     .folds = monthcheck_bank_folds, .fold_count = sizeof monthcheck_bank_folds / sizeof monthcheck_bank_folds[0]},
    {.name = "books.monthcheck_months", .offset = offsetof(monthcheck_state, months), .bytes = sizeof(monthcheck_months),
     .folds = monthcheck_months_folds, .fold_count = sizeof monthcheck_months_folds / sizeof monthcheck_months_folds[0]},
    {.name = "books.monthcheck_raises", .offset = offsetof(monthcheck_state, raises), .bytes = sizeof(monthcheck_raises),
     .folds = monthcheck_raises_folds, .fold_count = sizeof monthcheck_raises_folds / sizeof monthcheck_raises_folds[0]},
};

static const ev_read monthcheck_reads[] = {
    {.selector = "books.monthcheck_bank", .bytes = sizeof(monthcheck_bank)},
    {.selector = "books.monthcheck_months", .bytes = sizeof(monthcheck_months)},
    {.selector = "books.monthcheck_raises", .bytes = sizeof(monthcheck_raises)},
    {.selector = "books.matches", .bytes = sizeof(recon_matches)},
    {.selector = "books.fiscal", .bytes = sizeof(fiscal_book)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
};

const ev_module monthcheck_module = {
    .name = "books.monthcheck",
    .handlers = monthcheck_handlers,
    .handler_count = sizeof monthcheck_handlers / sizeof monthcheck_handlers[0],
    .reads = monthcheck_reads,
    .read_count = sizeof monthcheck_reads / sizeof monthcheck_reads[0],
    .selectors = monthcheck_selectors,
    .selector_count = sizeof monthcheck_selectors / sizeof monthcheck_selectors[0],
    .slots = monthcheck_slots,
    .slot_count = sizeof monthcheck_slots / sizeof monthcheck_slots[0],
    .state_bytes = sizeof(monthcheck_state),
};

const monthcheck_bank *monthcheck_read_bank(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(monthcheck_bank));
}

const monthcheck_months *monthcheck_read_months(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(monthcheck_months));
}

const monthcheck_raises *monthcheck_read_raises(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(monthcheck_raises));
}

const recon_matches *monthcheck_read_matches(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(recon_matches));
}

const fiscal_book *monthcheck_read_fiscal(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(fiscal_book));
}

const money_ledger_shared_ledger *monthcheck_read_ledger(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(money_ledger_shared_ledger));
}

const money_invoices_slice *monthcheck_read_invoices(const ev_view *view) {
    return ev_view_state(view, 6, sizeof(money_invoices_slice));
}

const money_sales_shared_sales *monthcheck_read_sales(const ev_view *view) {
    return ev_view_state(view, 7, sizeof(money_sales_shared_sales));
}

const money_venue_venue *monthcheck_read_venue(const ev_view *view) {
    return ev_view_state(view, 8, sizeof(money_venue_venue));
}

unsigned char *monthcheck_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONTHCHECK_SLOT_NOTIFY_RAISE, MONTHCHECK_RAISE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool monthcheck_emit_raise_refused(ev_out *out, const books_raise_refused *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_RAISE_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
