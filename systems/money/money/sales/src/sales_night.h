#ifndef SYSTEMS_MONEY_MONEY_SALES_SRC_SALES_NIGHT_H
#define SYSTEMS_MONEY_MONEY_SALES_SRC_SALES_NIGHT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/sales/sales.h"

enum { SALES_VALID = 0, SALES_CHANGED_HOURS = 2 };

typedef struct sales_bucket {
    uint32_t lane;
    uint32_t hour;
    money_sales_hour value;
} sales_bucket;

typedef struct sales_change {
    const money_sales_shared_night *record;
    int64_t mark;
    int32_t night;
    uint8_t source;
    uint8_t final;
    uint8_t source_before;
    uint8_t final_before;
    uint32_t buckets;
    sales_bucket bucket[SALES_CHANGED_HOURS];
} sales_change;

void sales_normalise(money_sales_receipt *receipt);
uint8_t sales_receipt_problem(const money_sales_receipt *receipt);
bool sales_mark_valid(int64_t up_to_utc);
money_sales_shared_kept sales_kept_of(const money_sales_receipt *receipt);
bool sales_kept_matches(const money_sales_shared_kept *kept, const money_sales_receipt *receipt);
int64_t sales_total_in_range(int64_t cents);

bool sales_change_open(sales_change *change, const money_sales_shared_sales *part, int32_t night, int64_t mark);
void sales_change_withdraw(sales_change *change, const money_sales_shared_kept *kept);
void sales_change_add(sales_change *change, const money_sales_receipt *receipt);
void sales_change_mark(sales_change *change, int64_t mark);
bool sales_change_differs(const sales_change *change);
void sales_change_fixed(const sales_change *change, money_sales_night_figures *fixed);
void sales_change_hours(const sales_change *change, unsigned char *tail);
void sales_change_publish(const sales_change *change, ev_out *out);

#endif
