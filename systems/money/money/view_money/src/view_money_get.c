#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_money/src/view_money_glue.h"

static void put_state_text(rows *builder, const view_money_night *current, int64_t taken_up_to) {
    if (current->state == VIEW_MONEY_STATE_IMPORTED) {
        rows_literal(builder, "final, from imported night totals (bar and door only, no tips)");
    } else if (current->state == VIEW_MONEY_STATE_FINAL) {
        rows_literal(builder, "final");
    } else if (current->state == VIEW_MONEY_STATE_FINAL_EMPTY) {
        rows_literal(builder, "final, no receipts");
    } else if (current->state == VIEW_MONEY_STATE_NOTHING_TAKEN) {
        rows_literal(builder, current->record != NULL ? "not final, the receipts are still being taken in"
                                                   : "not final, no receipts taken in yet");
    } else {
        rows_literal(builder, "not final, receipts taken in up to ");
        view_money_put_local_time(builder, taken_up_to);
    }
}

static void put_state(rows *builder, const view_money_subject *subject, const view_money_night *current) {
    if (current->state == VIEW_MONEY_STATE_NOT_STARTED) {
        rows_literal(builder, "not started; it starts ");
        view_money_put_local_time(builder, current->start_utc);
        return;
    }
    put_state_text(builder, current, money_sales_shared_taken_up_to(subject->sales));
    if (current->final) return;
    rows_literal(builder, subject->now_utc >= current->end_utc ? "; the night ended " : "; the night ends ");
    view_money_put_local_time(builder, current->end_utc);
}

static void put_state_line(rows *builder, const view_money_subject *subject, const view_money_night *current) {
    rows_literal(builder, "Night ");
    words_put_date(builder, VIEW_MONEY_KEY_DATE, current->night);
    rows_literal(builder, " (");
    view_money_put_weekday(builder, current->night, true);
    rows_literal(builder, "): ");
    put_state(builder, subject, current);
    rows_literal(builder, ".\n");
}

static void put_event(rows *builder, const money_venue_event *event) {
    view_money_put_event_name(builder, event);
    rows_literal(builder, " (event ");
    words_put_uuid(builder, VIEW_MONEY_KEY_ID, event->core.event_id);
    if (event->core.status == VIEW_MONEY_EVENT_CANCELLED) rows_literal(builder, ", cancelled");
    rows_literal(builder, ")");
}

static void put_events_line(rows *builder, const view_money_night *current) {
    if (current->event_count == 0) {
        rows_literal(builder, "Events: none in the calendar.\n");
        return;
    }
    rows_literal(builder, "Events: ");
    for (size_t index = 0; index < current->event_count; index++) {
        if (index > 0) rows_literal(builder, ", ");
        put_event(builder, current->events[index]);
    }
    rows_literal(builder, ".\n");
}

static void put_receipts_income(rows *builder, const view_money_night *current) {
    const money_sales_shared_night *record = current->record;
    rows_literal(builder, current->final ? "Income " : "Income so far ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, view_money_income(record));
    rows_literal(builder, " EUR (gross, VAT included; tips not included): bar ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, record->bar_cents);
    rows_literal(builder, ", door ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, record->door_cents);
    rows_literal(builder, ", other ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, record->other_reg_cents);
    rows_literal(builder, ".\n");
}

static void put_counts(rows *builder, const money_sales_shared_night *record) {
    rows_literal(builder, "Receipts ");
    rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, record->receipts);
    rows_literal(builder, ", refunds ");
    rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, record->refunds);
    rows_literal(builder, ", voided ");
    rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, record->voided);
    rows_literal(builder, ".\n");
}

static void put_payments(rows *builder, const money_sales_shared_night *record) {
    int64_t paid = view_money_add(view_money_add(record->cash_cents, record->card_cents), record->other_pay_cents);
    rows_literal(builder, "Paid ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, paid);
    rows_literal(builder, " EUR: cash ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, record->cash_cents);
    rows_literal(builder, ", card ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, record->card_cents);
    rows_literal(builder, ", other ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, record->other_pay_cents);
    rows_literal(builder, "; this includes tips ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, record->tip_cents);
    rows_literal(builder, ".\nTips ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, record->tip_cents);
    rows_literal(builder, " EUR: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not ");
    rows_literal(builder, "included.\n");
    put_counts(builder, record);
}

static void put_imported_income(rows *builder, const money_sales_shared_night *record) {
    rows_literal(builder, "Income ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, view_money_income(record));
    rows_literal(builder, " EUR (gross, VAT included): bar ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, record->bar_cents);
    rows_literal(builder, ", door ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, record->door_cents);
    rows_literal(builder, ".\n");
}

static void put_income(rows *builder, const view_money_night *current) {
    if (current->record == NULL) {
        rows_literal(builder, "No income recorded.\n");
    } else if (current->record->source == MONEY_SOURCE_TOTALS) {
        put_imported_income(builder, current->record);
    } else {
        put_receipts_income(builder, current);
        put_payments(builder, current->record);
    }
}

static void put_notes(rows *builder, const money_sales_shared_night *stored) {
    if (stored == NULL) return;
    if (stored->open > 0) {
        rows_literal(builder, "Open receipts, not counted until completed: ");
        rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, stored->open);
        rows_literal(builder, ", paid ");
        rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, stored->open_cents);
        rows_literal(builder, " EUR.\n");
    }
    if (stored->refused > 0) {
        rows_literal(builder, "Refused corrections: ");
        rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, stored->refused);
        rows_literal(builder, " deliveries for receipts older than the kept window; the totals above may be off by ");
        rows_literal(builder, "them.\n");
    }
    if (stored->totals_dropped != 0) {
        rows_literal(builder, "Imported night totals for this night were replaced by POS receipts.\n");
    }
}

static void put_forecast_lines(rows *builder, const view_money_night *current) {
    if (current->forecast == NULL) {
        rows_literal(builder, "Forecast: none.\n");
        return;
    }
    rows_literal(builder, "Forecast ");
    view_money_put_forecast(builder, current->forecast);
    rows_literal(builder, ".\n");
    if (!current->started) return;
    rows_literal(builder, current->final ? "Difference to expected: " : "Difference to expected so far: ");
    view_money_put_difference(builder, current);
    rows_literal(builder, ".\n");
}

void view_money_fill_get(rows *builder, const void *subject) {
    const view_money_subject *view_subject = subject;
    view_money_night current;
    view_money_night_of(view_subject, view_subject->answered->night, &current);
    rows_begin(builder, VIEW_MONEY_SHAPE_HEAD);
    put_state_line(builder, view_subject, &current);
    put_events_line(builder, &current);
    put_income(builder, &current);
    put_notes(builder, current.stored);
    put_forecast_lines(builder, &current);
    if (money_sales_shared_nights_full(view_subject->sales)) view_money_put_table_full(builder);
}
