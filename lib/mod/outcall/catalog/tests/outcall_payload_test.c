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

static outcall_want want_fixed(void) {
    outcall_want fixed = {.call = 7, .service = 2, .operation = 3, .budget_ms = 5000, .attempts_max = 3};
    memset(fixed.arg, 'a', sizeof fixed.arg);
    return fixed;
}

static outcall_go go_fixed(void) {
    outcall_go fixed = {.starts = 4, .start_by_us = 100, .deadline_us = 9000, .call = 7, .service = 2, .operation = 3,
                        .budget_ms = 5000, .attempt = 1};
    memset(fixed.arg, 'a', sizeof fixed.arg);
    return fixed;
}

static outcall_result result_fixed(void) {
    outcall_result fixed = {.go_seq = 12, .retry_after_s = 99999, .commands = 5, .http_status = 200, .outcome = OUTCALL_OUTCOME_OK,
                            .exchanged = 1};
    memset(fixed.done_arg, 'd', sizeof fixed.done_arg);
    return fixed;
}

static outcall_done done_fixed(void) {
    outcall_done fixed = {.call = 7, .service = 2, .operation = 3, .retry_after_s = 60, .commands = 5, .http_status = 200,
                          .outcome = OUTCALL_OUTCOME_OK, .attempts = 1};
    memset(fixed.done_arg, 'd', sizeof fixed.done_arg);
    return fixed;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static void poke(size_t offset, unsigned char value) {
    payload[offset] = value;
}

static void expect_fixed_only(ctest_t *test, const ev_entry *entry, uint32_t length, uint32_t bytes) {
    CHECK_EQ_U64(test, length, bytes);
    CHECK_EQ_I64(test, verdict(entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, length + 1), EVCAT_LONG);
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

static void t_want_has_exactly_its_fixed_size(ctest_t *test) {
    outcall_want fixed = want_fixed();
    expect_fixed_only(test, &outcall_want_entry, finish(&fixed, sizeof fixed, 0), OUTCALL_WANT_BYTES);
}

static void t_want_reserved_bytes_must_be_zero(ctest_t *test) {
    outcall_want fixed = want_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_reserved_zero(test, &outcall_want_entry, length, (span){offsetof(outcall_want, reserved), OUTCALL_WANT_RESERVED_BYTES});
}

static void t_want_attempts_max_is_bounded_to_one_to_eight(ctest_t *test) {
    outcall_want fixed = want_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_byte_range(test, &outcall_want_entry, length, (byte_rule){offsetof(outcall_want, attempts_max), OUTCALL_ATTEMPTS_MAX});
    poke(offsetof(outcall_want, attempts_max), 0);
    CHECK_EQ_I64(test, evcat_values(&outcall_want_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_want_budget_is_bounded_to_fifteen_seconds(ctest_t *test) {
    outcall_want fixed = want_fixed();
    fixed.budget_ms = OUTCALL_BUDGET_MAX_MS;
    CHECK_EQ_I64(test, verdict(&outcall_want_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.budget_ms = 0;
    CHECK_EQ_I64(test, verdict(&outcall_want_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.budget_ms = OUTCALL_BUDGET_MAX_MS + 1;
    CHECK_EQ_I64(test, verdict(&outcall_want_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_go_has_exactly_its_fixed_size(ctest_t *test) {
    outcall_go fixed = go_fixed();
    expect_fixed_only(test, &outcall_go_entry, finish(&fixed, sizeof fixed, 0), OUTCALL_GO_BYTES);
}

static void t_go_reserved_bytes_must_be_zero(ctest_t *test) {
    outcall_go fixed = go_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_reserved_zero(test, &outcall_go_entry, length, (span){offsetof(outcall_go, reserved), OUTCALL_GO_RESERVED_BYTES});
}

static void t_go_attempt_is_bounded_to_one_to_eight(ctest_t *test) {
    outcall_go fixed = go_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_byte_range(test, &outcall_go_entry, length, (byte_rule){offsetof(outcall_go, attempt), OUTCALL_ATTEMPTS_MAX});
    poke(offsetof(outcall_go, attempt), 0);
    CHECK_EQ_I64(test, evcat_values(&outcall_go_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_go_times_and_budget_are_checked_as_declared(ctest_t *test) {
    outcall_go fixed = go_fixed();
    fixed.start_by_us = INT64_MIN;
    fixed.deadline_us = INT64_MAX;
    fixed.budget_ms = OUTCALL_BUDGET_MAX_MS;
    CHECK_EQ_I64(test, verdict(&outcall_go_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.budget_ms = OUTCALL_BUDGET_MAX_MS + 1;
    CHECK_EQ_I64(test, verdict(&outcall_go_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_result_has_exactly_its_fixed_size(ctest_t *test) {
    outcall_result fixed = result_fixed();
    expect_fixed_only(test, &outcall_result_entry, finish(&fixed, sizeof fixed, 0), OUTCALL_RESULT_BYTES);
}

static void t_result_reserved_bytes_must_be_zero(ctest_t *test) {
    outcall_result fixed = result_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_reserved_zero(test, &outcall_result_entry, length, (span){offsetof(outcall_result, reserved), OUTCALL_RESULT_RESERVED_BYTES});
}

static void t_result_outcome_is_bounded_to_zero_to_ten(ctest_t *test) {
    outcall_result fixed = result_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_byte_range(test, &outcall_result_entry, length, (byte_rule){offsetof(outcall_result, outcome), OUTCALL_OUTCOME_MAX});
}

static void t_result_exchanged_is_zero_or_one(ctest_t *test) {
    outcall_result fixed = result_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_byte_range(test, &outcall_result_entry, length, (byte_rule){offsetof(outcall_result, exchanged), 1});
}

static void t_result_status_is_bounded_and_retry_after_is_as_received(ctest_t *test) {
    outcall_result fixed = result_fixed();
    fixed.http_status = OUTCALL_STATUS_MAX;
    fixed.retry_after_s = UINT32_MAX;
    CHECK_EQ_I64(test, verdict(&outcall_result_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.http_status = OUTCALL_STATUS_MAX + 1;
    CHECK_EQ_I64(test, verdict(&outcall_result_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_done_has_exactly_its_fixed_size(ctest_t *test) {
    outcall_done fixed = done_fixed();
    expect_fixed_only(test, &outcall_done_entry, finish(&fixed, sizeof fixed, 0), OUTCALL_DONE_BYTES);
}

static void t_done_reserved_word_must_be_zero(ctest_t *test) {
    outcall_done fixed = done_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_reserved_zero(test, &outcall_done_entry, length, (span){offsetof(outcall_done, reserved), sizeof fixed.reserved});
}

static void t_done_outcome_and_attempts_are_bounded(ctest_t *test) {
    outcall_done fixed = done_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_byte_range(test, &outcall_done_entry, length, (byte_rule){offsetof(outcall_done, outcome), OUTCALL_OUTCOME_MAX});
    poke(offsetof(outcall_done, outcome), 0);
    expect_byte_range(test, &outcall_done_entry, length, (byte_rule){offsetof(outcall_done, attempts), OUTCALL_ATTEMPTS_MAX});
}

static void t_done_retry_after_is_capped_at_an_hour(ctest_t *test) {
    outcall_done fixed = done_fixed();
    fixed.retry_after_s = OUTCALL_RETRY_AFTER_MAX;
    CHECK_EQ_I64(test, verdict(&outcall_done_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.retry_after_s = OUTCALL_RETRY_AFTER_MAX + 1;
    CHECK_EQ_I64(test, verdict(&outcall_done_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_done_status_is_bounded_to_a_status_code(ctest_t *test) {
    outcall_done fixed = done_fixed();
    fixed.http_status = OUTCALL_STATUS_MAX + 1;
    CHECK_EQ_I64(test, verdict(&outcall_done_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("outcall_payload",
            {"want_has_exactly_its_fixed_size", t_want_has_exactly_its_fixed_size},
            {"want_reserved_bytes_must_be_zero", t_want_reserved_bytes_must_be_zero},
            {"want_attempts_max_is_bounded_to_one_to_eight", t_want_attempts_max_is_bounded_to_one_to_eight},
            {"want_budget_is_bounded_to_fifteen_seconds", t_want_budget_is_bounded_to_fifteen_seconds},
            {"go_has_exactly_its_fixed_size", t_go_has_exactly_its_fixed_size},
            {"go_reserved_bytes_must_be_zero", t_go_reserved_bytes_must_be_zero},
            {"go_attempt_is_bounded_to_one_to_eight", t_go_attempt_is_bounded_to_one_to_eight},
            {"go_times_and_budget_are_checked_as_declared", t_go_times_and_budget_are_checked_as_declared},
            {"result_has_exactly_its_fixed_size", t_result_has_exactly_its_fixed_size},
            {"result_reserved_bytes_must_be_zero", t_result_reserved_bytes_must_be_zero},
            {"result_outcome_is_bounded_to_zero_to_ten", t_result_outcome_is_bounded_to_zero_to_ten},
            {"result_exchanged_is_zero_or_one", t_result_exchanged_is_zero_or_one},
            {"result_status_is_bounded_and_retry_after_is_as_received", t_result_status_is_bounded_and_retry_after_is_as_received},
            {"done_has_exactly_its_fixed_size", t_done_has_exactly_its_fixed_size},
            {"done_reserved_word_must_be_zero", t_done_reserved_word_must_be_zero},
            {"done_outcome_and_attempts_are_bounded", t_done_outcome_and_attempts_are_bounded},
            {"done_retry_after_is_capped_at_an_hour", t_done_retry_after_is_capped_at_an_hour},
            {"done_status_is_bounded_to_a_status_code", t_done_status_is_bounded_to_a_status_code})
