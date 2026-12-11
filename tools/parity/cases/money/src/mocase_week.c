#include <string.h>

#include "systems/club/calendar/cal/cal.h"
#include "systems/club/money/forecast/forecast.h"
#include "systems/club/money/sales/sales.h"
#include "tools/parity/cases/money/mocase_walk.h"

typedef struct week_event {
    const char *uuid;
    const char *date;
    int32_t hour;
    int32_t hours;
    const char *name;
    uint8_t status;
} week_event;

typedef struct week_run {
    uint32_t first;
    uint32_t count;
    const char *date;
    uint8_t reg;
    uint8_t status;
    uint8_t kind;
    int32_t cash;
    int32_t card;
    int32_t other;
    int32_t tip;
} week_run;

typedef struct week_totals {
    const char *date;
    int64_t bar;
    int64_t door;
} week_totals;

typedef struct week_forecast {
    const char *date;
    int64_t expected;
    uint8_t has;
    int64_t parts[4];
    uint8_t source;
    mocase_date_time made;
} week_forecast;

static const week_event events[] = {
    {"8a0c2f6e-51d3-4b7a-8e19-6c4d2b9f0a37", "2026-12-04", 22, 6, "Friday Session", 1},
    {"3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f10", "2026-12-05", 23, 7, "Deep Frequencies", 1},
    {"c7d94e21-0b6a-4f58-a3e2-91f05d8b6c4a", "2026-12-07", 21, 5, "Vinyl Monday", 1},
    {"00000000-0000-4000-8000-000000000003", "2026-12-12", 23, 5, "Late Room", 1},
    {"00000000-0000-4000-8000-000000000001", "2026-12-12", 14, 3, "Afternoon Tea Dance", 3},
    {"00000000-0000-4000-8000-000000000002", "2026-12-12", 19, 2, "", 1},
    {"00000000-0000-4000-8000-000000000011", "2026-12-08", 13, 1, "One", 1},
    {"00000000-0000-4000-8000-000000000012", "2026-12-08", 14, 1, "Two", 3},
    {"00000000-0000-4000-8000-000000000013", "2026-12-08", 15, 1, "Three", 1},
    {"00000000-0000-4000-8000-000000000014", "2026-12-08", 16, 1, "Four", 1},
    {"00000000-0000-4000-8000-000000000015", "2026-12-08", 17, 1, "Five", 1},
    {"00000000-0000-4000-8000-000000000016", "2026-12-08", 18, 1, "Six", 1},
};

static const week_totals totals[] = {
    {"2026-12-03", 90000, 10000},
    {"2026-11-30", 70000, 28000},
    {"2025-03-14", 70000, 28000},
};

static const week_run runs[] = {
    {1000, 31, "2026-12-04", SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1000, 0, 0, 0},
    {1100, 1, "2026-12-04", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 9000, 0, 0, 0},
    {1200, 47, "2026-12-04", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1114, 0, 80},
    {1300, 38, "2026-12-04", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1114, 0, 0},
    {1400, 1, "2026-12-04", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1120, 0, 0},
    {1500, 2, "2026-12-04", SALES_REG_BAR, SALES_STATUS_VOID, SALES_KIND_SALE, 0, 650, 0, 0},
    {2000, 20, "2026-12-05", SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1700, 0, 0, 0},
    {2100, 1, "2026-12-05", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 7000, 0, 0, 0},
    {2200, 107, "2026-12-05", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1048, 0, 40},
    {2400, 2, "2026-12-05", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1061, 0, 0},
    {2500, 1, "2026-12-05", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1062, 0, 0},
    {2600, 3, "2026-12-05", SALES_REG_BAR, SALES_STATUS_VOID, SALES_KIND_SALE, 0, 650, 0, 0},
    {2700, 1, "2026-12-05", SALES_REG_BAR, SALES_STATUS_OPEN, SALES_KIND_SALE, 0, 1000, 0, 0},
    {2701, 1, "2026-12-05", SALES_REG_BAR, SALES_STATUS_OPEN, SALES_KIND_SALE, 0, 850, 0, 0},
    {3000, 1, "2026-12-03", SALES_REG_OTHER, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 0, 2500, 0},
    {3100, 2, "2026-12-01", SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1000, 0, 0, 0},
    {3200, 2, "2026-12-06", SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1000, 0, 0, 0},
    {3300, 1, "2026-12-08", SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1000, 0, 0, 0},
    {4100, 1, "2026-11-20", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1000, 0, 0, 0},
    {4101, 1, "2026-11-20", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_REFUND, 2505, 0, 0, 0},
    {4200, 3, "2026-11-21", SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 10000000, 0, 0},
    {4300, 1, "2026-11-22", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 2001, 0, 0, 0},
    {4400, 1, "2026-11-23", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1999, 0, 0, 0},
    {4500, 1, "2026-11-24", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 2000, 0, 0, 0},
    {4600, 1, "2026-11-25", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 2003, 0, 0, 0},
    {4700, 1, "2026-11-27", SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 4200, 0, 0, 0},
};

static const week_forecast forecasts[] = {
    {"2026-12-04", 120000, 0, {0, 0, 0, 0}, FORECAST_SOURCE_IMPORT, {"2026-12-01", 11, 30}},
    {"2026-12-05", 140000, 15, {110000, 170000, 105000, 35000}, FORECAST_SOURCE_IMPORT, {"2026-12-01", 11, 30}},
    {"2026-12-07", 60000, 0, {0, 0, 0, 0}, FORECAST_SOURCE_IMPORT, {"2026-12-01", 11, 30}},
    {"2026-12-12", 130000, 0, {0, 0, 0, 0}, FORECAST_SOURCE_IMPORT, {"2026-12-01", 11, 30}},
    {"2026-11-20", 10000, 0, {0, 0, 0, 0}, FORECAST_SOURCE_HAND, {"2026-11-10", 9, 5}},
    {"2026-11-21", 100000000, 0, {0, 0, 0, 0}, FORECAST_SOURCE_IMPORT, {"2026-11-10", 9, 5}},
    {"2026-11-22", 2000, 0, {0, 0, 0, 0}, FORECAST_SOURCE_IMPORT, {"2026-11-10", 9, 5}},
    {"2026-11-23", 2000, 0, {0, 0, 0, 0}, FORECAST_SOURCE_IMPORT, {"2026-11-10", 9, 5}},
    {"2026-11-24", 2000, 0, {0, 0, 0, 0}, FORECAST_SOURCE_IMPORT, {"2026-11-10", 9, 5}},
    {"2026-11-25", 2000, 0, {0, 0, 0, 0}, FORECAST_SOURCE_IMPORT, {"2026-11-10", 9, 5}},
    {"2026-11-26", 2000, 0, {0, 0, 0, 0}, FORECAST_SOURCE_IMPORT, {"2026-11-10", 9, 5}},
    {"2026-11-27", 0, 15, {0, 0, 0, 0}, FORECAST_SOURCE_IMPORT, {"2026-11-10", 9, 5}},
    {"2027-07-10", 50000, 0, {0, 0, 0, 0}, FORECAST_SOURCE_IMPORT, {"2027-07-06", 13, 0}},
};

static bool put_events(const mocase_sink *sink) {
    for (size_t index = 0; index < sizeof events / sizeof events[0]; index++) {
        mocase_event_spec spec = {events[index].uuid, 0, events[index].hour, events[index].hours, events[index].name, events[index].status};
        if (!mocase_day_of(events[index].date, &spec.day) || !mocase_put_event(sink, &spec)) {
            return false;
        }
    }
    return true;
}

static bool put_totals(const mocase_sink *sink) {
    for (size_t index = 0; index < sizeof totals / sizeof totals[0]; index++) {
        sales_night_totals_t payload;
        mocase_kind kind = mocase_kind_of(sales_types, sales_n_types, SALES_NIGHT_TOTALS_SET);
        memset(&payload, 0, sizeof payload);
        if (!mocase_day_of(totals[index].date, &payload.night)) {
            return false;
        }
        payload.bar_cents = totals[index].bar;
        payload.door_cents = totals[index].door;
        if (!mocase_put_row(sink, &kind, &payload, sizeof payload)) {
            return false;
        }
    }
    return true;
}

static bool put_receipt(const mocase_sink *sink, const week_run *run, uint32_t index) {
    sales_receipt_t payload;
    mocase_kind kind = mocase_kind_of(sales_types, sales_n_types, SALES_RECEIPT_SET);
    memset(&payload, 0, sizeof payload);
    payload.receipt = run->first + index;
    if (!mocase_day_of(run->date, &payload.night)) {
        return false;
    }
    if (run->status == SALES_STATUS_COMPLETE) {
        payload.complete_utc = mocase_night_start(payload.night) + 21600 + payload.receipt % 3600u;
    }
    payload.cash_cents = run->cash;
    payload.card_cents = run->card;
    payload.other_cents = run->other;
    payload.tip_cents = run->tip;
    payload.reg = run->reg;
    payload.status = run->status;
    payload.kind = run->kind;
    return mocase_put_row(sink, &kind, &payload, sizeof payload);
}

static bool put_runs(const mocase_sink *sink) {
    for (size_t index = 0; index < sizeof runs / sizeof runs[0]; index++) {
        for (uint32_t number = 0; number < runs[index].count; number++) {
            if (!put_receipt(sink, &runs[index], number)) {
                return false;
            }
        }
    }
    return true;
}

static bool put_forecast(const mocase_sink *sink, const week_forecast *row) {
    forecast_t payload;
    mocase_kind kind = mocase_kind_of(forecast_types, forecast_n_types, FORECAST_SET);
    memset(&payload, 0, sizeof payload);
    if (!mocase_day_of(row->date, &payload.night)) {
        return false;
    }
    payload.has = row->has;
    payload.source = row->source;
    payload.made_utc = mocase_local_utc(&row->made);
    payload.expected_cents = row->expected;
    payload.low_cents = row->parts[0];
    payload.high_cents = row->parts[1];
    payload.bar_cents = row->parts[2];
    payload.door_cents = row->parts[3];
    return mocase_put_row(sink, &kind, &payload, sizeof payload);
}

static bool put_forecasts(const mocase_sink *sink) {
    for (size_t index = 0; index < sizeof forecasts / sizeof forecasts[0]; index++) {
        if (!put_forecast(sink, &forecasts[index])) {
            return false;
        }
    }
    return true;
}

bool mocase_walk_week(const mocase_sink *sink) {
    return put_events(sink) && put_totals(sink) && put_runs(sink) && put_forecasts(sink);
}

bool mocase_walk_mark(const mocase_sink *sink, mocase_facts_kind kind) {
    sales_taken_up_to_t mark;
    mocase_date_time week_mark = {"2026-12-06", 12, 0};
    mocase_date_time running_mark = {"2026-12-06", 3, 12};
    if (kind == MOCASE_FACTS_UNMARKED) {
        return true;
    }
    mark.up_to_utc = mocase_local_utc(kind == MOCASE_FACTS_RUNNING ? &running_mark : &week_mark);
    mocase_kind row = mocase_kind_of(sales_types, sales_n_types, SALES_TAKEN_UP_TO);
    return mocase_put_row(sink, &row, &mark, sizeof mark);
}
