#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 65536 };

typedef struct received_parts {
    uint16_t path;
    uint16_t kid;
    uint16_t email;
    uint16_t claim;
    uint16_t version;
    uint16_t method;
    uint16_t name;
    uint32_t body;
} received_parts;

static unsigned char payload[PAYLOAD_CAP];

static uint32_t received_build(const received_parts *parts) {
    http_received fixed = {.conn = 9,
                           .path_bytes = parts->path,
                           .kid_bytes = parts->kid,
                           .email_bytes = parts->email,
                           .claim_bytes = parts->claim,
                           .version_bytes = parts->version,
                           .method_bytes = parts->method,
                           .name_bytes = parts->name,
                           .verb = 1,
                           .body_bytes = parts->body};
    uint32_t tail = (uint32_t)parts->path + parts->kid + parts->email + parts->claim + parts->version + parts->method +
                    parts->name + parts->body;
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    memset(payload + sizeof fixed, 'x', tail);
    return (uint32_t)sizeof fixed + tail;
}

static uint32_t refused_build(uint16_t path_bytes, uint8_t kid_bytes) {
    http_refused fixed = {.conn = 9, .path_bytes = path_bytes, .reason = HTTP_REFUSED_ENDPOINT, .kid_bytes = kid_bytes, .verb = 2};
    uint32_t tail = (uint32_t)path_bytes + kid_bytes;
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    memset(payload + sizeof fixed, 'x', tail);
    return (uint32_t)sizeof fixed + tail;
}

static uint32_t closed_build(uint8_t reason) {
    http_closed fixed = {.conn = 9, .sent = 100, .reason = reason};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    return (uint32_t)sizeof fixed;
}

static evcat_validity received_verdict(const received_parts *parts, int32_t extra) {
    uint32_t length = received_build(parts) + (uint32_t)extra;
    evcat_validity layout = evcat_layout(&http_received_entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(&http_received_entry, payload, length);
}

static void t_received_at_its_minimum_size_is_valid(ctest_t *test) {
    received_parts none = {0};
    CHECK_EQ_U64(test, received_build(&none), HTTP_RECEIVED_BYTES);
    CHECK_EQ_I64(test, received_verdict(&none, 0), EVCAT_VALID);
}

static void t_received_one_byte_short_of_its_fixed_part_is_short(ctest_t *test) {
    received_parts none = {0};
    uint32_t length = received_build(&none);
    CHECK_EQ_I64(test, evcat_layout(&http_received_entry, payload, length - 1), EVCAT_SHORT);
}

static void t_received_at_its_maximum_size_is_valid(ctest_t *test) {
    received_parts most = {.path = 256, .kid = 128, .email = 254, .claim = 42, .version = 1000, .method = 1000, .name = 1328,
                           .body = HTTP_BODY_MAX};
    CHECK_EQ_U64(test, received_build(&most), HTTP_RECEIVED_BYTES + HTTP_RECEIVED_TAIL_MAX);
    CHECK_EQ_U64(test, received_build(&most) + 32, PAYLOAD_CAP);
    CHECK_EQ_I64(test, received_verdict(&most, 0), EVCAT_VALID);
}

static void t_received_one_byte_over_its_maximum_is_long(ctest_t *test) {
    received_parts most = {.path = 256, .kid = 128, .email = 254, .claim = 42, .version = 1000, .method = 1000, .name = 1328,
                           .body = HTTP_BODY_MAX};
    CHECK_EQ_I64(test, received_verdict(&most, 1), EVCAT_LONG);
}

static void t_received_with_a_tail_that_its_parts_do_not_fill_is_refused(ctest_t *test) {
    received_parts some = {.path = 10, .kid = 5, .body = 20};
    CHECK_EQ_I64(test, received_verdict(&some, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, received_verdict(&some, 1), EVCAT_TAIL_MISMATCH);
    some.body = 21;
    uint32_t length = received_build(&some);
    CHECK_EQ_I64(test, evcat_layout(&http_received_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
}

static void t_received_with_a_part_above_its_bound_fails_the_value_check(ctest_t *test) {
    received_parts wide_path = {.path = 257};
    received_parts wide_kid = {.kid = 129};
    received_parts wide_email = {.email = 255};
    received_parts wide_claim = {.claim = 255};
    CHECK_EQ_I64(test, received_verdict(&wide_path, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, received_verdict(&wide_kid, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, received_verdict(&wide_email, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, received_verdict(&wide_claim, 0), EVCAT_OUT_OF_RANGE);
}

static void t_received_check_values_outside_their_ranges_fail_the_value_check(ctest_t *test) {
    received_parts none = {0};
    uint32_t length = received_build(&none);
    payload[offsetof(http_received, check.checked)] = 2;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(http_received, check.checked)] = 1;
    payload[offsetof(http_received, check.mode)] = 3;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(http_received, check.mode)] = 2;
    payload[offsetof(http_received, check.identity)] = 4;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(http_received, check.identity)] = 3;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_VALID);
}

static void t_received_check_and_body_reserved_bytes_must_be_zero(ctest_t *test) {
    received_parts none = {0};
    uint32_t length = received_build(&none);
    payload[offsetof(http_received, check.reserved)] = 1;
    CHECK_EQ_I64(test, evcat_layout(&http_received_entry, payload, length), EVCAT_NOT_ZERO);
    payload[offsetof(http_received, check.reserved)] = 0;
    payload[offsetof(http_received, reserved_body)] = 1;
    CHECK_EQ_I64(test, evcat_layout(&http_received_entry, payload, length), EVCAT_NOT_ZERO);
}

static void t_received_headers_above_seven_are_out_of_range(ctest_t *test) {
    received_parts none = {0};
    uint32_t length = received_build(&none);
    payload[offsetof(http_received, headers)] = 8;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_layout(&http_received_entry, payload, length), EVCAT_VALID);
    payload[offsetof(http_received, headers)] = 255;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_layout(&http_received_entry, payload, length), EVCAT_VALID);
}

static void t_received_headers_zero_to_seven_pass(ctest_t *test) {
    received_parts none = {0};
    uint32_t length = received_build(&none);
    for (uint8_t bits = 0; bits <= 7; bits++) {
        payload[offsetof(http_received, headers)] = bits;
        CHECK_EQ_I64(test, evcat_layout(&http_received_entry, payload, length), EVCAT_VALID);
        CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_VALID);
    }
}

static void t_received_header_bits_are_pinned_by_number(ctest_t *test) {
    CHECK_EQ_U64(test, HTTP_HEADER_VERSION, 1);
    CHECK_EQ_U64(test, HTTP_HEADER_METHOD, 2);
    CHECK_EQ_U64(test, HTTP_HEADER_NAME, 4);
    CHECK_EQ_U64(test, HTTP_HEADER_VERSION | HTTP_HEADER_METHOD | HTTP_HEADER_NAME, 7);
}

static void t_refused_at_its_minimum_and_maximum_is_valid(ctest_t *test) {
    uint32_t least = refused_build(0, 0);
    CHECK_EQ_U64(test, least, HTTP_REFUSED_BYTES);
    CHECK_EQ_I64(test, evcat_layout(&http_refused_entry, payload, least), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&http_refused_entry, payload, least), EVCAT_VALID);
    uint32_t most = refused_build(HTTP_PATH_MAX, HTTP_KID_MAX);
    CHECK_EQ_U64(test, most, HTTP_REFUSED_BYTES + HTTP_REFUSED_TAIL_MAX);
    CHECK_EQ_I64(test, evcat_layout(&http_refused_entry, payload, most), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&http_refused_entry, payload, most), EVCAT_VALID);
}

static void t_refused_one_byte_short_or_over_is_refused(ctest_t *test) {
    uint32_t least = refused_build(0, 0);
    CHECK_EQ_I64(test, evcat_layout(&http_refused_entry, payload, least - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&http_refused_entry, payload, least + 1), EVCAT_TAIL_MISMATCH);
    uint32_t most = refused_build(HTTP_PATH_MAX, HTTP_KID_MAX);
    CHECK_EQ_I64(test, evcat_layout(&http_refused_entry, payload, most + 1), EVCAT_LONG);
}

static void t_refused_reason_is_bounded_to_one_to_five(ctest_t *test) {
    uint32_t length = refused_build(0, 0);
    for (uint8_t reason = 0; reason <= 6; reason++) {
        payload[offsetof(http_refused, reason)] = reason;
        evcat_validity want = reason >= HTTP_REFUSED_FRAME && reason <= HTTP_REFUSED_ENDPOINT ? EVCAT_VALID : EVCAT_OUT_OF_RANGE;
        CHECK_EQ_I64(test, evcat_values(&http_refused_entry, payload, length), want);
    }
}

static void t_refused_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = refused_build(0, 0);
    payload[offsetof(http_refused, reserved)] = 1;
    CHECK_EQ_I64(test, evcat_layout(&http_refused_entry, payload, length), EVCAT_NOT_ZERO);
    payload[offsetof(http_refused, reserved)] = 0;
    payload[offsetof(http_refused, check.reserved)] = 1;
    CHECK_EQ_I64(test, evcat_layout(&http_refused_entry, payload, length), EVCAT_NOT_ZERO);
}

static void t_closed_has_exactly_its_fixed_size(ctest_t *test) {
    uint32_t length = closed_build(1);
    CHECK_EQ_U64(test, length, HTTP_CLOSED_BYTES);
    CHECK_EQ_I64(test, evcat_layout(&http_closed_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&http_closed_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&http_closed_entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&http_closed_entry, payload, length + 1), EVCAT_LONG);
}

static void t_closed_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = closed_build(1);
    for (size_t index = 0; index < HTTP_CLOSED_RESERVED_BYTES; index++) {
        payload[offsetof(http_closed, reserved) + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(&http_closed_entry, payload, length), EVCAT_NOT_ZERO);
        payload[offsetof(http_closed, reserved) + index] = 0;
    }
}

static uint32_t send_build(uint32_t bytes) {
    http_send fixed = {.conn = 9, .offset = 0, .total = bytes, .bytes = bytes, .last = 1};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    memset(payload + sizeof fixed, 'x', bytes);
    return (uint32_t)sizeof fixed + bytes;
}

static void t_send_at_its_minimum_size_is_valid(ctest_t *test) {
    uint32_t length = send_build(0);
    CHECK_EQ_U64(test, length, HTTP_SEND_BYTES);
    CHECK_EQ_I64(test, evcat_layout(&http_send_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&http_send_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&http_send_entry, payload, length - 1), EVCAT_SHORT);
}

static void t_send_at_its_maximum_size_is_valid(ctest_t *test) {
    uint32_t length = send_build(HTTP_SEND_TAIL_MAX);
    CHECK_EQ_U64(test, length, HTTP_SEND_BYTES + HTTP_SEND_TAIL_MAX);
    CHECK_EQ_U64(test, length + 32, PAYLOAD_CAP);
    CHECK_EQ_I64(test, evcat_layout(&http_send_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&http_send_entry, payload, length), EVCAT_VALID);
}

static void t_send_one_byte_over_its_maximum_is_long(ctest_t *test) {
    uint32_t length = send_build(HTTP_SEND_TAIL_MAX);
    CHECK_EQ_I64(test, evcat_layout(&http_send_entry, payload, length + 1), EVCAT_LONG);
}

static void t_send_with_a_tail_longer_or_shorter_than_bytes_says_is_refused(ctest_t *test) {
    uint32_t length = send_build(100);
    CHECK_EQ_I64(test, evcat_layout(&http_send_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&http_send_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&http_send_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&http_send_entry, payload, HTTP_SEND_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_send_bytes_and_last_outside_their_ranges_fail_the_value_check(ctest_t *test) {
    uint32_t length = send_build(0);
    payload[offsetof(http_send, last)] = 2;
    CHECK_EQ_I64(test, evcat_values(&http_send_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(http_send, last)] = 0;
    length = send_build(HTTP_SEND_TAIL_MAX);
    payload[offsetof(http_send, last)] = 0;
    CHECK_EQ_I64(test, evcat_values(&http_send_entry, payload, length), EVCAT_VALID);
}

static void t_send_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = send_build(0);
    for (size_t index = 0; index < HTTP_SEND_RESERVED_BYTES; index++) {
        payload[offsetof(http_send, reserved) + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(&http_send_entry, payload, length), EVCAT_NOT_ZERO);
        payload[offsetof(http_send, reserved) + index] = 0;
    }
}

static void t_closed_reason_is_bounded_to_one_to_five(ctest_t *test) {
    for (uint8_t reason = 0; reason <= 6; reason++) {
        uint32_t length = closed_build(reason);
        evcat_validity want = reason >= HTTP_CLOSED_SENT && reason <= HTTP_CLOSED_UNKNOWN ? EVCAT_VALID : EVCAT_OUT_OF_RANGE;
        CHECK_EQ_I64(test, evcat_values(&http_closed_entry, payload, length), want);
    }
}

static void t_received_verb_zero_and_nine_fail_the_value_check(ctest_t *test) {
    received_parts none = {0};
    uint32_t length = received_build(&none);
    payload[offsetof(http_received, verb)] = 0;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(http_received, verb)] = HTTP_VERB_MAX + 1;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(http_received, verb)] = HTTP_VERB_MAX;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_VALID);
}

static void t_refused_status_and_verb_follow_their_ranges(ctest_t *test) {
    uint32_t length = refused_build(0, 0);
    payload[offsetof(http_refused, verb)] = 0;
    CHECK_EQ_I64(test, evcat_values(&http_refused_entry, payload, length), EVCAT_VALID);
    payload[offsetof(http_refused, verb)] = HTTP_VERB_MAX + 1;
    CHECK_EQ_I64(test, evcat_values(&http_refused_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(http_refused, verb)] = 1;
    http_refused fixed;
    memcpy(&fixed, payload, sizeof fixed);
    fixed.status = HTTP_STATUS_MAX + 1;
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&http_refused_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_caller_check_codes_beyond_their_ranges_fail_the_value_check(ctest_t *test) {
    received_parts none = {0};
    uint32_t length = received_build(&none);
    payload[offsetof(http_received, check.verdict)] = HTTP_VERDICT_MAX + 1;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(http_received, check.verdict)] = HTTP_VERDICT_MAX;
    payload[offsetof(http_received, check.verdict_class)] = HTTP_VERDICT_CLASS_MAX + 1;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(http_received, check.verdict_class)] = HTTP_VERDICT_CLASS_MAX;
    payload[offsetof(http_received, check.times)] = HTTP_TIMES_MAX + 1;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(http_received, check.times)] = HTTP_TIMES_MAX;
    payload[offsetof(http_received, check.present)] = 2;
    CHECK_EQ_I64(test, evcat_values(&http_received_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("http_payload",
            {"received_at_its_minimum_size_is_valid", t_received_at_its_minimum_size_is_valid},
            {"received_one_byte_short_of_its_fixed_part_is_short", t_received_one_byte_short_of_its_fixed_part_is_short},
            {"received_at_its_maximum_size_is_valid", t_received_at_its_maximum_size_is_valid},
            {"received_one_byte_over_its_maximum_is_long", t_received_one_byte_over_its_maximum_is_long},
            {"received_with_a_tail_that_its_parts_do_not_fill_is_refused", t_received_with_a_tail_that_its_parts_do_not_fill_is_refused},
            {"received_with_a_part_above_its_bound_fails_the_value_check", t_received_with_a_part_above_its_bound_fails_the_value_check},
            {"received_check_values_outside_their_ranges_fail_the_value_check",
             t_received_check_values_outside_their_ranges_fail_the_value_check},
            {"received_reserved_bytes_must_be_zero", t_received_check_and_body_reserved_bytes_must_be_zero},
            {"received_headers_above_seven_are_out_of_range", t_received_headers_above_seven_are_out_of_range},
            {"received_headers_zero_to_seven_pass", t_received_headers_zero_to_seven_pass},
            {"received_header_bits_are_pinned_by_number", t_received_header_bits_are_pinned_by_number},
            {"refused_at_its_minimum_and_maximum_is_valid", t_refused_at_its_minimum_and_maximum_is_valid},
            {"refused_one_byte_short_or_over_is_refused", t_refused_one_byte_short_or_over_is_refused},
            {"refused_reason_is_bounded_to_one_to_five", t_refused_reason_is_bounded_to_one_to_five},
            {"refused_reserved_bytes_must_be_zero", t_refused_reserved_bytes_must_be_zero},
            {"closed_has_exactly_its_fixed_size", t_closed_has_exactly_its_fixed_size},
            {"closed_reserved_bytes_must_be_zero", t_closed_reserved_bytes_must_be_zero},
            {"send_at_its_minimum_size_is_valid", t_send_at_its_minimum_size_is_valid},
            {"send_at_its_maximum_size_is_valid", t_send_at_its_maximum_size_is_valid},
            {"send_one_byte_over_its_maximum_is_long", t_send_one_byte_over_its_maximum_is_long},
            {"send_with_a_tail_longer_or_shorter_than_bytes_says_is_refused", t_send_with_a_tail_longer_or_shorter_than_bytes_says_is_refused},
            {"send_bytes_and_last_outside_their_ranges_fail_the_value_check", t_send_bytes_and_last_outside_their_ranges_fail_the_value_check},
            {"send_reserved_bytes_must_be_zero", t_send_reserved_bytes_must_be_zero},
            {"closed_reason_is_bounded_to_one_to_five", t_closed_reason_is_bounded_to_one_to_five},
            {"received_verb_zero_and_nine_fail_the_value_check", t_received_verb_zero_and_nine_fail_the_value_check},
            {"refused_status_and_verb_follow_their_ranges", t_refused_status_and_verb_follow_their_ranges},
            {"caller_check_codes_beyond_their_ranges_fail_the_value_check", t_caller_check_codes_beyond_their_ranges_fail_the_value_check})
