#ifndef MONEYTOOL_H
#define MONEYTOOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/kit/kit.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/money/forecast/forecast.h"
#include "systems/club/money/sales/sales.h"

enum {
    MONEYTOOL_RANGE_MAX_NIGHTS = 62,
    MONEYTOOL_EVENTS_PER_NIGHT = 8,
    MONEYTOOL_NAMES_PER_LINE = 4,
    MONEYTOOL_EURO_MAX = 1000000
};

typedef struct {
    const sales_slice_t *sales;
    const forecast_slice_t *forecast;
    const cal_slice_t *cal;
    club_env_t env;
} moneytool_ctx_t;

extern const club_toolset_t moneytool_toolset;
#endif
