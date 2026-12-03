#ifndef EURO_H
#define EURO_H

#include <stdbool.h>
#include <stdint.h>

enum {
    EURO_CURRENCY_EUR = 978,
    EURO_CURRENCY_BGN = 975,
    EURO_BGN_PER_EUR_SCALED = 195583,
    EURO_BGN_RATE_SCALE = 100000
};

bool euro_from_cents(int64_t cents, uint16_t currency, int64_t *euro_cents);

int64_t euro_input_max(void);
#endif
