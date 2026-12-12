#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthchange/src/monthchange_glue.h"

static void monthchange_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_tick(view, head, &event, out);
}

static void monthchange_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_step_refused(view, head, &event, out);
}

static void monthchange_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_started(view, head, &event, out);
}

static void monthchange_thunk_opened(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_opened(view, head, &event, out);
}

static void monthchange_thunk_rejected(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_rejected(view, head, &event, out);
}

static void monthchange_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    books_answered event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_answered(view, head, &event, out);
}

static void monthchange_thunk_answered_batch(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                             ev_out *out) {
    books_answered_batch event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_answered_batch(view, head, &event, out);
}

static void monthchange_thunk_entry_added(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    money_ledger_entry_added event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_entry_added(view, head, &event, out);
}

static void monthchange_thunk_entry_voided(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    money_ledger_entry_voided event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_entry_voided(view, head, &event, out);
}

static void monthchange_thunk_file_added(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    invoices_file_added event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_file_added(view, head, &event, out);
}

static void monthchange_thunk_reading_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    invoices_reading_set event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_reading_set(view, head, &event, out);
}

static void monthchange_thunk_corrected(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    invoices_corrected event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_corrected(view, head, &event, out);
}

static void monthchange_thunk_marked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    invoices_marked event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_marked(view, head, &event, out);
}

static void monthchange_thunk_payment_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    invoices_payment_set event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_payment_set(view, head, &event, out);
}

static void monthchange_thunk_receipt_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    money_sales_receipt event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_receipt_set(view, head, &event, out);
}

static void monthchange_thunk_night_totals(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    money_sales_night_totals event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_night_totals(view, head, &event, out);
}

static void monthchange_thunk_taken_up_to(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    money_sales_mark event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_taken_up_to(view, head, &event, out);
}

static void monthchange_thunk_event_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_event_set(view, head, &event, out);
}

static void monthchange_thunk_event_removed(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_event_removed(view, head, &event, out);
}

static void monthchange_thunk_event_series_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                               ev_out *out) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_event_series_set(view, head, &event, out);
}

static void monthchange_thunk_position_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    staff_position event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_position_set(view, head, &event, out);
}

static void monthchange_thunk_defaults_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    staff_defaults event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_defaults_set(view, head, &event, out);
}

static void monthchange_thunk_row_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    staff_shift_row event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_row_set(view, head, &event, out);
}

static void monthchange_thunk_row_dropped(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    staff_row_drop event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_row_dropped(view, head, &event, out);
}

static void monthchange_thunk_event_frozen(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    staff_frozen event;
    memcpy(&event, payload, sizeof event);
    monthchange_on_event_frozen(view, head, &event, out);
}

static void monthchange_raises_thunk_raise(void *state, const ev_head *head, const unsigned char *payload) {
    notify_raise event;
    memcpy(&event, payload, sizeof event);
    monthchange_raises_on_raise(state, head, &event);
}

static void monthchange_raises_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    monthchange_raises_on_opened(state, head, &event);
}

static void monthchange_raises_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    monthchange_raises_on_rejected(state, head, &event);
}

static void monthchange_raises_thunk_raise_refused(void *state, const ev_head *head, const unsigned char *payload) {
    books_raise_refused event;
    memcpy(&event, payload, sizeof event);
    monthchange_raises_on_raise_refused(state, head, &event);
}

static void monthchange_raises_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    monthchange_raises_on_started(state, head, &event);
}

static void monthchange_raises_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    monthchange_raises_on_clock_tick(state, head, &event);
}

static void monthchange_raises_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    monthchange_raises_on_clock_wake(state, head, &event);
}

static const ev_entry *const monthchange_slots[] = {
    &notify_raise_entry,
    &notify_opened_entry,
    &notify_rejected_entry,
    &money_ledger_entry_added_entry,
    &money_ledger_entry_voided_entry,
    &invoices_file_added_entry,
    &invoices_reading_set_entry,
    &invoices_corrected_entry,
    &invoices_marked_entry,
    &invoices_payment_set_entry,
    &money_sales_receipt_set_entry,
    &money_sales_night_totals_set_entry,
    &money_sales_night_totals_dropped_entry,
    &money_sales_taken_up_to_entry,
};

static const ev_emit monthchange_tick_emits[] = {
    {.kind = MONTHCHANGE_SLOT_NOTIFY_RAISE, .most = 1, .entry = &notify_raise_entry},
    {.kind = BOOKS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit monthchange_step_refused_emits[] = {
    {.kind = BOOKS_RAISE_REFUSED, .most = 1, .entry = &books_raise_refused_entry},
    {.kind = BOOKS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit monthchange_wake_emits[] = {
    {.kind = BOOKS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler monthchange_handlers[] = {
    {.kind = BOOKS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = monthchange_thunk_tick, .emits = monthchange_tick_emits,
     .emit_count = sizeof monthchange_tick_emits / sizeof monthchange_tick_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = monthchange_thunk_step_refused, .emits = monthchange_step_refused_emits,
     .emit_count = sizeof monthchange_step_refused_emits / sizeof monthchange_step_refused_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = monthchange_thunk_started, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .handle = monthchange_thunk_opened, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .handle = monthchange_thunk_rejected, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_LINES, .least = sizeof(books_answered), .entry = &books_answered_lines_entry,
     .handle = monthchange_thunk_answered, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_MATCH, .least = sizeof(books_answered), .entry = &books_answered_match_entry,
     .handle = monthchange_thunk_answered, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_STATUS, .least = sizeof(books_answered), .entry = &books_answered_status_entry,
     .handle = monthchange_thunk_answered, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_PNL, .least = sizeof(books_answered), .entry = &books_answered_pnl_entry,
     .handle = monthchange_thunk_answered, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_DEVICES, .least = sizeof(books_answered), .entry = &books_answered_devices_entry,
     .handle = monthchange_thunk_answered, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = BOOKS_ANSWERED_BATCH, .least = sizeof(books_answered_batch), .entry = &books_answered_batch_entry,
     .handle = monthchange_thunk_answered_batch, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_BASE + MONTHCHANGE_BIND_LEDGER_ADDED, .least = sizeof(money_ledger_entry_added),
     .entry = &money_ledger_entry_added_entry,
     .handle = monthchange_thunk_entry_added, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_BASE + MONTHCHANGE_BIND_LEDGER_VOIDED, .least = sizeof(money_ledger_entry_voided),
     .entry = &money_ledger_entry_voided_entry,
     .handle = monthchange_thunk_entry_voided, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_BASE + MONTHCHANGE_BIND_INVOICE_FILED, .least = sizeof(invoices_file_added),
     .entry = &invoices_file_added_entry,
     .handle = monthchange_thunk_file_added, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_BASE + MONTHCHANGE_BIND_INVOICE_READ, .least = sizeof(invoices_reading_set),
     .entry = &invoices_reading_set_entry,
     .handle = monthchange_thunk_reading_set, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_BASE + MONTHCHANGE_BIND_INVOICE_CORRECTED, .least = sizeof(invoices_corrected),
     .entry = &invoices_corrected_entry,
     .handle = monthchange_thunk_corrected, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_BASE + MONTHCHANGE_BIND_INVOICE_MARKED, .least = sizeof(invoices_marked),
     .entry = &invoices_marked_entry,
     .handle = monthchange_thunk_marked, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_BASE + MONTHCHANGE_BIND_INVOICE_PAID, .least = sizeof(invoices_payment_set),
     .entry = &invoices_payment_set_entry,
     .handle = monthchange_thunk_payment_set, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_BASE + MONTHCHANGE_BIND_RECEIPT_SET, .least = sizeof(money_sales_receipt),
     .entry = &money_sales_receipt_set_entry,
     .handle = monthchange_thunk_receipt_set, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_BASE + MONTHCHANGE_BIND_NIGHT_TOTALS_SET, .least = sizeof(money_sales_night_totals),
     .entry = &money_sales_night_totals_set_entry,
     .handle = monthchange_thunk_night_totals, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_BASE + MONTHCHANGE_BIND_NIGHT_TOTALS_DROPPED, .least = sizeof(money_sales_night_totals),
     .entry = &money_sales_night_totals_dropped_entry,
     .handle = monthchange_thunk_night_totals, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONTHCHANGE_SLOT_BASE + MONTHCHANGE_BIND_TAKEN_UP_TO, .least = sizeof(money_sales_mark),
     .entry = &money_sales_taken_up_to_entry,
     .handle = monthchange_thunk_taken_up_to, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .handle = monthchange_thunk_event_set, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event),
     .entry = &calendar_event_removed_entry,
     .handle = monthchange_thunk_event_removed, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series),
     .entry = &calendar_event_series_set_entry,
     .handle = monthchange_thunk_event_series_set, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, .least = sizeof(staff_position),
     .entry = &staff_shifts_position_set_entry,
     .handle = monthchange_thunk_position_set, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, .least = sizeof(staff_defaults),
     .entry = &staff_shifts_defaults_set_entry,
     .handle = monthchange_thunk_defaults_set, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, .least = sizeof(staff_shift_row), .entry = &staff_shifts_row_set_entry,
     .handle = monthchange_thunk_row_set, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, .least = sizeof(staff_row_drop),
     .entry = &staff_shifts_row_dropped_entry,
     .handle = monthchange_thunk_row_dropped, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, .least = sizeof(staff_frozen),
     .entry = &staff_shifts_event_frozen_entry,
     .handle = monthchange_thunk_event_frozen, .emits = monthchange_wake_emits,
     .emit_count = sizeof monthchange_wake_emits / sizeof monthchange_wake_emits[0]},
};

static const ev_fold monthchange_raises_folds[] = {
    {.kind = MONTHCHANGE_SLOT_NOTIFY_RAISE, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .fold = monthchange_raises_thunk_raise},
    {.kind = MONTHCHANGE_SLOT_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .fold = monthchange_raises_thunk_opened},
    {.kind = MONTHCHANGE_SLOT_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .fold = monthchange_raises_thunk_rejected},
    {.kind = BOOKS_RAISE_REFUSED, .least = sizeof(books_raise_refused), .entry = &books_raise_refused_entry,
     .fold = monthchange_raises_thunk_raise_refused},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = monthchange_raises_thunk_started},
    {.kind = BOOKS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = monthchange_raises_thunk_clock_tick},
    {.kind = BOOKS_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = monthchange_raises_thunk_clock_wake},
};

static const ev_selector monthchange_selectors[] = {
    {.name = "books.monthchange_raises", .offset = offsetof(monthchange_state, raises),
     .bytes = sizeof(monthchange_raises), .folds = monthchange_raises_folds,
     .fold_count = sizeof monthchange_raises_folds / sizeof monthchange_raises_folds[0]},
};

static const ev_read monthchange_reads[] = {
    {.selector = "books.monthchange_raises", .bytes = sizeof(monthchange_raises)},
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
    {.selector = "books.months", .bytes = sizeof(monthend_months)},
    {.selector = "books.matches", .bytes = sizeof(recon_matches)},
    {.selector = "books.fiscal", .bytes = sizeof(fiscal_book)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
};

const ev_module monthchange_module = {
    .name = "books.monthchange",
    .handlers = monthchange_handlers,
    .handler_count = sizeof monthchange_handlers / sizeof monthchange_handlers[0],
    .reads = monthchange_reads,
    .read_count = sizeof monthchange_reads / sizeof monthchange_reads[0],
    .selectors = monthchange_selectors,
    .selector_count = sizeof monthchange_selectors / sizeof monthchange_selectors[0],
    .slots = monthchange_slots,
    .slot_count = sizeof monthchange_slots / sizeof monthchange_slots[0],
    .state_bytes = sizeof(monthchange_state),
    .scratch_bytes = sizeof(monthchange_raises),
};

const monthchange_raises *monthchange_read_raises(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(monthchange_raises));
}

const bankbook_book *monthchange_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(bankbook_book));
}

const monthend_months *monthchange_read_months(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(monthend_months));
}

const recon_matches *monthchange_read_matches(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(recon_matches));
}

const fiscal_book *monthchange_read_fiscal(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(fiscal_book));
}

const money_ledger_shared_ledger *monthchange_read_ledger(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(money_ledger_shared_ledger));
}

const money_invoices_slice *monthchange_read_invoices(const ev_view *view) {
    return ev_view_state(view, 6, sizeof(money_invoices_slice));
}

const money_sales_shared_sales *monthchange_read_sales(const ev_view *view) {
    return ev_view_state(view, 7, sizeof(money_sales_shared_sales));
}

const money_venue_venue *monthchange_read_venue(const ev_view *view) {
    return ev_view_state(view, 8, sizeof(money_venue_venue));
}

unsigned char *monthchange_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONTHCHANGE_SLOT_NOTIFY_RAISE, MONTHCHANGE_RAISE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool monthchange_emit_raise_refused(ev_out *out, const books_raise_refused *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_RAISE_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
