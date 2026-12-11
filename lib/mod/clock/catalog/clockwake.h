#ifndef LIB_MOD_CLOCK_CATALOG_CLOCKWAKE_H
#define LIB_MOD_CLOCK_CATALOG_CLOCKWAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { CLOCKWAKE_DATA_MAX_S = 3600, CLOCKWAKE_UNKNOWN_S = 60 };

typedef struct clockwake_need {
    uint32_t seconds;
    bool data_time;
} clockwake_need;

typedef clockwake_need (*clockwake_need_fn)(const ev_view *view, int64_t time_us);

typedef struct clockwake_probe {
    const char *selector;
    uint32_t wake_offset;
    clockwake_need_fn need;
} clockwake_probe;

uint32_t clockwake_fold(uint32_t wake_s, const clock_wake *wake);
clockwake_need clockwake_data(int64_t until_s, bool time_known);
clockwake_need clockwake_least(clockwake_need first, clockwake_need second);
bool clockwake_after_tick(ev_out *out, uint16_t kind, clockwake_need need, const clock_tick *tick);
bool clockwake_after_step(ev_out *out, uint16_t kind, clockwake_need need, uint32_t wake_s);
bool clockwake_after_start(ev_out *out, uint16_t kind, clockwake_need need);

#endif
