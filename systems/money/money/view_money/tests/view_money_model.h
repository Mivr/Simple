#ifndef SYSTEMS_MONEY_MONEY_VIEW_MONEY_TESTS_VIEW_MONEY_MODEL_H
#define SYSTEMS_MONEY_MONEY_VIEW_MONEY_TESTS_VIEW_MONEY_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/forecast/forecast.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { VM_TEXT_MAX = 40000, VM_EVENTS = 8, VM_OFFSET_S = 7200 };

typedef struct vm_input {
    const money_answered_money *answered;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
    const forecast_nights *forecasts;
    int64_t time_us;
    const unsigned char *tail;
    uint32_t tail_bytes;
} vm_input;

typedef struct vm_result {
    char text[VM_TEXT_MAX];
    size_t used;
    bool is_error;
} vm_result;

typedef struct vm_night {
    int32_t night;
    int state;
    bool final;
    bool started;
    int64_t start_utc;
    int64_t end_utc;
    const money_sales_shared_night *stored;
    const money_sales_shared_night *record;
    const forecast_record *forecast;
    const money_venue_event *events[VM_EVENTS];
    size_t event_count;
} vm_night;

enum { VM_IMPORTED, VM_FINAL, VM_FINAL_EMPTY, VM_NOT_STARTED, VM_NOTHING_TAKEN, VM_RUNNING };

void view_money_vm_compute(vm_result *result, const vm_input *input);

void view_money_vm_put(vm_result *result, const char *literal);
void vm_put_bytes(vm_result *result, const char *bytes, size_t length);
void vm_put_u64(vm_result *result, uint64_t value);
void vm_put_cents(vm_result *result, int64_t cents);
void vm_put_signed(vm_result *result, int64_t cents);
void vm_put_percent(vm_result *result, int64_t difference, int64_t expected);
void vm_put_date(vm_result *result, int32_t night);
void vm_put_weekday(vm_result *result, int32_t night, bool full_name);
void vm_put_time(vm_result *result, int64_t utc);
void vm_put_forecast(vm_result *result, const forecast_record *forecast);
void vm_put_event_name(vm_result *result, const money_venue_event *event);
void vm_put_count(vm_result *result, uint64_t count, const char *one, const char *many);
void vm_put_versus(vm_result *result, int64_t actual, int64_t expected);

int64_t vm_add(int64_t left, int64_t right);
int64_t vm_sub(int64_t left, int64_t right);
int64_t vm_income(const money_sales_shared_night *record);
void vm_night_of(const vm_input *input, int32_t night, vm_night *view);
bool vm_listed(const vm_night *view);
size_t vm_shown_bytes(const vm_result *result);

void vm_get(vm_result *result, const vm_input *input);
void view_money_vm_list(vm_result *result, const vm_input *input);

#endif
