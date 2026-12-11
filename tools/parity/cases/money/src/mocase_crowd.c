#include <stdio.h>
#include <string.h>

#include "systems/club/money/forecast/forecast.h"
#include "systems/club/money/sales/sales.h"
#include "tools/parity/cases/money/mocase_walk.h"

enum { NIGHTS = 62, EVENTS_PER_NIGHT = 5, NAME_ROOM = 57, UUID_ROOM = 37, FIRST_HOUR = 13 };

static bool put_night_events(const mocase_sink *sink, int32_t day, uint32_t index) {
    char uuid[UUID_ROOM];
    char name[NAME_ROOM];
    for (uint32_t number = 0; number < EVENTS_PER_NIGHT; number++) {
        snprintf(uuid, sizeof uuid, "00000000-0000-4000-8000-%012u", index * 10u + number);
        snprintf(name, sizeof name, "Night %02u event %u with a long invented name for budgets", index, number);
        mocase_event_spec spec = {uuid, day, FIRST_HOUR + (int32_t)number, 1, name, 1};
        if (!mocase_put_event(sink, &spec)) {
            return false;
        }
    }
    return true;
}

static bool put_night_sale(const mocase_sink *sink, int32_t day, uint32_t index) {
    sales_receipt_t payload;
    mocase_kind kind = mocase_kind_of(sales_types, sales_n_types, SALES_RECEIPT_SET);
    memset(&payload, 0, sizeof payload);
    payload.receipt = index * 10u + 1u;
    payload.night = day;
    payload.complete_utc = mocase_night_start(day) + 21600 + payload.receipt % 3600u;
    payload.cash_cents = 1234;
    payload.card_cents = 5678;
    payload.other_cents = 90;
    payload.tip_cents = 12;
    payload.reg = SALES_REG_BAR;
    payload.status = SALES_STATUS_COMPLETE;
    payload.kind = SALES_KIND_SALE;
    return mocase_put_row(sink, &kind, &payload, sizeof payload);
}

static bool put_night_forecast(const mocase_sink *sink, int32_t day) {
    forecast_t payload;
    mocase_kind kind = mocase_kind_of(forecast_types, forecast_n_types, FORECAST_SET);
    mocase_date_time made = {"2026-12-01", 9, 0};
    memset(&payload, 0, sizeof payload);
    payload.night = day;
    payload.source = FORECAST_SOURCE_IMPORT;
    payload.made_utc = mocase_local_utc(&made);
    payload.expected_cents = 5000;
    return mocase_put_row(sink, &kind, &payload, sizeof payload);
}

static bool put_night(const mocase_sink *sink, int32_t first, uint32_t index) {
    int32_t day = first + (int32_t)index;
    return put_night_sale(sink, day, index) && put_night_forecast(sink, day) && put_night_events(sink, day, index);
}

bool mocase_walk_crowd(const mocase_sink *sink) {
    sales_taken_up_to_t mark;
    int32_t first = 0;
    int32_t last = 0;
    if (!mocase_day_of("2027-01-01", &first) || !mocase_day_of("2027-03-03", &last)) {
        return false;
    }
    for (uint32_t index = 0; index < NIGHTS; index++) {
        if (!put_night(sink, first, index)) {
            return false;
        }
    }
    mark.up_to_utc = mocase_night_start(last + 1);
    mocase_kind kind = mocase_kind_of(sales_types, sales_n_types, SALES_TAKEN_UP_TO);
    return mocase_put_row(sink, &kind, &mark, sizeof mark);
}
