#ifndef LEDGERTOOL_TESTS_LTSTORY_H
#define LEDGERTOOL_TESTS_LTSTORY_H

#include <stdbool.h>

#include "systems/club/money/ledgertool/tests/ltfx.h"

typedef enum {
    LTSTORY_HISTORY,
    LTSTORY_LEMONS,
    LTSTORY_TILL_FRIDAY,
    LTSTORY_BAR_SHIFT,
    LTSTORY_SET_FEE,
    LTSTORY_VOID_FEE,
    LTSTORY_REPLACE_FEE,
    LTSTORY_TILL_SATURDAY,
    LTSTORY_COUNT,
    LTSTORY_MORNING
} ltstory_step_t;

bool ltstory_history(void);
bool ltstory_prepare(ltstory_step_t step);
const char *ltstory_run(ltstory_step_t step, bool *is_error);
bool ltstory_through(ltstory_step_t last);
#endif
