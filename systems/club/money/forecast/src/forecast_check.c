#include "systems/club/money/forecast/src/forecast_internal.h"

enum { FORECAST_HAS_ANY = FORECAST_HAS_LOW | FORECAST_HAS_HIGH | FORECAST_HAS_BAR | FORECAST_HAS_DOOR };

static bool night_in_range(int32_t night) {
    return night >= FORECAST_NIGHT_MIN && night <= FORECAST_NIGHT_MAX;
}

static bool fields_valid(const forecast_t *put) {
    if ((put->has & ~FORECAST_HAS_ANY) != 0) return false;
    if (put->source != FORECAST_SOURCE_IMPORT && put->source != FORECAST_SOURCE_HAND) return false;
    return put->reserved[0] == 0 && put->reserved[1] == 0 && put->made_utc > 0;
}

static bool cents_in_range(int64_t cents) {
    return cents >= 0 && cents <= FORECAST_MAX_CENTS;
}

static bool amounts_in_range(const forecast_t *put) {
    return cents_in_range(put->low_cents) && cents_in_range(put->expected_cents) &&
           cents_in_range(put->high_cents) && cents_in_range(put->bar_cents) && cents_in_range(put->door_cents);
}

static bool part_declared(int64_t cents, uint8_t has, uint8_t bit) {
    return cents == 0 || (has & bit) != 0;
}

static bool parts_declared(const forecast_t *put) {
    return part_declared(put->low_cents, put->has, FORECAST_HAS_LOW) &&
           part_declared(put->high_cents, put->has, FORECAST_HAS_HIGH) &&
           part_declared(put->bar_cents, put->has, FORECAST_HAS_BAR) &&
           part_declared(put->door_cents, put->has, FORECAST_HAS_DOOR);
}

static bool parts_ordered(const forecast_t *put) {
    if ((put->has & FORECAST_HAS_LOW) != 0 && put->low_cents > put->expected_cents) return false;
    if ((put->has & FORECAST_HAS_HIGH) != 0 && put->high_cents < put->expected_cents) return false;
    return put->bar_cents + put->door_cents <= put->expected_cents;
}

uint8_t forecast_put_problem(const forecast_t *put) {
    if (!fields_valid(put)) return FORECAST_REJECT_BAD_FIELD;
    if (!night_in_range(put->night)) return FORECAST_REJECT_BAD_NIGHT;
    if (!amounts_in_range(put) || !parts_declared(put) || !parts_ordered(put)) return FORECAST_REJECT_BAD_AMOUNT;
    return FORECAST_VALID;
}

uint8_t forecast_drop_problem(const forecast_night_id_t *drop) {
    if (drop->reserved != 0) return FORECAST_REJECT_BAD_FIELD;
    if (!night_in_range(drop->night)) return FORECAST_REJECT_BAD_NIGHT;
    return FORECAST_VALID;
}
