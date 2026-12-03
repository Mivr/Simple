#ifndef SYSTEMS_MONEY_SHARED_MONEY_SALES_SHARED_SRC_MONEY_SALES_SHARED_PART_H
#define SYSTEMS_MONEY_SHARED_MONEY_SALES_SHARED_SRC_MONEY_SALES_SHARED_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum {
    MONEY_SALES_SHARED_NIGHT_ABSENT = MONEY_SALES_SHARED_NIGHTS_CAP,
    MONEY_SALES_SHARED_KEPT_ABSENT = MONEY_SALES_SHARED_KEPT_CAP
};

bool money_sales_shared_night_valid(int32_t night);
uint32_t money_sales_shared_nights_used(const money_sales_shared_sales *state);
uint32_t money_sales_shared_night_lower(const money_sales_shared_sales *state, int32_t night);
uint32_t money_sales_shared_night_index(const money_sales_shared_sales *state, int32_t night);
uint32_t money_sales_shared_kept_index(const money_sales_shared_sales *state, uint32_t receipt);
bool money_sales_shared_lane_valid(uint8_t lane_register);
uint32_t money_sales_shared_lane_of(uint8_t lane_register);

void money_sales_shared_normalise(money_sales_receipt *receipt);
bool money_sales_shared_receipt_valid(const money_sales_receipt *receipt);
bool money_sales_shared_totals_valid(const money_sales_night_totals *totals);

money_sales_shared_kept money_sales_shared_kept_of(const money_sales_receipt *receipt);
void money_sales_shared_count(uint32_t *counter);
void money_sales_shared_add_cents(int64_t *column, int64_t delta);
void money_sales_shared_tally_add(money_sales_shared_night *night, const money_sales_shared_kept *kept);
void money_sales_shared_tally_remove(money_sales_shared_night *night, const money_sales_shared_kept *kept);

#endif
