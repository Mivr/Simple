#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcat/evcat.h"

static unsigned char payload[CLOCK_TICK_BYTES + 1];

static uint32_t tick_build(uint32_t missed) {
    clock_tick fixed = {.missed = missed};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    return (uint32_t)sizeof fixed;
}

static void t_tick_of_exactly_its_size_is_valid(ctest_t *test) {
    uint32_t length = tick_build(0);
    CHECK_EQ_U64(test, length, CLOCK_TICK_BYTES);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&clock_tick_entry, payload, length), EVCAT_VALID);
}

static void t_tick_one_byte_short_is_short(ctest_t *test) {
    uint32_t length = tick_build(0);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, 0), EVCAT_SHORT);
}

static void t_tick_one_byte_over_is_long(ctest_t *test) {
    uint32_t length = tick_build(0);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, length + 1), EVCAT_LONG);
}

static void t_tick_accepts_any_missed_count(ctest_t *test) {
    uint32_t length = tick_build(UINT32_MAX);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&clock_tick_entry, payload, length), EVCAT_VALID);
    length = tick_build(1);
    CHECK_EQ_I64(test, evcat_values(&clock_tick_entry, payload, length), EVCAT_VALID);
}

static void t_tick_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = tick_build(0);
    for (size_t index = 0; index < sizeof(((clock_tick *)0)->reserved); index++) {
        payload[offsetof(clock_tick, reserved) + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, length), EVCAT_NOT_ZERO);
        payload[offsetof(clock_tick, reserved) + index] = 0;
    }
}

CTEST_SUITE("clock_payload",
            {"tick_of_exactly_its_size_is_valid", t_tick_of_exactly_its_size_is_valid},
            {"tick_one_byte_short_is_short", t_tick_one_byte_short_is_short},
            {"tick_one_byte_over_is_long", t_tick_one_byte_over_is_long},
            {"tick_accepts_any_missed_count", t_tick_accepts_any_missed_count},
            {"tick_reserved_bytes_must_be_zero", t_tick_reserved_bytes_must_be_zero})
