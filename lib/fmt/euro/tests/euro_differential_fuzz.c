#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "systems/club/invoices/invoices/invoices.h"

enum { INPUT_BYTES = 10, CURRENCY_BYTES = 2, BYTE_BITS = 8, FILL = 0x5A, SELECTOR_KINDS = 4 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static int64_t cents_of(const uint8_t *data) {
    uint64_t bits = 0;
    size_t index;
    for (index = 0; index < sizeof bits; index++) {
        bits |= (uint64_t)data[index] << (BYTE_BITS * index);
    }
    return (int64_t)bits;
}

static uint16_t currency_of(const uint8_t *data) {
    uint16_t raw = (uint16_t)(data[sizeof(uint64_t)] | (data[sizeof(uint64_t) + 1] << BYTE_BITS));
    static const uint16_t known[SELECTOR_KINDS] = {EURO_CURRENCY_EUR, EURO_CURRENCY_BGN, EURO_CURRENCY_BGN, 0};
    return raw < SELECTOR_KINDS ? known[raw] : raw;
}

static void require_agree(int64_t cents, uint16_t currency) {
    int64_t new_euro;
    int64_t old_euro;
    memset(&new_euro, FILL, sizeof new_euro);
    memset(&old_euro, FILL, sizeof old_euro);
    require(euro_from_cents(cents, currency, &new_euro) == invoices_to_euro(cents, currency, &old_euro));
    require(new_euro == old_euro);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    int64_t cents;
    uint16_t currency;
    if (size < INPUT_BYTES) {
        return 0;
    }
    cents = cents_of(data);
    currency = currency_of(data);
    require_agree(cents, currency);
    require_agree(cents >> (data[0] % 64), currency);
    require(euro_from_cents(cents, currency, NULL) == invoices_to_euro(cents, currency, NULL));
    return 0;
}
