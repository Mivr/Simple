#ifndef SYSTEMS_MONEY_MONEY_FORECAST_TESTS_FORECAST_DIRECT_H
#define SYSTEMS_MONEY_MONEY_FORECAST_TESTS_FORECAST_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/forecast/forecast.h"

enum { DIRECT_RECORDS = 8, DIRECT_RECORD_BYTES = 128 };

typedef struct direct_sink {
    uint16_t kinds[DIRECT_RECORDS];
    uint32_t lengths[DIRECT_RECORDS];
    unsigned char bytes[DIRECT_RECORDS][DIRECT_RECORD_BYTES];
    uint32_t reserves;
    uint32_t commits;
} direct_sink;

void forecast_direct_put(const money_forecast_put *put, const forecast_nights *nights, int64_t time_us, direct_sink *sink);

#endif
