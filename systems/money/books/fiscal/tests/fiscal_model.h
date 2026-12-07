#ifndef SYSTEMS_MONEY_BOOKS_FISCAL_TESTS_FISCAL_MODEL_H
#define SYSTEMS_MONEY_BOOKS_FISCAL_TESTS_FISCAL_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { MODEL_RECORDS = 2, MODEL_BYTES = 128, MODEL_FINE = 0 };

typedef struct model_result {
    uint32_t count;
    uint16_t kinds[MODEL_RECORDS];
    uint32_t lengths[MODEL_RECORDS];
    _Alignas(8) unsigned char bytes[MODEL_RECORDS][MODEL_BYTES];
} model_result;

typedef struct model_date {
    int32_t year;
    int32_t month;
    int32_t day;
} model_date;

model_date model_civil(int32_t day);
int32_t model_day_of(model_date date);
bool model_first_of_month(int32_t day);
bool fiscal_model_closed(const fiscal_book *book, int32_t month_day);
void fiscal_model_mark(fiscal_book *book, int32_t month_day, bool closed);

uint32_t model_devices_used(const fiscal_book *book);
uint32_t model_reports_used(const fiscal_book *book);
const books_fiscal_device_set *fiscal_model_device(const fiscal_book *book, uint32_t number);
uint32_t fiscal_model_position(const fiscal_book *book, const books_fiscal_report_set *key);
const books_fiscal_report_set *fiscal_model_held(const fiscal_book *book, const books_fiscal_report_set *key);
bool fiscal_model_active(const books_fiscal_device_set *device, int32_t month_day);
void fiscal_model_count(fiscal_book *book);

uint8_t model_device_fault(const books_fiscal_device_set *device);
uint8_t model_report_fault(const books_fiscal_report_set *report);
uint8_t model_report_range_fault(const books_fiscal_report_set *report);
bool model_call_fine(const call_request *call);
bool fiscal_model_zero(const void *bytes, uint32_t length);

void fiscal_model_fold(fiscal_book *book, uint16_t kind, const unsigned char *bytes);
void fiscal_model_decide(const fiscal_book *book, uint16_t kind, const unsigned char *bytes, model_result *result);
bool fiscal_model_in_ranges(uint16_t kind, const unsigned char *bytes);

#endif
