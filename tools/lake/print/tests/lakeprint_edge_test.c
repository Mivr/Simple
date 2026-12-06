#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/print/lakeprint.h"
#include "tools/lake/print/tests/lakekit.h"
#include "tools/lake/print/tests/lakesim.h"

static const int64_t first_day_us = 1767225600000000;

static _Alignas(8) unsigned char spare_memory[LAKEKIT_MEMORY_BYTES + 8];

static lakekit_spec spec_of(uint16_t system, uint64_t seq, uint32_t len) {
    lakekit_spec spec = {system, (uint16_t)(4096u + system), seq, first_day_us + (int64_t)seq, len};
    return spec;
}

static bool commit_one(uint16_t system, uint64_t seq, uint32_t len) {
    lakekit_spec spec = spec_of(system, seq, len);
    return lakekit_event(&spec) && lakekit_commit();
}

static bool three_groups(void) {
    return lakesim_start() && commit_one(1, 1, 3) && commit_one(1, 2, 3) && commit_one(1, 3, 3);
}

static bool use_mark(uint64_t offset, uint64_t group_number, uint32_t crc) {
    char text[128];
    int written = snprintf(text, sizeof text, "lakemarks 1\ncommit %" PRIu64 " %" PRIu64 " %" PRIu32 "\n", offset,
                           group_number, crc);
    return written > 0 && (size_t)written < sizeof text && lakesim_use_marks(text);
}

static bool received_file(bool altered) {
    lakekit_spec received = spec_of(2, 1, 0);
    uint64_t origin_at;
    if (!lakesim_start()) return false;
    origin_at = lakekit_next_offset();
    if (!commit_one(1, 1, 9) || !lakekit_received(&received, origin_at)) return false;
    if (altered && !lakekit_alter_last(RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES)) return false;
    return lakekit_commit() && commit_one(1, 2, 1);
}

static void t_a_received_record_unlike_its_origin_is_damage(ctest_t *test) {
    CHECK(test, received_file(true));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_DAMAGED);
    CHECK(test, received_file(false));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
}

static void t_a_missing_file_is_unreadable(ctest_t *test) {
    CHECK(test, lakesim_start() && lakesim_remove());
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_UNREADABLE);
    CHECK_EQ_U64(test, lakesim_output_length(), 0);
    CHECK(test, !lakesim_exists("events"));
}

static void t_a_damaged_committed_group_is_unreadable(ctest_t *test) {
    static unsigned char bytes[1024];
    size_t length = 0;
    CHECK(test, three_groups());
    CHECK(test, lakesim_file_bytes(bytes, sizeof bytes, &length) && length > 100);
    bytes[RAWFILE_HEADER_BYTES + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES] ^= 0x01u;
    CHECK(test, lakesim_remove());
    CHECK(test, simfs_port(lakesim_fs()).ops->replace(lakesim_fs(), lakesim_name(), bytes, length, 0600) == PORTS_KFS_OK);
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_UNREADABLE);
    CHECK_EQ_U64(test, lakesim_output_length(), 0);
}

static void t_arguments_and_memory_are_checked(ctest_t *test) {
    lakeprint_args args;
    CHECK(test, three_groups());
    args = lakesim_args();
    CHECK_EQ_U64(test, lakeprint_run(NULL, lakesim_marks()), LAKEPRINT_ARG);
    CHECK_EQ_U64(test, lakeprint_run(&args, NULL), LAKEPRINT_ARG);
    args.write = NULL;
    CHECK_EQ_U64(test, lakesim_print_with(&args), LAKEPRINT_ARG);
    args = lakesim_args();
    args.files.ops = NULL;
    CHECK_EQ_U64(test, lakesim_print_with(&args), LAKEPRINT_ARG);
    args = lakesim_args();
    args.memory = NULL;
    CHECK_EQ_U64(test, lakesim_print_with(&args), LAKEPRINT_ARG);
    args.memory = spare_memory + 4;
    args.memory_bytes = LAKEKIT_MEMORY_BYTES;
    CHECK_EQ_U64(test, lakesim_print_with(&args), LAKEPRINT_ARG);
    args.memory = spare_memory;
    args.memory_bytes = LAKEPRINT_MIN_MEMORY_BYTES - 1;
    CHECK_EQ_U64(test, lakesim_print_with(&args), LAKEPRINT_ARG);
    args.memory_bytes = LAKEPRINT_MIN_MEMORY_BYTES;
    CHECK_EQ_U64(test, lakesim_print_with(&args), LAKEPRINT_UNREADABLE);
}

static void t_memory_must_hold_the_files_largest_group(ctest_t *test) {
    lakeprint_args args;
    CHECK(test, three_groups());
    args = lakesim_args();
    args.memory = spare_memory;
    args.memory_bytes = 397527;
    CHECK_EQ_U64(test, lakesim_print_with(&args), LAKEPRINT_UNREADABLE);
    args.memory_bytes = 397528;
    CHECK_EQ_U64(test, lakesim_print_with(&args), LAKEPRINT_OK);
    CHECK_EQ_U64(test, LAKEPRINT_MIN_MEMORY_BYTES, 200824);
    CHECK_EQ_U64(test, LAKEPRINT_FIXED_BYTES, 135216);
}

static void t_a_failing_output_is_reported(ctest_t *test) {
    CHECK(test, three_groups());
    lakesim_fail_output_after(10);
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OUTPUT);
    CHECK(test, lakesim_start() && commit_one(1, 1, 3) && commit_one(1, 2, 3) && commit_one(1, 3, 3));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_start() && commit_one(1, 1, 3) && commit_one(1, 2, 3) && commit_one(1, 3, 3));
    lakesim_fail_output_after(82);
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OUTPUT);
    CHECK_EQ_U64(test, lakesim_output_length(), 82);
}

static void t_the_marks_pass_a_group_without_rows(ctest_t *test) {
    lakekit_spec one = spec_of(1, 1, 2);
    uint64_t end_two;
    CHECK(test, lakesim_start());
    CHECK(test, commit_one(1, 1, 2));
    CHECK(test, lakekit_open_record());
    CHECK(test, lakekit_commit());
    end_two = lakekit_synced_end();
    CHECK(test, commit_one(1, 2, 2));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    lakesim_expect_reset();
    CHECK(test, lakesim_expect_row(&one, NULL));
    CHECK(test, lakesim_expect_marks(end_two, 2));
    CHECK(test, lakesim_expect_system(1, 1));
    CHECK(test, lakesim_output_is_expected());
}

static void t_a_mark_that_does_not_match_its_commit_is_replaced(ctest_t *test) {
    uint64_t end_two;
    uint64_t commit_at;
    uint32_t crc;
    CHECK(test, lakesim_start() && commit_one(1, 1, 3) && commit_one(1, 2, 3));
    end_two = lakekit_synced_end();
    CHECK(test, commit_one(1, 3, 3));
    commit_at = end_two - RAWFILE_COMMIT_BYTES;
    crc = lakesim_crc_at(commit_at);
    CHECK(test, use_mark(commit_at, 2, crc));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, use_mark(commit_at, 3, crc));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_REPLACED);
    CHECK(test, use_mark(commit_at, 1, crc));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_REPLACED);
    CHECK(test, use_mark(commit_at, 2, crc ^ 1u));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_REPLACED);
    CHECK(test, use_mark(commit_at - 8, 2, crc));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_REPLACED);
    CHECK_EQ_U64(test, lakesim_output_length(), 0);
}

static void t_a_mark_at_the_end_of_the_file_is_checked(ctest_t *test) {
    uint64_t end_three;
    uint32_t crc;
    CHECK(test, three_groups());
    end_three = lakekit_synced_end();
    crc = lakesim_crc_at(end_three - RAWFILE_COMMIT_BYTES);
    CHECK(test, use_mark(end_three - RAWFILE_COMMIT_BYTES, 3, crc));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, use_mark(end_three - RAWFILE_COMMIT_BYTES + 8, 3, crc));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_REPLACED);
    CHECK(test, use_mark(end_three, 4, crc));
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_REPLACED);
}

static void t_a_torn_tail_lets_the_last_group_print(ctest_t *test) {
    lakekit_spec one = spec_of(1, 1, 2);
    lakekit_spec torn = spec_of(1, 2, 2);
    CHECK(test, lakesim_start() && lakekit_event(&one) && lakekit_commit());
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK_EQ_U64(test, lakesim_output_length(), 0);
    CHECK(test, lakekit_event(&torn) && lakekit_tear());
    CHECK_EQ_U64(test, lakesim_print(), LAKEPRINT_OK);
    CHECK(test, lakesim_expect_row(&one, NULL) && lakesim_expect_marks(lakekit_synced_end(), 1));
    CHECK(test, lakesim_expect_system(1, 1) && lakesim_output_is_expected());
}

CTEST_SUITE("lakeprint_edge", {"a_received_record_unlike_its_origin_is_damage", t_a_received_record_unlike_its_origin_is_damage},
            {"a_missing_file_is_unreadable", t_a_missing_file_is_unreadable},
            {"a_damaged_committed_group_is_unreadable", t_a_damaged_committed_group_is_unreadable},
            {"arguments_and_memory_are_checked", t_arguments_and_memory_are_checked},
            {"memory_must_hold_the_files_largest_group", t_memory_must_hold_the_files_largest_group},
            {"a_failing_output_is_reported", t_a_failing_output_is_reported},
            {"the_marks_pass_a_group_without_rows", t_the_marks_pass_a_group_without_rows},
            {"a_mark_that_does_not_match_its_commit_is_replaced", t_a_mark_that_does_not_match_its_commit_is_replaced},
            {"a_mark_at_the_end_of_the_file_is_checked", t_a_mark_at_the_end_of_the_file_is_checked},
            {"a_torn_tail_lets_the_last_group_print", t_a_torn_tail_lets_the_last_group_print})
