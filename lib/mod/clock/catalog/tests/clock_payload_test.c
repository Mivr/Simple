#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcat/evcat.h"

static unsigned char payload[CLOCK_TICK_BYTES + 1];

static uint32_t tick_build(uint32_t missed, uint32_t at_s, uint32_t asked_s) {
    clock_tick fixed = {.missed = missed, .at_s = at_s, .asked_s = asked_s};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    return (uint32_t)sizeof fixed;
}

static uint32_t wake_build(uint32_t after_s, uint32_t from_s) {
    clock_wake fixed = {.after_s = after_s, .from_s = from_s};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    return (uint32_t)sizeof fixed;
}

static void t_tick_of_exactly_its_size_is_valid(ctest_t *test) {
    uint32_t length = tick_build(0, 0, 0);
    CHECK_EQ_U64(test, length, CLOCK_TICK_BYTES);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&clock_tick_entry, payload, length), EVCAT_VALID);
}

static void t_tick_one_byte_short_is_short(ctest_t *test) {
    uint32_t length = tick_build(0, 0, 0);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, 8), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, 0), EVCAT_SHORT);
}

static void t_tick_one_byte_over_is_long(ctest_t *test) {
    uint32_t length = tick_build(0, 0, 0);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, length + 1), EVCAT_LONG);
}

static void t_tick_accepts_any_missed_count(ctest_t *test) {
    uint32_t length = tick_build(UINT32_MAX, 0, 0);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&clock_tick_entry, payload, length), EVCAT_VALID);
    length = tick_build(1, 0, 0);
    CHECK_EQ_I64(test, evcat_values(&clock_tick_entry, payload, length), EVCAT_VALID);
}

static void t_tick_accepts_any_at_s_and_asked_s(ctest_t *test) {
    uint32_t length = tick_build(0, UINT32_MAX, UINT32_MAX);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&clock_tick_entry, payload, length), EVCAT_VALID);
    length = tick_build(0, 1, UINT32_MAX);
    CHECK_EQ_I64(test, evcat_values(&clock_tick_entry, payload, length), EVCAT_VALID);
    length = tick_build(0, UINT32_MAX, 1);
    CHECK_EQ_I64(test, evcat_values(&clock_tick_entry, payload, length), EVCAT_VALID);
}

static void t_tick_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = tick_build(0, 0, 0);
    for (size_t index = 0; index < sizeof(((clock_tick *)0)->reserved); index++) {
        payload[offsetof(clock_tick, reserved) + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, payload, length), EVCAT_NOT_ZERO);
        payload[offsetof(clock_tick, reserved) + index] = 0;
    }
}

static void t_wake_of_exactly_its_size_is_valid_and_its_ends_are_refused(ctest_t *test) {
    uint32_t length = wake_build(0, 0);
    CHECK_EQ_U64(test, length, CLOCK_WAKE_BYTES);
    CHECK_EQ_I64(test, evcat_layout(&clock_wake_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&clock_wake_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&clock_wake_entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&clock_wake_entry, payload, length + 1), EVCAT_LONG);
}

static void t_wake_accepts_any_after_s_and_from_s(ctest_t *test) {
    const uint32_t values[] = {0, 1, 600, 3600, UINT32_MAX - 1, UINT32_MAX};
    for (size_t after = 0; after < sizeof values / sizeof values[0]; after++) {
        for (size_t from = 0; from < sizeof values / sizeof values[0]; from++) {
            uint32_t length = wake_build(values[after], values[from]);
            CHECK_EQ_I64(test, evcat_layout(&clock_wake_entry, payload, length), EVCAT_VALID);
            CHECK_EQ_I64(test, evcat_values(&clock_wake_entry, payload, length), EVCAT_VALID);
        }
    }
}

CTEST_SUITE("clock_payload",
            {"tick_of_exactly_its_size_is_valid", t_tick_of_exactly_its_size_is_valid},
            {"tick_one_byte_short_is_short", t_tick_one_byte_short_is_short},
            {"tick_one_byte_over_is_long", t_tick_one_byte_over_is_long},
            {"tick_accepts_any_missed_count", t_tick_accepts_any_missed_count},
            {"tick_accepts_any_at_s_and_asked_s", t_tick_accepts_any_at_s_and_asked_s},
            {"tick_reserved_bytes_must_be_zero", t_tick_reserved_bytes_must_be_zero},
            {"wake_of_exactly_its_size_is_valid_and_its_ends_are_refused",
             t_wake_of_exactly_its_size_is_valid_and_its_ends_are_refused},
            {"wake_accepts_any_after_s_and_from_s", t_wake_accepts_any_after_s_and_from_s})
