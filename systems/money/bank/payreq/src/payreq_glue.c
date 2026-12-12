#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/payreq/src/payreq_glue.h"

static void payreq_thunk_request(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_payreq_request event;
    memcpy(&event, payload, sizeof event);
    payreq_on_request(view, head, &event, out);
}

static void payreq_thunk_mark_paid(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_payreq_mark_paid event;
    memcpy(&event, payload, sizeof event);
    payreq_on_mark_paid(view, head, &event, out);
}

static void payreq_thunk_cancel(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_payreq_cancel event;
    memcpy(&event, payload, sizeof event);
    payreq_on_cancel(view, head, &event, out);
}

static void payreq_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    payreq_on_tick(view, head, &event, out);
}

static void payreq_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    payreq_on_step_refused(view, head, &event, out);
}

static void payreq_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    payreq_on_started(view, head, &event, out);
}

static void payreq_thunk_opened(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    payreq_on_opened(view, head, &event, out);
}

static void payreq_thunk_rejected(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    payreq_on_rejected(view, head, &event, out);
}

static void payreq_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_answered_requests event;
    memcpy(&event, payload, sizeof event);
    payreq_on_answered(view, head, &event, out);
}

static void payreq_thunk_cardpay_sale_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_cardpay_sale event;
    memcpy(&event, payload, sizeof event);
    payreq_on_cardpay_sale_set(view, head, &event, out);
}

static void payreq_thunk_cardpay_taken_up_to(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_cardpay_mark event;
    memcpy(&event, payload, sizeof event);
    payreq_on_cardpay_taken_up_to(view, head, &event, out);
}

static void payreq_thunk_cardpay_rejected(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_cardpay_rejected event;
    memcpy(&event, payload, sizeof event);
    payreq_on_cardpay_rejected(view, head, &event, out);
}

static void payreq_thunk_receipt_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    money_sales_receipt event;
    memcpy(&event, payload, sizeof event);
    payreq_on_receipt_set(view, head, &event, out);
}

static void payreq_thunk_night_totals_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    money_sales_night_totals event;
    memcpy(&event, payload, sizeof event);
    payreq_on_night_totals_set(view, head, &event, out);
}

static void payreq_thunk_night_totals_dropped(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    money_sales_night_totals event;
    memcpy(&event, payload, sizeof event);
    payreq_on_night_totals_dropped(view, head, &event, out);
}

static void payreq_thunk_sales_taken_up_to(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    money_sales_mark event;
    memcpy(&event, payload, sizeof event);
    payreq_on_sales_taken_up_to(view, head, &event, out);
}

static void payreq_thunk_sales_rejected(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    money_sales_rejected event;
    memcpy(&event, payload, sizeof event);
    payreq_on_sales_rejected(view, head, &event, out);
}

static void payreq_raises_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    payreq_raises_on_started(state, head, &event);
}

static void payreq_raises_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    payreq_raises_on_clock_tick(state, head, &event);
}

static void payreq_raises_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    payreq_raises_on_clock_wake(state, head, &event);
}

static void payreq_raises_thunk_raise(void *state, const ev_head *head, const unsigned char *payload) {
    notify_raise event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    payreq_raises_on_raise(state, head, &event, tail);
}

static void payreq_raises_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    payreq_raises_on_opened(state, head, &event, tail);
}

static void payreq_raises_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    payreq_raises_on_rejected(state, head, &event);
}

static void payreq_raises_thunk_raise_refused(void *state, const ev_head *head, const unsigned char *payload) {
    bank_raise_refused event;
    memcpy(&event, payload, sizeof event);
    payreq_raises_on_raise_refused(state, head, &event);
}

static void payreq_reasons_thunk_reason_set(void *state, const ev_head *head, const unsigned char *payload) {
    bank_payreq_reason_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    payreq_reasons_on_reason_set(state, head, &event, tail);
}

static const ev_entry *const payreq_slots[] = {
    &notify_raise_entry,          &notify_opened_entry,
    &notify_rejected_entry,       &money_sales_receipt_set_entry,
    &money_sales_night_totals_set_entry, &money_sales_night_totals_dropped_entry,
    &money_sales_taken_up_to_entry, &money_sales_rejected_entry};

static const ev_emit payreq_request_emits[] = {
    {.kind = BANK_PAYREQ_ADDED, .most = 1, .entry = &bank_payreq_added_entry},
    {.kind = INVOICES_SET_PAYMENT, .most = BANK_INVOICES_MAX, .entry = &invoices_set_payment_entry},
    {.kind = BANK_PAYREQ_REJECTED, .most = 1, .entry = &bank_payreq_rejected_entry},
    {.kind = BANK_ANSWERED_REQUESTS, .most = 1, .entry = &bank_answered_requests_entry},
};

static const ev_emit payreq_mark_paid_emits[] = {
    {.kind = BANK_PAYREQ_PAYMENT_MARKED, .most = 1, .entry = &bank_payreq_payment_marked_entry},
    {.kind = BANK_PAYREQ_REJECTED, .most = 1, .entry = &bank_payreq_rejected_entry},
    {.kind = BANK_ANSWERED_REQUESTS, .most = 1, .entry = &bank_answered_requests_entry},
};

static const ev_emit payreq_cancel_emits[] = {
    {.kind = BANK_PAYREQ_CANCEL_RECORDED, .most = 1, .entry = &bank_payreq_cancel_recorded_entry},
    {.kind = BANK_PAYREQ_REJECTED, .most = 1, .entry = &bank_payreq_rejected_entry},
    {.kind = BANK_ANSWERED_REQUESTS, .most = 1, .entry = &bank_answered_requests_entry},
};

static const ev_emit payreq_tick_emits[] = {
    {.kind = PAYREQ_SLOT_NOTIFY_RAISE, .most = 1, .entry = &notify_raise_entry},
    {.kind = BANK_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit payreq_step_refused_emits[] = {
    {.kind = BANK_RAISE_REFUSED, .most = 1, .entry = &bank_raise_refused_entry},
    {.kind = BANK_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit payreq_wake_emits[] = {
    {.kind = BANK_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler payreq_handlers[] = {
    {.kind = BANK_PAYREQ_REQUEST, .least = sizeof(bank_payreq_request), .entry = &bank_payreq_request_entry,
     .handle = payreq_thunk_request, .emits = payreq_request_emits,
     .emit_count = sizeof payreq_request_emits / sizeof payreq_request_emits[0]},
    {.kind = BANK_PAYREQ_MARK_PAID, .least = sizeof(bank_payreq_mark_paid), .entry = &bank_payreq_mark_paid_entry,
     .handle = payreq_thunk_mark_paid, .emits = payreq_mark_paid_emits,
     .emit_count = sizeof payreq_mark_paid_emits / sizeof payreq_mark_paid_emits[0]},
    {.kind = BANK_PAYREQ_CANCEL, .least = sizeof(bank_payreq_cancel), .entry = &bank_payreq_cancel_entry,
     .handle = payreq_thunk_cancel, .emits = payreq_cancel_emits,
     .emit_count = sizeof payreq_cancel_emits / sizeof payreq_cancel_emits[0]},
    {.kind = BANK_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = payreq_thunk_tick,
     .emits = payreq_tick_emits, .emit_count = sizeof payreq_tick_emits / sizeof payreq_tick_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = payreq_thunk_step_refused, .emits = payreq_step_refused_emits,
     .emit_count = sizeof payreq_step_refused_emits / sizeof payreq_step_refused_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = payreq_thunk_started, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
    {.kind = PAYREQ_SLOT_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .handle = payreq_thunk_opened, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
    {.kind = PAYREQ_SLOT_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .handle = payreq_thunk_rejected, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
    {.kind = BANK_ANSWERED_REQUESTS, .least = sizeof(bank_answered_requests), .entry = &bank_answered_requests_entry,
     .handle = payreq_thunk_answered, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
    {.kind = BANK_CARDPAY_SALE_SET, .least = sizeof(bank_cardpay_sale), .entry = &bank_cardpay_sale_set_entry,
     .handle = payreq_thunk_cardpay_sale_set, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
    {.kind = BANK_CARDPAY_TAKEN_UP_TO, .least = sizeof(bank_cardpay_mark), .entry = &bank_cardpay_taken_up_to_entry,
     .handle = payreq_thunk_cardpay_taken_up_to, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
    {.kind = BANK_CARDPAY_REJECTED, .least = sizeof(bank_cardpay_rejected), .entry = &bank_cardpay_rejected_entry,
     .handle = payreq_thunk_cardpay_rejected, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
    {.kind = PAYREQ_SLOT_RECEIPT_SET, .least = sizeof(money_sales_receipt), .entry = &money_sales_receipt_set_entry,
     .handle = payreq_thunk_receipt_set, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
    {.kind = PAYREQ_SLOT_NIGHT_TOTALS_SET, .least = sizeof(money_sales_night_totals), .entry = &money_sales_night_totals_set_entry,
     .handle = payreq_thunk_night_totals_set, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
    {.kind = PAYREQ_SLOT_NIGHT_TOTALS_DROPPED, .least = sizeof(money_sales_night_totals), .entry = &money_sales_night_totals_dropped_entry,
     .handle = payreq_thunk_night_totals_dropped, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
    {.kind = PAYREQ_SLOT_TAKEN_UP_TO, .least = sizeof(money_sales_mark), .entry = &money_sales_taken_up_to_entry,
     .handle = payreq_thunk_sales_taken_up_to, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
    {.kind = PAYREQ_SLOT_SALES_REJECTED, .least = sizeof(money_sales_rejected), .entry = &money_sales_rejected_entry,
     .handle = payreq_thunk_sales_rejected, .emits = payreq_wake_emits,
     .emit_count = sizeof payreq_wake_emits / sizeof payreq_wake_emits[0]},
};

static const ev_fold payreq_raises_folds[] = {
    {.kind = PAYREQ_SLOT_NOTIFY_RAISE, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .fold = payreq_raises_thunk_raise},
    {.kind = PAYREQ_SLOT_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .fold = payreq_raises_thunk_opened},
    {.kind = PAYREQ_SLOT_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .fold = payreq_raises_thunk_rejected},
    {.kind = BANK_RAISE_REFUSED, .least = sizeof(bank_raise_refused), .entry = &bank_raise_refused_entry,
     .fold = payreq_raises_thunk_raise_refused},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = payreq_raises_thunk_started},
    {.kind = BANK_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = payreq_raises_thunk_clock_tick},
    {.kind = BANK_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = payreq_raises_thunk_clock_wake},
};

static const ev_fold payreq_reasons_folds[] = {
    {.kind = BANK_PAYREQ_REASON_SET, .least = sizeof(bank_payreq_reason_set), .entry = &bank_payreq_reason_set_entry,
     .fold = payreq_reasons_thunk_reason_set},
};

static const ev_selector payreq_selectors[] = {
    {.name = "bank.payreq_raises", .offset = offsetof(payreq_state, raises), .bytes = sizeof(payreq_raises),
     .folds = payreq_raises_folds, .fold_count = sizeof payreq_raises_folds / sizeof payreq_raises_folds[0]},
    {.name = "bank.payreq_reasons", .offset = offsetof(payreq_state, reasons), .bytes = sizeof(payreq_reasons),
     .folds = payreq_reasons_folds, .fold_count = sizeof payreq_reasons_folds / sizeof payreq_reasons_folds[0]},
};

static const ev_read payreq_reads[] = {
    {.selector = "bank.payreq_raises", .bytes = sizeof(payreq_raises)},
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
};

const ev_module payreq_module = {
    .name = "bank.payreq",
    .handlers = payreq_handlers,
    .handler_count = sizeof payreq_handlers / sizeof payreq_handlers[0],
    .reads = payreq_reads,
    .read_count = sizeof payreq_reads / sizeof payreq_reads[0],
    .selectors = payreq_selectors,
    .selector_count = sizeof payreq_selectors / sizeof payreq_selectors[0],
    .slots = payreq_slots,
    .slot_count = sizeof payreq_slots / sizeof payreq_slots[0],
    .state_bytes = sizeof(payreq_state),
    .scratch_bytes = sizeof(payreq_raises),
};

const payreq_raises *payreq_read_raises(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(payreq_raises));
}

const money_bank_bank *payreq_read_bank(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_bank_bank));
}

const money_invoices_slice *payreq_read_invoices(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_invoices_slice));
}

const money_ledger_shared_ledger *payreq_read_ledger(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(money_ledger_shared_ledger));
}

const money_sales_shared_sales *payreq_read_sales(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(money_sales_shared_sales));
}

unsigned char *payreq_emit_added(ev_out *out, const bank_payreq_added *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BANK_PAYREQ_ADDED, PAYREQ_ADDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *payreq_emit_set_payment(ev_out *out, const invoices_set_payment *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INVOICES_SET_PAYMENT, PAYREQ_SET_PAYMENT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool payreq_emit_payment_marked(ev_out *out, const bank_payreq_payment_marked *event) {
    unsigned char *payload = ev_reserve(out, BANK_PAYREQ_PAYMENT_MARKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool payreq_emit_cancel_recorded(ev_out *out, const bank_payreq_cancel_recorded *event) {
    unsigned char *payload = ev_reserve(out, BANK_PAYREQ_CANCEL_RECORDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool payreq_emit_rejected(ev_out *out, const bank_payreq_rejected *event) {
    unsigned char *payload = ev_reserve(out, BANK_PAYREQ_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *payreq_emit_answered(ev_out *out, const bank_answered_requests *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BANK_ANSWERED_REQUESTS, PAYREQ_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *payreq_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PAYREQ_SLOT_NOTIFY_RAISE, PAYREQ_RAISE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool payreq_emit_raise_refused(ev_out *out, const bank_raise_refused *event) {
    unsigned char *payload = ev_reserve(out, BANK_RAISE_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
