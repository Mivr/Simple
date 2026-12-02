#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 65536, REQUEST_ENTRIES = 17, ENTRY_COUNT = 18 };

static const ev_entry *const entries[] = {
    &call_request_1_entry,
    &call_request_2_entry,
    &call_request_3_entry,
    &call_request_4_entry,
    &call_request_5_entry,
    &call_request_6_entry,
    &call_request_7_entry,
    &call_request_8_entry,
    &call_request_9_entry,
    &call_request_10_entry,
    &call_request_11_entry,
    &call_request_12_entry,
    &call_request_13_entry,
    &call_request_14_entry,
    &call_request_15_entry,
    &call_request_16_entry,
    &call_asked_entry,
    &call_reply_entry,
};

static unsigned char payload[PAYLOAD_CAP];

static uint32_t request_build(uint32_t args_bytes) {
    call_request fixed = {.ticket = {.conn = 9, .person = 4, .tool = 7, .caller = CALL_CALLER_PERSON},
                          .starts = 5,
                          .address = {.system = 2, .slot = 3},
                          .args_bytes = args_bytes};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    memset(payload + sizeof fixed, 'x', args_bytes);
    return (uint32_t)sizeof fixed + args_bytes;
}

static uint32_t reply_build(uint32_t bytes) {
    call_reply fixed = {.conn = 9, .is_error = 0, .overflow = 0, .rows = 3, .bytes = bytes};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    memset(payload + sizeof fixed, 'x', bytes);
    return (uint32_t)sizeof fixed + bytes;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static void t_request_at_its_minimum_size_is_valid_and_one_byte_short_is_short(ctest_t *test) {
    for (size_t index = 0; index < REQUEST_ENTRIES; index++) {
        uint32_t length = request_build(0);
        CHECK_EQ_U64(test, length, CALL_REQUEST_BYTES);
        CHECK_EQ_I64(test, verdict(entries[index], length), EVCAT_VALID);
        CHECK_EQ_I64(test, evcat_layout(entries[index], payload, length - 1), EVCAT_SHORT);
    }
}

static void t_request_at_its_maximum_size_is_valid(ctest_t *test) {
    for (size_t index = 0; index < REQUEST_ENTRIES; index++) {
        uint32_t length = request_build(CALL_ARGS_MAX);
        CHECK_EQ_U64(test, length, CALL_REQUEST_BYTES + CALL_ARGS_MAX);
        CHECK_EQ_U64(test, length + 32, PAYLOAD_CAP);
        CHECK_EQ_I64(test, verdict(entries[index], length), EVCAT_VALID);
    }
}

static void t_request_one_byte_over_its_maximum_is_long(ctest_t *test) {
    for (size_t index = 0; index < REQUEST_ENTRIES; index++) {
        uint32_t length = request_build(CALL_ARGS_MAX);
        CHECK_EQ_I64(test, evcat_layout(entries[index], payload, length + 1), EVCAT_LONG);
    }
}

static void t_request_with_a_tail_longer_or_shorter_than_args_bytes_says_is_refused(ctest_t *test) {
    for (size_t index = 0; index < REQUEST_ENTRIES; index++) {
        uint32_t length = request_build(100);
        CHECK_EQ_I64(test, evcat_layout(entries[index], payload, length), EVCAT_VALID);
        CHECK_EQ_I64(test, evcat_layout(entries[index], payload, length + 1), EVCAT_TAIL_MISMATCH);
        CHECK_EQ_I64(test, evcat_layout(entries[index], payload, length - 1), EVCAT_TAIL_MISMATCH);
        CHECK_EQ_I64(test, evcat_layout(entries[index], payload, CALL_REQUEST_BYTES), EVCAT_TAIL_MISMATCH);
    }
}

static void t_request_with_args_bytes_above_its_bound_fails_the_value_check(ctest_t *test) {
    call_request fixed;
    uint32_t length = request_build(0);
    memcpy(&fixed, payload, sizeof fixed);
    fixed.args_bytes = CALL_ARGS_MAX + 1;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&call_asked_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_request_tool_caller_system_and_slot_follow_their_ranges(ctest_t *test) {
    call_request fixed;
    uint32_t length = request_build(0);
    memcpy(&fixed, payload, sizeof fixed);
    fixed.ticket.tool = CALL_TOOL_MAX + 1;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&call_request_1_entry, payload, length), EVCAT_OUT_OF_RANGE);
    fixed.ticket.tool = CALL_TOOL_MAX;
    fixed.ticket.caller = 0;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&call_request_1_entry, payload, length), EVCAT_OUT_OF_RANGE);
    fixed.ticket.caller = CALL_CALLER_LOGGED + 1;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&call_request_1_entry, payload, length), EVCAT_OUT_OF_RANGE);
    fixed.ticket.caller = CALL_CALLER_LOGGED;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&call_request_1_entry, payload, length), EVCAT_VALID);
}

static void t_request_address_zero_and_beyond_its_bounds_fails_the_value_check(ctest_t *test) {
    call_request fixed;
    uint32_t length = request_build(0);
    memcpy(&fixed, payload, sizeof fixed);
    uint16_t systems[] = {0, CALL_SYSTEM_MAX + 1, CALL_SYSTEM_MAX, 1};
    uint16_t slots[] = {1, 1, CALL_SLOT_MAX, CALL_SLOT_MAX + 1};
    evcat_validity want[] = {EVCAT_OUT_OF_RANGE, EVCAT_OUT_OF_RANGE, EVCAT_VALID, EVCAT_OUT_OF_RANGE};
    for (size_t index = 0; index < 4; index++) {
        fixed.address.system = systems[index];
        fixed.address.slot = slots[index];
        memcpy(payload, &fixed, sizeof fixed);
        CHECK_EQ_I64(test, evcat_values(&call_asked_entry, payload, length), want[index]);
    }
    fixed.address.system = 1;
    fixed.address.slot = 0;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&call_asked_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_request_reserved_byte_must_be_zero(ctest_t *test) {
    uint32_t length = request_build(0);
    payload[offsetof(call_request, ticket.reserved)] = 1;
    for (size_t index = 0; index < REQUEST_ENTRIES; index++) {
        CHECK_EQ_I64(test, evcat_layout(entries[index], payload, length), EVCAT_NOT_ZERO);
    }
}

static void t_reply_at_its_minimum_size_is_valid_and_one_byte_short_is_short(ctest_t *test) {
    uint32_t length = reply_build(0);
    CHECK_EQ_U64(test, length, CALL_REPLY_BYTES);
    CHECK_EQ_I64(test, verdict(&call_reply_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&call_reply_entry, payload, length - 1), EVCAT_SHORT);
}

static void t_reply_at_its_maximum_size_is_valid_and_one_byte_over_is_long(ctest_t *test) {
    uint32_t length = reply_build(CALL_REPLY_MAX);
    CHECK_EQ_U64(test, length, CALL_REPLY_BYTES + CALL_REPLY_MAX);
    CHECK_EQ_U64(test, length + 32, PAYLOAD_CAP);
    CHECK_EQ_I64(test, verdict(&call_reply_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&call_reply_entry, payload, length + 1), EVCAT_LONG);
}

static void t_reply_with_a_tail_longer_or_shorter_than_bytes_says_is_refused(ctest_t *test) {
    uint32_t length = reply_build(100);
    CHECK_EQ_I64(test, evcat_layout(&call_reply_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&call_reply_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&call_reply_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&call_reply_entry, payload, CALL_REPLY_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_reply_flags_and_bytes_outside_their_ranges_fail_the_value_check(ctest_t *test) {
    call_reply fixed;
    uint32_t length = reply_build(0);
    memcpy(&fixed, payload, sizeof fixed);
    fixed.is_error = 2;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&call_reply_entry, payload, length), EVCAT_OUT_OF_RANGE);
    fixed.is_error = 1;
    fixed.overflow = 2;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&call_reply_entry, payload, length), EVCAT_OUT_OF_RANGE);
    fixed.overflow = 1;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&call_reply_entry, payload, length), EVCAT_VALID);
    fixed.bytes = CALL_REPLY_MAX + 1;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&call_reply_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_unbounded_fields_accept_every_value(ctest_t *test) {
    call_request fixed;
    uint32_t length = request_build(0);
    memcpy(&fixed, payload, sizeof fixed);
    fixed.ticket.conn = UINT64_MAX;
    fixed.ticket.person = UINT32_MAX;
    fixed.starts = UINT64_MAX;
    memcpy(payload, &fixed, sizeof fixed);
    for (size_t index = 0; index < ENTRY_COUNT - 1; index++) {
        CHECK_EQ_I64(test, verdict(entries[index], length), EVCAT_VALID);
    }
    length = reply_build(0);
    payload[offsetof(call_reply, rows)] = 255;
    payload[offsetof(call_reply, rows) + 1] = 255;
    CHECK_EQ_I64(test, verdict(&call_reply_entry, length), EVCAT_VALID);
}

CTEST_SUITE("call_payload",
            {"request_minimum_is_valid_and_one_byte_short_is_short", t_request_at_its_minimum_size_is_valid_and_one_byte_short_is_short},
            {"request_at_its_maximum_size_is_valid", t_request_at_its_maximum_size_is_valid},
            {"request_one_byte_over_its_maximum_is_long", t_request_one_byte_over_its_maximum_is_long},
            {"request_tail_longer_or_shorter_than_args_bytes_is_refused", t_request_with_a_tail_longer_or_shorter_than_args_bytes_says_is_refused},
            {"request_args_bytes_above_its_bound_fails_values", t_request_with_args_bytes_above_its_bound_fails_the_value_check},
            {"request_tool_and_caller_follow_their_ranges", t_request_tool_caller_system_and_slot_follow_their_ranges},
            {"request_address_outside_its_bounds_fails_values", t_request_address_zero_and_beyond_its_bounds_fails_the_value_check},
            {"request_reserved_byte_must_be_zero", t_request_reserved_byte_must_be_zero},
            {"reply_minimum_is_valid_and_one_byte_short_is_short", t_reply_at_its_minimum_size_is_valid_and_one_byte_short_is_short},
            {"reply_maximum_is_valid_and_one_byte_over_is_long", t_reply_at_its_maximum_size_is_valid_and_one_byte_over_is_long},
            {"reply_tail_longer_or_shorter_than_bytes_is_refused", t_reply_with_a_tail_longer_or_shorter_than_bytes_says_is_refused},
            {"reply_flags_and_bytes_outside_ranges_fail_values", t_reply_flags_and_bytes_outside_their_ranges_fail_the_value_check},
            {"unbounded_fields_accept_every_value", t_unbounded_fields_accept_every_value})
