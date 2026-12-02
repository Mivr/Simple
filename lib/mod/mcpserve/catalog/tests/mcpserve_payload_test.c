#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 65536 + 64, MAX_ARGS = 65464 - 256 - 3 * 3328 - 254 };

static unsigned char payload[PAYLOAD_CAP];

static uint32_t pending_tail(const mcpserve_pending *fixed) {
    return (uint32_t)fixed->id_bytes + fixed->version_bytes + fixed->method_bytes + fixed->name_bytes + fixed->email_bytes +
           fixed->args_bytes;
}

static uint32_t pending_build(mcpserve_pending fixed) {
    uint32_t tail = pending_tail(&fixed);
    fixed.conn = 9;
    fixed.state = MCPSERVE_PARKED;
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    memset(payload + sizeof fixed, 'x', tail);
    return (uint32_t)sizeof fixed + tail;
}

static mcpserve_pending widest(void) {
    mcpserve_pending fixed = {.id_bytes = MCPSERVE_ID_MAX, .version_bytes = MCPSERVE_HEAD_PARTS_MAX,
                              .method_bytes = MCPSERVE_HEAD_PARTS_MAX, .name_bytes = MCPSERVE_HEAD_PARTS_MAX,
                              .email_bytes = MCPSERVE_EMAIL_MAX, .args_bytes = MAX_ARGS};
    return fixed;
}

static uint32_t resumed_build(uint8_t outcome) {
    mcpserve_resumed fixed = {.conn = 9, .person = 4, .outcome = outcome};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    return (uint32_t)sizeof fixed;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static void t_pending_at_its_minimum_size_is_valid_and_one_byte_short_is_short(ctest_t *test) {
    uint32_t length = pending_build((mcpserve_pending){0});
    CHECK_EQ_U64(test, length, MCPSERVE_PENDING_BYTES);
    CHECK_EQ_I64(test, verdict(&mcpserve_pending_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_pending_entry, payload, length - 1), EVCAT_SHORT);
}

static void t_pending_at_its_maximum_size_is_valid_and_one_byte_over_is_long(ctest_t *test) {
    uint32_t length = pending_build(widest());
    CHECK_EQ_U64(test, length, MCPSERVE_PENDING_BYTES + MCPSERVE_PENDING_TAIL_MAX);
    CHECK_EQ_U64(test, length + 32, 65536);
    CHECK_EQ_I64(test, verdict(&mcpserve_pending_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_pending_entry, payload, length + 1), EVCAT_LONG);
}

static void t_pending_with_a_tail_off_its_parts_is_refused(ctest_t *test) {
    uint32_t length = pending_build((mcpserve_pending){.id_bytes = 20, .method_bytes = 7, .args_bytes = 100});
    CHECK_EQ_I64(test, verdict(&mcpserve_pending_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_pending_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_pending_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_pending_entry, payload, MCPSERVE_PENDING_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_pending_with_a_part_above_its_bound_fails_the_value_check(ctest_t *test) {
    uint32_t length = pending_build((mcpserve_pending){.id_bytes = MCPSERVE_ID_MAX + 1});
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_pending_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), EVCAT_OUT_OF_RANGE);
    length = pending_build((mcpserve_pending){.method_bytes = MCPSERVE_HEAD_PARTS_MAX + 1});
    CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), EVCAT_OUT_OF_RANGE);
    length = pending_build((mcpserve_pending){.email_bytes = MCPSERVE_EMAIL_MAX + 1});
    CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_pending_parts_beyond_the_tail_maximum_are_long(ctest_t *test) {
    mcpserve_pending fixed = widest();
    fixed.args_bytes = MAX_ARGS + 1;
    uint32_t length = pending_build(fixed);
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_pending_entry, payload, length), EVCAT_LONG);
}

static void t_pending_state_is_bounded_to_sent_or_parked(ctest_t *test) {
    uint32_t length = pending_build((mcpserve_pending){0});
    for (uint8_t state = 0; state <= 3; state++) {
        payload[offsetof(mcpserve_pending, state)] = state;
        evcat_validity want = state >= MCPSERVE_SENT && state <= MCPSERVE_PARKED ? EVCAT_VALID : EVCAT_OUT_OF_RANGE;
        CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), want);
    }
}

static void t_pending_reader_is_bounded_to_zero_or_one(ctest_t *test) {
    uint32_t length = pending_build((mcpserve_pending){0});
    payload[offsetof(mcpserve_pending, reader)] = 2;
    CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(mcpserve_pending, reader)] = 1;
    CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), EVCAT_VALID);
}

static void t_pending_table_indexes_are_bounded_by_the_endpoint_table(ctest_t *test) {
    uint32_t length = pending_build((mcpserve_pending){.family = MCPSERVE_FAMILY_MAX, .action = MCPSERVE_ACTION_MAX,
                                                       .tool = MCPSERVE_TOOL_MAX});
    CHECK_EQ_I64(test, verdict(&mcpserve_pending_entry, length), EVCAT_VALID);
    length = pending_build((mcpserve_pending){.family = MCPSERVE_FAMILY_MAX + 1});
    CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), EVCAT_OUT_OF_RANGE);
    length = pending_build((mcpserve_pending){.action = MCPSERVE_ACTION_MAX + 1});
    CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), EVCAT_OUT_OF_RANGE);
    length = pending_build((mcpserve_pending){.tool = MCPSERVE_TOOL_MAX + 1});
    CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_pending_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = pending_build((mcpserve_pending){0});
    payload[offsetof(mcpserve_pending, reserved)] = 1;
    CHECK_EQ_U64(test, offsetof(mcpserve_pending, reserved), 35);
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_pending_entry, payload, length), EVCAT_NOT_ZERO);
}

static void t_pending_headers_above_seven_are_out_of_range(ctest_t *test) {
    uint32_t length = pending_build((mcpserve_pending){0});
    payload[offsetof(mcpserve_pending, headers)] = 8;
    CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_pending_entry, payload, length), EVCAT_VALID);
    payload[offsetof(mcpserve_pending, headers)] = 255;
    CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_pending_entry, payload, length), EVCAT_VALID);
}

static void t_pending_headers_zero_to_seven_pass(ctest_t *test) {
    uint32_t length = pending_build((mcpserve_pending){0});
    for (uint8_t bits = 0; bits <= 7; bits++) {
        payload[offsetof(mcpserve_pending, headers)] = bits;
        CHECK_EQ_I64(test, evcat_layout(&mcpserve_pending_entry, payload, length), EVCAT_VALID);
        CHECK_EQ_I64(test, evcat_values(&mcpserve_pending_entry, payload, length), EVCAT_VALID);
    }
}

static void t_resumed_has_exactly_its_fixed_size(ctest_t *test) {
    uint32_t length = resumed_build(MCPSERVE_RESUMED_SENT);
    CHECK_EQ_U64(test, length, MCPSERVE_RESUMED_BYTES);
    CHECK_EQ_I64(test, verdict(&mcpserve_resumed_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_resumed_entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&mcpserve_resumed_entry, payload, length + 1), EVCAT_LONG);
}

static void t_resumed_outcome_is_bounded_to_sent_or_refused(ctest_t *test) {
    uint32_t length = resumed_build(MCPSERVE_RESUMED_SENT);
    for (uint8_t outcome = 0; outcome <= 3; outcome++) {
        payload[offsetof(mcpserve_resumed, outcome)] = outcome;
        evcat_validity want = outcome >= MCPSERVE_RESUMED_SENT && outcome <= MCPSERVE_RESUMED_REFUSED ? EVCAT_VALID : EVCAT_OUT_OF_RANGE;
        CHECK_EQ_I64(test, evcat_values(&mcpserve_resumed_entry, payload, length), want);
    }
}

static void t_resumed_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = resumed_build(MCPSERVE_RESUMED_SENT);
    for (size_t index = 0; index < MCPSERVE_RESUMED_RESERVED_BYTES; index++) {
        payload[offsetof(mcpserve_resumed, reserved) + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(&mcpserve_resumed_entry, payload, length), EVCAT_NOT_ZERO);
        payload[offsetof(mcpserve_resumed, reserved) + index] = 0;
    }
}

CTEST_SUITE("mcpserve_payload",
            {"pending_at_its_minimum_size_is_valid_and_one_byte_short_is_short", t_pending_at_its_minimum_size_is_valid_and_one_byte_short_is_short},
            {"pending_at_its_maximum_size_is_valid_and_one_byte_over_is_long", t_pending_at_its_maximum_size_is_valid_and_one_byte_over_is_long},
            {"pending_with_a_tail_off_its_parts_is_refused", t_pending_with_a_tail_off_its_parts_is_refused},
            {"pending_with_a_part_above_its_bound_fails_the_value_check", t_pending_with_a_part_above_its_bound_fails_the_value_check},
            {"pending_parts_beyond_the_tail_maximum_are_long", t_pending_parts_beyond_the_tail_maximum_are_long},
            {"pending_state_is_bounded_to_sent_or_parked", t_pending_state_is_bounded_to_sent_or_parked},
            {"pending_reader_is_bounded_to_zero_or_one", t_pending_reader_is_bounded_to_zero_or_one},
            {"pending_table_indexes_are_bounded_by_the_endpoint_table", t_pending_table_indexes_are_bounded_by_the_endpoint_table},
            {"pending_reserved_bytes_must_be_zero", t_pending_reserved_bytes_must_be_zero},
            {"pending_headers_above_seven_are_out_of_range", t_pending_headers_above_seven_are_out_of_range},
            {"pending_headers_zero_to_seven_pass", t_pending_headers_zero_to_seven_pass},
            {"resumed_has_exactly_its_fixed_size", t_resumed_has_exactly_its_fixed_size},
            {"resumed_outcome_is_bounded_to_sent_or_refused", t_resumed_outcome_is_bounded_to_sent_or_refused},
            {"resumed_reserved_bytes_must_be_zero", t_resumed_reserved_bytes_must_be_zero})
