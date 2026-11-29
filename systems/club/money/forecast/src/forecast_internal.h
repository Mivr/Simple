#ifndef FORECAST_SRC_INTERNAL_H
#define FORECAST_SRC_INTERNAL_H

#include "systems/club/money/forecast/forecast.h"

enum { FORECAST_VALID = 0 };

const ev_type_t *forecast_row(uint16_t type);
uint32_t forecast_stored(const forecast_slice_t *s);
uint32_t forecast_lower_bound(const forecast_slice_t *s, int32_t night);
uint8_t forecast_put_problem(const forecast_t *put);
uint8_t forecast_drop_problem(const forecast_night_id_t *drop);
#endif
