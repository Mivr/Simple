#ifndef SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_DIRECT_H
#define SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/sales/sales.h"

enum { DIRECT_RECORDS = 72, DIRECT_RECORD_BYTES = 400 };

typedef struct direct_sink {
    uint16_t kinds[DIRECT_RECORDS];
    uint32_t lengths[DIRECT_RECORDS];
    unsigned char bytes[DIRECT_RECORDS][DIRECT_RECORD_BYTES];
    uint32_t reserves;
    uint32_t commits;
} direct_sink;

void direct_put(const money_sales_shared_sales *part, const money_sales_receipt *receipt, direct_sink *sink);
void direct_mark(const money_sales_shared_sales *part, int64_t up_to_utc, direct_sink *sink);
void direct_fold(money_sales_shared_sales *part, uint16_t kind, const void *bytes, uint32_t length);
void direct_fold_outputs(money_sales_shared_sales *part, const direct_sink *sink);
bool direct_outputs_valid(const direct_sink *sink);
uint32_t direct_count_of(const direct_sink *sink, uint16_t kind);

#endif
