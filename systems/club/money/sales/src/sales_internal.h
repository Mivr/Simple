#ifndef SALES_SRC_INTERNAL_H
#define SALES_SRC_INTERNAL_H

#include "systems/club/money/sales/sales.h"

enum { SALES_VALID = 0, SALES_NIGHT_ABSENT = SALES_NIGHTS_CAP, SALES_KEPT_ABSENT = SALES_KEPT_CAP };

const ev_type_t *sales_row(uint16_t id);

bool sales_night_in_range(int32_t night);
void sales_normalise(sales_receipt_t *receipt);
uint8_t sales_receipt_problem(const sales_receipt_t *receipt);
uint8_t sales_totals_problem(const sales_night_totals_t *totals);
uint8_t sales_mark_problem(const sales_taken_up_to_t *mark);

uint32_t sales_nights_used(const sales_slice_t *slice);
uint32_t sales_night_lower_bound(const sales_slice_t *slice, int32_t night);
uint32_t sales_night_index(const sales_slice_t *slice, int32_t night);
uint32_t sales_kept_index(const sales_slice_t *slice, uint32_t receipt);

sales_kept_t sales_kept_of(const sales_receipt_t *receipt);
bool sales_kept_matches(const sales_kept_t *kept, const sales_receipt_t *receipt);
void sales_tally_add(sales_night_t *night, const sales_kept_t *kept);
void sales_tally_remove(sales_night_t *night, const sales_kept_t *kept);
bool sales_split_register(uint8_t reg);
uint32_t sales_split_row(uint8_t reg);
void sales_tally_time(sales_night_t *night, const sales_kept_t *kept, int64_t direction);
#endif
