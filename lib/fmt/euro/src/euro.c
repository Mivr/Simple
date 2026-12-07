#include "lib/fmt/euro/euro.h"

#include <stddef.h>

enum { ROUNDING_HALF = EURO_BGN_PER_EUR_SCALED / 2 };

int64_t euro_input_max(void) {
    return (INT64_MAX - ROUNDING_HALF) / EURO_BGN_RATE_SCALE;
}

static bool bgn_in_range(int64_t cents) {
    return cents <= euro_input_max() && cents >= -euro_input_max();
}

static int64_t bgn_magnitude_to_euro(int64_t magnitude) {
    return (magnitude * EURO_BGN_RATE_SCALE + ROUNDING_HALF) / EURO_BGN_PER_EUR_SCALED;
}

bool euro_from_cents(int64_t cents, uint16_t currency, int64_t *euro_cents) {
    int64_t magnitude;
    if (euro_cents == NULL) {
        return false;
    }
    *euro_cents = 0;
    if (currency == EURO_CURRENCY_EUR) {
        *euro_cents = cents;
        return true;
    }
    if (currency != EURO_CURRENCY_BGN || !bgn_in_range(cents)) {
        return false;
    }
    magnitude = bgn_magnitude_to_euro(cents < 0 ? -cents : cents);
    *euro_cents = cents < 0 ? -magnitude : magnitude;
    return true;
}
