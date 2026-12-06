#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 512 };

static unsigned char payload[PAYLOAD_CAP];

static uint32_t finish(const void *fixed, uint32_t fixed_bytes, uint32_t tail_bytes) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    memset(payload + fixed_bytes, 'x', tail_bytes);
    return fixed_bytes + tail_bytes;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

typedef struct span {
    size_t first;
    size_t count;
} span;

static void expect_reserved_zero(ctest_t *test, const ev_entry *entry, uint32_t length, span reserved) {
    for (size_t index = 0; index < reserved.count; index++) {
        payload[reserved.first + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(entry, payload, length), EVCAT_NOT_ZERO);
        payload[reserved.first + index] = 0;
    }
}

static void expect_fixed_only(ctest_t *test, const ev_entry *entry, uint32_t length, uint32_t bytes) {
    CHECK_EQ_U64(test, length, bytes);
    CHECK_EQ_I64(test, verdict(entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, length + 1), EVCAT_LONG);
}

static void t_issuer_at_its_minimum_is_valid_and_one_byte_short_is_short(ctest_t *test) {
    signin_issuer fixed = {.host_bytes = 0};
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    CHECK_EQ_U64(test, length, SIGNIN_ISSUER_BYTES);
    CHECK_EQ_I64(test, verdict(&signin_issuer_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&signin_issuer_entry, payload, length - 1), EVCAT_SHORT);
}

static void t_issuer_at_its_maximum_is_valid_and_one_byte_over_is_long(ctest_t *test) {
    signin_issuer fixed = {.host_bytes = SIGNIN_HOST_MAX};
    uint32_t length = finish(&fixed, sizeof fixed, SIGNIN_HOST_MAX);
    CHECK_EQ_U64(test, length, SIGNIN_ISSUER_BYTES + SIGNIN_HOST_MAX);
    CHECK_EQ_I64(test, verdict(&signin_issuer_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&signin_issuer_entry, payload, length + 1), EVCAT_LONG);
}

static void t_issuer_with_a_tail_off_its_host_is_refused(ctest_t *test) {
    signin_issuer fixed = {.host_bytes = 20};
    uint32_t length = finish(&fixed, sizeof fixed, 20);
    CHECK_EQ_I64(test, verdict(&signin_issuer_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&signin_issuer_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&signin_issuer_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&signin_issuer_entry, payload, SIGNIN_ISSUER_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_issuer_host_bytes_above_the_host_maximum_is_refused(ctest_t *test) {
    signin_issuer fixed = {.host_bytes = SIGNIN_HOST_MAX + 1};
    uint32_t length = finish(&fixed, sizeof fixed, SIGNIN_HOST_MAX + 1);
    CHECK_EQ_I64(test, evcat_layout(&signin_issuer_entry, payload, length), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_values(&signin_issuer_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_issuer_reserved_bytes_must_be_zero(ctest_t *test) {
    signin_issuer fixed = {.host_bytes = 4};
    uint32_t length = finish(&fixed, sizeof fixed, 4);
    expect_reserved_zero(test, &signin_issuer_entry, length, (span){offsetof(signin_issuer, reserved), SIGNIN_ISSUER_RESERVED_BYTES});
}

static void t_keys_wanted_has_exactly_its_fixed_size(ctest_t *test) {
    signin_keys_wanted fixed = {.reason = SIGNIN_NO_KEYS};
    expect_fixed_only(test, &signin_keys_wanted_entry, finish(&fixed, sizeof fixed, 0), SIGNIN_KEYS_WANTED_BYTES);
}

static void t_keys_wanted_reason_is_three_or_four(ctest_t *test) {
    signin_keys_wanted fixed = {.reason = SIGNIN_UNKNOWN_KEY};
    CHECK_EQ_I64(test, verdict(&signin_keys_wanted_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.reason = SIGNIN_NO_KEYS;
    CHECK_EQ_I64(test, verdict(&signin_keys_wanted_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.reason = SIGNIN_START;
    CHECK_EQ_I64(test, verdict(&signin_keys_wanted_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed.reason = SIGNIN_MANUAL;
    CHECK_EQ_I64(test, verdict(&signin_keys_wanted_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_keys_wanted_reserved_bytes_must_be_zero(ctest_t *test) {
    signin_keys_wanted fixed = {.reason = SIGNIN_NO_KEYS};
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_reserved_zero(test, &signin_keys_wanted_entry, length, (span){offsetof(signin_keys_wanted, reserved), SIGNIN_REASON_RESERVED_BYTES});
}

static void t_fetch_now_has_exactly_its_fixed_size(ctest_t *test) {
    signin_fetch_now fixed = {.reason = SIGNIN_MANUAL};
    expect_fixed_only(test, &signin_fetch_now_entry, finish(&fixed, sizeof fixed, 0), SIGNIN_FETCH_NOW_BYTES);
}

static void t_fetch_now_reason_is_manual_only(ctest_t *test) {
    signin_fetch_now fixed = {.reason = SIGNIN_MANUAL};
    CHECK_EQ_I64(test, verdict(&signin_fetch_now_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.reason = SIGNIN_NO_KEYS;
    CHECK_EQ_I64(test, verdict(&signin_fetch_now_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed.reason = SIGNIN_MANUAL + 1;
    CHECK_EQ_I64(test, verdict(&signin_fetch_now_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_fetch_now_reserved_bytes_must_be_zero(ctest_t *test) {
    signin_fetch_now fixed = {.reason = SIGNIN_MANUAL};
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_reserved_zero(test, &signin_fetch_now_entry, length, (span){offsetof(signin_fetch_now, reserved), SIGNIN_REASON_RESERVED_BYTES});
}

static signin_fetch_status status_fixed(void) {
    return (signin_fetch_status){.call = 9, .phase = SIGNIN_ENDED, .reason = SIGNIN_START, .outcome = 0, .keys = 2, .http_status = 200};
}

static void t_fetch_status_has_exactly_its_fixed_size(ctest_t *test) {
    signin_fetch_status fixed = status_fixed();
    expect_fixed_only(test, &signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0), SIGNIN_FETCH_STATUS_BYTES);
}

static void t_fetch_status_phase_and_reason_are_bounded(ctest_t *test) {
    signin_fetch_status fixed = status_fixed();
    fixed.phase = 0;
    CHECK_EQ_I64(test, verdict(&signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed = status_fixed();
    fixed.phase = SIGNIN_ENDED + 1;
    CHECK_EQ_I64(test, verdict(&signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed = status_fixed();
    fixed.reason = 0;
    CHECK_EQ_I64(test, verdict(&signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed.reason = SIGNIN_MANUAL + 1;
    CHECK_EQ_I64(test, verdict(&signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_fetch_status_outcome_and_keys_are_bounded(ctest_t *test) {
    signin_fetch_status fixed = status_fixed();
    fixed.outcome = SIGNIN_OUTCOME_MAX;
    fixed.keys = SIGNIN_KEY_COUNT_MAX;
    CHECK_EQ_I64(test, verdict(&signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.outcome = SIGNIN_OUTCOME_MAX + 1;
    CHECK_EQ_I64(test, verdict(&signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed.outcome = 0;
    fixed.keys = SIGNIN_KEY_COUNT_MAX + 1;
    CHECK_EQ_I64(test, verdict(&signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_fetch_status_http_status_and_retry_after_are_bounded(ctest_t *test) {
    signin_fetch_status fixed = status_fixed();
    fixed.http_status = SIGNIN_STATUS_MAX;
    fixed.retry_after_s = SIGNIN_RETRY_AFTER_MAX;
    CHECK_EQ_I64(test, verdict(&signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.http_status = SIGNIN_STATUS_MAX + 1;
    CHECK_EQ_I64(test, verdict(&signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed.http_status = 0;
    fixed.retry_after_s = SIGNIN_RETRY_AFTER_MAX + 1;
    CHECK_EQ_I64(test, verdict(&signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_fetch_status_call_skipped_and_dropped_take_any_value(ctest_t *test) {
    signin_fetch_status fixed = status_fixed();
    fixed.call = UINT32_MAX;
    fixed.skipped = UINT8_MAX;
    fixed.dropped = UINT8_MAX;
    CHECK_EQ_I64(test, verdict(&signin_fetch_status_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
}

CTEST_SUITE("signin_payload",
            {"issuer_at_its_minimum_is_valid_and_one_byte_short_is_short", t_issuer_at_its_minimum_is_valid_and_one_byte_short_is_short},
            {"issuer_at_its_maximum_is_valid_and_one_byte_over_is_long", t_issuer_at_its_maximum_is_valid_and_one_byte_over_is_long},
            {"issuer_with_a_tail_off_its_host_is_refused", t_issuer_with_a_tail_off_its_host_is_refused},
            {"issuer_host_bytes_above_the_host_maximum_is_refused", t_issuer_host_bytes_above_the_host_maximum_is_refused},
            {"issuer_reserved_bytes_must_be_zero", t_issuer_reserved_bytes_must_be_zero},
            {"keys_wanted_has_exactly_its_fixed_size", t_keys_wanted_has_exactly_its_fixed_size},
            {"keys_wanted_reason_is_three_or_four", t_keys_wanted_reason_is_three_or_four},
            {"keys_wanted_reserved_bytes_must_be_zero", t_keys_wanted_reserved_bytes_must_be_zero},
            {"fetch_now_has_exactly_its_fixed_size", t_fetch_now_has_exactly_its_fixed_size},
            {"fetch_now_reason_is_manual_only", t_fetch_now_reason_is_manual_only},
            {"fetch_now_reserved_bytes_must_be_zero", t_fetch_now_reserved_bytes_must_be_zero},
            {"fetch_status_has_exactly_its_fixed_size", t_fetch_status_has_exactly_its_fixed_size},
            {"fetch_status_phase_and_reason_are_bounded", t_fetch_status_phase_and_reason_are_bounded},
            {"fetch_status_outcome_and_keys_are_bounded", t_fetch_status_outcome_and_keys_are_bounded},
            {"fetch_status_http_status_and_retry_after_are_bounded", t_fetch_status_http_status_and_retry_after_are_bounded},
            {"fetch_status_call_skipped_and_dropped_take_any_value", t_fetch_status_call_skipped_and_dropped_take_any_value})
