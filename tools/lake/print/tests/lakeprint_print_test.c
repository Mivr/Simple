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

static bool commit_two(const lakekit_spec *first, const lakekit_spec *second) {
    return lakekit_event(first) && lakekit_event(second) && lakekit_commit();
}

static void t_prints_committed_groups_only(ctest_t *test) {
    lakekit_spec one = spec_of(1, 1, first_day_us, 3);
    lakekit_spec two = spec_of(1, 2, first_day_us + 1, 0);
    lakekit_spec three = spec_of(2, 1, first_day_us + 2, 5);
    lakekit_spec torn = spec_of(1, 3, first_day_us + 3, 4);
    uint64_t end_two;
    CHECK(test, lakesim_start());
    CHECK(test, lakekit_open_record() && commit_two(&one, &two));
    CHECK(test, commit_one(&three));
    end_two = lakekit_synced_end();
    CHECK(test, lakekit_event(&torn) && lakekit_tear());
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_expect_row(&one, NULL) && lakesim_expect_row(&two, NULL) && lakesim_expect_row(&three, NULL));
    CHECK(test, lakesim_expect_marks(end_two, 2) && lakesim_expect_system(1, 2) && lakesim_expect_system(2, 1));
    CHECK(test, lakesim_output_is_expected());
}

static void t_a_torn_group_is_never_printed(ctest_t *test) {
    lakekit_spec one = spec_of(1, 1, first_day_us, 3);
    lakekit_spec torn = spec_of(1, 2, first_day_us + 1, 6);
    lakekit_spec again = spec_of(1, 2, first_day_us + 2, 2);
    lakekit_spec later = spec_of(1, 3, first_day_us + 3, 1);
    uint64_t end_again;
    CHECK(test, lakesim_start() && commit_one(&one));
    CHECK(test, lakekit_event(&torn) && lakekit_tear());
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_expect_row(&one, NULL) && lakesim_expect_marks(lakekit_synced_end(), 1));
    CHECK(test, lakesim_expect_system(1, 1) && lakesim_output_is_expected());
    CHECK(test, lakesim_reopen(1) && commit_one(&again));
    end_again = lakekit_synced_end();
    CHECK(test, commit_one(&later));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    lakesim_expect_reset();
    CHECK(test, lakesim_expect_row(&again, NULL) && lakesim_expect_marks(end_again, 2));
    CHECK(test, lakesim_expect_system(1, 2) && lakesim_output_is_expected());
}

static bool use_commit_mark(uint64_t group_end, uint64_t group_number, const char *systems) {
    char text[256];
    uint64_t commit_at = group_end - RAWFILE_COMMIT_BYTES;
    int written = snprintf(text, sizeof text, "lakemarks 1\ncommit %" PRIu64 " %" PRIu64 " %" PRIu32 "\n%s", commit_at,
                           group_number, lakesim_crc_at(commit_at), systems);
    return written > 0 && (size_t)written < sizeof text && lakesim_use_marks(text);
}

static void t_marks_skip_printed_records(ctest_t *test) {
    lakekit_spec one = spec_of(1, 1, first_day_us, 2);
    lakekit_spec two = spec_of(1, 2, first_day_us, 2);
    lakekit_spec three = spec_of(2, 1, first_day_us, 2);
    lakekit_spec four = spec_of(1, 3, first_day_us, 2);
    lakekit_spec five = spec_of(2, 2, first_day_us, 2);
    uint64_t ends[3];
    CHECK(test, lakesim_start() && commit_one(&one));
    ends[0] = lakekit_synced_end();
    CHECK(test, commit_two(&two, &three));
    ends[1] = lakekit_synced_end();
    CHECK(test, commit_one(&four));
    ends[2] = lakekit_synced_end();
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, commit_one(&five));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_expect_row(&four, NULL) && lakesim_expect_marks(ends[2], 3));
    CHECK(test, lakesim_expect_system(1, 3) && lakesim_expect_system(2, 1) && lakesim_output_is_expected());
    CHECK(test, use_commit_mark(ends[0], 1, "system 1 3\n"));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    lakesim_expect_reset();
    CHECK(test, lakesim_expect_row(&three, NULL) && lakesim_expect_marks(ends[2], 3));
    CHECK(test, lakesim_expect_system(1, 3) && lakesim_expect_system(2, 1) && lakesim_output_is_expected());
    CHECK(test, ends[1] > ends[0]);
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
    lakekit_spec empty = spec_of(1, 1, first_day_us, 0);
    lakekit_spec large = spec_of(1, 2, first_day_us + 1, EV_MAX_PAYLOAD_BYTES);
    lakekit_spec closer = spec_of(1, 3, first_day_us + 2, 1);
    uint64_t end_large;
    CHECK(test, lakesim_start() && commit_one(&empty) && commit_one(&large));
    end_large = lakekit_synced_end();
    CHECK(test, commit_one(&closer));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_expect_row(&empty, NULL) && lakesim_expect_row(&large, NULL));
    CHECK(test, lakesim_expect_marks(end_large, 2) && lakesim_expect_system(1, 2));
    CHECK(test, lakesim_output_is_expected());
    CHECK(test, lakesim_output_length() > 2u * EV_MAX_PAYLOAD_BYTES);
    CHECK(test, memcmp(lakesim_output(), "1\t4097\t1\t0\t1767225600000000\t0\t0\t0\t\n", 35) == 0);
}

static void t_received_records_name_their_origin(ctest_t *test) {
    lakekit_spec origin = spec_of(1, 7, first_day_us + 40, 9);
    lakekit_spec received = spec_of(2, 1, 0, 0);
    lakekit_spec own = spec_of(2, 2, first_day_us + 50, 2);
    lakekit_spec closer = spec_of(1, 8, first_day_us + 60, 1);
    uint64_t origin_at;
    uint64_t end_two;
    CHECK(test, lakesim_start());
    origin_at = lakekit_next_offset();
    CHECK(test, commit_one(&origin));
    CHECK(test, lakekit_received(&received, origin_at) && commit_one(&own));
    end_two = lakekit_synced_end();
    CHECK(test, commit_one(&closer));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_expect_row(&origin, NULL) && lakesim_expect_row(&received, &origin));
    CHECK(test, lakesim_expect_row(&own, NULL) && lakesim_expect_marks(end_two, 2));
    CHECK(test, lakesim_expect_system(1, 7) && lakesim_expect_system(2, 2) && lakesim_output_is_expected());
    CHECK(test, strstr(lakesim_output(), "2\t4098\t1\t0\t1767225600000040\t1\t1\t7\t") != NULL);
}

static void t_rows_out_of_time_order_go_to_their_own_day(ctest_t *test) {
    lakekit_spec later = spec_of(1, 1, first_day_us + 3 * day_us + 5, 1);
    lakekit_spec earlier = spec_of(1, 2, first_day_us + day_us + 7, 1);
    lakekit_spec unknown = spec_of(1, 3, INT64_MIN, 1);
    lakekit_spec before_1970 = spec_of(1, 4, -1, 1);
    lakekit_spec farthest = spec_of(1, 5, INT64_MAX, 1);
    lakekit_spec closer = spec_of(1, 6, first_day_us, 1);
    uint64_t end_first;
    CHECK(test, lakesim_start() && lakekit_event(&later) && lakekit_event(&earlier) && lakekit_event(&unknown));
    CHECK(test, lakekit_event(&before_1970) && lakekit_event(&farthest) && lakekit_commit());
    end_first = lakekit_synced_end();
    CHECK(test, commit_one(&closer));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_expect_row(&later, NULL) && lakesim_expect_row(&earlier, NULL));
    CHECK(test, lakesim_expect_row(&unknown, NULL) && lakesim_expect_row(&before_1970, NULL));
    CHECK(test, lakesim_expect_row(&farthest, NULL) && lakesim_expect_marks(end_first, 1));
    CHECK(test, lakesim_expect_system(1, 5) && lakesim_output_is_expected());
    CHECK(test, strstr(lakesim_output(), "\t3\t0\t-9223372036854775808\t0\t") != NULL);
    CHECK(test, strstr(lakesim_output(), "\t4\t0\t-1\t0\t") != NULL);
    CHECK(test, strstr(lakesim_output(), "\t5\t0\t9223372036854775807\t0\t") != NULL);
}

static void t_the_last_group_waits_for_a_later_record(ctest_t *test) {
    lakekit_spec one = spec_of(1, 1, first_day_us, 1);
    lakekit_spec two = spec_of(1, 2, first_day_us, 1);
    lakekit_spec three = spec_of(1, 3, first_day_us, 1);
    uint64_t end_one;
    uint64_t end_two;
    CHECK(test, lakesim_start() && commit_one(&one));
    end_one = lakekit_synced_end();
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK_EQ_U64(test, lakesim_output_length(), 0);
    CHECK(test, commit_one(&two));
    end_two = lakekit_synced_end();
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_expect_row(&one, NULL) && lakesim_expect_marks(end_one, 1) && lakesim_expect_system(1, 1));
    CHECK(test, lakesim_output_is_expected());
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    lakesim_expect_reset();
    CHECK(test, lakesim_expect_marks(end_one, 1) && lakesim_expect_system(1, 1) && lakesim_output_is_expected());
    CHECK(test, commit_one(&three));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    lakesim_expect_reset();
    CHECK(test, lakesim_expect_row(&two, NULL) && lakesim_expect_marks(end_two, 2) && lakesim_expect_system(1, 2));
    CHECK(test, lakesim_output_is_expected());
}

static bool three_groups(uint64_t seed) {
    lakekit_spec one = spec_of(1, 1, first_day_us, 1);
    lakekit_spec two = spec_of(1, 2, first_day_us, 1);
    lakekit_spec three = spec_of(1, 3, first_day_us, 1);
    return lakesim_reopen(seed) && commit_one(&one) && commit_one(&two) && commit_one(&three);
}

static void t_a_replaced_file_stops_the_run(ctest_t *test) {
    lakekit_spec one = spec_of(1, 1, first_day_us, 1);
    CHECK(test, lakesim_start() && lakesim_remove() && three_groups(1));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_marks()->committed);
    CHECK(test, lakesim_remove() && three_groups(2));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_REPLACED);
    CHECK_EQ_U64(test, lakesim_output_length(), 0);
    CHECK(test, lakesim_remove() && lakesim_reopen(1) && commit_one(&one));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_REPLACED);
    CHECK_EQ_U64(test, lakesim_output_length(), 0);
    CHECK(test, lakesim_remove() && three_groups(1));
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
