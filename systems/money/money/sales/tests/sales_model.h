#ifndef SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_MODEL_H
#define SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/sales/sales.h"

uint32_t smodel_random_below(uint64_t *state, uint32_t bound);
money_sales_receipt smodel_invent(uint64_t *state, uint32_t receipt, int32_t night);
void smodel_normalise(money_sales_receipt *receipt);
void smodel_expect(money_sales_shared_night *night, const money_sales_receipt *receipt);
bool smodel_kept_is(const money_sales_shared_kept *kept, const money_sales_receipt *receipt);

#endif
