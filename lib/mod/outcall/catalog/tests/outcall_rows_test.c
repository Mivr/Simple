#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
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


static const row_expect want_rows[] = {
    {"call", EV_U32, EV_PLAIN, 0, 1, false, 0, 0},
    {"service", EV_U16, EV_PLAIN, 4, 1, false, 0, 0},
    {"operation", EV_U16, EV_PLAIN, 6, 1, false, 0, 0},
    {"budget_ms", EV_U32, EV_PLAIN, 8, 1, true, 0, OUTCALL_BUDGET_MAX_MS},
    {"attempts_max", EV_U8, EV_PLAIN, 12, 1, true, 1, OUTCALL_ATTEMPTS_MAX},
    {"reserved", EV_U8, EV_RESERVED, 13, OUTCALL_WANT_RESERVED_BYTES, false, 0, 0},
    {"arg", EV_U8, EV_PLAIN, 16, OUTCALL_ARG_BYTES, false, 0, 0},
};

static const row_expect go_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"start_by_us", EV_I64, EV_PLAIN, 8, 1, false, 0, 0},
    {"deadline_us", EV_I64, EV_PLAIN, 16, 1, false, 0, 0},
    {"call", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"service", EV_U16, EV_PLAIN, 28, 1, false, 0, 0},
    {"operation", EV_U16, EV_PLAIN, 30, 1, false, 0, 0},
    {"budget_ms", EV_U32, EV_PLAIN, 32, 1, true, 0, OUTCALL_BUDGET_MAX_MS},
    {"attempt", EV_U8, EV_PLAIN, 36, 1, true, 1, OUTCALL_ATTEMPTS_MAX},
    {"reserved", EV_U8, EV_RESERVED, 37, OUTCALL_GO_RESERVED_BYTES, false, 0, 0},
    {"arg", EV_U8, EV_PLAIN, 40, OUTCALL_ARG_BYTES, false, 0, 0},
};

static const row_expect result_rows[] = {
    {"go_seq", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"retry_after_s", EV_U32, EV_PLAIN, 8, 1, false, 0, 0},
    {"commands", EV_U32, EV_PLAIN, 12, 1, false, 0, 0},
    {"http_status", EV_U16, EV_PLAIN, 16, 1, true, 0, OUTCALL_STATUS_MAX},
    {"outcome", EV_U8, EV_PLAIN, 18, 1, true, 0, OUTCALL_OUTCOME_MAX},
    {"exchanged", EV_U8, EV_PLAIN, 19, 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, 20, OUTCALL_RESULT_RESERVED_BYTES, false, 0, 0},
    {"done_arg", EV_U8, EV_PLAIN, 24, OUTCALL_DONE_ARG_BYTES, false, 0, 0},
};

static const row_expect done_rows[] = {
    {"call", EV_U32, EV_PLAIN, 0, 1, false, 0, 0},
    {"service", EV_U16, EV_PLAIN, 4, 1, false, 0, 0},
    {"operation", EV_U16, EV_PLAIN, 6, 1, false, 0, 0},
    {"retry_after_s", EV_U32, EV_PLAIN, 8, 1, true, 0, OUTCALL_RETRY_AFTER_MAX},
    {"commands", EV_U32, EV_PLAIN, 12, 1, false, 0, 0},
    {"http_status", EV_U16, EV_PLAIN, 16, 1, true, 0, OUTCALL_STATUS_MAX},
    {"outcome", EV_U8, EV_PLAIN, 18, 1, true, 0, OUTCALL_OUTCOME_MAX},
    {"attempts", EV_U8, EV_PLAIN, 19, 1, true, 0, OUTCALL_ATTEMPTS_MAX},
    {"reserved", EV_U32, EV_RESERVED, 20, 1, false, 0, 0},
    {"done_arg", EV_U8, EV_PLAIN, 24, OUTCALL_DONE_ARG_BYTES, false, 0, 0},
};

static const row_expect request_rows[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"go_seq", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"start_by_us", EV_I64, EV_PLAIN, 16, 1, false, 0, 0},
    {"deadline_us", EV_I64, EV_PLAIN, 24, 1, false, 0, 0},
    {"budget_ms", EV_U32, EV_PLAIN, 32, 1, true, 0, OUTCALL_BUDGET_MAX_MS},
    {"answer_max", EV_U32, EV_PLAIN, 36, 1, true, 0, OUTCALL_ANSWER_MAX},
    {"method_bytes", EV_U16, EV_TAIL_PART, 40, 1, true, 1, OUTCALL_METHOD_MAX},
    {"host_bytes", EV_U16, EV_TAIL_PART, 42, 1, true, 1, OUTCALL_HOST_MAX},
    {"path_bytes", EV_U16, EV_TAIL_PART, 44, 1, false, 0, 0},
    {"type_bytes", EV_U16, EV_TAIL_PART, 46, 1, false, 0, 0},
    {"auth_bytes", EV_U16, EV_TAIL_PART, 48, 1, false, 0, 0},
    {"capture_bytes", EV_U16, EV_TAIL_PART, 50, 1, false, 0, 0},
    {"body_bytes", EV_U32, EV_TAIL_PART, 52, 1, false, 0, 0},
    {"to_blob", EV_U8, EV_PLAIN, 56, 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, 57, OUTCALL_REQUEST_RESERVED_BYTES, false, 0, 0},
};

static const row_expect answered_rows[] = {
    {"go_seq", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"retry_after_s", EV_U32, EV_PLAIN, 8, 1, false, 0, 0},
    {"body_bytes", EV_U32, EV_TAIL_PART, 12, 1, true, 0, OUTCALL_ANSWERED_TAIL_MAX},
    {"captured", EV_U32, EV_PLAIN, 16, 1, true, 0, OUTCALL_CAPTURED_MAX},
    {"status", EV_U16, EV_PLAIN, 20, 1, true, 0, OUTCALL_STATUS_MAX},
    {"outcome", EV_U8, EV_PLAIN, 22, 1, true, 0, OUTCALL_DRIVER_OUTCOME_MAX},
    {"in_blob", EV_U8, EV_PLAIN, 23, 1, true, 0, 1},
    {"exchanged", EV_U8, EV_PLAIN, 24, 1, true, 0, 1},
    {"plain_count", EV_U8, EV_PLAIN, 25, 1, true, 0, OUTCALL_PLAIN_MAX},
    {"plain_state", EV_U8, EV_PLAIN, 26, OUTCALL_PLAIN_MAX, true, 0, OUTCALL_PLAIN_STATE_MAX},
    {"plain_bytes_1", EV_U16, EV_TAIL_PART, 30, 1, true, 0, OUTCALL_PLAIN_TEXT_MAX},
    {"plain_bytes_2", EV_U16, EV_TAIL_PART, 32, 1, true, 0, OUTCALL_PLAIN_TEXT_MAX},
    {"plain_bytes_3", EV_U16, EV_TAIL_PART, 34, 1, true, 0, OUTCALL_PLAIN_TEXT_MAX},
    {"plain_bytes_4", EV_U16, EV_TAIL_PART, 36, 1, true, 0, OUTCALL_PLAIN_TEXT_MAX},
    {"reserved", EV_U8, EV_RESERVED, 38, OUTCALL_ANSWERED_RESERVED_BYTES, false, 0, 0},
    {"plain_number", EV_U64, EV_PLAIN, 40, OUTCALL_PLAIN_MAX, false, 0, 0},
    {"blob_hash", EV_U8, EV_PLAIN, 72, OUTCALL_HASH_BYTES, false, 0, 0},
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

static void t_want_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &outcall_want_entry, want_rows, sizeof want_rows / sizeof want_rows[0]);
}

static void t_go_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &outcall_go_entry, go_rows, sizeof go_rows / sizeof go_rows[0]);
}

static void t_result_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &outcall_result_entry, result_rows, sizeof result_rows / sizeof result_rows[0]);
}

static void t_done_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &outcall_done_entry, done_rows, sizeof done_rows / sizeof done_rows[0]);
}

static void t_request_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &outcall_request_entry, request_rows, sizeof request_rows / sizeof request_rows[0]);
}

static void t_answered_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &outcall_answered_entry, answered_rows, sizeof answered_rows / sizeof answered_rows[0]);
}

static void t_entries_carry_their_fixed_size_border_and_use(ctest_t *test) {
    expect_entry(test, &outcall_want_entry, "outcall.want", sizeof(outcall_want));
    expect_entry(test, &outcall_go_entry, "outcall.go", sizeof(outcall_go));
    expect_entry(test, &outcall_result_entry, "outcall.result", sizeof(outcall_result));
    expect_entry(test, &outcall_done_entry, "outcall.done", sizeof(outcall_done));
    expect_entry(test, &outcall_request_entry, "outcall.request", sizeof(outcall_request));
    expect_entry(test, &outcall_answered_entry, "outcall.answered", sizeof(outcall_answered));
}

static void t_only_request_and_answered_have_a_tail(ctest_t *test) {
    CHECK_EQ_I64(test, outcall_want_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, outcall_go_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, outcall_result_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, outcall_done_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, outcall_request_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_I64(test, outcall_answered_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, outcall_want_entry.tail_max_bytes, 0);
    CHECK_EQ_U64(test, outcall_request_entry.tail_max_bytes, OUTCALL_TAIL_MAX);
    CHECK_EQ_U64(test, outcall_answered_entry.tail_max_bytes, OUTCALL_ANSWERED_TAIL_MAX);
}

static void t_fixed_sizes_and_tail_maxima_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(outcall_want), 72);
    CHECK_EQ_U64(test, sizeof(outcall_go), 96);
    CHECK_EQ_U64(test, sizeof(outcall_result), 72);
    CHECK_EQ_U64(test, sizeof(outcall_done), 72);
    CHECK_EQ_U64(test, sizeof(outcall_request), 64);
    CHECK_EQ_U64(test, sizeof(outcall_answered), 104);
    CHECK_EQ_U64(test, OUTCALL_TAIL_MAX, 65440);
    CHECK_EQ_U64(test, OUTCALL_ANSWERED_TAIL_MAX, 65400);
    CHECK_EQ_U64(test, evcat_payload_max(&outcall_want_entry), 72);
    CHECK_EQ_U64(test, evcat_payload_max(&outcall_go_entry), 96);
    CHECK_EQ_U64(test, evcat_payload_max(&outcall_result_entry), 72);
    CHECK_EQ_U64(test, evcat_payload_max(&outcall_done_entry), 72);
    CHECK_EQ_U64(test, evcat_payload_max(&outcall_request_entry), 64 + 65440);
    CHECK_EQ_U64(test, evcat_payload_max(&outcall_answered_entry), 104 + 65400);
}

static void t_the_largest_record_fits_the_head_and_the_record_limit(ctest_t *test) {
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&outcall_request_entry), 65536);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&outcall_answered_entry), 65536);
}

static void t_every_entry_passes_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&outcall_want_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&outcall_go_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&outcall_result_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&outcall_done_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&outcall_request_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&outcall_answered_entry, &report), EVCAT_OK);
}

static void expect_part_order(ctest_t *test, const ev_entry *entry, const char *const *order, size_t order_count) {
    size_t next = 0;
    for (size_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role != EV_TAIL_PART) continue;
        CHECK(test, next < order_count);
        if (next < order_count) CHECK_EQ_STR(test, entry->fields[index].name, order[next]);
        next++;
    }
    CHECK_EQ_U64(test, next, order_count);
}

static void t_request_tail_parts_are_method_host_path_type_auth_capture_body(ctest_t *test) {
    static const char *const order[] = {"method_bytes", "host_bytes", "path_bytes", "type_bytes", "auth_bytes", "capture_bytes", "body_bytes"};
    expect_part_order(test, &outcall_request_entry, order, sizeof order / sizeof order[0]);
}

static void t_answered_tail_parts_are_body_then_the_four_plain_texts(ctest_t *test) {
    static const char *const order[] = {"body_bytes", "plain_bytes_1", "plain_bytes_2", "plain_bytes_3", "plain_bytes_4"};
    expect_part_order(test, &outcall_answered_entry, order, sizeof order / sizeof order[0]);
}

static void t_no_reserved_row_has_a_range(ctest_t *test) {
    const ev_entry *const entries[] = {&outcall_want_entry, &outcall_go_entry, &outcall_result_entry,
                                       &outcall_done_entry, &outcall_request_entry, &outcall_answered_entry};
    for (size_t entry = 0; entry < sizeof entries / sizeof entries[0]; entry++) {
        for (size_t row = 0; row < entries[entry]->field_count; row++) {
            if (entries[entry]->fields[row].role == EV_RESERVED) CHECK(test, !entries[entry]->fields[row].bounded);
        }
    }
}

static void t_outcome_values_keep_the_old_codes_and_add_unknown_and_lost(ctest_t *test) {
    CHECK_EQ_U64(test, OUTCALL_OUTCOME_OK, 0);
    CHECK_EQ_U64(test, OUTCALL_OUTCOME_REFUSED, 1);
    CHECK_EQ_U64(test, OUTCALL_OUTCOME_UNREACHABLE, 2);
    CHECK_EQ_U64(test, OUTCALL_OUTCOME_TIMEOUT, 3);
    CHECK_EQ_U64(test, OUTCALL_OUTCOME_BAD_ANSWER, 4);
    CHECK_EQ_U64(test, OUTCALL_OUTCOME_TOO_LARGE, 5);
    CHECK_EQ_U64(test, OUTCALL_OUTCOME_UNAUTHORIZED, 6);
    CHECK_EQ_U64(test, OUTCALL_OUTCOME_LIMITED, 7);
    CHECK_EQ_U64(test, OUTCALL_OUTCOME_NOT_CONFIGURED, 8);
    CHECK_EQ_U64(test, OUTCALL_OUTCOME_UNKNOWN, 9);
    CHECK_EQ_U64(test, OUTCALL_OUTCOME_LOST, OUTCALL_OUTCOME_MAX);
    CHECK_EQ_U64(test, OUTCALL_DRIVER_OUTCOME_MAX, 9);
}

CTEST_SUITE("outcall_rows",
            {"want_rows_equal_the_struct", t_want_rows_equal_the_struct},
            {"go_rows_equal_the_struct", t_go_rows_equal_the_struct},
            {"result_rows_equal_the_struct", t_result_rows_equal_the_struct},
            {"done_rows_equal_the_struct", t_done_rows_equal_the_struct},
            {"request_rows_equal_the_struct", t_request_rows_equal_the_struct},
            {"answered_rows_equal_the_struct", t_answered_rows_equal_the_struct},
            {"entries_carry_their_fixed_size_border_and_use", t_entries_carry_their_fixed_size_border_and_use},
            {"only_request_and_answered_have_a_tail", t_only_request_and_answered_have_a_tail},
            {"fixed_sizes_and_tail_maxima_equal_the_plan", t_fixed_sizes_and_tail_maxima_equal_the_plan},
            {"the_largest_record_fits_the_head_and_the_record_limit", t_the_largest_record_fits_the_head_and_the_record_limit},
            {"every_entry_passes_the_layout_rules", t_every_entry_passes_the_layout_rules},
            {"request_tail_parts_are_method_host_path_type_auth_capture_body",
             t_request_tail_parts_are_method_host_path_type_auth_capture_body},
            {"answered_tail_parts_are_body_then_the_four_plain_texts", t_answered_tail_parts_are_body_then_the_four_plain_texts},
            {"no_reserved_row_has_a_range", t_no_reserved_row_has_a_range},
            {"outcome_values_keep_the_old_codes_and_add_unknown_and_lost", t_outcome_values_keep_the_old_codes_and_add_unknown_and_lost})
