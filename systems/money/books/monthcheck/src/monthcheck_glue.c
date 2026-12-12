#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthcheck/src/monthcheck_glue.h"
#include "systems/money/foreign/money_foreign.h"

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

static void monthcheck_thunk_close(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_monthend_close event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_close(view, head, &event, out);
}

static void monthcheck_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_started(view, head, &event, out);
}

static void monthcheck_thunk_opened(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_opened(view, head, &event, out);
}

static void monthcheck_thunk_rejected(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_rejected(view, head, &event, out);
}

static void monthcheck_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    books_answered event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_answered(view, head, &event, out);
}

static void monthcheck_thunk_answered_batch(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    books_answered_batch event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_answered_batch(view, head, &event, out);
}

static void monthcheck_thunk_entry_added(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    money_ledger_entry_added event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_entry_added(view, head, &event, out);
}

static void monthcheck_thunk_entry_voided(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    money_ledger_entry_voided event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_entry_voided(view, head, &event, out);
}

static void monthcheck_thunk_count_recorded(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    money_ledger_count_recorded event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_count_recorded(view, head, &event, out);
}

static void monthcheck_thunk_receipt_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    money_sales_receipt event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_receipt_set(view, head, &event, out);
}

static void monthcheck_thunk_night_totals(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    money_sales_night_totals event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_night_totals(view, head, &event, out);
}

static void monthcheck_thunk_taken_up_to(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    money_sales_mark event;
    memcpy(&event, payload, sizeof event);
    monthcheck_on_taken_up_to(view, head, &event, out);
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

static void monthcheck_raises_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    monthcheck_raises_on_started(state, head, &event);
}

static void monthcheck_raises_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    monthcheck_raises_on_clock_tick(state, head, &event);
}

static void monthcheck_raises_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    monthcheck_raises_on_clock_wake(state, head, &event);
}

static const ev_entry *const monthcheck_slots[] = {
    &notify_raise_entry,
    &notify_opened_entry,
    &notify_rejected_entry,
    &money_ledger_entry_added_entry,
    &money_ledger_entry_voided_entry,
    &money_ledger_count_recorded_entry,
    &money_sales_receipt_set_entry,
    &money_sales_night_totals_set_entry,
    &money_sales_night_totals_dropped_entry,
    &money_sales_taken_up_to_entry,
};

static const ev_emit monthcheck_tick_emits[] = {
    {.kind = MONTHCHECK_SLOT_NOTIFY_RAISE, .most = 1, .entry = &notify_raise_entry},
    {.kind = BOOKS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit monthcheck_step_refused_emits[] = {
    {.kind = BOOKS_RAISE_REFUSED, .most = 1, .entry = &books_raise_refused_entry},
    {.kind = BOOKS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit monthcheck_wake_emits[] = {
    {.kind = BOOKS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit monthcheck_close_emits[] = {
    {.kind = BOOKS_MONTHEND_CLOSED, .most = 1, .entry = &books_monthend_closed_entry},
    {.kind = BOOKS_MONTHEND_REJECTED, .most = 1, .entry = &books_monthend_rejected_entry},
    {.kind = BOOKS_ANSWERED_STATUS, .most = 1, .entry = &books_answered_status_entry},
};

static const ev_handler monthcheck_handlers[] = {
    {.kind = BOOKS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = monthcheck_thunk_tick,
     .emits = monthcheck_tick_emits, .emit_count = sizeof monthcheck_tick_emits / sizeof monthcheck_tick_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = monthcheck_thunk_step_refused, .emits = monthcheck_step_refused_emits,
     .emit_count = sizeof monthcheck_step_refused_emits / sizeof monthcheck_step_refused_emits[0]},
    {.kind = BOOKS_MONTHEND_CLOSE, .least = sizeof(books_monthend_close), .entry = &books_monthend_close_entry,
     .handle = monthcheck_thunk_close, .emits = monthcheck_close_emits,
     .emit_count = sizeof monthcheck_close_emits / sizeof monthcheck_close_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = monthcheck_thunk_started, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = MONTHCHECK_SLOT_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .handle = monthcheck_thunk_opened, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = MONTHCHECK_SLOT_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .handle = monthcheck_thunk_rejected, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_LINES, .least = sizeof(books_answered), .entry = &books_answered_lines_entry,
     .handle = monthcheck_thunk_answered, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_MATCH, .least = sizeof(books_answered), .entry = &books_answered_match_entry,
     .handle = monthcheck_thunk_answered, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_STATUS, .least = sizeof(books_answered), .entry = &books_answered_status_entry,
     .handle = monthcheck_thunk_answered, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_PNL, .least = sizeof(books_answered), .entry = &books_answered_pnl_entry,
     .handle = monthcheck_thunk_answered, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_DEVICES, .least = sizeof(books_answered), .entry = &books_answered_devices_entry,
     .handle = monthcheck_thunk_answered, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_BATCH, .least = sizeof(books_answered_batch), .entry = &books_answered_batch_entry,
     .handle = monthcheck_thunk_answered_batch, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = MONTHCHECK_SLOT_BASE + MONTHCHECK_BIND_LEDGER_ADDED, .least = sizeof(money_ledger_entry_added),
     .entry = &money_ledger_entry_added_entry, .handle = monthcheck_thunk_entry_added, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = MONTHCHECK_SLOT_BASE + MONTHCHECK_BIND_LEDGER_VOIDED, .least = sizeof(money_ledger_entry_voided),
     .entry = &money_ledger_entry_voided_entry, .handle = monthcheck_thunk_entry_voided, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = MONTHCHECK_SLOT_BASE + MONTHCHECK_BIND_LEDGER_COUNTED, .least = sizeof(money_ledger_count_recorded),
     .entry = &money_ledger_count_recorded_entry, .handle = monthcheck_thunk_count_recorded, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = MONTHCHECK_SLOT_BASE + MONTHCHECK_BIND_RECEIPT_SET, .least = sizeof(money_sales_receipt),
     .entry = &money_sales_receipt_set_entry, .handle = monthcheck_thunk_receipt_set, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = MONTHCHECK_SLOT_BASE + MONTHCHECK_BIND_NIGHT_TOTALS_SET, .least = sizeof(money_sales_night_totals),
     .entry = &money_sales_night_totals_set_entry, .handle = monthcheck_thunk_night_totals, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = MONTHCHECK_SLOT_BASE + MONTHCHECK_BIND_NIGHT_TOTALS_DROPPED, .least = sizeof(money_sales_night_totals),
     .entry = &money_sales_night_totals_dropped_entry, .handle = monthcheck_thunk_night_totals, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
    {.kind = MONTHCHECK_SLOT_BASE + MONTHCHECK_BIND_TAKEN_UP_TO, .least = sizeof(money_sales_mark),
     .entry = &money_sales_taken_up_to_entry, .handle = monthcheck_thunk_taken_up_to, .emits = monthcheck_wake_emits,
     .emit_count = sizeof monthcheck_wake_emits / sizeof monthcheck_wake_emits[0]},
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
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = monthcheck_raises_thunk_started},
    {.kind = BOOKS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = monthcheck_raises_thunk_clock_tick},
    {.kind = BOOKS_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = monthcheck_raises_thunk_clock_wake},
};

static const ev_selector monthcheck_selectors[] = {
    {.name = "books.monthcheck_raises", .offset = offsetof(monthcheck_state, raises), .bytes = sizeof(monthcheck_raises),
     .folds = monthcheck_raises_folds, .fold_count = sizeof monthcheck_raises_folds / sizeof monthcheck_raises_folds[0]},
};

static const ev_read monthcheck_reads[] = {
    {.selector = "books.monthcheck_raises", .bytes = sizeof(monthcheck_raises)},
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
    {.selector = "books.months", .bytes = sizeof(monthend_months)},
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
    .scratch_bytes = sizeof(monthcheck_raises),
};

const monthcheck_raises *monthcheck_read_raises(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(monthcheck_raises));
}

const bankbook_book *monthcheck_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(bankbook_book));
}

const monthend_months *monthcheck_read_months(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(monthend_months));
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

bool monthcheck_emit_monthend_closed(ev_out *out, const books_monthend_closed *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_CLOSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool monthcheck_emit_monthend_rejected(ev_out *out, const books_monthend_rejected *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool monthcheck_emit_answered_status(ev_out *out, const books_answered *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_STATUS, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
