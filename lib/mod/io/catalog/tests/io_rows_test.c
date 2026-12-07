#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} row_expect;

static const row_expect line_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"bytes", EV_U16, EV_TAIL_PART, 8, 1, true, 0, IO_LINE_MAX},
    {"stream", EV_U8, EV_PLAIN, 10, 1, true, IO_STREAM_OUT, IO_STREAM_ERROR},
    {"reserved", EV_U8, EV_RESERVED, 11, IO_LINE_RESERVED_BYTES, false, 0, 0},
};

static const row_expect part_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"stream", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"index", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"bytes", EV_U32, EV_TAIL_PART, 20, 1, true, 1, IO_BLOB_PART_MAX},
};

static const row_expect close_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"stream", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"parts", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"reserved", EV_U32, EV_RESERVED, 20, 1, false, 0, 0},
    {"bytes", EV_U64, EV_PLAIN, 24, 1, false, 0, 0},
};

static const row_expect stored_rows[] = {
    {"stream", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"bytes", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"system", EV_U16, EV_PLAIN, 16, 1, true, 1, IO_SYSTEM_MAX},
    {"source", EV_U8, EV_PLAIN, 18, 1, true, IO_SOURCE_DRIVER, IO_SOURCE_PARTS},
    {"outcome", EV_U8, EV_PLAIN, 19, 1, true, IO_STORED_OK, IO_STORED_EXPIRED},
    {"reserved", EV_U8, EV_RESERVED, 20, IO_STORED_RESERVED_BYTES, false, 0, 0},
    {"hash", EV_U8, EV_PLAIN, 24, IO_HASH_BYTES, false, 0, 0},
};

static void expect_row(ctest_t *test, const ev_field *row, const row_expect *want) {
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void expect_rows(ctest_t *test, const ev_entry *entry, const row_expect *want, size_t want_count) {
    CHECK_EQ_U64(test, entry->field_count, want_count);
    for (size_t index = 0; index < want_count && index < entry->field_count; index++) {
        expect_row(test, &entry->fields[index], &want[index]);
    }
}

static void expect_entry(ctest_t *test, const ev_entry *entry, const char *name, uint32_t fixed) {
    CHECK_EQ_STR(test, entry->name, name);
    CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    CHECK_EQ_U64(test, entry->fixed_bytes, fixed);
    CHECK_EQ_U64(test, entry->tail_record_bytes, 0);
    CHECK_EQ_U64(test, entry->tail_field_count, 0);
    CHECK(test, entry->tail_fields == NULL);
}

static void t_line_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &io_line_entry, line_rows, sizeof line_rows / sizeof line_rows[0]);
}

static void t_blob_part_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &io_blob_part_entry, part_rows, sizeof part_rows / sizeof part_rows[0]);
}

static void t_blob_close_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &io_blob_close_entry, close_rows, sizeof close_rows / sizeof close_rows[0]);
}

static void t_blob_stored_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &io_blob_stored_entry, stored_rows, sizeof stored_rows / sizeof stored_rows[0]);
}

static void t_entries_carry_their_fixed_size_border_and_use(ctest_t *test) {
    expect_entry(test, &io_line_entry, "io.line", sizeof(io_line));
    expect_entry(test, &io_blob_part_entry, "io.blob_part", sizeof(io_blob_part));
    expect_entry(test, &io_blob_close_entry, "io.blob_close", sizeof(io_blob_close));
    expect_entry(test, &io_blob_stored_entry, "io.blob_stored", sizeof(io_blob_stored));
}

static void t_only_line_and_blob_part_have_a_tail(ctest_t *test) {
    CHECK_EQ_I64(test, io_line_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_I64(test, io_blob_part_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_I64(test, io_blob_close_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, io_blob_stored_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, io_line_entry.tail_max_bytes, IO_LINE_MAX);
    CHECK_EQ_U64(test, io_blob_part_entry.tail_max_bytes, IO_BLOB_PART_MAX);
    CHECK_EQ_U64(test, io_blob_close_entry.tail_max_bytes, 0);
    CHECK_EQ_U64(test, io_blob_stored_entry.tail_max_bytes, 0);
}

static void t_fixed_sizes_and_tail_maxima_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(io_line), 16);
    CHECK_EQ_U64(test, sizeof(io_blob_part), 24);
    CHECK_EQ_U64(test, sizeof(io_blob_close), 32);
    CHECK_EQ_U64(test, sizeof(io_blob_stored), 56);
    CHECK_EQ_U64(test, IO_LINE_MAX, 1024);
    CHECK_EQ_U64(test, IO_BLOB_PART_MAX, 65480);
    CHECK_EQ_U64(test, evcat_payload_max(&io_line_entry), 16 + 1024);
    CHECK_EQ_U64(test, evcat_payload_max(&io_blob_part_entry), 24 + 65480);
    CHECK_EQ_U64(test, evcat_payload_max(&io_blob_close_entry), 32);
    CHECK_EQ_U64(test, evcat_payload_max(&io_blob_stored_entry), 56);
}

static void t_the_largest_record_fits_the_head_and_the_record_limit(ctest_t *test) {
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&io_blob_part_entry), 65536);
}

static void t_every_entry_passes_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&io_line_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&io_blob_part_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&io_blob_close_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&io_blob_stored_entry, &report), EVCAT_OK);
}

static void t_no_reserved_row_has_a_range(ctest_t *test) {
    const ev_entry *const entries[] = {&io_line_entry, &io_blob_part_entry, &io_blob_close_entry, &io_blob_stored_entry};
    for (size_t entry = 0; entry < sizeof entries / sizeof entries[0]; entry++) {
        for (size_t row = 0; row < entries[entry]->field_count; row++) {
            if (entries[entry]->fields[row].role == EV_RESERVED) CHECK(test, !entries[entry]->fields[row].bounded);
        }
    }
}

static void t_stream_and_source_codes_keep_their_values(ctest_t *test) {
    CHECK_EQ_U64(test, IO_STREAM_OUT, 1);
    CHECK_EQ_U64(test, IO_STREAM_ERROR, 2);
    CHECK_EQ_U64(test, IO_SOURCE_DRIVER, 1);
    CHECK_EQ_U64(test, IO_SOURCE_PARTS, 2);
    CHECK_EQ_U64(test, IO_HASH_BYTES, 32);
    CHECK_EQ_U64(test, IO_SYSTEM_MAX, 16);
}

CTEST_SUITE("io_rows",
            {"line_rows_equal_the_struct", t_line_rows_equal_the_struct},
            {"blob_part_rows_equal_the_struct", t_blob_part_rows_equal_the_struct},
            {"blob_close_rows_equal_the_struct", t_blob_close_rows_equal_the_struct},
            {"blob_stored_rows_equal_the_struct", t_blob_stored_rows_equal_the_struct},
            {"entries_carry_their_fixed_size_border_and_use", t_entries_carry_their_fixed_size_border_and_use},
            {"only_line_and_blob_part_have_a_tail", t_only_line_and_blob_part_have_a_tail},
            {"fixed_sizes_and_tail_maxima_equal_the_plan", t_fixed_sizes_and_tail_maxima_equal_the_plan},
            {"the_largest_record_fits_the_head_and_the_record_limit", t_the_largest_record_fits_the_head_and_the_record_limit},
            {"every_entry_passes_the_layout_rules", t_every_entry_passes_the_layout_rules},
            {"no_reserved_row_has_a_range", t_no_reserved_row_has_a_range},
            {"stream_and_source_codes_keep_their_values", t_stream_and_source_codes_keep_their_values})
