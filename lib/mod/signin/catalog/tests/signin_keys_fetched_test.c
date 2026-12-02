#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 4096 };

static unsigned char payload[PAYLOAD_CAP];

static signin_keys_fetched fixed_with(uint16_t issuer_bytes, uint32_t keys_bytes) {
    return (signin_keys_fetched){.issuer_bytes = issuer_bytes, .keys_bytes = keys_bytes};
}

static uint32_t build(const signin_keys_fetched *fixed) {
    uint32_t tail = (uint32_t)fixed->issuer_bytes + fixed->keys_bytes;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, sizeof *fixed);
    memset(payload + sizeof *fixed, 'x', tail);
    return (uint32_t)sizeof *fixed + tail;
}

static evcat_validity verdict(uint32_t length) {
    evcat_validity layout = evcat_layout(&signin_keys_fetched_entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(&signin_keys_fetched_entry, payload, length);
}

static void t_keys_fetched_at_its_minimum_is_valid_and_one_byte_short_is_short(ctest_t *test) {
    signin_keys_fetched fixed = fixed_with(0, 0);
    uint32_t length = build(&fixed);
    CHECK_EQ_U64(test, length, SIGNIN_KEYS_FETCHED_BYTES);
    CHECK_EQ_I64(test, verdict(length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&signin_keys_fetched_entry, payload, length - 1), EVCAT_SHORT);
}

static void t_keys_fetched_at_its_maximum_is_valid_and_one_byte_over_is_long(ctest_t *test) {
    signin_keys_fetched fixed = fixed_with(SIGNIN_HOST_MAX, SIGNIN_KEYS_MAX);
    uint32_t length = build(&fixed);
    CHECK_EQ_U64(test, length, SIGNIN_KEYS_FETCHED_BYTES + SIGNIN_KEYS_FETCHED_TAIL_MAX);
    CHECK_EQ_I64(test, verdict(length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&signin_keys_fetched_entry, payload, length + 1), EVCAT_LONG);
}

static void t_keys_fetched_with_one_key_record_is_valid(ctest_t *test) {
    signin_keys_fetched fixed = fixed_with(22, KEYSET_KEY_RECORD_BYTES);
    uint32_t length = build(&fixed);
    CHECK_EQ_U64(test, length, SIGNIN_KEYS_FETCHED_BYTES + 22 + KEYSET_KEY_RECORD_BYTES);
    CHECK_EQ_I64(test, verdict(length), EVCAT_VALID);
}

static void t_keys_fetched_with_a_count_off_its_tail_is_refused(ctest_t *test) {
    signin_keys_fetched fixed = fixed_with(22, 2 * KEYSET_KEY_RECORD_BYTES);
    uint32_t length = build(&fixed);
    CHECK_EQ_I64(test, verdict(length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&signin_keys_fetched_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&signin_keys_fetched_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&signin_keys_fetched_entry, payload, SIGNIN_KEYS_FETCHED_BYTES + 22), EVCAT_TAIL_MISMATCH);
}

static void t_keys_fetched_counts_claiming_more_than_the_tail_holds_are_refused(ctest_t *test) {
    signin_keys_fetched fixed = fixed_with(22, KEYSET_KEY_RECORD_BYTES);
    uint32_t length = build(&fixed);
    fixed.keys_bytes = 2 * KEYSET_KEY_RECORD_BYTES;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_layout(&signin_keys_fetched_entry, payload, length), EVCAT_TAIL_MISMATCH);
}

static void t_keys_fetched_keys_above_four_records_are_out_of_range(ctest_t *test) {
    signin_keys_fetched fixed = fixed_with(0, SIGNIN_KEYS_MAX + 1);
    uint32_t length = build(&fixed);
    CHECK_EQ_I64(test, evcat_layout(&signin_keys_fetched_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&signin_keys_fetched_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_keys_fetched_issuer_above_the_host_maximum_is_out_of_range(ctest_t *test) {
    signin_keys_fetched fixed = fixed_with(SIGNIN_HOST_MAX + 1, 0);
    uint32_t length = build(&fixed);
    CHECK_EQ_I64(test, evcat_values(&signin_keys_fetched_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_keys_fetched_part_that_is_not_whole_records_passes_the_layout(ctest_t *test) {
    signin_keys_fetched fixed = fixed_with(0, KEYSET_KEY_RECORD_BYTES - 1);
    CHECK_EQ_I64(test, verdict(build(&fixed)), EVCAT_VALID);
}

static void t_keys_fetched_reserved_bytes_must_be_zero(ctest_t *test) {
    signin_keys_fetched fixed = fixed_with(4, 0);
    uint32_t length = build(&fixed);
    for (size_t index = 0; index < sizeof fixed.reserved; index++) {
        payload[offsetof(signin_keys_fetched, reserved) + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(&signin_keys_fetched_entry, payload, length), EVCAT_NOT_ZERO);
        payload[offsetof(signin_keys_fetched, reserved) + index] = 0;
    }
}

CTEST_SUITE("signin_keys_fetched",
            {"keys_fetched_at_its_minimum_is_valid_and_one_byte_short_is_short", t_keys_fetched_at_its_minimum_is_valid_and_one_byte_short_is_short},
            {"keys_fetched_at_its_maximum_is_valid_and_one_byte_over_is_long", t_keys_fetched_at_its_maximum_is_valid_and_one_byte_over_is_long},
            {"keys_fetched_with_one_key_record_is_valid", t_keys_fetched_with_one_key_record_is_valid},
            {"keys_fetched_with_a_count_off_its_tail_is_refused", t_keys_fetched_with_a_count_off_its_tail_is_refused},
            {"keys_fetched_counts_claiming_more_than_the_tail_are_refused",
             t_keys_fetched_counts_claiming_more_than_the_tail_holds_are_refused},
            {"keys_fetched_keys_above_four_records_are_out_of_range", t_keys_fetched_keys_above_four_records_are_out_of_range},
            {"keys_fetched_issuer_above_the_host_maximum_is_out_of_range", t_keys_fetched_issuer_above_the_host_maximum_is_out_of_range},
            {"keys_fetched_part_not_whole_records_passes_the_layout", t_keys_fetched_part_that_is_not_whole_records_passes_the_layout},
            {"keys_fetched_reserved_bytes_must_be_zero", t_keys_fetched_reserved_bytes_must_be_zero})
