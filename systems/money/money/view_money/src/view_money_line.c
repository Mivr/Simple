#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_money/src/view_money_glue.h"

static void put_separator(rows *builder) {
    rows_literal(builder, " | ");
}

static void put_state_label(rows *builder, uint8_t state) {
    if (state == VIEW_MONEY_STATE_IMPORTED) {
        rows_literal(builder, "imported");
    } else if (state == VIEW_MONEY_STATE_FINAL || state == VIEW_MONEY_STATE_FINAL_EMPTY) {
        rows_literal(builder, "final");
    } else if (state == VIEW_MONEY_STATE_NOT_STARTED) {
        rows_literal(builder, "not started");
    } else {
        rows_literal(builder, "not final");
    }
}

void view_money_amounts_add(view_money_amounts *total, const money_sales_shared_night *record) {
    total->bar = view_money_add(total->bar, record->bar_cents);
    total->door = view_money_add(total->door, record->door_cents);
    total->other_register = view_money_add(total->other_register, record->other_reg_cents);
    total->cash = view_money_add(total->cash, record->cash_cents);
    total->card = view_money_add(total->card, record->card_cents);
    total->other_payment = view_money_add(total->other_payment, record->other_pay_cents);
    total->tips = view_money_add(total->tips, record->tip_cents);
}

void view_money_put_income_sum(rows *builder, const view_money_amounts *amounts, bool with_other) {
    int64_t sum = view_money_add(amounts->bar, amounts->door);
    if (with_other) sum = view_money_add(sum, amounts->other_register);
    rows_literal(builder, "income ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, sum);
    rows_literal(builder, " = bar ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, amounts->bar);
    rows_literal(builder, " + door ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, amounts->door);
    if (!with_other) return;
    rows_literal(builder, " + other ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, amounts->other_register);
}

void view_money_put_payments_segments(rows *builder, const view_money_amounts *amounts) {
    rows_literal(builder, "cash ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, amounts->cash);
    rows_literal(builder, ", card ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, amounts->card);
    rows_literal(builder, ", other ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, amounts->other_payment);
    put_separator(builder);
    rows_literal(builder, "tips ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, amounts->tips);
    put_separator(builder);
}

static void put_count(rows *builder, const char *label, uint64_t count) {
    rows_literal(builder, label);
    rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, count);
}

static void put_receipt_segments(rows *builder, const money_sales_shared_night *record) {
    view_money_amounts amounts = {0};
    view_money_amounts_add(&amounts, record);
    put_separator(builder);
    view_money_put_payments_segments(builder, &amounts);
    put_count(builder, "receipts ", record->receipts);
    put_count(builder, ", voided ", record->voided);
    if (record->open > 0) put_count(builder, ", open ", record->open);
    if (record->refused > 0) put_count(builder, ", refused ", record->refused);
}

static void put_income_segments(rows *builder, const money_sales_shared_night *record) {
    view_money_amounts amounts = {0};
    if (record != NULL) view_money_amounts_add(&amounts, record);
    if (record == NULL) {
        rows_literal(builder, "no income");
    } else if (record->source == MONEY_SOURCE_TOTALS) {
        view_money_put_income_sum(builder, &amounts, false);
    } else {
        view_money_put_income_sum(builder, &amounts, true);
        put_receipt_segments(builder, record);
    }
}

static void put_forecast_segment(rows *builder, const view_money_night *current) {
    if (current->forecast == NULL) {
        rows_literal(builder, "forecast none");
        return;
    }
    rows_literal(builder, "forecast ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, current->forecast->expected_cents);
    if (!current->started) return;
    rows_literal(builder, ", diff ");
    view_money_put_versus(builder, view_money_income(current->record), current->forecast->expected_cents);
}

static void put_events_segment(rows *builder, const view_money_night *current) {
    if (current->event_count == 0) {
        rows_literal(builder, "no events");
        return;
    }
    rows_literal(builder, "events: ");
    for (size_t index = 0; index < current->event_count && index < VIEW_MONEY_NAMES_PER_LINE; index++) {
        if (index > 0) rows_literal(builder, "; ");
        view_money_put_event_name(builder, current->events[index]);
        if (current->events[index]->core.status == VIEW_MONEY_EVENT_CANCELLED) rows_literal(builder, ", cancelled");
    }
    if (current->event_count <= VIEW_MONEY_NAMES_PER_LINE) return;
    put_count(builder, "; and ", current->event_count - VIEW_MONEY_NAMES_PER_LINE);
    rows_literal(builder, " more");
}

void view_money_put_night_line(rows *builder, const view_money_night *current) {
    rows_begin(builder, VIEW_MONEY_SHAPE_LINE);
    words_put_date(builder, VIEW_MONEY_KEY_DATE, current->night);
    rows_literal(builder, " ");
    view_money_put_weekday(builder, current->night, false);
    put_separator(builder);
    put_state_label(builder, current->state);
    put_separator(builder);
    put_income_segments(builder, current->record);
    put_separator(builder);
    put_forecast_segment(builder, current);
    put_separator(builder);
    put_events_segment(builder, current);
    rows_literal(builder, "\n");
}
