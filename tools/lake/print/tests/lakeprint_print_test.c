#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/print/lakeprint.h"
#include "tools/lake/print/tests/lakekit.h"
#include "tools/lake/print/tests/lakesim.h"

static const int64_t day_us = 86400000000;
static const int64_t first_day_us = 1767225600000000;

static _Alignas(8) unsigned char before_bytes[LAKESIM_OUTPUT_BYTES];
static _Alignas(8) unsigned char after_bytes[LAKESIM_OUTPUT_BYTES];

static lakekit_spec spec_of(uint16_t system, uint64_t seq, int64_t time_us, uint32_t len) {
    lakekit_spec spec = {system, (uint16_t)(4096u + system), seq, time_us, len};
    return spec;
}

static bool commit_one(const lakekit_spec *spec) {
    return lakekit_event(spec) && lakekit_commit();
}

static bool commit_rows(const lakesim_row *rows, uint32_t from, uint32_t count) {
    uint32_t index;
    for (index = from; index < from + count; index++) {
        if (!lakekit_event(&rows[index].row)) return false;
    }
    return lakekit_commit();
}

static bool start_with(const lakesim_row *rows, uint32_t count) {
    return lakesim_start() && commit_rows(rows, 0, count);
}

static void t_prints_committed_groups_only(ctest_t *test) {
    const lakesim_row rows[] = {{spec_of(1, 1, first_day_us, 3), NULL},
                                {spec_of(1, 2, first_day_us + 1, 0), NULL},
                                {spec_of(2, 1, first_day_us + 2, 5), NULL}};
    const uint64_t seqs[] = {2, 1};
    lakekit_spec torn = spec_of(1, 3, first_day_us + 3, 4);
    lakesim_view view = {rows, 3, 0, 2, seqs, 2};
    CHECK(test, lakesim_start());
    CHECK(test, lakekit_open_record());
    CHECK(test, commit_rows(rows, 0, 2));
    CHECK(test, commit_rows(rows, 2, 1));
    view.group_end = lakekit_synced_end();
    CHECK(test, lakekit_event(&torn));
    CHECK(test, lakekit_tear());
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_printed(&view));
}

static void t_a_torn_group_is_never_printed(ctest_t *test) {
    const lakesim_row first[] = {{spec_of(1, 1, first_day_us, 3), NULL}};
    const lakesim_row again[] = {{spec_of(1, 2, first_day_us + 2, 2), NULL}};
    const uint64_t one[] = {1};
    const uint64_t two[] = {2};
    lakekit_spec torn = spec_of(1, 2, first_day_us + 1, 6);
    lakekit_spec later = spec_of(1, 3, first_day_us + 3, 1);
    lakesim_view before = {first, 1, 0, 1, one, 1};
    lakesim_view after = {again, 1, 0, 2, two, 1};
    CHECK(test, start_with(first, 1));
    before.group_end = lakekit_synced_end();
    CHECK(test, lakekit_event(&torn));
    CHECK(test, lakekit_tear());
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_printed(&before));
    CHECK(test, lakesim_reopen(1));
    CHECK(test, commit_rows(again, 0, 1));
    after.group_end = lakekit_synced_end();
    CHECK(test, commit_one(&later));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_printed(&after));
}

static bool use_commit_mark(uint64_t group_end, uint64_t group_number, const char *systems) {
    char text[256];
    uint64_t commit_at = group_end - RAWFILE_COMMIT_BYTES;
    int written = snprintf(text, sizeof text, "lakemarks 1\ncommit %" PRIu64 " %" PRIu64 " %" PRIu32 "\n%s", commit_at,
                           group_number, lakesim_crc_at(commit_at), systems);
    return written > 0 && (size_t)written < sizeof text && lakesim_use_marks(text);
}

static lakesim_row skip_rows[4];

static const lakesim_row *fill_skip_rows(void) {
    skip_rows[0] = (lakesim_row){spec_of(1, 1, first_day_us, 2), NULL};
    skip_rows[1] = (lakesim_row){spec_of(1, 2, first_day_us, 2), NULL};
    skip_rows[2] = (lakesim_row){spec_of(2, 1, first_day_us, 2), NULL};
    skip_rows[3] = (lakesim_row){spec_of(1, 3, first_day_us, 2), NULL};
    return skip_rows;
}

static void t_marks_skip_printed_records(ctest_t *test) {
    const lakesim_row *rows = fill_skip_rows();
    const uint64_t seqs[] = {3, 1};
    lakekit_spec five = spec_of(2, 2, first_day_us, 2);
    lakesim_view second_run = {rows + 3, 1, 0, 3, seqs, 2};
    lakesim_view handmade = {rows + 2, 1, 0, 3, seqs, 2};
    uint64_t end_one;
    CHECK(test, start_with(rows, 1));
    end_one = lakekit_synced_end();
    CHECK(test, commit_rows(rows, 1, 2));
    CHECK(test, commit_rows(rows, 3, 1));
    second_run.group_end = lakekit_synced_end();
    handmade.group_end = second_run.group_end;
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, commit_one(&five));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_printed(&second_run));
    CHECK(test, use_commit_mark(end_one, 1, "system 1 3\n"));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_printed(&handmade));
}

static bool torn_file(void) {
    lakekit_spec one = spec_of(1, 1, first_day_us, 3);
    lakekit_spec two = spec_of(1, 2, first_day_us, 3);
    lakekit_spec torn = spec_of(1, 3, first_day_us, 3);
    return lakesim_start() && commit_one(&one) && commit_one(&two) && lakekit_event(&torn) && lakekit_tear();
}

static void t_the_raw_file_is_never_written(ctest_t *test) {
    size_t before_length = 0;
    size_t after_length = 0;
    uint64_t steps;
    CHECK(test, torn_file());
    steps = simfs_steps(lakesim_fs());
    CHECK(test, lakesim_file_bytes(before_bytes, sizeof before_bytes, &before_length));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_output_length() > 0);
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_use_marks("lakemarks 1\ncommit 64 1 0\n"));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_REPLACED);
    CHECK_EQ_U64(test, simfs_steps(lakesim_fs()), steps);
    CHECK(test, lakesim_file_bytes(after_bytes, sizeof after_bytes, &after_length));
    CHECK_EQ_MEM(test, after_bytes, after_length, before_bytes, before_length);
}

static void t_no_side_file_is_written(ctest_t *test) {
    CHECK(test, torn_file());
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, !lakesim_exists("events.cut"));
    CHECK(test, !lakesim_exists("events.poisoned"));
    CHECK(test, lakesim_reopen(1));
    CHECK(test, lakesim_exists("events.cut"));
}

static void t_an_empty_and_a_64_kb_payload_print(ctest_t *test) {
    const lakesim_row rows[] = {{spec_of(1, 1, first_day_us, 0), NULL},
                                {spec_of(1, 2, first_day_us + 1, EV_MAX_PAYLOAD_BYTES), NULL}};
    const uint64_t seqs[] = {2};
    lakekit_spec closer = spec_of(1, 3, first_day_us + 2, 1);
    lakesim_view view = {rows, 2, 0, 2, seqs, 1};
    CHECK(test, start_with(rows, 1));
    CHECK(test, commit_rows(rows, 1, 1));
    view.group_end = lakekit_synced_end();
    CHECK(test, commit_one(&closer));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_printed(&view));
    CHECK(test, lakesim_output_length() > 2u * EV_MAX_PAYLOAD_BYTES);
    CHECK(test, memcmp(lakesim_output(), "1\t4097\t1\t0\t1767225600000000\t0\t0\t0\t\n", 35) == 0);
}

static void t_received_records_name_their_origin(ctest_t *test) {
    const lakekit_spec origin = spec_of(1, 7, first_day_us + 40, 9);
    const lakesim_row rows[] = {{origin, NULL}, {spec_of(2, 1, 0, 0), &origin}, {spec_of(2, 2, first_day_us + 50, 2), NULL}};
    const uint64_t seqs[] = {7, 2};
    lakekit_spec closer = spec_of(1, 8, first_day_us + 60, 1);
    lakesim_view view = {rows, 3, 0, 2, seqs, 2};
    uint64_t origin_at;
    CHECK(test, lakesim_start());
    origin_at = lakekit_next_offset();
    CHECK(test, commit_rows(rows, 0, 1));
    CHECK(test, lakekit_received(&rows[1].row, origin_at));
    CHECK(test, commit_rows(rows, 2, 1));
    view.group_end = lakekit_synced_end();
    CHECK(test, commit_one(&closer));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_printed(&view));
    CHECK(test, strstr(lakesim_output(), "2\t4098\t1\t0\t1767225600000040\t1\t1\t7\t") != NULL);
}

static void t_rows_out_of_time_order_go_to_their_own_day(ctest_t *test) {
    const lakesim_row rows[] = {{spec_of(1, 1, first_day_us + 3 * day_us + 5, 1), NULL},
                                {spec_of(1, 2, first_day_us + day_us + 7, 1), NULL},
                                {spec_of(1, 3, INT64_MIN, 1), NULL},
                                {spec_of(1, 4, -1, 1), NULL},
                                {spec_of(1, 5, INT64_MAX, 1), NULL}};
    const uint64_t seqs[] = {5};
    lakekit_spec closer = spec_of(1, 6, first_day_us, 1);
    lakesim_view view = {rows, 5, 0, 1, seqs, 1};
    CHECK(test, start_with(rows, 5));
    view.group_end = lakekit_synced_end();
    CHECK(test, commit_one(&closer));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_printed(&view));
    CHECK(test, strstr(lakesim_output(), "\t3\t0\t-9223372036854775808\t0\t") != NULL);
    CHECK(test, strstr(lakesim_output(), "\t4\t0\t-1\t0\t") != NULL);
    CHECK(test, strstr(lakesim_output(), "\t5\t0\t9223372036854775807\t0\t") != NULL);
}

static void t_the_last_group_waits_for_a_later_record(ctest_t *test) {
    const lakesim_row rows[] = {{spec_of(1, 1, first_day_us, 1), NULL}, {spec_of(1, 2, first_day_us, 1), NULL}};
    const uint64_t seqs_one[] = {1};
    const uint64_t seqs_two[] = {2};
    lakekit_spec three = spec_of(1, 3, first_day_us, 1);
    lakesim_view first = {rows, 1, 0, 1, seqs_one, 1};
    lakesim_view idle = {rows, 0, 0, 1, seqs_one, 1};
    lakesim_view second = {rows + 1, 1, 0, 2, seqs_two, 1};
    CHECK(test, start_with(rows, 1));
    first.group_end = lakekit_synced_end();
    idle.group_end = first.group_end;
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK_EQ_U64(test, lakesim_output_length(), 0);
    CHECK(test, commit_rows(rows, 1, 1));
    second.group_end = lakekit_synced_end();
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_printed(&first));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_printed(&idle));
    CHECK(test, commit_one(&three));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_printed(&second));
}

static bool fresh_file(uint64_t seed, uint64_t groups) {
    lakekit_spec spec;
    uint64_t group;
    if (!lakesim_remove() || !lakesim_reopen(seed)) return false;
    for (group = 1; group <= groups; group++) {
        spec = spec_of(1, group, first_day_us, 1);
        if (!commit_one(&spec)) return false;
    }
    return true;
}

static void t_a_replaced_file_stops_the_run(ctest_t *test) {
    CHECK(test, lakesim_start());
    CHECK(test, fresh_file(1, 3));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_marks()->committed);
    CHECK(test, fresh_file(2, 3));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_REPLACED);
    CHECK_EQ_U64(test, lakesim_output_length(), 0);
    CHECK(test, fresh_file(1, 1));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_REPLACED);
    CHECK_EQ_U64(test, lakesim_output_length(), 0);
    CHECK(test, fresh_file(1, 3));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_output_length() > 0);
}

CTEST_SUITE("lakeprint_print", {"prints_committed_groups_only", t_prints_committed_groups_only},
            {"a_torn_group_is_never_printed", t_a_torn_group_is_never_printed},
            {"marks_skip_printed_records", t_marks_skip_printed_records},
            {"the_raw_file_is_never_written", t_the_raw_file_is_never_written},
            {"no_side_file_is_written", t_no_side_file_is_written},
            {"an_empty_and_a_64_kb_payload_print", t_an_empty_and_a_64_kb_payload_print},
            {"received_records_name_their_origin", t_received_records_name_their_origin},
            {"rows_out_of_time_order_go_to_their_own_day", t_rows_out_of_time_order_go_to_their_own_day},
            {"the_last_group_waits_for_a_later_record", t_the_last_group_waits_for_a_later_record},
            {"a_replaced_file_stops_the_run", t_a_replaced_file_stops_the_run})
