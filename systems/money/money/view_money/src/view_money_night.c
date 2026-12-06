#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_money/src/view_money_glue.h"

static uint8_t state_of(const view_money_subject *subject, const view_money_night *current) {
    if (current->record != NULL && current->record->source == MONEY_SOURCE_TOTALS) return VIEW_MONEY_STATE_IMPORTED;
    if (current->final) return current->record != NULL ? VIEW_MONEY_STATE_FINAL : VIEW_MONEY_STATE_FINAL_EMPTY;
    if (!current->started && current->record == NULL) return VIEW_MONEY_STATE_NOT_STARTED;
    if (money_sales_shared_taken_up_to(subject->sales) == 0) return VIEW_MONEY_STATE_NOTHING_TAKEN;
    return VIEW_MONEY_STATE_RUNNING;
}

void view_money_night_of(const view_money_subject *subject, int32_t night, view_money_night *current) {
    money_venue_span span;
    current->night = night;
    current->start_utc = eutime_night_start_utc(night, MONEY_VENUE_UTC_OFFSET_S);
    current->end_utc = eutime_night_start_utc(night + 1, MONEY_VENUE_UTC_OFFSET_S);
    current->stored = money_sales_shared_night_of(subject->sales, night);
    current->record = current->stored != NULL && current->stored->source != MONEY_SOURCE_NONE ? current->stored : NULL;
    current->forecast = forecast_find(subject->forecasts, night);
    current->final = money_sales_shared_night_final(subject->sales, night);
    current->started = subject->now_utc >= current->start_utc;
    span.from_utc = current->start_utc;
    span.to_utc = current->end_utc;
    current->event_count = money_venue_events_between(subject->venue, &span, current->events, VIEW_MONEY_EVENTS_PER_NIGHT);
    current->state = state_of(subject, current);
}

bool view_money_night_listed(const view_money_night *current) {
    return current->record != NULL || current->forecast != NULL || current->event_count > 0;
}

int64_t view_money_income(const money_sales_shared_night *record) {
    if (record == NULL) return 0;
    return view_money_add(view_money_add(record->bar_cents, record->door_cents), record->other_reg_cents);
}

static void put_part(rows *builder, const char *label, int64_t cents, bool *first) {
    if (!*first) rows_literal(builder, ", ");
    *first = false;
    rows_literal(builder, label);
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, cents);
}

static void put_optional_parts(rows *builder, const forecast_record *forecast) {
    bool first = true;
    bool range = (forecast->has & (FORECAST_PART_LOW | FORECAST_PART_HIGH)) != 0;
    bool parts = (forecast->has & (FORECAST_PART_BAR | FORECAST_PART_DOOR)) != 0;
    if (!range && !parts) return;
    rows_literal(builder, " (");
    if ((forecast->has & FORECAST_PART_LOW) != 0) put_part(builder, "low ", forecast->low_cents, &first);
    if ((forecast->has & FORECAST_PART_HIGH) != 0) put_part(builder, "high ", forecast->high_cents, &first);
    if (range && parts) rows_literal(builder, "; ");
    first = true;
    if ((forecast->has & FORECAST_PART_BAR) != 0) put_part(builder, "bar ", forecast->bar_cents, &first);
    if ((forecast->has & FORECAST_PART_DOOR) != 0) put_part(builder, "door ", forecast->door_cents, &first);
    rows_literal(builder, ")");
}

void view_money_put_forecast(rows *builder, const forecast_record *forecast) {
    words_put_euro(builder, VIEW_MONEY_KEY_AMOUNT, forecast->expected_cents);
    put_optional_parts(builder, forecast);
    rows_literal(builder, ", made ");
    view_money_put_local_time(builder, forecast->made_utc);
    rows_literal(builder, forecast->source == MONEY_FORECAST_HAND ? " by hand" : " by import");
}

void view_money_put_versus(rows *builder, int64_t actual, int64_t expected) {
    int64_t difference = view_money_subtract(actual, expected);
    words_put_signed(builder, VIEW_MONEY_KEY_AMOUNT, difference);
    rows_literal(builder, " (");
    view_money_put_percent(builder, difference, expected);
    rows_literal(builder, ")");
}

static void put_part_versus(rows *builder, const char *label, int64_t actual, int64_t expected) {
    int64_t difference = view_money_subtract(actual, expected);
    rows_literal(builder, label);
    words_put_signed(builder, VIEW_MONEY_KEY_AMOUNT, difference);
    rows_literal(builder, " EUR (");
    view_money_put_percent(builder, difference, expected);
    rows_literal(builder, ")");
}

void view_money_put_difference(rows *builder, const view_money_night *current) {
    const forecast_record *forecast = current->forecast;
    const money_sales_shared_night *record = current->record;
    put_part_versus(builder, "", view_money_income(record), forecast->expected_cents);
    if ((forecast->has & FORECAST_PART_BAR) != 0) {
        put_part_versus(builder, "; bar ", record == NULL ? 0 : record->bar_cents, forecast->bar_cents);
    }
    if ((forecast->has & FORECAST_PART_DOOR) != 0) {
        put_part_versus(builder, "; door ", record == NULL ? 0 : record->door_cents, forecast->door_cents);
    }
}

void view_money_put_table_full(rows *builder) {
    rows_literal(builder, "Warning: the income table is full (");
    rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, MONEY_SALES_SHARED_NIGHTS_CAP);
    rows_literal(builder, " nights); receipts for new nights are refused.\n");
}
