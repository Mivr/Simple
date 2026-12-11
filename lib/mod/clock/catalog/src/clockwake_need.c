#include "lib/mod/clock/catalog/clockwake.h"

enum { CLOCKWAKE_TOP_BIT = 2048 };

uint32_t clockwake_fold(uint32_t wake_s, const clock_wake *wake) {
    uint32_t asked = wake->after_s > 1u ? wake->after_s : 1u;
    if (wake_s == 0 || asked < wake_s) return asked;
    return wake_s;
}

static uint32_t seconds_of(int64_t until_s) {
    uint32_t seconds = 0;
    int64_t left = until_s;
    for (uint32_t bit = CLOCKWAKE_TOP_BIT; bit > 0; bit /= 2u) {
        if (left < bit) continue;
        left -= bit;
        seconds += bit;
    }
    return seconds;
}

clockwake_need clockwake_data(int64_t until_s, bool time_known) {
    clockwake_need need = {.seconds = CLOCKWAKE_UNKNOWN_S, .data_time = true};
    if (!time_known) return need;
    if (until_s >= 1 && until_s < CLOCKWAKE_DATA_MAX_S) {
        need.seconds = seconds_of(until_s);
        return need;
    }
    need.seconds = until_s < 1 ? 1u : CLOCKWAKE_DATA_MAX_S;
    return need;
}

clockwake_need clockwake_least(clockwake_need first, clockwake_need second) {
    if (first.seconds == 0) return second;
    if (second.seconds == 0) return first;
    if (second.seconds < first.seconds) return second;
    if (second.seconds == first.seconds && !second.data_time) return second;
    return first;
}
