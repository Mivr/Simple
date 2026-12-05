#ifndef TOOLS_CONVERT_MONEY_TESTS_MONEY_OLD_SALES_H
#define TOOLS_CONVERT_MONEY_TESTS_MONEY_OLD_SALES_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/convert/money/tests/money_generated.h"

bool old_sales_fold_log(const unsigned char *log, uint64_t size);
void old_sales_view(int32_t night, night_view *view);

#endif
