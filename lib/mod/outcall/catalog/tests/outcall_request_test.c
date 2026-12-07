#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 65792, PATH_FILL = 256, TYPE_FILL = 64, AUTH_FILL = 512, CAPTURE_FILL = 1024 };

static unsigned char payload[PAYLOAD_CAP];

static uint32_t finish(const void *fixed, uint32_t fixed_bytes, uint32_t tail_bytes) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    memset(payload + fixed_bytes, 'x', tail_bytes);
    return fixed_bytes + tail_bytes;
}

static outcall_request request_fixed(uint16_t method, uint16_t host, uint32_t body) {
    outcall_request fixed = {.starts = 4, .go_seq = 12, .start_by_us = 100, .deadline_us = 9000, .budget_ms = 5000,
                             .answer_max = 4096, .method_bytes = method, .host_bytes = host, .body_bytes = body};
    return fixed;
}

static uint32_t request_build(const outcall_request *fixed) {
    uint32_t tail = (uint32_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes + fixed->auth_bytes +
                    fixed->capture_bytes + fixed->body_bytes;
    return finish(fixed, sizeof *fixed, tail);
}

static uint32_t request_widest(void) {
    outcall_request fixed = request_fixed(OUTCALL_METHOD_MAX, OUTCALL_HOST_MAX, 0);
    fixed.path_bytes = PATH_FILL;
    fixed.type_bytes = TYPE_FILL;
    fixed.auth_bytes = AUTH_FILL;
    fixed.capture_bytes = CAPTURE_FILL;
    fixed.body_bytes = OUTCALL_TAIL_MAX - OUTCALL_METHOD_MAX - OUTCALL_HOST_MAX - PATH_FILL - TYPE_FILL - AUTH_FILL - CAPTURE_FILL;
    return request_build(&fixed);
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static void poke(size_t offset, unsigned char value) {
    payload[offset] = value;
}

typedef struct span {
    size_t first;
    size_t count;
} span;

typedef struct byte_rule {
    size_t offset;
    uint8_t high;
} byte_rule;

static void expect_reserved_zero(ctest_t *test, const ev_entry *entry, uint32_t length, span reserved) {
    for (size_t index = 0; index < reserved.count; index++) {
        poke(reserved.first + index, 1);
        CHECK_EQ_I64(test, evcat_layout(entry, payload, length), EVCAT_NOT_ZERO);
        poke(reserved.first + index, 0);
    }
}

static void expect_byte_range(ctest_t *test, const ev_entry *entry, uint32_t length, byte_rule rule) {
    poke(rule.offset, rule.high);
    CHECK_EQ_I64(test, evcat_values(entry, payload, length), EVCAT_VALID);
    poke(rule.offset, (uint8_t)(rule.high + 1));
    CHECK_EQ_I64(test, evcat_values(entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_request_at_its_minimum_size_is_valid_and_one_byte_short_is_short(ctest_t *test) {
    outcall_request fixed = request_fixed(1, 1, 0);
    uint32_t length = request_build(&fixed);
    CHECK_EQ_U64(test, length, OUTCALL_REQUEST_BYTES + 2);
    CHECK_EQ_I64(test, verdict(&outcall_request_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_entry, payload, OUTCALL_REQUEST_BYTES - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_entry, payload, OUTCALL_REQUEST_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_request_at_its_maximum_size_is_valid_and_one_byte_over_is_long(ctest_t *test) {
    uint32_t length = request_widest();
    CHECK_EQ_U64(test, length, OUTCALL_REQUEST_BYTES + OUTCALL_TAIL_MAX);
    CHECK_EQ_I64(test, verdict(&outcall_request_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_entry, payload, length + 1), EVCAT_LONG);
}

static void t_request_with_a_tail_off_its_parts_is_refused(ctest_t *test) {
    outcall_request fixed = request_fixed(4, 11, 30);
    fixed.path_bytes = 9;
    uint32_t length = request_build(&fixed);
    CHECK_EQ_I64(test, verdict(&outcall_request_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_entry, payload, OUTCALL_REQUEST_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_request_with_parts_above_the_tail_maximum_is_refused(ctest_t *test) {
    outcall_request fixed = request_fixed(4, 11, OUTCALL_TAIL_MAX);
    uint32_t length = request_build(&fixed);
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_entry, payload, length), EVCAT_LONG);
}

static void t_request_method_and_host_are_bounded_and_never_empty(ctest_t *test) {
    outcall_request fixed = request_fixed(0, 11, 0);
    CHECK_EQ_I64(test, evcat_values(&outcall_request_entry, payload, request_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed = request_fixed(OUTCALL_METHOD_MAX + 1, 11, 0);
    CHECK_EQ_I64(test, evcat_values(&outcall_request_entry, payload, request_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed = request_fixed(4, 0, 0);
    CHECK_EQ_I64(test, evcat_values(&outcall_request_entry, payload, request_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed = request_fixed(4, OUTCALL_HOST_MAX + 1, 0);
    CHECK_EQ_I64(test, evcat_values(&outcall_request_entry, payload, request_build(&fixed)), EVCAT_OUT_OF_RANGE);
}

static void t_request_budget_and_answer_limit_are_bounded(ctest_t *test) {
    outcall_request fixed = request_fixed(4, 11, 0);
    fixed.budget_ms = OUTCALL_BUDGET_MAX_MS;
    fixed.answer_max = OUTCALL_ANSWER_MAX;
    CHECK_EQ_I64(test, verdict(&outcall_request_entry, request_build(&fixed)), EVCAT_VALID);
    fixed.budget_ms = OUTCALL_BUDGET_MAX_MS + 1;
    CHECK_EQ_I64(test, evcat_values(&outcall_request_entry, payload, request_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed.budget_ms = 0;
    fixed.answer_max = OUTCALL_ANSWER_MAX + 1;
    CHECK_EQ_I64(test, evcat_values(&outcall_request_entry, payload, request_build(&fixed)), EVCAT_OUT_OF_RANGE);
}

static void t_request_to_blob_is_zero_or_one(ctest_t *test) {
    outcall_request fixed = request_fixed(4, 11, 0);
    uint32_t length = request_build(&fixed);
    expect_byte_range(test, &outcall_request_entry, length, (byte_rule){offsetof(outcall_request, to_blob), 1});
}

static void t_request_reserved_bytes_must_be_zero(ctest_t *test) {
    outcall_request fixed = request_fixed(4, 11, 0);
    uint32_t length = request_build(&fixed);
    expect_reserved_zero(test, &outcall_request_entry, length, (span){offsetof(outcall_request, reserved), OUTCALL_REQUEST_RESERVED_BYTES});
}

CTEST_SUITE("outcall_request",
            {"request_at_its_minimum_size_is_valid_and_one_byte_short_is_short", t_request_at_its_minimum_size_is_valid_and_one_byte_short_is_short},
            {"request_at_its_maximum_size_is_valid_and_one_byte_over_is_long", t_request_at_its_maximum_size_is_valid_and_one_byte_over_is_long},
            {"request_with_a_tail_off_its_parts_is_refused", t_request_with_a_tail_off_its_parts_is_refused},
            {"request_with_parts_above_the_tail_maximum_is_refused", t_request_with_parts_above_the_tail_maximum_is_refused},
            {"request_method_and_host_are_bounded_and_never_empty", t_request_method_and_host_are_bounded_and_never_empty},
            {"request_budget_and_answer_limit_are_bounded", t_request_budget_and_answer_limit_are_bounded},
            {"request_to_blob_is_zero_or_one", t_request_to_blob_is_zero_or_one},
            {"request_reserved_bytes_must_be_zero", t_request_reserved_bytes_must_be_zero})
