#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/frame/tests/fixture_kit.h"

enum { NOTES = 3, HALF_RECORD = 52, TORN_SECOND = 2 };

static unsigned char before[KIT_FILE_MAX];
static unsigned char after[KIT_FILE_MAX];

static void three_notes(void) {
    for (int index = 0; index < NOTES; index++) kit_log_note(OLD_NOTE, 0, 10 + index, 0);
}

static int converted_notes(void) {
    int found = 0;
    int count = convert_frame_kit_read(kit_out_name());
    for (int index = 0; index < count; index++) {
        if (convert_frame_kit_records[index].type == RAWFILE_EVENT && convert_frame_kit_records[index].head.kind == LEDGER_NOTED) found++;
    }
    return found;
}

static void t_cuts_a_torn_tail_of_the_old_log_in_memory(ctest_t *test) {
    convert_report report;
    uint64_t size = 0;
    CHECK(test, convert_frame_kit_reset());
    three_notes();
    kit_log_note(OLD_NOTE, 0, 99, 0);
    kit_log_resize(kit_log_size() - HALF_RECORD);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, report.old_records, NOTES);
    CHECK_EQ_U64(test, report.old_torn_bytes, CONVERT_OLD_RECORD_BYTES - HALF_RECORD);
    CHECK_EQ_I64(test, converted_notes(), NOTES);
    CHECK(test, kit_file(&kit_old_fs, kit_old_name(), after, &size));
    CHECK_EQ_U64(test, size, kit_log_size());
}

static void t_a_whole_last_record_with_a_bad_trailer_is_a_torn_tail(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_frame_kit_reset());
    three_notes();
    kit_log_note(OLD_NOTE, 0, 99, 0);
    kit_log_image()[kit_log_size() - 1u] ^= 1u;
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, report.old_records, NOTES);
    CHECK_EQ_U64(test, report.old_torn_bytes, CONVERT_OLD_RECORD_BYTES);
    CHECK_EQ_I64(test, converted_notes(), NOTES);
}

static void old_log_unchanged(ctest_t *test, convert_rc expected) {
    uint64_t steps = 0;
    uint64_t size = 0;
    static convert_report report;
    static convert_config config;
    CHECK(test, kit_log_store());
    steps = simfs_steps(&kit_old_fs);
    memcpy(before, kit_log_image(), (size_t)kit_log_size());
    memset(&config, 0, sizeof config);
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_ARG);
    config = convert_frame_kit_config();
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), expected);
    CHECK_EQ_U64(test, simfs_steps(&kit_old_fs), steps);
    CHECK(test, kit_file(&kit_old_fs, kit_old_name(), after, &size));
    CHECK_EQ_MEM(test, after, size, before, kit_log_size());
    CHECK(test, !kit_exists(&kit_old_fs, kit_name("old.log.cut")));
}

static void t_the_old_log_is_never_written(ctest_t *test) {
    CHECK(test, convert_frame_kit_reset());
    three_notes();
    kit_log_note(OLD_NOTE, 0, 99, 0);
    kit_log_resize(kit_log_size() - HALF_RECORD);
    old_log_unchanged(test, CONVERT_OK);
    CHECK(test, convert_frame_kit_reset());
    three_notes();
    kit_log_note(OLD_STRANGE, 0, 1, 0);
    kit_log_note(OLD_NOTE, 0, 99, 0);
    kit_log_resize(kit_log_size() - HALF_RECORD);
    old_log_unchanged(test, CONVERT_UNMAPPED);
}

static void expect_corrupt(ctest_t *test, convert_rc expected, uint64_t offset) {
    convert_report report;
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), expected);
    CHECK_EQ_I64(test, report.result, expected);
    if (expected == CONVERT_OLD_CORRUPT) CHECK_EQ_U64(test, report.old_offset, offset);
    CHECK(test, !kit_exists(&kit_new_fs, kit_name("events.part1")));
    CHECK(test, !kit_exists(&kit_new_fs, kit_out_name()));
    CHECK_EQ_U64(test, simfs_steps(&kit_new_fs), 0);
}

static uint64_t record_at(int index) {
    return CONVERT_OLD_HEADER_BYTES + (uint64_t)index * CONVERT_OLD_RECORD_BYTES;
}

static void t_a_corrupt_record_stops(ctest_t *test) {
    CHECK(test, convert_frame_kit_reset());
    three_notes();
    kit_log_note(OLD_NOTE, 0, 99, 0);
    kit_log_image()[record_at(1) + 30u] ^= 4u;
    expect_corrupt(test, CONVERT_OLD_CORRUPT, record_at(1));
    CHECK(test, convert_frame_kit_reset());
    three_notes();
    kit_log_image()[record_at(TORN_SECOND) + CONVERT_OLD_RECORD_BYTES - 1u] ^= 1u;
    kit_log_note(OLD_NOTE, 0, 99, 0);
    kit_log_resize(kit_log_size() - HALF_RECORD);
    expect_corrupt(test, CONVERT_OLD_CORRUPT, record_at(TORN_SECOND));
}

static void reseal(int index, uint64_t seq) {
    unsigned char *record = kit_log_image() + record_at(index);
    for (uint32_t byte = 0; byte < 8u; byte++) record[8u + byte] = (unsigned char)(seq >> (8u * byte));
    uint32_t crc = rawfile_crc32c(record, 96);
    for (uint32_t byte = 0; byte < 4u; byte++) {
        record[96u + byte] = (unsigned char)(crc >> (8u * byte));
        record[100u + byte] = (unsigned char)(seq >> (8u * byte));
    }
}

static void t_a_sealed_record_out_of_sequence_stops(ctest_t *test) {
    CHECK(test, convert_frame_kit_reset());
    three_notes();
    kit_log_note(OLD_NOTE, 0, 99, 0);
    reseal(NOTES, 9);
    expect_corrupt(test, CONVERT_OLD_CORRUPT, record_at(NOTES));
}

static void t_a_bad_header_or_a_missing_log_stops(ctest_t *test) {
    CHECK(test, convert_frame_kit_reset());
    three_notes();
    kit_log_image()[9] = 2;
    expect_corrupt(test, CONVERT_OLD_CORRUPT, 0);
    CHECK(test, convert_frame_kit_reset());
    kit_log_resize(CONVERT_OLD_HEADER_BYTES - 1u);
    expect_corrupt(test, CONVERT_OLD_CORRUPT, 0);
    CHECK(test, convert_frame_kit_reset());
    kit_log_start(0);
    expect_corrupt(test, CONVERT_OLD_CORRUPT, 0);
    CHECK(test, convert_frame_kit_reset());
    {
        convert_config config = convert_frame_kit_config();
        convert_report report;
        CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_OLD_MISSING);
    }
}

static void t_an_empty_log_gives_only_the_marks(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_frame_kit_reset());
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, report.old_records, 0);
    CHECK_EQ_I64(test, convert_frame_kit_read(kit_out_name()), 2);
    CHECK_EQ_I64(test, convert_frame_kit_records[0].type, RAWFILE_IMPORT);
    CHECK_EQ_I64(test, convert_frame_kit_records[1].type, RAWFILE_IMPORT);
    CHECK_EQ_U64(test, report.groups, 2);
}

static void t_a_corrupt_record_past_the_first_window_stops(ctest_t *test) {
    CHECK(test, convert_frame_kit_reset());
    for (int index = 0; index < 3 * CONVERT_OLD_WINDOW_RECORDS; index++) kit_log_note(OLD_NOTE, 0, 1, 0);
    kit_log_image()[record_at(2 * CONVERT_OLD_WINDOW_RECORDS + 1) + 40u] ^= 2u;
    expect_corrupt(test, CONVERT_OLD_CORRUPT, record_at(2 * CONVERT_OLD_WINDOW_RECORDS + 1));
}

CTEST_SUITE("convert_old",
            {"cuts_a_torn_tail_of_the_old_log_in_memory", t_cuts_a_torn_tail_of_the_old_log_in_memory},
            {"a_whole_last_record_with_a_bad_trailer_is_a_torn_tail",
             t_a_whole_last_record_with_a_bad_trailer_is_a_torn_tail},
            {"the_old_log_is_never_written", t_the_old_log_is_never_written},
            {"a_corrupt_record_stops", t_a_corrupt_record_stops},
            {"a_sealed_record_out_of_sequence_stops", t_a_sealed_record_out_of_sequence_stops},
            {"a_bad_header_or_a_missing_log_stops", t_a_bad_header_or_a_missing_log_stops},
            {"an_empty_log_gives_only_the_marks", t_an_empty_log_gives_only_the_marks},
            {"a_corrupt_record_past_the_first_window_stops", t_a_corrupt_record_past_the_first_window_stops})
