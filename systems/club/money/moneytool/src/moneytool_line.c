#include "systems/club/money/moneytool/src/moneytool_impl.h"

static void put_separator(core_buf_t *text) {
    moneytool_put(text, " | ");
}

static void put_state_label(core_buf_t *text, moneytool_state_t state) {
    if (state == MONEYTOOL_STATE_IMPORTED) {
        moneytool_put(text, "imported");
    } else if (state == MONEYTOOL_STATE_FINAL || state == MONEYTOOL_STATE_FINAL_EMPTY) {
        moneytool_put(text, "final");
    } else if (state == MONEYTOOL_STATE_NOT_STARTED) {
        moneytool_put(text, "not started");
    } else {
        moneytool_put(text, "not final");
    }
}

void moneytool_put_income_sum(core_buf_t *text, int64_t bar, int64_t door, const int64_t *other) {
    moneytool_put(text, "income ");
    moneytool_put_cents(text, bar + door + (other == NULL ? 0 : *other));
    moneytool_put(text, " = bar ");
    moneytool_put_cents(text, bar);
    moneytool_put(text, " + door ");
    moneytool_put_cents(text, door);
    if (other == NULL) return;
    moneytool_put(text, " + other ");
    moneytool_put_cents(text, *other);
}

void moneytool_put_payments_segments(core_buf_t *text, int64_t cash, int64_t card, int64_t other, int64_t tips) {
    moneytool_put(text, "cash ");
    moneytool_put_cents(text, cash);
    moneytool_put(text, ", card ");
    moneytool_put_cents(text, card);
    moneytool_put(text, ", other ");
    moneytool_put_cents(text, other);
    put_separator(text);
    moneytool_put(text, "tips ");
    moneytool_put_cents(text, tips);
    put_separator(text);
}

static void put_count(core_buf_t *text, const char *label, uint64_t count) {
    moneytool_put(text, label);
    moneytool_put_u64(text, count);
}

static void put_receipt_segments(core_buf_t *text, const sales_night_t *record) {
    put_separator(text);
    moneytool_put_payments_segments(text, record->cash_cents, record->card_cents, record->other_pay_cents,
                                    record->tip_cents);
    put_count(text, "receipts ", record->receipts);
    put_count(text, ", voided ", record->voided);
    if (record->open > 0) put_count(text, ", open ", record->open);
    if (record->refused > 0) put_count(text, ", refused ", record->refused);
}

static void put_income_segments(core_buf_t *text, const sales_night_t *record) {
    if (record == NULL) {
        moneytool_put(text, "no income");
    } else if (record->source == SALES_SOURCE_TOTALS) {
        moneytool_put_income_sum(text, record->bar_cents, record->door_cents, NULL);
    } else {
        moneytool_put_income_sum(text, record->bar_cents, record->door_cents, &record->other_reg_cents);
        put_receipt_segments(text, record);
    }
}

static void put_forecast_segment(core_buf_t *text, const moneytool_night_t *view) {
    if (view->forecast == NULL) {
        moneytool_put(text, "forecast none");
        return;
    }
    moneytool_put(text, "forecast ");
    moneytool_put_cents(text, view->forecast->expected_cents);
    if (!view->started) return;
    moneytool_put(text, ", diff ");
    moneytool_put_versus(text, moneytool_income(view->record), view->forecast->expected_cents);
}

static void put_events_segment(core_buf_t *text, const moneytool_night_t *view) {
    size_t at;
    if (view->n_events == 0) {
        moneytool_put(text, "no events");
        return;
    }
    moneytool_put(text, "events: ");
    for (at = 0; at < view->n_events && at < MONEYTOOL_NAMES_PER_LINE; at++) {
        if (at > 0) moneytool_put(text, "; ");
        moneytool_put_event_name(text, view->events[at]);
        if (view->events[at]->core.status == MONEYTOOL_EVENT_CANCELLED) moneytool_put(text, ", cancelled");
    }
    if (view->n_events <= MONEYTOOL_NAMES_PER_LINE) return;
    put_count(text, "; and ", view->n_events - MONEYTOOL_NAMES_PER_LINE);
    moneytool_put(text, " more");
}

void moneytool_put_night_line(core_buf_t *text, const moneytool_night_t *view) {
    moneytool_put_date(text, view->night);
    moneytool_put(text, " ");
    moneytool_put_weekday(text, view->night, false);
    put_separator(text);
    put_state_label(text, view->state);
    put_separator(text);
    put_income_segments(text, view->record);
    put_separator(text);
    put_forecast_segment(text, view);
    put_separator(text);
    put_events_segment(text, view);
    moneytool_put(text, "\n");
}
