#ifndef SYSTEMS_MONEY_MONEY_VIEW_MONEY_SRC_VIEW_MONEY_GLUE_H
#define SYSTEMS_MONEY_MONEY_VIEW_MONEY_SRC_VIEW_MONEY_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/forecast/forecast.h"
#include "systems/money/money/view_money/view_money.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    VIEW_MONEY_STATE_IMPORTED = 0,
    VIEW_MONEY_STATE_FINAL = 1,
    VIEW_MONEY_STATE_FINAL_EMPTY = 2,
    VIEW_MONEY_STATE_NOT_STARTED = 3,
    VIEW_MONEY_STATE_NOTHING_TAKEN = 4,
    VIEW_MONEY_STATE_RUNNING = 5,
    VIEW_MONEY_EVENT_CANCELLED = 3,
    VIEW_MONEY_UUID_BYTES = 36,
    VIEW_MONEY_NAME_BYTES = 56
};

typedef struct {
    const money_answered_money *answered;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
    const forecast_nights *forecasts;
    core_str_t text;
    int64_t now_utc;
} view_money_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_money_plan;

typedef struct {
    int64_t bar;
    int64_t door;
    int64_t other_register;
    int64_t cash;
    int64_t card;
    int64_t other_payment;
    int64_t tips;
} view_money_amounts;

typedef struct {
    int32_t night;
    uint8_t state;
    bool final;
    bool started;
    uint8_t reserved;
    int64_t start_utc;
    int64_t end_utc;
    const money_sales_shared_night *stored;
    const money_sales_shared_night *record;
    const forecast_record *forecast;
    const money_venue_event *events[VIEW_MONEY_EVENTS_PER_NIGHT];
    size_t event_count;
} view_money_night;

unsigned char *view_money_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const money_sales_shared_sales *view_money_read_sales(const ev_view *view);
const money_venue_venue *view_money_read_venue(const ev_view *view);
const forecast_nights *view_money_read_forecasts(const ev_view *view);

void view_money_on_answered_money(const ev_view *view, const ev_head *head, const money_answered_money *event,
                                  ev_out *out);
view_money_plan view_money_plan_for(const view_money_subject *subject, uint32_t tail_bytes);

void view_money_fill_bad_arguments(rows *builder, const void *subject);
void view_money_fill_broken(rows *builder, const void *subject);
void view_money_fill_get(rows *builder, const void *subject);
void view_money_fill_list(rows *builder, const void *subject);
void view_money_fill_set(rows *builder, const void *subject);

int64_t view_money_seconds_of(int64_t time_us);
int64_t view_money_add(int64_t left, int64_t right);
int64_t view_money_subtract(int64_t left, int64_t right);
int64_t view_money_income(const money_sales_shared_night *record);

void view_money_put_cents(rows *builder, int64_t cents);
void view_money_put_signed_cents(rows *builder, int64_t cents);
void view_money_put_percent(rows *builder, int64_t difference, int64_t expected);
void view_money_put_count(rows *builder, uint64_t count, const char *one, const char *many);
void view_money_put_date(rows *builder, int32_t night);
void view_money_put_weekday(rows *builder, int32_t night, bool full_name);
void view_money_put_local_time(rows *builder, int64_t utc);
void view_money_put_uuid(rows *builder, const uint8_t identity[16]);
void view_money_put_event_name(rows *builder, const money_venue_event *event);

void view_money_night_of(const view_money_subject *subject, int32_t night, view_money_night *view);
bool view_money_night_listed(const view_money_night *view);
void view_money_put_forecast(rows *builder, const forecast_record *forecast);
void view_money_put_versus(rows *builder, int64_t actual, int64_t expected);
void view_money_put_difference(rows *builder, const view_money_night *view);
void view_money_put_table_full(rows *builder);

void view_money_amounts_add(view_money_amounts *total, const money_sales_shared_night *record);
void view_money_put_income_sum(rows *builder, const view_money_amounts *amounts, bool with_other);
void view_money_put_payments_segments(rows *builder, const view_money_amounts *amounts);
void view_money_put_night_line(rows *builder, const view_money_night *view);

#endif
