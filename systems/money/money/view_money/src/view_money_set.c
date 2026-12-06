#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_money/src/view_money_glue.h"

static void put_set(rows *builder, const money_answered_money *answered) {
    if (answered->replaced == 0) {
        rows_literal(builder, "Set.\n");
        return;
    }
    rows_literal(builder, "Set; it replaces the forecast made ");
    view_money_put_local_time(builder, answered->replaced_made_utc);
    rows_literal(builder, answered->replaced_source == MONEY_FORECAST_HAND ? " by hand" : " by import");
    rows_literal(builder, " (expected ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, answered->replaced_expected_cents);
    rows_literal(builder, " EUR).\n");
}

static void put_older(rows *builder, const view_money_subject *subject) {
    const forecast_record *stored = forecast_find(subject->forecasts, subject->answered->night);
    rows_literal(builder, "Refused: the stored forecast of ");
    words_put_date(builder, VIEW_MONEY_KEY_DATE, subject->answered->night);
    rows_literal(builder, " was made later (");
    view_money_put_local_time(builder, stored == NULL ? 0 : stored->made_utc);
    rows_literal(builder, ") than this call; nothing changed.\n");
}

static void put_refused(rows *builder, const view_money_subject *subject) {
    uint8_t reason = subject->answered->reason;
    if (reason == MONEY_FORECAST_REJECT_OLDER) {
        put_older(builder, subject);
    } else if (reason == MONEY_FORECAST_REJECT_FULL) {
        rows_literal(builder, "Refused: the forecast table is full (");
        rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, FORECAST_CAP);
        rows_literal(builder, " nights); nothing changed.\n");
    } else {
        rows_literal(builder, "Refused: the forecast is not valid (reason ");
        rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, reason);
        rows_literal(builder, "); nothing changed.\n");
    }
}

static void put_stored(rows *builder, const view_money_subject *subject) {
    int32_t night = subject->answered->night;
    const forecast_record *now = forecast_find(subject->forecasts, night);
    rows_literal(builder, "Forecast for night ");
    words_put_date(builder, VIEW_MONEY_KEY_DATE, night);
    rows_literal(builder, " (");
    view_money_put_weekday(builder, night, true);
    if (now == NULL) {
        rows_literal(builder, "): none.\n");
        return;
    }
    rows_literal(builder, "): ");
    view_money_put_forecast(builder, now);
    rows_literal(builder, ", gross (VAT included).\n");
}

void view_money_fill_set(rows *builder, const void *subject) {
    const view_money_subject *view_subject = subject;
    uint8_t outcome = view_subject->answered->outcome;
    rows_begin(builder, VIEW_MONEY_SHAPE_HEAD);
    if (outcome == MONEY_OUTCOME_CHANGED) put_set(builder, view_subject->answered);
    if (outcome == MONEY_OUTCOME_UNCHANGED) rows_literal(builder, "Unchanged.\n");
    if (outcome == MONEY_OUTCOME_REFUSED) put_refused(builder, view_subject);
    put_stored(builder, view_subject);
}
