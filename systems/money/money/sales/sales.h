#ifndef SYSTEMS_MONEY_MONEY_SALES_SALES_H
#define SYSTEMS_MONEY_MONEY_SALES_SALES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum {
    SALES_REJECT_BAD_NIGHT = 2,
    SALES_REJECT_BAD_AMOUNT = 3,
    SALES_REJECT_BAD_TIME = 4,
    SALES_TAKEN_STEP_S = 600,
    SALES_FIGURES_PER_RECEIPT = 2,
    SALES_FIGURES_PER_MARK = 64,
    SALES_FIGURES_TAIL_BYTES = MONEY_FIGURE_HOURS * MONEY_HOUR_BYTES,
    SALES_FIGURES_BYTES = MONEY_FIGURES_BYTES + SALES_FIGURES_TAIL_BYTES
};

typedef struct sales_figures {
    money_sales_night_figures fixed;
    money_sales_hour hours[MONEY_FIGURE_HOURS];
} sales_figures;

_Static_assert(sizeof(sales_figures) == SALES_FIGURES_BYTES, "the figures of a night are 392 bytes");
_Static_assert(offsetof(sales_figures, hours) == MONEY_FIGURES_BYTES, "the hours follow the fixed part");
_Static_assert(MONEY_FIGURE_HOURS == MONEY_SALES_SHARED_LANES * MONEY_SALES_SHARED_HOURS, "48 hours: door, then bar");

extern const ev_module sales_module;

bool sales_night_figures_of(const money_sales_shared_sales *part, int32_t night, sales_figures *figures);

#endif
