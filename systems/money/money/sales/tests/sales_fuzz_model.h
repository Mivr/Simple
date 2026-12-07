#ifndef SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_FUZZ_MODEL_H
#define SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_FUZZ_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/sales/tests/sales_bench.h"
#include "systems/money/money/sales/tests/sales_direct.h"

void sales_fmodel_put(const money_sales_shared_sales *part, const money_sales_receipt *receipt, direct_sink *predicted,
                money_sales_shared_sales *after);
void fmodel_mark(const money_sales_shared_sales *part, int64_t up_to_utc, direct_sink *predicted,
                 money_sales_shared_sales *after);
bool fmodel_same_outputs(const direct_sink *predicted, const direct_sink *actual);

#endif
