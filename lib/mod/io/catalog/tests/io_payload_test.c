#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 65792 };

static unsigned char payload[PAYLOAD_CAP];

static uint32_t finish(const void *fixed, uint32_t fixed_bytes, uint32_t tail_bytes) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    memset(payload + fixed_bytes, 'x', tail_bytes);
    return fixed_bytes + tail_bytes;
}

static io_line line_fixed(uint16_t bytes) {
    io_line fixed = {.starts = 4, .bytes = bytes, .stream = IO_STREAM_OUT};
    return fixed;
}

static io_blob_part part_fixed(uint32_t bytes) {
    io_blob_part fixed = {.starts = 4, .stream = 77, .index = 3, .bytes = bytes};
    return fixed;
}

static io_blob_close close_fixed(void) {
    io_blob_close fixed = {.starts = 4, .stream = 77, .parts = 3, .bytes = UINT64_MAX};
    return fixed;
}

static io_blob_stored stored_fixed(void) {
    io_blob_stored fixed = {.stream = 77, .bytes = UINT64_MAX, .system = 2, .source = IO_SOURCE_PARTS};
    memset(fixed.hash, 0xab, sizeof fixed.hash);
    return fixed;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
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

static void expect_reserved_zero(ctest_t *test, const ev_entry *entry, uint32_t length, span reserved) {
    for (size_t index = 0; index < reserved.count; index++) {
        payload[reserved.first + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(entry, payload, length), EVCAT_NOT_ZERO);
        payload[reserved.first + index] = 0;
    }
}

static void t_line_at_its_minimum_size_is_valid_and_one_byte_short_is_short(ctest_t *test) {
    io_line fixed = line_fixed(0);
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    CHECK_EQ_U64(test, length, IO_LINE_BYTES);
    CHECK_EQ_I64(test, verdict(&io_line_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&io_line_entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&io_line_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
}

static void t_line_at_its_maximum_size_is_valid_and_one_byte_over_is_long(ctest_t *test) {
    io_line fixed = line_fixed(IO_LINE_MAX);
    uint32_t length = finish(&fixed, sizeof fixed, IO_LINE_MAX);
    CHECK_EQ_U64(test, length, IO_LINE_BYTES + IO_LINE_MAX);
    CHECK_EQ_I64(test, verdict(&io_line_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&io_line_entry, payload, length + 1), EVCAT_LONG);
}

static void t_line_with_a_tail_off_its_part_is_refused(ctest_t *test) {
    io_line fixed = line_fixed(30);
    uint32_t length = finish(&fixed, sizeof fixed, 30);
    CHECK_EQ_I64(test, verdict(&io_line_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&io_line_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&io_line_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&io_line_entry, payload, IO_LINE_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_line_longer_than_the_tail_maximum_is_refused(ctest_t *test) {
    io_line fixed = line_fixed(IO_LINE_MAX + 1);
    uint32_t length = finish(&fixed, sizeof fixed, IO_LINE_MAX + 1);
    CHECK_EQ_I64(test, evcat_layout(&io_line_entry, payload, length), EVCAT_LONG);
}

static void t_line_stream_is_one_or_two_and_reserved_is_zero(ctest_t *test) {
    io_line fixed = line_fixed(0);
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_reserved_zero(test, &io_line_entry, length, (span){offsetof(io_line, reserved), IO_LINE_RESERVED_BYTES});
    payload[offsetof(io_line, stream)] = IO_STREAM_ERROR;
    CHECK_EQ_I64(test, evcat_values(&io_line_entry, payload, length), EVCAT_VALID);
    payload[offsetof(io_line, stream)] = 0;
    CHECK_EQ_I64(test, evcat_values(&io_line_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(io_line, stream)] = IO_STREAM_ERROR + 1;
    CHECK_EQ_I64(test, evcat_values(&io_line_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_line_starts_is_data_and_takes_any_value(ctest_t *test) {
    io_line fixed = line_fixed(0);
    fixed.starts = UINT64_MAX;
    CHECK_EQ_I64(test, verdict(&io_line_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
}

static void t_blob_part_at_its_minimum_size_is_valid_and_shorter_is_refused(ctest_t *test) {
    io_blob_part fixed = part_fixed(1);
    uint32_t length = finish(&fixed, sizeof fixed, 1);
    CHECK_EQ_U64(test, length, IO_BLOB_PART_BYTES + 1);
    CHECK_EQ_I64(test, verdict(&io_blob_part_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&io_blob_part_entry, payload, IO_BLOB_PART_BYTES - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&io_blob_part_entry, payload, IO_BLOB_PART_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_blob_part_at_its_maximum_size_is_valid_and_one_byte_over_is_long(ctest_t *test) {
    io_blob_part fixed = part_fixed(IO_BLOB_PART_MAX);
    uint32_t length = finish(&fixed, sizeof fixed, IO_BLOB_PART_MAX);
    CHECK_EQ_U64(test, length + 32, 65536);
    CHECK_EQ_I64(test, verdict(&io_blob_part_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&io_blob_part_entry, payload, length + 1), EVCAT_LONG);
}

static void t_blob_part_with_a_tail_off_its_part_is_refused(ctest_t *test) {
    io_blob_part fixed = part_fixed(500);
    uint32_t length = finish(&fixed, sizeof fixed, 500);
    CHECK_EQ_I64(test, verdict(&io_blob_part_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&io_blob_part_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&io_blob_part_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
}

static void t_blob_part_bytes_are_bounded_to_one_to_the_part_maximum(ctest_t *test) {
    io_blob_part fixed = part_fixed(0);
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    CHECK_EQ_I64(test, evcat_layout(&io_blob_part_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&io_blob_part_entry, payload, length), EVCAT_OUT_OF_RANGE);
    fixed = part_fixed(IO_BLOB_PART_MAX + 1);
    length = finish(&fixed, sizeof fixed, IO_BLOB_PART_MAX + 1);
    CHECK_EQ_I64(test, evcat_layout(&io_blob_part_entry, payload, length), EVCAT_LONG);
}

static void t_blob_part_stream_and_index_take_any_value(ctest_t *test) {
    io_blob_part fixed = part_fixed(4);
    fixed.stream = UINT64_MAX;
    fixed.index = UINT32_MAX;
    CHECK_EQ_I64(test, verdict(&io_blob_part_entry, finish(&fixed, sizeof fixed, 4)), EVCAT_VALID);
}

static void t_blob_close_has_exactly_its_fixed_size(ctest_t *test) {
    io_blob_close fixed = close_fixed();
    expect_fixed_only(test, &io_blob_close_entry, finish(&fixed, sizeof fixed, 0), IO_BLOB_CLOSE_BYTES);
}

static void t_blob_close_reserved_word_must_be_zero(ctest_t *test) {
    io_blob_close fixed = close_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_reserved_zero(test, &io_blob_close_entry, length, (span){offsetof(io_blob_close, reserved), sizeof fixed.reserved});
}

static void t_blob_stored_has_exactly_its_fixed_size(ctest_t *test) {
    io_blob_stored fixed = stored_fixed();
    expect_fixed_only(test, &io_blob_stored_entry, finish(&fixed, sizeof fixed, 0), IO_BLOB_STORED_BYTES);
}

static void t_blob_stored_reserved_bytes_must_be_zero(ctest_t *test) {
    io_blob_stored fixed = stored_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_reserved_zero(test, &io_blob_stored_entry, length, (span){offsetof(io_blob_stored, reserved), IO_STORED_RESERVED_BYTES});
}

static void t_blob_stored_system_is_one_to_sixteen(ctest_t *test) {
    io_blob_stored fixed = stored_fixed();
    fixed.system = IO_SYSTEM_MAX;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.system = 1;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.system = 0;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed.system = IO_SYSTEM_MAX + 1;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_blob_stored_outcome_is_zero_to_four(ctest_t *test) {
    io_blob_stored fixed = stored_fixed();
    fixed.outcome = IO_STORED_OK;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.outcome = IO_STORED_EXPIRED;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.outcome = IO_STORED_EXPIRED + 1;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed.outcome = UINT8_MAX;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_blob_stored_source_is_driver_or_parts(ctest_t *test) {
    io_blob_stored fixed = stored_fixed();
    fixed.source = IO_SOURCE_DRIVER;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    fixed.source = 0;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed.source = IO_SOURCE_PARTS + 1;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

static void t_blob_stored_hash_and_length_take_any_value(ctest_t *test) {
    io_blob_stored fixed = stored_fixed();
    memset(fixed.hash, 0, sizeof fixed.hash);
    fixed.bytes = 0;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
    memset(fixed.hash, 0xff, sizeof fixed.hash);
    fixed.bytes = UINT64_MAX;
    CHECK_EQ_I64(test, verdict(&io_blob_stored_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_VALID);
}

CTEST_SUITE("io_payload",
            {"line_at_its_minimum_size_is_valid_and_one_byte_short_is_short",
             t_line_at_its_minimum_size_is_valid_and_one_byte_short_is_short},
            {"line_at_its_maximum_size_is_valid_and_one_byte_over_is_long",
             t_line_at_its_maximum_size_is_valid_and_one_byte_over_is_long},
            {"line_with_a_tail_off_its_part_is_refused", t_line_with_a_tail_off_its_part_is_refused},
            {"line_longer_than_the_tail_maximum_is_refused", t_line_longer_than_the_tail_maximum_is_refused},
            {"line_stream_is_one_or_two_and_reserved_is_zero", t_line_stream_is_one_or_two_and_reserved_is_zero},
            {"line_starts_is_data_and_takes_any_value", t_line_starts_is_data_and_takes_any_value},
            {"blob_part_at_its_minimum_size_is_valid_and_shorter_is_refused",
             t_blob_part_at_its_minimum_size_is_valid_and_shorter_is_refused},
            {"blob_part_at_its_maximum_size_is_valid_and_one_byte_over_is_long",
             t_blob_part_at_its_maximum_size_is_valid_and_one_byte_over_is_long},
            {"blob_part_with_a_tail_off_its_part_is_refused", t_blob_part_with_a_tail_off_its_part_is_refused},
            {"blob_part_bytes_are_bounded_to_one_to_the_part_maximum", t_blob_part_bytes_are_bounded_to_one_to_the_part_maximum},
            {"blob_part_stream_and_index_take_any_value", t_blob_part_stream_and_index_take_any_value},
            {"blob_close_has_exactly_its_fixed_size", t_blob_close_has_exactly_its_fixed_size},
            {"blob_close_reserved_word_must_be_zero", t_blob_close_reserved_word_must_be_zero},
            {"blob_stored_has_exactly_its_fixed_size", t_blob_stored_has_exactly_its_fixed_size},
            {"blob_stored_reserved_bytes_must_be_zero", t_blob_stored_reserved_bytes_must_be_zero},
            {"blob_stored_system_is_one_to_sixteen", t_blob_stored_system_is_one_to_sixteen},
            {"blob_stored_outcome_is_zero_to_four", t_blob_stored_outcome_is_zero_to_four},
            {"blob_stored_source_is_driver_or_parts", t_blob_stored_source_is_driver_or_parts},
            {"blob_stored_hash_and_length_take_any_value", t_blob_stored_hash_and_length_take_any_value})
