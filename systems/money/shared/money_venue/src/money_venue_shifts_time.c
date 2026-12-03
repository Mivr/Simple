#include <stdint.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

int64_t money_venue_shifts_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return INT64_MIN;
    return time_us / MONEY_VENUE_MICROSECONDS;
}

int64_t money_venue_shifts_clamped_add(int64_t base, int64_t delta) {
    if (delta > 0 && base > INT64_MAX - delta) return INT64_MAX;
    if (delta < 0 && base < INT64_MIN - delta) return INT64_MIN;
    return base + delta;
}
